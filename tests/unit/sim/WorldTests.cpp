// sim's world without the game: the object list (ids, their table, the two lists, removing), the messages, the events
// by their time, the clock, the step's order with objects of the test's own, the stations and the airfields; every
// platform. The game's own data and missions: WorldGameTests.cpp (with the game).
#include "sim/World.h"

#include "unit/Test.h"

#include <array>
#include <cstdint>
#include <new>

using namespace reborn;
using namespace reborn::sim;

namespace
{
// What the probes did, in order: a letter per call (s step, o older step, f 128 Hz step, r a message) and the probe's
// number.
struct Log
{
    std::array<char, 256> text{};
    size_t size = 0;

    void add(char what, int number)
    {
        if (size + 2 <= text.size())
        {
            text[size++] = what;
            text[size++] = static_cast<char>('0' + number);
        }
    }
    bool is(const char* expected) const
    {
        size_t i = 0;
        for (; expected[i] != '\0'; ++i)
        {
            if (i >= size || text[i] != expected[i])
            {
                return false;
            }
        }
        return i == size;
    }
};

Log gLog;

class Probe final : public SimObject
{
public:
    explicit Probe(int probeNumber, uint32_t objectFlags = kObjectSteps) : number(probeNumber)
    {
        flags = objectFlags;
    }

    StepResult step(World& world) override
    {
        gLog.add('s', number);
        if (spawn != nullptr)
        {
            world.objects.add(*spawn);
            spawn = nullptr;
        }
        if (send)
        {
            world.messages.send({id, MessageQueue::kEveryObject, 7, static_cast<int16_t>(number)});
            send = false;
        }
        return result;
    }
    void oldStep(World&) override
    {
        gLog.add('o', number);
    }
    void flightModelStep(World&) override
    {
        gLog.add('f', number);
    }
    void receive(World&, const Message& message) override
    {
        gLog.add('r', number);
        lastMessage = message;
    }

    int number;
    StepResult result = StepResult::Going;
    Probe* spawn = nullptr;
    bool send = false;
    Message lastMessage{};
};

class Countdown final : public Event
{
public:
    uint32_t run(World&) override
    {
        gLog.add('e', number);
        return again;
    }
    EventType type() const override
    {
        return kind;
    }

    int number = 0;
    uint32_t again = 0;
    EventType kind = EventType::Failure;
};

// The game's data of nothing: every table 0 (the world without the game).
GameData& emptyGame()
{
    static GameData game;
    return game;
}

World& freshWorld(data::MissionVersion version)
{
    static World* world = nullptr;
    if (world != nullptr)
    {
        world->~World();
        world = new (world) World(emptyGame());
    }
    else
    {
        world = new World(emptyGame());
    }
    world->version = version;
    gLog = Log();
    return *world;
}
} // namespace

TEST_CASE("object list: ids, buckets, the two lists, removing")
{
    ObjectList list;
    Probe a(1);
    Probe b(2, 0); // never steps: the other list
    Probe c(3, kObjectFlightModel);
    list.add(a);
    list.add(b);
    list.add(c);
    CHECK(a.id == 1);
    CHECK(b.id == 2);
    CHECK(c.id == 3);
    CHECK((a.flags & kObjectAlive) != 0);
    CHECK(list.first() == &c); // the last added first
    CHECK(c.next() == &a);
    CHECK(a.next() == nullptr);
    CHECK(list.firstStill() == &b);
    CHECK(list.count() == 2);
    CHECK(list.find(2) == &b);
    CHECK(list.find(4) == nullptr);
    CHECK(ObjectList::bucketOf(0x0102) == 0x03);
    CHECK(ObjectList::bucketOf(0xFF01) == 0x00); // the shift arithmetic: 0xFFFF + 1

    a.health = 50;
    a.flags |= 0x7;
    list.remove(a);
    CHECK(a.id == 0);
    CHECK(a.health == 0);
    CHECK((a.flags & (kObjectAlive | 0xFF)) == 0);
    CHECK(list.first() == &c);
    CHECK(c.next() == nullptr);
    CHECK(list.find(1) == nullptr);
    CHECK(list.find(3) == &c);

    c.flags |= kObjectNotRemovable;
    list.remove(c);
    CHECK(c.id == 3);
    CHECK(list.find(3) == &c);
}

TEST_CASE("object list: ids wrap at 12 bits; two in one bucket")
{
    ObjectList list;
    Probe a(1);
    Probe b(2);
    for (int i = 0; i < 0xFF; ++i) // ids 1..0xFF given and taken back
    {
        list.add(a);
        list.remove(a);
    }
    list.add(a);
    list.add(b);
    CHECK(a.id == 0x100);
    CHECK(b.id == 0x101);
    list.remove(b);
    for (int i = 0x102; i <= 0x1000; ++i)
    {
        list.add(b);
        list.remove(b);
    }
    list.add(b);
    CHECK(b.id == 1); // 0x1001 & 0xFFF
    CHECK(list.added() == 0x1001u);
    // ids 1 and 0x100 in one bucket: (1 + 0x100) & 0xFF
    CHECK(ObjectList::bucketOf(1) == ObjectList::bucketOf(0x100));
    CHECK(list.find(1) == &b);
    CHECK(list.find(0x100) == &a);
    list.remove(b);
    CHECK(list.find(0x100) == &a);
    CHECK(list.find(1) == nullptr);
}

TEST_CASE("events: by their time, a new one before those of its time, a delay below 0 last")
{
    World& world = freshWorld(data::MissionVersion::FM15);
    world.clock = 100;
    std::array<Countdown, 4> events{};
    for (int i = 0; i < 4; ++i)
    {
        events[static_cast<size_t>(i)].number = i;
    }
    world.events.schedule(events[0], 5, world.clock);
    world.events.schedule(events[1], 2, world.clock);
    world.events.schedule(events[2], 5, world.clock);           // before 0: the same time
    world.events.schedule(events[3], 0xFFFFFFFFu, world.clock); // "-1": the largest delay
    CHECK(world.events.first() == &events[1]);
    CHECK(world.events.firstDue() == 102u);
    CHECK_FALSE(world.events.missionPending());
    events[3].kind = EventType::FlightGroup;
    CHECK(world.events.missionPending());

    world.clock = 104;
    world.events.runDue(world);
    CHECK(gLog.is("e1"));
    world.clock = 105;
    events[0].again = 3;
    world.events.runDue(world);
    CHECK(gLog.is("e1e2e0"));
    CHECK(world.events.first() == &events[0]);
    CHECK(events[0].due() == 108u);
}

TEST_CASE("world: the clock through milliseconds, to a whole 1/8 s")
{
    World& world = freshWorld(data::MissionVersion::FM10);
    world.setClock(739200);
    CHECK(world.clock == 739200u);
    world.setClock(739201);
    CHECK(world.clock == 739200u);
    world.setClock(3);
    CHECK(world.clock == 2u);
    world.setClock(0);
    CHECK(world.clock == 0u);
}

TEST_CASE("world: an older mode's step in the original's order")
{
    World& world = freshWorld(data::MissionVersion::FM10);
    Probe first(1, kObjectSteps | kObjectFlightModel);
    Probe second(2, kObjectSteps);
    Probe made(3, kObjectSteps | kObjectFlightModel);
    world.objects.add(first);
    world.objects.add(second); // list: second, first
    second.spawn = &made;
    first.send = true;
    first.result = StepResult::Finished;
    Countdown event;
    event.number = 9;
    world.events.schedule(event, 0, world.clock);
    world.step();
    // the event; the list from its head; the one made during it; the finished removed; the message to every object;
    // the older step of the objects with the flight model; no 128 Hz steps below FM12.
    CHECK(gLog.is("e9s2s1s3r3r2o3"));
    CHECK(world.objects.find(first.id) == nullptr);
    CHECK(first.id == 0);
    CHECK(made.lastMessage.kind == 7);
    CHECK(made.lastMessage.arg == 1);
    CHECK(world.clock == 1u);
    CHECK(world.fmStepsDue == 8);
    CHECK(world.fmStepsLeft == 0);
}

TEST_CASE("world: FM15's 128 Hz steps split around the objects' step")
{
    World& world = freshWorld(data::MissionVersion::FM15);
    world.split = 3;
    Probe aircraft(1, kObjectSteps | kObjectFlightModel);
    world.objects.add(aircraft);
    world.step();
    // the first step: none before (none due yet), 8 - 3 = 5 due before the next, the other 3 now
    CHECK(gLog.is("s1f1f1f1"));
    CHECK(world.fmStepsDue == 5);
    CHECK(world.fmStepsLeft == 0);
    gLog = Log();
    world.step();
    CHECK(gLog.is("f1f1f1f1f1s1f1f1f1"));
}

TEST_CASE("world: no object left: the clock jumps to the mission's next event, or the end code 8")
{
    World& world = freshWorld(data::MissionVersion::FM10);
    world.clock = 10;
    Countdown group;
    group.kind = EventType::FlightGroup;
    world.events.schedule(group, 50, world.clock);
    world.beginFrame();
    CHECK(world.clock == 59u); // the step before it
    CHECK(world.flightEnd == kFlightOn);

    World& empty = freshWorld(data::MissionVersion::FM10);
    empty.beginFrame();
    CHECK(empty.flightEnd == kFlightMissionDone);
}

TEST_CASE("stations: loaded from the extra values, emptied as their category leaves them")
{
    data::SimTables tables{};
    tables.weaponTypes[1] = {true, 0x100, 0, 0x5, 0x6, 0x6, 0};    // a gun
    tables.weaponTypes[2] = {true, 0x200, 4, 0x10, 0x10, 0x10, 0}; // a bomb whose shot is the pylon's
    tables.weaponTypes[3] = {true, 0x400, 9, 0, 0, 0, 0};          // a missile
    tables.weaponTypes[4] = {true, 0x500, 2, 0, 0, 0, 0};          // another category
    Stations stations;
    std::array<uint32_t, Stations::kCount> extra{};
    extra[0] = 0x10096; // the gun, 150 rounds
    extra[1] = 0x20000; // a bomb station, empty
    extra[2] = 0x30002; // two missiles
    extra[3] = 0x30000; // missiles, empty
    extra[4] = 0x40000; // the other category, empty: kept
    REQUIRE(stations.load(extra, tables));
    CHECK(stations.station[0].weapon == 1);
    CHECK(stations.station[0].count == 150);
    CHECK(stations.station[1].weapon == -1);
    CHECK(stations.station[2].weapon == 3);
    CHECK(stations.station[3].weapon == -1);
    CHECK(stations.station[4].weapon == 4);
    CHECK(stations.emptied == 0x0A);
    CHECK(stations.storesDrag(12, tables) == 2 * 9);
    CHECK(stations.storesDrag(2, tables) == 0);

    extra[0] = 0x00000; // no weapon type: nothing
    extra[5] = 0x10000;
    REQUIRE(stations.load(extra, tables));
    CHECK(stations.station[0].weapon == -1);
    CHECK(stations.station[5].weapon == 1); // a gun whose shot is not its pylon's: kept
    CHECK(stations.emptied == 0x0A);

    extra[6] = 0x460001; // past the table: the original's fatal error 6
    CHECK_FALSE(stations.load(extra, tables));
}

TEST_CASE("airfields: the nearest, a near one at once")
{
    data::SimTables tables{};
    tables.airfields[0].position = {0, 0, 0};
    tables.airfields[1].position = {100000, 0, 0};
    tables.airfields[2].position = {130000, 0, 0};
    tables.airfields[3].position = {1000000, 0, 0};
    tables.airfields[4].position = {1000000, 0, 0};
    tables.airfields[5].position = {1000000, 0, 0};
    tables.olderAirfield.position = {5, 6, 7};
    Airfields airfields;
    airfields.reset(tables);
    CHECK(airfields.nearest({120000, 0, 0}) == 1); // near enough: taken though slot 2 is nearer
    CHECK(airfields.nearest({180000, 0, 0}) == 2); // none near enough: the nearest
    CHECK(airfields.nearest({-80000, 0, 0}) == 0);
    airfields.useOlderAirfield(tables);
    CHECK(airfields.slot(5).position.z == 7);
}
