// The touch controls (scene's TouchControls, .claude/docs/touch.md) by fingers the tests put down, every platform: the
// layout on tablets and phones (inside the window and its safe edges, nothing over anything, a finger's size), the
// stick in its fixed place, the throttle and its stop, the axes as the simulation's joystick reads them,
// the buttons' keys, the lists, the ejection held, the head turned and brought forward, another device in use, the
// keys kept until a step saw them, the lettering and the shapes drawn.
#include "core/FixedMath.h"
#include "data/JoystickCalibration.h"
#include "scene/Notice.h"
#include "scene/TouchControls.h"
#include "scene/TouchLettering.h"
#include "sim/Keys.h"

#include "unit/Test.h"

#include <algorithm>
#include <array>
#include <cstdint>

using namespace reborn;
using scene::TouchAction;
using scene::TouchArea;
using scene::TouchBox;
using scene::TouchControl;
using scene::TouchControls;
using scene::TouchFlight;
using scene::TouchKeys;
using Kind = scene::TouchAction::Kind;

namespace
{

constexpr TouchArea kIpad{2360.0, 1640.0, 2.0, 0.0, 0.0, 0.0, 40.0};       // 1180 x 820 points
constexpr TouchArea kIpadPro{2752.0, 2064.0, 2.0, 0.0, 0.0, 0.0, 40.0};    // 1376 x 1032
constexpr TouchArea kIpadMini{2266.0, 1488.0, 2.0, 0.0, 0.0, 0.0, 40.0};   // 1133 x 744
constexpr TouchArea kIphone{2556.0, 1179.0, 3.0, 177.0, 0.0, 177.0, 63.0}; // 852 x 393
constexpr TouchArea kIphoneSmall{1334.0, 750.0, 2.0, 0.0, 0.0, 0.0, 0.0};  // 667 x 375
constexpr TouchArea kWindow{1280.0, 720.0, 1.0, 0.0, 0.0, 0.0, 0.0};
constexpr TouchArea kPocket{640.0, 360.0, 1.0, 0.0, 0.0, 0.0, 0.0, true}; // the Symbian phones' screen
// Android's, with the edges its gestures keep (read in the emulator, Android 15): tablets of 16:10 and 4:3, one of
// eight inches just over a phone's height, the same with a camera's hole at the top, phones of 20:9 with it at the
// left.
constexpr TouchArea kTabletWide{2560.0, 1600.0, 2.0, 60.0, 0.0, 60.0, 64.0};     // 1280 x 800
constexpr TouchArea kTabletSquare{2048.0, 1536.0, 2.0, 60.0, 0.0, 60.0, 64.0};   // 1024 x 768
constexpr TouchArea kTabletSmall{1340.0, 800.0, 1.33125, 39.0, 0.0, 39.0, 43.0}; // 1007 x 601
constexpr TouchArea kTabletHole{1340.0, 800.0, 1.33125, 39.0, 92.0, 39.0, 43.0};
constexpr TouchArea kPixel7{2400.0, 1080.0, 2.625, 136.0, 0.0, 78.0, 84.0};   // 914 x 411
constexpr TouchArea kPhoneNarrow{1600.0, 720.0, 2.0, 104.0, 0.0, 60.0, 64.0}; // 800 x 360
constexpr TouchArea kAreas[] = {kIpad,       kIpadPro, kIpadMini,   kIphone,       kIphoneSmall,
                                kWindow,     kPocket,  kTabletWide, kTabletSquare, kTabletSmall,
                                kTabletHole, kPixel7,  kPhoneNarrow};

constexpr double kRounding = 1e-6; // a place counted in units and back, in pixels

double absolute(double v)
{
    return v < 0.0 ? -v : v;
}

struct Fixture
{
    TouchControls controls;
    std::array<TouchAction, TouchControls::kActions> actions{};
    size_t count = 0;

    explicit Fixture(const TouchArea& area = kIpad)
    {
        controls.setArea(area);
        controls.setFlight(TouchFlight{});
    }

    void take()
    {
        count = controls.take(actions);
    }

    bool only(Kind kind, uint16_t place)
    {
        take();
        return count == 1 && actions[0] == TouchAction{kind, place};
    }

    bool none()
    {
        take();
        return count == 0;
    }

    bool press(TouchControl control, uint64_t finger = 1)
    {
        double x = 0.0;
        double y = 0.0;

        return controls.middle(control, x, y) && controls.down(finger, x, y);
    }

    bool tap(TouchControl control)
    {
        return press(control) && controls.up(1);
    }

    double unit() const
    {
        return controls.layout().unit();
    }

    // A tap on the HUD with the pilot looking ahead: the master modes' choice over it.
    bool openModes()
    {
        TouchFlight flight;

        flight.hudAhead = true;
        controls.setFlight(flight);

        return tap(TouchControl::Head);
    }
};

bool over(const TouchBox& a, const TouchBox& b)
{
    return absolute(a.x - b.x) < a.halfWide + b.halfWide && absolute(a.y - b.y) < a.halfHigh + b.halfHigh;
}

} // namespace

TEST_CASE("touch layout: tablets and phones, everything inside, nothing over anything")
{
    for (const TouchArea& area : kAreas)
    {
        CAPTURE(area.width);

        Fixture f(area);
        const double points = area.height / area.scale;

        CHECK(f.controls.layout().phone() == (points < 600.0));

        // As the flight begins, then with each list open.
        for (int32_t list = 0; list < 4; ++list)
        {
            CAPTURE(list);

            if (list == 1)
            {
                CHECK(f.tap(TouchControl::Menu));
            }
            else if (list == 2)
            {
                CHECK(f.tap(TouchControl::Menu));
                CHECK(f.press(TouchControl::View));
                f.controls.advance(500000.0);
                CHECK(f.controls.up(1));
                CHECK(f.controls.shown(TouchControl::ViewMap));
            }
            else if (list == 3)
            {
                f.controls.clear(); // the views' list closed
                CHECK(f.openModes());
                CHECK(f.controls.shown(TouchControl::Helmet));
                CHECK(f.controls.box(TouchControl::Helmet).y > area.height * 0.3);
            }

            const auto ofList = [&](TouchControl c)
            {
                const auto between = [c](TouchControl a, TouchControl b) { return c >= a && c <= b; };

                return between(TouchControl::EndFlight, TouchControl::ViewClock) ||
                       (list == 3 && between(TouchControl::Navigation, TouchControl::Helmet)) ||
                       (f.controls.layout().phone() && between(f.controls.layout().firstInMenu(), TouchControl::Eos));
            };

            for (size_t i = 1; i < scene::kTouchControls; ++i)
            {
                const TouchControl control = static_cast<TouchControl>(i);

                if (!f.controls.shown(control))
                {
                    continue;
                }

                CAPTURE(i);

                const TouchBox& box = f.controls.box(control);

                CHECK(box.x - box.halfWide >= area.left - kRounding);
                CHECK(box.x + box.halfWide <= area.width - area.right + kRounding);
                CHECK(box.y - box.halfHigh >= area.top);
                CHECK(box.y + box.halfHigh <= area.height - area.bottom * 0.4);
                CHECK(box.corner <= box.halfWide + 1e-9);
                CHECK(box.corner <= box.halfHigh + 1e-9);

                // A finger's size: 28 points at the least either way.
                CHECK(box.halfHigh * 2.0 / area.scale >= 27.0);

                for (size_t j = i + 1; j < scene::kTouchControls; ++j)
                {
                    const TouchControl other = static_cast<TouchControl>(j);

                    if (f.controls.shown(other) && ofList(other) == ofList(control))
                    {
                        CAPTURE(j);
                        CHECK_FALSE(over(box, f.controls.box(other)));
                    }
                }
            }
        }
    }
}

TEST_CASE("notice: over no control and not over the HUD, within the window, to be read")
{
    for (const TouchArea& area : kAreas)
    {
        CAPTURE(area.width);
        CAPTURE(area.height);

        for (const char* const words : {"Waiting for a player", "WWWWWWWWWW joined", "I left"})
        {
            CAPTURE(words);

            Fixture f(area);
            const scene::TouchLayout& layout = f.controls.layout();

            if (!area.pocket) // no network game there
            {
                const TouchBox box = scene::noticeBox(words, area, &layout);

                REQUIRE(box.made());
                CHECK(box.x - box.halfWide >= area.left - kRounding);
                CHECK(box.y - box.halfHigh >= area.top);

                for (size_t i = 1; i < scene::kTouchControls; ++i)
                {
                    const TouchControl control = static_cast<TouchControl>(i);

                    if (f.controls.shown(control))
                    {
                        CAPTURE(i);
                        CHECK_FALSE(over(box, f.controls.box(control)));
                    }
                }

                CHECK_FALSE(layout.onHud(box.x + box.halfWide, box.y + box.halfHigh));

                std::array<scene::TouchShape, 200> shapes{};
                const size_t count = scene::noticeShapes(words, true, area, &layout, shapes);

                REQUIRE(count > 1);
                REQUIRE(count < shapes.size());

                double highest = area.height;
                double lowest = 0.0;

                for (size_t i = 1; i < count; ++i)
                {
                    const scene::TouchShape& s = shapes[i];
                    const double wide = absolute(static_cast<double>(s.alongX)) * static_cast<double>(s.halfLong);
                    const double high = absolute(static_cast<double>(s.alongY)) * static_cast<double>(s.halfLong);

                    CHECK(static_cast<double>(s.x) - wide > box.x - box.halfWide);
                    CHECK(static_cast<double>(s.x) + wide < box.x + box.halfWide);
                    highest = std::min(highest, static_cast<double>(s.y) - high);
                    lowest = std::max(lowest, static_cast<double>(s.y) + high);
                }

                CHECK(highest > box.y - box.halfHigh);
                CHECK(lowest < box.y + box.halfHigh);

                // The capitals of 7 points at the least: the letters of a text of 10.
#if !defined(REBORN_TEST_MINIMAL)
                MESSAGE((area.width / area.scale), " x ", (area.height / area.scale), ", ", words, ": ",
                        ((lowest - highest) / area.scale), " points high");
#endif

                CHECK((lowest - highest) / area.scale >= 7.0);
            }

            // Without the controls: the left upper corner, under the radio's boxes (19 rows of the 480).
            const TouchBox alone = scene::noticeBox(words, area, nullptr);

            REQUIRE(alone.made());
            CHECK(alone.x - alone.halfWide >= area.left);
            CHECK(alone.y - alone.halfHigh >= area.top);

            const double picture = std::min(area.width / 640.0, area.height / 480.0);

            CHECK(alone.y - alone.halfHigh > (area.height - 480.0 * picture) / 2.0 + 19.0 * picture);
            CHECK(alone.y + alone.halfHigh < area.height * 0.25);
            CHECK(alone.x + alone.halfWide < area.width * 0.5);
        }
    }

    CHECK_FALSE(scene::noticeBox("", kIpad, nullptr).made());

    std::array<scene::TouchShape, 4> none{};

    CHECK(scene::noticeShapes("", false, kIpad, nullptr, none) == 0);
}

TEST_CASE("touch layout: the right hand has the stick alone, all a turn needs is the left one's")
{
    for (const TouchArea& area : kAreas)
    {
        CAPTURE(area.width);

        Fixture f(area);

        for (const TouchControl control :
             {TouchControl::Throttle, TouchControl::Rudder, TouchControl::Fire, TouchControl::Gun, TouchControl::Weapon,
              TouchControl::Lock, TouchControl::Target, TouchControl::Decoys, TouchControl::Gear, TouchControl::Flaps,
              TouchControl::AirBrake})
        {
            if (area.pocket && control >= f.controls.layout().firstInMenu())
            {
                continue; // in its menu
            }

            CAPTURE(static_cast<int32_t>(control));
            REQUIRE(f.controls.shown(control));

            const TouchBox& box = f.controls.box(control);

            CHECK(box.x + box.halfWide < area.width * 0.45);
            CHECK_FALSE(f.controls.layout().onStick(box.x, box.y));
        }

        // The stick held: each of them still by another finger.
        REQUIRE(f.press(TouchControl::Stick, 5));
        CHECK(f.tap(TouchControl::Decoys));
        CHECK(f.only(Kind::Tap, sim::kKeyQ));
        CHECK(f.tap(TouchControl::Gear));
        CHECK(f.only(Kind::Tap, sim::kKeyG));
        CHECK(f.controls.held(TouchControl::Stick));
    }
}

TEST_CASE("touch HUD: a tap on it opens the master modes over it, a tap on one chooses it")
{
    for (const TouchArea& area : kAreas)
    {
        CAPTURE(area.width);

        Fixture f(area);

        // Not looking ahead: the tap is the head's, the first of two.
        CHECK(f.tap(TouchControl::Head));
        CHECK(f.controls.shown(TouchControl::Helmet) == !f.controls.layout().phone());

        const TouchBox before = f.controls.box(TouchControl::Helmet);

        REQUIRE(f.openModes());
        CHECK(f.none());

        const TouchBox ground = f.controls.box(TouchControl::Ground);

        CHECK(ground.y > before.y);

        const TouchBox& bore = f.controls.box(TouchControl::Boresight);

        CHECK(f.controls.layout().onHud(bore.x, bore.y));

        // Large enough to be hit without a look.
        CHECK(ground.halfWide * 2.0 / area.scale >= 86.0);
        CHECK(ground.halfHigh * 2.0 / area.scale >= 38.0);
        CHECK(f.tap(TouchControl::Ground));
        CHECK(f.only(Kind::Tap, static_cast<uint16_t>(sim::kKey1 + 3)));
        CHECK(f.controls.box(TouchControl::Helmet).y == before.y);

        // Opened and given up by a touch beside it: nothing chosen.
        REQUIRE(f.openModes());
        CHECK(f.controls.down(1, area.width / 2.0, area.height * 0.7));
        CHECK(f.controls.up(1));
        CHECK(f.none());
        CHECK(f.controls.box(TouchControl::Helmet).y == before.y);

        // A drag over the HUD is the head's.
        double x = 0.0;
        double y = 0.0;

        REQUIRE(f.controls.middle(TouchControl::Head, x, y));
        REQUIRE(f.controls.down(1, x, y));
        CHECK(f.controls.move(1, x + 75.0 * f.unit(), y));
        CHECK(f.controls.up(1));
        CHECK(f.only(Kind::Tap, sim::kKeyNum4));
        CHECK(f.controls.box(TouchControl::Helmet).y == before.y);
    }
}

TEST_CASE("touch stick: it stands in its place, a finger's way from its middle is the deflection")
{
    for (const TouchArea& area : kAreas)
    {
        CAPTURE(area.width);

        Fixture f(area);
        const TouchBox ring = f.controls.box(TouchControl::Stick);
        const double way = f.controls.layout().stickWay(); // to the whole deflection

        // To the ring itself; on the small phone, whose ring lies at the screen's edge, less.
        CHECK(way == (area.pocket ? 0.68 * ring.halfWide : ring.halfWide));
        CHECK(f.controls.stick().reading().x == 8192);
        CHECK(f.controls.stick().reading().y == 8192);
        REQUIRE(f.press(TouchControl::Stick, 7));
        CHECK(f.controls.held(TouchControl::Stick));
        CHECK(f.controls.stick().reading().x == 8192);
        CHECK(f.controls.move(7, ring.x + 0.5 * way, ring.y));
        CHECK(f.controls.stick().x() > 0.4);
        CHECK(f.controls.stick().x() < 0.55);
        CHECK(f.controls.stick().y() == 0.0);

        // Back (down) the nose goes up: the reading grows; the whole deflection and no more; both at once.
        CHECK(f.controls.move(7, ring.x - 3.0 * way, ring.y + 3.0 * way));
        CHECK(f.controls.stick().reading().x == 0);
        CHECK(f.controls.stick().reading().y == 16383);

        // Within the quiet part nothing.
        CHECK(f.controls.move(7, ring.x + 0.03 * way, ring.y - 0.03 * way));
        CHECK(f.controls.stick().reading().x == 8192);
        CHECK(f.controls.move(7, ring.x, ring.y - 2.0 * way));
        CHECK(f.controls.stick().y() == -1.0);
        CHECK(f.controls.up(7));
        CHECK(f.controls.stick().reading().y == 8192);
        CHECK_FALSE(f.controls.held(TouchControl::Stick));

        // Put beside its middle, the ring does not come to the finger: the knob goes to it at once.
        REQUIRE(f.controls.down(7, ring.x + 0.5 * way, ring.y));
        CHECK(f.controls.stick().x() > 0.4);
        CHECK(f.controls.stick().x() < 0.55);
        CHECK(f.controls.box(TouchControl::Stick).x == ring.x);
        CHECK(f.controls.up(7));
        CHECK(f.controls.stick().x() == 0.0);
        CHECK(f.none());
    }
}

TEST_CASE("touch stick: the knob goes with the finger, its middle to the ring and never over it")
{
    static std::array<scene::TouchShape, TouchControls::kMostShapes> shapes;

    for (const TouchArea& area : kAreas)
    {
        CAPTURE(area.width);

        Fixture f(area);
        const TouchBox ring = f.controls.box(TouchControl::Stick);
        const double way = f.controls.layout().stickWay();

        REQUIRE(f.press(TouchControl::Stick, 7));

        // The knob's middle from the ring's, in ways: the one circle of its size there.
        double x = 0.0;
        double y = 0.0;

        const auto knob = [&]()
        {
            size_t found = 0;

            for (size_t i = 0; i < f.controls.shapes(shapes); ++i)
            {
                const scene::TouchShape& s = shapes[i];
                const double across = static_cast<double>(s.x) - ring.x;
                const double down = static_cast<double>(s.y) - ring.y;

                if (absolute(static_cast<double>(s.halfLong) - 0.32 * ring.halfWide) < 0.01 &&
                    absolute(static_cast<double>(s.corner) - 0.32 * ring.halfWide) < 0.01 &&
                    absolute(across) < 1.2 * ring.halfWide && absolute(down) < 1.2 * ring.halfWide)
                {
                    x = across / way;
                    y = down / way;
                    ++found;
                }
            }

            return found;
        };

        REQUIRE(knob() == 1);
        CHECK(absolute(x) < 0.001);
        CHECK(f.controls.move(7, ring.x + way, ring.y));
        REQUIRE(knob() == 1);
        CHECK(absolute(x - 1.0) < 0.001);
        CHECK(absolute(y) < 0.001);

        // Farther out it stays there, in a corner too, where the stick has both whole.
        CHECK(f.controls.move(7, ring.x - 3.0 * way, ring.y + 3.0 * way));
        REQUIRE(knob() == 1);
        CHECK(absolute(x * x + y * y - 1.0) < 0.001);
        CHECK(f.controls.stick().x() == -1.0);
        CHECK(f.controls.stick().y() == 1.0);
        CHECK(f.controls.up(7));
        CHECK(f.none());
    }
}

TEST_CASE("touch stick: two fingers beside it are the view's, wherever they go")
{
    for (const TouchArea& area : kAreas)
    {
        CAPTURE(area.width);

        Fixture f(area);
        TouchFlight flight;

        flight.view = scene::ViewKind::Outside;
        f.controls.setFlight(flight);

        const TouchBox ring = f.controls.box(TouchControl::Stick);
        const double beside = ring.halfWide + 30.0 * f.unit();

        // The right part's lower half, left of the ring and over it: the view's drag and pinch.
        CHECK_FALSE(f.controls.down(1, ring.x - beside, ring.y));
        CHECK_FALSE(f.controls.down(2, ring.x, ring.y - beside));
        CHECK_FALSE(f.controls.held(TouchControl::Stick));

        // Across the ring they stay the view's, and the stick stays in its middle.
        CHECK_FALSE(f.controls.move(1, ring.x, ring.y));
        CHECK_FALSE(f.controls.move(2, ring.x + 0.5 * ring.halfWide, ring.y));
        CHECK(f.controls.stick().x() == 0.0);
        CHECK(f.controls.stick().y() == 0.0);

        // A thumb on the ring flies meanwhile.
        CHECK(f.press(TouchControl::Stick, 3));
        CHECK(f.controls.move(3, ring.x + 1.1 * ring.halfWide, ring.y));
        CHECK(f.controls.stick().x() == 1.0);
        CHECK_FALSE(f.controls.up(1));
        CHECK_FALSE(f.controls.up(2));
        CHECK(f.controls.stick().x() == 1.0);
        CHECK(f.controls.up(3));
        CHECK(f.none());
    }
}

TEST_CASE("touch throttle: it stays where it is left, the stop before the afterburner")
{
    Fixture f;
    const double u = f.unit();
    const TouchBox box = f.controls.layout().box(TouchControl::Throttle);

    f.controls.stick().startThrottle(true);
    CHECK(f.controls.stick().throttle() == scene::VirtualStick::kThrottleMilitary);
    f.controls.stick().startThrottle(false);
    CHECK(f.controls.stick().throttle() == 0);
    CHECK(f.controls.stick().reading().throttle == 16383);

    // Touched anywhere it does not jump; it moves with the finger.
    REQUIRE(f.controls.down(1, box.x, box.y));
    CHECK(f.controls.stick().throttle() == 0);
    CHECK(f.controls.move(1, box.x, box.y - 100.0 * u));

    const int32_t part = f.controls.stick().throttle();

    CHECK(part > 1000);
    CHECK(part < 1400);
    CHECK(f.controls.up(1));
    CHECK(f.controls.stick().throttle() == part);

    // Up to the stop, a little further: still there; pushed: the afterburner; then the whole.
    REQUIRE(f.controls.down(1, box.x, box.y));

    double y = box.y;

    while (f.controls.stick().throttle() < scene::VirtualStick::kThrottleMilitary)
    {
        y -= 2.0 * u;
        CHECK(f.controls.move(1, box.x, y));
    }

    y -= 20.0 * u;
    CHECK(f.controls.move(1, box.x, y));
    CHECK(f.controls.stick().throttle() == scene::VirtualStick::kThrottleMilitary);
    y -= 14.0 * u;
    CHECK(f.controls.move(1, box.x, y));
    CHECK(f.controls.stick().throttle() >= scene::VirtualStick::kThrottleAfterburner);
    CHECK(f.controls.stick().throttle() < scene::VirtualStick::kThrottleFull);
    CHECK(f.controls.move(1, box.x, y - 400.0 * u));
    CHECK(f.controls.stick().throttle() == scene::VirtualStick::kThrottleFull);
    CHECK(f.controls.stick().reading().throttle == 0);
    CHECK(f.controls.up(1));

    // Back down nothing stops it.
    REQUIRE(f.controls.down(1, box.x, box.y));
    CHECK(f.controls.move(1, box.x, box.y + 1000.0 * u));
    CHECK(f.controls.stick().throttle() == 0);
    CHECK(f.none());
}

TEST_CASE("touch axes: what the simulation's joystick makes of them")
{
    // The throttle by the default calibration: at the stop no afterburner, past it always one.
    Fixture f;
    const data::JoystickCalibration calibration = data::defaultJoystickCalibration();
    const auto throttleOf = [&](int16_t reading)
    { return core::fixed::tableValue(calibration.throttle.data(), calibration.throttlePairs, reading); };

    f.controls.stick().startThrottle(true);
    CHECK(throttleOf(f.controls.stick().reading().throttle) <= scene::VirtualStick::kThrottleMilitary);
    CHECK(throttleOf(f.controls.stick().reading().throttle) >= scene::VirtualStick::kThrottleMilitary - 1);
    f.controls.stick().throttleDetent(true);
    CHECK(throttleOf(f.controls.stick().reading().throttle) >= scene::VirtualStick::kThrottleAfterburner);
    CHECK(throttleOf(f.controls.stick().reading().throttle) < scene::VirtualStick::kThrottleAfterburner + 32);
    f.controls.stick().throttleDetent(true);
    CHECK(throttleOf(f.controls.stick().reading().throttle) == scene::VirtualStick::kThrottleFull);

    for (int32_t i = 0; i < 6; ++i)
    {
        f.controls.stick().throttleDetent(false);
    }

    CHECK(throttleOf(f.controls.stick().reading().throttle) == 0);
}

TEST_CASE("touch rudder: held aside, back in the middle when let go")
{
    Fixture f;
    const TouchBox box = f.controls.layout().box(TouchControl::Rudder);

    REQUIRE(f.controls.down(3, box.x + 20.0, box.y));
    CHECK(f.controls.stick().reading().rudder == 8192);
    CHECK(f.controls.move(3, box.x + 20.0 + box.halfWide, box.y));
    CHECK(f.controls.stick().reading().rudder == 16383);
    CHECK(f.controls.move(3, box.x + 20.0 - box.halfWide, box.y));
    CHECK(f.controls.stick().reading().rudder == 0);
    CHECK(f.controls.up(3));
    CHECK(f.controls.stick().reading().rudder == 8192);
}

TEST_CASE("touch buttons: the game's keys")
{
    Fixture f;

    // Held as long as the finger is down, wherever it slides.
    REQUIRE(f.press(TouchControl::Fire));
    CHECK(f.only(Kind::Press, sim::kKeySpace));
    CHECK(f.controls.move(1, 1000.0, 1000.0));
    CHECK(f.controls.held(TouchControl::Fire));
    CHECK(f.none());
    CHECK(f.controls.up(1));
    CHECK(f.only(Kind::Release, sim::kKeySpace));

    // Given when let go on it; slid away it is given up.
    REQUIRE(f.press(TouchControl::Gear));
    CHECK(f.none());
    CHECK(f.controls.up(1));
    CHECK(f.only(Kind::Tap, sim::kKeyG));
    REQUIRE(f.press(TouchControl::Gear));
    CHECK(f.controls.move(1, 1000.0, 1000.0));
    CHECK(f.controls.up(1));
    CHECK(f.none());

    const TouchControl modes[] = {TouchControl::Navigation, TouchControl::LongRange, TouchControl::CloseCombat,
                                  TouchControl::Ground,     TouchControl::Boresight, TouchControl::Helmet};

    for (uint16_t i = 0; i < 6; ++i)
    {
        CHECK(f.tap(modes[i]));
        CHECK(f.only(Kind::Tap, static_cast<uint16_t>(sim::kKey1 + i)));

        TouchFlight flight;

        flight.masterMode = i;
        f.controls.setFlight(flight);
        CHECK(f.controls.lit(modes[i]));
        CHECK_FALSE(f.controls.lit(modes[(i + 1) % 6]));
    }

    CHECK(f.tap(TouchControl::Pause));
    CHECK(f.only(Kind::PauseMenu, 0));

    // Hands apart: the stick, the fire and the throttle by three fingers.
    REQUIRE(f.press(TouchControl::Stick, 11));
    REQUIRE(f.press(TouchControl::Fire, 12));
    REQUIRE(f.press(TouchControl::Throttle, 13));

    const TouchBox ring = f.controls.box(TouchControl::Stick);

    CHECK(f.controls.move(11, ring.x + 1.1 * ring.halfWide, ring.y));
    CHECK(f.controls.stick().x() == 1.0);
    CHECK(f.controls.up(12));
    CHECK(f.controls.stick().x() == 1.0);
    f.take();
    CHECK(f.count == 2);

    // The window left: all let go.
    REQUIRE(f.press(TouchControl::Fire, 12));
    f.controls.clear();
    f.take();
    REQUIRE(f.count == 2);
    CHECK(f.actions[1] == TouchAction{Kind::Release, sim::kKeySpace});
    CHECK(f.controls.stick().x() == 0.0);
    CHECK_FALSE(f.controls.up(11));
}

TEST_CASE("touch lists: the views, the menu, the ejection held")
{
    Fixture f;

    CHECK(f.tap(TouchControl::View));
    CHECK(f.only(Kind::Tap, sim::kKeyF2));

    TouchFlight flight;

    flight.view = scene::ViewKind::Outside;
    f.controls.setFlight(flight);
    CHECK(f.tap(TouchControl::View));
    CHECK(f.only(Kind::Tap, sim::kKeyF1));

    // Held: the list, and slid onto one of it.
    REQUIRE(f.press(TouchControl::View));
    f.controls.advance(300000.0);
    CHECK_FALSE(f.controls.shown(TouchControl::ViewMap));
    f.controls.advance(200000.0);
    CHECK(f.controls.shown(TouchControl::ViewMap));

    double x = 0.0;
    double y = 0.0;

    CHECK(f.controls.middle(TouchControl::ViewMap, x, y));
    CHECK(f.controls.move(1, x, y));
    CHECK(f.controls.held(TouchControl::ViewMap));
    CHECK(f.controls.up(1));
    CHECK(f.only(Kind::Tap, sim::kKeyF10));
    CHECK_FALSE(f.controls.shown(TouchControl::ViewMap));

    // Held and let go: the list stays for a tap; a touch beside it closes it alone.
    REQUIRE(f.press(TouchControl::View));
    f.controls.advance(500000.0);
    CHECK(f.controls.up(1));
    CHECK(f.controls.shown(TouchControl::ViewTower));
    CHECK(f.tap(TouchControl::ViewTower));
    CHECK(f.only(Kind::Tap, sim::kKeyF3));

    CHECK(f.tap(TouchControl::Menu));
    CHECK(f.controls.shown(TouchControl::EndFlight));
    CHECK(f.controls.down(1, 1100.0, 1300.0));
    CHECK(f.controls.up(1));
    CHECK_FALSE(f.controls.shown(TouchControl::EndFlight));
    CHECK(f.none());
    CHECK(f.tap(TouchControl::Menu));
    CHECK(f.tap(TouchControl::Picture));
    CHECK(f.only(Kind::NextPicture, 0));
    CHECK(f.tap(TouchControl::Graphics)); // its page lies over the picture: the menu closes
    CHECK(f.only(Kind::Graphics, 0));
    CHECK_FALSE(f.controls.shown(TouchControl::Graphics));
    CHECK(f.tap(TouchControl::Menu));
    CHECK(f.tap(TouchControl::Sound));
    CHECK(f.only(Kind::CtrlTap, sim::kKeyS));
    CHECK(f.tap(TouchControl::Time));
    CHECK(f.only(Kind::CtrlTap, sim::kKeyA));
    flight.speed = 8;
    f.controls.setFlight(flight);
    CHECK(f.tap(TouchControl::Time));
    CHECK(f.only(Kind::Tap, sim::kKeyS));
    CHECK(f.tap(TouchControl::Pause)); // this menu closed, the pause's opened over a faster time too
    CHECK(f.only(Kind::PauseMenu, 0));
    flight.speed = 0; // paused by a keyboard's S: on by the same button
    f.controls.setFlight(flight);
    CHECK(f.tap(TouchControl::Pause));
    CHECK(f.only(Kind::Tap, sim::kKeyS));
    CHECK_FALSE(f.controls.shown(TouchControl::Eject));

    // A tap does not eject, two seconds do.
    CHECK(f.tap(TouchControl::Menu));
    CHECK(f.tap(TouchControl::Eject));
    CHECK(f.none());
    REQUIRE(f.press(TouchControl::Eject));

    for (int32_t i = 0; i < 19; ++i)
    {
        f.controls.advance(100000.0);
    }

    CHECK(f.none());
    f.controls.advance(110000.0);
    CHECK(f.only(Kind::CtrlTap, sim::kKeyE));
    CHECK_FALSE(f.controls.shown(TouchControl::Eject));
    f.controls.up(1);
    CHECK(f.none());
    CHECK(f.tap(TouchControl::Menu));
    CHECK(f.tap(TouchControl::EndFlight));
    CHECK(f.only(Kind::CtrlTap, sim::kKeyQ));
}

TEST_CASE("touch lists: the system's back opens the menu and closes any list")
{
    Fixture f;

    CHECK_FALSE(f.controls.shown(TouchControl::EndFlight));
    f.controls.back();
    CHECK(f.controls.shown(TouchControl::EndFlight));
    f.controls.back();
    CHECK_FALSE(f.controls.shown(TouchControl::EndFlight));
    CHECK(f.press(TouchControl::View));
    f.controls.advance(500000.0);
    CHECK(f.controls.shown(TouchControl::ViewMap));
    f.controls.back();
    CHECK_FALSE(f.controls.shown(TouchControl::ViewMap));
    CHECK_FALSE(f.controls.shown(TouchControl::EndFlight));
}

TEST_CASE("touch head: a drag in the upper half turns it, two taps bring it forward")
{
    Fixture f;
    const double u = f.unit();

    REQUIRE(f.controls.down(1, 1200.0, 500.0));
    CHECK(f.controls.move(1, 1200.0 + 150.0 * u, 500.0));
    f.take();
    REQUIRE(f.count == 2);
    CHECK(f.actions[0] == TouchAction{Kind::Tap, sim::kKeyNum4});
    CHECK(f.actions[1] == TouchAction{Kind::Tap, sim::kKeyNum4});
    CHECK(f.controls.move(1, 1200.0 + 150.0 * u, 500.0 + 75.0 * u));
    CHECK(f.only(Kind::Tap, sim::kKeyNum8));
    CHECK(f.controls.up(1));
    CHECK(f.none());

    for (int32_t i = 0; i < 2; ++i)
    {
        CHECK(f.controls.down(1, 1200.0, 500.0));
        f.controls.advance(60000.0);
        CHECK(f.controls.up(1));
        f.controls.advance(100000.0);
    }

    CHECK(f.only(Kind::Tap, sim::kKeyNum5));

    // Two taps far in time are none.
    for (int32_t i = 0; i < 2; ++i)
    {
        CHECK(f.controls.down(1, 1200.0, 500.0));
        CHECK(f.controls.up(1));
        f.controls.advance(500000.0);
    }

    CHECK(f.none());

    // The outside view's fingers are its own, the map's too; over the map no stick.
    TouchFlight flight;

    flight.view = scene::ViewKind::Outside;
    f.controls.setFlight(flight);
    CHECK_FALSE(f.controls.down(1, 1200.0, 500.0));

    const TouchBox ring = f.controls.box(TouchControl::Stick);

    CHECK(f.press(TouchControl::Stick, 2));
    CHECK(f.controls.move(2, ring.x + ring.halfWide, ring.y));
    flight.view = scene::ViewKind::Map;
    f.controls.setFlight(flight);
    CHECK(f.controls.stick().x() == 0.0);
    CHECK_FALSE(f.controls.down(1, ring.x, ring.y));
    CHECK_FALSE(f.controls.shown(TouchControl::Fire));
    CHECK(f.controls.shown(TouchControl::View));
}

TEST_CASE("touch controls hidden by another device, back at a touch; a track's")
{
    Fixture f;

    f.controls.hide();
    CHECK(f.controls.shown(TouchControl::Menu));
    CHECK_FALSE(f.controls.shown(TouchControl::Fire));
    CHECK_FALSE(f.controls.shown(TouchControl::View));
    CHECK(f.tap(TouchControl::Menu));
    CHECK(f.controls.hidden());
    CHECK(f.controls.shown(TouchControl::EndFlight));
    f.controls.down(1, 1100.0, 1300.0);
    f.controls.up(1);
    CHECK_FALSE(f.controls.hidden());
    CHECK(f.controls.shown(TouchControl::Fire));
    CHECK(f.none());

    // The keyboard moves the same axes.
    f.controls.stick().key(scene::TouchKey::StickRight, true);
    f.controls.stick().key(scene::TouchKey::StickDown, true);
    f.controls.advance(1000000.0);
    CHECK(f.controls.stick().x() == 1.0);
    CHECK(f.controls.stick().y() == 1.0);
    f.controls.stick().key(scene::TouchKey::StickRight, false);
    f.controls.advance(1000000.0);
    CHECK(f.controls.stick().x() == 0.0);
    CHECK(f.controls.stick().reading().x == 8192);
    f.controls.stick().throttleDetent(true);
    CHECK(f.controls.stick().throttle() == 0x333);
    f.controls.stick().key(scene::TouchKey::ThrottleUp, true);
    f.controls.advance(500000.0);
    CHECK(f.controls.stick().throttle() > 0x700);

    TouchFlight track;

    track.flies = false;
    f.controls.clear();
    f.controls.setFlight(track);
    CHECK(f.controls.shown(TouchControl::View));
    CHECK(f.controls.shown(TouchControl::Pause));
    CHECK_FALSE(f.controls.shown(TouchControl::Throttle));
    CHECK_FALSE(f.controls.shown(TouchControl::Navigation));

    const TouchBox& ring = f.controls.box(TouchControl::Stick);

    CHECK_FALSE(f.controls.down(1, ring.x, ring.y));
    CHECK(f.tap(TouchControl::Menu));
    CHECK(f.controls.shown(TouchControl::Picture));
    CHECK(f.controls.shown(TouchControl::Graphics));
    CHECK_FALSE(f.controls.shown(TouchControl::Eject));
    CHECK_FALSE(f.controls.shown(TouchControl::Jammer));
}

TEST_CASE("touch keys: a button's letting go waits for a step")
{
    TouchKeys keys;
    std::array<TouchKeys::Given, 16> given{};

    keys.add({Kind::Press, sim::kKeySpace});
    keys.add({Kind::Release, sim::kKeySpace});
    keys.add({Kind::Tap, sim::kKeyG});
    keys.add({Kind::Press, sim::kKeySpace}); // the second shot waits for the first
    REQUIRE(keys.take(10, false, given) == 3);
    CHECK(given[0] == TouchKeys::Given{sim::kKeySpace, true});
    CHECK(given[1] == TouchKeys::Given{sim::kKeyG, true});
    CHECK(given[2] == TouchKeys::Given{sim::kKeyG, false});
    CHECK(keys.take(10, false, given) == 0);
    REQUIRE(keys.take(11, false, given) == 2);
    CHECK(given[0] == TouchKeys::Given{sim::kKeySpace, false});
    CHECK(given[1] == TouchKeys::Given{sim::kKeySpace, true});
    keys.add({Kind::Release, sim::kKeySpace});
    CHECK(keys.take(11, false, given) == 0);
    CHECK(keys.take(11, true, given) == 1); // the time stands: no shot is kept for later
    keys.add({Kind::CtrlTap, sim::kKeyA});
    REQUIRE(keys.take(12, false, given) == 4);
    CHECK(given[0] == TouchKeys::Given{sim::kKeyCtrl, true});
    CHECK(given[3] == TouchKeys::Given{sim::kKeyCtrl, false});
    keys.add({Kind::Press, sim::kKeyTab});
    keys.add({Kind::Release, sim::kKeyTab});
    CHECK(keys.take(13, false, given) == 1);

    // The lock is held until a step the radar's search takes it at (every 16th).
    CHECK(keys.take(29, false, given) == 0);
    REQUIRE(keys.take(30, false, given) == 1);
    CHECK(given[0] == TouchKeys::Given{sim::kKeyTab, false});
    keys.add({Kind::Press, sim::kKeyGrave});
    CHECK(keys.take(31, false, given) == 1);
    keys.clear();
    REQUIRE(keys.take(32, false, given) == 1);
    CHECK(given[0] == TouchKeys::Given{sim::kKeyGrave, false});
}

TEST_CASE("touch names: every control a script can name")
{
    CHECK(scene::touchControlNamed("fire", 4) == TouchControl::Fire);
    CHECK(scene::touchControlNamed("stick@", 5) == TouchControl::Stick);
    CHECK(scene::touchControlNamed("fir", 3) == TouchControl::None);
    CHECK(scene::touchControlNamed("", 0) == TouchControl::None);
}

TEST_CASE("touch picture: every label drawn, every shape finite and inside the window")
{
    std::array<scene::TouchStroke, 160> strokes{};

    for (char c = 'A'; c <= 'Z'; ++c)
    {
        CHECK(scene::touchText({&c, 1}, strokes) > 0);
    }

    for (char c = '0'; c <= '9'; ++c)
    {
        const size_t count = scene::touchText({&c, 1}, strokes);

        CHECK(count > 0);

        for (size_t i = 0; i < count; ++i)
        {
            CHECK(absolute(static_cast<double>(strokes[i].y0)) <= 0.5001);
            CHECK(absolute(static_cast<double>(strokes[i].x1)) <= 0.36);
        }
    }

    CHECK(scene::touchTextWidth("") == 0.0f);
    CHECK(scene::touchTextWidth("WW") > scene::touchTextWidth("W"));

    static std::array<scene::TouchShape, TouchControls::kMostShapes> shapes;

    for (const TouchArea& area : kAreas)
    {
        CAPTURE(area.width);

        Fixture f(area);

        f.press(TouchControl::Stick, 5);
        f.tap(TouchControl::Menu);

        const size_t count = f.controls.shapes(shapes);

        CHECK(count > 100);
        CHECK(count < shapes.size());

        size_t outside = 0;

        for (size_t i = 0; i < count; ++i)
        {
            const scene::TouchShape& s = shapes[i];
            const bool in = s.x >= 0.0f && static_cast<double>(s.x) <= area.width && s.y >= 0.0f &&
                            static_cast<double>(s.y) <= area.height && s.halfLong > 0.0f && s.halfThick > 0.0f &&
                            s.corner <= s.halfThick * 1.0001f;

            outside += in ? 0 : 1;
        }

        CHECK(outside == 0);
        f.controls.hide();
        CHECK(f.controls.shapes(shapes) < count);
    }
}
