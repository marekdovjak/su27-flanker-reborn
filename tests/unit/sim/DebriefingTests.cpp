// The debriefing without the game: its file written and read byte by byte, and the events a flight keeps for it (what
// comes, goes off, is hit and leaves), on hand-worked values; every platform (.claude/docs/debriefing.md).
#include "data/Debriefing.h"
#include "sim/DebriefingLog.h"
#include "sim/Hits.h"
#include "sim/Shell.h"
#include "sim/World.h"

#include "unit/Test.h"

#include <array>
#include <cstdint>
#include <new>
#include <span>

using namespace reborn;
using namespace reborn::sim;

namespace
{
constexpr uint32_t kHouse = 0x20;
constexpr uint32_t kTargetHouse = 0x21; // its kind a target by itself
constexpr uint32_t kSource = 0x24;

// The bytes written, in a fixed buffer: Symbian's compiler A has no std::vector (build.md "The tests").
class Bytes
{
public:
    void push_back(uint8_t byte)
    {
        if (size_ < all_.size()) // past the buffer: lost, the tests' sizes then differ
        {
            all_[size_++] = byte;
        }
    }

    size_t size() const
    {
        return size_;
    }

    uint8_t& operator[](size_t at)
    {
        return all_[at];
    }

    operator std::span<const uint8_t>() const
    {
        return std::span<const uint8_t>(all_).first(size_);
    }

private:
    std::array<uint8_t, 1024> all_{};
    size_t size_ = 0;
};

class MemorySink final : public data::TraceSink
{
public:
    bool write(std::span<const uint8_t> given) override
    {
        for (const uint8_t byte : given)
        {
            bytes.push_back(byte);
        }

        return bytes.size() <= limit;
    }

    Bytes bytes;
    size_t limit = SIZE_MAX;
};

class Mover final : public SimObject
{
};

GameData& debriefingGame()
{
    // On the heap: Symbian B's converter bounds the unit program's static data (build.md "Traps").
    static GameData& game = *new GameData(
        []
        {
            GameData g;
            g.kinds[kHouse].radius = 10;
            g.kinds[kHouse].health = 100;
            g.kinds[kTargetHouse].radius = 10;
            g.kinds[kTargetHouse].health = 100;
            g.kinds[kTargetHouse].flags = 0x8;
            return g;
        }());

    return game;
}

// The flight's stores each a block of its own: Symbian B's runtime refuses a block of about 6 MB and ends the thread
// when a few blocks of about 5 MB (a ground store) are kept (build.md "Traps").
struct Flight
{
    GroundStore& ground = *new GroundStore();
    HitStore& hits = *new HitStore();
    DebriefingLog log;
    World world{debriefingGame()};

    Flight()
    {
        ground.reset(nullptr, &debriefingGame().kinds, 3);
        hits.reset();
        world.groundStore = &ground;
        world.hitStore = &hits;
        world.clock = 1000;

        data::MissionHeadRecord head{};

        head.clock = 1000;
        log.begin(world, head, "T");
        world.debriefing = &log;
        world.objects.setDebriefing(&log);
    }

    Flight(const Flight&) = delete;
    Flight& operator=(const Flight&) = delete;

    ~Flight()
    {
        delete &hits;
        delete &ground;
    }
};

// A new flight on the heap (it is large), the case's own, gone with the case.
struct FreshFlight
{
    Flight* const flight = new Flight();

    FreshFlight() = default;
    FreshFlight(const FreshFlight&) = delete;
    FreshFlight& operator=(const FreshFlight&) = delete;

    ~FreshFlight()
    {
        delete flight;
    }
};

// The last event kept is this one (its side 0), and the `count`th.
bool lastIs(const DebriefingLog& log, size_t count, const data::DebriefingEvent& wanted)
{
    if (log.events().size() != count)
    {
        return false;
    }

    const data::DebriefingEvent& e = log.events()[count - 1];

    return e.clock == wanted.clock && e.what == wanted.what && e.side == wanted.side &&
           e.objectClass == wanted.objectClass && e.kind == wanted.kind && e.id == wanted.id && e.value == wanted.value;
}

GroundObject& build(Flight& flight, uint32_t kind, int32_t x)
{
    data::UnitRecord record{};

    record.type = 0xFF;
    record.kind = static_cast<uint16_t>(kind);
    record.x = x;
    readUnitRecord(flight.world, record);

    return flight.ground.objects[flight.ground.objectCount - 1];
}
} // namespace

TEST_CASE("debriefing: the file, byte by byte")
{
    data::MissionHeadRecord head{};

    head.clock = 0x01020304;
    head.damageLevel = 9;

    const std::array<data::DebriefingEvent, 2> events{
        {{0x11, 0x44, 1, 0x3005, 0x44, 1, 1}, {0x01020305, 0x25, 2, 0x3006, 0x4B, 0x102, 0xFFFF}}};
    MemorySink sink;

    CHECK(data::writeDebriefing(sink, head, "Ab", events));
    REQUIRE(sink.bytes.size() == 4 + 2 + 0x27 + 2 + 2 + 2 + 4 + 32);

    const auto at = [&sink](size_t from, std::initializer_list<int> wanted)
    {
        for (const int byte : wanted)
        {
            if (sink.bytes[from++] != byte)
            {
                return false;
            }
        }

        return true;
    };

    CHECK(at(0, {'F', 'M', '1', '0', 0x27, 0, 0, 0, 4, 3, 2, 1}));
    CHECK(at(44, {9, 2, 0, 'A', 'b', 0xE, 0, 36, 0, 0, 0})); // the length counts itself
    CHECK(at(55, {0x11, 0, 0, 0, 0x44, 0, 1, 0, 5, 0x30, 0x44, 0, 1, 0, 1, 0}));
    CHECK(at(71, {5, 3, 2, 1, 0x25, 0, 2, 0, 6, 0x30, 0x4B, 0, 2, 1, 0xFF, 0xFF}));

    // Read back, with a longer file's tail behind it as the original leaves it.
    const size_t whole = sink.bytes.size();

    sink.bytes.push_back(0x77);

    data::DebriefingReader reader;

    REQUIRE(reader.open(sink.bytes));
    CHECK(reader.size() == whole);
    CHECK(reader.head().clock == 0x01020304);
    CHECK(reader.title() == "Ab");
    REQUIRE(reader.eventCount() == 2);
    CHECK(reader.event(0).clock == 0x11);
    CHECK(reader.event(1).kind == 0x4B);
    CHECK(reader.event(1).value == 0xFFFF);

    // Cut short, without its length, not one at all.
    CHECK(!reader.open(std::span<const uint8_t>(sink.bytes).first(whole - 1)));
    CHECK(!reader.open(std::span<const uint8_t>(sink.bytes).first(20)));
    CHECK(reader.eventCount() == 0);
    sink.bytes[51] = 'F';
    CHECK(!reader.open(sink.bytes));
    sink.bytes[51] = 36;
    CHECK(reader.open(sink.bytes));
    sink.bytes[3] = '5';
    CHECK(!reader.open(sink.bytes));

    MemorySink full;

    full.limit = 50;
    CHECK(!data::writeDebriefing(full, head, "Ab", events));
}

TEST_CASE("debriefing: what comes into the world and what leaves it")
{
    FreshFlight fresh;
    Flight& flight = *fresh.flight;
    World& world = flight.world;
    DebriefingLog& log = flight.log;

    // The player's aircraft: the clock 0, its own id as its leader's.
    world.player.kind = 0x44;
    world.player.side = 1;
    world.player.flags = kObjectMovingParts | kObjectAircraft | kObjectTarget;
    world.player.health = 640;
    world.objects.add(world.player);
    CHECK(lastIs(log, 1, {0, 0x44, 1, 0x3005, 0x44, 1, 1}));

    // A shell: a weapon, its shooter's id.
    Shell shell;

    shell.kind = 0xE8;
    shell.side = 1;
    shell.flags = kObjectMoving | kObjectSteps | kObjectWeapon;
    shell.shooterId = world.player.id;
    shell.health = 5;
    ++world.clock;
    world.objects.add(shell);
    CHECK(lastIs(log, 2, {1001, 0x44, 1, 0x300F, 0xE8, 2, 1}));

    // A weapon gone is no event; neither an object that is no target and no weapon.
    world.objects.remove(shell);

    Mover other;

    other.flags = kObjectMovingParts;
    world.objects.add(other);
    other.health = 5;
    world.objects.remove(other);
    CHECK(log.events().size() == 2);

    // A target gone alive (never one that cannot be removed), and one without health.
    other.flags = kObjectMovingParts | kObjectTarget | kObjectNotRemovable;
    other.kind = 0x30;
    world.objects.add(other);
    other.health = 5;
    CHECK(lastIs(log, 3, {1001, 0x44, 0, 0x3000, 0x30, 4, 0}));
    world.objects.remove(other);
    CHECK(log.events().size() == 3);
    other.flags &= ~uint32_t{kObjectNotRemovable};
    world.objects.remove(other);
    CHECK(lastIs(log, 4, {1001, 0x84, 0, 0x3000, 0x30, 4, 0}));
    other.flags = kObjectMovingParts | kObjectTarget;
    world.objects.add(other);
    other.health = 0;
    world.objects.remove(other);
    CHECK(lastIs(log, 5, {1001, 0x44, 0, 0x3000, 0x30, 5, 0}));

    // Another computer's: the clock its state tells.
    Shell theirs;

    theirs.kind = 0xE8;
    theirs.side = 2;
    theirs.flags = kObjectMoving | kObjectSteps | kObjectWeapon | kObjectRemote;
    theirs.shooterId = 0x1001;
    theirs.health = 5;
    theirs.created = 990;
    world.objects.add(theirs);
    CHECK(lastIs(log, 6, {990, 0x44, 2, 0x300F, 0xE8, theirs.id, 0x1001}));
    world.objects.remove(theirs);

    MemorySink sink;

    CHECK(log.write(sink));
    CHECK(sink.bytes.size() == 4 + 2 + 0x27 + 2 + 1 + 2 + 4 + 6 * 16);
}

TEST_CASE("debriefing: the hits")
{
    FreshFlight fresh;
    Flight& flight = *fresh.flight;
    World& world = flight.world;
    DebriefingLog& log = flight.log;
    Mover target;

    target.kind = 0x30;
    target.side = 2;
    target.flags = kObjectMovingParts;
    world.objects.add(target);
    target.health = 100;
    damageObject(world, target, 40, 7);
    CHECK(lastIs(log, 1, {1000, 0xD, 2, 0x3000, 0x30, 1, 7}));
    damageObject(world, target, 60, 8);
    CHECK(lastIs(log, 2, {1000, 0x25, 2, 0x3000, 0x30, 1, 8}));

    // Without health: no id, nobody.
    damageObject(world, target, 60, 9);
    CHECK(lastIs(log, 3, {1000, 0x10, 2, 0x3000, 0x30, 0, 0}));

    // An explosion by a house: the one that went off, then the house, without an id as it takes no step.
    build(flight, kHouse, 0);

    const size_t before = log.events().size();
    Mover source;

    source.id = 77;
    source.kind = kSource;

    const data::Warhead warhead{kWarheadShell, 30, 5};

    explode(world, source, source.pose.position, warhead, nullptr);
    REQUIRE(log.events().size() == before + 2);
    CHECK(log.events()[before].what == 0x104);
    CHECK(log.events()[before].id == 77);
    CHECK(log.events()[before].value == 0);
    CHECK(lastIs(log, before + 2, {1000, 0xA, 0, 0x3001, kHouse, 0, 77}));

    // A kind that is a target by itself, then marked by the mission, then one that steps, destroyed.
    GroundObject& house = build(flight, kTargetHouse, 0x4000);
    size_t count = log.events().size();

    damageAround(world, house.pose.position, warhead, 5);
    CHECK(lastIs(log, ++count, {1000, 0x40A, 0, 0x3001, kTargetHouse, 0, 5}));
    house.flags |= kObjectMarked;
    damageAround(world, house.pose.position, warhead, 5);
    CHECK(lastIs(log, ++count, {1000, 0x20A, 0, 0x3001, kTargetHouse, 0, 5}));
    house.flags |= kObjectSteps;

    const uint16_t id = house.id;

    damageAround(world, house.pose.position, warhead, 5);
    CHECK(lastIs(log, ++count, {1000, 0x20E, 0, 0x3001, kTargetHouse, id, 5}));
    damageAround(world, house.pose.position, warhead, 5);
    CHECK(lastIs(log, ++count, {1000, 0x226, 0, 0x3001, kTargetHouse, id, 5}));

    // Destroyed: no more.
    damageAround(world, house.pose.position, warhead, 5);
    CHECK(log.events().size() == count);
}

TEST_CASE("debriefing: the notes beside the file")
{
    using Notes = data::FlightNotes;
    FreshFlight fresh;
    Flight& flight = *fresh.flight;
    World& world = flight.world;
    DebriefingLog& log = flight.log;

    struct Kept
    {
        Notes* const notes = new Notes();
        Kept() = default;
        Kept(const Kept&) = delete;
        Kept& operator=(const Kept&) = delete;

        ~Kept()
        {
            delete notes;
        }
    };

    const Kept kept;
    Notes& notes = *kept.notes;

    notes.momentCount = 7; // another flight's

    data::MissionHeadRecord head{};

    head.clock = 1000;
    log.keepNotes(&notes);
    log.begin(world, head, "T");
    CHECK(notes.momentCount == 0);
    CHECK(notes.start == 1000);

    // A hit on the ground: the object's id though the event has none, and its place.
    GroundObject& house = build(flight, kTargetHouse, 0x4000);
    const data::Warhead warhead{kWarheadShell, 30, 5};
    const size_t before = log.events().size();

    damageAround(world, house.pose.position, warhead, 5);
    REQUIRE(log.events().size() == before + 1);
    CHECK(log.events()[before].id == 0);
    REQUIRE(notes.groundHitCount == 1);
    CHECK(notes.groundHits[0].id == house.id);
    CHECK(notes.groundHits[0].x == house.pose.position.x);
    house.side = 2;
    log.marked(house);
    log.marked(house); // once
    REQUIRE(notes.markCount == 1);
    CHECK(notes.marks[0].id == house.id);
    CHECK(notes.marks[0].side == 2);

    // The player: off the runway, a bounce, down for good, and out of the aircraft.
    PlayerAircraft& player = world.player;

    player.health = 640;
    world.playerPlaced = true;

    const auto steps = [&](int32_t regime, uint32_t count)
    {
        player.regime = static_cast<decltype(player.regime)>(regime);

        for (uint32_t i = 0; i < count; ++i)
        {
            ++world.clock;
            log.stepDone();
        }
    };

    constexpr int32_t kFlies = PlayerAircraft::kRegimeGround + 1;

    steps(PlayerAircraft::kRegimeGround, 100);
    steps(kFlies, 5);
    steps(PlayerAircraft::kRegimeGround, 100);
    CHECK(notes.momentCount == 0);

    const uint32_t off = world.clock + 1;

    steps(kFlies, 100);
    steps(PlayerAircraft::kRegimeGround, 5);
    steps(kFlies, 100);
    REQUIRE(notes.momentCount == 1);
    CHECK(notes.moments[0].what == Notes::Happened::TookOff);
    CHECK(notes.moments[0].clock == off);
    log.flightOver();
    CHECK(notes.player == Notes::Player::InTheAir);
    CHECK(notes.end == world.clock);
    steps(PlayerAircraft::kRegimeGround, 5);
    log.flightOver(); // left right after the touchdown
    CHECK(notes.player == Notes::Player::OnTheGround);
    REQUIRE(notes.momentCount == 2);
    CHECK(notes.moments[1].what == Notes::Happened::Landed);
    ++player.ejections;
    steps(kFlies, 100);
    REQUIRE(notes.momentCount == 3);
    CHECK(notes.moments[2].what == Notes::Happened::Ejected);
    player.health = 0;
    log.flightOver();
    CHECK(notes.player == Notes::Player::Lost);

    // Without room for them the events are the same.
    log.keepNotes(nullptr);
    log.begin(world, head, "T");
    damageAround(world, house.pose.position, warhead, 5);
    CHECK(log.events().size() == 1);
    CHECK(notes.groundHitCount == 1);
}

TEST_CASE("debriefing: a player whose flight comes later, in the air, did not take off")
{
    using Notes = data::FlightNotes;
    FreshFlight fresh;
    World& world = fresh.flight->world;
    DebriefingLog& log = fresh.flight->log;
    Notes* const notes = new Notes();
    data::MissionHeadRecord head{};

    log.keepNotes(notes);
    log.begin(world, head, "T");

    PlayerAircraft& player = world.player;

    player.health = 640;

    const auto steps = [&](uint32_t count)
    {
        for (uint32_t i = 0; i < count; ++i)
        {
            ++world.clock;
            log.stepDone();
        }
    };

    // Not placed yet: the aircraft that waits has the ground's regime, which is nobody's standing on a runway.
    world.playerPlaced = false;
    player.regime = PlayerAircraft::kRegimeGround;
    steps(200);
    world.playerPlaced = true;
    player.regime = static_cast<decltype(player.regime)>(PlayerAircraft::kRegimeGround + 1);
    steps(200);
    CHECK(notes->momentCount == 0);
    log.flightOver();
    CHECK(notes->player == Notes::Player::InTheAir);
    log.keepNotes(nullptr);
    delete notes;
}

TEST_CASE("debriefing: the events past its limit are counted, and no log keeps none")
{
    FreshFlight fresh;
    Flight& flight = *fresh.flight;
    Mover target;

    for (size_t i = 0; i < DebriefingLog::kMaxEvents + 2; ++i)
    {
        flight.log.add(data::kDebriefHitWreck, target);
    }

    CHECK(flight.log.events().size() == DebriefingLog::kMaxEvents);
    CHECK(flight.log.lost() == 2);

    data::MissionHeadRecord head{};

    flight.log.begin(flight.world, head, "");
    CHECK(flight.log.events().empty());
    CHECK(flight.log.lost() == 0);

    flight.world.debriefing = nullptr;
    flight.world.objects.setDebriefing(nullptr);
    target.flags = kObjectMovingParts | kObjectTarget;
    flight.world.objects.add(target);
    damageObject(flight.world, target, 1, 0);
    CHECK(flight.log.events().empty());
}
