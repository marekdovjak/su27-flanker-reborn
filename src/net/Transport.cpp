#include "net/Transport.h"

namespace reborn::net
{

namespace
{
constexpr uint16_t kInternetFamily = 2; // an address of IPv4 in the original's form
constexpr size_t kAddressBytes = 16;
constexpr size_t kTableBytes = kPlayers * (4 + kAddressBytes);
constexpr int kLeftTimes = 3;
constexpr int kMostAtOnce = 1000;        // datagrams taken by one call
constexpr size_t kHalfTheNumbers = 0x10; // in words of 32 numbers

// An address as the original's packets hold it: the family, the port and the address in the network's order, 8 zeros.
void putAddress(ByteWriter& out, const Address& address)
{
    out.put<uint16_t>(kInternetFamily);
    out.put<uint8_t>(static_cast<uint8_t>(address.port >> 8));
    out.put<uint8_t>(static_cast<uint8_t>(address.port & 0xFF));
    out.bytes(address.ip);
    out.put<uint64_t>(0);
}

Address getAddress(ByteReader& in)
{
    Address address;

    in.skip(2);

    const uint8_t high = in.get<uint8_t>();
    const uint8_t low = in.get<uint8_t>();

    address.port = static_cast<uint16_t>(high << 8 | low);

    for (uint8_t& part : address.ip)
    {
        part = in.get<uint8_t>();
    }

    in.skip(8);

    return address;
}

// The ms from `then` to `now`, less than 0 when `then` is still to come (the clock runs round).
int32_t since(uint32_t then, uint32_t now)
{
    return static_cast<int32_t>(now - then);
}
} // namespace

void Transport::open(Datagrams& datagrams, bool host, uint32_t nowMs)
{
    for (uint8_t player = 0; player < kPlayers; ++player)
    {
        clear(player);
    }

    datagrams_ = &datagrams;
    host_ = host;
    own_ = 0;
    number_ = 1;
    gone_ = 0;
    askAgainAt_ = nowMs;
    told_ = {};
}

void Transport::host(Datagrams& datagrams, uint32_t nowMs)
{
    open(datagrams, true, nowMs);
    peers_[0].active = true;
    state_ = State::Open;
}

void Transport::join(Datagrams& datagrams, const Address& address, uint32_t nowMs)
{
    open(datagrams, false, nowMs);
    hostAddress_ = address;
    state_ = State::Joining;
    sendJoin(nowMs);
}

void Transport::leave()
{
    if (state_ == State::Open)
    {
        sendLeft(own_, host_ ? kEveryone : uint8_t{0});
    }

    for (uint8_t player = 0; player < kPlayers; ++player)
    {
        clear(player);
    }

    state_ = State::Closed;
}

uint16_t Transport::takeGone()
{
    const uint16_t gone = gone_;

    gone_ = 0;

    return gone;
}

void Transport::sendJoin(uint32_t nowMs)
{
    Packet packet;
    ByteWriter out(packet.dataRoom());

    putAddress(out, hostAddress_);
    packet.size = static_cast<uint16_t>(sizeof(PacketHead) + out.size());
    packet.close(PacketKind::Join, false, 0);
    datagrams_->send(hostAddress_, packet.whole());
    askAgainAt_ = nowMs + kTableWait;
}

std::optional<Transport::Received> Transport::receive(uint32_t nowMs)
{
    if (state_ != State::Joining && state_ != State::Open)
    {
        return std::nullopt;
    }

    if (state_ == State::Joining && since(askAgainAt_, nowMs) > 0)
    {
        sendJoin(nowMs);
    }

    Received received;

    for (int i = 0; i < kMostAtOnce && state_ != State::Lost; ++i)
    {
        Address from;
        const size_t size = datagrams_->receive(from, received.packet.bytes);

        if (size == 0)
        {
            break;
        }

        const std::optional<PacketHead> head =
            openPacket(std::span(received.packet.bytes).first(size < kPacketBytes ? size : kPacketBytes));

        if (!head || datagrams_->isOwn(from))
        {
            continue;
        }

        received.packet.size = head->size;

        const std::span<const uint8_t> data = received.packet.data();

        if (state_ == State::Joining)
        {
            takeFirstTable(*head, data, from, nowMs);
            continue;
        }

        if (head->kind == PacketKind::Join)
        {
            if (host_)
            {
                takeJoin(data, from, nowMs);
            }

            continue;
        }

        if (head->kind == PacketKind::WhoHosts)
        {
            takeQuestion(data, from);
            continue;
        }

        received.from = playerAt(from);

        if (received.from != kPlayers && takeFrom(received.from, *head, data, nowMs))
        {
            return received;
        }
    }

    return std::nullopt;
}

bool Transport::takeFrom(uint8_t player, const PacketHead& head, std::span<const uint8_t> data, uint32_t nowMs)
{
    Peer& peer = peers_[player];

    peer.silentSince = nowMs;
    peer.spoke = true;

    if (head.reliable == 1)
    {
        acknowledge(peer.address, head.number);

        if (!isNew(peer, head.number))
        {
            return false;
        }
    }

    switch (head.kind)
    {
    case PacketKind::Data:
        return true;

    case PacketKind::Ack:
        takeAck(peer, head.number);
        break;

    case PacketKind::Table:
        if (!host_ && player == 0)
        {
            takeTable(data, nowMs);
        }

        break;

    case PacketKind::Left:
        takeLeft(data, nowMs);
        break;

    case PacketKind::Join:
    case PacketKind::WhoHosts:
    case PacketKind::Hosted:
    case PacketKind::Share:
        break;
    }

    return false;
}

void Transport::takeFirstTable(const PacketHead& head, std::span<const uint8_t> data, const Address& from,
                               uint32_t nowMs)
{
    if (head.kind != PacketKind::Table || head.reliable != 1 || data.size() != kTableBytes)
    {
        return;
    }

    std::array<Address, kPlayers> addresses{};
    uint8_t own = 0;
    ByteReader in(data);
    std::array<bool, kPlayers> active{};

    for (uint8_t player = 0; player < kPlayers; ++player)
    {
        active[player] = in.get<uint32_t>() != 0;
        addresses[player] = getAddress(in);

        if (player != 0 && active[player] && datagrams_->isOwn(addresses[player]))
        {
            own = player;
        }
    }

    // The table comes from the host it names, and this player is in it.
    if (!active[0] || addresses[0] != from || own == 0)
    {
        return;
    }

    own_ = own;

    for (uint8_t player = 0; player < kPlayers; ++player)
    {
        if (active[player])
        {
            add(player, addresses[player], nowMs);
            peers_[player].silentSince = nowMs;
        }
    }

    isNew(peers_[0], head.number);
    acknowledge(from, head.number);
    state_ = State::Open;
}

void Transport::takeTable(std::span<const uint8_t> data, uint32_t nowMs)
{
    if (data.size() != kTableBytes)
    {
        return;
    }

    ByteReader in(data);

    for (uint8_t player = 0; player < kPlayers; ++player)
    {
        const bool active = in.get<uint32_t>() != 0;
        const Address address = getAddress(in);

        if (peers_[player].active && (!active || (player != own_ && player != 0 && peers_[player].address != address)))
        {
            clear(player);
            gone_ = static_cast<uint16_t>(gone_ | 1u << player);
        }

        if (active && !peers_[player].active)
        {
            add(player, address, nowMs + kFirstWordWait);
        }
    }

    if (!peers_[own_].active || !peers_[0].active)
    {
        state_ = State::Lost;
    }
}

void Transport::takeJoin(std::span<const uint8_t> data, const Address& from, uint32_t nowMs)
{
    ByteReader in(data);
    const Address used = getAddress(in);

    if (in.failed() || !datagrams_->isOwn(used))
    {
        return;
    }

    uint8_t player = playerAt(from);

    if (player != kPlayers && peers_[player].spoke &&
        since(peers_[player].silentSince, nowMs) > static_cast<int32_t>(kJoinedAnew))
    {
        // The same computer started again: the player it was is gone.
        clear(player);
        gone_ = static_cast<uint16_t>(gone_ | 1u << player);
        player = kPlayers;
    }

    if (player == kPlayers)
    {
        for (player = 1; player < kPlayers && peers_[player].active; ++player)
        {
        }

        if (player == kPlayers)
        {
            return; // all the places are taken
        }

        add(player, from, nowMs + kFirstWordWait);
    }

    peers_[player].hostAddress = used;
    sendTable(nowMs);
}

void Transport::takeQuestion(std::span<const uint8_t> data, const Address& from)
{
    const std::optional<uint32_t> token = host_ && told_.id != 0 ? readQuestion(data) : std::nullopt;

    if (!token)
    {
        return;
    }

    told_.players = 0;

    for (const Peer& peer : peers_)
    {
        told_.players = static_cast<uint8_t>(told_.players + (peer.active ? 1 : 0));
    }

    Packet packet;

    writeAnswer(packet, *token, told_);
    datagrams_->send(from, packet.whole());
}

void Transport::takeAck(Peer& peer, uint16_t number)
{
    for (size_t i = 0; i < peer.waitingCount; ++i)
    {
        const std::span<const uint8_t> bytes = kept_[peer.waiting[i].kept].packet.whole();

        if (static_cast<uint16_t>(bytes[offsetof(PacketHead, number)] | bytes[offsetof(PacketHead, number) + 1] << 8) !=
            number)
        {
            continue;
        }

        release(peer.waiting[i]);
        --peer.waitingCount;

        for (size_t j = i; j < peer.waitingCount; ++j)
        {
            peer.waiting[j] = peer.waiting[j + 1]; // in the order sent
        }

        return;
    }
}

void Transport::takeLeft(std::span<const uint8_t> data, uint32_t nowMs)
{
    ByteReader in(data);
    const uint32_t gone = in.get<uint32_t>();

    if (in.failed() || gone >= kPlayers)
    {
        return;
    }

    const uint8_t player = static_cast<uint8_t>(gone);

    if (player == own_ || player == 0)
    {
        if (!host_)
        {
            state_ = State::Lost;
        }

        return;
    }

    if (peers_[player].active)
    {
        clear(player);
        gone_ = static_cast<uint16_t>(gone_ | 1u << player);

        if (host_)
        {
            sendTable(nowMs);
        }
    }
}

bool Transport::isNew(Peer& peer, uint16_t number)
{
    const size_t word = (number / 32) % peer.seen.size();
    const uint32_t bit = 1u << (number % 32);
    const bool seen = (peer.seen[word] & bit) != 0;

    peer.seen[word] |= bit;
    peer.seen[word ^ kHalfTheNumbers] = 0;

    return !seen;
}

void Transport::acknowledge(const Address& to, uint16_t number)
{
    Packet packet;

    packet.close(PacketKind::Ack, false, number);
    datagrams_->send(to, packet.whole());
}

void Transport::sendTable(uint32_t nowMs)
{
    // One for each player: the host's own entry is the address that player reaches it by.
    for (uint8_t to = 1; to < kPlayers; ++to)
    {
        if (!peers_[to].active)
        {
            continue;
        }

        Packet packet;
        ByteWriter out(packet.dataRoom());

        for (uint8_t player = 0; player < kPlayers; ++player)
        {
            out.put<uint32_t>(peers_[player].active ? 1u : 0u);
            putAddress(out, player == 0 ? peers_[to].hostAddress : peers_[player].address);
        }

        packet.size = static_cast<uint16_t>(sizeof(PacketHead) + out.size());
        sendTo(packet, PacketKind::Table, to, true, nowMs);
    }
}

void Transport::sendLeft(uint8_t gone, uint8_t to)
{
    Packet packet;
    ByteWriter out(packet.dataRoom());

    out.put<uint32_t>(gone);
    packet.size = static_cast<uint16_t>(sizeof(PacketHead) + out.size());

    for (int i = 0; i < kLeftTimes; ++i)
    {
        sendTo(packet, PacketKind::Left, to, false, 0);
    }
}

void Transport::send(Packet& packet, uint8_t to, bool reliable, uint32_t nowMs)
{
    if (state_ == State::Open)
    {
        sendTo(packet, PacketKind::Data, to, reliable, nowMs);
    }
}

void Transport::sendTo(Packet& packet, PacketKind kind, uint8_t to, bool reliable, uint32_t nowMs)
{
    packet.close(kind, reliable, reliable ? nextNumber() : uint16_t{0});

    uint16_t kept = kKept;

    for (uint8_t player = 0; player < kPlayers; ++player)
    {
        Peer& peer = peers_[player];

        if (player == own_ || !peer.active || peer.lost || (to != kEveryone && to != player))
        {
            continue;
        }

        datagrams_->send(peer.address, packet.whole());

        if (!reliable)
        {
            continue;
        }

        if (kept == kKept)
        {
            kept = freeKept();

            if (kept != kKept)
            {
                kept_[kept].packet = packet;
            }
        }

        keep(player, kept, nowMs);
    }
}

void Transport::keep(uint8_t player, uint16_t kept, uint32_t nowMs)
{
    Peer& peer = peers_[player];

    if (kept == kKept || peer.waitingCount == kMostWaiting)
    {
        peer.lost = true; // it does not answer: what it misses cannot be told any more
        return;
    }

    ++kept_[kept].receivers;
    peer.waiting[peer.waitingCount++] = {kept, nowMs, 1};
}

uint16_t Transport::freeKept()
{
    for (size_t i = 0; i < kKept; ++i)
    {
        lastKept_ = static_cast<uint16_t>((lastKept_ + 1) % kKept);

        if (kept_[lastKept_].receivers == 0)
        {
            return lastKept_;
        }
    }

    return kKept;
}

void Transport::repeat(uint32_t nowMs)
{
    if (state_ != State::Open)
    {
        return;
    }

    for (uint8_t player = 0; player < kPlayers; ++player)
    {
        Peer& peer = peers_[player];

        if (player == own_ || !peer.active)
        {
            continue;
        }

        if (since(peer.silentSince, nowMs) > static_cast<int32_t>(kSilence))
        {
            peer.lost = true;
        }

        for (size_t i = 0; i < peer.waitingCount && !peer.lost; ++i)
        {
            Waiting& waiting = peer.waiting[i];

            if (since(waiting.sentAt, nowMs) <= static_cast<int32_t>(kRepeatAfter))
            {
                continue;
            }

            if (waiting.sendings > kMostSendings)
            {
                peer.lost = true;
                break;
            }

            datagrams_->send(peer.address, kept_[waiting.kept].packet.whole());
            waiting.sentAt = nowMs;
            ++waiting.sendings;
        }
    }

    for (uint8_t player = 0; player < kPlayers && state_ == State::Open; ++player)
    {
        if (peers_[player].active && peers_[player].lost)
        {
            drop(player, nowMs);
        }
    }
}

void Transport::drop(uint8_t player, uint32_t nowMs)
{
    clear(player);
    gone_ = static_cast<uint16_t>(gone_ | 1u << player);

    if (host_)
    {
        sendTable(nowMs);
    }
    else if (player == 0)
    {
        state_ = State::Lost;
    }
    else
    {
        sendLeft(player, 0);
    }
}

uint8_t Transport::playerAt(const Address& address) const
{
    for (uint8_t player = 0; player < kPlayers; ++player)
    {
        if (player != own_ && peers_[player].active && peers_[player].address == address)
        {
            return player;
        }
    }

    return kPlayers;
}

void Transport::add(uint8_t player, const Address& address, uint32_t silentSince)
{
    clear(player);
    peers_[player].active = true;
    peers_[player].address = address;
    peers_[player].silentSince = silentSince;
}

void Transport::clear(uint8_t player)
{
    Peer& peer = peers_[player];

    for (size_t i = 0; i < peer.waitingCount; ++i)
    {
        release(peer.waiting[i]);
    }

    peer = {};
}

uint16_t Transport::nextNumber()
{
    const uint16_t number = number_;

    number_ = number_ + 1 < kNumbers ? static_cast<uint16_t>(number_ + 1) : uint16_t{1};

    return number;
}

void Transport::release(Waiting& waiting)
{
    --kept_[waiting.kept].receivers;
}

} // namespace reborn::net
