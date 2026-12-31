// The views F3, F4, F6 and F8 and F9's target without the game (every platform; .claude/docs/scene.md "The tower view",
// "The outside view", "The chase view"): the tower's place beside the subject's path and its zoom, the ground units'
// and the ships' outside views with their objects and their cameras' places, the chase view without the weapons, the
// seat letting go of their objects, the outside views' target. The recorded flights show the same views
// (verification.md "The pictures' ratchet").
#include "core/Pose.h"
#include "scene/Views.h"
#include "sim/Keys.h"
#include "sim/World.h"

#include "unit/Test.h"

#include <cstdint>

using namespace reborn;
using namespace reborn::scene;
using core::fixed::Vector3i;
using core::fixed::Vector3s;

namespace
{
// Without its sign.
int32_t lengthOf(int32_t value)
{
    return value < 0 ? -value : value;
}

constexpr int32_t kHeight = 60000;
constexpr uint16_t kAircraftKind = 1;
constexpr uint16_t kUnitKind = 2;
constexpr uint16_t kShipKind = 3;
constexpr uint32_t kTargetFlag = 0x10;
constexpr uint32_t kShipFlag = 0x200;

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
    game->kinds[kUnitKind].radius = 20;
    game->kinds[kShipKind].radius = 100;
    game->kinds[kShipKind].halfLength = 6000;
    game->kinds[kShipKind].halfHeight = 300;
    game->kinds[kShipKind].halfWidth = 400;

    return *game;
}

bool same(const Vector3i& a, const Vector3i& b)
{
    return a.x == b.x && a.y == b.y && a.z == b.z;
}

class Body final : public sim::SimObject
{
};

constexpr uint32_t kAircraftFlags = sim::kObjectAlive | sim::kObjectSteps | sim::kObjectAircraft | sim::kObjectMoving;
constexpr uint32_t kUnitFlags = sim::kObjectAlive | sim::kObjectSteps | sim::kObjectOnGround | kTargetFlag;

// The player flying level along x over two ground units and a ship, no map (no tower to find).
class Flight
{
public:
    Flight() : world_(new sim::World(testGame()))
    {
        sim::World& w = *world_;

        w.player.kind = kAircraftKind;
        place(w.player, kAircraftFlags, {0, kHeight, 0});
        unitA.kind = kUnitKind;
        place(unitA, kUnitFlags, {5000, 0, 0});
        boat.kind = kShipKind;
        place(boat, kUnitFlags | kShipFlag, {9000, 0, 0});
        unitB.kind = kUnitKind;
        place(unitB, kUnitFlags, {6000, 0, 0});
        views.subject.set(&w.player);
        views.followedPlayer = true;
        views.current = ViewKind::Cockpit;
        views.wanted = ViewKind::Cockpit;
        views.camera.rect.set(0, 0, 640, 480);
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
        move(object, at);
    }

    static void move(sim::SimObject& object, const Vector3i& at)
    {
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

    Body unitA;
    Body boat;
    Body unitB;
    Views views;

private:
    sim::World* world_;
};
} // namespace

TEST_CASE("other views: the tower F3 beside the subject's path without a tower, looking at it, nearer by halves")
{
    Flight f;

    f.key(sim::kKeyF3);
    REQUIRE(f.views.current == ViewKind::Tower);

    // A step of the subject's axis 0 ahead, its axis 1 / 32 below.
    const Vector3i place{0x4000, kHeight - 0x200, 0};

    CHECK(same(f.views.tower.place, place));
    CHECK(f.views.tower.zoom == 0);
    CHECK(same(f.views.camera.pose.position, place));
    CHECK(f.views.eyeHeight == place.y);
    CHECK(f.views.camera.pose.axes.axis[2].x < -0x3F00); // looking back along -x at the subject
    CHECK(f.views.camera.subject.watches);
    CHECK(f.views.camera.subject.id == f.world().player.id);
    CHECK(same(f.views.camera.subject.place, place));
    CHECK(f.views.camera.subject.nearer == 0);

    // * halves the way: the eye half way, a quarter, an eighth; the next halving would leave 0x400 and is given back.
    const int32_t expected[] = {0x2000, 0x1000, 0x800, 0x800};

    for (const int32_t x : expected)
    {
        f.key(sim::kKeyNumStar);
        CHECK(f.views.camera.pose.position.x == x);
    }

    CHECK(f.views.tower.zoom == 3);
    CHECK(f.views.camera.subject.nearer == 3);
    f.key(sim::kKeyNumSlash);
    CHECK(f.views.camera.pose.position.x == 0x1000);

    // The place stays where it was found while the subject flies on; F3 again finds it anew.
    Flight::move(f.world().player, {3000, kHeight, 0});
    f.picture();
    CHECK(same(f.views.tower.place, place));
    f.key(sim::kKeyF3);
    CHECK(same(f.views.tower.place, Vector3i{3000 + 0x4000, kHeight - 0x200, 0}));

    // Left and entered again: the place and the zoom kept.
    f.key(sim::kKeyF1);
    f.key(sim::kKeyF3);
    CHECK(same(f.views.tower.place, Vector3i{3000 + 0x4000, kHeight - 0x200, 0}));
    CHECK(f.views.tower.zoom == 2);
}

TEST_CASE("other views: F4 the ground units in the list's order, round it, its camera raised with the distance")
{
    Flight f;

    f.key(sim::kKeyF4);
    REQUIRE(f.views.current == ViewKind::Ground);

    // (The list holds the objects added last first: from the player round to unit B.)
    CHECK(f.views.ground.object.get() == &f.unitB);

    // A ground unit's least distance, 0x80 of its radius; the camera raised by the radius x (0x80 / 6 - 8).
    CHECK(f.views.ground.distance == 0x80);
    CHECK(f.views.outsideShift.x == 0);
    CHECK(f.views.outsideShift.y == 20 * (0x80 / 6 - 8));
    CHECK(f.views.outsideShift.z == 0);
    CHECK(f.views.camera.pose.position.y == -f.views.outsideOffset.y + 20 * (0x80 / 6 - 8));
    CHECK(f.views.camera.subject.id == f.unitB.id);

    // F4 again: the next unit (the ship is not one of them), then round to the first.
    f.key(sim::kKeyF4);
    CHECK(f.views.ground.object.get() == &f.unitA);
    f.key(sim::kKeyF4);
    CHECK(f.views.ground.object.get() == &f.unitB);

    // The numpad turns it as the outside view's; a ship's camera place does not move for a unit.
    const int16_t heading = f.views.ground.heading;

    f.key(sim::kKeyNum4);
    CHECK(f.views.ground.heading == static_cast<int16_t>(heading + 0x80));
    f.key(sim::kKeyNum7);
    CHECK(f.views.shipPlace.along == 0);

    // The pilot's seat: every view lets go of its object, the next picture takes the next.
    f.views.seatMade(f.world(), f.world().player, f.unitA);
    CHECK(f.views.ground.object.get() == nullptr);
}

TEST_CASE("other views: F8 the ship, its camera's place along and up it, kept out of the ship's box when near")
{
    Flight f;

    f.key(sim::kKeyF8);
    REQUIRE(f.views.current == ViewKind::Ship);
    CHECK(f.views.ship.object.get() == &f.boat);

    // F8 again: the only ship again.
    f.key(sim::kKeyF8);
    CHECK(f.views.ship.object.get() == &f.boat);

    // 7 moves the place along the ship by 0x3FF while below 0x2000 (so 9 steps), 9 up, 5 back to the middle.
    for (int i = 0; i < 10; ++i)
    {
        f.key(sim::kKeyNum7);
    }

    CHECK(f.views.shipPlace.along == 9 * 0x3FF);
    f.key(sim::kKeyNum9);
    CHECK(f.views.shipPlace.up == 0x3FF);
    CHECK(f.views.outsideShift.x == static_cast<int16_t>(6000 * (9 * 0x3FF) >> 14));
    f.key(sim::kKeyNum3);
    f.key(sim::kKeyNum3);
    CHECK(f.views.shipPlace.up == -0x3FF);
    f.key(sim::kKeyNum5);
    CHECK(f.views.shipPlace.along == 0);
    CHECK(f.views.shipPlace.up == 0);

    // Brought near: within 0x40 of its radius the eye (with the place's shift) is kept outside the ship's box.
    for (int i = 0; i < 8; ++i)
    {
        f.key(sim::kKeyNumStar);

        const OutsideViewState& state = f.views.ship;

        CHECK(state.distance >= 0x12);

        if (state.distance > 0x40)
        {
            continue;
        }

        const Vector3s& shift = f.views.outsideShift;
        const Vector3s back{static_cast<int16_t>(-f.views.outsideOffset.x),
                            static_cast<int16_t>(-f.views.outsideOffset.y),
                            static_cast<int16_t>(-f.views.outsideOffset.z)};
        const Vector3s local = core::fixed::toInner(f.boat.drawn.axes, back);
        const int32_t along = lengthOf(local.x + shift.x);
        const int32_t up = lengthOf(local.y + shift.y);
        const int32_t across = lengthOf(local.z + shift.z);

        CHECK((along >= 6000 + (6000 >> 4) || up >= 3 * 300 || across >= 6000 / 2));
    }
}

TEST_CASE("other views: the chase view F6 behind its object, following no weapon")
{
    Flight f;

    f.key(sim::kKeyF6);
    REQUIRE(f.views.current == ViewKind::Chase);
    CHECK(f.views.chase.object.get() == &f.world().player);
    CHECK(f.views.camera.subject.lags);
    f.views.weaponReleased(f.world(), f.world().player, f.unitA);
    f.picture();
    CHECK(f.views.chase.object.get() == &f.world().player);

    // 8 and 2 its pitch, 5 straight behind.
    f.key(sim::kKeyNum8);
    CHECK(f.views.chase.pitch == -0x80);
    f.key(sim::kKeyNum5);
    CHECK(f.views.chase.pitch == -0x5B);
    CHECK(f.views.chase.heading == -0x88);
}

TEST_CASE("other views: F9 the next aircraft near the object as the outside view's target, let go when far")
{
    Flight f;
    constexpr uint32_t kTargetAircraft = kAircraftFlags | sim::kObjectTarget;
    Body near;

    near.kind = kAircraftKind;
    near.side = 1;
    f.place(near, kTargetAircraft, {3000, kHeight, 1000});

    Body far;

    far.kind = kAircraftKind;
    f.place(far, kTargetAircraft, {330000, kHeight, 0});

    Body notTarget;

    notTarget.kind = kAircraftKind;
    f.place(notTarget, kAircraftFlags, {2000, kHeight, 0});
    f.key(sim::kKeyF2);
    REQUIRE(f.views.current == ViewKind::Outside);
    REQUIRE(f.views.outside.object.get() == &f.world().player);
    CHECK(f.views.camera.outside.placed);

    // Only an aircraft that is a mission's target and nearer than 10 km: the near one; the camera looks past the
    // player at it from behind (the camera on the far side of the player), not placed by the view's angles.
    f.key(sim::kKeyF9);
    CHECK(f.views.outsideTarget.get() == &near);
    CHECK_FALSE(f.views.camera.outside.placed);
    CHECK(f.views.outsideDirection.x > 0);
    CHECK(f.views.camera.pose.position.x < 0);
    CHECK(lengthOf(f.views.outsideDirection.x) > lengthOf(f.views.outsideDirection.y));

    // Again: round the list to the same one; with the right Shift only the player's side: none, the target kept.
    f.key(sim::kKeyF9);
    CHECK(f.views.outsideTarget.get() == &near);
    f.world().keys.modifiers = sim::kModRightShift;
    f.key(sim::kKeyF9);
    CHECK(f.views.outsideTarget.get() == &near);
    f.world().keys.modifiers = sim::kModLeftShift;
    f.key(sim::kKeyF9);
    CHECK(f.views.outsideTarget.get() == &near);
    f.world().keys.modifiers = 0;

    // Farther than 12 km: let go at the next picture, the view's own camera again.
    Flight::move(near, {600000, kHeight, 0});
    f.picture();
    CHECK(f.views.outsideTarget.get() == nullptr);
    CHECK(f.views.camera.outside.placed);

    // The view's command 0 lets it go too.
    Flight::move(near, {3000, kHeight, 1000});
    f.key(sim::kKeyF9);
    CHECK(f.views.outsideTarget.get() == &near);
    f.key(sim::kKeyF1);
    f.key(sim::kKeyF2);
    CHECK(f.views.outsideTarget.get() == nullptr);
}
