// sim's ground objects and units on tables and map blocks written here: a unit record of every class placed (ids,
// flags, health, cell, skill, sensor, channels, mounts), wrecks and records by chance, the cells' lists (growing,
// freeing, a sub-block of the map read), the query and the nearest object, a hit on the map's objects, a crater, a
// target mark, the units' steps and a SAM site linking its system and finishing; every platform.
#include "sim/World.h"

#include "unit/Test.h"
#include "unit/data/MapSample.h"

#include <array>
#include <cstdint>
#include <new>
#include <span>
#include <string_view>

using namespace reborn;
using namespace reborn::sim;
using reborn::test::MapBytes;

namespace
{
// The kinds of these tests: 3 and 5 the sample block's objects, 10 a building with a target flag and a wreck, 11 its
// wreck, 20..27 the units' kinds.
constexpr uint16_t kBuilding = 10;
constexpr uint16_t kRuin = 11;
constexpr uint16_t kTargetFlag = 0x8;

// The unit types: one per class, a SAM site's search radar, a type of nothing.
enum : uint8_t
{
    kCombatType,
    kLauncherType,
    kLauncherRadarType,
    kSearchRadarType,
    kTrackRadarType,
    kSearchTrackRadarType,
    kEarlyWarningType,
    kSamSearchType,   // a search radar with a SAM site (classFlags 0x14)
    kNothingType,     // class 0
    kOtherSystemType, // a launcher and radar of system 2
};

constexpr uint8_t kSearchRadar = 2; // radar types
constexpr uint8_t kTrackRadar = 3;

void kind(GameData& game, uint16_t index, uint16_t flags, int16_t health, int16_t height, int16_t radius = 10,
          uint16_t wreck = 0)
{
    data::ObjectKind& k = game.kinds[index];

    k.hasShape = true;
    k.flags = flags;
    k.health = health;
    k.height = height;
    k.radius = radius;
    k.wreck = wreck;
}

void unitType(GameData& game, uint8_t type, uint16_t classFlags, int16_t unitKind, uint8_t sensor, uint16_t mounts,
              uint16_t channels, uint32_t system = 1)
{
    data::GroundUnitTables& t = game.groundUnits;
    data::GroundUnitTypeData& d = t.types[type];

    d.kind = unitKind;
    d.classFlags = classFlags;
    d.sensor = sensor;
    d.system = system;
    d.firstMount = static_cast<uint16_t>(t.mountCount);
    d.mountCount = mounts;

    for (uint16_t i = 0; i < mounts; ++i)
    {
        t.mounts[t.mountCount++].mountType = static_cast<uint8_t>(i % 2);
    }

    d.firstChannel = static_cast<uint16_t>(t.channelCount);
    d.channelCount = channels;

    for (uint16_t i = 0; i < channels; ++i)
    {
        t.channels[t.channelCount++] = kTrackRadar;
    }
}

GameData& testGame()
{
    static GameData* game = nullptr;

    if (game != nullptr)
    {
        return *game;
    }

    game = new GameData();

    GameData& g = *game;

    kind(g, 3, 0, 30, 4);
    kind(g, 5, kTargetFlag, 50, 0);
    kind(g, kBuilding, kTargetFlag | 0x1, 100, 12, 20, kRuin);
    kind(g, kRuin, 0, 10, 2, 20, 0);

    // The units' kinds: the flags' bits 11..15 the kind's own must not reach the object (0x7000: the placing's).
    for (uint16_t k = 20; k < 28; ++k)
    {
        kind(g, k, static_cast<uint16_t>(kTargetFlag | 0x4 | 0xF000), static_cast<int16_t>(k * 10), 6);
    }

    data::GroundUnitTables& t = g.groundUnits;

    t.radarTypes[kSearchRadar].searchPeriod = 80;
    t.radarTypes[kSearchRadar].targetSlots = 1;
    t.radarTypes[kTrackRadar].searchPeriod = 64;
    t.radarTypes[kTrackRadar].targetSlots = 6;
    t.mountTypes[0].rounds = 4;
    t.mountTypes[1].rounds = 3000;
    unitType(g, kCombatType, 1, 20, kSearchRadar, 3, 2);
    unitType(g, kLauncherType, 2, 21, data::kNoRadarType, 2, 0);
    unitType(g, kLauncherRadarType, 3, 22, data::kNoRadarType, 1, 1);
    unitType(g, kSearchRadarType, 4, 23, kSearchRadar, 0, 0);
    unitType(g, kTrackRadarType, 5, 24, data::kNoRadarType, 0, 2);
    unitType(g, kSearchTrackRadarType, 6, 25, kSearchRadar, 0, 1);
    unitType(g, kEarlyWarningType, 7, 26, kSearchRadar, 0, 0);
    unitType(g, kSamSearchType, 4 | data::kGroundUnitSamSite, 27, kSearchRadar, 0, 0);
    unitType(g, kNothingType, 0, 20, data::kNoRadarType, 0, 0);
    unitType(g, kOtherSystemType, 3, 22, data::kNoRadarType, 1, 1, 2);

    return g;
}

// Map files by name: one sub-block written by the test (MapSample's: cell 5 with two objects).
class SampleFiles final : public MapFiles
{
public:
    std::span<const uint8_t> mapFile(std::string_view name) override
    {
        return name == name_.view() ? bytes.bytes() : std::span<const uint8_t>();
    }

    void set(uint16_t blockZ, uint16_t blockX)
    {
        name_ = data::mapFileName(data::mapBlockCorner(blockZ, data::MapLevel::SubBlock),
                                  data::mapBlockCorner(blockX, data::MapLevel::SubBlock), data::MapLevel::SubBlock);
        bytes.clear();
        bytes.subBlock({});
    }

    MapBytes bytes;

private:
    data::MapFileName name_{};
};

SampleFiles g_files;

// The block coordinates of these tests' cells: (0x101, 0x201) is the sample sub-block's cell 5.
constexpr uint16_t kBlockZ = 0x101;
constexpr uint16_t kBlockX = 0x201;

int32_t at(uint16_t block, int32_t offset)
{
    return cellCentre(block) + offset;
}

// A world and its ground store for one case, freed after it (together over 1 MB: a Symbian test thread's heap holds
// every other file's worlds too).
class TestWorld
{
public:
    explicit TestWorld(data::MissionVersion version = data::MissionVersion::FM10)
        : store_(new GroundStore()), world_(new World(testGame()))
    {
        World& w = *world_;

        w.version = version;
        w.head.minSkill = 0;
        w.head.maxSkill = 3;
        w.playerSide = 1;
        g_files.set(kBlockZ, kBlockX);
        store_->reset(&g_files, &testGame().kinds, 3);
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

data::UnitRecord unit(uint8_t type, int32_t x, int32_t z, uint8_t side = 2, uint8_t skill = 2)
{
    data::UnitRecord r{};

    r.side = side;
    r.type = type;
    r.x = x;
    r.y = 0;
    r.z = z;
    r.heading = 0x1000;
    r.skill = skill;
    r.kind = kBuilding;

    return r;
}

GroundObject* lastUnit(World& world)
{
    return world.groundObjectCount() == 0 ? nullptr : &world.groundObject(world.groundObjectCount() - 1);
}

// The entry of the object's cell.
CellEntry* entryOf(World& world, const GroundObject& object)
{
    CellList* list = world.groundStore->cells.cell(object.cellZ, object.cellX, false);

    return list == nullptr || object.cellIndex < 0 ? nullptr : &world.groundStore->cells.entry(*list, object.cellIndex);
}
} // namespace

TEST_CASE("ground objects: a static object of the mission placed in its cell, on the still list")
{
    TestWorld fixture;
    World& world = fixture.world();
    data::UnitRecord r = unit(0xFF, at(kBlockX, 800), at(kBlockZ, -1600), 3);

    r.y = 5000;
    REQUIRE(readUnitRecord(world, r));

    GroundObject* object = lastUnit(world);

    REQUIRE(object != nullptr);
    CHECK(object->id == 1);
    CHECK(object->kind == kBuilding);
    CHECK(object->side == 3);
    CHECK(object->health == 100);
    CHECK(!object->isUnit());

    // The kind's flags and on the ground, in the world; no step: on the still list.
    CHECK(object->flags == (kTargetFlag | 0x1 | kObjectOnGround | kObjectAlive));
    CHECK(world.objects.first() == nullptr);
    CHECK(world.objects.firstStill() == object);

    // On its kind's height, whatever the record's.
    CHECK(object->pose.position.y == 12 * 8);

    const int32_t x = r.x; // (a packed field)
    const int32_t z = r.z;

    CHECK(object->pose.position.x == x);
    CHECK(object->pose.position.z == z);
    CHECK(object->cellZ == kBlockZ);
    CHECK(object->cellX == kBlockX);

    const CellEntry* e = entryOf(world, *object);

    REQUIRE(e != nullptr);
    CHECK(e->object == object);
    CHECK(e->kind == kBuilding);
    CHECK(e->x == 100);
    CHECK(e->z == -200);
    CHECK(e->y == 12);
    CHECK(e->heading == 0x1000);
    CHECK(e->health == 100);
}

TEST_CASE("ground objects: a unit of every class placed by its type")
{
    TestWorld fixture(data::MissionVersion::FM11);
    World& world = fixture.world();

    world.random.seed(0x1234);

    core::random::SimRandom expected(0x1234);

    // Ids in the file's order; a unit's flags: the kind's but bits 11..15, on the ground, in the world, the step.
    const uint32_t flags = kTargetFlag | 0x4 | kObjectOnGround | kObjectAlive | kObjectSteps;

    REQUIRE(readUnitRecord(world, unit(kCombatType, at(kBlockX, 0), at(kBlockZ, 0))));

    GroundObject& combat = *lastUnit(world);

    CHECK(combat.id == 1);
    CHECK(combat.unitClass == GroundClass::Combat);
    CHECK(combat.kind == 20);
    CHECK(combat.flags == flags);
    CHECK(combat.health == 200);
    CHECK(combat.skill == 0); // a combat unit's skill: 0
    CHECK(combat.sensor.countdown == (expected.draw(0x50) & 0xFFFF) + 80);
    CHECK(combat.launchDelay == 0);
    REQUIRE(combat.mountCount == 3);
    CHECK(world.unitMount(combat.firstMount).rounds == 4);
    CHECK(world.unitMount(combat.firstMount + 1).rounds == 3000);
    CHECK(world.unitMount(combat.firstMount).countdown == 0x18);
    REQUIRE(combat.channelCount == 2);
    CHECK(world.unitChannel(combat.firstChannel).slots == 6);
    CHECK(world.unitChannel(combat.firstChannel).countdown == 0);

    REQUIRE(readUnitRecord(world, unit(kLauncherType, at(kBlockX, 400), at(kBlockZ, 0))));

    GroundObject& launcher = *lastUnit(world);

    CHECK(launcher.id == 2);
    CHECK(launcher.unitClass == GroundClass::Launcher);
    CHECK(launcher.skill == 2);
    CHECK(launcher.skillDelay == 2 << 5);
    CHECK(launcher.mountCount == 1); // its first mount alone
    CHECK(launcher.channelCount == 0);
    CHECK(!launcher.hasSensor());

    REQUIRE(readUnitRecord(world, unit(kLauncherRadarType, at(kBlockX, 800), at(kBlockZ, 0))));
    CHECK(lastUnit(world)->unitClass == GroundClass::LauncherRadar);
    CHECK(lastUnit(world)->mountCount == 1);
    CHECK(lastUnit(world)->channelCount == 1);

    REQUIRE(readUnitRecord(world, unit(kSearchRadarType, at(kBlockX, 1200), at(kBlockZ, 0))));
    CHECK(lastUnit(world)->unitClass == GroundClass::SearchRadar);
    CHECK(lastUnit(world)->sensor.countdown == (expected.draw(0x50) & 0xFFFF) + 80);

    REQUIRE(readUnitRecord(world, unit(kTrackRadarType, at(kBlockX, 1600), at(kBlockZ, 0))));
    CHECK(lastUnit(world)->unitClass == GroundClass::TrackRadar);
    CHECK(lastUnit(world)->channelCount == 1);

    REQUIRE(readUnitRecord(world, unit(kSearchTrackRadarType, at(kBlockX, 2000), at(kBlockZ, 0))));
    CHECK(lastUnit(world)->unitClass == GroundClass::SearchTrackRadar);
    CHECK(lastUnit(world)->channelCount == 1);
    CHECK(lastUnit(world)->sensor.countdown == (expected.draw(0x50) & 0xFFFF) + 80);

    REQUIRE(readUnitRecord(world, unit(kEarlyWarningType, at(kBlockX, 2400), at(kBlockZ, 0))));
    CHECK(lastUnit(world)->unitClass == GroundClass::EarlyWarningRadar);
    CHECK(lastUnit(world)->sensor.countdown == (expected.draw(0x50) & 0xFFFF) + 80);
    CHECK(world.random.state() == expected.state());

    // A type with a SAM site: the site first (no kind, no health, only the step, in no cell), then its search radar.
    REQUIRE(readUnitRecord(world, unit(kSamSearchType, at(kBlockX, 2800), at(kBlockZ, 0))));

    GroundObject& site = world.groundObject(world.groundObjectCount() - 2);

    CHECK(site.id == 8);
    CHECK(site.unitClass == GroundClass::SamSite);
    CHECK(site.kind == 0);
    CHECK(site.health == 0);
    CHECK(site.flags == (kObjectSteps | kObjectAlive));
    CHECK(site.cellIndex == -1);
    CHECK(site.skill == 2);
    CHECK(lastUnit(world)->id == 9);
    CHECK(lastUnit(world)->unitClass == GroundClass::SearchRadar);

    // Class 0: nothing; a type past the table's: nothing.
    const size_t before = world.groundObjectCount();

    REQUIRE(readUnitRecord(world, unit(kNothingType, 0, 0)));
    REQUIRE(readUnitRecord(world, unit(0x1E, 0, 0)));
    CHECK(world.groundObjectCount() == before);
}

TEST_CASE("ground objects: FM10's sensors search at once; the skills held between the head's")
{
    TestWorld fixture(data::MissionVersion::FM10);
    World& world = fixture.world();

    world.random.seed(99);
    REQUIRE(readUnitRecord(world, unit(kEarlyWarningType, at(kBlockX, 0), at(kBlockZ, 0), 2, 9)));
    CHECK(lastUnit(world)->sensor.countdown == 0);
    CHECK(world.random.state() == 99);
    CHECK(lastUnit(world)->skill == 3); // at or above the highest: the highest

    world.head.minSkill = 2;
    REQUIRE(readUnitRecord(world, unit(kLauncherType, at(kBlockX, 0), at(kBlockZ, 0), 2, 0)));
    CHECK(lastUnit(world)->skill == 2);
}

TEST_CASE("ground objects: a unit by chance is there 7 times in 8, its skill drawn")
{
    for (uint32_t seed = 1; seed < 40; ++seed)
    {
        TestWorld fixture;
        World& world = fixture.world();

        world.random.seed(seed);

        core::random::SimRandom expected(seed);
        data::UnitRecord r = unit(kLauncherType, at(kBlockX, 0), at(kBlockZ, 0), 2, 3);

        r.flags = 0x40;
        REQUIRE(readUnitRecord(world, r));

        if (static_cast<int16_t>(expected.draw(8)) == 0)
        {
            CHECK(world.groundObjectCount() == 0);
        }
        else
        {
            REQUIRE(world.groundObjectCount() == 1);
            CHECK(lastUnit(world)->skill == static_cast<uint8_t>(expected.draw(4)));
        }

        CHECK(world.random.state() == expected.state());
    }
}

TEST_CASE("ground objects: a unit destroyed before the mission is its kind's wreck in its cell, with no id")
{
    TestWorld fixture;
    World& world = fixture.world();
    data::UnitRecord r = unit(kCombatType, at(kBlockX, 400), at(kBlockZ, 800));

    r.flags = 0x80;
    r.kind = kRuin;
    REQUIRE(readUnitRecord(world, r));
    CHECK(world.groundObjectCount() == 0);
    CHECK(world.objects.added() == 0);

    CellList* list = world.groundStore->cells.cell(kBlockZ, kBlockX, false);

    REQUIRE(list != nullptr);

    // The sample's two objects, then the wreck.
    REQUIRE(list->count == 3);

    const CellEntry& e = world.groundStore->cells.entry(*list, 2);

    CHECK(e.kind == kRuin);
    CHECK(e.health == 0);
    CHECK(e.object == nullptr);
    CHECK(e.x == 50);
    CHECK(e.z == 100);
    CHECK(e.y == 2);
}

TEST_CASE("map cells: a sub-block's objects read, a list grown by 8, its free entries used round")
{
    TestWorld fixture;
    World& world = fixture.world();
    MapCells& cells = world.groundStore->cells;

    // The sample's cell 5: two objects (the first's kind's high bit dropped), their kinds' health.
    CellList* list = cells.cell(kBlockZ, kBlockX, false);

    REQUIRE(list != nullptr);
    CHECK(list->count == 2);
    CHECK(list->capacity == 2);
    CHECK(cells.entry(*list, 0).kind == 3);
    CHECK(cells.entry(*list, 0).z == 100);
    CHECK(cells.entry(*list, 0).x == -200);
    CHECK(cells.entry(*list, 0).health == 30);
    CHECK(cells.entry(*list, 1).kind == 5);
    CHECK(cells.entry(*list, 1).health == 50);

    // Another cell of the sub-block: there, empty; a sub-block the map has not: none unless held.
    CellList* other = cells.cell(kBlockZ + 1, kBlockX, false);

    REQUIRE(other != nullptr);
    CHECK(other->capacity == 0);
    CHECK(cells.cell(kBlockZ + 8, kBlockX, false) == nullptr);

    CellList* held = cells.cell(kBlockZ + 8, kBlockX, true);

    REQUIRE(held != nullptr);
    CHECK(cells.cell(kBlockZ + 8, kBlockX, false) == held);

    // Full: grown by 8, the new one after the last.
    CHECK(cells.add(*list, kBuilding, 1, 2, 3, 4) == 2);
    CHECK(list->capacity == 10);
    CHECK(list->count == 3);
    CHECK(cells.entry(*list, 0).kind == 3);
    CHECK(cells.entry(*list, 2).health == 100);
    CHECK(cells.add(*list, kBuilding, 1, 2, 3, 4) == 3);

    // A freed entry is used when the search comes round to it.
    cells.remove(*list, 0);
    CHECK(list->count == 3);

    for (int i = 4; i < 10; ++i)
    {
        CHECK(cells.add(*list, kRuin, 0, 0, 0, 0) == i);
    }

    CHECK(cells.add(*list, kRuin, 0, 0, 0, 0) == 0);
    CHECK(list->count == 10);
    CHECK(list->capacity == 10);
    CHECK(cells.add(*list, kRuin, 0, 0, 0, 0) == 10);
    CHECK(list->capacity == 18);
    CHECK(cells.lost() == 0);
}

TEST_CASE("map cells: the query in its order, the nearest, a unit's entry moved")
{
    TestWorld fixture;
    World& world = fixture.world();

    // The sample's objects in cell (0x101, 0x201); a building in the cell below and in the one beside.
    REQUIRE(readUnitRecord(world, unit(0xFF, at(kBlockX, 0), at(kBlockZ - 1, 0))));

    GroundObject& south = *lastUnit(world);

    REQUIRE(readUnitRecord(world, unit(0xFF, at(kBlockX - 1, 0), at(kBlockZ, 0))));

    GroundObject& west = *lastUnit(world);

    const core::fixed::Vector3i centre{at(kBlockX, 0), 0, at(kBlockZ, 0)};
    GroundQuery query(world.groundStore->cells, world.game.kinds, centre, 0x30000, 0);

    // x outer, z inner: (z-1, x-1) none, (z, x-1) west, (z+1, x-1), (z-1, x) south, (z, x) the sample's two.
    REQUIRE(query.next());
    CHECK(query.object() == &west);
    CHECK(query.distance() == core::fixed::approxLength3(0, 0x4000, 0) * 8);
    REQUIRE(query.next());
    CHECK(query.object() == &south);
    REQUIRE(query.next());
    CHECK(query.entry().kind == 3);
    CHECK(query.object() == nullptr);

    const core::fixed::Vector3i place = query.entryPosition();

    CHECK(place.z == at(kBlockZ, 800));
    CHECK(place.x == at(kBlockX, -1600));
    CHECK(place.y == 30 * 8);
    REQUIRE(query.next());
    CHECK(query.entry().kind == 5);
    CHECK(!query.next());

    // With the target flag: the buildings and kind 5.
    GroundQuery targets(world.groundStore->cells, world.game.kinds, centre, 0x30000, kTargetFlag);
    int found = 0;

    while (targets.next())
    {
        CHECK(targets.entry().kind != 3);
        ++found;
    }

    CHECK(found == 3);

    // The nearest with the target flag to a point near the south building; none within a short reach.
    NearestGround nearest = findNearestGround(world.groundStore->cells, world.game.kinds, at(kBlockZ - 1, 100),
                                              at(kBlockX, 100), 96000, kTargetFlag, 0);

    CHECK(nearest.object == &south);
    nearest = findNearestGround(world.groundStore->cells, world.game.kinds, at(kBlockZ - 1, 50000), at(kBlockX, 0),
                                1000, kTargetFlag, 0);
    CHECK(nearest.entry == nullptr);

    // Not the kinds with a flag left out.
    nearest = findNearestGround(world.groundStore->cells, world.game.kinds, at(kBlockZ - 1, 100), at(kBlockX, 100),
                                96000, kTargetFlag, 0x1);
    CHECK(nearest.object != &south);

    // Moved within its cell, the same entry; into another cell, a new entry there and the old one free.
    const int32_t index = south.cellIndex;

    south.pose.position.x = at(kBlockX, 4000);
    updateCell(world, south);
    CHECK(south.cellIndex == index);
    CHECK(entryOf(world, south)->x == 500);
    south.pose.position.z = at(kBlockZ, 4000);
    updateCell(world, south);
    CHECK(south.cellZ == kBlockZ);
    CHECK(entryOf(world, south)->object == &south);
    CHECK(world.groundStore->cells.cell(kBlockZ - 1, kBlockX, false)->count == 0);
}

TEST_CASE("map cells: a hit on the map's objects and a crater")
{
    TestWorld fixture;
    World& world = fixture.world();
    CellList* list = world.groundStore->cells.cell(kBlockZ, kBlockX, false);

    REQUIRE(list != nullptr);

    // A building beside the sample's first object.
    const int32_t index = world.groundStore->cells.add(*list, kBuilding, 100, -150, 12, 0);

    // At the first object (kind 3, radius 10): within (10 + 5) << 5 = 480 of it and of the building (radius 20).
    const core::fixed::Vector3i point{at(kBlockX, -1600), 0, at(kBlockZ, 800)};

    world.groundStore->cells.applyHit(point, 40, 5);

    // Kind 3 (30, no wreck) is gone: a free entry; the building (100) is hit.
    CHECK(world.groundStore->cells.entry(*list, 0).kind == 0);
    CHECK(list->count == 2);
    CHECK(world.groundStore->cells.entry(*list, index).health == 60);
    CHECK(world.groundStore->cells.entry(*list, 1).health == 50); // far
    world.groundStore->cells.applyHit(point, 60, 5);
    CHECK(world.groundStore->cells.entry(*list, index).kind == kRuin);
    CHECK(world.groundStore->cells.entry(*list, index).health == 0);
    CHECK(list->count == 2);

    // A crater: its kind's height above the ground's, in the point's cell (held).
    world.groundStore->cells.addObject(kBuilding, {at(kBlockX + 8, 80), 0, at(kBlockZ, 160)}, 0x2000, 800);

    CellList* crater = world.groundStore->cells.cell(kBlockZ, kBlockX + 8, false);

    REQUIRE(crater != nullptr);
    REQUIRE(crater->count == 1);
    CHECK(world.groundStore->cells.entry(*crater, 0).kind == kBuilding);
    CHECK(world.groundStore->cells.entry(*crater, 0).y == 12 + 100);
    CHECK(world.groundStore->cells.entry(*crater, 0).x == 10);
    CHECK(world.groundStore->cells.entry(*crater, 0).z == 20);

    // A kind past the bound: nothing.
    world.groundStore->cells.addObject(0x16B, {at(kBlockX + 8, 80), 0, at(kBlockZ, 160)}, 0, 0);
    CHECK(crater->count == 1);
}

TEST_CASE("ground objects: a target mark three steps after the load")
{
    TestWorld fixture;
    World& world = fixture.world();

    REQUIRE(readUnitRecord(world, unit(0xFF, at(kBlockX, 0), at(kBlockZ - 1, 0), 0)));

    GroundObject& building = *lastUnit(world);

    REQUIRE(readUnitRecord(world, unit(0xFF, at(kBlockX + 4, 0), at(kBlockZ - 1, 0), 3)));

    GroundObject& other = *lastUnit(world);
    static TargetMark mark;
    static TargetMark second;

    mark.record = {};
    mark.record.mode = 0;
    mark.record.x = at(kBlockX, 300);
    mark.record.z = at(kBlockZ - 1, 0);
    second.record = mark.record;
    second.record.x = at(kBlockX + 4, 300);
    second.record.mode = 1;
    world.events.schedule(mark, TargetMark::kDelay, world.clock);
    world.events.schedule(second, TargetMark::kDelay, world.clock);
    world.events.runDue(world);
    CHECK((building.flags & kObjectMarked) == 0);
    world.clock += 3;
    world.events.runDue(world);

    // Unsided: mode 0 the other side's of the player's (1): 2. A side of its own is kept.
    CHECK((building.flags & kObjectMarked) != 0);
    CHECK(building.side == 2);
    CHECK((other.flags & kObjectMarked) != 0);
    CHECK(other.side == 3);
}

TEST_CASE("ground objects: the units' steps, a SAM site linked and finished")
{
    TestWorld fixture(data::MissionVersion::FM10);
    World& world = fixture.world();

    world.clock = 0x100 * 5 + 1;
    REQUIRE(readUnitRecord(world, unit(kCombatType, at(kBlockX, 0), at(kBlockZ, 0))));

    GroundObject& combat = *lastUnit(world);

    REQUIRE(readUnitRecord(world, unit(kEarlyWarningType, at(kBlockX, 400), at(kBlockZ, 0))));

    GroundObject& ewr = *lastUnit(world);

    // A SAM system: the site and its search radar, two launchers and a track radar near it; a launcher of another
    // side and one of another system left out.
    REQUIRE(readUnitRecord(world, unit(kSamSearchType, at(kBlockX, 8000), at(kBlockZ, 0))));

    GroundObject& site = world.groundObject(world.groundObjectCount() - 2);
    GroundObject& search = *lastUnit(world);

    REQUIRE(readUnitRecord(world, unit(kLauncherType, at(kBlockX, 9000), at(kBlockZ, 0))));

    GroundObject& launcher1 = *lastUnit(world);

    REQUIRE(readUnitRecord(world, unit(kLauncherType, at(kBlockX, 9000), at(kBlockZ, 1000))));

    GroundObject& launcher2 = *lastUnit(world);

    REQUIRE(readUnitRecord(world, unit(kTrackRadarType, at(kBlockX, 9000), at(kBlockZ, -1000))));

    GroundObject& track = *lastUnit(world);

    REQUIRE(readUnitRecord(world, unit(kLauncherType, at(kBlockX, 9000), at(kBlockZ, 2000), 1)));
    REQUIRE(readUnitRecord(world, unit(kOtherSystemType, at(kBlockX, 9000), at(kBlockZ, 3000))));

    // Step 1: FM10's sensors search at once and start their period; the channels track at once; the delay to -1.
    CHECK(combat.step(world) == StepResult::Going);
    CHECK(combat.sensor.countdown == 80);
    CHECK(world.unitChannel(combat.firstChannel).countdown == 32);
    CHECK(combat.launchDelay == -1);
    CHECK(ewr.step(world) == StepResult::Going);
    CHECK(ewr.sensor.countdown == 80);
    CHECK(search.step(world) == StepResult::Going);
    CHECK(search.sensor.countdown == 0); // its site searches with it

    CHECK(site.step(world) == StepResult::Going);
    CHECK(site.linked);
    CHECK(site.searchRadar == &search);
    REQUIRE(site.launcherCount == 2);
    CHECK(site.launchers[0] == &launcher1);
    CHECK(site.launchers[1] == &launcher2);
    REQUIRE(site.radarCount == 1);
    CHECK(site.radars[0] == &track);
    CHECK(search.sensor.countdown == 80);
    CHECK(world.unitChannel(track.firstChannel).countdown == 32);
    CHECK(site.launchDelay == -1);

    // Step 2: the countdowns run.
    world.clock += 1;
    combat.step(world);
    site.step(world);
    CHECK(combat.sensor.countdown == 79);
    CHECK(world.unitChannel(combat.firstChannel).countdown == 31);
    CHECK(combat.launchDelay == -1);
    CHECK(search.sensor.countdown == 79);

    // A combat unit with no health takes no step.
    combat.health = 0;
    combat.step(world);
    CHECK(combat.sensor.countdown == 79);

    // Its radars gone: at the next clock of 256 the site lets everything go and is finished.
    site.radars[0] = nullptr;
    world.clock = 0x100 * 6 - 1;
    CHECK(site.step(world) == StepResult::Going);
    world.clock = 0x100 * 6;
    CHECK(site.step(world) == StepResult::Finished);
    CHECK(site.radarCount == 0);
    CHECK(site.searchRadar == nullptr);
    CHECK(site.launchers[0] == nullptr);
}
