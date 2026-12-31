// scene's cockpit view (its command and pan, its corners; the padlock: PadlockTests.cpp), the palette's fade and blend
// and the sun's glare, and sim's time of day (the day's time, the cockpit's light, the refreshes' cadence), the drawn
// poses' shift and the view keys, on values worked out by hand; every platform. Against the original's own routines:
// tests/unit/fsimcode/CockpitViewOriginalTests.cpp and SunOriginalTests.cpp (Windows x86, with the game); against the
// recorded reference frames: ReferenceFramesGameTests.cpp (.claude/docs/scene.md "Tests").
#include "scene/ScreenPalette.h"
#include "scene/Views.h"
#include "sim/AiAircraft.h"
#include "sim/Keys.h"
#include "sim/SimObject.h"
#include "sim/TimeOfDay.h"
#include "sim/World.h"

#include "unit/Test.h"

#include <array>
#include <cstdint>

using namespace reborn;
using namespace reborn::scene;

namespace
{
constexpr data::ViewTables viewTables()
{
    data::ViewTables tables{};

    tables.cockpitBottoms = {368, 580, 662, 704, 724};

    return tables;
}

constexpr data::ViewTables kTables = viewTables();

void press(CockpitViewState& cockpit, ViewRect& rect, uint8_t key, CockpitLookOut& out, bool ejected = false)
{
    CHECK(cockpitLookKey(cockpit, key));
    out = applyCockpitPan(cockpit, rect, kTables, ejected, kHudCentreY);
}
} // namespace

TEST_CASE("views: the cockpit view's corners for the whole screen")
{
    ViewRect rect;

    rect.set(0, 0, 640, 480);
    CHECK(rect.right == 639);
    CHECK(rect.bottom == 479);

    const ViewCorners corners = cockpitCorners(rect, 100, 100);

    CHECK(corners.left == -10000);
    CHECK(corners.top == -7500);
    CHECK(corners.right == 10000);
    CHECK(corners.bottom == 7500);
    CHECK(corners.distance == 0x43A8);
}

TEST_CASE("views: the cockpit's pan down, up and across, its angles, bottom and the fire control's look")
{
    CockpitViewState cockpit;
    ViewRect rect;

    rect.set(0, 0, 640, 480);

    CockpitLookOut out;

    // Down from ahead: below -0xA0 the pan goes to the panel (-0xF0).
    press(cockpit, rect, sim::kKeyNum2, out);
    CHECK(cockpit.lookY == -0xF0);
    CHECK(cockpit.lookX == 0);
    CHECK(rect.bottom == 127);
    CHECK(cockpit.lookHeading == 0);
    CHECK(cockpit.lookPitch == -1452);
    CHECK(out.fireControl);
    CHECK(out.lookAzimuth == 0);
    CHECK(out.lookElevation == 0);
    CHECK(cockpit.state == kCockpitChooseItems);

    // Up by 0xA0: -0x50 straight ahead is kept as -0x59.
    press(cockpit, rect, sim::kKeyNum8, out);
    CHECK(cockpit.lookY == -0x59);
    CHECK(rect.bottom == 278);

    // Ahead, then three steps right: the column's bottom (below the screen: its foot), the look away.
    press(cockpit, rect, sim::kKeyNum5, out);

    for (int i = 0; i < 3; ++i)
    {
        press(cockpit, rect, sim::kKeyNum6, out);
    }

    CHECK(cockpit.lookX == 0x3C0);
    CHECK(cockpit.lookY == 0);
    CHECK(cockpit.pictureX == -0x3C0);
    CHECK(rect.bottom == 479);
    CHECK(cockpit.lookHeading == 4095);
    CHECK(cockpit.lookPitch == -305);
    CHECK(out.lookAzimuth == 4095);
    CHECK(out.lookElevation == -305);
    CHECK(cockpit.state == (kCockpitChooseItems | kCockpitLookAway));

    // Far right stays at 0x500; a key the view does not take changes nothing.
    for (int i = 0; i < 4; ++i)
    {
        press(cockpit, rect, sim::kKeyNum6, out);
    }

    CHECK(cockpit.lookX == 0x500);
    CHECK_FALSE(cockpitLookKey(cockpit, 0x4A));

    // The panel's key, ejected: the whole screen's bottom.
    press(cockpit, rect, sim::kKeyNumPeriod, out, true);
    CHECK(cockpit.lookX == 0);
    CHECK(cockpit.lookY == -0xF0);
    CHECK(rect.bottom == 0x1DF);
}

TEST_CASE("views: the palette's fade by its level, the blend towards black")
{
    CHECK(ScreenPalette::fadeOf(0) == 0);
    CHECK(ScreenPalette::fadeOf(0x380) == 0);
    CHECK(ScreenPalette::fadeOf(0x400) == 4922);
    CHECK(ScreenPalette::fadeOf(0x500) == 0x2666);
    CHECK(ScreenPalette::fadeOf(-0x100) == 0);
    CHECK(ScreenPalette::fadeOf(-0x180) == -6553);
    CHECK(ScreenPalette::fadeOf(-0x200) == -0x2666);

    std::array<data::Rgb, data::GamePalette::kColours> colours{};

    colours[0] = {200, 100, 50};
    ScreenPalette::blend(colours, 0x2000, 0);
    CHECK(colours[0].r == 100);
    CHECK(colours[0].g == 50);
    CHECK(colours[0].b == 25);
}

TEST_CASE("views: the sun's glare straight ahead, without the sun's flag, below the clouds")
{
    sim::TimeOfDayState timeOfDay;

    timeOfDay.sunDirection = {0, 0, 0x4000};
    timeOfDay.sunHeight = 0x4000;
    timeOfDay.cameraFlags = sim::kCameraSun;

    const core::fixed::Axes axes = core::fixed::identityAxes();

    CHECK(sunGlare(axes, 1000, timeOfDay, false, 0) == 13571);
    CHECK(sunGlare(axes, 1000, timeOfDay, true, 0) == 0);
    CHECK(sunGlare(axes, 0x4000, timeOfDay, true, 0) == 13571);
    timeOfDay.cameraFlags = sim::kCameraDay;
    CHECK(sunGlare(axes, 1000, timeOfDay, false, 0) == 0);
}

TEST_CASE("time of day: the day's time, the cockpit's light, a refresh every 9th picture")
{
    CHECK(sim::TimeOfDay::dayTime(5) == 5);
    CHECK(sim::TimeOfDay::dayTime(data::kTimeStepsPerDay) == data::kTimeStepsPerDay);
    CHECK(sim::TimeOfDay::dayTime(data::kTimeStepsPerDay + 5) == 5);
    CHECK(sim::TimeOfDay::dayTime(2 * data::kTimeStepsPerDay) == data::kTimeStepsPerDay);

    data::TimeOfDayTables tables{};

    tables.cockpitLightTimes = {17100, 20700, 71400, 77400};
    CHECK(sim::TimeOfDay::cockpitBrightness(tables, sim::kNoonSteps) == 0x4000);
    CHECK(sim::TimeOfDay::cockpitBrightness(tables, 0) == 0x2000);
    CHECK(sim::TimeOfDay::cockpitBrightness(tables, 18900 * 16) == 0x3000);
    CHECK(sim::TimeOfDay::cockpitBrightness(tables, 74400 * 16) == 0x3000);
    CHECK(sim::TimeOfDay::cockpitBrightness(tables, 80000 * 16) == 0x2000);

    // Without the game's tables the refresh does nothing but set the countdown again: the first picture's end
    // refreshes, then every 9th.
    sim::TimeOfDay timeOfDay;

    timeOfDay.start();

    int refreshes = 0;
    int last = -1;

    for (int picture = 0; picture < 28; ++picture)
    {
        timeOfDay.pictureEnd(0);

        if (timeOfDay.state.countdown == sim::kTimeOfDayCountdown)
        {
            CHECK((last < 0 || picture - last == 9));
            last = picture;
            ++refreshes;
        }
    }

    CHECK(refreshes == 4);
}

TEST_CASE("drawn poses: the shift ahead by the velocity, in 1/16 s, truncated")
{
    const core::fixed::Vector3i shift = sim::predictedShift({16, 0, -16}, 1000);

    CHECK(shift.x == 256);
    CHECK(shift.y == 0);
    CHECK(shift.z == -256);

    const core::fixed::Vector3i small = sim::predictedShift({16, 0, -16}, 20);

    CHECK(small.x == 5);
    CHECK(small.z == -5);
}

TEST_CASE("view keys: those handed to the views, a track's dropped by a window's")
{
    CHECK(sim::isViewKey(sim::kKeyNum8, false));
    CHECK(sim::isViewKey(sim::kKeyF9, false));
    CHECK(sim::isViewKey(sim::kKeyNum0 | sim::kKeyReleased, false));
    CHECK_FALSE(sim::isViewKey(sim::kKeyF1, false));
    CHECK(sim::isViewKey(sim::kKeyF1, true));
    CHECK(sim::isViewKey(sim::kKeyF11, true));
    CHECK_FALSE(sim::isViewKey(0x4A, true));

    CHECK(sim::isTrackViewKey(sim::kKeyF1));
    CHECK(sim::isTrackViewKey(sim::kKeyF9));
    CHECK(sim::isTrackViewKey(sim::kKeyF10));
    CHECK_FALSE(sim::isTrackViewKey(sim::kKeyF11));
    CHECK(sim::isTrackViewKey(sim::kKeyNumStar));
    CHECK(sim::isTrackViewKey(sim::kKeyNum0 | sim::kKeyReleased));
    CHECK_FALSE(sim::isTrackViewKey(sim::kKeyNum8 | sim::kKeyReleased));
    CHECK_FALSE(sim::isTrackViewKey(0x4E));
}

TEST_CASE("views: the AI aircraft the camera draws as models have their switches' parts moved on")
{
    // A kind drawn to 5,000 m (a model within 2,500 m), radius 10 m; the camera at the origin looking along z with
    // the cockpit's corners. Ahead at 1,000 m: a model; behind: outside the view; ahead at 4,000 m: a dot; at
    // 6,000 m: not drawn.
    // (The game, the store and the world are large: on the heap.)
    sim::GameData& game = *new sim::GameData();
    constexpr uint32_t kKind = 5;

    game.kinds[kKind].hasShape = true;
    game.kinds[kKind].drawDistance = 5000;
    game.kinds[kKind].radius = 10;
    game.tables.switchTravel = {0x100, 0x100, 0x100, 0x100, 0x100, 0x100, 0x100};

    sim::AiStore& store = *new sim::AiStore();

    store.reset();

    sim::World& world = *new sim::World(game);

    world.aiStore = &store;

    std::array<sim::AiAircraft*, 4> aircraft{};
    const std::array<int32_t, 4> ahead{1000 * 32, -1000 * 32, 4000 * 32, 6000 * 32};

    for (size_t i = 0; i < aircraft.size(); ++i)
    {
        aircraft[i] = world.newAiAircraft();
        aircraft[i]->kind = kKind;
        aircraft[i]->flags = sim::kObjectAircraft | sim::kObjectSteps;
        aircraft[i]->drawn.position = {0, 0, ahead[i]};
        aircraft[i]->switches.on = sim::Switches::kFlaps;
        aircraft[i]->switches.moving = sim::Switches::kFlaps;
        aircraft[i]->switches.clock = 100;
        world.objects.add(*aircraft[i]);
    }

    world.clock = 110;

    Views views;

    views.camera.pose.axes = core::fixed::identityAxes();
    views.camera.corners = {-10000, -7500, 10000, 7500, 0x43A8};
    views.moveDrawnSwitches(world);
    CHECK(aircraft[0]->switches.clock == 110);
    CHECK(aircraft[0]->switches.travel[1] == 10);
    CHECK(aircraft[1]->switches.clock == 100);
    CHECK(aircraft[2]->switches.clock == 100);
    CHECK(aircraft[3]->switches.clock == 100);

    // The cockpit view hides its subject's own aircraft.
    world.clock = 120;
    views.current = ViewKind::Cockpit;
    views.subject.set(aircraft[0]);
    views.moveDrawnSwitches(world);
    CHECK(aircraft[0]->switches.clock == 110);
    delete &world;
    delete &store;
    delete &game;
}
