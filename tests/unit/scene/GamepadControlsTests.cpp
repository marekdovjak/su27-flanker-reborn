// The gamepad's controls (scene's GamepadControls, .claude/docs/gamepad.md) by a pad's state the tests write, every
// platform: the sticks' quiet middle and what the simulation's joystick makes of the rest, the corners, the throttle
// and its stop, the shoulders' rudder, each button's key, the head's steps and the outside camera's turn, a pad taken
// away, one moved by a hand; and the same pad by the keyboard's flying keys, against the simulation's own keyboard.
#include "data/JoystickCalibration.h"
#include "scene/GamepadControls.h"
#include "sim/Input.h"
#include "sim/Joystick.h"
#include "sim/Keys.h"

#include "unit/Test.h"

#include <array>
#include <cstdint>

using namespace reborn;
using scene::GamepadButton;
using scene::GamepadControls;
using scene::GamepadFlight;
using scene::GamepadState;
using scene::TouchAction;
using scene::VirtualStick;
using Kind = scene::TouchAction::Kind;

namespace
{

constexpr double kRefresh = 1000000.0 / 60.0;

struct Fixture
{
    GamepadControls controls;
    VirtualStick stick;
    GamepadState pad;
    GamepadFlight flight;
    std::array<TouchAction, GamepadControls::kActions> actions{};
    size_t count = 0;

    Fixture()
    {
        pad.connected = true;
    }

    void refresh(int32_t times = 1)
    {
        for (int32_t i = 0; i < times; ++i)
        {
            controls.refresh(pad, flight, kRefresh, stick);
        }

        count = controls.take(actions);
    }

    // A button pressed and let go: what it gave, both times.
    void push(GamepadButton button)
    {
        pad.buttons = scene::gamepadBit(button);
        controls.refresh(pad, flight, kRefresh, stick);
        pad.buttons = 0;
        controls.refresh(pad, flight, kRefresh, stick);
        count = controls.take(actions);
    }

    bool taps(GamepadButton button, uint16_t place)
    {
        push(button);
        return count == 1 && actions[0] == TouchAction{Kind::Tap, place};
    }

    bool holds(GamepadButton button, uint16_t place)
    {
        push(button);
        return count == 2 && actions[0] == TouchAction{Kind::Press, place} &&
               actions[1] == TouchAction{Kind::Release, place};
    }
};

// The deflection the simulation's joystick makes of the stick's reading (0..0x1000 with its sign).
int32_t deflection(int16_t reading)
{
    const data::JoystickCalibration calibration = data::defaultJoystickCalibration();

    return sim::joystickDeflection(sim::joystickAxis(calibration.x), reading);
}

} // namespace

TEST_CASE("gamepad stick: a quiet middle, a gentle curve, the whole at the end and in the corners")
{
    Fixture f;

    f.refresh();
    CHECK(f.stick.reading().x == 8192);
    CHECK(f.stick.reading().y == 8192);
    f.pad.leftX = 0.11;
    f.pad.leftY = -0.08;
    f.refresh();
    CHECK(f.stick.reading().x == 8192);
    CHECK(f.stick.reading().y == 8192);

    // A little, the half, the whole: 0, about a fifth, all of it.
    f.pad.leftY = 0.0;
    f.pad.leftX = 0.2;
    f.refresh();
    CHECK(deflection(f.stick.reading().x) > 0);
    CHECK(deflection(f.stick.reading().x) < 0x1000 / 50);
    f.pad.leftX = 0.5;
    f.refresh();
    CHECK(deflection(f.stick.reading().x) > 0x1000 * 15 / 100);
    CHECK(deflection(f.stick.reading().x) < 0x1000 * 25 / 100);
    f.pad.leftX = 0.98;
    f.refresh();
    CHECK(f.stick.x() == 1.0);
    CHECK(f.stick.y() == 0.0);

    // Down is the stick pulled: the reading high, the nose up.
    f.pad.leftX = -0.7072;
    f.pad.leftY = 0.7072;
    f.refresh();
    CHECK(f.stick.reading().x == 0);
    CHECK(f.stick.reading().y == 16383);
    CHECK(f.count == 0);

    // Taken away: the middle.
    f.pad.connected = false;
    f.refresh();
    CHECK(f.stick.reading().x == 8192);
    CHECK(f.stick.reading().y == 8192);
}

TEST_CASE("gamepad throttle: by how deep, where it is left, the stop held through")
{
    Fixture f;

    f.pad.rightTrigger = 0.05;
    f.refresh(60);
    CHECK(f.stick.throttle() == 0);
    f.pad.rightTrigger = 1.0;
    f.refresh(30);

    const int32_t whole = f.stick.throttle();

    CHECK(whole > 0x350);
    CHECK(whole < 0x480);
    f.pad.rightTrigger = 0.0;
    f.refresh(30);
    CHECK(f.stick.throttle() == whole);
    f.pad.leftTrigger = 0.54;
    f.refresh(30);
    CHECK(f.stick.throttle() > whole / 3);
    CHECK(f.stick.throttle() < whole * 2 / 3);
    f.pad.leftTrigger = 0.0;

    // Not deep: the stop holds for good. Deep: it gives way after a while.
    f.pad.rightTrigger = 0.45;
    f.refresh(600);
    CHECK(f.stick.throttle() == VirtualStick::kThrottleMilitary);
    f.pad.rightTrigger = 1.0;
    f.refresh(20);
    CHECK(f.stick.throttle() == VirtualStick::kThrottleMilitary);

    // Let go before: anew.
    f.pad.rightTrigger = 0.0;
    f.refresh();
    f.pad.rightTrigger = 1.0;
    f.refresh(20);
    CHECK(f.stick.throttle() == VirtualStick::kThrottleMilitary);
    f.refresh(6);
    CHECK(f.stick.throttle() >= VirtualStick::kThrottleAfterburner);
    f.refresh(60);
    CHECK(f.stick.throttle() == VirtualStick::kThrottleFull);

    // Taken away it stays; back down nothing stops it.
    f.pad.connected = false;
    f.refresh(10);
    CHECK(f.stick.throttle() == VirtualStick::kThrottleFull);
    f.pad.connected = true;
    f.pad.rightTrigger = 0.0;
    f.pad.leftTrigger = 1.0;
    f.refresh(130);
    CHECK(f.stick.throttle() == 0);
}

TEST_CASE("gamepad shoulders: the rudder to a side and back")
{
    Fixture f;

    f.pad.buttons = scene::gamepadBit(GamepadButton::RightShoulder);
    f.refresh(6);
    CHECK(f.stick.rudder() > 0.1);
    CHECK(f.stick.rudder() < 0.5);
    f.refresh(30);
    CHECK(f.stick.reading().rudder == 16383);
    f.pad.buttons = scene::gamepadBit(GamepadButton::LeftShoulder);
    f.refresh(60);
    CHECK(f.stick.reading().rudder == 0);
    f.pad.buttons = 0;
    f.refresh(20);
    CHECK(f.stick.reading().rudder == 8192);
}

TEST_CASE("gamepad buttons: the game's keys")
{
    Fixture f;

    CHECK(f.holds(GamepadButton::A, sim::kKeySpace));
    CHECK(f.taps(GamepadButton::B, sim::kKeyQ));
    CHECK(f.holds(GamepadButton::X, sim::kKeyTab));
    CHECK(f.holds(GamepadButton::Y, sim::kKeyBackspace));
    CHECK(f.taps(GamepadButton::LeftStick, sim::kKeyC));
    CHECK(f.taps(GamepadButton::RightStick, sim::kKeyNum5));
    CHECK(f.holds(GamepadButton::Left, sim::kKeyGrave));
    CHECK(f.taps(GamepadButton::Down, sim::kKey1));

    // Up: the fighting modes round; Right: the sensor of the mode.
    constexpr std::array<uint16_t, 6> kNext{sim::kKey1 + 1, sim::kKey1 + 2, sim::kKey1 + 3,
                                            sim::kKey1 + 4, sim::kKey6,     sim::kKey1 + 1};

    for (int32_t mode = 0; mode < 6; ++mode)
    {
        CAPTURE(mode);
        f.flight.masterMode = mode;
        CHECK(f.taps(GamepadButton::Up, kNext[static_cast<size_t>(mode)]));
        CHECK(f.taps(GamepadButton::Right, mode == 2 || mode == 5 ? sim::kKeyO : sim::kKeyI));
    }

    // The views, the pause.
    CHECK(f.taps(GamepadButton::Back, sim::kKeyF2));
    f.flight.view = scene::ViewKind::Outside;
    CHECK(f.taps(GamepadButton::Back, sim::kKeyF1));

    // The pause's menu is the window's: no key of the game, once a press.
    f.pad.buttons = scene::gamepadBit(GamepadButton::Start);
    f.refresh();
    CHECK(f.count == 0);
    CHECK(f.controls.pauseAsked());
    f.refresh();
    CHECK_FALSE(f.controls.pauseAsked());

    // Held when the pad is taken away: let go.
    f.pad.buttons = scene::gamepadBit(GamepadButton::A);
    f.refresh();
    CHECK(f.count == 1);
    f.pad.connected = false;
    f.refresh();
    REQUIRE(f.count == 1);
    CHECK(f.actions[0] == TouchAction{Kind::Release, sim::kKeySpace});

    // A track played: only its picture.
    f.pad.connected = true;
    f.flight.flies = false;
    f.pad.leftX = 1.0;
    f.pad.rightTrigger = 1.0;
    f.refresh(10);
    CHECK(f.count == 0);
    CHECK(f.stick.x() == 0.0);
    CHECK(f.stick.throttle() == 0);
    f.pad.buttons = 0;
    f.refresh();
    CHECK(f.count == 0);
    CHECK(f.taps(GamepadButton::Back, sim::kKeyF1));
}

TEST_CASE("gamepad look: the head by steps, the outside camera turned")
{
    Fixture f;

    f.pad.rightX = 0.3;
    f.refresh(60);
    CHECK(f.count == 0);

    // A step at once, the next ones by how far the stick is.
    f.pad.rightX = 1.0;
    f.refresh();
    REQUIRE(f.count == 1);
    CHECK(f.actions[0] == TouchAction{Kind::Tap, sim::kKeyNum6});
    f.refresh(60);
    CHECK(f.count >= 6);
    CHECK(f.count <= 8);
    f.pad.rightX = 0.5;
    f.refresh(60);
    CHECK(f.count >= 2);
    CHECK(f.count <= 4);
    f.pad.rightX = 0.0;
    f.pad.rightY = -1.0;
    f.refresh();
    REQUIRE(f.count == 1);
    CHECK(f.actions[0] == TouchAction{Kind::Tap, sim::kKeyNum8});

    // Round an object the view turns the same way: the camera the other.
    f.flight.view = scene::ViewKind::Chase;
    f.pad.rightY = 0.0;
    f.refresh();
    f.pad.rightX = 1.0;
    f.refresh();
    REQUIRE(f.count == 1);
    CHECK(f.actions[0] == TouchAction{Kind::Tap, sim::kKeyNum4});

    // By the look: no key, a drag in the window's heights.
    f.flight.view = scene::ViewKind::Outside;
    f.flight.turnsLook = true;

    double turned = 0.0;

    for (int32_t i = 0; i < 60; ++i)
    {
        f.refresh();
        turned += f.controls.turnX();
        CHECK(f.count == 0);
    }

    CHECK(turned > GamepadControls::kLookPace * 0.99);
    CHECK(turned < GamepadControls::kLookPace * 1.01);
    CHECK(f.controls.turnY() == 0.0);
    f.pad.rightX = 0.0;
    f.refresh();
    CHECK(f.controls.turnX() == 0.0);
    CHECK_FALSE(f.controls.turnReset());
    f.pad.buttons = scene::gamepadBit(GamepadButton::RightStick);
    f.refresh();
    CHECK(f.controls.turnReset());
    f.refresh();
    CHECK_FALSE(f.controls.turnReset());
}

TEST_CASE("gamepad moved: by a hand, not by a stick's tremble or by letting go")
{
    Fixture f;

    f.refresh();
    CHECK_FALSE(f.controls.moved());
    f.pad.leftX = 0.1;
    f.refresh();
    CHECK_FALSE(f.controls.moved());
    f.pad.leftX = 0.4;
    f.refresh();
    CHECK(f.controls.moved());
    CHECK(f.controls.movedFlight());
    f.refresh();
    CHECK_FALSE(f.controls.moved());
    f.pad.leftX = 0.0;
    f.refresh();
    CHECK_FALSE(f.controls.moved());
    f.pad.rightX = 0.8;
    f.refresh();
    CHECK(f.controls.moved());
    CHECK_FALSE(f.controls.movedFlight());
    f.pad.buttons = scene::gamepadBit(GamepadButton::A);
    f.refresh();
    CHECK(f.controls.moved());
    CHECK_FALSE(f.controls.movedFlight());
}

TEST_CASE("gamepad by keys: the pitch and the throttle follow, the sides are held, a pad at rest gives nothing")
{
    Fixture f;
    scene::GamepadByKeys byKeys;
    sim::PlayerInput input;

    input.clear();
    input.throttle = 0x600;

    std::array<TouchAction, static_cast<size_t>(scene::TouchKey::Count)> keys{};
    size_t given = 0;

    // A frame: the keys, then two steps of the simulation's own keyboard.
    const auto frame = [&](int32_t times)
    {
        for (int32_t i = 0; i < times; ++i)
        {
            f.refresh(4);

            const size_t count = byKeys.frame(input, f.controls.throttleBy(), f.stick, keys);

            given += count;

            for (size_t k = 0; k < count; ++k)
            {
                const uint8_t held = keys[k].place == 0x148              ? sim::kHeldUp
                                     : keys[k].place == 0x150            ? sim::kHeldDown
                                     : keys[k].place == 0x14B            ? sim::kHeldLeft
                                     : keys[k].place == 0x14D            ? sim::kHeldRight
                                     : keys[k].place == sim::kKeyZ       ? sim::kHeldRudderLeft
                                     : keys[k].place == sim::kKeyX       ? sim::kHeldRudderRight
                                     : keys[k].place == sim::kKeyNumPlus ? sim::kHeldThrottleUp
                                                                         : sim::kHeldThrottleDown;

                input.heldControls = static_cast<uint8_t>(keys[k].kind == Kind::Press ? input.heldControls | held
                                                                                      : input.heldControls & ~held);
            }

            input.updateTrims();
            input.updateTrims();
        }
    };

    // The keyboard's own pitch is left alone.
    input.pitch = -700;
    frame(10);
    CHECK(given == 0);
    CHECK(input.pitch == -700);
    CHECK(input.throttle == 0x600);

    f.pad.leftY = 0.7;
    frame(30);

    const double y = f.stick.y();
    const int32_t target = static_cast<int32_t>(-y * y * 0x1000);

    CHECK(input.pitch > target - 60);
    CHECK(input.pitch < target + 60);
    f.pad.leftY = 0.0;
    frame(30);
    CHECK(input.pitch >= -40);
    CHECK(input.pitch <= 40);
    CHECK(input.heldControls == 0);

    f.pad.leftX = -1.0;
    f.pad.buttons = scene::gamepadBit(GamepadButton::RightShoulder);
    frame(20);
    CHECK(input.roll == 0x1000 * (input.roll < 0 ? -1 : 1));
    CHECK((input.heldControls & sim::kHeldLeft) != 0);
    CHECK((input.heldControls & sim::kHeldRudderRight) != 0);
    f.pad.leftX = 0.0;
    f.pad.buttons = 0;
    frame(10);
    CHECK(input.roll == 0);
    CHECK(input.rudder == 0);

    // The stop before the afterburner, then through it; back down.
    f.pad.rightTrigger = 0.4;
    frame(200);
    CHECK(input.throttle > VirtualStick::kThrottleMilitary - 0x60);
    CHECK(input.throttle < VirtualStick::kThrottleAfterburner);
    f.pad.rightTrigger = 1.0;
    frame(60);
    CHECK(input.throttle > VirtualStick::kThrottleFull - 0x40);
    f.pad.rightTrigger = 0.0;
    f.pad.leftTrigger = 1.0;
    frame(80);
    CHECK(input.throttle < 0x40);
    f.pad.leftTrigger = 0.0;
    frame(2);
    CHECK(input.heldControls == 0);
}
