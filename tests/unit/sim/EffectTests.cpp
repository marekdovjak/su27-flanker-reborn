// sim's effects without the game: the three makings, the step (gravity, drag, the ground, the decoys' flags, the end),
// the drag chute, the decoys (Q) with their trails and their chances, the stores jettisoned and reloaded (Ctrl+W), the
// store's slots used again; every platform (.claude/docs/weapons.md "Effects", "Decoys", "Stations and their release").
#include "sim/Effect.h"
#include "sim/World.h"

#include "unit/Test.h"

#include <array>
#include <cstdint>
#include <new>

using namespace reborn;
using namespace reborn::sim;
using reborn::core::fixed::Vector3i;
using reborn::core::fixed::Vector3s;

namespace
{
constexpr size_t kTestWeapon = 5; // a bomb on stations 1 and 2
constexpr size_t kTestJammer = 6; // a jammer pod on station 3
constexpr uint32_t kStorePylon = 0x123;

GameData& effectsGame()
{
    // On the heap: Symbian B's converter bounds the unit program's static data (build.md "Traps").
    static GameData& game = *new GameData(
        []
        {
            GameData g;
            g.kinds[kKindDecoy].flags = 0x5; // seen by the infrared seekers, and bit 2
            g.kinds[kKindDecoy].health = 1;
            g.kinds[kKindDecoyPuff].flags = 0x6; // seen by the radar's
            g.kinds[kKindDecoyPuff].health = 1;
            g.kinds[kKindDragChute].flags = 0xF800; // the kind's own bits: not the object's
            g.kinds[kKindDragChute].health = 1;
            g.kinds[0x44].radius = 0x300;
            g.kinds[kStorePylon].flags = 0x13;
            g.kinds[kStorePylon].health = 7;
            g.tables.flight.emptyMass = 16380 << 10;
            g.tables.aircraftTypes[0].stationCount = 6;
            data::WeaponTypeData& bomb = g.tables.weaponTypes[kTestWeapon];
            bomb.present = true;
            bomb.kind = 0x220;
            bomb.mass = 500;
            bomb.drag = 9;
            bomb.pylonKind = kStorePylon;
            bomb.shotKind = 0x55;
            bomb.shotKindWhole = 0x55;
            data::WeaponTypeData& jammer = g.tables.weaponTypes[kTestJammer];
            jammer.present = true;
            jammer.kind = 0x1000;
            jammer.mass = 100;
            jammer.drag = 3;
            jammer.pylonKind = kStorePylon;
            g.weapons.stationLayouts[0].present = true;
            g.weapons.stationLayouts[0].count = 6;
            g.weapons.stationLayouts[0].places[1] = {0, -40, 200};
            g.weapons.stationLayouts[0].places[2] = {0, -40, -200};
            g.weapons.stationLayouts[0].places[3] = {100, -40, 0};
            return g;
        }());

    return game;
}

EffectStore& effects()
{
    static EffectStore* store = new EffectStore();

    return *store;
}

TrailStore& trails()
{
    static TrailStore* store = new TrailStore();

    return *store;
}

// A world of nothing with the stores, its player placed in the air (not in its list), flying along x.
World& freshWorld(data::MissionVersion version = data::MissionVersion::FM15)
{
    static World* world = nullptr;

    if (world != nullptr)
    {
        world->~World();
        world = new (world) World(effectsGame());
    }
    else
    {
        world = new World(effectsGame());
    }

    effects().reset();
    trails().reset();
    world->effectStore = &effects();
    world->trailStore = &trails();
    world->version = version;
    world->clock = 1000;
    world->random.seed(0x12345678);

    PlayerAircraft& player = world->player;

    world->playerPlaced = true;
    player.kind = 0x44;
    player.flags = kObjectAlive | kObjectSteps | kObjectAircraft;
    player.health = 640;
    player.regime = PlayerAircraft::kRegimeFlight;
    player.pose.axes = core::fixed::identityAxes();
    player.pose.position = {100000, 20000, -50000};
    player.speed = 500;
    player.velocity = {400, 0, 0};
    player.decoys.fill(PlayerDecoys::kFull);
    player.failures = 0;
    player.typeIndex = 0;

    return *world;
}

const Effect* effectOf(const SimObject* object)
{
    return object != nullptr ? object->effect() : nullptr;
}

// The objects of the list from its head.
std::array<SimObject*, 8> listed(World& world)
{
    std::array<SimObject*, 8> out{};
    size_t n = 0;

    for (SimObject* object = world.objects.first(); object != nullptr && n < out.size(); object = object->next())
    {
        out[n++] = object;
    }

    return out;
}
} // namespace

TEST_CASE("effects: the drag chute lies on the ground under the aircraft along its nose and never moves")
{
    World& world = freshWorld();

    world.player.pose.axes.axis[0] = {0x2B6E, 0x400, 0x2FBC}; // a nose a little up: the chute keeps it as given
    dropDragChute(world, world.player);

    const Effect* chute = effectOf(world.objects.first());

    REQUIRE(chute != nullptr);
    CHECK(chute->kind == kKindDragChute);
    CHECK(chute->id == 1);
    CHECK(chute->flags == (kObjectAlive | kObjectMovingParts)); // the kind's own bits left out
    CHECK(chute->health == 1);
    CHECK(chute->pose.position.x == 100000);
    CHECK(chute->pose.position.y == 0);
    CHECK(chute->pose.position.z == -50000);
    CHECK(chute->speed == 0);
    CHECK(chute->velocity.x == 0);
    CHECK(chute->lifetime == 0x280);
    CHECK(chute->drag == -1);
    CHECK(chute->created == 1000);
    CHECK(chute->poseFine.position.x == 100000 * 8);
    CHECK(chute->drawn.position.x == chute->pose.position.x);

    // Its axes orthonormalised from the nose with the up axis straight up.
    CHECK(chute->pose.axes.axis[1].x != 0);

    Effect& e = const_cast<Effect&>(*chute);

    for (int32_t i = 1; i <= 0x280; ++i)
    {
        REQUIRE(e.step(world) == StepResult::Going);
        e.flightModelStep(world);
    }

    CHECK(e.age == 0x280);
    CHECK(e.pose.position.x == 100000);
    CHECK(e.step(world) == StepResult::Finished);
}

TEST_CASE("effects: Q drops a puff and two decoys with their trails, one pair every 0x20 steps while any are left")
{
    World& world = freshWorld(data::MissionVersion::FM10);
    const uint32_t soundsBefore = world.sounds.written();

    world.handleKey(kKeyQ);
    CHECK(world.player.decoys.count == PlayerDecoys::kFull - 1);
    CHECK(world.player.decoys.nextClock == 1000 + 0x20);
    REQUIRE(world.sounds.written() == soundsBefore + 1);
    CHECK(world.sounds.at(soundsBefore).sound == 0xC);

    // In the list from its head: the second decoy's trail, the second decoy, the first's trail, the first, the puff.
    const std::array<SimObject*, 8> list = listed(world);
    const Effect* puff = effectOf(list[4]);
    const Effect* right = effectOf(list[3]);
    const Effect* left = effectOf(list[1]);

    REQUIRE(puff != nullptr);
    REQUIRE(right != nullptr);
    REQUIRE(left != nullptr);
    REQUIRE(list[2] != nullptr);
    REQUIRE(list[0] != nullptr);

    const Trail* rightTrail = list[2]->trail();
    const Trail* leftTrail = list[0]->trail();

    REQUIRE(rightTrail != nullptr);
    REQUIRE(leftTrail != nullptr);
    CHECK(puff->id == 1);
    CHECK(right->id == 2);
    CHECK(rightTrail->id == 3);
    CHECK(left->id == 4);
    CHECK(leftTrail->id == 5);
    CHECK(rightTrail->followed == right);
    CHECK(leftTrail->followed == left);
    CHECK(rightTrail->kindFlags == kTrailShort); // a missile's flag dropped: a decoy is none
    CHECK(rightTrail->colour == 7);
    CHECK(rightTrail->widthShift == 4);
    CHECK(rightTrail->width == 0x10);

    CHECK(puff->kind == kKindDecoyPuff);
    CHECK(right->kind == kKindDecoy);

    // FM10: the kinds' flags kept whole.
    CHECK(puff->flags == (kObjectAlive | kObjectMovingParts | 0x6));
    CHECK(right->flags == (kObjectAlive | kObjectMovingParts | 0x5));

    // A third of the radius (0x300 << 5) behind: -0x2000 along x; the up axis >> 8 on the velocity.
    CHECK(puff->pose.position.x == 100000 - 0x2000);
    CHECK(puff->pose.position.y == 20000);
    CHECK(puff->velocity.x == 400);
    CHECK(puff->velocity.y == 0x40);
    CHECK(puff->velocity.z == 0);
    CHECK(puff->lifetime == 0x140);
    CHECK(puff->drag == (0x2333 >> 4));
    CHECK(puff->velocityFine.x == 400 << 14);

    // The decoys 0x80 to either side (the right axis >> 7), thrown apart by 0x10 (>> 10).
    CHECK(right->pose.position.z == -50000 + 0x80);
    CHECK(left->pose.position.z == -50000 - 0x80);
    CHECK(right->velocity.z == 0x10);
    CHECK(left->velocity.z == -0x10);
    CHECK(right->drag == (0x51E >> 4));
    CHECK(left->drag == (0x3D7 >> 4));
    CHECK(right->lifetime == 0xA0);
    CHECK(right->speed == static_cast<int32_t>(core::fixed::length(right->velocity)));

    // Not again before the next drop is allowed.
    world.handleKey(kKeyQ);
    CHECK(world.player.decoys.count == PlayerDecoys::kFull - 1);
    world.clock = 1000 + 0x20;
    world.handleKey(kKeyQ);
    CHECK(world.player.decoys.count == PlayerDecoys::kFull - 2);

    // None with the dispenser failed, none left, none on the ground.
    world.clock += 0x20;
    world.player.failures = kFailDecoys;
    world.handleKey(kKeyQ);
    CHECK(world.player.decoys.count == PlayerDecoys::kFull - 2);
    world.player.failures = 0;
    world.player.regime = PlayerAircraft::kRegimeGround;
    world.handleKey(kKeyQ);
    CHECK(world.player.decoys.count == PlayerDecoys::kFull - 2);
    world.player.regime = PlayerAircraft::kRegimeFlight;
    world.player.decoys.count = 0;
    world.handleKey(kKeyQ);
    CHECK(world.player.decoys.count == 0);
    CHECK(world.objects.count() == 10);
}

TEST_CASE("effects: from FM11 the decoys keep their seekers' flags only by chance")
{
    World& world = freshWorld(data::MissionVersion::FM15);
    core::random::SimRandom expected(0x12345678);

    // The puff (flag 2): a draw of 3; each decoy (flag 1): a draw of 2.
    const bool puffKeeps = static_cast<int16_t>(expected.draw(3)) != 0;
    const bool rightKeeps = static_cast<int16_t>(expected.draw(2)) != 0;
    const bool leftKeeps = static_cast<int16_t>(expected.draw(2)) != 0;

    dropDecoys(world, world.player);
    CHECK(world.random.state() == expected.state());

    const std::array<SimObject*, 8> list = listed(world);

    REQUIRE(list[4] != nullptr);
    REQUIRE(list[3] != nullptr);
    REQUIRE(list[1] != nullptr);
    CHECK(((list[4]->flags & kObjectSeenByRadar) != 0) == puffKeeps);
    CHECK(((list[3]->flags & kObjectSeenByInfrared) != 0) == rightKeeps);
    CHECK(((list[1]->flags & kObjectSeenByInfrared) != 0) == leftKeeps);
    CHECK((list[3]->flags & 0x4) != 0);

    // A failure of the dispenser takes the decoys left.
    world.player.decoys.count = 7;

    FailureEvent failure;

    failure.failures = kFailDecoys;
    failure.delay = 0;
    failure.run(world);
    CHECK(world.player.decoys.count == 0);
}

TEST_CASE("effects: the step: gravity and drag on the fine velocity, the nose every 4th step, the flags' ages, the end")
{
    World& world = freshWorld(data::MissionVersion::FM10);
    Effect& e = *world.newEffect();

    e.makeMoving(world, kKindDecoy, {0, 5000, 0}, {400, 100, 0}, 0x70, 0x400, 0);
    CHECK(e.drag == 0x40);

    // Step 1: y less gravity, then each part less its drag's share (>> 14).
    REQUIRE(e.step(world) == StepResult::Going);

    const int32_t y0 = (100 << 14) - Effect::kGravity;

    CHECK(e.velocityFine.x == (400 << 14) - (((400 << 14) * 0x40) >> 14));
    CHECK(e.velocityFine.y == y0 - static_cast<int32_t>((static_cast<int64_t>(y0) * 0x40) >> 14));
    CHECK(e.velocity.x == static_cast<int16_t>(e.velocityFine.x >> 14));
    CHECK(e.velocity.y == static_cast<int16_t>(e.velocityFine.y >> 14));

    // The older modes' move: the velocity on the position once a step.
    e.oldStep(world);
    CHECK(e.pose.position.x == e.velocity.x);

    for (int32_t i = 2; i < Effect::kInfraredUntil; ++i)
    {
        e.step(world);
    }

    CHECK((e.flags & kObjectSeenByInfrared) != 0);
    e.step(world);
    CHECK((e.flags & kObjectSeenByInfrared) == 0);
    CHECK((e.flags & 0x4) != 0);

    // Every 4th step the nose along the fine velocity and the speed its length.
    CHECK(e.pose.axes.axis[0].y < 0);
    CHECK(e.speed == static_cast<int32_t>(core::fixed::length(e.velocity)));

    while (e.age < 0x70)
    {
        e.step(world);
    }

    CHECK(e.step(world) == StepResult::Finished);

    // On the ground it lies still; a store jettisoned (a weapon's) is finished there.
    Effect& g = *world.newEffect();

    g.makeMoving(world, kKindDecoy, {0, 0, 0}, {10, -10, 0}, 0x100, 0, 0);
    CHECK(g.step(world) == StepResult::Going);
    CHECK(g.speed == 0);
    CHECK(g.velocity.x == 0);
    g.flags |= kObjectWeapon;
    g.speed = 5;
    g.pose.position.y = -3;
    CHECK(g.step(world) == StepResult::Finished);
    CHECK(g.pose.position.y == 0);

    // Still: the identity at its place, never moving.
    Effect& s = *world.newEffect();

    s.makeStill(world, kKindDecoyPuff, {7, 8, 9}, 20, 0x2000);
    CHECK(s.drag == Effect::kNeverMoves);
    CHECK(s.scale == 0x2000);
    CHECK(s.pose.axes.axis[0].x == 0x4000);
    CHECK(s.pose.position.z == 9);
    CHECK(s.step(world) == StepResult::Going);

    // Along a vertical direction: its up axis along x; the speed's low 16 bits for the velocity.
    Effect& a = *world.newEffect();

    a.makeAlong(world, kKindDecoyPuff, {0, 0, 0}, 0x10100, {0, 0x4000, 0}, 30, 0x100);
    CHECK(a.speed == 0x10100);
    CHECK(a.velocity.y == 0x100);
    CHECK(a.velocity.x == 0);
    CHECK(a.pose.axes.axis[0].y == 0x4000);
    CHECK(a.pose.axes.axis[1].x == 0x4000);
    CHECK(a.drag == 0x10);
}

TEST_CASE("effects: a slot is used again only when its effect has left the world and no trail follows it")
{
    World& world = freshWorld(data::MissionVersion::FM10);

    dropDecoys(world, world.player);

    const Effect* first = world.newEffect();

    REQUIRE(first != nullptr);
    CHECK(first == &effects().effects[3]);

    // Every effect of the list gone (as finished and removed): the puff's slot comes free, the decoys' stay while their
    // trails are in the world.
    for (Effect& e : effects().effects)
    {
        if (e.id != 0)
        {
            world.objects.remove(e);
        }
    }

    // A slot is taken when its effect is added: until then it stays free.
    Effect* again = world.newEffect();

    REQUIRE(again == &effects().effects[0]);
    CHECK(world.newEffect() == again);
    again->makeStill(world, kKindDecoyPuff, {0, 0, 0}, 10, 0);
    world.objects.add(*again);

    Effect* next = world.newEffect();

    REQUIRE(next == &effects().effects[3]);
    next->makeStill(world, kKindDecoyPuff, {0, 0, 0}, 10, 0);
    world.objects.add(*next);
    CHECK(world.newEffect() == &effects().effects[4]);

    for (Trail& t : trails().trails)
    {
        if (t.id != 0)
        {
            world.objects.remove(t);
        }
    }

    CHECK(world.newEffect() == &effects().effects[1]);

    world.effectStore = nullptr;
    CHECK(world.newEffect() == nullptr);
    CHECK(world.effectsNotMade == 1);
}

TEST_CASE("effects: Ctrl+W jettisons the first loaded pair of stations in the air and reloads them on the ground")
{
    World& world = freshWorld(data::MissionVersion::FM10);
    PlayerAircraft& player = world.player;
    std::array<uint32_t, 12> extra{};

    extra[1] = (kTestWeapon << 16) | 1;
    extra[2] = (kTestWeapon << 16) | 1;
    extra[3] = (kTestJammer << 16) | 1;
    player.groupExtra = extra;
    REQUIRE(player.stations.load(extra, world.game.tables));
    player.engines.fuel = 5000 << 10;
    player.massFine = player.engines.fuel + world.game.tables.flight.emptyMass + (1100 << 10);
    player.mass = player.massFine >> 12;
    player.aero.storesDrag = 21;
    player.ecm = kEcmPod;

    world.handleKey(kKeyCtrl);
    world.handleKey(kKeyW);

    // Stations 1 and 2 dropped (a pair ends at the even one), the jammer on 3 kept.
    CHECK(player.stations.station[1].weapon == -1);
    CHECK(player.stations.station[2].weapon == -1);
    CHECK(player.stations.station[1].count == 0);
    CHECK(player.stations.station[3].weapon == static_cast<int32_t>(kTestJammer));
    CHECK((player.stations.emptied & 0x6) == 0x6);
    CHECK((player.cockpit & kCockpitReload) != 0);
    CHECK(player.aero.storesDrag == 21 - 2 * 9);
    CHECK(player.massFine == player.engines.fuel + world.game.tables.flight.emptyMass + (100 << 10));

    const std::array<SimObject*, 8> list = listed(world);
    const Effect* second = effectOf(list[0]);
    const Effect* first = effectOf(list[1]);

    REQUIRE(first != nullptr);
    REQUIRE(second != nullptr);
    CHECK(first->kind == kStorePylon);
    CHECK(first->droppedStore);
    CHECK(first->flags == (kObjectAlive | kObjectMovingParts | kObjectWeapon | 0x3)); // 0x10 of its kind's cleared
    CHECK(first->health == 7);
    CHECK(first->pose.position.x == 100000);
    CHECK(first->pose.position.y == 20000 - 40);
    CHECK(first->pose.position.z == -50000 + 200);
    CHECK(second->pose.position.z == -50000 - 200);
    CHECK(first->velocity.x == 400);
    CHECK(first->velocity.y == -0x10); // less the up axis >> 10
    CHECK(first->lifetime == 0x140);
    CHECK(first->drag == (0x23D >> 4));

    // Again: the jammer pod, its jamming off and to send.
    world.handleKey(kKeyW);
    CHECK(player.stations.station[3].weapon == -1);
    CHECK(player.ecm == 0xC0);

    // Not while rolling fast.
    player.ecm = 0;
    player.rates.x = 0xCC;
    world.handleKey(kKeyW);
    CHECK(player.ecm == 0);

    // On the ground at rest after the jettison: the stations again, the mass and the drag summed (onto the drag
    // there), the decoys filled.
    player.regime = PlayerAircraft::kRegimeGround;
    player.speed = 0;
    player.decoys.count = 3;

    const int32_t dragBefore = player.aero.storesDrag;

    world.handleKey(kKeyW);
    CHECK(player.stations.station[1].weapon == static_cast<int32_t>(kTestWeapon));
    CHECK(player.stations.station[3].weapon == static_cast<int32_t>(kTestJammer));
    CHECK(player.decoys.count == PlayerDecoys::kFull);
    CHECK(player.aero.storesDrag == dragBefore + 9 + 9 + 3);
    CHECK(player.massFine == player.engines.fuel + world.game.tables.flight.emptyMass + (1100 << 10));
    CHECK(player.mass == (player.massFine >> 12));
    CHECK((player.cockpit & kCockpitReload) == 0);

    // Only once.
    world.handleKey(kKeyW);
    CHECK(player.aero.storesDrag == dragBefore + 9 + 9 + 3);

    // Corrected: the stores' alone, whatever was there.
    world.corrections = {static_cast<uint32_t>(data::Correction::ReloadDrag)};
    player.cockpit = static_cast<uint16_t>(player.cockpit | kCockpitReload);
    world.handleKey(kKeyW);
    CHECK(player.aero.storesDrag == 9 + 9 + 3);
}
