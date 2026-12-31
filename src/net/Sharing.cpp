#include "net/Sharing.h"

#include "data/Sha256.h"

namespace reborn::net
{

namespace
{
using data::ShareEnd;
constexpr int kPacketsAtOnce = 256; // taken by one look
constexpr int kGivenUpTimes = 3;    // it is not answered
} // namespace

void Sharing::begin(Datagrams& datagrams, std::span<const std::array<uint8_t, 4>> own, uint32_t device)
{
    end();
    datagrams_ = &datagrams;
    near_.set(own);
    device_ = device;
}

void Sharing::end()
{
    if (datagrams_ == nullptr)
    {
        return;
    }

    if (gives())
    {
        giveUp();
    }

    if (gets())
    {
        send(in_.from, {.kind = SharingKind::End, .share = inShare_, .end = ShareEnd::Stopped});
        remember(in_.from, inShare_, ShareEnd::Stopped);
    }

    lookNoMore();
    out_ = {};
    in_ = {};
    outBytes_ = {};
    room_ = {};
    datagrams_ = nullptr;
}

bool Sharing::busy() const
{
    return gives() || gets();
}

void Sharing::send(const Address& to, const SharingPacket& says)
{
    Packet packet;

    writeSharing(packet, says);
    datagrams_->send(to, packet.whole());
}

bool Sharing::look(uint32_t nowMs)
{
    if (datagrams_ == nullptr)
    {
        return false;
    }

    changed_ = false;
    wantCame_ = false;

    Packet packet;

    for (int i = 0; i < kPacketsAtOnce; ++i)
    {
        Address from;
        const size_t size = datagrams_->receive(from, packet.bytes);

        if (size == 0)
        {
            break;
        }

        const std::optional<PacketHead> head =
            openPacket(std::span(packet.bytes).first(size < kPacketBytes ? size : kPacketBytes));

        if (!head || head->kind != PacketKind::Share || !near_.has(from.ip) || datagrams_->isOwn(from))
        {
            continue;
        }

        packet.size = head->size;

        if (const std::optional<SharingPacket> says = readSharing(packet.data()))
        {
            take(from, *says, nowMs);
        }
    }

    askOn(nowMs);
    giveOn(nowMs);
    getOn(nowMs);

    return changed_;
}

void Sharing::take(const Address& from, const SharingPacket& says, uint32_t nowMs)
{
    const bool ofOut = gives() && from == out_.to && says.share == outShare_;
    const bool ofIn = gets() && from == in_.from && says.share == inShare_;

    if ((says.kind == SharingKind::Asked || says.kind == SharingKind::Want) && !ofOut)
    {
        // A late offer is asked about there, of one that has ended here: nobody has to answer it.
        send(from, {.kind = SharingKind::GivenUp, .share = says.share});

        return;
    }

    switch (says.kind)
    {
    case SharingKind::WhoIsThere:
        if (!isQuiet(nowMs))
        {
            send(from, {.kind = SharingKind::Here, .token = says.token, .device = device_, .name = name_});
        }

        break;

    case SharingKind::Here:
        if (looks_ && says.token == token_ && says.device != 0 && says.device != device_)
        {
            takeDevice(from, says, nowMs);
        }

        break;

    case SharingKind::Offer:
        takeOffer(from, says, nowMs);
        break;

    case SharingKind::Asked:
        outHeardAt_ = nowMs;

        if (out_.state == Sending::Offered)
        {
            out_.state = Sending::Asked;
            changed_ = true;
        }

        break;

    case SharingKind::Want:
        outHeardAt_ = nowMs;
        wantCame_ = true;
        wantFrom_ = says.piece;
        wantBits_ = says.wanted;
        break;

    case SharingKind::End:
        if (ofOut)
        {
            endGiving(says.end);
        }

        break;

    case SharingKind::Piece:
        if (ofIn && in_.state == Getting::Going)
        {
            takePiece(says, nowMs);
        }

        break;

    case SharingKind::GivenUp:
        if (ofIn && in_.state != Getting::Whole)
        {
            endGetting(ShareEnd::GivenUp, nowMs);
        }

        break;
    }
}

// ---- who is there

void Sharing::lookFor(uint32_t token, uint32_t nowMs)
{
    looks_ = true;
    token_ = token;
    next_ = 0;
    roundAt_ = nowMs;
    deviceCount_ = 0;
}

void Sharing::lookNoMore()
{
    looks_ = false;
    deviceCount_ = 0;
}

void Sharing::askOn(uint32_t nowMs)
{
    if (!looks_)
    {
        return;
    }

    for (size_t i = 0; i < deviceCount_;)
    {
        if (nowMs - devices_[i].heardAt >= kForgotten)
        {
            removeDevice(i);
            continue;
        }

        ++i;
    }

    if (next_ == near_.size() && nowMs - roundAt_ >= kRoundEvery)
    {
        next_ = 0;
        roundAt_ = nowMs;
    }

    for (size_t i = 0; i < kQuestionsAtOnce && next_ < near_.size(); ++i, ++next_)
    {
        send({near_.at(next_), kSharingPort}, {.kind = SharingKind::WhoIsThere, .token = token_});
    }
}

void Sharing::takeDevice(const Address& from, const SharingPacket& says, uint32_t nowMs)
{
    for (size_t i = 0; i < deviceCount_;)
    {
        Device& device = devices_[i];

        if (device.id == says.device)
        {
            // Its other address changes nothing: the first one it was found at stays.
            changed_ = changed_ || device.name != says.name;
            device.name = says.name;
            device.heardAt = nowMs;

            return;
        }

        if (device.at == from)
        {
            removeDevice(i); // the program there was started again
            continue;
        }

        ++i;
    }

    if (deviceCount_ < kDevices)
    {
        devices_[deviceCount_++] = {from, says.device, says.name, nowMs};
        changed_ = true;
    }
}

void Sharing::removeDevice(size_t index)
{
    for (size_t i = index; i + 1 < deviceCount_; ++i)
    {
        devices_[i] = devices_[i + 1];
    }

    --deviceCount_;
    changed_ = true;
}

// ---- giving

bool Sharing::offer(const Device& to, const SharedFile& file, std::span<const uint8_t> bytes, uint64_t share,
                    uint32_t nowMs)
{
    if (datagrams_ == nullptr || gives() || file.size != bytes.size() || bytes.empty() ||
        bytes.size() > data::kMostSharedBytes)
    {
        return false;
    }

    out_ = {};
    out_.state = Sending::Offered;
    out_.to = to.at;
    out_.name = to.name;
    out_.file = file;
    outBytes_ = bytes;
    outShare_ = share;
    outFrom_ = nowMs;
    outHeardAt_ = nowMs;
    sendOffer(nowMs);

    return true;
}

void Sharing::giveUp()
{
    if (!gives())
    {
        return;
    }

    for (int i = 0; i < kGivenUpTimes; ++i)
    {
        send(out_.to, {.kind = SharingKind::GivenUp, .share = outShare_});
    }

    endGiving(ShareEnd::GivenUp);
}

void Sharing::sendOffer(uint32_t nowMs)
{
    send(out_.to, {.kind = SharingKind::Offer, .share = outShare_, .name = name_, .file = out_.file});
    offeredAt_ = nowMs;
}

void Sharing::giveOn(uint32_t nowMs)
{
    if (!gives())
    {
        return;
    }

    if (wantCame_)
    {
        if (out_.state != Sending::Going)
        {
            out_.state = Sending::Going;
            outFrom_ = nowMs;
        }

        sendPieces();
        changed_ = true;

        return;
    }

    const bool going = out_.state == Sending::Going;

    if (nowMs - outHeardAt_ >= kSilence)
    {
        endGiving(ShareEnd::Gone);
    }
    else if (nowMs - outFrom_ >= (going ? kMostGoing : kAnswerWithin) + kSilence)
    {
        endGiving(going ? ShareEnd::Gone : ShareEnd::NoAnswer);
    }
    else if (nowMs - offeredAt_ >= kOfferAgain && (!going || nowMs - outHeardAt_ >= kOfferAgain))
    {
        // While the person thinks it says that this device is still there; at the end it asks for a lost End.
        sendOffer(nowMs);
    }
}

void Sharing::sendPieces()
{
    for (size_t i = 0; i < kPiecesAtOnce; ++i)
    {
        const size_t from = (size_t{wantFrom_} + i) * kPieceBytes;

        if ((wantBits_ >> i & 1) == 0 || from >= outBytes_.size())
        {
            continue;
        }

        const size_t left = outBytes_.size() - from;

        send(out_.to, {.kind = SharingKind::Piece,
                       .share = outShare_,
                       .piece = static_cast<uint16_t>(wantFrom_ + i),
                       .bytes = outBytes_.subspan(from, left < kPieceBytes ? left : kPieceBytes)});
    }

    const size_t done = size_t{wantFrom_} * kPieceBytes;

    out_.done = static_cast<uint32_t>(done < outBytes_.size() ? done : outBytes_.size());
}

void Sharing::endGiving(ShareEnd end)
{
    out_.state = Sending::Ended;
    out_.end = end;
    outBytes_ = {};
    changed_ = true;
}

// ---- getting

bool Sharing::isQuiet(uint32_t nowMs)
{
    quiet_ = quiet_ && nowMs - quietFrom_ < kQuiet;
    return quiet_ || !takes_;
}

void Sharing::remember(const Address& from, uint64_t share, ShareEnd end)
{
    finished_[finishedNext_] = {from, share, end};
    finishedNext_ = (finishedNext_ + 1) % finished_.size();
}

void Sharing::takeOffer(const Address& from, const SharingPacket& says, uint32_t nowMs)
{
    const auto answer = [&](ShareEnd end) { send(from, {.kind = SharingKind::End, .share = says.share, .end = end}); };

    if (gets())
    {
        if (from != in_.from || says.share != inShare_)
        {
            answer(ShareEnd::Busy);
        }
        else if (in_.state == Getting::Asked)
        {
            inHeardAt_ = nowMs;
            send(from, {.kind = SharingKind::Asked, .share = says.share});
        }

        return; // while it goes the pieces are asked for anyway
    }

    for (const Finished& finished : finished_)
    {
        if (finished.end != ShareEnd::None && finished.from == from && finished.share == says.share)
        {
            answer(finished.end);
            return;
        }
    }

    if (says.file.size == 0 || says.file.size > data::kMostSharedBytes)
    {
        answer(ShareEnd::TooLarge);
        return;
    }

    if (isQuiet(nowMs))
    {
        answer(ShareEnd::No);
        return;
    }

    in_ = {};
    in_.state = Getting::Asked;
    in_.from = from;
    in_.name = says.name;
    in_.file = says.file;
    inShare_ = says.share;
    inFrom_ = nowMs;
    inHeardAt_ = nowMs;
    ++unwanted_;
    changed_ = true;
    send(from, {.kind = SharingKind::Asked, .share = says.share});
}

void Sharing::keep(std::span<uint8_t> room, uint32_t nowMs)
{
    if (in_.state != Getting::Asked || room.size() != in_.file.size)
    {
        return;
    }

    in_.state = Getting::Going;
    room_ = room;
    unwanted_ = 0;
    inFrom_ = nowMs;
    inHeardAt_ = nowMs;
    wantedTo_ = 0;
    missing_ = 0;
    pieces_ = {};
}

void Sharing::refuse(uint32_t nowMs)
{
    if (in_.state == Getting::Asked)
    {
        endGetting(ShareEnd::No, nowMs);
    }
}

void Sharing::stop(uint32_t nowMs)
{
    if (in_.state == Getting::Going)
    {
        endGetting(ShareEnd::Stopped, nowMs);
    }
}

void Sharing::written(ShareEnd end, uint32_t nowMs)
{
    if (in_.state == Getting::Whole)
    {
        endGetting(end, nowMs);
    }
}

void Sharing::seen()
{
    if (in_.state == Getting::Ended)
    {
        in_ = {};
    }
}

void Sharing::takePiece(const SharingPacket& says, uint32_t nowMs)
{
    const size_t count = piecesOf(in_.file.size);
    const size_t from = size_t{says.piece} * kPieceBytes;

    if (says.piece >= count || has(says.piece))
    {
        return;
    }

    const size_t left = room_.size() - from;

    if (says.bytes.size() != (left < kPieceBytes ? left : kPieceBytes))
    {
        return;
    }

    for (size_t i = 0; i < says.bytes.size(); ++i)
    {
        room_[from + i] = says.bytes[i];
    }

    pieces_[says.piece / 64] |= uint64_t{1} << (says.piece % 64);
    in_.done += static_cast<uint32_t>(says.bytes.size());
    inHeardAt_ = nowMs;
    changed_ = true;
}

void Sharing::getOn(uint32_t nowMs)
{
    if (in_.state == Getting::Asked)
    {
        if (nowMs - inFrom_ >= kAnswerWithin)
        {
            endGetting(ShareEnd::NoAnswer, nowMs);
        }
        else if (nowMs - inHeardAt_ >= kSilence)
        {
            endGetting(ShareEnd::Gone, nowMs);
        }

        return;
    }

    if (in_.state != Getting::Going)
    {
        return;
    }

    const size_t count = piecesOf(in_.file.size);

    while (missing_ < count && has(missing_))
    {
        ++missing_;
    }

    if (missing_ == count)
    {
        if (data::Sha256::of(room_) != in_.file.digest)
        {
            endGetting(ShareEnd::Broken, nowMs);
            return;
        }

        in_.state = Getting::Whole;
        changed_ = true;

        return;
    }

    if (nowMs - inHeardAt_ >= kSilence || nowMs - inFrom_ >= kMostGoing)
    {
        endGetting(ShareEnd::Gone, nowMs);
        return;
    }

    // The next ones once all asked for are there, or those that did not come after a while.
    if (missing_ >= wantedTo_ || nowMs - wantedAt_ >= kWantAgain)
    {
        SharingPacket says{.kind = SharingKind::Want, .share = inShare_, .piece = static_cast<uint16_t>(missing_)};

        for (size_t i = 0; i < kPiecesAtOnce && missing_ + i < count; ++i)
        {
            says.wanted |= has(missing_ + i) ? uint64_t{0} : uint64_t{1} << i;
        }

        send(in_.from, says);
        wantedAt_ = nowMs;
        wantedTo_ = missing_ + kPiecesAtOnce;
    }
}

void Sharing::endGetting(ShareEnd end, uint32_t nowMs)
{
    const bool asked = in_.state == Getting::Asked;

    if (end != ShareEnd::Gone)
    {
        // One gone may come again and is then asked about again; one given up only comes late.
        const ShareEnd told = end == ShareEnd::GivenUp ? ShareEnd::Stopped : end;

        remember(in_.from, inShare_, told);
        send(in_.from, {.kind = SharingKind::End, .share = inShare_, .end = told});
    }

    in_.state = Getting::Ended;
    in_.end = end;
    room_ = {};
    changed_ = true;

    if (asked && unwanted_ >= kMostUnwanted)
    {
        unwanted_ = 0;
        quiet_ = true;
        quietFrom_ = nowMs;
    }
}

} // namespace reborn::net
