// The modern renderer's smooth motion (render-modern.md "Smooth motion"), without a context, on snapshots the tests
// write: off draws the snapshot as it is; interpolation a step and the steps' lateness behind, between the steps kept,
// exact at the steps' times, the camera composed from its subject's pose (the cockpit's eye and look in the subject's
// axes, the outside view's offset in the world's); prediction ahead of the latest step, a constant motion exactly, its
// correction eased when a step comes with each refresh's jump bounded (by refreshes and by a step's time), an
// object's first step taken at once; an object new, a jump of the clock and a
// snapshot not handed over drawn as they are; the step's length the snapshots' (1/16 s and 1/128 s); the chase
// camera between its places, the tower's from its place looking at the subject.
#include "render/modern/SmoothMotion.h"
#include "scene/FrameSnapshot.h"
#include "unit/Test.h"

#include <cstdint>

namespace modern = reborn::render::modern;
namespace scene = reborn::scene;
namespace sm = reborn::scene::smooth;
using reborn::core::fixed::Vector3i;
using reborn::core::fixed::Vector3s;

namespace
{

constexpr uint16_t kSubject = 7;
constexpr uint16_t kOther = 9;

// The flight's day's ms of a step (rounded up: a frame's time reaches the step).
int64_t stepMs(uint32_t clock, uint16_t perSecond)
{
    return (int64_t{clock} * 1000 + perSecond - 1) / perSecond;
}

// A snapshot at a step: the subject flying along x at `speed` units a step, level (its axes the world's), the other
// object still; the view the outside one, 100 units behind and 20 above the subject.
void atStep(scene::FrameSnapshot& s, uint32_t clock, int32_t speed, uint16_t perSecond = 16, uint32_t picture = 0)
{
    s = scene::FrameSnapshot{};
    s.stepClock = clock;
    s.stepsPerSecond = perSecond;
    s.speed = 1;
    s.step = clock;
    s.picture = picture != 0 ? picture : clock;
    s.timeMs = stepMs(clock, perSecond);
    s.timeSteps = static_cast<int32_t>(clock);
    s.viewDrawn = true;
    s.view = scene::ViewKind::Outside;
    s.objectCount = 2;

    for (size_t i = 0; i < 2; ++i)
    {
        scene::DrawnObject& o = s.objects[i];

        o.id = i == 0 ? kSubject : kOther;
        o.pose.axes = reborn::core::fixed::identityAxes();
        o.pose.position = i == 0 ? Vector3i{static_cast<int32_t>(clock) * speed, 5000, 0} : Vector3i{-400, 6000, 900};
        o.velocity = i == 0 ? Vector3s{static_cast<int16_t>(speed), 0, 0} : Vector3s{0, 0, 0};
        o.drawn = o.pose;
    }

    s.camera.rect.set(0, 0, 640, 480);
    s.camera.corners = scene::cockpitCorners(s.camera.rect, 100, 100);
    s.camera.pose.axes.axis[0] = {0, 0, -0x4000}; // right
    s.camera.pose.axes.axis[1] = {0, -0x4000, 0}; // down
    s.camera.pose.axes.axis[2] = {0x4000, 0, 0};  // ahead
    s.camera.subject = scene::CameraSubject{kSubject, false, Vector3i{-100, 20, 0}, s.camera.pose.axes};
    s.camera.pose.position = Vector3i{s.objects[0].pose.position.x - 100, 5020, 0};
}

// Positions within the loop's clock's whole microseconds (1/128 s steps are not whole ones): a few hundredths of a
// unit.
constexpr double kWithin = 0.02;

bool closeTo(double a, double b, double within = kWithin)
{
    return a - b <= within && b - a <= within;
}

// The square root of a positive value by Newton's steps: Symbian's compiler A has no <cmath>.
double rootOf(double value)
{
    double root = value > 1.0 ? value : 1.0;

    for (int i = 0; i < 100; ++i)
    {
        root = (root + value / root) / 2;
    }

    return root;
}

// The moment's offset after a frame's time that puts the picture's moment `us` after its step's (whole µs).
int64_t since(const scene::FrameSnapshot& s, double us)
{
    const double v = scene::stepTimeUs(s) + us - static_cast<double>(s.timeMs) * 1000.0;

    return static_cast<int64_t>(v < 0.0 ? v - 0.5 : v + 0.5);
}

// Interpolation's delay and prediction's farthest after frames a and b: a step and the steps' lateness (each frame's
// time past its step's moment), the larger.
double reachOf(const scene::FrameSnapshot& a, const scene::FrameSnapshot& b)
{
    const double lateA = static_cast<double>(a.timeMs) * 1000.0 - scene::stepTimeUs(a);
    const double lateB = static_cast<double>(b.timeMs) * 1000.0 - scene::stepTimeUs(b);

    return scene::stepLengthUs(b) + (lateA > lateB ? lateA : lateB);
}

// The smooth motion and two snapshots, large: on the heap (a Symbian thread's stack is small, and B's converter
// refuses more than a megabyte of static data).
struct Fixture
{
    modern::SmoothMotion* motion = new modern::SmoothMotion();
    scene::FrameSnapshot* a = new scene::FrameSnapshot();
    scene::FrameSnapshot* b = new scene::FrameSnapshot();

    Fixture() = default;
    Fixture(const Fixture&) = delete;
    Fixture& operator=(const Fixture&) = delete;

    ~Fixture()
    {
        delete b;
        delete a;
        delete motion;
    }
};

} // namespace

TEST_CASE("smooth motion: off draws the snapshot as it is")
{
    Fixture f;

    atStep(*f.a, 100, 64);
    f.a->objects[0].drawn.position.x += 3; // the original's own prediction (older files) stays in the drawn pose
    f.motion->takeFrame(*f.a);
    f.motion->refresh(*f.a, 20000);
    CHECK_FALSE(f.motion->report().smoothed);
    CHECK(f.motion->object(0).position.x == 6403.0);
    CHECK(f.motion->camera().pose.position.x == f.a->camera.pose.position.x);
    CHECK(f.motion->momentSteps() == 100);
    CHECK(f.motion->report().behindUs() > 0.0);
}

TEST_CASE("smooth motion: interpolation a step and the steps' lateness behind, the camera on its subject")
{
    for (const uint16_t perSecond : {uint16_t{16}, uint16_t{128}})
    {
        Fixture f;

        f.motion->setWay(modern::SmoothWay::Interpolate);

        const double step = 1000000.0 / perSecond;

        atStep(*f.a, 800, 64, perSecond);
        atStep(*f.b, 801, 64, perSecond);
        f.motion->takeFrame(*f.a);
        f.motion->takeFrame(*f.b);

        const double reach = reachOf(*f.a, *f.b);

        // The picture's moment at the latest step's time: the step before drawn exactly.
        f.motion->refresh(*f.b, since(*f.b, 0.0));
        REQUIRE(f.motion->report().smoothed);
        CHECK(closeTo(f.motion->report().reachUs, reach, 1e-6));
        CHECK(closeTo(f.motion->object(0).position.x, 800.0 * 64.0));
        CHECK(closeTo(f.motion->report().behindUs(), step, 1.0));

        // Half way between the steps, the camera with it.
        f.motion->refresh(*f.b, since(*f.b, reach - step / 2));
        CHECK(closeTo(f.motion->object(0).position.x, 800.5 * 64.0));
        CHECK(closeTo(f.motion->cameraPose().position.x, 800.5 * 64.0 - 100.0));
        CHECK(f.motion->cameraPose().position.y == 5020.0);
        CHECK(f.motion->camera().pose.position.x == 800 * 64 + 32 - 100);
        CHECK(f.motion->object(1).position.x == -400.0);
        CHECK(f.motion->momentSteps() == 800);
        CHECK(closeTo(f.motion->momentFraction(), 0x8000, 8.0));

        // A step on (the next step late): the latest step exactly, held.
        f.motion->refresh(*f.b, since(*f.b, reach + step / 2));
        CHECK(closeTo(f.motion->object(0).position.x, 801.0 * 64.0));
    }
}

TEST_CASE("smooth motion: the cockpit's eye and look in the subject's axes")
{
    Fixture f;

    f.motion->setWay(modern::SmoothWay::Interpolate);
    atStep(*f.a, 10, 64);
    atStep(*f.b, 11, 64);

    for (scene::FrameSnapshot* s : {f.a, f.b})
    {
        s->view = scene::ViewKind::Cockpit;

        // The subject turned a quarter about up: its nose along the world's z, its wing along -x.
        s->objects[0].pose.axes.axis[0] = {0, 0, 0x4000};
        s->objects[0].pose.axes.axis[1] = {0, 0x4000, 0};
        s->objects[0].pose.axes.axis[2] = {-0x4000, 0, 0};
        s->objects[0].drawn = s->objects[0].pose;
        s->camera.subject.turnsWithIt = true;
        s->camera.subject.offset = Vector3i{561, 74, 0};

        // The look: right along the wing, down against up, ahead along the nose.
        s->camera.subject.look.axis = {Vector3s{0, 0, 0x4000}, Vector3s{0, -0x4000, 0}, Vector3s{0x4000, 0, 0}};
    }

    f.motion->takeFrame(*f.a);
    f.motion->takeFrame(*f.b);
    f.motion->refresh(*f.b, since(*f.b, reachOf(*f.a, *f.b) - 31250.0));

    const sm::SmoothPose& camera = f.motion->cameraPose();

    CHECK(closeTo(camera.position.x, 10.5 * 64.0, 1e-9));
    CHECK(closeTo(camera.position.y, 5074.0, 1e-9));
    CHECK(closeTo(camera.position.z, 561.0, 1e-9));
    CHECK(closeTo(camera.axes[0].x, -1.0, 1e-12)); // right: the wing
    CHECK(closeTo(camera.axes[1].y, -1.0, 1e-12)); // down
    CHECK(closeTo(camera.axes[2].z, 1.0, 1e-12));  // ahead: the nose
}

TEST_CASE("smooth motion: prediction ahead, its correction eased")
{
    for (const uint16_t perSecond : {uint16_t{16}, uint16_t{128}})
    {
        Fixture f;

        f.motion->setWay(modern::SmoothWay::Predict);

        const double step = 1000000.0 / perSecond;

        atStep(*f.a, 400, 64, perSecond);
        atStep(*f.b, 401, 64, perSecond);
        f.motion->takeFrame(*f.a);
        f.motion->takeFrame(*f.b);
        f.motion->refresh(*f.b, since(*f.b, 0.0));
        CHECK(closeTo(f.motion->object(0).position.x, 401.0 * 64.0));

        // A constant motion predicted exactly, at most a step ahead.
        f.motion->refresh(*f.b, since(*f.b, step / 4));
        CHECK(closeTo(f.motion->object(0).position.x, 401.25 * 64.0));
        CHECK(closeTo(f.motion->report().behindUs(), 0.0, 1e-6));
        f.motion->refresh(*f.b, since(*f.b, 0.75 * step));

        // At most a step and the steps' lateness ahead: held there.
        const double reach = reachOf(*f.a, *f.b);

        f.motion->refresh(*f.b, since(*f.b, 3.0 * step));
        CHECK(closeTo(f.motion->object(0).position.x, (401.0 + reach / step) * 64.0));
        CHECK(closeTo(f.motion->report().behindUs(), 3.0 * step - reach, 1.0));

        // The next step came with the subject slower than predicted: from the pose shown, the correction taken off
        // over the refreshes (the first refresh's share included), each refresh's jump at most the correction's
        // share.
        Fixture g;

        g.motion->setWay(modern::SmoothWay::Predict);
        g.motion->setEaseRefreshes(modern::SmoothMotion::kEaseRefreshes);
        atStep(*g.a, 400, 64, perSecond);
        atStep(*g.b, 401, 64, perSecond);
        g.motion->takeFrame(*g.a);
        g.motion->takeFrame(*g.b);
        g.motion->refresh(*g.b, since(*g.b, 0.9 * step));

        const double shown = g.motion->object(0).position.x;

        CHECK(closeTo(shown, 401.9 * 64.0));
        atStep(*g.a, 402, 64, perSecond);
        g.a->objects[0].pose.position.x = 401 * 64 + 40; // it moved 40, not 64
        g.a->objects[0].velocity.x = 40;
        g.a->objects[0].drawn = g.a->objects[0].pose;
        g.motion->takeFrame(*g.a);

        // The correction's size: the pose shown against the new prediction at the same moment.
        const double predictedThen = 401.0 * 64.0 + 40.0 + 40.0 * -0.1;
        const double correction = shown - predictedThen;
        double last = shown;

        for (int r = 0; r < 8; ++r)
        {
            const double us = 0.95 * step + r * step / 40.0;

            g.motion->refresh(*g.a, since(*g.a, us - step));

            const double x = g.motion->object(0).position.x;

            if (r == 0)
            {
                CHECK(g.motion->report().newStep);
                CHECK(g.motion->report().corrected == 1);
                CHECK(closeTo(g.motion->report().subjectJumpUnits, correction));
            }

            const double motion = 40.0 / 40.0; // the new speed over a 40th of a step

            CHECK(x - last <= motion + correction / modern::SmoothMotion::kEaseRefreshes + kWithin);
            CHECK(last - x <= correction / modern::SmoothMotion::kEaseRefreshes + kWithin);
            last = x;
        }

        // Eased away: the new prediction.
        CHECK(closeTo(last, 401.0 * 64.0 + 40.0 + 40.0 * (0.95 + 7.0 / 40.0 - 1.0)));
    }
}

TEST_CASE("smooth motion: prediction's correction eased over a step's time; an object's first step at once")
{
    for (const uint16_t perSecond : {uint16_t{16}, uint16_t{128}})
    {
        const double step = 1000000.0 / perSecond;
        Fixture g;

        g.motion->setWay(modern::SmoothWay::Predict); // the default easing: a step's length of the picture's moment
        atStep(*g.a, 400, 64, perSecond);
        atStep(*g.b, 401, 64, perSecond);
        g.motion->takeFrame(*g.a);
        g.motion->takeFrame(*g.b);
        g.motion->refresh(*g.b, since(*g.b, 0.9 * step));

        const double shown = g.motion->object(0).position.x;

        atStep(*g.a, 402, 64, perSecond);
        g.a->objects[0].pose.position.x = 401 * 64 + 40;
        g.a->objects[0].velocity.x = 40;
        g.a->objects[0].drawn = g.a->objects[0].pose;
        g.motion->takeFrame(*g.a);

        const double correction = shown - (401.0 * 64.0 + 40.0 + 40.0 * -0.1);
        double last = shown;

        // Refreshes a 40th of a step apart from 401.95: the share falls by a 40th each, none from a step after the
        // pose shown (401.9).
        for (int r = 0; r <= 40; ++r)
        {
            const double us = 0.95 * step + r * step / 40.0;

            g.motion->refresh(*g.a, since(*g.a, us - step));

            const double x = g.motion->object(0).position.x;
            const double moment = 401.95 + r / 40.0;
            const double share = moment >= 402.9 ? 0.0 : 1.0 - (moment - 401.9);
            const double predicted = moment < 402.0 ? 0.0 : moment - 402.0; // never before the latest step

            CHECK(closeTo(x, 401.0 * 64.0 + 40.0 + 40.0 * predicted + share * correction, 0.05));
            CHECK(last - x <= correction / 40.0 + 0.05);
            last = x;
        }

        // An object's first step after it came: the pose shown by one step's speed is not corrected (the new step at
        // once).
        Fixture h;

        h.motion->setWay(modern::SmoothWay::Predict);
        atStep(*h.a, 400, 64, perSecond);
        h.a->objects[0].velocity.x = 0; // just placed: no speed yet
        h.motion->takeFrame(*h.a);
        h.motion->refresh(*h.a, since(*h.a, 0.9 * step));
        CHECK(closeTo(h.motion->object(0).position.x, 400.0 * 64.0));
        atStep(*h.b, 401, 64, perSecond);
        h.motion->takeFrame(*h.b);
        h.motion->refresh(*h.b, since(*h.b, -0.05 * step));
        CHECK(h.motion->report().newStep);
        CHECK(h.motion->report().corrected == 0);
        CHECK(closeTo(h.motion->object(0).position.x, 401.0 * 64.0));
    }
}

TEST_CASE("smooth motion: the latest at once for a new object, a jump of the clock, a snapshot not handed over")
{
    Fixture f;

    f.motion->setWay(modern::SmoothWay::Interpolate);
    atStep(*f.a, 50, 64);
    atStep(*f.b, 51, 64);
    f.b->objects[1].id = 33; // new
    f.motion->takeFrame(*f.a);
    f.motion->takeFrame(*f.b);
    f.motion->refresh(*f.b, since(*f.b, reachOf(*f.a, *f.b) - 31250.0));
    CHECK(closeTo(f.motion->object(0).position.x, 50.5 * 64.0));
    CHECK(f.motion->object(1).position.x == -400.0);

    // The clock jumped (an empty world's jump to its next event): the latest drawn at once.
    atStep(*f.a, 5000, 64);
    f.motion->takeFrame(*f.a);
    f.motion->refresh(*f.a, since(*f.a, 31250.0));
    CHECK(f.motion->report().smoothed);
    CHECK(f.motion->object(0).position.x == 5000.0 * 64.0);

    // A snapshot the window did not hand over (a capture): drawn as it is.
    atStep(*f.b, 5001, 64, 16, 77777);
    f.motion->refresh(*f.b, 0);
    CHECK_FALSE(f.motion->report().smoothed);
    CHECK(f.motion->object(0).position.x == 5001.0 * 64.0);
}

TEST_CASE("smooth motion: frames paced as the original's, refreshes at 144 Hz: no hold, no jump")
{
    // Frames every 31 ms of the flight's time (a step in about every second, or four of 1/128 s each), or moved onto
    // the steps' moments (the window's pacing by the steps: a frame at each step's first ms and one 31 ms after it),
    // refreshes at 144 Hz between them, a constant motion: every refresh moves the subject by the same distance;
    // interpolation behind by a step and the frames' spacing, or by a step (and the ms's rounding) when aligned.
    for (const bool aligned : {false, true})
    {
        for (const uint16_t perSecond : {uint16_t{16}, uint16_t{128}})
        {
            for (const modern::SmoothWay way : {modern::SmoothWay::Interpolate, modern::SmoothWay::Predict})
            {
                if (aligned && perSecond != 16)
                {
                    continue;
                }

                Fixture f;

                f.motion->setWay(way);

                const double stepUs = 1000000.0 / perSecond;
                const int64_t startMs = 50000;
                int64_t frameMs = startMs;
                int64_t nextFrameMs = startMs;
                uint32_t picture = 1;
                double lastX = 0.0;
                uint32_t checked = 0;

                for (int r = 0; r < 600; ++r)
                {
                    const double wallUs = static_cast<double>(startMs) * 1000.0 + r * 1000000.0 / 144.0;

                    while (static_cast<double>(nextFrameMs) * 1000.0 <= wallUs)
                    {
                        frameMs = nextFrameMs;

                        const uint32_t clock = static_cast<uint32_t>(frameMs * perSecond / 1000);

                        atStep(*f.a, clock, 64, perSecond, picture++);
                        f.a->timeMs = frameMs;
                        f.motion->takeFrame(*f.a);
                        nextFrameMs = aligned && frameMs == stepMs(clock, perSecond) ? frameMs + 31
                                      : aligned                                      ? stepMs(clock + 1, perSecond)
                                                                                     : nextFrameMs + 31;
                    }

                    f.motion->refresh(*f.a, static_cast<int64_t>(wallUs - static_cast<double>(frameMs) * 1000.0));
                    REQUIRE(f.motion->report().smoothed);

                    const double x = f.motion->object(0).position.x;

                    if (r > 60)
                    {
                        // 64 units a step over a 144th of a second; the moment's whole microseconds aside.
                        CHECK(closeTo(x - lastX, 64.0 * (1000000.0 / 144.0) / stepUs, 64.0 * 2.0 / stepUs));

                        if (way == modern::SmoothWay::Interpolate)
                        {
                            const double behind = f.motion->report().behindUs();

                            CHECK(behind <= stepUs + (aligned ? 1000.0 : 31000.0) + 1.0);
                            CHECK(behind >= stepUs - 1.0);
                        }

                        ++checked;
                    }

                    lastX = x;
                }

                CHECK(checked > 500);
            }
        }
    }
}

TEST_CASE("smooth motion: the outside view turned to the mouse's look shown, none the placed camera")
{
    Fixture f;

    atStep(*f.a, 100, 64);

    // Placed as the views place it: 102 units from the subject, from behind it (a half turn) and about 11 degrees
    // above, with no look.
    scene::OutsidePlacement& placed = f.a->camera.outside;

    placed.placed = true;
    placed.heading = 0x2000;
    placed.pitch = 514;
    placed.distance = 102;
    placed.baseDistance = 102;
    placed.nearest = 16;
    placed.farthest = 96000;
    placed.floor = -1000000;
    f.motion->takeFrame(*f.a);

    for (const modern::SmoothWay way : {modern::SmoothWay::Off, modern::SmoothWay::Interpolate})
    {
        f.motion->setWay(way);
        f.motion->setOutsideLook(scene::OutsideLook{});
        f.motion->refresh(*f.a, 20000);

        const bool made = f.motion->cameraMade();

        CHECK((made == (way == modern::SmoothWay::Interpolate)));

        if (way == modern::SmoothWay::Off)
        {
            CHECK(f.motion->camera().pose.position.x == f.a->camera.pose.position.x);
            CHECK(f.motion->camera().pose.position.y == f.a->camera.pose.position.y);
        }

        // Half a turn round: in front of the subject, looking back at it.
        scene::OutsideLook look;

        look.heading = 8192.0;
        f.motion->setOutsideLook(look);
        f.motion->refresh(*f.a, 20000);
        CHECK(f.motion->cameraMade());

        const sm::SmoothPose& camera = f.motion->cameraPose();
        const double subjectX = f.motion->object(0).position.x;

        CHECK(closeTo(camera.position.x - subjectX, 100.0, 1.0));
        CHECK(closeTo(camera.position.y, 5020.0, 1.0));
        CHECK(closeTo(camera.position.z, 0.0, 1.0));
        CHECK(camera.axes[2].x < -0.95);
        CHECK(f.motion->camera().pose.axes.axis[2].x < -0x3C00);

        // The numpad's steps followed: the camera still half a turn round and twice as far, its shift in the subject's
        // axes (here the world's or turned with it: the length counts).
        scene::OutsideLag lag;

        lag.heading = 8192.0;
        lag.distance = 2.0;
        f.motion->setOutsideLook(scene::OutsideLook{}, lag);
        f.motion->refresh(*f.a, 20000);
        CHECK(f.motion->cameraMade());
        CHECK(closeTo(f.motion->cameraPose().position.x - subjectX, 200.0, 2.0));

        const sm::Vec3d unshifted = f.motion->cameraPose().position;

        lag.shift = sm::Vec3d{0.0, 30.0, 0.0};
        f.motion->setOutsideLook(scene::OutsideLook{}, lag);
        f.motion->refresh(*f.a, 20000);

        const sm::Vec3d shift = f.motion->cameraPose().position - unshifted;

        CHECK(closeTo(sm::length(shift), 30.0, 0.1));
        CHECK(closeTo(sm::dot(shift, f.motion->object(0).axes[1]), 30.0, 0.1));
    }

    // The cockpit's view is never turned.
    f.a->view = scene::ViewKind::Cockpit;
    f.motion->setWay(modern::SmoothWay::Off);
    f.motion->refresh(*f.a, 20000);
    CHECK_FALSE(f.motion->cameraMade());
}

TEST_CASE("smooth motion: the outside view turned at every refresh round an object that left the world")
{
    // The player's aircraft crashed and its smoke gone: the views still look at the place, the object's number 0 and
    // the world's list without it (empty at last). The look shown moves on between two frames of the simulation.
    for (const modern::SmoothWay way :
         {modern::SmoothWay::Off, modern::SmoothWay::Interpolate, modern::SmoothWay::Predict})
    {
        for (const size_t left : {size_t{0}, size_t{1}})
        {
            CAPTURE(left);

            Fixture f;

            for (scene::FrameSnapshot* s : {f.a, f.b})
            {
                atStep(*s, s == f.a ? 100 : 101, 0);
                s->objects[0] = s->objects[1];
                s->objectCount = left;
                s->camera.subject.id = 0;

                scene::OutsidePlacement& placed = s->camera.outside;

                placed.placed = true;
                placed.heading = 0x2000;
                placed.pitch = 514;
                placed.distance = 102;
                placed.baseDistance = 102;
                placed.nearest = 16;
                placed.farthest = 96000;
                placed.floor = -1000000;
                f.motion->takeFrame(*s);
            }

            f.motion->setWay(way);
            f.motion->setOutsideLook(scene::OutsideLook{});
            f.motion->refresh(*f.b, 0);

            // No look: the camera as placed.
            CHECK(f.motion->camera().pose.position.x == f.b->camera.pose.position.x);
            CHECK(f.motion->camera().pose.position.y == f.b->camera.pose.position.y);
            CHECK(f.motion->camera().pose.position.z == f.b->camera.pose.position.z);

            sm::Vec3d before = f.motion->cameraPose().position;

            for (int refresh = 1; refresh <= 8; ++refresh)
            {
                CAPTURE(refresh);

                scene::OutsideLook look;

                look.heading = 1024.0 * refresh; // an eighth of the half turn a refresh
                f.motion->setOutsideLook(look);
                f.motion->refresh(*f.b, 5000 * refresh);
                CHECK(f.motion->cameraMade());

                const sm::Vec3d now = f.motion->cameraPose().position;

                CHECK(closeTo(sm::length(now - before), 39.0, 1.0));
                CHECK(closeTo(sm::length(now - sm::Vec3d{0.0, 5000.0, 0.0}), 102.0, 1.0));
                before = now;
            }

            // Half a turn round: on the other side of the place, looking back at it.
            CHECK(closeTo(before.x, 100.0, 1.0));
            CHECK(closeTo(before.y, 5020.0, 1.0));
            CHECK(f.motion->cameraPose().axes[2].x < -0.95);

            // Twice as near by the wheel, and the numpad's steps followed.
            scene::OutsideLook look;

            look.zoom = 0.5;

            scene::OutsideLag lag;

            lag.heading = 8192.0;
            f.motion->setOutsideLook(look, lag);
            f.motion->refresh(*f.b, 45000);
            CHECK(closeTo(f.motion->cameraPose().position.x, 50.0, 1.0));
        }
    }
}

TEST_CASE("smooth motion: a lagging camera moves between its places of the two steps")
{
    Fixture f;

    f.motion->setWay(modern::SmoothWay::Interpolate);
    atStep(*f.a, 800, 64);
    atStep(*f.b, 801, 64);

    // The chase camera a step later nearer to its place: 40 units closer, 20 lower.
    f.a->camera.subject.lags = f.b->camera.subject.lags = true;
    f.a->camera.subject.offset = Vector3i{-200, 60, 0};
    f.b->camera.subject.offset = Vector3i{-160, 40, 0};

    for (scene::FrameSnapshot* s : {f.a, f.b})
    {
        s->camera.subject.look.axis[0] = {0, 0, 0x4000}; // (its right, as the game's cameras turn)
    }

    f.motion->takeFrame(*f.a);
    f.motion->takeFrame(*f.b);

    const double reach = reachOf(*f.a, *f.b);

    f.motion->refresh(*f.b, since(*f.b, reach - scene::stepLengthUs(*f.b) / 2));
    REQUIRE(f.motion->report().smoothed);
    CHECK(closeTo(f.motion->object(0).position.x, 800.5 * 64.0));
    CHECK(closeTo(f.motion->cameraPose().position.x, 800.5 * 64.0 - 180.0));
    CHECK(closeTo(f.motion->cameraPose().position.y, 5000.0 + 50.0));

    // At the latest step: its place exactly.
    f.motion->refresh(*f.b, since(*f.b, reach));
    CHECK(closeTo(f.motion->cameraPose().position.x, 801.0 * 64.0 - 160.0));
}

TEST_CASE(
    "smooth motion: the tower's camera at its place looks at the subject between the steps, the classic's at a step")
{
    Fixture f;

    f.motion->setWay(modern::SmoothWay::Interpolate);
    atStep(*f.a, 800, 64);
    atStep(*f.b, 801, 64);

    const Vector3i place{50000, 300, 4000};

    for (scene::FrameSnapshot* s : {f.a, f.b})
    {
        // The tower's camera as the views place it (TowerView.cpp): from its place along the way to the subject.
        s->view = scene::ViewKind::Tower;

        const Vector3i to = s->objects[0].drawn.position;
        Vector3s direction{};

        reborn::core::fixed::scaleTo14(reborn::core::fixed::sub(to, place), direction);
        s->camera.pose.axes = reborn::core::fixed::lookAlong(direction, Vector3s{0, -0x4000, 0}, 0xFF, Vector3s{});
        s->camera.pose.position = place;
        s->camera.subject.offset = reborn::core::fixed::sub(place, to);
        s->camera.subject.look = s->camera.pose.axes;
        s->camera.subject.watches = true;
        s->camera.subject.place = place;
    }

    f.motion->takeFrame(*f.a);
    f.motion->takeFrame(*f.b);

    const double reach = reachOf(*f.a, *f.b);

    // Half a step before the latest: the eye at the place, looking at the subject's smoothed position.
    f.motion->refresh(*f.b, since(*f.b, reach - scene::stepLengthUs(*f.b) / 2));
    REQUIRE(f.motion->report().smoothed);

    const scene::smooth::SmoothPose half = f.motion->cameraPose();

    CHECK(closeTo(f.motion->object(0).position.x, 800.5 * 64.0));
    CHECK(closeTo(half.position.x, 50000.0));
    CHECK(closeTo(half.position.y, 300.0));
    CHECK(closeTo(half.position.z, 4000.0));

    const double ax = 800.5 * 64.0 - 50000.0;
    const double ay = 5000.0 - 300.0;
    const double az = 0.0 - 4000.0;
    const double length = rootOf(ax * ax + ay * ay + az * az);

    CHECK(closeTo(half.axes[2].x, ax / length, 1e-5));
    CHECK(closeTo(half.axes[2].y, ay / length, 1e-5));
    CHECK(closeTo(half.axes[2].z, az / length, 1e-5));

    // At the latest step: the classic camera, its axes within the 1.14 axes' rounding.
    f.motion->refresh(*f.b, since(*f.b, reach));

    const scene::smooth::SmoothPose at = f.motion->cameraPose();

    CHECK(closeTo(at.position.x, 50000.0));

    for (size_t k = 0; k < 3; ++k)
    {
        const Vector3s& classic = f.b->camera.pose.axes.axis[k];

        CHECK(closeTo(at.axes[k].x, classic.x / 16384.0, 0.002));
        CHECK(closeTo(at.axes[k].y, classic.y / 16384.0, 0.002));
        CHECK(closeTo(at.axes[k].z, classic.z / 16384.0, 0.002));
    }

    // With the zoom's halvings the eye goes along the way: one halving, half way to the subject.
    Fixture g;

    g.motion->setWay(modern::SmoothWay::Interpolate);
    *g.a = *f.a;
    *g.b = *f.b;

    for (scene::FrameSnapshot* s : {g.a, g.b})
    {
        s->camera.subject.nearer = 1;
    }

    g.motion->takeFrame(*g.a);
    g.motion->takeFrame(*g.b);
    g.motion->refresh(*g.b, since(*g.b, reach - scene::stepLengthUs(*g.b) / 2));
    CHECK(closeTo(g.motion->cameraPose().position.x, (50000.0 + 800.5 * 64.0) / 2.0));
    CHECK(closeTo(g.motion->cameraPose().position.y, (300.0 + 5000.0) / 2.0));
}
