#include "net/GameSearch.h"

#include "net/Bytes.h"

namespace reborn::net
{

namespace
{
// Before what a question and an answer say; the number after it is of their form.
constexpr std::array<uint8_t, 7> kMark{'R', 'E', 'B', 'O', 'R', 'N', 1};
constexpr size_t kHostsOfNetwork = 254; // 1 to 254: 0 and 255 are no computer's
constexpr int kAnswersAtOnce = 64;
constexpr uint8_t kAgainst = 1; // of the answer's flags

void close(Packet& packet, PacketKind kind, const ByteWriter& out)
{
    packet.size = static_cast<uint16_t>(sizeof(PacketHead) + out.size());
    packet.close(kind, false, 0);
}

bool readMark(ByteReader& in)
{
    const std::span<const uint8_t> mark = in.take(kMark.size());
    if (in.failed())
    {
        return false;
    }
    for (size_t i = 0; i < kMark.size(); ++i)
    {
        if (mark[i] != kMark[i])
        {
            return false;
        }
    }
    return true;
}

template <size_t N>
void putText(ByteWriter& out, const ShortText<N>& text)
{
    const std::string_view view = text.view();
    out.put<uint8_t>(static_cast<uint8_t>(view.size()));
    for (const char letter : view)
    {
        out.put<uint8_t>(static_cast<uint8_t>(letter));
    }
}

template <size_t N>
void getText(ByteReader& in, ShortText<N>& text)
{
    const std::span<const uint8_t> bytes = in.take(in.get<uint8_t>());
    text.set({reinterpret_cast<const char*>(bytes.data()), bytes.size()});
}
} // namespace

void writeQuestion(Packet& packet, uint32_t token)
{
    ByteWriter out(packet.dataRoom());
    out.bytes(kMark);
    out.put<uint32_t>(token);
    close(packet, PacketKind::WhoHosts, out);
}

std::optional<uint32_t> readQuestion(std::span<const uint8_t> data)
{
    ByteReader in(data);
    if (!readMark(in))
    {
        return std::nullopt;
    }
    const uint32_t token = in.get<uint32_t>();
    return in.failed() ? std::nullopt : std::optional<uint32_t>(token);
}

void writeAnswer(Packet& packet, uint32_t token, const HostedGame& game)
{
    ByteWriter out(packet.dataRoom());
    out.bytes(kMark);
    out.put<uint32_t>(token);
    out.put<uint32_t>(game.id);
    out.put<uint8_t>(game.players);
    out.put<uint8_t>(game.places);
    out.put<uint8_t>(game.against ? kAgainst : uint8_t{0});
    putText(out, game.version);
    putText(out, game.callsign);
    putText(out, game.title);
    close(packet, PacketKind::Hosted, out);
}

std::optional<HostedGame> readAnswer(std::span<const uint8_t> data, uint32_t token)
{
    ByteReader in(data);
    if (!readMark(in) || in.get<uint32_t>() != token)
    {
        return std::nullopt;
    }
    HostedGame game;
    game.id = in.get<uint32_t>();
    game.players = in.get<uint8_t>();
    game.places = in.get<uint8_t>();
    game.against = (in.get<uint8_t>() & kAgainst) != 0;
    getText(in, game.version);
    getText(in, game.callsign);
    getText(in, game.title);
    if (in.failed() || game.id == 0)
    {
        return std::nullopt;
    }
    return game;
}

void GameSearch::begin(Datagrams& datagrams, std::span<const std::array<uint8_t, 4>> own, const Address& also,
                       uint32_t token, uint32_t nowMs)
{
    datagrams_ = &datagrams;
    token_ = token;
    also_ = also;
    networkCount_ = 0;
    count_ = 0;
    next_ = 0;
    roundAt_ = nowMs;
    for (const bool loopback : {false, true})
    {
        for (const std::array<uint8_t, 4>& ip : own)
        {
            const std::array<uint8_t, 3> network{ip[0], ip[1], ip[2]};
            bool known = (ip[0] == 127) != loopback || networkCount_ == kNetworks || (loopback && networkCount_ != 0);
            for (size_t i = 0; i < networkCount_ && !known; ++i)
            {
                known = networks_[i] == network;
            }
            if (!known)
            {
                networks_[networkCount_++] = network;
            }
        }
    }
}

void GameSearch::end()
{
    datagrams_ = nullptr;
    count_ = 0;
}

bool GameSearch::look(uint32_t nowMs)
{
    if (datagrams_ == nullptr)
    {
        return false;
    }
    bool changed = false;
    Packet packet;
    for (int i = 0; i < kAnswersAtOnce; ++i)
    {
        Address from;
        const size_t size = datagrams_->receive(from, packet.bytes);
        if (size == 0)
        {
            break;
        }
        const std::optional<PacketHead> head =
            openPacket(std::span(packet.bytes).first(size < kPacketBytes ? size : kPacketBytes));
        if (!head || head->kind != PacketKind::Hosted)
        {
            continue;
        }
        packet.size = head->size;
        if (const std::optional<HostedGame> game = readAnswer(packet.data(), token_))
        {
            changed = take(from, *game, nowMs) || changed;
        }
    }
    changed = forget(nowMs) || changed;

    const size_t questions = 1 + networkCount_ * kHostsOfNetwork;
    if (next_ == questions && nowMs - roundAt_ >= kRoundEvery)
    {
        next_ = 0;
        roundAt_ = nowMs;
    }
    for (size_t i = 0; i < kQuestionsAtOnce && next_ < questions; ++i, ++next_)
    {
        if (next_ == 0)
        {
            if (also_.port != 0)
            {
                ask(also_);
            }
            continue;
        }
        const std::array<uint8_t, 3>& network = networks_[(next_ - 1) / kHostsOfNetwork];
        const uint8_t computer = static_cast<uint8_t>((next_ - 1) % kHostsOfNetwork + 1);
        ask({{network[0], network[1], network[2], computer}, kPort});
    }
    return changed;
}

void GameSearch::ask(const Address& address)
{
    Packet packet;
    writeQuestion(packet, token_);
    datagrams_->send(address, packet.whole());
}

bool GameSearch::take(const Address& from, const HostedGame& game, uint32_t nowMs)
{
    bool changed = false;
    for (size_t i = 0; i < count_;)
    {
        Found& found = games_[i];
        if (found.game.id == game.id)
        {
            // Its other address changes nothing: the first one it was found at stays.
            changed = changed || found.game != game;
            found.game = game;
            found.heardAt = nowMs;
            return changed;
        }
        if (found.at == from)
        {
            remove(i); // that computer hosts another game now
            changed = true;
            continue;
        }
        ++i;
    }
    if (count_ == kGames)
    {
        return changed;
    }
    games_[count_++] = {from, game, nowMs};
    return true;
}

bool GameSearch::forget(uint32_t nowMs)
{
    const size_t before = count_;
    for (size_t i = 0; i < count_;)
    {
        if (nowMs - games_[i].heardAt >= kForgotten)
        {
            remove(i);
            continue;
        }
        ++i;
    }
    return count_ != before;
}

void GameSearch::remove(size_t index)
{
    for (size_t i = index; i + 1 < count_; ++i)
    {
        games_[i] = games_[i + 1];
    }
    --count_;
}

} // namespace reborn::net
