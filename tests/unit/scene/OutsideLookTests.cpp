// The outside view by the mouse and touch (scene's OutsideLook and the views' placement, .claude/docs/scene.md "The
// outside view by the mouse and touch") on inputs the tests give, every platform: the gestures' target (a drag's
// turn by the window's height, the inversions, the wheel's and the pinch's zoom, the limits, the reset), the look shown
// eased by time the same at any refresh rate and the shortest way round, the fingers' drag and pinch, the outside
// camera placed with the look (none: the original's exactly; the pitch and the zoom cut to the original's limits) and
// turned to another look (the eye kept above its floor). And the numpad's steps in the modern picture: followed evenly
// at any refresh rate and to the view's own camera exactly, taken at once where the picture changes, the placed camera
// moved back to where the steps came from, a held key given again at the frames by the clock.
#include "core/FixedMath.h"
#include "data/FsimTables.h"
#include "scene/OutsideLook.h"
#include "scene/PoseSmoothing.h"
#include "scene/Views.h"

#include "unit/Test.h"

#include <array>
#include <cstdint>

using namespace reborn;
using scene::OutsideLook;
using scene::OutsideLookControl;
using scene::OutsideLookSettings;
using scene::smooth::Vec3d;

namespace
{

// The natural logarithm of a positive value and a power of one near 1 (Symbian's compiler A has no <cmath>): halved
// or doubled to near 1, then the series of the inverse hyperbolic tangent; the exponential's series, halved and
// squared.
double logarithm(double x)
{
    double whole = 0.0;

    for (; x > 1.5; x *= 0.5)
    {
        whole += 0.693147180559945309;
    }

    for (; x < 0.75; x *= 2.0)
    {
        whole -= 0.693147180559945309;
    }

    const double z = (x - 1.0) / (x + 1.0);
    double term = z;
    double sum = 0.0;

    for (int n = 1; n < 40; n += 2)
    {
        sum += term / n;
        term *= z * z;
    }

    return whole + 2.0 * sum;
}

double power(double base, double exponent)
{
    const double x = logarithm(base) * exponent / 1024.0;
    double term = 1.0;
    double sum = 1.0;

    for (int n = 1; n < 12; ++n)
    {
        term *= x / n;
        sum += term;
    }

    for (int i = 0; i < 10; ++i)
    {
        sum *= sum;
    }

    return sum;
}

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

TEST_CASE("outside follow: a held key's steps make an even motion at any refresh rate")
{
    // Numpad 4 held: 0x80 more at each frame, 31 ms apart (with a pause after the first, as a keyboard's repeat is not
    // tested here), shown at the display's refreshes.
    constexpr double kFrameUs = 31000.0;
    constexpr double kStep = 128.0;

    for (const double hz : {60.0, 144.0, 240.0})
    {
        CAPTURE(hz);

        scene::OutsideFollow follow;

        follow.setEaseMs(60);

        scene::OutsidePlacement placed;

        placed.placed = true;
        placed.baseDistance = placed.distance = 10000;

        const double refreshUs = 1e6 / hz;
        double nextFrame = 0.0;
        double heading = 7000.0; // over the half turn on the way
        double last = 0.0;
        double least = 1e9;
        double most = -1e9;

        for (int i = 0; i * refreshUs < 3e6; ++i)
        {
            const double now = i * refreshUs;

            if (now >= nextFrame)
            {
                nextFrame += kFrameUs;
                heading = scene::wrapAngle(heading + kStep);
            }

            placed.heading = static_cast<int32_t>(heading);

            const scene::OutsideLag lag = follow.follow(2, 7, placed, i == 0 ? 0.0 : refreshUs);
            const double shown = heading + lag.heading;

            if (now > 600000.0)
            {
                const double speed = scene::angleDifference(shown, last) / refreshUs * kFrameUs / kStep;

                least = speed < least ? speed : least;
                most = speed > most ? speed : most;

                // Behind by the two time constants and up to a frame.
                CHECK(lag.heading < 0.0);
                CHECK(lag.heading > -kStep * (120000.0 + 2.0 * kFrameUs) / kFrameUs);
            }

            last = shown;
        }

        // The steps themselves are 0 or a whole step at a refresh (0 to 7.4 times the speed at 240 Hz).
        CHECK(least > 0.85);
        CHECK(most < 1.15);
    }
}

TEST_CASE("outside follow: the same at any refresh rate, to the view's own camera exactly, at once where it changes")
{
    scene::OutsidePlacement placed;

    placed.placed = true;
    placed.heading = 1000;
    placed.lookHeading = 200; // the mouse's: not followed here
    placed.pitch = 510;
    placed.lookPitch = 0;
    placed.distance = placed.baseDistance = 8000;
    placed.shift = Vec3d{0.0, 40.0, 0.0};

    scene::OutsideFollow a;
    scene::OutsideFollow b;

    a.setEaseMs(60);
    b.setEaseMs(60);
    CHECK(a.follow(2, 7, placed, 7000.0).none()); // the first picture at once
    CHECK(b.follow(2, 7, placed, 7000.0).none());

    // The mouse's look alone moves nothing here.
    placed.heading = 1500;
    placed.lookHeading = 700;
    CHECK(a.follow(2, 7, placed, 7000.0).none());
    CHECK(b.follow(2, 7, placed, 7000.0).none());

    // A turn, a raise, a zoom and the shift with it.
    placed.heading += 512;
    placed.pitch += 0x111;
    placed.distance = placed.baseDistance = 10000;
    placed.shift.y = 90.0;

    const scene::OutsideLag once = a.follow(2, 7, placed, 60000.0);
    scene::OutsideLag parts;

    for (int i = 0; i < 9; ++i)
    {
        parts = b.follow(2, 7, placed, 60000.0 / 9.0);
    }

    // One time constant: 2/e of the way is left.
    CHECK(closeTo(once.heading, -512.0 * 2.0 * 0.36787944117144233, 1e-6));
    CHECK(closeTo(once.distance, 1.0 - 0.2 * 2.0 * 0.36787944117144233, 1e-9));
    CHECK(closeTo(once.shift.y, -50.0 * 2.0 * 0.36787944117144233, 1e-6));
    CHECK(closeTo(once.heading, parts.heading, 1e-6));
    CHECK(closeTo(once.pitch, parts.pitch, 1e-6));
    CHECK(closeTo(once.distance, parts.distance, 1e-9));
    CHECK(closeTo(once.shift.y, parts.shift.y, 1e-6));

    // It ends at the view's own camera, exactly.
    scene::OutsideLag end = once;

    for (int i = 0; i < 288; ++i)
    {
        end = a.follow(2, 7, placed, 1e6 / 144.0);
    }

    CHECK(end.none());

    // Another object, another view, a picture that is none of the outside views', forgotten, no time constant: at once.
    const auto moved = [&]() { placed.heading += 512; };

    moved();
    CHECK(a.follow(2, 8, placed, 7000.0).none());
    moved();
    CHECK(a.follow(5, 8, placed, 7000.0).none());
    moved();
    CHECK_FALSE(a.follow(5, 8, placed, 7000.0).none());
    placed.placed = false;
    CHECK(a.follow(5, 8, placed, 7000.0).none());
    placed.placed = true;
    CHECK(a.follow(5, 8, placed, 7000.0).none());
    moved();
    a.forget();
    CHECK(a.follow(5, 8, placed, 7000.0).none());
    a.setEaseMs(0);
    moved();
    CHECK(a.follow(5, 8, placed, 7000.0).none());
}

TEST_CASE("outside follow: the placed camera moved back by the lag is the camera of the steps before")
{
    const core::fixed::TrigTables t = trig().tables();
    scene::OutsideViewState before;

    before.heading = 0x300;
    before.pitch = 0x200;
    before.distance = 0x40;

    scene::OutsideViewState after = before;

    after.heading = 0x500;
    after.pitch = 0x311;
    after.distance = 0x50;

    OutsideLook none;
    const scene::OutsideGeometry from = scene::placeOutside(t, before, none, 300, 0x20);
    const scene::OutsideGeometry to = scene::placeOutside(t, after, none, 300, 0x20);
    Vec3d fromOffset;
    scene::smooth::Axes3d fromAxes{};

    cameraOf(from, fromOffset, fromAxes);

    Vec3d offset;
    scene::smooth::Axes3d axes{};

    cameraOf(to, offset, axes);

    // The eye with a shift, as over an object on the ground: 500 before, 800 after.
    fromOffset.y += 500.0;
    offset.y += 800.0;

    scene::OutsidePlacement placed = to.placement;

    placed.placed = true;
    placed.floor = -1000000;

    scene::OutsideLag lag;

    lag.heading = -0x200;
    lag.pitch = -0x111;
    lag.distance = static_cast<double>(from.distance) / to.distance;
    lag.shift = Vec3d{0.0, -300.0, 0.0};

    Vec3d o = offset;
    scene::smooth::Axes3d a = axes;

    CHECK(scene::turnOutsideCamera(placed, none, 0.0, o, a, lag));

    const double tolerance = from.distance * 0.002;

    CHECK(closeTo(o.x, fromOffset.x, tolerance));
    CHECK(closeTo(o.y, fromOffset.y, tolerance));
    CHECK(closeTo(o.z, fromOffset.z, tolerance));

    for (size_t k = 0; k < 3; ++k)
    {
        CHECK(closeTo(scene::smooth::dot(a[k], fromAxes[k]), 1.0, 0.002));
    }

    // The shift alone moves the eye and turns nothing.
    lag = scene::OutsideLag{};
    lag.shift = Vec3d{0.0, -300.0, 0.0};
    o = offset;
    a = axes;
    CHECK(scene::turnOutsideCamera(placed, none, 0.0, o, a, lag));
    CHECK(closeTo(o.y, offset.y - 300.0, 1e-6));
    CHECK(closeTo(o.x, offset.x, 1e-6));
    CHECK(closeTo(scene::smooth::dot(a[2], axes[2]), 1.0, 0.001)); // (the placed axes are whole 1.14 numbers)

    // Not past straight above.
    placed.pitch = 0x1000 + 10;
    lag = scene::OutsideLag{};
    lag.pitch = 500.0;
    o = offset;
    a = axes;
    CHECK_FALSE((scene::turnOutsideCamera(placed, none, 0.0, o, a, lag) && !closeTo(o.y, offset.y, 1.0)));
}

TEST_CASE("camera keys: the numpad's that move the camera, a held one given again evenly at the frames")
{
    using scene::CameraKeysHeld;
    constexpr std::array<uint16_t, 10> kCamera = {0x47, 0x48, 0x49, 0x4B, 0x4D, 0x4F, 0x50, 0x51, 0x37, 0x135};

    for (const uint16_t place : kCamera)
    {
        CHECK(CameraKeysHeld::cameraKey(place));
    }

    // Numpad - 5 + 0 ., the main /, the extended arrows and Print Screen, F2.
    constexpr std::array<uint16_t, 13> kOthers = {0x4A,  0x4C,  0x4E,  0x52,  0x53,  0x35, 0x147,
                                                  0x148, 0x14B, 0x14D, 0x150, 0x137, 0x3C};

    for (const uint16_t place : kOthers)
    {
        CHECK_FALSE(CameraKeysHeld::cameraKey(place));
    }

    std::array<CameraKeysHeld::Again, CameraKeysHeld::kKeys> again{};
    CameraKeysHeld keys;

    CHECK(keys.frame(1000, true, again) == 0);
    CHECK_FALSE(keys.held(0x4B));
    keys.pressed(0x4B);
    CHECK(keys.held(0x4B));
    CHECK_FALSE(keys.held(0x48));

    // Frames about 31 ms apart, each up to 5 ms late: none in the first 110 ms, then one at each.
    uint32_t frames = 0;

    for (uint32_t i = 0; i < 100; ++i)
    {
        const uint64_t now = 1000000 + uint64_t{i} * 31250 + (i * 7 % 6) * 1000;
        const size_t count = keys.frame(now, true, again);
        const uint64_t held = now - 1000000;

        if (held < 110000)
        {
            CHECK(count == 0);
            continue;
        }

        REQUIRE(count == 1);
        CHECK(again[0].place == 0x4B);
        CHECK(again[0].times == 1);
        ++frames;
    }

    CHECK(frames == 96);

    // Frames at half the pace: two at each; a stall: no more than the most at once.
    const uint64_t later = 1000000 + 100ull * 31250;

    (void)keys.frame(later, true, again);
    CHECK(keys.frame(later + 62500, true, again) == 1);
    CHECK(again[0].times == 2);
    CHECK(keys.frame(later + 3000000, true, again) == 1);
    CHECK(again[0].times == CameraKeysHeld::kMostAtOnce);

    // While the keyboard's own repeat stands: none, and nothing made up for afterwards.
    CHECK(keys.frame(later + 4000000, false, again) == 0);
    CHECK(keys.frame(later + 4031250, true, again) == 1);
    CHECK(again[0].times == 1);

    // Two held, one let go.
    keys.pressed(0x48);
    (void)keys.frame(later + 4062500, true, again);
    CHECK(keys.frame(later + 4062500 + 200000, true, again) == 2);
    keys.released(0x4B);
    CHECK(keys.frame(later + 4062500 + 231250, true, again) == 1);
    CHECK(again[0].place == 0x48);
    keys.clear();
    CHECK(keys.frame(later + 5000000, true, again) == 0);
}

TEST_CASE("camera keys: without a numpad the cursor's and the radar zoom's keys stand for it")
{
    using scene::CameraKeysHeld;
    constexpr std::array<std::array<uint16_t, 2>, 6> kPairs = {
        {{0x33, 0x4B}, {0x35, 0x4D}, {0x27, 0x48}, {0x34, 0x50}, {0x0D, 0x37}, {0x0C, 0x135}}};

    for (const auto& pair : kPairs)
    {
        CAPTURE(pair[0]);
        CHECK(CameraKeysHeld::standsFor(pair[0]) == pair[1]);
        CHECK(CameraKeysHeld::cameraKey(pair[1]));
        CHECK_FALSE(CameraKeysHeld::cameraKey(pair[0]));

        std::array<CameraKeysHeld::Again, CameraKeysHeld::kKeys> again{};
        CameraKeysHeld keys;

        keys.pressed(pair[0]);
        CHECK(keys.held(pair[0]));
        CHECK_FALSE(keys.held(pair[1]));
        CHECK(keys.frame(1000000, true, again) == 0);
        CHECK(keys.frame(1120000, true, again) == 1);
        CHECK(again[0].place == pair[1]);
        CHECK(again[0].times == 1);
        keys.released(pair[0]);
        CHECK(keys.frame(1500000, true, again) == 0);
    }

    for (const int place : {0x4B, 0x135, 0x135 + 1, 0x28, 0x0E, 0x147})
    {
        CHECK(CameraKeysHeld::standsFor(static_cast<uint16_t>(place)) == 0);
    }
}

TEST_CASE("camera keys: a held key's motion is even at the refreshes, though its steps come at uneven frames")
{
    using scene::CameraKeysHeld;
    constexpr double kStep = 128.0; // numpad 4, 32 a second

    for (const double hz : {60.0, 144.0})
    {
        CAPTURE(hz);

        CameraKeysHeld keys;
        scene::OutsideFollow follow;

        follow.setEaseMs(60);

        scene::OutsidePlacement placed;

        placed.placed = true;
        placed.baseDistance = placed.distance = 10000;
        placed.nearest = 1000;
        placed.farthest = 96000;

        std::array<CameraKeysHeld::Again, CameraKeysHeld::kKeys> again{};
        const double refreshUs = 1e6 / hz;

        keys.pressed(0x33);

        double nextFrame = 0.0;
        double heading = 0.0;
        double last = 0.0;
        double least = 1e9;
        double most = -1e9;
        int frames = 0;

        for (int i = 0; i * refreshUs < 3e6; ++i)
        {
            const uint64_t now = 1000000 + static_cast<uint64_t>(i * refreshUs);

            if (i * refreshUs >= nextFrame)
            {
                nextFrame += frames++ % 3 == 0 ? 62500.0 : 31250.0; // as the window's

                const size_t count = keys.frame(now, true, again);

                heading += count != 0 ? kStep * again[0].times : 0.0;
            }

            placed.heading = static_cast<int32_t>(scene::wrapAngle(heading));

            const scene::OutsideLag ahead = keys.ahead(now, 0, placed);
            const scene::OutsideLag lag = follow.follow(2, 7, placed, i == 0 ? 0.0 : refreshUs, ahead);
            const double shown = heading + lag.heading;

            if (i * refreshUs > 900000.0)
            {
                const double speed = (shown - last) / refreshUs * CameraKeysHeld::kEveryUs / kStep;

                least = speed < least ? speed : least;
                most = speed > most ? speed : most;
            }

            last = shown;
        }

        CHECK(least > 0.98);
        CHECK(most < 1.02);
    }
}

TEST_CASE("camera keys: a held zoom key's motion is even, 1 : 3 a second, and never turns back when let go")
{
    using scene::CameraKeysHeld;
    std::array<CameraKeysHeld::Again, CameraKeysHeld::kKeys> again{};

    for (const uint16_t place : {uint16_t{0x0D}, uint16_t{0x0C}})
    {
        const double step = place == 0x0D ? 0x3333 / 16384.0 : 0x5000 / 16384.0;
        CameraKeysHeld keys;

        keys.pressed(place);

        scene::OutsidePlacement placed;

        placed.placed = true;
        placed.baseDistance = placed.distance = 1 << 24;
        placed.nearest = 1;
        placed.farthest = 0x7FFFFFFF;
        (void)keys.frame(1000000, true, again);

        double given = 0.0; // the steps given, and those the camera shown has come to
        double last = 0.0;
        uint64_t startUs = 0;

        for (uint64_t nowUs = 1007000; nowUs < 3000000; nowUs += 7000)
        {
            const size_t count = keys.frame(nowUs, true, again);

            for (size_t i = 0; i < count; ++i)
            {
                given += again[i].times;
            }

            if (given == 0.0)
            {
                continue;
            }

            startUs = startUs != 0 ? startUs : nowUs;

            const double shown = given + logarithm(keys.ahead(nowUs, 0, placed).distance) / logarithm(step);

            CHECK(closeTo(shown, static_cast<double>(nowUs - startUs) / CameraKeysHeld::kZoomEveryUs, 1e-3));
            CHECK(shown >= last);
            CHECK(shown <= given + 1e-9);
            last = shown;
        }

        CHECK(closeTo(power(0x5000 / 16384.0, 1000000.0 / CameraKeysHeld::kZoomEveryUs), 3.05, 0.01));
    }
}

TEST_CASE("camera keys: what a held key has come to stays within the views' limits")
{
    using scene::CameraKeysHeld;
    std::array<CameraKeysHeld::Again, CameraKeysHeld::kKeys> again{};
    scene::OutsidePlacement placed;

    placed.placed = true;
    placed.pitch = 4096 + 10; // the most, with the original's +10
    placed.baseDistance = placed.distance = 1000;
    placed.nearest = 1000;
    placed.farthest = 96000;

    CameraKeysHeld keys;

    keys.pressed(0x27);
    keys.pressed(0x0D);
    (void)keys.frame(1000000, true, again);
    (void)keys.frame(1120000, true, again);
    CHECK(keys.ahead(1120000 + 31000, 0, placed).none());

    CameraKeysHeld away; // the farthest, a whole number of radii

    away.pressed(0x0C);
    (void)away.frame(1000000, true, again);
    (void)away.frame(1120000, true, again);
    placed.baseDistance = placed.distance = 95000;
    CHECK(away.ahead(1120000 + 31000, 0, placed).none());
    placed.pitch = 10;
    placed.baseDistance = 10000;

    const scene::OutsideLag ahead = keys.ahead(1120000 + 31250, 0, placed);

    CHECK(closeTo(ahead.pitch, 0x44, 1e-6));

    // The zoom's step is given as it begins: the camera shown comes from the last one to it.
    const double part = 1.0 - 31250.0 / CameraKeysHeld::kZoomEveryUs;

    CHECK(closeTo(ahead.distance, power(16384.0 / 0x3333, part), 1e-6));
    CHECK(closeTo(keys.ahead(1120000 + 31250, 0x10, placed).pitch, 0x111, 1e-6)); // with Ctrl: the faster turn
    placed.placed = false;
    CHECK(keys.ahead(1120000 + 31250, 0, placed).none());
}
