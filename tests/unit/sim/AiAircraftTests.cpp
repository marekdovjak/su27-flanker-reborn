// sim's aircraft without the game: a flight's links (its top leader, its tail, a wingman, leaving the flight, a split,
// its place), the messages to a flight and an AI's answers to some, and the AI aircraft's older and 128 Hz moves on
// hand-worked values; every platform. The AI's routines against the original's
// own: tests/unit/fsimcode/AiOriginalTests.cpp (Windows x86); its flights against the references: the sim-* tests.
#include "sim/AiAircraft.h"
#include "sim/Sensors.h"
#include "sim/World.h"

#include "unit/Test.h"

#include <array>
#include <cstdint>
#include <new>

using namespace reborn;
using namespace reborn::core::fixed;
using namespace reborn::sim;

namespace
{
GameData& emptyGame()
{
    static GameData& game = *new GameData(); // (large: on the heap)

    return game;
}

// An aircraft on the heap, deleted at the end of its scope (std::make_unique is not in the freestanding headers of
// compiler A's Symbian build).
class OwnedAircraft
{
public:
    OwnedAircraft() : aircraft_(new AiAircraft()) {}
    ~OwnedAircraft()
    {
        delete aircraft_;
    }

    OwnedAircraft(const OwnedAircraft&) = delete;
    OwnedAircraft& operator=(const OwnedAircraft&) = delete;

    AiAircraft* operator->() const
    {
        return aircraft_;
    }

private:
    AiAircraft* aircraft_;
};

// A world of its own with an AI store of its own (the store reset after the world is made again).
World& freshWorld()
{
    static World* world = nullptr;
    static AiStore* store = nullptr;

    if (world != nullptr)
    {
        world->~World();
        world = new (world) World(emptyGame());
    }
    else
    {
        world = new World(emptyGame());
        store = new AiStore();
    }

    store->reset();
    world->aiStore = store;

    return *world;
}

// A flight of three in the world: first leads second, second leads third, the tail the third.
struct Flight
{
    AiAircraft* first = nullptr;
    AiAircraft* second = nullptr;
    AiAircraft* third = nullptr;
};

Flight flightOfThree(World& world)
{
    Flight f{world.newAiAircraft(), world.newAiAircraft(), world.newAiAircraft()};

    for (AiAircraft* a : {f.first, f.second, f.third})
    {
        a->flags = kObjectAircraft | kObjectMovingParts;
        a->flightFlags = kFlightCanLead | kFlightJoined;
        world.objects.add(*a);
    }

    f.second->leader = f.first;
    f.third->leader = f.second;
    f.first->tailId = static_cast<int16_t>(f.third->id);

    return f;
}
} // namespace

TEST_CASE("aircraft: a flight's top leader, its tail and each one's wingman")
{
    World& world = freshWorld();
    const Flight f = flightOfThree(world);

    CHECK(f.third->topLeader() == f.first);
    CHECK(f.first->topLeader() == f.first);
    CHECK(f.second->flightTail(world) == f.third);
    CHECK(f.first->wingman(world) == f.second);
    CHECK(f.second->wingman(world) == f.third);
    CHECK(f.third->wingman(world) == nullptr);
}

TEST_CASE("aircraft: leaving the flight: the tail goes, one before it tells its wingman to take the lead")
{
    World& world = freshWorld();
    const Flight f = flightOfThree(world);

    // The second is not the tail: its wingman is told (the message 0xC), nothing else changes.
    f.second->leaveFlight(world);
    REQUIRE(!world.messages.empty());

    const Message told = world.messages.take();

    CHECK(told.from == f.second->id);
    CHECK(told.to == f.third->id);
    CHECK(told.kind == kMessageTakeTheLead);
    CHECK(f.third->leader == f.second);

    // The tail goes: the flight's tail is its leader now.
    f.third->leaveFlight(world);
    CHECK(f.third->leader == nullptr);
    CHECK((f.third->flightFlags & (kFlightCanLead | kFlightJoined)) == 0);
    CHECK(f.first->tailId == static_cast<int16_t>(f.second->id));

    // The new tail goes, the one left alone: no tail, no lead.
    f.second->leaveFlight(world);
    CHECK(f.second->leader == nullptr);
    CHECK(f.first->tailId == 0);
    CHECK((f.first->flightFlags & (kFlightCanLead | kFlightJoined)) == 0);
}

TEST_CASE("aircraft: the top leader detached: its wingman leads the rest")
{
    World& world = freshWorld();
    const Flight f = flightOfThree(world);

    f.first->detach(world, 0);
    CHECK(f.second->leader == nullptr);
    CHECK(f.second->tailId == static_cast<int16_t>(f.third->id));
    CHECK((f.second->flightFlags & kFlightJoined) == 0);
    CHECK((f.second->flightFlags & kFlightCanLead) != 0);
    CHECK(f.third->topLeader() == f.second);
    CHECK((f.first->flightFlags & kFlightCanLead) == 0);
}

TEST_CASE("aircraft: a flight's places, its followers told one by one, the flight told from its tail")
{
    World& world = freshWorld();
    const Flight f = flightOfThree(world);

    CHECK(f.first->flightPosition() == 1);
    CHECK(f.second->flightPosition() == 2);
    CHECK(f.third->flightPosition() == 3);

    // The followers: the first tells the second, then the second the third (taken the last sent first).
    CHECK(f.first->tellFollowers(world, kMessageRejoin, 0));
    REQUIRE(!world.messages.empty());

    Message told = world.messages.take();

    CHECK(told.from == f.second->id);
    CHECK(told.to == f.third->id);
    CHECK(told.kind == kMessageRejoin);
    REQUIRE(!world.messages.empty());
    told = world.messages.take();
    CHECK(told.from == f.first->id);
    CHECK(told.to == f.second->id);
    CHECK(world.messages.empty());
    CHECK_FALSE(f.third->tellFollowers(world, kMessageRejoin, 0));

    // The flight: the first member from the tail up that answers (joined), never the teller.
    CHECK(f.first->tellFlight(world, kMessageOrderRoute, 0));
    REQUIRE(!world.messages.empty());
    told = world.messages.take();
    CHECK(told.to == f.third->id);
    CHECK(told.kind == kMessageOrderRoute);
    f.third->flightFlags = static_cast<uint16_t>(f.third->flightFlags & ~kFlightJoined);
    CHECK(f.first->tellFlight(world, kMessageOrderRoute, 0));
    CHECK(world.messages.take().to == f.second->id);
    f.second->flightFlags = static_cast<uint16_t>(f.second->flightFlags & ~kFlightJoined);
    CHECK_FALSE(f.first->tellFlight(world, kMessageOrderRoute, 0));
}

TEST_CASE("aircraft: a flight split: the second leaves with its wingman, the top leader alone leads no more")
{
    World& world = freshWorld();
    const Flight f = flightOfThree(world);

    f.second->split(world, 0);
    CHECK(f.second->leader == nullptr);
    CHECK(f.second->tailId == f.third->id);
    CHECK((f.second->flightFlags & kFlightJoined) == 0);
    CHECK(f.third->topLeader() == f.second);
    CHECK(f.first->tailId == 0);
    CHECK((f.first->flightFlags & kFlightCanLead) == 0);
}

TEST_CASE("AI aircraft: the flight's messages: close formation, rejoin, break off")
{
    World& world = freshWorld();
    const Flight f = flightOfThree(world);
    AiAircraft& a = *f.third;

    a.pose.position.y = 1000; // flying (the type's ground height 0)
    a.mode = kAiRoute;
    a.receive(world, Message{f.first->id, a.id, kMessageCloseFormation, 0});
    CHECK((a.flightFlags & kFlightClose) != 0);
    a.receive(world, Message{f.first->id, a.id, kMessageCloseFormation, 0});
    CHECK((a.flightFlags & kFlightClose) == 0);

    // Rejoin: not joined, flying: the formation, joined.
    a.flightFlags = kFlightFree;
    a.receive(world, Message{f.first->id, a.id, kMessageRejoin, 0});
    CHECK(a.mode == kAiFormation);
    CHECK((a.flightFlags & kFlightJoined) != 0);
    CHECK((a.flightFlags & kFlightFree) == 0);

    // Break off: free, the formation's break with the route ordered.
    a.receive(world, Message{f.first->id, a.id, kMessageOrderBugout, 0});
    CHECK((a.flightFlags & kFlightFree) != 0);
    CHECK((a.flightFlags & kFlightOrderRoute) != 0);
    CHECK(a.phase == 4);

    // Ordered once: a second order does nothing.
    a.phase = 2;
    a.receive(world, Message{f.first->id, a.id, kMessageOrderRoute, 0});
    CHECK(a.phase == 2);
}

TEST_CASE("AI aircraft: told it is destroyed: it falls, its wingman is told to lead")
{
    World& world = freshWorld();
    const Flight f = flightOfThree(world);
    data::AircraftTypeData& type = emptyGame().tables.aircraftTypes[0];
    std::array<Waypoint, 1> route{};

    f.second->route = route.data();
    f.third->route = route.data();
    f.second->flags |= 0xFF;
    f.second->decoyIn = 7;
    f.second->target.set(f.first);
    f.second->receive(world, {0, f.second->id, kMessageDestroyed, 0});
    CHECK((f.second->flags & 0xFF) == 0xF0);
    CHECK(f.second->decoyIn == 0);
    CHECK(f.second->target.get() == nullptr);
    CHECK(f.first->holds == 0);
    CHECK(f.second->mode == kAiDestroyed);
    CHECK((f.second->flightFlags & kFlightPilotOut) == 0);
    REQUIRE(!world.messages.empty());

    const Message told = world.messages.take();

    CHECK(told.to == f.third->id);
    CHECK(told.kind == kMessageTakeTheLead);
    CHECK(world.messages.empty());

    // A type whose pilot ejects; the tail leaves its flight at once.
    type.flags = 0x10;
    f.third->receive(world, {0, f.third->id, kMessageDestroyed, 0});
    type.flags = 0;
    CHECK((f.third->flightFlags & kFlightPilotOut) != 0);
    CHECK(f.third->leader == nullptr);
    CHECK(f.third->mode == kAiDestroyed);
}

TEST_CASE("AI aircraft: the older move: the position on by the velocity, the rates eased, the nose pitched")
{
    World& world = freshWorld();
    OwnedAircraft a;

    a->pose.axes = identityAxes();
    a->pose.position = {1000, 2000, 3000};
    a->velocity = {10, -20, 30};
    a->rates = {0, 0, 0};
    a->wantedRates = {0, 1, 8}; // no roll; the yaw's half 0 takes the wanted at once; the pitch's half 4
    a->oldStep(world);
    CHECK(a->pose.position.x == 1010);
    CHECK(a->pose.position.y == 1980);
    CHECK(a->pose.position.z == 3030);
    CHECK(a->rates.x == 0);
    CHECK(a->rates.y == 1);
    CHECK(a->rates.z == 4);

    // The nose: the up axis' 4/0x4000 added (the pitch), the side axis' -1/0x4000 (the yaw); made orthonormal, the
    // yaw's -1 rounds to -2 (the orthonormalisation agrees with the original's, AiOriginalTests.cpp).
    CHECK(a->pose.axes.axis[0].y == 4);
    CHECK(a->pose.axes.axis[0].z == -2);
}

TEST_CASE("AI aircraft: the 128 Hz move: the fine position on by the velocity, the pose from the fine one")
{
    World& world = freshWorld();
    OwnedAircraft a;

    a->pose.axes = identityAxes();

    for (size_t i = 0; i < 3; ++i)
    {
        a->poseFine.axes.axis[i] = toFine(a->pose.axes.axis[i]);
    }

    a->poseFine.position = positionToFine({1000, 2000, 3000});
    a->velocity = {8, 16, -24};
    a->flightModelStep(world);
    CHECK(a->poseFine.position.x == 8000 + 8);
    CHECK(a->poseFine.position.y == 16000 + 16);
    CHECK(a->poseFine.position.z == 24000 - 24);
    CHECK(a->pose.position.x == 1001);
    CHECK(a->pose.position.y == 2002);
    CHECK(a->pose.position.z == 2997);
    CHECK(a->pose.axes.axis[0].x == kOne14);
    CHECK(a->pose.axes.axis[1].y == kOne14);
}

TEST_CASE("AI aircraft: a radar's lock: an FM10 file draws its answer's chance, a wingman passes it to its leader")
{
    World& world = freshWorld();
    const Flight f = flightOfThree(world);

    f.first->pose.position.y = 10000;
    f.second->pose.position.y = 10000;
    f.first->skillShift = 0;
    f.first->flightFlags = kFlightCanLead; // a top leader is not joined

    const Message locked{500, 1, kMessageLocked, 0};

    world.random.seed(0x1234);

    const uint32_t before = world.random.state();

    world.version = data::MissionVersion::FM15;
    f.first->receive(world, locked);
    CHECK(world.random.state() == before);

    // One draw, the leader's, whoever of the flight is locked.
    world.version = data::MissionVersion::FM10;

    core::random::SimRandom expected(0x1234);

    expected.draw(1);
    f.first->receive(world, locked);
    CHECK(world.random.state() == expected.state());
    expected.draw(1);
    f.second->flightFlags = static_cast<uint16_t>(f.second->flightFlags | kFlightJoined);
    f.second->receive(world, locked);
    CHECK(world.random.state() == expected.state());

    // On the ground a wingman passes nothing on.
    f.second->pose.position.y = -100000;
    f.second->receive(world, locked);
    CHECK(world.random.state() == expected.state());
}
