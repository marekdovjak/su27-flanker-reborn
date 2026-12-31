// The packets' delivery between the players of a network game (.claude/docs/network.md "Packets", "Joining"): the
// table of the players, joining and leaving, packets sent once and packets repeated until they are acknowledged. It
// gives on only data packets of players it knows; what they say is the session's.
#pragma once

#include "core/Types.h"
#include "net/Datagrams.h"
#include "net/GameSearch.h"
#include "net/Packet.h"

#include <array>
#include <optional>
#include <span>

namespace reborn::net
{

class Transport
{
public:
    static constexpr uint32_t kTableWait = 2000;       // ms until a joiner asks again
    static constexpr uint32_t kRepeatAfter = 1000;     // ms until a packet not acknowledged goes again
    static constexpr uint32_t kSilence = 20000;        // ms without a word: the player is gone
    static constexpr uint32_t kFirstWordWait = 200000; // ms more for a player's first word
    static constexpr uint32_t kJoinedAnew = 1500; // ms a player said nothing else: its join is a new start's, not late
    static constexpr uint8_t kMostSendings = 50;  // of one packet to one player
    static constexpr size_t kMostWaiting = 200;   // packets for one player
    static constexpr uint16_t kNumbers = 0x400;   // a reliable packet's numbers: 1..0x3FF

    enum class State : uint8_t
    {
        Closed,
        Joining, // the host's table not here yet
        Open,
        Lost, // the host is gone, or this player is out of its table
    };

    // This computer the host (the player 0), at once open. The datagrams must live as long as the transport is open.
    void host(Datagrams& datagrams, uint32_t nowMs);
    // This computer joins the host at `address`: joining until its table comes (receive).
    void join(Datagrams& datagrams, const Address& address, uint32_t nowMs);

    // The host: what one who looks for games is told of this one, with the players it has then; without it nobody is
    // answered.
    void tell(const HostedGame& game)
    {
        told_ = game;
    }

    // The others are told (three times), then closed.
    void leave();

    State state() const
    {
        return state_;
    }

    bool isHost() const
    {
        return host_;
    }

    uint8_t ownPlayer() const
    {
        return own_;
    }

    bool active(uint8_t player) const
    {
        return player < kPlayers && peers_[player].active;
    }

    // The reliable packets a player has not acknowledged yet.
    size_t waiting(uint8_t player) const
    {
        return active(player) ? peers_[player].waitingCount : 0;
    }

    // The players that went, or came anew at the same address, since the last call: a bit each.
    uint16_t takeGone();

    // The next data packet and its sender; everything else that came is done here. Nothing when none waits. While
    // joining it asks the host again when its time comes.
    struct Received
    {
        Packet packet;
        uint8_t from = 0;
    };

    std::optional<Received> receive(uint32_t nowMs);

    // A data packet to a player or to everyone (kEveryone).
    void send(Packet& packet, uint8_t to, bool reliable, uint32_t nowMs);
    // Every packet waiting too long goes again, the players silent too long go. Call it about each frame.
    void repeat(uint32_t nowMs);

private:
    struct Kept // a reliable packet, one for all its receivers
    {
        Packet packet;
        uint8_t receivers = 0; // 0: free
    };

    struct Waiting
    {
        uint16_t kept = 0;
        uint32_t sentAt = 0;
        uint8_t sendings = 0;
    };

    struct Peer
    {
        bool active = false;
        bool lost = false;        // to be dropped by the next repeat
        bool spoke = false;       // anything but a join came from it
        uint32_t silentSince = 0; // when it was last heard; a new player's lies ahead (kFirstWordWait)
        Address address;
        Address hostAddress;                        // the host's own address as this player uses it
        std::array<uint32_t, kNumbers / 32> seen{}; // a bit for each reliable number received
        std::array<Waiting, kMostWaiting> waiting{};
        size_t waitingCount = 0;
    };

    void open(Datagrams& datagrams, bool host, uint32_t nowMs);
    void sendJoin(uint32_t nowMs);
    void takeFirstTable(const PacketHead& head, std::span<const uint8_t> data, const Address& from, uint32_t nowMs);
    void takeTable(std::span<const uint8_t> data, uint32_t nowMs);
    void takeJoin(std::span<const uint8_t> data, const Address& from, uint32_t nowMs);
    void takeQuestion(std::span<const uint8_t> data, const Address& from);
    void takeAck(Peer& peer, uint16_t number);
    void takeLeft(std::span<const uint8_t> data, uint32_t nowMs);
    // A packet of a known player: true for a data packet to give on.
    bool takeFrom(uint8_t player, const PacketHead& head, std::span<const uint8_t> data, uint32_t nowMs);
    // Whether a reliable number is new from the player; then it counts as received.
    static bool isNew(Peer& peer, uint16_t number);
    void acknowledge(const Address& to, uint16_t number);
    void sendTable(uint32_t nowMs);
    void sendLeft(uint8_t gone, uint8_t to);
    void sendTo(Packet& packet, PacketKind kind, uint8_t to, bool reliable, uint32_t nowMs);
    void keep(uint8_t player, uint16_t kept, uint32_t nowMs);
    uint16_t freeKept();                            // kKept: none
    uint8_t playerAt(const Address& address) const; // kPlayers: nobody
    void add(uint8_t player, const Address& address, uint32_t silentSince);
    void clear(uint8_t player);
    void drop(uint8_t player, uint32_t nowMs);
    uint16_t nextNumber();
    void release(Waiting& waiting);

    Datagrams* datagrams_ = nullptr;
    State state_ = State::Closed;
    bool host_ = false;
    uint8_t own_ = 0;
    uint16_t number_ = 1;
    uint16_t gone_ = 0;
    uint32_t askAgainAt_ = 0;
    uint16_t lastKept_ = 0;
    Address hostAddress_;
    HostedGame told_;
    std::array<Peer, kPlayers> peers_{};
    // Each player's packets waiting are at most kMostWaiting; one to everyone is kept once.
    static constexpr size_t kKept = 1024;
    std::array<Kept, kKept> kept_;
};

} // namespace reborn::net
