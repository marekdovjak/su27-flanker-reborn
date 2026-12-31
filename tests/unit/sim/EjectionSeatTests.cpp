// sim's ejection seat and its parachute without the game: who makes one (the player once, an AI aircraft of a type that
// ejects), how it is made, its phases on hand-worked values (the rocket, over the top, the drag and the parachute, the
// steady descent), its ends and its two moves; every platform (.claude/docs/weapons.md "The ejection seat"). Against
// the original's own routines: tests/unit/fsimcode/HitsOriginalTests.cpp (Windows x86).
#include "sim/AiAircraft.h"
#include "sim/EjectionSeat.h"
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
constexpr int32_t kOne = 0x4000;

GameData& seatGame()
{
    // On the heap: Symbian B's converter bounds the unit program's static data (build.md "Traps").
    static GameData& game = *new GameData(
        []
        {
            GameData g;
            // The sine's table by three steps: 0 to under 45 degrees, there its value, 1 past it.
            for (size_t i = 0; i < g.trig.sine.size(); ++i)
            {
                g.trig.sine[i] = static_cast<uint16_t>(i < 0x80 ? 0 : i == 0x80 ? 0x2D41 : kOne);
            }
            g.kinds[EjectionSeat::kKindSeat].flags = 0xF800; // the kind's own bits: not the object's
            g.kinds[EjectionSeat::kKindSeat].health = 1;
            g.kinds[EjectionSeat::kKindParachute].flags = 0xF800;
            g.kinds[EjectionSeat::kKindParachute].health = 2;
            g.views.pilotEye = {561, 74, 9};
            g.tables.seatMotions[0] = {0x18000, 2, 0x100};
            g.tables.seatMotions[1] = {0x8000, 1, 0x800};
            g.tables.aircraftTypes[1].flags = 0x10; // its pilot ejects
            return g;
        }());

    return game;
}

struct Stores
{
    HitStore hits;
    AiStore ai;
};

// A world of nothing with the stores, its player placed in the air (not in its list), flying along x.
World& freshWorld()
{
    static World* world = nullptr;
    static Stores* stores = new Stores();

    if (world != nullptr)
    {
        world->~World();
        world = new (world) World(seatGame());
    }
    else
    {
        world = new World(seatGame());
    }

    stores->hits.reset();
    stores->ai.reset();
    world->hitStore = &stores->hits;
    world->aiStore = &stores->ai;
    world->clock = 1000;

    PlayerAircraft& player = world->player;

    player.side = 2;
    player.pose.axes = core::fixed::identityAxes();
    player.pose.position = {100000, 20000, -50000};
    player.speed = 500;
    player.velocity = {400, 10, 0};

    return *world;
}

EjectionSeat* newest(const World& world)
{
    SimObject* object = world.objects.first();

    return object != nullptr && object->ejectionSeat() != nullptr ? static_cast<EjectionSeat*>(object) : nullptr;
}
} // namespace

TEST_CASE("ejection seat: the player's, made once at its eye, its rocket, over the top")
{
    World& world = freshWorld();

    world.player.eject(world);
    CHECK(world.player.ejections == 1);

    EjectionSeat* seat = newest(world);

    REQUIRE(seat != nullptr);
    CHECK(seat->id != 0);
    CHECK(seat->kind == EjectionSeat::kKindSeat);
    CHECK(seat->flags == (kObjectMovingParts | kObjectAlive | EjectionSeat::kFollowed));
    CHECK(seat->health == 1);
    CHECK(seat->side == 2);
    CHECK(seat->created == 1000);
    CHECK(seat->pose.position.x == 100561);
    CHECK(seat->pose.position.y == 20074);
    CHECK(seat->pose.position.z == -50000); // the eye's third is not taken
    CHECK(seat->poseFine.position.y == 20074 * 8);
    CHECK(seat->velocity.x == 400);
    CHECK(seat->speed == 500);
    CHECK(seat->parachuteToCome);

    // Not twice.
    world.player.eject(world);
    CHECK(world.player.ejections == 1);
    CHECK(newest(world) == seat);

    // Each step (10 << 14) + 0x18000 - 0x4E7A and on: two steps of the rocket.
    CHECK(seat->step(world) == StepResult::Going);
    CHECK(seat->velocityFine.y == 242054);
    CHECK(seat->velocity.y == 14);
    CHECK(seat->velocity.x == 400);
    CHECK(seat->speed == 400);
    CHECK(seat->phase == EjectionSeat::kRocket);
    seat->step(world);
    CHECK(seat->velocityFine.y == 320268);
    CHECK(seat->phase == EjectionSeat::kOverTop);
    CHECK(seat->age == 2);

    // Gravity alone, the age standing, until a step after its velocity points down.
    for (int32_t n = 0; n < 16; ++n)
    {
        seat->step(world);
    }

    CHECK(seat->velocityFine.y == 320268 - 16 * 0x4E7A);
    CHECK(seat->velocity.y == -1);
    CHECK(seat->phase == EjectionSeat::kOverTop);
    seat->step(world);
    CHECK(seat->phase == EjectionSeat::kDrag);
    CHECK(seat->age == 2);
}

TEST_CASE("ejection seat: the drag, the parachute under 96,000 units, both steady")
{
    World& world = freshWorld();

    ejectSeat(world, world.player);

    EjectionSeat* seat = newest(world);

    REQUIRE(seat != nullptr);
    seat->phase = EjectionSeat::kDrag;
    seat->pose.axes = core::fixed::identityAxes();
    seat->pose.position.y = 96000;
    seat->velocityFine = {0, -100 << 14, 0};
    seat->step(world);

    // -1,638,400 less its 1/64, less the gravity.
    CHECK(seat->velocityFine.y == -1638400 + 25600 - 0x4E7A);
    CHECK(seat->velocity.y == -100);
    CHECK(seat->pose.axes.axis[1].y == kOne);
    CHECK(newest(world) == seat); // too high

    seat->pose.position.y = 95999;
    seat->step(world);

    EjectionSeat* parachute = newest(world);

    REQUIRE(parachute != nullptr);
    REQUIRE(parachute != seat);
    CHECK_FALSE(seat->parachuteToCome);
    CHECK(seat->phase == EjectionSeat::kDrag);
    CHECK((seat->flags & EjectionSeat::kFollowed) == 0);
    CHECK((parachute->flags & EjectionSeat::kFollowed) == EjectionSeat::kFollowed);
    CHECK(parachute->kind == EjectionSeat::kKindParachute);
    CHECK(parachute->health == 2);
    CHECK_FALSE(parachute->parachuteToCome);
    CHECK(parachute->pose.position.y == 95999);

    // Made before the seat's velocity of this step: with the one of the step before.
    CHECK(parachute->velocity.y == -100);

    // Pitched 45 degrees down from the seat's axes.
    CHECK(parachute->pose.axes.axis[0].x == 0x2D41);
    CHECK(parachute->pose.axes.axis[0].y == -0x2D41);

    // Straight down without a parachute to come: steady, its velocity stays.
    seat->step(world);
    CHECK(seat->phase == EjectionSeat::kSteady);

    const Vector3i before = seat->velocityFine;

    seat->step(world);
    CHECK(seat->velocityFine.y == before.y);

    // Its own drag, its up axis turning against its way by a little each step.
    parachute->phase = EjectionSeat::kDrag;
    parachute->pose.axes = core::fixed::identityAxes();
    parachute->velocityFine = {100 << 14, 0, 0};
    parachute->step(world);
    CHECK(parachute->velocityFine.x == 1638400 - 204800);
    CHECK(parachute->pose.axes.axis[1].x < 0);
    CHECK(parachute->pose.axes.axis[1].x > -0x200);
    CHECK(parachute->phase == EjectionSeat::kDrag);
}

TEST_CASE("ejection seat: its ends, its two moves")
{
    World& world = freshWorld();

    ejectSeat(world, world.player);

    EjectionSeat* seat = newest(world);

    REQUIRE(seat != nullptr);
    seat->phase = EjectionSeat::kSteady;
    seat->velocity = {8, -16, 24};
    seat->oldStep(world);
    CHECK(seat->pose.position.x == 100569);
    CHECK(seat->pose.position.y == 20058);
    seat->poseFine.position = {800, 1600, 2400};
    seat->flightModelStep(world);
    CHECK(seat->pose.position.x == 101);
    CHECK(seat->pose.position.y == 198);
    CHECK(seat->pose.position.z == 303);

    // The player's has no limit of age; without the flag 0x3C0 steps.
    seat->age = 0x3C0;
    CHECK(seat->step(world) == StepResult::Going);
    seat->flags &= ~EjectionSeat::kNoAgeLimit;
    seat->age = 0x3BF;
    CHECK(seat->step(world) == StepResult::Going);
    CHECK(seat->step(world) == StepResult::Finished);

    // On the ground.
    seat->age = 0;
    seat->pose.position.y = 0xC0;
    CHECK(seat->step(world) == StepResult::Going);
    seat->pose.position.y = 0xBF;
    CHECK(seat->step(world) == StepResult::Finished);
}

TEST_CASE("ejection seat: an AI aircraft's by its type, a world without the store counts it")
{
    World& world = freshWorld();
    std::array<Waypoint, 1> route{};
    AiAircraft* stays = world.newAiAircraft();
    AiAircraft* leaves = world.newAiAircraft();

    REQUIRE(stays != nullptr);
    REQUIRE(leaves != nullptr);
    leaves->typeIndex = 1;
    leaves->side = 3;

    for (AiAircraft* a : {stays, leaves})
    {
        a->route = route.data();
        a->pose.axes = core::fixed::identityAxes();
        a->pose.position = {0, 9000, 0};
        world.objects.add(*a);
    }

    stays->receive(world, {0, stays->id, kMessageDestroyed, 0});
    CHECK(newest(world) == nullptr);
    leaves->receive(world, {0, leaves->id, kMessageDestroyed, 0});

    EjectionSeat* seat = newest(world);

    REQUIRE(seat != nullptr);
    CHECK(seat->side == 3);
    CHECK(seat->pose.position.x == 561);
    CHECK((seat->flags & EjectionSeat::kFollowed) == 0);
    CHECK_FALSE(seat->playersOwn);
    CHECK(world.seatsNotMade == 0);

    world.hitStore = nullptr;
    ejectSeat(world, *leaves);
    CHECK(world.seatsNotMade == 1);
    CHECK(newest(world) == seat);
}
