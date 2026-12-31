// sim's navigation without the game, on values worked out by hand: the next mode's cycle and the autopilot's
// functions it sets, the altitude held, the course held (a bank, or the rudder's trim when nearly on course), the
// runway lined up; every platform (.claude/docs/avionics.md "The navigation"). The original's own routines are
// compared in tests/unit/fsimcode/NavigationOriginalTests.cpp.
#include "sim/FlightGroup.h"
#include "sim/Navigation.h"
#include "sim/World.h"

#include "unit/Test.h"

#include <array>
#include <new>

using namespace reborn;
using namespace reborn::sim;

namespace
{
GameData& emptyGame()
{
    static GameData& game = *new GameData(); // (large: on the heap)

    return game;
}

World& freshWorld()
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

    return *world;
}

constexpr uint16_t kAllHolds =
    Autopilot::kEngage | Autopilot::kRelease | Autopilot::kHoldBank | Autopilot::kHoldPitch | Autopilot::kHoldAltitude;
constexpr uint16_t kAltitudeOnly = Autopilot::kEngage | Autopilot::kRelease | Autopilot::kHoldAltitude;
} // namespace

TEST_CASE("navigation: the next mode's cycle")
{
    World& world = freshWorld();
    PlayerAircraft& player = world.player;
    std::array<Waypoint, 3> route{};

    route[0].kind = kWaypointTakeOff;
    route[1].kind = 0;
    route[2].kind = kWaypointLanding;
    player.route = route.data();
    player.waypointCount = 3;
    player.waypoint = 0;
    player.pose.position.y = 12345;

    Navigation& navigation = player.navigation;

    navigation.mode = Navigation::kNone;
    navigation.approach.heading = 0x1234;
    player.autopilot.targetBank = 0x100;
    player.autopilot.targetPitch = 0x200;
    player.autopilot.trimRudder = 0x50;

    // НАВ → МАРШ: the first waypoint not of a take-off or a landing; every hold, the targets cleared.
    navigation.nextMode(player, world);
    CHECK(navigation.mode == Navigation::kRoute);
    CHECK(player.waypoint == 1);
    CHECK(player.autopilot.modes == kAllHolds);
    CHECK(player.autopilot.targetBank == 0);
    CHECK(player.autopilot.targetPitch == 0);
    CHECK(navigation.wantedAltitude == 12345);
    CHECK(player.autopilot.trimRudder == 0x50);

    // МАРШ → ВОЗВ: the rudder's trim cleared, the leg the runway's.
    navigation.nextMode(player, world);
    CHECK(navigation.mode == Navigation::kReturn);
    CHECK(player.autopilot.trimRudder == 0);
    CHECK(navigation.legCourse == 0x1234);

    // ВОЗВ → ПОС: the altitude hold only, the landing's first phase.
    navigation.landingPhase = Navigation::kFlare;
    navigation.nextMode(player, world);
    CHECK(navigation.mode == Navigation::kLanding);
    CHECK(navigation.landingPhase == Navigation::kToThreshold);
    CHECK(player.autopilot.modes == kAltitudeOnly);

    // ПОС → НАВ.
    navigation.nextMode(player, world);
    CHECK(navigation.mode == Navigation::kNone);
    CHECK(player.autopilot.modes == kAltitudeOnly);

    // A route of take-offs and landings only: НАВ goes on to ВОЗВ.
    route[1].kind = kWaypointTakeOff;
    player.waypoint = 0;
    navigation.nextMode(player, world);
    CHECK(navigation.mode == Navigation::kReturn);
    CHECK(player.waypoint == 3);
}

TEST_CASE("navigation: the altitude held")
{
    World& world = freshWorld();
    PlayerAircraft& player = world.player;
    Navigation& navigation = player.navigation;

    // Without the game's tables the bank's cosine reads 0: the least cosine 0x15E3 is taken, (0x4000 - 0x15E3) >> 4
    // = 673 of pitch for the lift.
    player.pose.position.y = 10000;
    player.speed = 300;
    player.speedFine = 0;
    player.alpha = 0;
    navigation.mode = Navigation::kRoute;
    navigation.wantedAltitude = 11000;
    navigation.altitudeError = 0;

    // 1000 below: half the error -500, near (within 0x200): the integral -500 >> 4 = -32; the pitch
    // 673 + 0 - (-32 >> 3) - (-500) = 1177.
    navigation.holdAltitude(player, world.game.trigTables());
    CHECK(navigation.altitudeError == -32);
    CHECK(player.autopilot.targetPitch == 1177);

    // Far below: half the error held at -20,000, not near (the integral cleared), the pitch at most 0x555.
    navigation.wantedAltitude = 100000;
    navigation.holdAltitude(player, world.game.trigTables());
    CHECK(navigation.altitudeError == 0);
    CHECK(player.autopilot.targetPitch == 0x555);

    // Far above, fast: at least -0x35520 / 800 = -273.
    navigation.wantedAltitude = 0;
    player.speed = 800;
    navigation.holdAltitude(player, world.game.trigTables());
    CHECK(player.autopilot.targetPitch == -273);

    // Slow: at least -0x222.
    player.speed = 300;
    navigation.holdAltitude(player, world.game.trigTables());
    CHECK(player.autopilot.targetPitch == -0x222);
}

TEST_CASE("navigation: the course held")
{
    World& world = freshWorld();
    PlayerAircraft& player = world.player;
    Navigation& navigation = player.navigation;

    player.beta = 0;
    player.pressureControl = 2000;
    player.lamps = kLampAuto;
    player.autopilot.trimRudder = 0x40;

    // 0x100 off: a bank of four times it, the rudder's trim cleared.
    navigation.courseError = 0x100;
    navigation.holdCourse(player);
    CHECK(player.autopilot.targetBank == -0x400);
    CHECK(player.autopilot.trimRudder == 0);

    // Past half a turn the error wraps: 0x3000 is -0x1000; the bank held at 0xAAA.
    navigation.courseError = 0x3000;
    navigation.holdCourse(player);
    CHECK(navigation.courseError == -0x1000);
    CHECK(player.autopilot.targetBank == 0xAAA);

    // Below a control pressure of 1000 less: (500 - 1000) × 0xAAA / 1000 + 0xAAA = 1365.
    player.pressureControl = 500;
    navigation.courseError = 0x3000;
    navigation.holdCourse(player);
    CHECK(player.autopilot.targetBank == 1365);

    // Nearly on course: wings level, the rudder's trim stepped by (0 + 32 × 3 + 0) × 2 >> 3 = 24.
    navigation.courseError = 0x20;
    navigation.holdCourse(player);
    CHECK(player.autopilot.targetBank == 0);
    CHECK(player.autopilot.trimRudder == 24);

    // The autopilot's lamp out: no trim.
    player.lamps = 0;
    navigation.courseError = 0x20;
    navigation.holdCourse(player);
    CHECK(player.autopilot.trimRudder == 0);
}

TEST_CASE("navigation: the runway lined up")
{
    World& world = freshWorld();
    PlayerAircraft& player = world.player;
    Navigation& navigation = player.navigation;

    player.pressureControl = 2000;
    player.speedFine = 0;
    player.wind = {0, 0, 0};
    player.fmPose.axes.axis[0] = {0x4000, 0, 0};
    navigation.approach.across = {0, 0, 0x4000};

    // 4,000 to the side: halved 2,000, no drift (flying along the runway), a quarter against it.
    navigation.lateral = 4000;
    navigation.alignRunway(player);
    CHECK(player.autopilot.targetBank == -500);

    // Far to the side: the offset held at 8,000, -2,000.
    navigation.lateral = -100000;
    navigation.alignRunway(player);
    CHECK(player.autopilot.targetBank == 2000);
}

TEST_CASE("navigation: after the route's last waypoint the first, corrected the first to fly to")
{
    for (const bool corrected : {false, true})
    {
        CAPTURE(corrected);

        World& world = freshWorld();

        world.corrections = {corrected ? static_cast<uint32_t>(data::Correction::RouteRound) : 0u};

        PlayerAircraft& player = world.player;
        std::array<Waypoint, 4> points{};

        points[0].kind = 1; // the take-off
        points[1].position = {900000, 0, 0};
        points[2].position = {900000, 0, 900000};
        points[3].position = {10, 0, 10}; // passed at once

        for (Waypoint& point : points)
        {
            point.speed = 250;
        }

        player.route = points.data();
        player.waypointCount = 4;
        player.waypoint = 3;
        player.pose.position = {0, 0, 0};
        player.navigation.mode = Navigation::kRoute;
        player.navigation.step(player, world);
        CHECK(player.waypoint == (corrected ? 1 : 0));
    }
}

TEST_CASE("navigation: the drift's lost bits, corrected kept")
{
    World& world = freshWorld();
    PlayerAircraft& player = world.player;
    Navigation& navigation = player.navigation;

    player.pressureControl = 2000;
    player.speedFine = 1 << 10;
    player.wind = {0, 0, 0};

    // 0x3000 across: a drift of 3, which the original masks away.
    player.fmPose.axes.axis[0] = {0x2000, 0, 0x3000};
    navigation.approach.across = {0, 0, 0x4000};
    navigation.lateral = 4000;
    navigation.alignRunway(player);
    CHECK(player.autopilot.targetBank == -500);
    navigation.alignRunway(player, true);
    CHECK(player.autopilot.targetBank == -501);
}
