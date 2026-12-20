// The smooth motion's math (scene's PoseSmoothing, .claude/docs/render-modern.md "Smooth motion") on poses the tests
// give, every platform: the square root and the trigonometry without <cmath>; quaternions from axes and back;
// interpolation exact at the steps' times and a constant motion along a straight line; prediction exact for a
// constant motion and a constant turn, a turning flight within a bound, at 1/16 s and at 1/128 s steps; the easing's
// jump at most the correction over its refreshes; the picture's clock; the scene's slots between the steps.
#include "core/Pose.h"
#include "data/PictureTables.h"
#include "scene/ModelColours.h"
#include "scene/PoseSmoothing.h"

#include "unit/Test.h"

#include <cstdint>

using namespace reborn;
using namespace reborn::scene::smooth;

namespace
{

constexpr double kPi = 3.14159265358979323846;

double distance(const Vec3d& a, const Vec3d& b)
{
    return length(a - b);
}

bool near(double a, double b, double tolerance)
{
    const double d = a - b;
    return d <= tolerance && -d <= tolerance;
}

// The axes of a body turned by a heading about the world's y (axis 0 the nose, 1 up, 2 the wing).
Axes3d headingAxes(double heading)
{
    double s = 0.0;
    double c = 0.0;
    sineCosine(heading, s, c);
    return {Vec3d{c, 0.0, s}, Vec3d{0.0, 1.0, 0.0}, Vec3d{-s, 0.0, c}};
}

// A step's pose of doubles: at a position with a velocity a step, its axes by a heading.
StepPose bodyAt(const Vec3d& position, const Vec3d& velocity, double heading)
{
    StepPose pose;
    pose.position = position;
    pose.velocity = velocity;
    pose.axes = headingAxes(heading);
    pose.turns = quatFromAxes(pose.axes, pose.orientation);
    return pose;
}

// The heading of axes made by headingAxes.
double headingOf(const Axes3d& axes)
{
    return arcTangent2(axes[0].z, axes[0].x);
}

core::fixed::Pose fixedPose(int32_t x, int32_t y, int32_t z, double heading)
{
    const Axes3d a = headingAxes(heading);
    core::fixed::Pose pose{};
    for (size_t k = 0; k < 3; ++k)
    {
        const auto round = [](double v)
        { return static_cast<int16_t>(v < 0.0 ? v * 16384.0 - 0.5 : v * 16384.0 + 0.5); };
        pose.axes.axis[k] = core::fixed::Vector3s{round(a[k].x), round(a[k].y), round(a[k].z)};
    }
    pose.position = core::fixed::Vector3i{x, y, z};
    return pose;
}

} // namespace

TEST_CASE("smoothing: the square root and the trigonometry")
{
    CHECK(squareRoot(0.0) == 0.0);
    CHECK(squareRoot(-4.0) == 0.0);
    CHECK(near(squareRoot(2.0), 1.4142135623730951, 1e-15));
    CHECK(near(squareRoot(1e12), 1e6, 1e-9));
    CHECK(near(squareRoot(1e-10), 1e-5, 1e-20));
    for (int i = -40; i <= 40; ++i)
    {
        const double angle = i * 0.37;
        double s = 0.0;
        double c = 0.0;
        sineCosine(angle, s, c);
        CHECK(near(s * s + c * c, 1.0, 1e-14));
        double wrapped = angle;
        while (wrapped > kPi)
        {
            wrapped -= 2.0 * kPi;
        }
        while (wrapped <= -kPi)
        {
            wrapped += 2.0 * kPi;
        }
        CHECK(near(arcTangent2(s, c), wrapped, 1e-13));
    }
    double s = 0.0;
    double c = 0.0;
    sineCosine(kPi / 6.0, s, c);
    CHECK(near(s, 0.5, 1e-15));
    CHECK(near(c, 0.8660254037844386, 1e-15));
    CHECK(near(arcTangent2(1.0, -1.0), 0.75 * kPi, 1e-15));
    CHECK(near(arcTangent2(-1.0, 0.0), -0.5 * kPi, 1e-15));
    CHECK(arcTangent2(0.0, 0.0) == 0.0);
}

TEST_CASE("smoothing: quaternions from axes and back")
{
    // A heading, a pitch and a roll: the axes back within a double's rounding.
    const core::fixed::Axes source = []
    {
        core::fixed::Axes a = core::fixed::identityAxes();
        const double h = 0.7;
        const double p = -0.3;
        double sh = 0.0;
        double ch = 0.0;
        double sp = 0.0;
        double cp = 0.0;
        sineCosine(h, sh, ch);
        sineCosine(p, sp, cp);
        const auto r = [](double v) { return static_cast<int16_t>(v < 0.0 ? v * 16384.0 - 0.5 : v * 16384.0 + 0.5); };
        a.axis[0] = {r(ch * cp), r(sp), r(sh * cp)};
        a.axis[1] = {r(-ch * sp), r(cp), r(-sh * sp)};
        a.axis[2] = {r(-sh), 0, r(ch)};
        return a;
    }();
    const StepPose step = stepPose(core::fixed::Pose{source, {1, 2, 3}}, {0, 0, 0});
    REQUIRE(step.turns);
    const Axes3d back = axesFromQuat(step.orientation);
    for (size_t k = 0; k < 3; ++k)
    {
        CHECK(distance(back[k], step.axes[k]) < 2e-4); // the 1.14 axes' own rounding
    }
    // A mirror gives no quaternion.
    Axes3d mirror = headingAxes(0.2);
    mirror[2] = -1.0 * mirror[2];
    Quat q;
    CHECK_FALSE(quatFromAxes(mirror, q));
    // The shortest turn, half way and taken twice.
    const Quat a = bodyAt({}, {}, 0.1).orientation;
    const Quat b = bodyAt({}, {}, 0.5).orientation;
    CHECK(near(headingOf(axesFromQuat(slerp(a, b, 0.5))), 0.3, 1e-12));
    CHECK(near(headingOf(axesFromQuat(slerp(a, b, 2.0))), 0.9, 1e-12));
    CHECK(near(turnAngle(multiply(b, conjugate(a))), 0.4, 1e-12));
    CHECK(near(turnAngle(power(multiply(b, conjugate(a)), -0.5)), 0.2, 1e-12));
}

TEST_CASE("smoothing: interpolation exact at the steps' times, a constant motion along its line")
{
    const StepPose a = stepPose(fixedPose(1000, 2000, -3000, 0.25), {96, -8, 40});
    const StepPose b = stepPose(fixedPose(1096, 1992, -2960, 0.40), {96, -8, 40});
    for (const double steps : {1.0, 2.0})
    {
        const SmoothPose at0 = interpolate(a, b, steps, 0.0);
        const SmoothPose at1 = interpolate(a, b, steps, 1.0);
        CHECK(at0.position.x == 1000.0);
        CHECK(at0.position.y == 2000.0);
        CHECK(at0.position.z == -3000.0);
        CHECK(at1.position.x == 1096.0);
        CHECK(at1.position.y == 1992.0);
        CHECK(at1.position.z == -2960.0);
        for (size_t k = 0; k < 3; ++k)
        {
            CHECK(at0.axes[k].x == a.axes[k].x);
            CHECK(at0.axes[k].y == a.axes[k].y);
            CHECK(at0.axes[k].z == a.axes[k].z);
            CHECK(at1.axes[k].x == b.axes[k].x);
            CHECK(at1.axes[k].z == b.axes[k].z);
        }
    }
    // The speeds agree with the move: a straight line at a constant speed.
    for (int i = 1; i < 8; ++i)
    {
        const double t = i / 8.0;
        const SmoothPose p = interpolate(a, b, 1.0, t);
        CHECK(distance(p.position, Vec3d{1000.0 + 96.0 * t, 2000.0 - 8.0 * t, -3000.0 + 40.0 * t}) < 1e-9);
        CHECK(near(headingOf(p.axes), 0.25 + 0.15 * t, 2e-4));
    }
    // Speeds that do not describe the move (a jump): the straight line between.
    const StepPose jumped = stepPose(fixedPose(5000, 2000, -3000, 0.25), {96, -8, 40});
    const SmoothPose half = interpolate(a, jumped, 1.0, 0.5);
    CHECK(distance(half.position, Vec3d{3000.0, 2000.0, -3000.0}) < 1e-9);
}

TEST_CASE("smoothing: interpolation of a turning flight within a bound")
{
    // 300 m/s in a 9 g turn (world units 1/32 m) at 1/16 s steps: the circle between two steps followed within a
    // twentieth of a unit (the straight line misses it by 5 units).
    const double speed = 9600.0 / 16.0;            // units a step
    const double turn = 9.0 * 9.81 / 300.0 / 16.0; // radians a step
    const double radius = speed / turn;
    const auto onCircle = [&](double steps)
    {
        double s = 0.0;
        double c = 0.0;
        sineCosine(steps * turn, s, c);
        return bodyAt(Vec3d{radius * s, 0.0, radius * (1.0 - c)}, Vec3d{speed * c, 0.0, speed * s}, steps * turn);
    };
    const StepPose a = onCircle(0.0);
    const StepPose b = onCircle(1.0);
    for (int i = 1; i < 8; ++i)
    {
        const double t = i / 8.0;
        const StepPose truth = onCircle(t);
        const SmoothPose p = interpolate(a, b, 1.0, t);
        CHECK(distance(p.position, truth.position) < 0.05);
        CHECK(near(headingOf(p.axes), t * turn, 1e-12));
    }
}

TEST_CASE("smoothing: prediction exact for a constant motion and turn, a turning flight within a bound")
{
    // Constant: the speed a step and the turn of the last two steps go on.
    const StepPose a = bodyAt({0.0, 500.0, 0.0}, {64.0, 2.0, -16.0}, 0.10);
    const StepPose b = bodyAt({64.0, 502.0, -16.0}, {64.0, 2.0, -16.0}, 0.13);
    const SmoothPose at0 = predict(&a, b, 1.0, 0.0);
    CHECK(at0.position.x == 64.0);
    CHECK(at0.axes[0].x == b.axes[0].x);
    for (int i = 1; i <= 8; ++i)
    {
        const double ahead = i / 8.0;
        const SmoothPose p = predict(&a, b, 1.0, ahead);
        CHECK(distance(p.position, Vec3d{64.0 + 64.0 * ahead, 502.0 + 2.0 * ahead, -16.0 - 16.0 * ahead}) < 1e-9);
        CHECK(near(headingOf(p.axes), 0.13 + 0.03 * ahead, 1e-12));
    }
    // Two steps apart (a frame that ran two): the turn a step is half of theirs.
    const StepPose c = bodyAt({128.0, 504.0, -32.0}, {64.0, 2.0, -16.0}, 0.16);
    CHECK(near(headingOf(predict(&a, c, 2.0, 1.0).axes), 0.19, 1e-12));
    // Without the step before: its speed, no turn.
    const SmoothPose alone = predict(nullptr, b, 0.0, 0.5);
    CHECK(distance(alone.position, Vec3d{96.0, 503.0, -24.0}) < 1e-9);
    CHECK(alone.axes[0].x == b.axes[0].x);

    // The turning flight of 300 m/s at 9 g, by 1/16 s steps and by 1/128 s steps: a step ahead within the circle's
    // sagitta over the step (the speed's line leaves the circle by it), the heading exactly.
    for (const double perSecond : {16.0, 128.0})
    {
        const double speed = 9600.0 / perSecond;
        const double turn = 9.0 * 9.81 / 300.0 / perSecond;
        const double radius = speed / turn;
        const auto onCircle = [&](double steps)
        {
            double s = 0.0;
            double cs = 0.0;
            sineCosine(steps * turn, s, cs);
            return bodyAt(Vec3d{radius * s, 0.0, radius * (1.0 - cs)}, Vec3d{speed * cs, 0.0, speed * s}, steps * turn);
        };
        const StepPose before = onCircle(4.0);
        const StepPose latest = onCircle(5.0);
        const double sagitta = radius * turn * turn / 2.0;
        for (int i = 1; i <= 8; ++i)
        {
            const double ahead = i / 8.0;
            const SmoothPose p = predict(&before, latest, 1.0, ahead);
            CHECK(distance(p.position, onCircle(5.0 + ahead).position) <= sagitta * ahead * ahead * 1.01 + 1e-9);
            CHECK(near(headingOf(p.axes), (5.0 + ahead) * turn, 1e-12));
        }
        CHECK(sagitta < (perSecond == 16.0 ? 5.6 : 0.09));
    }
}

TEST_CASE("smoothing: prediction's correction eased, each refresh's jump bounded")
{
    const SmoothPose shown = exactPose(bodyAt({100.0, 0.0, 0.0}, {}, 0.20));
    const SmoothPose corrected = exactPose(bodyAt({132.0, 0.0, 0.0}, {}, 0.10));
    for (const uint32_t refreshes : {1u, 4u, 9u})
    {
        Correction correction = correctionFrom(shown, corrected, refreshes);
        CHECK(near(length(correction.position), 32.0, 1e-12));
        CHECK(near(turnAngle(correction.orientation), 0.10, 1e-12));
        // The first refresh shows what was shown; then a share less each refresh, none after the last.
        SmoothPose last = applyCorrection(corrected, correction);
        CHECK(distance(last.position, shown.position) < 1e-9);
        CHECK(near(headingOf(last.axes), 0.20, 1e-12));
        for (uint32_t r = 1; r <= refreshes; ++r)
        {
            const SmoothPose next = applyCorrection(corrected, correction);
            CHECK(distance(next.position, last.position) <= 32.0 / refreshes + 1e-9);
            CHECK(near(headingOf(last.axes) - headingOf(next.axes), 0.10 / refreshes, 1e-12));
            last = next;
        }
        CHECK(distance(last.position, corrected.position) < 1e-12);
        CHECK(correction.left == 0);
        const SmoothPose after = applyCorrection(corrected, correction);
        CHECK(after.position.x == corrected.position.x);
    }
}

TEST_CASE("smoothing: the picture's clock never goes back unless it jumps")
{
    PictureClock clock;
    CHECK(clock.moment(1000000.0, 250000.0) == 1000000.0);
    CHECK(clock.moment(1016000.0, 250000.0) == 1016000.0);
    CHECK(clock.moment(1012000.0, 250000.0) == 1016000.0); // a little back: held
    CHECK(clock.moment(1030000.0, 250000.0) == 1030000.0);
    CHECK(clock.moment(500000.0, 250000.0) == 500000.0); // a clock set anew
    CHECK(clock.moment(9000000.0, 250000.0) == 9000000.0);
    clock.reset();
    CHECK(clock.moment(10.0, 250000.0) == 10.0);
}

TEST_CASE("smoothing: the scene's slots between the steps")
{
    data::PictureTables tables{};
    // A fraction of 0 is the original's.
    scene::SceneSlots plain;
    scene::SceneSlots between;
    for (uint32_t clock = 0; clock < 400; clock += 7)
    {
        plain.set(tables, 0x3E01, clock);
        between.set(tables, 0x3E01, clock, 0);
        CHECK(plain.slots() == between.slots());
    }
    // Half a step on: the turning slots half a step's turn on, the swinging ones half way to the next step's, the
    // blinking one the step's.
    scene::SceneSlots next;
    for (const uint32_t clock : {5u, 47u, 0x30u, 0x5Fu, 1000u})
    {
        plain.set(tables, 0x3E01, clock);
        next.set(tables, 0x3E01, clock + 1);
        between.set(tables, 0x3E01, clock, 0x8000);
        CHECK(static_cast<int16_t>(between.slots()[1] - plain.slots()[1]) == -0x66);
        CHECK(static_cast<int16_t>(between.slots()[2] - plain.slots()[2]) == -0xAB);
        for (const size_t slot : {size_t{3}, size_t{4}})
        {
            const int32_t mid = (plain.slots()[slot] + next.slots()[slot]) / 2;
            CHECK(between.slots()[slot] - mid <= 1);
            CHECK(mid - between.slots()[slot] <= 1);
        }
        CHECK(between.slots()[7] == plain.slots()[7]);
    }
}
