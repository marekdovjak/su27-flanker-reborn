// The map F10 and the clock F11 without the game (every platform; .claude/docs/scene.md "The map and the clock"): the
// map's camera moved by its keys within its limits, its world drawn again and kept, the objects' marks and the click
// that picks one (the other views then start at it), the clock's digits, the fast time of the clock and of F10 again
// with a modifier, the camera's map flag. The recorded flights show the same pictures (verification.md "M6e's
// references").
#include "core/Pose.h"
#include "data/MapTables.h"
#include "scene/Views.h"
#include "sim/Keys.h"
#include "sim/World.h"

#include "unit/Test.h"

#include <array>
#include <cstdint>

using namespace reborn;
using namespace reborn::scene;
using core::fixed::Vector3i;

namespace
{
constexpr int32_t kHeight = 60000;
constexpr uint16_t kAircraftKind = 1;
constexpr uint16_t kOsaKind = 0x36; // OSA: an air defence unit's mark
constexpr uint32_t kTargetFlag = 0x10;
constexpr uint16_t kCtrl = 0x10; // a view modifier but the Shifts

const sim::GameData& testGame()
{
    static sim::GameData* game = nullptr;

    if (game != nullptr)
    {
        return *game;
    }

    game = new sim::GameData();

    for (size_t i = 0; i < game->trig.sine.size(); ++i)
    {
        game->trig.sine[i] = static_cast<uint16_t>(i < 256 ? i * 64 : 0x4000);
    }

    for (size_t i = 0; i < game->trig.arctangent.size(); ++i)
    {
        game->trig.arctangent[i] = static_cast<uint16_t>(i * 8);
    }

    data::ViewTables& views = game->views;

    views.cockpitViewRect = {0, 0, 640, 480};
    views.screenAspect = {100, 100};
    views.cockpitBottoms = {368, 580, 662, 704, 724};
    game->kinds[kAircraftKind].radius = 40;

    return *game;
}

class Body final : public sim::SimObject
{
};

constexpr uint32_t kAircraftFlags = sim::kObjectAlive | sim::kObjectSteps | sim::kObjectAircraft | sim::kObjectMoving;
constexpr uint32_t kUnitFlags = sim::kObjectAlive | sim::kObjectSteps | sim::kObjectOnGround | kTargetFlag;

class Ends final : public sim::PictureListener
{
public:
    void firstPicture(sim::World&) override {}
    void picture(sim::World&) override {}
    void pictureEnd(sim::World&, bool) override
    {
        ++count;
    }

    int count = 0;
};

// The player flying level along x over two air defence units 1 km apart along x.
class Flight
{
public:
    Flight() : world_(new sim::World(testGame()))
    {
        sim::World& w = *world_;

        w.player.kind = kAircraftKind;
        place(w.player, kAircraftFlags, {0, kHeight, 0});
        unitA.kind = kOsaKind;
        place(unitA, kUnitFlags, {5000, 0, 0});
        unitB.kind = kOsaKind;
        place(unitB, kUnitFlags, {6000, 0, 0});
        views.subject.set(&w.player);
        views.followedPlayer = true;
        views.current = ViewKind::Cockpit;
        views.wanted = ViewKind::Cockpit;
        views.camera.rect.set(0, 0, 640, 480);
        views.pictureEnds = &ends;
        views.frame(w);
    }

    ~Flight()
    {
        delete world_;
    }

    Flight(const Flight&) = delete;
    Flight& operator=(const Flight&) = delete;

    void place(sim::SimObject& object, uint32_t flags, const Vector3i& at)
    {
        object.flags = sim::kObjectSteps;
        world_->objects.add(object);
        object.flags = flags;
        object.pose.axes = core::fixed::identityAxes();
        object.pose.position = at;
        object.drawn = object.pose;
    }

    sim::World& world()
    {
        return *world_;
    }

    void picture(uint32_t steps = 1)
    {
        world_->clock += steps;
        world_->frameClock.steps += steps;
        views.frame(*world_);
    }

    void key(uint8_t code)
    {
        views.viewKey(*world_, code);
        picture();
    }

    // The map straight above the units' middle, 20,000 up: the units' marks 8 pixels above and 7 below the middle.
    void mapAboveUnits()
    {
        key(sim::kKeyF10);
        views.map.position = {5500, 20000, 0};
        views.map.flags = static_cast<uint8_t>(views.map.flags | kMapRedraw);
    }

    Body unitA;
    Body unitB;
    Views views;
    Ends ends;

private:
    sim::World* world_;
};

bool same(const Vector3i& a, const Vector3i& b)
{
    return a.x == b.x && a.y == b.y && a.z == b.z;
}
} // namespace

TEST_CASE("map view: the keys move its camera by the height >> 5, >> 3 with a modifier, within its limits")
{
    MapViewState map;

    map.flags = 0;

    const Vector3i start = MapViewState::kStart;

    mapCommand(map, sim::kKeyNum8, 0);
    CHECK(map.position.x == start.x + (start.y >> 5));
    CHECK((map.flags & kMapRedraw) != 0);
    mapCommand(map, sim::kKeyNum4, kCtrl);
    CHECK(map.position.z == start.z - (start.y >> 3));
    mapCommand(map, sim::kKeyNumStar, 0);
    CHECK(map.position.y == start.y - (start.y >> 5));
    mapCommand(map, sim::kKeyNum5, 0);
    CHECK(same(map.position, start));

    // The limits: x 7,000,000 and -4,500,000, z 10,000,000 and -8,500,000, the height 6,000,000 and 0x41A.
    for (int i = 0; i < 200; ++i)
    {
        mapCommand(map, sim::kKeyNum8, kCtrl);
        mapCommand(map, sim::kKeyNum6, kCtrl);
        mapCommand(map, sim::kKeyNumSlash, kCtrl);
    }

    CHECK(map.position.x == 7000000);
    CHECK(map.position.z == 10000000);
    CHECK(map.position.y == 6000000);

    for (int i = 0; i < 400; ++i)
    {
        mapCommand(map, sim::kKeyNum2, kCtrl);
        mapCommand(map, sim::kKeyNum4, kCtrl);
    }

    CHECK(map.position.x == -4500000);
    CHECK(map.position.z == -8500000);

    for (int i = 0; i < 400; ++i)
    {
        mapCommand(map, sim::kKeyNumStar, kCtrl);
    }

    CHECK(map.position.y == 0x41A);
}

TEST_CASE("map view: the clock's digits, the day from 1")
{
    // Day 2, 13:47:09 and a half.
    const uint32_t seconds = ((24 + 13) * 60 + 47) * 60 + 9;
    const ClockDigits d = clockDigits(seconds * 16 + 8);
    const std::array<uint8_t, 8> wanted{0, 2, 1, 3, 4, 7, 0, 9};

    CHECK(d.digits == wanted);
    CHECK(clockDigits(0).digits == std::array<uint8_t, 8>{0, 1, 0, 0, 0, 0, 0, 0});
}

TEST_CASE("map view: F10 looks down from its place, the camera's map flag on, the world kept while high")
{
    Flight f;

    f.views.cursorX = 17;
    f.key(sim::kKeyF10);
    REQUIRE(f.views.current == ViewKind::Map);
    CHECK((f.world().timeOfDay.state.cameraFlags & sim::kCameraMapView) != 0);
    CHECK(f.views.camera.rect.width == 640);
    CHECK(f.views.camera.rect.height == 480);
    CHECK(f.views.camera.corners.left == -0x4000);
    CHECK(f.views.camera.corners.bottom == 0x3000);
    CHECK(f.views.cursorX == 320);
    CHECK(f.views.cursorY == 240);

    // The first picture draws the world (from the start's place, looking down, x up the screen).
    CHECK(f.views.worldDrawn);
    CHECK(f.views.mapPicture.redrawn);
    CHECK(same(f.views.camera.pose.position, MapViewState::kStart));
    CHECK(f.views.camera.pose.axes.axis[2].y == -0x4000);
    CHECK(f.views.camera.pose.axes.axis[1].x == -0x4000);
    CHECK(f.views.camera.pose.axes.axis[0].z == 0x4000);
    CHECK(f.views.eyeHeight == MapViewState::kStart.y);

    // Above 200,000 kept: the next picture copies it.
    f.picture();
    CHECK_FALSE(f.views.worldDrawn);
    CHECK(f.views.drawn);

    // A key draws it again.
    f.key(sim::kKeyNum8);
    CHECK(f.views.worldDrawn);

    // Low, at every picture.
    f.views.map.position.y = 150000;
    f.key(sim::kKeyNum8);
    f.picture();
    CHECK(f.views.worldDrawn);

    // Left: the flag off, the time of day's countdown and the palette at once.
    const int ends = f.ends.count;

    f.key(sim::kKeyF1);
    CHECK(f.views.current == ViewKind::Cockpit);
    CHECK((f.world().timeOfDay.state.cameraFlags & sim::kCameraMapView) == 0);
    CHECK(f.ends.count == ends + 1);
}

TEST_CASE("map view: the objects' marks, a click picks the last within reach, the other views start at it")
{
    Flight f;

    f.mapAboveUnits();
    f.picture();

    // The own side's objects: unit B (the list's first), then unit A; the player not below the camera's 10,000.
    REQUIRE(f.views.mapPicture.markCount == 2);

    const MapMark& b = f.views.mapPicture.marks[0];
    const MapMark& a = f.views.mapPicture.marks[1];

    CHECK(b.id == f.unitB.id);
    CHECK(b.glyph == MapGlyph::Symbol);
    CHECK(b.index == data::kMapSymbolAirDefence);
    CHECK(b.colour == 7);
    CHECK(b.x == 320);
    CHECK(b.y == 232);
    CHECK(a.y == 247);

    // A click between them takes the last drawn within reach (the original's nearest is its own of each mark).
    f.views.mapClick(320, 240);
    f.picture();
    CHECK((f.views.map.flags & kMapPicked) != 0);
    CHECK(f.views.map.pickedId == static_cast<int16_t>(f.unitA.id));
    CHECK((f.views.map.flags & kMapPickedOnScreen) != 0);
    CHECK(f.views.map.pickedX == 320);
    CHECK(f.views.map.pickedY == 247);

    // On unit B alone.
    f.views.mapClick(321, 232);
    f.picture();
    CHECK(f.views.map.pickedId == static_cast<int16_t>(f.unitB.id));

    // Nothing within reach: the pick dropped.
    f.views.mapClick(100, 100);
    f.picture();
    CHECK((f.views.map.flags & kMapPicked) == 0);
    f.views.mapClick(320, 250);
    f.picture();
    CHECK(f.views.map.pickedId == static_cast<int16_t>(f.unitA.id));

    // The ground units' view F4 starts at it; without a pick at the list's first that fits.
    f.key(sim::kKeyF4);
    CHECK(f.views.ground.object.get() == &f.unitA);

    Flight g;

    g.key(sim::kKeyF4);
    CHECK(g.views.ground.object.get() == &g.unitB);

    // A click while the map is not shown does nothing.
    g.views.mapClick(320, 240);
    CHECK((g.views.map.flags & kMapClickPending) == 0);
}

TEST_CASE("map view: the clock F11 runs the time fast; F10 again with a modifier turns it on and off")
{
    Flight f;

    f.key(sim::kKeyF11);
    REQUIRE(f.views.current == ViewKind::Clock);
    CHECK(f.world().frameClock.fastTime);
    CHECK((f.world().timeOfDay.state.cameraFlags & sim::kCameraMapView) != 0);
    CHECK(f.views.drawn);
    CHECK_FALSE(f.views.worldDrawn);
    f.key(sim::kKeyF1);
    CHECK_FALSE(f.world().frameClock.fastTime);
    CHECK((f.world().timeOfDay.state.cameraFlags & sim::kCameraMapView) == 0);

    f.key(sim::kKeyF10);
    f.key(sim::kKeyF10);
    CHECK_FALSE(f.world().frameClock.fastTime);
    f.world().keys.modifiers = kCtrl;
    f.key(sim::kKeyF10);
    CHECK(f.world().frameClock.fastTime);
    f.key(sim::kKeyF10);
    CHECK_FALSE(f.world().frameClock.fastTime);
}
