// sim's hits without the game: the way through a box and the box test of two objects (the player's points among them),
// an explosion's effect, sound and crater, the damage to an object, to the aircraft near and to a runway, a building's
// destruction by its stages to its wreck, an AI aircraft's crash into the sea, an aircraft's destruction by its stages
// to its pieces, the smoke plume's ends, a world without the hits' store; every platform (.claude/docs/weapons.md "The
// collision's box test", "Hits", "An aircraft's destruction", "The smoke plume").
#include "sim/AiAircraft.h"
#include "sim/Collision.h"
#include "sim/Hits.h"
#include "sim/Sensors.h"
#include "sim/Trail.h"
#include "sim/World.h"

#include "unit/Test.h"

#include <array>
#include <cstdint>
#include <new>

using namespace reborn;
using namespace reborn::sim;
using reborn::core::fixed::Vector3i;

namespace
{
constexpr uint32_t kBuilding = 0x20; // burns before it explodes, leaves kRuin
constexpr uint32_t kHouse = 0x21;    // only explodes, leaves nothing
constexpr uint32_t kRuin = 0x22;
constexpr uint32_t kBox = 0x23;
constexpr uint32_t kBomb = 0x24; // leaves kHole
constexpr uint32_t kHole = 0x25;
constexpr uint32_t kJet = 0x26;        // leaves kHole
constexpr uint32_t kFirstPiece = 0x27; // its four pieces' kinds from here on
constexpr uint32_t kRunway = 0x148;

GameData& hitsGame()
{
    // On the heap: Symbian B's converter bounds the unit program's static data (build.md "Traps").
    static GameData& game = *new GameData(
        []
        {
            GameData g;
            g.kinds[kBuilding].radius = 50;
            g.kinds[kBuilding].health = 100;
            g.kinds[kBuilding].flags = 0x400;
            g.kinds[kBuilding].wreck = kRuin;
            g.kinds[kHouse].radius = 10;
            g.kinds[kHouse].health = 100;
            g.kinds[kRuin].health = 1;
            g.kinds[kBox].halfLength = 50;
            g.kinds[kBox].halfHeight = 50;
            g.kinds[kBox].halfWidth = 50;
            g.kinds[kBomb].wreck = kHole;
            g.kinds[kHole].health = 0; // no damage reaches it
            g.kinds[kRunway].radius = 100;
            g.kinds[kRunway].health = 5000;
            g.tables.collisionPoints[0] = {100, 0, 0};
            g.kinds[kJet].halfLength = 350;
            g.kinds[kJet].wreck = kHole;
            for (size_t i = 0; i < data::kAircraftPieces; ++i)
            {
                g.tables.aircraftTypes[0].ai.pieceKinds[i] = static_cast<int16_t>(kFirstPiece + i);
            }
            g.weapons.crashWarhead = {kWarheadAircraft, 100, 25};
            return g;
        }());

    return game;
}

// The stores of a case's world, each a block of its own: Symbian B's runtime refuses a block of about 6 MB and ends the
// thread when a few blocks of about 5 MB (a ground store) are kept (build.md "Traps").
struct Stores
{
    GroundStore& ground = *new GroundStore();
    EffectStore& effects = *new EffectStore();
    HitStore& hits = *new HitStore();
    TrailStore& trails = *new TrailStore();
    AiStore& ai = *new AiStore();

    Stores() = default;
    Stores(const Stores&) = delete;
    Stores& operator=(const Stores&) = delete;

    ~Stores()
    {
        delete &ai;
        delete &trails;
        delete &hits;
        delete &effects;
        delete &ground;
    }
};

// The stores of the case's world (FreshWorld).
Stores* g_stores = nullptr;

Stores& stores()
{
    return *g_stores;
}

// A world of nothing with its stores, its map every cell empty: the case's own, on the heap, gone with the case.
class FreshWorld
{
public:
    explicit FreshWorld(data::MissionVersion version = data::MissionVersion::FM15)
        : stores_(new Stores()), world_(new World(hitsGame()))
    {
        g_stores = stores_;
        setUp(version);
    }

    FreshWorld(const FreshWorld&) = delete;
    FreshWorld& operator=(const FreshWorld&) = delete;

    ~FreshWorld()
    {
        delete world_;
        delete stores_;
        g_stores = nullptr;
    }

    World& world()
    {
        return *world_;
    }

    // The world made anew over the same stores, emptied.
    World& again(data::MissionVersion version)
    {
        world_->~World();
        new (world_) World(hitsGame());
        setUp(version);

        return *world_;
    }

private:
    void setUp(data::MissionVersion version)
    {
        stores_->ground.reset(nullptr, &hitsGame().kinds, 3);
        stores_->effects.reset();
        stores_->hits.reset();
        stores_->trails.reset();
        stores_->ai.reset();
        world_->groundStore = &stores_->ground;
        world_->effectStore = &stores_->effects;
        world_->hitStore = &stores_->hits;
        world_->trailStore = &stores_->trails;
        world_->aiStore = &stores_->ai;
        world_->version = version;
        world_->clock = 1000;
    }

    Stores* stores_;
    World* world_;
};

class Mover final : public SimObject
{
public:
    bool isMissile() const override
    {
        return missile;
    }

    bool missile = false;
};

// A building of the mission at (x, z), in the world.
GroundObject& build(World& world, uint32_t kind, int32_t x, int32_t z)
{
    data::UnitRecord record{};

    record.type = 0xFF;
    record.kind = static_cast<uint16_t>(kind);
    record.x = x;
    record.z = z;
    readUnitRecord(world, record);

    return stores().ground.objects[stores().ground.objectCount - 1];
}

CellEntry& entryOf(const GroundObject& object)
{
    MapCells& cells = stores().ground.cells;

    return cells.entry(*cells.cell(object.cellZ, object.cellX, true), object.cellIndex);
}

const Effect* firstEffect(const World& world)
{
    return world.objects.first() != nullptr ? world.objects.first()->effect() : nullptr;
}
} // namespace

TEST_CASE("hits: a way through a box")
{
    const Vector3i half{100, 50, 50};

    CHECK(segmentInBox(half, {0, 0, 0}, {900, 0, 0}) == 0); // from inside

    // Half the way to the near side, both ends' other coordinates within.
    CHECK(segmentInBox(half, {-300, 0, 0}, {100, 0, 0}) == 0x2000);

    // Both ends past the same side.
    CHECK(segmentInBox(half, {-300, 60, 0}, {100, 70, 0}) == -0x4000);

    // It crosses the box's height only after it has passed its length: less the way of the first side crossed.
    CHECK(segmentInBox(half, {-200, 850, 0}, {600, -750, 0}) == -0x800);
}

TEST_CASE("hits: the box test, by the player's points and by another's place")
{
    FreshWorld fresh;
    World& world = fresh.world();
    Mover box;

    box.kind = kBox;
    box.pose.axes = core::fixed::identityAxes();
    box.pose.position = {200, 0, 0};
    world.player.pose.axes = core::fixed::identityAxes();
    world.player.pose.position = {0, 0, 0};
    world.player.velocity = {80, 0, 0};

    // The point 100 ahead of the player is 50 from the box: within a step of 80, the player put 50 on.
    CHECK(boxTest(world, world.player, box) == 0);
    CHECK(world.player.pose.position.x == 50);
    CHECK(world.player.poseFine.position.x == 50 * 8);

    // Another object's own place is 150 from it: more than a step, less than two.
    Mover other;

    other.pose.axes = core::fixed::identityAxes();
    other.velocity = {80, 0, 0};
    CHECK(boxTest(world, other, box) == 1);
    CHECK(other.pose.position.x == 0);

    // Slower: 150 of the 160 it goes in 8 steps.
    other.velocity = {20, 0, 0};
    CHECK(boxTest(world, other, box) == 7);

    // Beside it at its own speed: never.
    box.velocity = {20, 0, 0};
    CHECK(boxTest(world, other, box) == 8);
}

TEST_CASE("hits: the damage to an object and what it is told")
{
    FreshWorld fresh;
    World& world = fresh.world();
    Mover target;

    target.flags = kObjectMovingParts;
    world.objects.add(target);
    target.health = 100;
    damageObject(world, target, 40, 0);
    CHECK(target.health == 60);

    Message told = world.messages.take();

    CHECK(told.to == target.id);
    CHECK(told.from == 0);
    CHECK(told.kind == 6);
    CHECK(told.arg == 40);
    damageObject(world, target, 60, 0);
    CHECK(target.health == 0);
    told = world.messages.take();
    CHECK(told.kind == 5);
    CHECK(told.arg == 0);
    damageObject(world, target, 60, 0); // nothing more
    CHECK(target.health == 0);
    CHECK(world.messages.empty());
}

TEST_CASE("hits: a bomb's explosion: its effect, sound and crater, the aircraft near")
{
    FreshWorld fresh;
    World& world = fresh.world();

    world.player.flags = kObjectMovingParts | kObjectAircraft;
    world.player.health = 640;
    world.player.pose.position = {0, 0, 100 << 11};
    world.objects.add(world.player);

    Mover near;

    near.flags = kObjectMovingParts | kObjectAircraft;
    near.pose.position = {5000, 0, 1000}; // within (30 + 10) x 32 of the bomb
    world.objects.add(near);
    near.health = 500;

    Mover bomb;

    bomb.id = 77;
    bomb.kind = kBomb;
    bomb.pose.position = {5000, 0x100, 0};

    const data::Warhead warhead{kWarheadBlast, 15, 30};

    explode(world, bomb, bomb.pose.position, warhead, nullptr);

    CHECK(bomb.pose.position.y == 0); // low: put on the ground

    const Effect* blast = firstEffect(world);

    REQUIRE(blast != nullptr);
    CHECK(blast->kind == 0x10C);
    CHECK(blast->lifetime == 0xD8);
    CHECK(blast->scale == (15 << 14) / 1500);
    CHECK(blast->next() == &near); // nothing else made

    // 100 (>> 11 the units) away with twice the damage 30: halved to 25.
    REQUIRE(world.sounds.written() == 1);
    CHECK(world.sounds.at(0).sound == kSoundBlast);
    CHECK(world.sounds.at(0).shift == 2);

    const HitStore& hits = stores().hits;

    REQUIRE(hits.craterCount == 1);
    CHECK(hits.craters[0].kind == kHole);
    CHECK(hits.craters[0].position.x == 5000);
    CHECK(hits.craters[0].clock == 1000);
    REQUIRE(hits.mapHitCount == 1);
    CHECK(hits.mapHits[0].damage == 15);
    CHECK(hits.mapHits[0].radius == 30);
    CHECK(hits.mapHits[0].position.x == 5000);
    CHECK(near.health == 485);
    CHECK(world.player.health == 640); // too far

    // The same of a missile, in the air: another effect, no crater above its radius, and the object hit alone.
    bomb.missile = true;
    bomb.pose.position = {5000, 0xC81, 0}; // above the ground's blasts
    explode(world, bomb, bomb.pose.position, warhead, &world.player);
    REQUIRE(firstEffect(world) != nullptr);
    CHECK(firstEffect(world)->kind == 0x106);
    CHECK(hits.craterCount == 1);
    CHECK(hits.mapHitCount == 1);
    CHECK(near.health == 485);
    CHECK(world.player.health == 625);

    // The player's own aircraft as the source.
    world.player.pose.position = {5000, 0, 0};

    const data::Warhead own{kWarheadBomblet, 1, 1};

    explode(world, world.player, world.player.pose.position, own, nullptr);
    CHECK(world.player.health == 625 - 1000);

    // Nothing at all without damage.
    const uint32_t made = world.objects.added();
    const data::Warhead none{kWarheadBlast, 0, 100};

    explode(world, bomb, bomb.pose.position, none, nullptr);
    CHECK(world.objects.added() == made);
    CHECK(hits.mapHitCount == 2);
}

TEST_CASE("hits: a building's destruction by its stages")
{
    FreshWorld fresh;
    World& world = fresh.world();
    GroundObject& building = build(world, kBuilding, 1000, 2000);
    GroundObject& far = build(world, kBuilding, 1000 + (50 + 20) * 0x20, 2000); // at the radii: not reached
    const uint16_t id = building.id;

    REQUIRE(world.objects.find(id) == &building);

    Mover bomb;

    bomb.pose.position = {1000, 0, 2000};

    const data::Warhead warhead{kWarheadPenetrating, 60, 20};

    explode(world, bomb, bomb.pose.position, warhead, nullptr);
    CHECK(building.health == 40);
    CHECK(world.events.first() == nullptr);
    explode(world, bomb, bomb.pose.position, warhead, nullptr);
    CHECK(building.health == -20);
    CHECK(far.health == 100);
    CHECK(world.messages.empty()); // a building is not told

    const auto runTo = [&world](uint32_t steps)
    {
        world.clock = 1000 + steps;
        world.events.runDue(world);
    };

    uint32_t made = world.objects.added();

    const auto newOnes = [&world, &made]
    {
        const uint32_t before = made;

        made = world.objects.added();

        return made - before;
    };

    runTo(1);
    CHECK(newOnes() == 0);
    CHECK(world.objects.find(id) == &building);

    // The fire: the building out of the world, its record destroyed with its wreck's kind; its entry stays.
    runTo(2);
    CHECK(newOnes() == 1);
    REQUIRE(firstEffect(world) != nullptr);
    CHECK(firstEffect(world)->kind == 0x112);
    CHECK(firstEffect(world)->lifetime == 0x18);
    CHECK(firstEffect(world)->scale == 50 << 7);
    CHECK(world.objects.find(id) == nullptr);
    CHECK(building.id == 0);
    CHECK((building.record.flags & 0x80) != 0);
    CHECK(building.record.kind == kRuin);
    CHECK(entryOf(building).kind == kBuilding);
    CHECK(entryOf(building).object == nullptr);

    // 20 steps on the plume and the explosion, 32 on the explosion once more (the original's slip).
    runTo(21);
    CHECK(newOnes() == 0);
    runTo(22);
    CHECK(newOnes() == 2);
    REQUIRE(firstEffect(world) != nullptr);
    CHECK(firstEffect(world)->kind == 0x106);
    CHECK(firstEffect(world)->scale == 50 << 8);

    const SmokePlume* plume = world.objects.first()->next()->plume();

    REQUIRE(plume != nullptr);
    CHECK(plume->size == (50 << 5) >> 2);
    CHECK(plume->age == 0x10);
    CHECK(plume->pose.position.x == 1000);
    runTo(54);
    CHECK(newOnes() == 1);
    CHECK(firstEffect(world)->kind == 0x106);

    // 32 on the wreck; then nothing more.
    CHECK(entryOf(building).kind == kBuilding);
    runTo(86);
    CHECK(newOnes() == 0);
    CHECK(entryOf(building).kind == kRuin);
    CHECK(world.events.first() == nullptr);
    CHECK(stores().ground.passingCount == 0);
}

TEST_CASE("hits: the map's own house, without a wreck, and an incendiary's wait")
{
    FreshWorld fresh;
    World& world = fresh.world();
    MapCells& cells = stores().ground.cells;

    cells.addObject(kHouse, {1000, 0, 2000}, 0, 0);

    CellList& list = *cells.cell(0, 0, true);

    REQUIRE(list.count == 1);

    Mover bomb;

    bomb.pose.position = {1000, 0, 2000};
    bomb.pose.axes = core::fixed::identityAxes();
    explode(world, bomb, bomb.pose.position, {kWarheadIncendiary, 300, 50}, nullptr);
    CHECK(firstEffect(world)->kind == 0x111);
    REQUIRE(world.events.first() != nullptr);

    // A ground object of its own while its destruction runs.
    CHECK(cells.entry(list, 0).object != nullptr);
    CHECK(cells.entry(list, 0).object->health == -200);
    CHECK(static_cast<const DestructionEvent*>(world.events.first())->stage == DestructionEvent::kWait);

    // 24 steps, the fire, 20, the plume and the explosion, 32, the explosion, 32: gone.
    world.clock = 1000 + 2 + 24 + 20 + 32 + 31;

    for (int i = 0; i < 5; ++i)
    {
        world.events.runDue(world);
        ++world.clock;
    }

    world.clock += 200;

    for (int i = 0; i < 5; ++i)
    {
        world.events.runDue(world);
        world.clock += 40;
    }

    CHECK(world.events.first() == nullptr);
    CHECK(list.count == 0);
    CHECK(stores().ground.passing[0].holds == 0); // its slot free again
}

TEST_CASE("hits: an AI aircraft that flies into the sea explodes there and is gone")
{
    FreshWorld fresh(data::MissionVersion::FM10);
    World& world = fresh.world();
    AiAircraft& jet = *world.newAiAircraft();

    jet.kind = kJet;
    jet.flags = kObjectAircraft | kObjectMovingParts;
    jet.health = 80;

    std::array<Waypoint, 1> route{};

    jet.route = route.data();
    jet.waypointCount = 1;
    jet.mode = kAiDestroyed;
    jet.modeStep = 3;
    jet.terrainIn = 1;
    jet.slowIn = 9;
    jet.speed = 400;
    jet.pose.axes.axis = {{{0, -0x4000, 0}, {0x4000, 0, 0}, {0, 0, 0x4000}}}; // straight down
    jet.pose.position = {5000, 40, 7000};
    jet.collision.init(0, 1); // the sea's height alone, looked at from its second check on
    world.objects.add(jet);
    CHECK(world.step());
    CHECK(world.step());
    CHECK(jet.id == 0);
    CHECK((jet.flags & kObjectAlive) == 0);

    // The fire (added last) and the flash, where the check put the aircraft: on height 0.
    const Effect* fire = firstEffect(world);

    REQUIRE(fire != nullptr);
    CHECK(fire->kind == 0x112);
    CHECK(fire->scale == 4 * 350);
    CHECK(fire->lifetime == 0x18);
    CHECK(fire->drag == Effect::kNeverMoves);
    REQUIRE(fire->next() != nullptr);

    const Effect* flash = fire->next()->effect();

    REQUIRE(flash != nullptr);
    CHECK(flash->kind == 0x10A);
    CHECK(flash->lifetime == 0x130);
    CHECK(flash->pose.position.x == 5000);
    CHECK(flash->pose.position.y == 0);
    CHECK(flash->pose.position.z == 7000);
    CHECK(flash->next() == nullptr);
    CHECK(world.hitStore->mapHitCount == 1);
    CHECK(world.hitStore->mapHits[0].radius == 25);
    REQUIRE(world.hitStore->craterCount == 1);
    CHECK(world.hitStore->craters[0].kind == kHole);

    // Its health went with it, so its destruction was begun: it finds no aircraft and is done.
    REQUIRE(world.events.first() != nullptr);
    CHECK(world.events.first()->type() == EventType::AircraftDestruction);
    CHECK(world.events.missionPending());

    for (int i = 0; i < 3; ++i)
    {
        CHECK(world.step());
    }

    CHECK(world.events.first() == nullptr);
    CHECK(world.objects.count() == 2);
}

TEST_CASE("hits: an aircraft's destruction: the fire and the plume, the trail, the explosion, the pieces")
{
    FreshWorld fresh;
    World& world = fresh.world();
    AiAircraft& jet = *world.newAiAircraft();

    jet.kind = kJet;
    jet.flags = kObjectAircraft | kObjectMovingParts;
    jet.health = 50;
    jet.pose.axes = core::fixed::identityAxes();
    jet.pose.position = {0x10000, 0x8000, 0x20000};
    jet.velocity = {100, -20, 30};
    world.objects.add(jet);
    damageObject(world, jet, 80, 0);
    CHECK(jet.health == -30);
    CHECK(world.messages.take().kind == kMessageDestroyed);
    damageObject(world, jet, 80, 0); // no more: it is destroyed once
    CHECK(world.messages.empty());
    CHECK(jet.health == -30);

    const auto runNext = [&world]
    {
        world.clock = world.events.firstDue();
        world.events.runDue(world);
    };

    // 2 steps later the fire that moves with it, and the plume that follows it.
    CHECK(world.events.firstDue() == 1002);
    runNext();
    REQUIRE(world.objects.first()->plume() != nullptr);
    CHECK(world.objects.first()->plume()->followed == &jet);
    CHECK(world.objects.first()->plume()->size == 350 / 4);
    CHECK(world.objects.first()->plume()->age == 0);

    const Effect* fire = world.objects.first()->next()->effect();

    REQUIRE(fire != nullptr);
    CHECK(fire->kind == 0x112);
    CHECK(fire->velocity.x == 100);
    CHECK(fire->lifetime == 0x18);
    CHECK(fire->drag == 0);
    CHECK(fire->scale == 2 * 350);

    // 48 later its smoke, for a time drawn by the health it lost.
    CHECK(world.events.firstDue() == 1002 + 48);
    world.random.seed(0x1234);

    core::random::SimRandom expected(0x1234);
    const int32_t wait = 15 - (expected.draw(31) & 0xFFFF);

    runNext();
    CHECK(world.random.state() == expected.state());

    const Trail* smoke = world.objects.first()->trail();

    REQUIRE(smoke != nullptr);
    CHECK(smoke->followed == &jet);
    CHECK(smoke->kindFlags == kTrailShort);
    CHECK(smoke->colour == 8);
    CHECK(smoke->widthShift == 1);
    CHECK(smoke->width == 4);
    CHECK(world.events.firstDue() == 1050u + static_cast<uint32_t>(wait < 3 ? 2 : wait) * 16);

    // The crash's explosion where it is, too high for a wreck on the ground, and a larger fire.
    runNext();
    fire = firstEffect(world);
    REQUIRE(fire != nullptr);
    CHECK(fire->kind == 0x112);
    CHECK(fire->scale == 8 * 350);
    CHECK(fire->drag == Effect::kNeverMoves);
    CHECK(fire->next()->kind == 0x112);
    CHECK(fire->next()->effect()->scale == 4 * 350);
    CHECK(fire->next()->next()->kind == 0x10A);
    CHECK(world.sounds.at(world.sounds.written() - 1).sound == kSoundSmallHit);
    CHECK(world.hitStore->craterCount == 0);
    CHECK((jet.flags & kObjectAlive) != 0);

    // 20 later its pieces to its right, ahead, to its left and back, each with a trail; the aircraft is finished.
    const uint32_t exploded = world.clock;
    const size_t before = world.objects.count();

    CHECK(world.events.firstDue() == exploded + 20);
    runNext();
    CHECK(world.objects.count() == before + 8);

    const SimObject* object = world.objects.first();
    const int32_t alongX[4] = {-64, 0, 64, 0}; // the last made is the first
    const int32_t alongZ[4] = {0, -64, 0, 64};

    for (int32_t i = 0; i < 4; ++i)
    {
        const Trail* trail = object->trail();

        REQUIRE(trail != nullptr);
        CHECK(trail->kindFlags == (kTrailShort | kTrailOffset));
        CHECK(trail->colour == 7);
        CHECK(trail->widthShift == 4);
        CHECK(trail->width == 0x10);
        object = object->next();
        CHECK(trail->followed == object);

        const Effect* piece = object->effect();

        REQUIRE(piece != nullptr);
        CHECK(piece->kind == kFirstPiece + static_cast<uint32_t>(3 - i));
        CHECK(piece->velocity.x == 100 + alongX[i]);
        CHECK(piece->velocity.y == -20);
        CHECK(piece->velocity.z == 30 + alongZ[i]);
        CHECK(piece->lifetime == 0x1E0);
        CHECK(piece->scale == 0);
        object = object->next();
    }

    CHECK((jet.flags & kObjectAlive) == 0);
    CHECK(world.finishedCount == 1);
    CHECK(world.events.first() == nullptr);
    CHECK(world.destructionsNotMade == 0);
}

namespace
{
// The systems the generator draws from a state on.
template <size_t kCount>
std::array<size_t, kCount> systemsDrawn(uint32_t seed)
{
    core::random::SimRandom random(seed);
    std::array<size_t, kCount> drawn{};

    for (size_t& system : drawn)
    {
        system = static_cast<size_t>(random.draw(15));
    }

    return drawn;
}

// A player in the air with its systems' strengths of the first damage level.
PlayerAircraft& hitPlayer(World& world, uint32_t seed)
{
    for (size_t i = 0; i < World::kSystems; ++i)
    {
        world.systemStrengths[i] = i < 13 ? 10 : 30;
    }

    world.random.seed(seed);
    world.player.health = 80;
    world.player.failures = 0;
    world.player.shake = {};
    world.player.id = 1;

    return world.player;
}
} // namespace

TEST_CASE("hits: a hit on the player goes through its systems until one stands")
{
    // Three different systems of 10 drawn first.
    constexpr uint32_t kSeed = 0x1234;
    const std::array<size_t, 3> drawn = systemsDrawn<3>(kSeed);

    REQUIRE(drawn[0] < 13);
    REQUIRE(drawn[1] < 13);
    REQUIRE(drawn[2] < 13);
    REQUIRE(drawn[0] != drawn[1]);
    REQUIRE(drawn[0] != drawn[2]);
    REQUIRE(drawn[1] != drawn[2]);

    core::random::SimRandom random(kSeed);

    // 4 of the first's 10: one draw, nothing failed, the light shake.
    FreshWorld fresh;
    World& world = fresh.world();
    PlayerAircraft& player = hitPlayer(world, kSeed);

    player.receive(world, {0, 1, kMessageDamaged, 4});
    random.draw(15);
    CHECK(world.random.state() == random.state());
    CHECK(world.systemStrengths[drawn[0]] == 6);
    CHECK(player.failures == 0);
    CHECK(player.shake.hits == 1);
    CHECK(player.shake.pictures == 5);

    // 22: the first two fail, the third keeps 8; the strong shake.
    hitPlayer(world, kSeed);
    player.receive(world, {0, 1, kMessageDamaged, 22});
    random.draw(15);
    random.draw(15);
    CHECK(world.random.state() == random.state());
    CHECK(world.systemStrengths[drawn[0]] == 0);
    CHECK(world.systemStrengths[drawn[1]] == 0);
    CHECK(world.systemStrengths[drawn[2]] == 8);
    CHECK(player.failures == ((1u << drawn[0]) | (1u << drawn[1])));
    CHECK(player.shake.pictures == 9);
    CHECK(player.shake.strongHit);

    // 10 to the last: it has none left but works on, and a second system is drawn for nothing.
    hitPlayer(world, kSeed);
    player.receive(world, {0, 1, kMessageDamaged, 10});
    CHECK(world.systemStrengths[drawn[0]] == 0);
    CHECK(world.systemStrengths[drawn[1]] == 10);
    CHECK(player.failures == 0);

    // Corrected it fails, and no more is drawn.
    world.corrections = {static_cast<uint32_t>(data::Correction::SystemFailure)};
    hitPlayer(world, kSeed);

    core::random::SimRandom one(kSeed);

    one.draw(15);
    player.receive(world, {0, 1, kMessageDamaged, 10});
    CHECK(world.systemStrengths[drawn[0]] == 0);
    CHECK(player.failures == 1u << drawn[0]);
    CHECK(world.random.state() == one.state());

    // Any other hit as before.
    hitPlayer(world, kSeed);
    player.receive(world, {0, 1, kMessageDamaged, 22});
    CHECK(world.systemStrengths[drawn[2]] == 8);
    CHECK(player.failures == ((1u << drawn[0]) | (1u << drawn[1])));
    world.corrections = {};

    // Without health nothing.
    hitPlayer(world, kSeed);
    player.health = 0;
    player.receive(world, {0, 1, kMessageDamaged, 22});
    CHECK(world.random.state() == kSeed);
    CHECK(player.shake.hits == 0);
}

TEST_CASE("hits: the draws of a hit on the player end: 16 from FM15 on, before it with no strength left")
{
    FreshWorld fresh;
    World& world = fresh.world();
    PlayerAircraft& player = hitPlayer(world, 0x1234);

    world.systemStrengths = {};
    player.receive(world, {0, 1, kMessageDamaged, 5});

    core::random::SimRandom random(0x1234);

    for (int n = 0; n < 16; ++n)
    {
        random.draw(15);
    }

    CHECK(world.random.state() == random.state());

    World& older = fresh.again(data::MissionVersion::FM10);

    hitPlayer(older, 0x1234);
    older.systemStrengths = {};
    older.player.receive(older, {0, 1, kMessageDamaged, 5});
    CHECK(older.player.failures == 1u << systemsDrawn<1>(0x1234)[0]);
}

TEST_CASE("hits: a wingman's hit in formation goes to its leader's systems, an FM10 file's others draw")
{
    FreshWorld fresh(data::MissionVersion::FM10);
    World& world = fresh.world();
    PlayerAircraft& player = hitPlayer(world, 0x1234);

    player.id = 0;
    player.flags = kObjectAircraft | kObjectMovingParts;
    world.objects.add(player);

    AiAircraft* wingman = world.newAiAircraft();

    REQUIRE(wingman != nullptr);
    wingman->flags = kObjectAircraft | kObjectMovingParts;
    wingman->pose.position.y = 10000;
    wingman->leader = &player;
    wingman->flightFlags = kFlightJoined;
    world.objects.add(*wingman);
    wingman->receive(world, {0, wingman->id, kMessageDamaged, 4});
    CHECK(world.systemStrengths[systemsDrawn<1>(0x1234)[0]] == 6);
    CHECK(player.shake.hits == 1);

    // Corrected its leader hears of it by the radio and keeps its systems; its own hit as ever.
    world.corrections = {static_cast<uint32_t>(data::Correction::WingmanHit)};
    wingman->receive(world, {0, wingman->id, kMessageDamaged, 4});
    CHECK(player.shake.hits == 1);
    CHECK(world.systemStrengths[systemsDrawn<1>(0x1234)[0]] == 6);
    player.receive(world, {0, player.id, kMessageDamaged, 4});
    CHECK(player.shake.hits == 2);
    world.corrections = {};

    // Alone it only draws its answer's chance.
    wingman->leader = nullptr;
    wingman->flightFlags = 0;

    core::random::SimRandom random(world.random.state());

    random.draw(1);
    wingman->receive(world, {0, wingman->id, kMessageDamaged, 4});
    CHECK(world.random.state() == random.state());
}

TEST_CASE("hits: a runway hit is busy for a while")
{
    for (const data::MissionVersion version : {data::MissionVersion::FM10, data::MissionVersion::FM15})
    {
        FreshWorld fresh(version);
        World& world = fresh.world();
        GroundObject& runway = build(world, kRunway, 0, 0);
        const int32_t slot = world.airfields.nearest(runway.pose.position);

        REQUIRE(slot >= 0);

        Mover bomb;

        explode(world, bomb, bomb.pose.position, {kWarheadPenetrating, 200, 20}, nullptr);
        CHECK(runway.health == 4800);
        CHECK(world.airfields.slot(static_cast<size_t>(slot)).busyUntil ==
              1000 + (version == data::MissionVersion::FM10 ? 0xF00 : 0x2580));
    }
}

TEST_CASE("hits: the smoke plume's ends")
{
    FreshWorld fresh;
    World& world = fresh.world();
    SmokePlume plume;

    plume.makeAt(world, {1, 2, 3}, 400, SmokePlume::kAgeEnd - 2);
    CHECK(plume.size == 100);
    CHECK(plume.pose.position.z == 3);
    CHECK(plume.flags == kObjectSteps);
    CHECK(plume.step(world) == StepResult::Going);
    CHECK(plume.step(world) == StepResult::Finished);

    // One that follows an object: as long as it is in the world.
    Mover aircraft;

    aircraft.flags = kObjectAlive;
    plume.makeFollowing(world, &aircraft, -8);
    CHECK(plume.size == -2);
    CHECK(plume.age == 0);
    CHECK(plume.step(world) == StepResult::Going);
    aircraft.flags = 0;
    CHECK(plume.step(world) == StepResult::Finished);
}

TEST_CASE("hits: a world without the hits' store counts what it does not keep")
{
    FreshWorld fresh;
    World& world = fresh.world();

    world.hitStore = nullptr;

    GroundObject& house = build(world, kHouse, 0, 0);
    Mover bomb;

    bomb.kind = kBomb;
    explode(world, bomb, bomb.pose.position, {kWarheadBlast, 500, 20}, nullptr);
    CHECK(house.health == -400);
    CHECK(world.hitsNotKept == 2);
    CHECK(world.destructionsNotMade == 1);
    CHECK(world.events.first() == nullptr);

    // An aircraft loses its health and is told, but its destruction does not run.
    AiAircraft& jet = *world.newAiAircraft();

    jet.flags = kObjectAircraft;
    jet.health = 1;
    damageObject(world, jet, 1, 0);
    CHECK(world.destructionsNotMade == 2);
    CHECK(world.events.first() == nullptr);
}

TEST_CASE("hits: a missile launched at the player lights its warning, not with the warning system failed")
{
    FreshWorld fresh;
    World& world = fresh.world();
    PlayerAircraft& player = hitPlayer(world, 1);

    player.warnings = {};
    player.receive(world, {0, 1, kMessageLaunched, 0});
    CHECK((player.warnings.bits & Warnings::kLaunchBit) != 0);
    player.warnings = {};
    player.failures = kFailLaunchWarning;
    player.receive(world, {0, 1, kMessageLaunched, 0});
    CHECK((player.warnings.bits & Warnings::kLaunchBit) == 0);
}

TEST_CASE("hits: a building destroyed: corrected with one explosion, its entry without health until the wreck")
{
    FreshWorld fresh;
    World& world = fresh.world();

    world.corrections = {static_cast<uint32_t>(data::Correction::Destruction)};

    GroundObject& building = build(world, kBuilding, 1000, 2000);
    Mover source;

    source.pose.position = {1000, 0, 2000};
    explode(world, source, source.pose.position, {kWarheadPenetrating, 120, 20}, nullptr);
    CHECK(building.health == -20);

    const auto newBy = [&world](uint32_t steps)
    {
        const uint32_t before = world.objects.added();

        world.clock = 1000 + steps;
        world.events.runDue(world);

        return world.objects.added() - before;
    };

    CHECK(newBy(1) == 0);
    CHECK(newBy(2) == 1); // the fire
    CHECK(entryOf(building).kind == kBuilding);
    CHECK(entryOf(building).health == 0);
    CHECK(newBy(22) == 2); // the plume, the explosion
    CHECK(entryOf(building).kind == kBuilding);

    // Another hit finds nothing whole there: no second destruction.
    explode(world, source, source.pose.position, {kWarheadPenetrating, 120, 20}, nullptr);
    CHECK(newBy(26) == 0);
    CHECK(newBy(54) == 0); // the wreck, 32 steps sooner than the original's
    CHECK(entryOf(building).kind == kRuin);
    CHECK(newBy(86) == 0);
    CHECK(world.events.first() == nullptr);
}

TEST_CASE("hits: an object on high ground: looked for by the height above the sea, corrected above the object")
{
    // A house of the map 80 m above the sea, a body 5 m over it moving on: nearCellObjects as the collision asks it.
    for (const bool corrected : {false, true})
    {
        CAPTURE(corrected);

        FreshWorld fresh;
        MapCells& cells = stores().ground.cells;

        cells.addObject(kHouse, {1000, 0, 2000}, 0, 80 * 32);

        GroundQuery query(cells, hitsGame().kinds, {1000, 85 * 32, 2000}, 200 * 32, 0, corrected);

        REQUIRE(query.next());
        CHECK(query.distance() == (corrected ? 5 * 32 : 85 * 32));
        CHECK_FALSE(query.next());

        // On the low ground both see the same.
        cells.addObject(kBuilding, {1000 + 0x40000, 0, 2000}, 0, 0);

        GroundQuery low(cells, hitsGame().kinds, {1000 + 0x40000, 5 * 32, 2000}, 200 * 32, 0, corrected);

        REQUIRE(low.next());
        CHECK(low.distance() == 5 * 32);

        // Whether the cells' objects are looked for at all (below 200 m): 10 m over a unit on a mountain of 290 m is
        // 300 m above the sea, where the original does not look.
        CHECK((cellObjectsLookHeight(300 * 32, 290 * 32, corrected) < 200 * 32) == corrected);
        CHECK(cellObjectsLookHeight(150 * 32, 0, corrected) == 150 * 32);
    }
}
