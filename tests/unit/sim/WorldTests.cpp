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
    static GameData& game = *new GameData(); // (large: on the heap)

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

// A listener that keeps the speed each step saw after it and pushes the pause key after the first.
class SpeedListener final : public FrameListener
{
public:
    bool afterStep(World& world) override
    {
        speeds[count++] = world.frameClock.speed;

        if (count == 1)
        {
            world.keyQueue.push(kKeyS);
        }

        return count < stopAfter;
    }

    std::array<uint16_t, 8> speeds{};
    size_t count = 0;
    size_t stopAfter = 8;
};

// The pacing's levels for the tests: the period 31 + 8 a level, spare 10 + the level, times 2.
std::array<data::FrameLevel, data::kFrameLevels> testLevels()
{
    std::array<data::FrameLevel, data::kFrameLevels> levels{};

    for (size_t i = 0; i < levels.size(); ++i)
    {
        levels[i] = {static_cast<int32_t>(31 + 8 * i), static_cast<int32_t>(10 + i), 2};
    }

    return levels;
}

TEST_CASE("frame clock: the time in ms, the steps and the 1/128 s part it reaches")
{
    FrameClock clock;

    CHECK(clock.set(739200) == 739200u);
    CHECK(clock.timeMs == 46200000);
    CHECK(clock.part == 0);
    clock.advance(80); // 46200080 ms: 5913610 128ths
    CHECK(clock.steps == 739201u);
    CHECK(clock.part == 2);
    clock.advance(44);
    CHECK(clock.steps == 739201u);
    CHECK(clock.part == 7);
    clock.advance(1);
    CHECK(clock.steps == 739202u);
    CHECK(clock.part == 0);

    // set's slip: through whole 1/8 s, an even step
    CHECK(clock.set(739201) == 739200u);
    CHECK(clock.timeMs == 46200062);
    CHECK(clock.part == 0);
    CHECK(clock.firstMsOfStep(739201) == 46200063);
    CHECK(clock.stepStartMs(739201) == 46200062);

    // the files below FM15: no part, the drawn poses up to 20 ms ahead
    clock.predict = true;
    clock.set(10);
    clock.advance(12);
    CHECK(clock.steps == 10u);
    CHECK(clock.part == 0);
    CHECK(clock.predictAheadMs == 12);
    clock.advance(30);
    CHECK(clock.predictAheadMs == 20);
}

TEST_CASE("frame clock: the pictures' pacing, a late picture, the speed, fast time")
{
    FrameClock clock;

    clock.setTables(testLevels(), 1000);
    clock.resume();
    CHECK(clock.level == 5);
    CHECK(clock.speed == 1);
    CHECK(clock.pace(1000) == 71); // the first: due a period from now
    CHECK(clock.nextDueMs == 1071u);
    CHECK(clock.present(1050) == 21u); // early: more than the spare 15 ms left once
    CHECK(clock.quietPictures == 1);
    CHECK(clock.pace(1071) == 71);
    CHECK(clock.present(1150) == 0u); // 8 ms late: a level slower, the lateness kept
    CHECK(clock.level == 6);
    CHECK(clock.lateness == 8);
    CHECK(clock.advanceLatenessMs() == 8); // the next frame's time stands 8 ms past its due moment
    CHECK(clock.pace(1150) == 79 + 8);
    CHECK(clock.nextDueMs == 1142u + 79 + 8);
    CHECK(clock.lateness == 0);
    CHECK(clock.advanceLatenessMs() == 0);

    // more than `times` (2) pictures in a row with spare time: a level faster
    clock.present(clock.nextDueMs - 50);
    clock.present(clock.nextDueMs - 50);
    clock.present(clock.nextDueMs - 50);
    CHECK(clock.level == 5);

    // a lateness of more than a second counts as one; stopped, none
    clock.lateness = 5000;
    CHECK(clock.advanceLatenessMs() == 1000);
    CHECK(clock.pace(2000) == 71 + 1000);
    clock.speed = 0;
    clock.lateness = 300;
    CHECK(clock.advanceLatenessMs() == 0);
    CHECK(clock.pace(2100) == 0);

    // at four times the speed the lateness is a quarter of it in the wall clock's ms
    clock.speed = 4;
    clock.lateness = 200;
    CHECK(clock.advanceLatenessMs() == 50);
    clock.lateness = 0;

    // the time set: the next picture due a period after the next pacing
    clock.speed = 1;
    clock.set(16);
    CHECK(clock.pace(5000) == 71);
    CHECK(clock.nextDueMs == 5000u + 71 + 71);

    // Ctrl+A doubles up to 4 more a time, not from level 15; S stops or goes back to the normal speed
    clock.accelerate();
    CHECK(clock.speed == 2);
    clock.accelerate();
    clock.accelerate();
    clock.accelerate();
    CHECK(clock.speed == 12);
    clock.setLevel(15);
    clock.accelerate();
    CHECK(clock.speed == 12);
    clock.togglePause();
    CHECK(clock.speed == 1);
    clock.togglePause();
    CHECK(clock.speed == 0);
    clock.togglePause();
    CHECK(clock.speed == 1);
    clock.setLevel(40);
    CHECK(clock.level == 17);
    clock.setLevel(-1);
    CHECK(clock.level == 0);

    // the window left: stopped, the speed kept
    clock.speed = 4;
    clock.pause();
    CHECK(clock.speed == 0);
    clock.resumeAfterPause();
    CHECK(clock.speed == 4);

    // fast time: its own advance, a second more while the pictures keep up; the level stays
    clock.fastTime = true;
    CHECK(clock.pace(9000) == 2000);
    clock.lateness = 1200;
    CHECK(clock.pace(9100) == 1000);
    clock.setLevel(3);
    CHECK(clock.level == 0);
}

TEST_CASE("frame clock: the window's next picture moved onto the nearest step's moment")
{
    FrameClock clock;

    clock.setTables(testLevels(), 1000);
    clock.resume();
    clock.advance(clock.pace(1000)); // the first: 71 ms, due at 1071
    CHECK(clock.timeMs == 71);
    clock.present(1050);

    // By the period the next picture's time is 142; the nearest step's first ms 125 (step 2; 188 is farther than half
    // a period): due 17 ms sooner, its advance 17 ms shorter, the next one a period after it.
    clock.alignNextToStep();
    CHECK(clock.alignMs == -17);
    CHECK(clock.nextDueMs == 1054u);
    CHECK(clock.pace(1054) == 54);
    CHECK(clock.alignMs == 0);
    clock.advance(54);
    CHECK(clock.timeMs == 125);
    CHECK(clock.steps == 2);
    CHECK(clock.part == 0);
    CHECK(clock.nextDueMs == 1054u + 71);

    // The next: 196 by the period, step 3's 188 is 8 ms sooner.
    clock.present(1100);
    clock.alignNextToStep();
    CHECK(clock.alignMs == -8);

    // Not at another speed, nor in fast time: as the original paces.
    clock.alignMs = 0;
    clock.speed = 2;
    clock.alignNextToStep();
    CHECK(clock.alignMs == 0);
    clock.speed = 1;
    clock.fastTime = true;
    clock.alignNextToStep();
    CHECK(clock.alignMs == 0);
}

TEST_CASE("world: a frame runs the steps its time reaches, the 128 Hz steps by the clock's part")
{
    World& world = freshWorld(data::MissionVersion::FM15);

    world.forcedSplit = LoadOptions::kSplitFromClock;
    world.setClock(0);

    Probe aircraft(1, kObjectSteps | kObjectFlightModel);

    world.objects.add(aircraft);
    CHECK(world.runFrame(70) == FrameEnd::Going); // 70 ms: step 1, part 0
    CHECK(gLog.is("s1"));
    CHECK(world.clock == 1u);
    gLog = Log();
    world.runFrame(10); // 80 ms: part 2, no new step: the 128 Hz steps up to it
    CHECK(gLog.is("f1f1"));
    CHECK(world.split == 2);
    gLog = Log();
    world.runFrame(20); // 100 ms: part 4
    CHECK(gLog.is("f1f1"));
    gLog = Log();
    world.runFrame(-5); // back in the part: nothing
    CHECK(gLog.is(""));
    gLog = Log();
    world.runFrame(45); // 140 ms: step 2, part 1: the rest of the 8 before its objects, 1 after
    CHECK(gLog.is("f1f1f1f1s1f1"));
    CHECK(world.fmStepsDue == 7);
    gLog = Log();
    world.runFrame(200); // a late picture, 340 ms: steps 3..5 at once, each with the part 3
    CHECK(gLog.is("f1f1f1f1f1f1f1s1f1f1f1f1f1f1f1f1s1f1f1f1f1f1f1f1f1s1f1f1f1"));
    CHECK(world.clock == 5u);

    // forced: the part whatever the time
    world.forcedSplit = 6;
    gLog = Log();
    world.runFrame(60); // 400 ms: step 6
    CHECK(gLog.is("f1f1f1f1f1s1f1f1f1f1f1f1"));
}

TEST_CASE("world: the frame's keys read before each step; the listener stops the frame")
{
    World& world = freshWorld(data::MissionVersion::FM15);

    world.setClock(0);
    world.frameClock.speed = 1;

    Probe aircraft(1, kObjectSteps | kObjectFlightModel);

    world.objects.add(aircraft);

    SpeedListener listener;

    listener.stopAfter = 2;

    // four steps due; the pause key the listener pushes after the first is read before the second; it stops after two
    CHECK(world.runFrame(260, &listener) == FrameEnd::Stopped);
    CHECK(listener.count == 2);
    CHECK(listener.speeds[0] == 1);
    CHECK(listener.speeds[1] == 0);
    CHECK(world.clock == 2u);

    // a full key queue drops the key pushed into it
    KeyQueue queue;

    for (uint8_t key = 1; key <= KeyQueue::kSlots; ++key)
    {
        queue.push(key);
    }

    for (uint8_t key = 1; key < KeyQueue::kSlots; ++key)
    {
        CHECK(queue.pop() == key);
    }

    CHECK(queue.pop() == 0);
    CHECK(queue.empty());
}

TEST_CASE("world: the rates as parameters: the split follows the flight model's sub-steps")
{
    static World* world = nullptr;

    if (world == nullptr)
    {
        world = new World(emptyGame(), SimRates{16, 4});
    }

    world->version = data::MissionVersion::FM15;
    world->forcedSplit = 1;
    gLog = Log();

    Probe aircraft(1, kObjectSteps | kObjectFlightModel);

    world->objects.add(aircraft);
    world->runFrame(70);
    world->runFrame(62);
    CHECK(gLog.is("s1f1f1f1f1s1f1"));
    world->objects.remove(aircraft);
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

TEST_CASE("world: a frame's end: a crash or an ejection lets the flight go on, a quit and a track's end do not")
{
    World& world = freshWorld(data::MissionVersion::FM10);

    for (const int32_t code :
         {kFlightCrashed, kFlightCollided, kFlightEjected, kFlightMidAir, kFlightMissionDone, kFlightEnd9})
    {
        world.flightEnd = code;
        CHECK_FALSE(world.endFrame());
        CHECK(world.flightEnd == kFlightOn);
    }

    for (const int32_t code : {kFlightQuit, kFlightTrackEnded})
    {
        world.flightEnd = code;
        CHECK(world.endFrame());
        CHECK(world.flightEnd == code);
    }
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
