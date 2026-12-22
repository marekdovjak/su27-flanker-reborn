// sim's weapons in the air without the game: what a station's release and launch do to the station, the player's mass
// and drag and the world, the shells' and rockets' making and end, the store's slots; every platform
// (.claude/docs/weapons.md "Stations and their release", "Shells and rockets").
#include "sim/Shell.h"
#include "sim/WeaponStore.h"
#include "sim/World.h"

#include "unit/Test.h"

#include <cstdint>
#include <new>

using namespace reborn;
using namespace reborn::sim;
using reborn::core::fixed::Vector3i;
using reborn::core::fixed::Vector3s;

namespace
{
constexpr int32_t kGun = 1;
constexpr int32_t kPod = 3;    // a pod of rockets: what flies is not what hangs
constexpr int32_t kRocket = 4; // one large rocket: what flies hangs
constexpr uint32_t kShellKind = 0x40;
constexpr uint32_t kRocketKind = 0x41;
constexpr uint32_t kPodKind = 0x42;

data::WeaponType& addWeapon(GameData& g, int32_t slot, uint32_t kind)
{
    data::WeaponType& type = g.weapons.types[static_cast<size_t>(slot)];
    type.present = true;
    type.kind = kind;
    data::WeaponTypeData& store = g.tables.weaponTypes[static_cast<size_t>(slot)];
    store.present = true;
    store.kind = kind;
    store.mass = 100;
    store.drag = 5;
    return type;
}

GameData& weaponsGame()
{
    static GameData game = []
    {
        GameData g;
        g.kinds[kShellKind].health = 2;
        g.kinds[kShellKind].flags = 0x101;
        data::WeaponType& gun = addWeapon(g, kGun, 0x101);
        gun.pylonKind = 0xCE;
        gun.shotKind = static_cast<int16_t>(kShellKind);
        gun.tail[0] = 1600; // the muzzle speed
        gun.warhead = {1, 12, 0};
        data::WeaponType& pod = addWeapon(g, kPod, 0x320);
        pod.pylonKind = static_cast<int32_t>(kPodKind);
        pod.shotKind = static_cast<int16_t>(kRocketKind);
        pod.tail[0] = 800;
        pod.warhead = {6, 60, 500};
        data::WeaponType& rocket = addWeapon(g, kRocket, 0x320);
        rocket.pylonKind = static_cast<int32_t>(kRocketKind);
        rocket.shotKind = static_cast<int16_t>(kRocketKind);
        rocket.tail[0] = 800;
        data::StationLayout& layout = g.weapons.stationLayouts[0];
        layout.present = true;
        layout.count = 6;
        layout.places[0] = {300, 20, 40};
        layout.places[1] = {0, -40, 200};
        layout.places[2] = {0, -40, -200};
        return g;
    }();
    return game;
}

WeaponStore& weapons()
{
    static WeaponStore* store = new WeaponStore();
    return *store;
}

TrailStore& trails()
{
    static TrailStore* store = new TrailStore();
    return *store;
}

// A world of nothing with the stores, its player in the air along x, 5 km high.
World& freshWorld(data::MissionVersion version = data::MissionVersion::FM15)
{
    static World* world = nullptr;
    if (world != nullptr)
    {
        world->~World();
        world = new (world) World(weaponsGame());
    }
    else
    {
        world = new World(weaponsGame());
    }
    weapons().reset();
    trails().reset();
    world->weaponStore = &weapons();
    world->trailStore = &trails();
    world->version = version;
    world->clock = 1000;
    PlayerAircraft& player = world->player;
    world->playerPlaced = true;
    player.id = 77;
    player.flags = kObjectAlive | kObjectSteps | kObjectAircraft;
    player.health = 640;
    player.pose.axes = core::fixed::identityAxes();
    player.pose.position = {100000, 160000, -50000};
    player.speed = 400;
    player.velocity = {400, 8, 0};
    player.typeIndex = 0;
    player.massFine = 20000 << 10;
    player.mass = player.massFine >> 12;
    player.aero.storesDrag = 50;
    return *world;
}

const Shell* newestShell(World& world)
{
    SimObject* first = world.objects.first();
    return first != nullptr && first->weapon() != nullptr ? first->weapon()->shell() : nullptr;
}
} // namespace

TEST_CASE("weapons: the gun's shell leaves its station ahead of the aircraft, one round and its mass less")
{
    World& world = freshWorld();
    PlayerAircraft& player = world.player;
    player.stations.station[0] = {kGun, 75};
    player.stations.release(world, player, 0, nullptr);
    CHECK(player.stations.station[0].count == 74);
    // The original's: a gun's station empties at every release (its pylon shows nothing); the trigger takes its rounds.
    CHECK(player.stations.station[0].weapon == -1);
    CHECK(player.stations.emptied == 1);
    CHECK(player.massFine == (20000 - 100) << 10);
    CHECK(player.mass == player.massFine >> 12);
    CHECK(player.aero.storesDrag == 45);
    const Shell* shell = newestShell(world);
    REQUIRE(shell != nullptr);
    CHECK(shell->id == 1);
    CHECK(shell->kind == kShellKind);
    CHECK(shell->health == 2);
    CHECK((shell->flags & kObjectAlive) != 0);
    CHECK(shell->shooterId == 77);
    CHECK(shell->weaponType == kGun);
    CHECK(shell->created == 1000);
    CHECK(shell->lifetime == 0x90);
    CHECK(shell->pose.position.x == 100000 + 300);
    CHECK(shell->pose.position.y == 160000 + 20);
    CHECK(shell->pose.position.z == -50000 + 40);
    CHECK(shell->velocity.x == 400 + 1600);
    CHECK(shell->velocity.y == 8);
    CHECK(shell->velocityFine.x == 2000 << 14);
    CHECK(shell->collision.countdown == 2);
    CHECK(shell->collision.flags == (kCollideTerrain | kCollideCellObjects | kCollideObjects | kCollideSkipKinds));
}

TEST_CASE("weapons: a pod keeps its place when empty, a large rocket's station empties, an empty station gives nothing")
{
    World& world = freshWorld();
    PlayerAircraft& player = world.player;
    player.stations.station[1] = {kPod, 2};
    player.stations.station[2] = {kRocket, 1};
    player.stations.release(world, player, 1, nullptr);
    player.stations.release(world, player, 1, nullptr);
    CHECK(player.stations.station[1].count == 0);
    CHECK(player.stations.station[1].weapon == kPod);
    CHECK(player.stations.emptied == 0);
    CHECK(player.massFine == (20000 - 200) << 10);
    player.stations.release(world, player, 1, nullptr); // empty now
    CHECK(player.massFine == (20000 - 200) << 10);
    CHECK(weapons().shells.slots[2].id == 0);
    player.stations.release(world, player, 2, nullptr);
    CHECK(player.stations.station[2].weapon == -1);
    CHECK(player.stations.emptied == 4);
    player.stations.release(world, player, 2, nullptr);
    player.stations.release(world, player, 12, nullptr);
    player.stations.release(world, player, -1, nullptr);
    CHECK(player.massFine == (20000 - 300) << 10);
    CHECK(weapons().shells.slots[3].id == 0);
}

TEST_CASE("weapons: a shell falls by gravity, meets the sea and goes off there")
{
    World& world = freshWorld();
    PlayerAircraft& player = world.player;
    player.pose.position.y = 400;
    player.velocity = {400, -80, 0};
    player.stations.station[1] = {kPod, 8};
    player.stations.release(world, player, 1, nullptr);
    REQUIRE(newestShell(world) != nullptr);
    Shell& shell = weapons().shells.slots[0];
    shell.collision.flags = static_cast<uint8_t>(shell.collision.flags & ~kCollideTerrain); // no map here: the sea alone
    int32_t steps = 0;
    while (shell.step(world) == StepResult::Going)
    {
        for (int32_t i = 0; i < 8; ++i) // the moves of a step at 128 Hz
        {
            shell.flightModelStep(world);
        }
        REQUIRE(++steps < 0x90);
    }
    // 360 units down at 80 a step and a little more each: in the fifth step.
    CHECK(steps == 4);
    CHECK(world.wentOff.count == 1);
    CHECK(world.wentOff.source == &shell);
    CHECK(world.wentOff.hit == nullptr);
    CHECK(world.wentOff.warhead.kind == 6);
    CHECK(world.wentOff.warhead.damage == 60);
    CHECK(world.wentOff.at.y == 0);
}

TEST_CASE("weapons: a shell that meets nothing goes off at its time's end; an aimed one lasts what it is given")
{
    World& world = freshWorld();
    PlayerAircraft& player = world.player;
    player.velocity = {400, 0, 0};
    player.stations.station[1] = {kPod, 8};
    player.stations.release(world, player, 1, nullptr);
    Shell& shell = weapons().shells.slots[0];
    int32_t steps = 1;
    while (shell.step(world) == StepResult::Going)
    {
        ++steps;
    }
    CHECK(steps == 0x90);
    CHECK(world.wentOff.count == 1);

    // A unit's: the nose along the aim, no terrain before FM11, nobody's.
    World& old = freshWorld(data::MissionVersion::FM10);
    Shell& aimed = *old.newShell();
    aimed.makeAimed(old, {0, 0x4000, 0}, {10, 20000, 30}, static_cast<uint8_t>(kGun), nullptr, 3);
    CHECK(aimed.shooterId == 0);
    CHECK(aimed.collision.flags == kCollideObjects);
    CHECK(aimed.collision.countdown == 1);
    CHECK(aimed.velocity.y == 1600);
    CHECK(aimed.velocity.x == 0);
    CHECK(aimed.pose.axes.axis[0].y == 0x4000);
    CHECK(aimed.pose.axes.axis[1].z == 0x4000);
    old.objects.add(aimed);
    CHECK(aimed.step(old) == StepResult::Going);
    CHECK(aimed.step(old) == StepResult::Going);
    CHECK(aimed.step(old) == StepResult::Finished);
    World& later = freshWorld(data::MissionVersion::FM11);
    Shell& other = *later.newShell();
    other.makeAimed(later, {0x4000, 0, 0}, {0, 20000, 0}, static_cast<uint8_t>(kGun), &later.player, 3);
    CHECK(other.shooterId == 77);
    CHECK(other.collision.flags == (kCollideObjects | kCollideTerrain));
}

TEST_CASE("weapons: a slot is used again once its shell has left the world; without a store nothing is made")
{
    World& world = freshWorld();
    PlayerAircraft& player = world.player;
    player.stations.station[1] = {kPod, 20};
    player.stations.release(world, player, 1, nullptr);
    player.stations.release(world, player, 1, nullptr);
    CHECK(world.newShell() == &weapons().shells.slots[2]);
    world.objects.remove(weapons().shells.slots[0]);
    CHECK(world.newShell() == &weapons().shells.slots[0]);
    world.weaponStore = nullptr;
    const int32_t before = player.massFine;
    player.stations.release(world, player, 1, nullptr);
    CHECK(world.weaponsNotMade == 1);
    CHECK(player.massFine == before - (100 << 10)); // the store is gone all the same
}
