// A mission or a recording given to another device on this network, and taken from one (.claude/docs/sharing.md): the
// devices whose menu is open, the file offered, the person there asked, the file fetched piece by piece by the one who
// said yes. Nothing goes before that yes, and nothing that comes is trusted: it is counted, measured and compared with
// what was offered. Knows no files, no menu and no socket. Portable.
#pragma once

#include "core/Types.h"
#include "data/SharedFile.h"
#include "net/Datagrams.h"
#include "net/NearAddresses.h"
#include "net/SharingPackets.h"

#include <array>
#include <cstddef>
#include <span>
#include <string_view>

namespace reborn::net
{

class Sharing
{
public:
    static constexpr size_t kDevices = 16;
    static constexpr uint32_t kRoundEvery = 3000;     // ms from one round of questions to the next
    static constexpr uint32_t kForgotten = 10000;     // ms without an answer: the device is not listed any more
    static constexpr size_t kQuestionsAtOnce = 32;    // by one look
    static constexpr uint32_t kOfferAgain = 500;      // ms until the offer goes again
    static constexpr uint32_t kWantAgain = 200;       // ms until pieces that did not come are asked for again
    static constexpr uint32_t kSilence = 10000;       // ms without a word: the other is gone
    static constexpr uint32_t kAnswerWithin = 120000; // ms the person has for yes or no
    static constexpr uint32_t kMostGoing = 300000;    // ms for the whole file
    static constexpr uint32_t kMostUnwanted = 3;      // questions in a row without a yes; then nobody asks for
    static constexpr uint32_t kQuiet = 300000;        // ms

    struct Device
    {
        Address at;
        uint32_t id = 0; // one device's, by chance: found at two of its addresses it is one
        DeviceName name;
        uint32_t heardAt = 0;
    };

    enum class Sending : uint8_t
    {
        Nothing,
        Offered, // nothing heard yet
        Asked,   // the person there is being asked
        Going,   // yes: the pieces go
        Ended,   // Outgoing::end says how
    };

    struct Outgoing
    {
        Sending state = Sending::Nothing;
        Address to;
        DeviceName name;
        SharedFile file;
        uint32_t done = 0; // bytes
        data::ShareEnd end = data::ShareEnd::None;
    };

    enum class Getting : uint8_t
    {
        Nothing,
        Asked, // the person here is to be asked
        Going, // yes was said
        Whole, // all of it is there, the same as was offered: to be read, checked and written (written)
        Ended, // Incoming::end says how
    };

    struct Incoming
    {
        Getting state = Getting::Nothing;
        Address from;
        DeviceName name;
        SharedFile file;
        uint32_t done = 0; // bytes
        data::ShareEnd end = data::ShareEnd::None;
    };

    // From now on this device answers who looks for it and can be asked. `own`: its addresses; only devices of the same
    // networks are heard (NearAddresses). `device`: its number by chance, not 0. The datagrams must live until end().
    void begin(Datagrams& datagrams, std::span<const std::array<uint8_t, 4>> own, uint32_t device);
    // The others are told when something goes on; then closed. What was refused is remembered for the next begin.
    void end();

    bool isOpen() const
    {
        return datagrams_ != nullptr;
    }

    // Something is offered, asked or on its way: end() would break it.
    bool busy() const;

    // What the others see of this device.
    void setName(std::string_view name)
    {
        name_.set(name);
    }

    // Whether others find this device and may ask it (true at the start); it can look for them and give either way.
    void setTakes(bool takes)
    {
        takes_ = takes;
    }

    // Looks for the others from now on (`token`: the questions' number by chance), or no more.
    void lookFor(uint32_t token, uint32_t nowMs);
    void lookNoMore();

    bool looks() const
    {
        return looks_;
    }

    std::span<const Device> devices() const
    {
        return std::span(devices_).first(deviceCount_);
    }

    // Takes what came and goes on with everything; true when something of it is another. Call it about each frame.
    bool look(uint32_t nowMs);

    // ---- giving

    // The file offered to the device; its bytes must live until it ended. `share`: its number by chance. False while
    // another is on its way, or for a size that cannot be shared.
    bool offer(const Device& to, const SharedFile& file, std::span<const uint8_t> bytes, uint64_t share,
               uint32_t nowMs);
    void giveUp();

    const Outgoing& outgoing() const
    {
        return out_;
    }

    // ---- getting

    const Incoming& incoming() const
    {
        return in_;
    }

    // Yes: the file comes into `room`, which has its size and lives until it is written or ended.
    void keep(std::span<uint8_t> room, uint32_t nowMs);
    void refuse(uint32_t nowMs);
    void stop(uint32_t nowMs);
    // What became of the whole file: Kept, NotSound or NotWritten.
    void written(data::ShareEnd end, uint32_t nowMs);
    // The end was shown: the next one can ask.
    void seen();

private:
    struct Finished
    {
        Address from;
        uint64_t share = 0;
        data::ShareEnd end = data::ShareEnd::None;
    };

    bool gives() const
    {
        return out_.state == Sending::Offered || out_.state == Sending::Asked || out_.state == Sending::Going;
    }

    bool gets() const
    {
        return in_.state == Getting::Asked || in_.state == Getting::Going || in_.state == Getting::Whole;
    }

    void send(const Address& to, const SharingPacket& says);
    void take(const Address& from, const SharingPacket& says, uint32_t nowMs);
    void takeDevice(const Address& from, const SharingPacket& says, uint32_t nowMs);
    void takeOffer(const Address& from, const SharingPacket& says, uint32_t nowMs);
    void takePiece(const SharingPacket& says, uint32_t nowMs);
    void askOn(uint32_t nowMs);
    void giveOn(uint32_t nowMs);
    void getOn(uint32_t nowMs);
    void sendOffer(uint32_t nowMs);
    void sendPieces();
    void endGiving(data::ShareEnd end);
    void endGetting(data::ShareEnd end, uint32_t nowMs);
    void remember(const Address& from, uint64_t share, data::ShareEnd end);
    bool isQuiet(uint32_t nowMs);

    bool has(size_t piece) const
    {
        return (pieces_[piece / 64] >> (piece % 64) & 1) != 0;
    }

    void removeDevice(size_t index);

    Datagrams* datagrams_ = nullptr;
    NearAddresses near_;
    uint32_t device_ = 0;
    DeviceName name_;
    bool changed_ = false;

    // The devices looked for.
    bool looks_ = false;
    uint32_t token_ = 0;
    size_t next_ = 0; // of the round's questions
    uint32_t roundAt_ = 0;
    std::array<Device, kDevices> devices_{};
    size_t deviceCount_ = 0;

    // Giving.
    Outgoing out_;
    uint64_t outShare_ = 0;
    std::span<const uint8_t> outBytes_;
    uint32_t outFrom_ = 0;    // when it was offered first, then when the yes came
    uint32_t outHeardAt_ = 0; // the other, last
    uint32_t offeredAt_ = 0;  // last
    bool wantCame_ = false;   // in this look: answered once, however many came
    uint16_t wantFrom_ = 0;
    uint64_t wantBits_ = 0;

    // Getting.
    Incoming in_;
    uint64_t inShare_ = 0;
    std::span<uint8_t> room_;
    uint32_t inFrom_ = 0;    // when the person was asked first, then when yes was said
    uint32_t inHeardAt_ = 0; // the other, last; while it goes: the last new piece
    uint32_t wantedAt_ = 0;  // the pieces, last
    size_t wantedTo_ = 0;    // the piece after the last one asked for
    size_t missing_ = 0;     // the first piece not there
    std::array<uint64_t, kMostPieces / 64 + 1> pieces_{};
    std::array<Finished, 8> finished_{}; // what is answered to an offer that comes again, or late
    size_t finishedNext_ = 0;
    uint32_t unwanted_ = 0;
    bool takes_ = true;
    bool quiet_ = false;
    uint32_t quietFrom_ = 0;
};

} // namespace reborn::net
