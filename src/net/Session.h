// A network game (.claude/docs/network.md): how a player joins the host and gets its mission, what the players tell
// each other while they fly and what each takes of it into its world. The order of the calls:
//
//   the host:     host, then begin(world), World::load, loaded; the flight's frames.
//   a joiner:     join, poll until MissionReady; begin(world), World::loadJoined(mission()), loaded; poll until Flying;
//                 the flight's frames.
//
// `frameStarts` before each frame and `leave` at the end, on both.
#pragma once

#include "core/Types.h"
#include "net/Datagrams.h"
#include "net/ObjectStates.h"
#include "net/Packet.h"
#include "net/Transport.h"
#include "sim/NetworkGame.h"
#include "sim/World.h"

#include <array>
#include <cstddef>
#include <span>
#include <string_view>

namespace reborn::net
{

enum class ControlKind : uint8_t;

class Session final : public sim::NetworkGame
{
public:
    static constexpr size_t kMostTitle = data::Mission::kMaxTitle; // characters sent and kept
    static constexpr uint32_t kHelloAgain = 2000; // ms until a joiner says hello again while no mission comes

    enum class Stage : uint8_t
    {
        Closed,
        Joining,      // a joiner: the host's table or its mission not here yet
        MissionReady, // a joiner: mission() is whole, the world is to be loaded with it
        Loaded,       // a joiner: the world is loaded, the host's objects are coming
        Hosting,      // the host: its port open, its mission not loaded yet
        Flying,
        Ended, // end() says why
    };
    enum class End : uint8_t
    {
        None,
        HostLeft,
        HostLost, // no word of it, or it does not know this player any more
        NoPlace,  // the mission has no flight group for another player, and this player has no such mission file
    };

    // This player the host, its computer's port open: the others may ask in from now on.
    void host(Datagrams& datagrams, uint32_t nowMs);

    // The host's game as one who looks for games is told of it (GameSearch.h), from the flight's first step on.
    void tell(const HostedGame& game)
    {
        transport_.tell(game);
    }

    // This player joins the host at `address`. `own`: its own file of the host's mission, for a host that does not send
    // the flight group (the original); null without one. Its bytes must live until the world is loaded.
    void join(Datagrams& datagrams, const Address& address, const data::Mission* own, uint32_t nowMs);
    // A recorded network game played, as the player who recorded it (data::Mission::networkPlayer): no network, its
    // packets come from the track.
    void play(int32_t player);
    // A joiner before its flight: takes what has come and asks again. Also while the world waits for its objects.
    void poll(uint32_t nowMs);

    // What the host sent (MissionReady).
    const sim::JoinedMission& mission() const
    {
        return mission_;
    }

    // The world of this flight, before its load; the load done: the host's mission is `file` (for its title and the
    // other player's group), a joiner's null.
    void begin(sim::World& world) override;
    void loaded(const data::Mission* file) override;

    void frameStarts(uint32_t nowMs) override
    {
        nowMs_ = nowMs;
    }

    // The others are told, the port is this player's no more.
    void leave();

    Stage stage() const
    {
        return stage_;
    }

    End end() const
    {
        return end_;
    }

    // The others in the game (a joiner counts the host).
    size_t others() const;
    // The host's: this player joined, has the whole world and was told to fly.
    bool flies(uint8_t player) const;

    // The first Su-27 group whose first pilot is another player's; false when the mission has none.
    static bool otherPlayersGroup(const data::Mission& mission, data::MissionFlightGroup& group);

    // sim::NetworkGame.
    bool on() const override
    {
        return on_;
    }

    bool plays() const override
    {
        return plays_;
    }

    bool running() const override
    {
        return running_;
    }

    bool isHost() const override
    {
        return isHost_;
    }

    uint8_t ownPlayer() const override
    {
        return own_;
    }

    void stepBegins() override;
    void frameEnds() override;
    void objectAdded(sim::SimObject& object) override;
    void objectRemoved(const sim::SimObject& object) override;
    void sendMessage(const sim::Message& message) override;
    void wentOff(const sim::SimObject& source) override;
    void damaged(const sim::SimObject& object, int16_t damage, uint16_t fromId) override;
    void damagedAround(const core::fixed::Vector3i& at, const data::Warhead& warhead, uint16_t fromId) override;
    void runwayTaken(size_t slot, int32_t busyUntil) override;
    void targetMarked(const sim::SimObject& object) override;
    void knownSidesChanged(const sim::SimObject& object) override;
    void groundHit(const core::fixed::Vector3i& at, const data::Warhead& warhead, uint16_t fromId) override;
    void packetPlayed(int32_t sender, uint32_t timeMs, std::span<const uint8_t> bytes) override;

private:
    // A packet being filled: the sender's time first, then items.
    struct Outgoing
    {
        Packet packet;
        ByteWriter data{packet.dataRoom()};

        Outgoing() = default;
        Outgoing(const Outgoing&) = delete;
        Outgoing& operator=(const Outgoing&) = delete;
    };

    // How far the host has fed a player that joins: each stage once the player has acknowledged the one before.
    enum class Feed : uint8_t
    {
        None,
        Hello, // it asked for the mission
        Head,  // its head, title, weather and flight group are on their way
        Start, // it is told to load
        Objects,
        Fed,
    };

    struct GroundHit
    {
        core::fixed::Vector3i at{};
        int16_t damage = 0;
        int16_t radius = 0;
        int16_t kind = 0;
        uint16_t fromId = 0;
    };

    // An object whose state came before its time here: it stands until then.
    struct Early
    {
        uint16_t id = 0; // 0: free
        uint32_t until = 0;
    };

    struct Asked
    {
        uint16_t id = 0;
        uint32_t atMs = 0;
    };

    void reset();
    void openFlight();
    void receiveAll();
    void takePacket(std::span<const uint8_t> data, uint8_t from, uint32_t ownMs);
    // The items from `at` on; stops when the mission is ready to load (the rest is kept).
    void takeItems(std::span<const uint8_t> data, size_t at);
    void takeControl(ControlKind kind, ByteReader& in);
    void takeObject(uint16_t id, ByteReader& in);
    void takeMissionPart(ControlKind kind, ByteReader& in);
    void missionStarts();
    void takeContacts(ByteReader& in);
    void newObject(uint16_t id, ByteReader& in);
    void askFor(uint16_t id);
    void setTime(int64_t ms);
    void ping();
    void takePong(uint32_t hostMs);
    void record(uint8_t from, std::span<const uint8_t> bytes);
    void playerGone(uint8_t player);
    void hostGone(End end);
    void giveBackEarly();

    uint32_t simMs() const;
    // The head of an item in `out`, a new packet with the time first when the one there has no room for the longest
    // item.
    ByteWriter& item(Outgoing& out, uint8_t to, bool reliable, uint16_t id);
    ByteWriter& control(Outgoing& out, uint8_t to, bool reliable, ControlKind kind);
    ByteWriter& control(bool reliable, ControlKind kind);
    void send(Outgoing& out, uint8_t to, bool reliable);
    void sendAll();
    void putState(Outgoing& out, uint8_t to, bool reliable, sim::SimObject& object);
    void putGroundHit(ByteWriter& out, const GroundHit& hit);

    void feed(uint8_t player);
    void feedHead(uint8_t player);
    void feedObjects(uint8_t player);
    void sendContacts();

    Transport transport_;
    sim::World* world_ = nullptr;
    ObjectStates states_;
    Stage stage_ = Stage::Closed;
    End end_ = End::None;
    bool on_ = false;
    bool plays_ = false;
    bool running_ = false;
    bool isHost_ = false;
    bool missionHere_ = false;
    uint8_t own_ = 0;
    uint32_t nowMs_ = 0;
    Outgoing reliable_;
    Outgoing quick_;

    // The packet being read.
    uint8_t sender_ = 0;
    int32_t lagSteps_ = 0;

    // The time.
    uint32_t lastPingMs_ = 0; // in the simulation's time
    uint32_t lastClockSentMs_ = 0;
    uint32_t lastSetMs_ = 0;  // of the computer's clock
    uint32_t lastStates_ = 0; // the step the states last went at

    // A joiner.
    uint32_t helloAtMs_ = 0;
    bool said_ = false;
    const data::Mission* ownFile_ = nullptr;
    sim::JoinedMission mission_;
    data::WeatherRecord weather_{};
    std::array<char, kMostTitle> title_{};
    std::array<uint8_t, data::Mission::kMaxWaypoints * sizeof(data::WaypointRecord)> route_{};
    uint32_t waypointsHere_ = 0; // a bit each
    bool groupHere_ = false;
    std::array<uint8_t, kPacketBytes> rest_{}; // of the packet that said the mission starts
    size_t restSize_ = 0;

    // The host.
    std::array<Feed, kPlayers> feeds_{};
    uint16_t takesGroups_ = 0; // the players that take the flight group from here, a bit each
    std::string_view fileTitle_;
    data::MissionFlightGroup otherGroup_{};
    bool hasOtherGroup_ = false;
    static constexpr size_t kMostGroundHits = 4096;
    std::array<GroundHit, kMostGroundHits> groundHits_;
    size_t groundHitCount_ = 0;
    std::array<uint32_t, 2> contactsAt_{}; // the steps every contact is told again at (0: not)

    std::array<Early, 64> early_{};
    std::array<Asked, 16> asked_{};
    size_t nextAsked_ = 0;
};

} // namespace reborn::net
