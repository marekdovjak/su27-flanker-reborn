// The outside view by the mouse and touch (scene's OutsideLook and the views' placement, .claude/docs/scene.md "The
// outside view by the mouse and touch") on inputs the tests give, every platform: the gestures' target (a drag's
// turn by the window's height, the inversions, the wheel's and the pinch's zoom, the limits, the reset), the look shown
// eased by time the same at any refresh rate and the shortest way round, the fingers' drag and pinch, the outside
// camera placed with the look (none: the original's exactly; the pitch and the zoom cut to the original's limits) and
// turned to another look (the eye kept above its floor).
#include "core/FixedMath.h"
#include "data/FsimTables.h"
#include "scene/OutsideLook.h"
#include "scene/PoseSmoothing.h"
#include "scene/Views.h"

#include "unit/Test.h"

#include <cstdint>

using namespace reborn;
using scene::OutsideLook;
using scene::OutsideLookControl;
using scene::OutsideLookSettings;
using scene::smooth::Vec3d;

namespace
{

bool closeTo(double a, double b, double tolerance)
{
    const double d = a - b;
    return d <= tolerance && d >= -tolerance;
}

// The sine table of core's math (a quarter turn in 256 steps, 1.14), from the series.
data::TrigTableData& trig()
{
    static data::TrigTableData* made = nullptr;
    if (made == nullptr)
    {
        made = new data::TrigTableData();
        for (size_t i = 0; i < made->sine.size(); ++i)
        {
            const double x = static_cast<double>(i) * 16.0 * 2.0 * 3.14159265358979323846 / 16384.0;
            double term = x;
            double sum = 0.0;
            for (int n = 0; n < 12; ++n)
            {
                sum += term;
                term *= -x * x / static_cast<double>((2 * n + 2) * (2 * n + 3));
            }
            made->sine[i] = static_cast<uint16_t>(sum * 16384.0 + 0.5);
        }
    }
    return *made;
}

// The original's placement as the views made it before the look (its command's end), for the look none.
scene::OutsideGeometry original(scene::OutsideViewState& outside, int16_t radius, int16_t least)
{
    namespace x86 = core::x86;
    namespace fixed = core::fixed;
    const fixed::TrigTables t = trig().tables();
    scene::OutsideGeometry g;
    if (outside.distance <= least)
    {
        outside.distance = least;
    }
    const int32_t headingAngle = static_cast<int16_t>(outside.heading + 4);
    const int32_t pitchAngle = static_cast<int16_t>(outside.pitch + 10);
    const int32_t cosHeading = static_cast<int16_t>(fixed::cosine(t, headingAngle));
    const int32_t sinHeading = static_cast<int16_t>(fixed::sine(t, headingAngle));
    g.direction.y = x86::neg(static_cast<int16_t>(fixed::sine(t, pitchAngle)));
    const int32_t cosPitch = x86::neg(static_cast<int16_t>(fixed::cosine(t, pitchAngle)));
    g.direction.x = static_cast<int16_t>(x86::sar(x86::mul(cosHeading, cosPitch), 14));
    g.direction.z = static_cast<int16_t>(x86::sar(x86::mul(sinHeading, cosPitch), 14));
    g.distance = x86::mul(int32_t{outside.distance}, int32_t{radius});
    if (g.distance > scene::kOutsideMostDistance)
    {
        outside.distance =
            static_cast<int16_t>(x86::idiv(int64_t{scene::kOutsideMostDistance}, int32_t{radius}).quotient);
        g.distance = scene::kOutsideMostDistance;
    }
    g.offset = {fixed::mulShift14Wide(g.distance, g.direction.x), fixed::mulShift14Wide(g.distance, g.direction.y),
                fixed::mulShift14Wide(g.distance, g.direction.z)};
    return g;
}

Vec3d vectorOf(const core::fixed::Vector3s& v)
{
    return {v.x / 16384.0, v.y / 16384.0, v.z / 16384.0};
}

Vec3d vectorOf(const core::fixed::Vector3i& v)
{
    return {static_cast<double>(v.x), static_cast<double>(v.y), static_cast<double>(v.z)};
}

// The camera of a placement as the views make it (the eye from the object, its axes) in doubles.
void cameraOf(const scene::OutsideGeometry& g, Vec3d& offset, scene::smooth::Axes3d& axes)
{
    const core::fixed::Axes a =
        core::fixed::lookAlong(g.direction, core::fixed::Vector3s{0, -0x4000, 0}, 0xFF, core::fixed::Vector3s{});
    for (size_t k = 0; k < 3; ++k)
    {
        axes[k] = vectorOf(a.axis[k]);
    }
    offset = Vec3d{} - vectorOf(g.offset);
}

} // namespace

TEST_CASE("outside look: a drag turns by the window's height, inverted, the pitch held, the heading wrapped")
{
    OutsideLookControl look;
    OutsideLookSettings settings;
    settings.turnDegrees = 180;
    look.setSettings(settings);
    look.drag(0.5, 0.25); // half the height across: 90 degrees; a quarter down: 45 degrees up
    CHECK(closeTo(look.target().heading, 4096.0, 1e-9));
    CHECK(closeTo(look.target().pitch, 2048.0, 1e-9));
    look.drag(1.0, 0.0); // 180 more: 270 is -90
    CHECK(closeTo(look.target().heading, -4096.0, 1e-9));
    look.drag(0.0, 5.0); // the pitch held within two quarter turns between frames
    CHECK(closeTo(look.target().pitch, 8192.0, 1e-9));
    look.reset();
    CHECK(look.target().none());

    settings.invert = scene::LookInvert::Both;
    settings.turnDegrees = 90;
    look.setSettings(settings);
    look.drag(1.0, 1.0);
    CHECK(closeTo(look.target().heading, -4096.0, 1e-9));
    CHECK(closeTo(look.target().pitch, -4096.0, 1e-9));
    settings.invert = scene::LookInvert::Up;
    look.setSettings(settings);
    look.reset();
    look.drag(1.0, 1.0);
    CHECK(closeTo(look.target().heading, 4096.0, 1e-9));
    CHECK(closeTo(look.target().pitch, -4096.0, 1e-9));
}

TEST_CASE("outside look: the wheel's notches and the pinch zoom within the settings' limits")
{
    OutsideLookControl look;
    OutsideLookSettings settings;
    settings.wheelPercent = 15;
    settings.nearestPercent = 10;
    settings.farthestPercent = 1000;
    look.setSettings(settings);
    look.wheel(1.0); // away from the player: nearer
    CHECK(closeTo(look.target().zoom, 1.0 / 1.15, 1e-12));
    look.wheel(-3.0);
    CHECK(closeTo(look.target().zoom, 1.15 * 1.15, 1e-12));
    look.wheel(0.5); // a fine wheel's half notch
    CHECK(closeTo(look.target().zoom * look.target().zoom, 1.15 * 1.15 * 1.15, 1e-9));
    look.wheel(-100.0);
    CHECK(look.target().zoom == 10.0);
    look.reset();
    look.pinch(2.0); // spread: nearer
    CHECK(closeTo(look.target().zoom, 0.5, 1e-12));
    look.pinch(0.25);
    CHECK(closeTo(look.target().zoom, 2.0, 1e-12));
    look.pinch(100.0);
    CHECK(closeTo(look.target().zoom, 0.1, 1e-12));
    // The views' limits taken back.
    OutsideLook limited = look.target();
    limited.zoom = 0.5;
    limited.pitch = 300.0;
    look.limitTo(limited);
    CHECK(look.target() == limited);
}

TEST_CASE("outside look: the look shown eased by time, the same at any refresh rate, the shortest way round")
{
    CHECK(closeTo(scene::expNegative(0.0), 1.0, 1e-15));
    CHECK(closeTo(scene::expNegative(1.0), 0.36787944117144233, 1e-14));
    CHECK(closeTo(scene::expNegative(10.0), 4.5399929762484854e-5, 1e-17));
    CHECK(scene::expNegative(800.0) == 0.0);
    CHECK(closeTo(scene::wrapAngle(8192.0), 8192.0, 0.0));
    CHECK(closeTo(scene::wrapAngle(-8192.0), 8192.0, 0.0));
    CHECK(closeTo(scene::wrapAngle(16384.0 * 3 + 100.0), 100.0, 1e-9));
    CHECK(closeTo(scene::angleDifference(-8000.0, 8000.0), 384.0, 1e-9));

    OutsideLookSettings settings;
    settings.easeMs = 50;
    OutsideLookControl a;
    OutsideLookControl b;
    a.setSettings(settings);
    b.setSettings(settings);
    a.drag(0.5, 0.0);
    b.drag(0.5, 0.0);
    a.ease(50000.0); // one time constant
    CHECK(closeTo(a.shown().heading, 4096.0 * (1.0 - 0.36787944117144233), 1e-6));
    for (int i = 0; i < 7; ++i)
    {
        b.ease(50000.0 / 7.0); // at 140 Hz
    }
    CHECK(closeTo(a.shown().heading, b.shown().heading, 1e-6));
    a.ease(2000000.0); // close enough: the target itself
    CHECK(a.shown() == a.target());

    // Across the half turn: the short way.
    OutsideLookControl c;
    c.setSettings(settings);
    c.drag(1.0 - 0.01, 0.0); // 178.2 degrees
    c.jump();
    c.drag(0.02, 0.0); // 181.8: -178.2
    c.ease(50000.0);
    const double moved = scene::angleDifference(c.shown().heading, 0.99 * 8192.0);
    CHECK(moved > 0.0);
    CHECK(moved < 0.02 * 8192.0);

    settings.easeMs = 0;
    c.setSettings(settings);
    c.wheel(2.0);
    c.ease(1.0);
    CHECK(c.shown() == c.target());
}

TEST_CASE("outside look: one finger drags, two pinch, a third does nothing")
{
    scene::TouchGestures touches;
    scene::TouchGestures::Gesture g = touches.down(7, 100.0, 100.0);
    CHECK_FALSE(g.drag);
    g = touches.move(7, 130.0, 90.0);
    CHECK(g.drag);
    CHECK(closeTo(g.dx, 30.0, 1e-12));
    CHECK(closeTo(g.dy, -10.0, 1e-12));
    touches.down(9, 230.0, 90.0); // 100 apart
    g = touches.move(9, 330.0, 90.0);
    CHECK_FALSE(g.drag);
    CHECK(g.pinch);
    CHECK(closeTo(g.ratio, 2.0, 1e-12));
    g = touches.move(7, 230.0, 90.0); // the other finger: 100 apart again
    CHECK(closeTo(g.ratio, 0.5, 1e-12));
    touches.down(11, 0.0, 0.0);
    g = touches.move(11, 10.0, 10.0);
    CHECK_FALSE(g.drag);
    CHECK_FALSE(g.pinch);
    touches.up(11);
    touches.up(7);
    CHECK(touches.count() == 1);
    g = touches.move(9, 340.0, 95.0); // the finger left drags on
    CHECK(g.drag);
    CHECK(closeTo(g.dx, 10.0, 1e-12));
    g = touches.move(42, 1.0, 1.0); // no such finger
    CHECK_FALSE(g.drag);
}

TEST_CASE("outside look: the camera placed with the look none is the original's; the look turns, cut to the limits")
{
    const core::fixed::TrigTables t = trig().tables();
    const int16_t radius = 300;
    const int16_t least = 0x20;
    // The look none: the original's exactly, over angles and distances.
    for (int16_t heading = -0x2000; heading < 0x2000; heading = static_cast<int16_t>(heading + 0x333))
    {
        for (int16_t pitch = -0x1000; pitch <= 0x1000; pitch = static_cast<int16_t>(pitch + 0x199))
        {
            for (const int16_t distance : {int16_t{0x10}, int16_t{0x40}, int16_t{0x2000}})
            {
                scene::OutsideViewState mine;
                mine.heading = heading;
                mine.pitch = pitch;
                mine.distance = distance;
                scene::OutsideViewState theirs = mine;
                OutsideLook none;
                const scene::OutsideGeometry g = scene::placeOutside(t, mine, none, radius, least);
                const scene::OutsideGeometry o = original(theirs, radius, least);
                CHECK(none.none());
                CHECK(mine.distance == theirs.distance);
                CHECK(g.direction.x == o.direction.x);
                CHECK(g.direction.y == o.direction.y);
                CHECK(g.direction.z == o.direction.z);
                CHECK(g.distance == o.distance);
                CHECK(g.offset.x == o.offset.x);
                CHECK(g.offset.y == o.offset.y);
                CHECK(g.offset.z == o.offset.z);
                CHECK(g.placement.baseDistance == o.distance);
            }
        }
    }

    // A quarter turn across: the direction turned a quarter round the vertical.
    scene::OutsideViewState state;
    state.heading = -4;
    state.pitch = -10;
    OutsideLook look;
    look.heading = 4096.0;
    const scene::OutsideGeometry turned = scene::placeOutside(t, state, look, radius, least);
    OutsideLook none;
    const scene::OutsideGeometry ahead = scene::placeOutside(t, state, none, radius, least);
    CHECK(ahead.direction.x == -16384);
    CHECK(turned.direction.z == -16384);
    CHECK(turned.direction.x == 0);
    CHECK(turned.placement.lookHeading == 4096);

    // The pitch cut so the sum stays within a quarter turn; the zoom cut to the least and the most.
    state.pitch = 0x800;
    look = OutsideLook{};
    look.pitch = 4096.0;
    look.zoom = 2.0;
    const scene::OutsideGeometry up = scene::placeOutside(t, state, look, radius, least);
    CHECK(look.pitch == 0x800);
    CHECK(up.placement.pitch == 0x1000 + 10);
    CHECK(up.distance == 2 * up.placement.baseDistance);
    look.zoom = 0.01;
    const scene::OutsideGeometry nearest = scene::placeOutside(t, state, look, radius, least);
    CHECK(nearest.distance == least * radius);
    CHECK(closeTo(look.zoom, static_cast<double>(least * radius) / nearest.placement.baseDistance, 1e-12));
    look.zoom = 1000.0;
    const scene::OutsideGeometry farthest = scene::placeOutside(t, state, look, radius, least);
    CHECK(farthest.distance == scene::kOutsideMostDistance);
}

TEST_CASE("outside look: the placed camera turned to another look, its eye kept above the floor")
{
    const core::fixed::TrigTables t = trig().tables();
    scene::OutsideViewState state;
    state.heading = 0x300;
    state.pitch = 0x200;
    state.distance = 0x40;
    OutsideLook placedLook;
    const scene::OutsideGeometry g = scene::placeOutside(t, state, placedLook, 300, 0x20);
    scene::OutsidePlacement placed = g.placement;
    placed.placed = true;
    placed.floor = -1000000;
    Vec3d offset;
    scene::smooth::Axes3d axes{};
    cameraOf(g, offset, axes);

    // The same look: nothing to turn.
    {
        Vec3d o = offset;
        scene::smooth::Axes3d a = axes;
        CHECK_FALSE(scene::turnOutsideCamera(placed, placedLook, 0.0, o, a));
    }
    // A quarter turn and twice the distance: the eye a quarter round at twice the distance, still looking at the
    // object, the axes square.
    {
        OutsideLook look;
        look.heading = 4096.0;
        look.zoom = 2.0;
        Vec3d o = offset;
        scene::smooth::Axes3d a = axes;
        CHECK(scene::turnOutsideCamera(placed, look, 0.0, o, a));
        const double before = scene::smooth::length(offset);
        CHECK(closeTo(scene::smooth::length(o), 2.0 * before, before * 0.002));
        // Horizontally a quarter turn from where it was.
        const double dotAcross = (o.x * offset.x + o.z * offset.z);
        CHECK(closeTo(dotAcross / (before * before), 0.0, 0.002));
        CHECK(closeTo(o.y, 2.0 * offset.y, before * 0.002));
        // Looking at the object: axis 2 along -offset.
        const Vec3d at = (-1.0 / scene::smooth::length(o)) * o;
        CHECK(closeTo(scene::smooth::dot(a[2], at), 1.0, 0.002));
        CHECK(closeTo(scene::smooth::dot(a[0], a[1]), 0.0, 0.002));
        CHECK(a[1].y < 0.0); // down is down
    }
    // Lower than the floor: raised to it.
    {
        OutsideLook look;
        look.pitch = -2048.0; // 45 degrees lower: below the object
        Vec3d o = offset;
        scene::smooth::Axes3d a = axes;
        placed.floor = 0;
        CHECK(scene::turnOutsideCamera(placed, look, 0.0, o, a));
        CHECK(o.y >= -0.5);
        CHECK(o.y < 1.0);
        placed.floor = -1000000;
        Vec3d free = offset;
        scene::smooth::Axes3d b = axes;
        CHECK(scene::turnOutsideCamera(placed, look, 0.0, free, b));
        CHECK(free.y < -100.0);
    }
}
