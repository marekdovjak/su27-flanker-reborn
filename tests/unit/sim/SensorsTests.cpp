// sim's sensors, the sides' contacts and the radar warning on tables written here: a radar's reach by the target's
// size, aspect and jamming; what a radar type sees; an early-warning radar's search reported to its side's contacts,
// the table's event; a combat unit's contacts, the most pressing first, and their chances; a SAM site's contacts
// from its side's table; the radar warning's lamps and their end; every platform.
#include "sim/Sensors.h"
#include "sim/World.h"

#include "unit/Test.h"

#include <cstdint>

using namespace reborn;
using namespace reborn::sim;
using core::fixed::Vector3s;

namespace
{
constexpr uint16_t kTargetFlags = 0x8 | 0x2; // the kind's flags of a target the radars see
constexpr uint16_t kLargeKind = 30;          // a half length of 2000: the largest size
constexpr uint16_t kSmallKind = 31;          // a half length of 300: the smallest
constexpr uint16_t kUnitKind = 32;

enum : uint8_t
{
    kEwrType,      // an early-warning radar of the early-warning radar type
    kSearcherType, // a combat unit of the search radar type
    kSiteType,     // a launcher under a SAM site, its type's sensor the search radar type
    kOtherEwrType, // an early-warning radar whose type has not the early-warning flag (as the 76N6's)
};

enum : uint8_t
{
    kEwRadar,     // flags 0x415: early warning, a radar, its warning's kind 5
    kSearchRadar, // flags 0x13: a radar, kind 3
};

GameData& testGame()
{
    static GameData* game = nullptr;

    if (game != nullptr)
    {
        return *game;
    }

    game = new GameData();

    GameData& g = *game;

    const auto kind = [&](uint16_t index, int16_t halfLength, uint16_t flags)
    {
        data::ObjectKind& k = g.kinds[index];

        k.hasShape = true;
        k.flags = flags;
        k.health = 50;
        k.height = 4;
        k.halfLength = halfLength;
    };

    kind(kLargeKind, 2000, kTargetFlags);
    kind(kSmallKind, 300, kTargetFlags);
    kind(kUnitKind, 100, 0x8);

    data::RadarTypeData& ew = g.groundUnits.radarTypes[kEwRadar];

    ew.flags = 0x415;
    ew.searchRange = 8000000;
    ew.trackRange = 8000000;
    ew.fastest = 3000;
    ew.highest = 640000;
    ew.elevationSine = 0x4000;
    ew.searchPeriod = 40;

    data::RadarTypeData& search = g.groundUnits.radarTypes[kSearchRadar];

    search.flags = 0x13;
    search.searchRange = 1000000;
    search.searchMinimum = 1000;
    search.trackRange = 600000;
    search.trackMinimum = 2000;
    search.fastest = 1000;
    search.slowest = 10;
    search.highest = 320000;
    search.lowest = 3200;
    search.elevationSine = 0x2000;
    search.searchPeriod = 20;

    const auto type = [&](uint8_t index, uint16_t classFlags, uint8_t sensor)
    {
        data::GroundUnitTypeData& d = g.groundUnits.types[index];

        d.kind = kUnitKind;
        d.classFlags = classFlags;
        d.sensor = sensor;
        d.system = 1;
    };

    type(kEwrType, 7, kEwRadar);
    type(kSearcherType, 1, kSearchRadar);
    type(kSiteType, 2 | data::kGroundUnitSamSite, kSearchRadar);
    type(kOtherEwrType, 7, kSearchRadar);

    data::GroundUnitTables& t = g.groundUnits;

    t.types[kSiteType].firstMount = static_cast<uint16_t>(t.mountCount);
    t.types[kSiteType].mountCount = 1;
    t.mounts[t.mountCount++].mountType = 0;
    t.mountTypes[0].rounds = 4;

    return g;
}

// An object of the test's own that moves (an aircraft unless told).
class Mover final : public SimObject
{
};

// A world (FM10: the sensors search at once) and its ground store, freed after the case.
class TestWorld
{
public:
    TestWorld() : store_(new GroundStore()), world_(new World(testGame()))
    {
        World& w = *world_;

        w.version = data::MissionVersion::FM10;
        w.head.minSkill = 0;
        w.head.maxSkill = 3;
        w.playerSide = 1;
        w.clock = 1000;
        store_->reset(nullptr, &testGame().kinds, 3);
        w.groundStore = store_;
    }

    ~TestWorld()
    {
        delete world_;
        delete store_;
    }

    TestWorld(const TestWorld&) = delete;
    TestWorld& operator=(const TestWorld&) = delete;

    World& world()
    {
        return *world_;
    }

private:
    GroundStore* store_;
    World* world_;
};

GroundObject& placeUnit(World& world, uint8_t type, uint8_t side, int32_t x, int32_t z, uint8_t skill = 0)
{
    data::UnitRecord r{};

    r.side = side;
    r.type = type;
    r.x = x;
    r.z = z;
    r.skill = skill;

    // (A record never refused here: the unit is the last ground object.)
    const bool read = readUnitRecord(world, r);

    CHECK(read);

    return world.groundObject(world.groundObjectCount() - 1);
}

// An aircraft of `side` at (x, y, z), flying along x at `speed`, added to the world.
void fly(World& world, SimObject& object, uint8_t side, int32_t x, int32_t y, int32_t z, int32_t speed = 300,
         uint16_t kind = kLargeKind)
{
    object.side = side;
    object.kind = kind;
    object.flags = kTargetFlags | kObjectMovingParts | kObjectAircraft;
    object.pose.axes = core::fixed::identityAxes();
    object.pose.position = {x, y, z};
    object.speed = speed;
    object.velocity = {static_cast<int16_t>(speed), 0, 0};
    world.objects.add(object);
}

} // namespace

TEST_CASE("sensors: a radar's reach by the target's size, aspect and jamming")
{
    TestWorld fixture;
    World& world = fixture.world();
    Mover target;

    fly(world, target, 1, 0, 64000, 0);

    // Broadside the largest is seen to the whole range; nose-on less, tail-on (its near side) the whole again.
    CHECK(radarReach(world, target, 45000, Vector3s{0, 0, 0x4000}, false) == 45000);
    CHECK(radarReach(world, target, 45000, Vector3s{0x4000, 0, 0}, false) == 42000);
    CHECK(radarReach(world, target, 45000, Vector3s{-0x4000, 0, 0}, false) == 45000);

    // The smallest broadside: 20 of 45; a jammer pod takes 4 off unless the jamming is ignored.
    target.kind = kSmallKind;
    CHECK(radarReach(world, target, 45000, Vector3s{0, 0, 0x4000}, false) == 20000);
    target.ecm = kEcmPod | kEcmPodChanged;
    CHECK(radarReach(world, target, 45000, Vector3s{0, 0, 0x4000}, false) == 16000);
    CHECK(radarReach(world, target, 45000, Vector3s{0, 0, 0x4000}, true) == 20000);
}

TEST_CASE("sensors: what a radar type sees: its reach, speeds, heights and elevation")
{
    TestWorld fixture;
    World& world = fixture.world();
    const data::RadarTypeData& search = world.game.groundUnits.radarTypes[kSearchRadar];
    GroundObject& unit = placeUnit(world, kSearcherType, 2, 0, 0);
    Mover target;

    fly(world, target, 1, 0, 64000, 400000); // broadside, 12.5 km off, 2 km up

    Vector3s direction{};
    int32_t distance = 0;

    CHECK(radarSees(world, search, unit, target, direction, distance, true, true, false));
    CHECK(distance > 400000);
    CHECK(distance < 410000);
    CHECK(direction.z > 0x3F00);

    // Too slow for any search, too fast for the search but not for the track.
    target.speed = 5;
    CHECK_FALSE(radarSees(world, search, unit, target, direction, distance, true, true, false));
    target.speed = 2000;
    CHECK_FALSE(radarSees(world, search, unit, target, direction, distance, true, true, false));
    CHECK(radarSees(world, search, unit, target, direction, distance, false, false, false));
    target.speed = 300;

    // Beyond the track's range but within the search's.
    target.pose.position.z = 700000;
    CHECK(radarSees(world, search, unit, target, direction, distance, true, true, false));
    CHECK_FALSE(radarSees(world, search, unit, target, direction, distance, false, false, false));

    // Low: the reach at most (height + 0x9C4) * 0x80; below the lowest height.
    target.pose.position.z = 400000;
    target.pose.position.y = 1000;
    CHECK_FALSE(radarSees(world, search, unit, target, direction, distance, true, true, false));
    target.pose.position.z = 300000;
    target.pose.position.y = 3300;
    CHECK(radarSees(world, search, unit, target, direction, distance, true, true, false));
    target.pose.position.y = 3100;
    CHECK_FALSE(radarSees(world, search, unit, target, direction, distance, true, true, false));

    // Above its highest or its elevation: seen only without the elevation's check.
    target.pose.position = {0, 330000, 300000};
    CHECK_FALSE(radarSees(world, search, unit, target, direction, distance, true, true, false));
    CHECK(radarSees(world, search, unit, target, direction, distance, false, true, false));
}

TEST_CASE("sensors: an early-warning radar reports to its side's contacts; the table's event drops the old")
{
    TestWorld fixture;
    World& world = fixture.world();
    GroundObject& ewr = placeUnit(world, kEwrType, 2, 0, 0);
    const SideContacts* table = world.contacts.peek(2);

    REQUIRE(table != nullptr);
    CHECK(world.contacts.peek(1) == nullptr);

    Mover enemy;
    Mover own;
    Mover far;
    Mover wingman; // beside the enemy and after it in the list, in its direction: the same contact

    fly(world, far, 1, 0, 64000, -6000000);
    fly(world, own, 2, 1000000, 64000, 0);
    fly(world, wingman, 1, 0, 64000, 1000100);
    fly(world, enemy, 1, 0, 64000, 1000000);

    CHECK(ewr.step(world) == StepResult::Going);
    CHECK(ewr.sensor.countdown == 40);

    // Each aircraft seen (the wingman as the same as the enemy, the list newest first): the near enemy with the mark
    // of another side's aircraft, the own one its own side's, the far one only its heading's.
    REQUIRE(table->count == 3);

    const auto entryOf = [&](uint16_t id) -> const SideContact*
    {
        for (const SideContact& e : table->entries)
        {
            if (e.id == id)
            {
                return &e;
            }
        }

        return nullptr;
    };

    CHECK(entryOf(wingman.id) == nullptr);
    REQUIRE(entryOf(enemy.id) != nullptr);
    CHECK(entryOf(enemy.id)->marks == (kContactOtherSide | kContactHeading));
    CHECK(entryOf(enemy.id)->seen == 1000);
    CHECK(entryOf(enemy.id)->position.z == 1000000);
    REQUIRE(entryOf(own.id) != nullptr);
    CHECK(entryOf(own.id)->marks == (kContactOwnSide | kContactHeading));
    REQUIRE(entryOf(far.id) != nullptr);
    CHECK(entryOf(far.id)->marks == kContactHeading);
    CHECK((enemy.reportedTo & 0x4) != 0);
    CHECK((own.reportedTo & 0x4) != 0);
    world.messages.clear();

    // Seen again at its next search: refreshed in place.
    world.clock = 1040;
    enemy.pose.position.z = 1100000;
    wingman.pose.position.z = 1100100;
    ewr.sensor.countdown = 0;
    ewr.step(world);
    CHECK(table->count == 3);
    CHECK(entryOf(enemy.id)->seen == 1040);
    CHECK(entryOf(enemy.id)->position.z == 1100000);

    // The table's event 0xA8 steps after it was made: every entry seen within 0xA8 steps stays, and it runs again when
    // the oldest is due (40 steps on); then they are dropped and their objects no longer known to the side.
    world.clock = 1000 + 0xA8;
    world.events.runDue(world);
    CHECK(table->count == 3);
    CHECK(world.events.firstDue() == 1000 + 0xA8 + 40);
    world.clock += 40;
    world.events.runDue(world);
    CHECK(table->count == 0);
    CHECK((enemy.reportedTo & 0x4) == 0);
    CHECK((own.reportedTo & 0x4) == 0);
}

TEST_CASE("sensors: the radar warning to the enemies a search paints; a type without early warning reports nothing")
{
    TestWorld fixture;
    World& world = fixture.world();
    GroundObject& ewr = placeUnit(world, kEwrType, 2, 0, 0);
    Mover enemy;
    Mover own;
    Mover farEnemy;

    fly(world, enemy, 1, 0, 64000, 1000000);
    fly(world, own, 2, 1000000, 64000, 0);
    fly(world, farEnemy, 1, 0, 64000, -5000000);
    ewr.step(world);

    // The enemy within half its search range is painted with its kind (5); its own side's and the far one are not.
    size_t toEnemy = 0;
    size_t toOthers = 0;

    while (!world.messages.empty())
    {
        const Message m = world.messages.take();

        CHECK(m.kind == kMessageSearched);
        CHECK(m.from == ewr.id);
        CHECK(m.arg == 5);
        toEnemy += m.to == enemy.id ? 1 : 0;
        toOthers += m.to != enemy.id ? 1 : 0;
    }

    CHECK(toEnemy == 1);
    CHECK(toOthers == 0);

    // The 76N6's way: an early-warning radar whose type has not the flag searches the other sides only, reports to
    // no table.
    GroundObject& other = placeUnit(world, kOtherEwrType, 2, 0, 50000);
    const int32_t before = world.contacts.peek(2)->count;

    other.step(world);
    CHECK(world.contacts.peek(2)->count == before);
    CHECK(other.sensor.countdown == 20);
}

TEST_CASE("sensors: a combat unit's contacts, the most pressing first, each taken by chance")
{
    TestWorld fixture;
    World& world = fixture.world();
    GroundObject& unit = placeUnit(world, kSearcherType, 2, 0, 0);
    Mover near;
    Mover farther;
    Mover friendly;

    fly(world, farther, 1, 0, 64000, 500000);
    fly(world, near, 1, 300000, 64000, 0);
    fly(world, friendly, 2, 0, 64000, 200000);

    SensorContacts contacts;

    CHECK(sensorScan(world, unit.sensor, unit, contacts));
    REQUIRE(contacts.count == 2);
    CHECK(contacts.contact[0].object == &near);
    CHECK(contacts.contact[1].object == &farther);
    CHECK(contacts.contact[0].height == 64000 >> 8);
    CHECK(contacts.contact[0].distance > 300000 >> 8);
    CHECK(unit.sensor.countdown == 20);

    // Waiting: no search.
    CHECK_FALSE(sensorScan(world, unit.sensor, unit, contacts));
    CHECK(unit.sensor.countdown == 19);

    // Its step searches when due and draws a chance for each contact (its skill 0: 1 in 1).
    unit.sensor.countdown = 0;

    core::random::SimRandom expected = world.random;

    expected.draw(1);
    expected.draw(1);
    unit.step(world);
    CHECK(world.random.state() == expected.state());
}

TEST_CASE("sensors: a SAM site without a search radar takes its side's contacts every 128 steps")
{
    TestWorld fixture;
    World& world = fixture.world();

    world.clock = 0x180;
    placeUnit(world, kSiteType, 2, 0, 0, 2);

    GroundObject& site = world.groundObject(world.groundObjectCount() - 2); // its launcher after it

    REQUIRE(site.unitClass == GroundClass::SamSite);

    Mover enemy;

    fly(world, enemy, 1, 0, 64000, 100000);
    world.contacts.forSide(world, 2).report(world, enemy, kContactOtherSide | kContactHeading);

    // Clock 0x180: its launcher linked, the contact within half the track range taken by a chance of 1 in 3.
    core::random::SimRandom expected = world.random;

    expected.draw(3);
    CHECK(site.step(world) == StepResult::Going);
    CHECK(site.launcherCount == 1);
    CHECK(world.random.state() == expected.state());

    // Not at the next clock.
    world.clock = 0x181;
    site.step(world);
    CHECK(world.random.state() == expected.state());

    // A contact beyond half the track range: none.
    world.clock = 0x200 + 0x80;
    enemy.pose.position.z = 400000;
    world.contacts.forSide(world, 2).report(world, enemy, kContactHeading);
    site.step(world);
    CHECK(world.random.state() == expected.state());
}

TEST_CASE("sensors: the radar warning's lamps, its caution and lock, and their end")
{
    TestWorld fixture;
    World& world = fixture.world();
    PlayerAircraft& player = world.player;

    fly(world, player, 1, 0, 64000, 0);

    Mover radar;

    fly(world, radar, 2, 0, 0, 300000);

    // A search's paint with a radar of kind 5: the lamp of its direction (1..10), the kind's lamp 15, the caution.
    player.receive(world, {radar.id, player.id, kMessageSearched, 5});

    const RadarWarning& rw = player.radarWarning;

    CHECK((rw.lamps & 0x7FE) != 0);
    CHECK((rw.lamps & 0x8000) != 0);
    CHECK((rw.lamps & 0x1) == 0);
    CHECK((player.warnings.bits & Warnings::kCautionBit) != 0);
    CHECK(rw.radarCount == 0);

    // A lock (kind 2): lamp 0 and 12, the lock's warning; the radar kept.
    player.receive(world, {radar.id, player.id, kMessageLocked, 2});
    CHECK((rw.lamps & 0x1) != 0);
    CHECK((rw.lamps & 0x1000) != 0);
    CHECK((player.warnings.bits & Warnings::kLockedBit) != 0);
    REQUIRE(rw.radarCount == 1);
    CHECK(rw.radar[0] == radar.id);

    // A message from no object, or to another (a wingman's, ai.md): nothing.
    player.receive(world, {0x777, player.id, kMessageLocked, 2});
    CHECK(rw.radarCount == 1);

    // The lamps out 0x28 steps on, the radar forgotten after 0x60.
    world.clock += 0x28;
    player.radarWarningStep(world);
    CHECK(rw.lamps == 0);
    CHECK(rw.radarCount == 1);
    world.clock += 0x60;
    player.radarWarningStep(world);
    CHECK(rw.radarCount == 0);

    // With the radar warning failed: no lamps (the radar still kept).
    player.failures |= kFailRadarWarning;
    player.receive(world, {radar.id, player.id, kMessageEmission, 3});
    CHECK(rw.lamps == 0);
    CHECK(rw.radarCount == 1);
}
