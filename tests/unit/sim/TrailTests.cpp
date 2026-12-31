// sim's trails without the game: the T key's two smoke trails made and let go, a trail's places in its ring, its origin
// moved, its age and end, the store's slots used again, what the picture's snapshot takes of a trail's object; every
// platform (.claude/docs/sim.md "Trails", "Tests").
#include "sim/Trail.h"
#include "sim/World.h"

#include "scene/FrameSnapshot.h"
#include "scene/Views.h"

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
GameData& smokeGame()
{
    static GameData& game = *new GameData(
        []
        {
            GameData g;
            g.tables.smokeOffsets = {{{-185, 0, -464}, {-185, 0, 464}}};
            g.tables.engineNozzles = {{{-400, -32, -80}, {-400, -32, 80}}};
            return g;
        }()); // (large: on the heap)

    return game;
}

TrailStore& store()
{
    static TrailStore* trails = new TrailStore();

    return *trails;
}

// A world of nothing with a trail store, its player in the world (not in its list) flying along x at the speed 500.
World& freshWorld()
{
    static World* world = nullptr;

    if (world != nullptr)
    {
        world->~World();
        world = new (world) World(smokeGame());
    }
    else
    {
        world = new World(smokeGame());
    }

    store().reset();
    world->trailStore = &store();
    world->version = data::MissionVersion::FM15;
    world->clock = 1000;
    world->player.flags = kObjectAlive | kObjectSteps | kObjectAircraft;
    world->player.pose.axes = core::fixed::identityAxes();
    world->player.pose.position = {100000, 2000, -50000};
    world->player.speed = 500;
    world->player.velocity = {400, 0, 0};

    return *world;
}

// The step of every trail of the list, the finished removed (as the world's step does with its objects).
void stepTrails(World& world)
{
    std::array<SimObject*, 16> finished{};
    size_t count = 0;

    for (SimObject* object = world.objects.first(); object != nullptr; object = object->next())
    {
        if (object->trail() != nullptr && object->step(world) == StepResult::Finished && count < finished.size())
        {
            finished[count++] = object;
        }
    }

    for (size_t i = 0; i < count; ++i)
    {
        world.objects.remove(*finished[i]);
    }
}

const Trail* trailOf(const SimObject* object)
{
    return object != nullptr ? object->trail() : nullptr;
}
} // namespace

TEST_CASE("trails: T makes the player's two smoke trails, the second at the list's head; T again lets them go")
{
    World& world = freshWorld();

    world.handleKey(kKeyT);
    REQUIRE(world.playerSmoke[0] != nullptr);
    REQUIRE(world.playerSmoke[1] != nullptr);

    const Trail* second = trailOf(world.objects.first());

    REQUIRE(second != nullptr);

    const Trail* first = trailOf(second->next());

    REQUIRE(first != nullptr);

    const Trail& a = *first;
    const Trail& b = *second;

    CHECK(&a == world.playerSmoke[0]);
    CHECK(&b == world.playerSmoke[1]);
    CHECK(a.id == 1);
    CHECK(b.id == 2);
    CHECK(a.flags == (kObjectAlive | kObjectSteps));
    CHECK(a.kind == 0);
    CHECK(a.side == 0);
    CHECK(a.kindFlags == kTrailOffset);
    CHECK(a.colour == 0xC);
    CHECK(b.colour == 9);
    CHECK(a.widthShift == 2);
    CHECK(a.width == 0);

    // The offsets >> 3 (arithmetic).
    CHECK(a.offset.x == -24);
    CHECK(a.offset.z == -58);
    CHECK(b.offset.z == 58);
    CHECK(a.steps == Trail::kFirstSteps);
    CHECK(a.head == Trail::kLastPoint);
    CHECK(a.tail == Trail::kLastPoint);
    CHECK(a.followed == &world.player);

    // The origin 8 units of its nose ahead of the player (the nose's 0x4000 times 8).
    CHECK(a.pose.position.x == 100000 + 0x20000);
    CHECK(a.pose.position.y == 2000);
    CHECK(a.drawn.position.x == a.pose.position.x);
    CHECK(a.poseFine.position.x == (100000 + 0x20000) * 8);

    world.handleKey(kKeyT);
    CHECK(world.playerSmoke[0] == nullptr);
    CHECK(world.playerSmoke[1] == nullptr);
    CHECK(a.followed == nullptr);
    CHECK(b.followed == nullptr);
    CHECK(world.objects.count() == 2);

    // Let go, each ages and is finished at the 240th step.
    for (int i = 0; i < 239; ++i)
    {
        stepTrails(world);
    }

    CHECK(world.objects.count() == 2);
    CHECK(a.age == 239);
    stepTrails(world);
    CHECK(world.objects.count() == 0);
}

TEST_CASE("trails: the newest place each step, a new one every 4th, the origin moved when the ring comes round")
{
    World& world = freshWorld();

    world.handleKey(kKeyT);

    const Trail& a = *world.playerSmoke[0];
    const Vector3i origin = a.pose.position;

    // Step 1: the first place, the player's position less the origin >> 3, its velocity's eighth and the offset
    // turned by its axes (here the identity) on.
    stepTrails(world);
    CHECK(a.steps == 0xFFFF);
    CHECK(a.head == Trail::kLastPoint);

    const Vector3s first = a.points[Trail::kLastPoint];

    CHECK(first.x == static_cast<int16_t>(((100000 - origin.x) >> 3) + (400 >> 3) - 24));
    CHECK(first.y == 0);
    CHECK(first.z == static_cast<int16_t>(((-50000 - origin.z) >> 3) - 58));

    // Step 2 (the steps 0x10000): a new place.
    world.player.pose.position.x += 400;
    stepTrails(world);
    CHECK(a.head == Trail::kLastPoint - 1);
    CHECK(a.points[Trail::kLastPoint].x == first.x); // the older place kept
    CHECK(a.points[Trail::kLastPoint - 1].x == static_cast<int16_t>(first.x + 50));

    // Every 4th step on: 37 more places bring the newest to 1, the next to 0; the ring's end stays at 39.
    for (int i = 0; i < 4 * 37; ++i)
    {
        stepTrails(world);
    }

    CHECK(a.head == 1);
    CHECK(a.tail == Trail::kLastPoint);

    for (int i = 0; i < 4; ++i)
    {
        stepTrails(world);
    }

    CHECK(a.head == 0);
    CHECK(a.tail == Trail::kLastPoint);

    // The next comes round: the origin moved to the player, the places shifted by the move, the newest at 39 and the
    // ring's end one before it.
    const Vector3s before = a.points[5];
    const Vector3i oldOrigin = a.pose.position;

    world.player.pose.position.x += 8000;

    for (int i = 0; i < 4; ++i)
    {
        stepTrails(world);
    }

    CHECK(a.head == Trail::kLastPoint);
    CHECK(a.tail == Trail::kLastPoint - 1);
    CHECK(a.pose.position.x == world.player.pose.position.x + 0x20000);
    CHECK(oldOrigin.x - a.pose.position.x == -8400);
    CHECK(a.points[5].x == static_cast<int16_t>(before.x - 1050));
    CHECK(a.points[5].z == before.z);
}

TEST_CASE("trails: a smoke trail is cut below the speed 10 and above 0x294; a trail of an object gone ages")
{
    World& world = freshWorld();

    world.handleKey(kKeyT);

    const Trail& a = *world.playerSmoke[0];

    world.player.speed = 0x295;
    stepTrails(world);
    CHECK(a.followed == nullptr);
    CHECK(world.playerSmoke[0] == nullptr);
    CHECK(world.playerSmoke[1] == nullptr);
    CHECK(a.age == 0);
    stepTrails(world);
    CHECK(a.age == 1);

    World& again = freshWorld();

    again.handleKey(kKeyT);

    const Trail& b = *again.playerSmoke[1];

    again.player.speed = 10;
    stepTrails(again);
    CHECK(b.followed == &again.player);
    again.player.flags &= ~kObjectAlive;
    stepTrails(again);
    CHECK(b.age == 1);
    CHECK(b.steps == 0xFFFF);          // no place more
    CHECK(again.playerSmoke[1] == &b); // still the player's smoke: T lets it go
    again.handleKey(kKeyT);
    CHECK(again.playerSmoke[1] == nullptr);
}

TEST_CASE("trails: a failed engine burns with a trail at its nozzle, let go when it has burnt out")
{
    World& world = freshWorld();
    PlayerAircraft& player = world.player;

    player.autopilot.bankGain = 3;
    player.autopilot.pitchGain = 6;
    player.engines.state = {EngineState::Running, EngineState::Stopped};
    player.engines.temperature = {898, 0};
    player.engines.rpm = {0, 0};
    player.engines.spinning = {1, 0};
    player.engines.burnt = {0, 1};

    // The left engine, the stopped right one and the autopilot, whose gains grow fourfold once.
    player.fail(world, kFailEngines | kFailAutopilot);
    player.fail(world, kFailEngines | kFailAutopilot);
    CHECK(player.failures == (kFailEngines | kFailAutopilot));
    CHECK(player.autopilot.bankGain == 12);
    CHECK(player.autopilot.pitchGain == 24);
    CHECK(player.engines.state[0] == EngineState::Burning);
    CHECK(player.engines.state[1] == EngineState::Stopped);
    CHECK(world.engineTrails[1] == nullptr);
    CHECK(world.objects.count() == 1);

    const Trail* trail = trailOf(world.objects.first());

    REQUIRE(trail != nullptr);
    CHECK(trail == world.engineTrails[0]);
    CHECK(trail->followed == &player);
    CHECK(trail->kindFlags == kTrailOffset);
    CHECK(trail->colour == 8);
    CHECK(trail->widthShift == 1);
    CHECK(trail->width == 9);
    CHECK(trail->offset.x == -50);
    CHECK(trail->offset.y == -4);
    CHECK(trail->offset.z == -10);

    // At 900 degrees it burns out.
    player.stepEngines(world, {});
    CHECK(player.engines.state[0] == EngineState::Stopped);
    CHECK(player.engines.burnt[0] == 1);
    CHECK(world.engineTrails[0] == nullptr);
    CHECK(trail->followed == nullptr);
    CHECK(trail->id != 0);
}

TEST_CASE("trails: the picture's snapshot has a trail's object and offset while it follows it")
{
    World& world = freshWorld();

    world.objects.add(world.player);
    world.handleKey(kKeyT);
    stepTrails(world);

    const scene::Views& views = *new scene::Views();
    scene::FrameSnapshot& snapshot = *new scene::FrameSnapshot();

    scene::takeSnapshot(world, views, 0, 1, 1, snapshot);
    REQUIRE(snapshot.objectCount == 3);
    REQUIRE(snapshot.trailCount == 2);

    // The trails stand before the player in the list.
    CHECK(snapshot.trails[0].followed == 2);
    CHECK(snapshot.trails[1].followed == 2);
    CHECK(snapshot.trails[0].offset.x == -24);
    CHECK(snapshot.trails[0].offset.z == 58);
    CHECK(snapshot.trails[1].offset.z == -58);

    // Its object out of the world, or the trail let go: none.
    world.player.flags &= ~kObjectAlive;
    scene::takeSnapshot(world, views, 0, 2, 2, snapshot);
    CHECK(snapshot.trails[0].followed == -1);
    world.player.flags |= kObjectAlive;
    world.handleKey(kKeyT);
    scene::takeSnapshot(world, views, 0, 3, 3, snapshot);
    REQUIRE(snapshot.trailCount == 2);
    CHECK(snapshot.trails[0].followed == -1);
    CHECK(snapshot.trails[1].followed == -1);
    delete &snapshot;
    delete &views;
}

TEST_CASE("trails: a slot is used again once its trail has left the world; none without a store")
{
    World& world = freshWorld();

    world.handleKey(kKeyT);

    Trail* first = world.playerSmoke[0];

    world.handleKey(kKeyT);

    // Let go but still in the world: new trails take other slots.
    world.handleKey(kKeyT);
    CHECK(world.playerSmoke[0] != first);
    CHECK(world.playerSmoke[1] != first);
    world.handleKey(kKeyT);

    for (int i = 0; i < 240; ++i)
    {
        stepTrails(world);
    }

    CHECK(world.objects.count() == 0);
    world.handleKey(kKeyT);
    CHECK(world.playerSmoke[0] == first);
    CHECK(world.trailsNotMade == 0);

    World& bare = freshWorld();

    bare.trailStore = nullptr;
    bare.handleKey(kKeyT);
    CHECK(bare.playerSmoke[0] == nullptr);
    CHECK(bare.objects.count() == 0);
    CHECK(bare.trailsNotMade == 2);
}
