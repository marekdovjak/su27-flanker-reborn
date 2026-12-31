// The assignments before the game's keys and the devices of a flight (controls.md): the usual keys pass untouched, a
// key or a button assigned gives the function's own key with its Ctrl, the axes of several devices one joystick.
#include "app/ControlKeys.h"
#include "app/FlightControls.h"
#include "app/VirtualJoystick.h"

#include <doctest/doctest.h>

#include <array>
#include <string>
#include <string_view>
#include <vector>

using namespace reborn;
using app::ControlKeys;
using app::FlightControls;

namespace
{
constexpr uint16_t kCtrl = 0x1D;
constexpr uint16_t kShift = 0x2A;
constexpr uint16_t kAlt = 0x38;

uint8_t fn(std::string_view id)
{
    const uint8_t function = data::controlFunctionOf(id);

    REQUIRE(function != data::kNoFunction);

    return function;
}

data::DeviceControl control(std::string_view name)
{
    return data::deviceControlOf(name);
}

// What the game is given, as "+Ctrl +E -E -Ctrl " (a repeat "*").
struct Game
{
    data::Controls controls;
    std::string given;
    ControlKeys keys{controls, [this](uint16_t place, bool pressed, bool repeat)
                     {
                         std::array<char, 8> scratch{};
                         given += repeat ? '*' : pressed ? '+' : '-';
                         given += data::keyPlaceName(place, scratch);
                         given += ' ';
                     }};

    std::string down(uint16_t place, bool repeat = false)
    {
        given.clear();
        keys.key(place, true, repeat);

        return given;
    }

    std::string up(uint16_t place)
    {
        given.clear();
        keys.key(place, false, false);

        return given;
    }
};

data::DeviceState stick(uint16_t product = 1)
{
    data::DeviceState d;

    d.id = {0x1000, product, 0, false};
    d.name = "Stick";
    d.axisCount = 4;
    d.buttonCount = 16;
    d.hatCount = 1;

    return d;
}
} // namespace

TEST_CASE("control keys: with nothing assigned every key passes as it is")
{
    Game g;

    for (uint16_t place = 1; place < 0x180; ++place)
    {
        std::array<char, 8> scratch{};
        const std::string name(data::keyPlaceName(place, scratch));

        CHECK(g.down(place) == "+" + name + " ");
        CHECK(g.down(place, true) == "*" + name + " ");
        CHECK(g.up(place) == "-" + name + " ");
    }

    for (const uint16_t with : {kCtrl, uint16_t{0x11D}, kShift, uint16_t{0x36}, kAlt, uint16_t{0x138}})
    {
        g.down(with);

        for (uint16_t place = 1; place < 0x180; ++place)
        {
            if (data::isModifierPlace(place))
            {
                continue;
            }

            std::array<char, 8> scratch{};
            const std::string name(data::keyPlaceName(place, scratch));

            CHECK(g.down(place) == "+" + name + " ");
            CHECK(g.up(place) == "-" + name + " ");
        }

        g.up(with);
    }
}

TEST_CASE("control keys: a key assigned gives the function's own, and one taken away nothing")
{
    Game g;

    g.controls.setKey(fn("gear"), {0x31, 0}, false); // N
    CHECK(g.down(0x31) == "+G ");
    CHECK(g.down(0x31, true) == "*G ");
    CHECK(g.up(0x31) == "-G ");
    CHECK(g.down(0x22).empty()); // G
    CHECK(g.down(0x22, true).empty());
    CHECK(g.up(0x22).empty());

    // The letter of another function: that one's key is free, this one's is given.
    g.controls.setKey(fn("fire"), {0x1E, 0}, false); // A
    CHECK(g.down(0x1E) == "+Space ");
    CHECK(g.up(0x1E) == "-Space ");

    // With Shift it is still that key, the Shift the game's; R, taken from the throttle, is no more it.
    CHECK(g.down(kShift) == "+Shift ");
    CHECK(g.down(0x1E) == "+Space ");
    CHECK(g.up(0x1E) == "-Space ");
    CHECK(g.up(kShift) == "-Shift ");
    g.controls.setKey(fn("jammer"), {0x13, 0}, false);
    CHECK(g.down(0x13) == "+E ");
    CHECK(g.up(0x13) == "-E ");
}

TEST_CASE("control keys: Ctrl, Shift and Alt made and put back round a function's key")
{
    Game g;

    g.controls.setKey(fn("eject"), {0x31, 0}, false);
    CHECK(g.down(0x31) == "+Ctrl +E -E -Ctrl ");
    CHECK(g.down(0x31, true).empty()); // once
    CHECK(g.up(0x31).empty());
    CHECK(g.down(0x12) == "+E "); // the jammer's own; Ctrl+E now nothing
    g.up(0x12);
    g.down(kCtrl);
    CHECK(g.down(0x12).empty());
    CHECK(g.up(0x12).empty());
    g.up(kCtrl);

    g.controls.setKey(fn("gear"), {0x31, data::kWithCtrl}, false);
    g.down(kCtrl);
    CHECK(g.down(0x31) == "-Ctrl +G +Ctrl ");
    CHECK(g.up(0x31) == "-Ctrl -G +Ctrl "); // let go as it was pressed, without the Ctrl
    CHECK(g.up(kCtrl) == "-Ctrl ");

    // The right Shift let go would have the original swallow the next key let go: nobody's key takes it.
    g.controls.setKey(fn("flaps"), {0x31, data::kWithShift}, false);
    g.down(0x36);
    CHECK(g.down(0x31) == "-RightShift -0x054 +F +RightShift ");
    g.up(0x31);
    g.up(0x36);
    g.controls.setKey(fn("radar"), {0x31, data::kWithAlt}, false);
    g.down(kAlt);
    CHECK(g.down(0x31) == "-Alt +I +Alt ");
    g.up(0x31);
    g.up(kAlt);
}

TEST_CASE("control keys: a trim held on a button leaves the other keys what they are")
{
    Game g;

    g.given.clear();
    g.keys.press(fn("trim-forward"));
    CHECK(g.given == "+Ctrl +Semicolon ");
    CHECK(g.down(0x22) == "-Ctrl +G +Ctrl +Semicolon ");
    CHECK(g.up(0x22) == "-Ctrl -G +Ctrl +Semicolon ");
    g.given.clear();
    g.keys.press(fn("trim-left"));
    CHECK(g.given == "+Semicolon +Comma ");
    g.given.clear();
    g.keys.release(fn("trim-forward"));
    CHECK(g.given == "-Semicolon ");
    g.given.clear();
    g.keys.release(fn("trim-left"));
    CHECK(g.given == "-Comma -Ctrl ");

    // The player's own Ctrl beside it.
    g.keys.press(fn("trim-left"));
    CHECK(g.down(kCtrl) == "+Ctrl ");
    CHECK(g.up(kCtrl) == "-Ctrl +Ctrl +Comma ");
    g.keys.release(fn("trim-left"));
}

TEST_CASE("control keys: let go while a trim is held, a key or a function is let go without the trim's Ctrl")
{
    // (Under Ctrl the game takes a key for a command and never clears what its press began: the trigger would stay.)
    Game g;

    g.keys.press(fn("trim-forward"));
    CHECK(g.down(0x39) == "-Ctrl +Space +Ctrl +Semicolon ");
    CHECK(g.up(0x39) == "-Ctrl -Space +Ctrl +Semicolon ");
    g.given.clear();
    g.keys.press(fn("fire"));
    CHECK(g.given == "-Ctrl +Space +Ctrl +Semicolon ");
    g.given.clear();
    g.keys.release(fn("fire"));
    CHECK(g.given == "-Ctrl -Space +Ctrl +Semicolon ");
    g.given.clear();
    g.keys.release(fn("trim-forward"));
    CHECK(g.given == "-Semicolon -Ctrl ");

    // The player's own Ctrl: a key let go under it is the original's (kept); a device's button never is.
    g.down(kCtrl);
    CHECK(g.down(0x39) == "+Space ");
    CHECK(g.up(0x39) == "-Space ");
    g.given.clear();
    g.keys.press(fn("fire"));
    CHECK(g.given == "-Ctrl +Space +Ctrl ");
    g.given.clear();
    g.keys.release(fn("fire"));
    CHECK(g.given == "-Ctrl -Space +Ctrl ");
    g.up(kCtrl);
}

TEST_CASE("control keys: a function held by two things is let go with the last one")
{
    Game g;

    g.controls.setKey(fn("fire"), {0x31, 0}, true);
    CHECK(g.down(0x31) == "+Space ");
    g.given.clear();
    g.keys.press(fn("fire"));
    CHECK(g.given.empty());
    CHECK(g.up(0x31).empty());
    g.keys.release(fn("fire"));
    CHECK(g.given == "-Space ");
    g.keys.release(fn("fire"));
    CHECK(g.given == "-Space ");
}

TEST_CASE("flight controls: the first joystick flies as it always did, its hat looks round")
{
    Game g;
    FlightControls f(g.controls, {});
    std::array<data::DeviceState, 1> d{stick()};

    d[0].axes = {1000, -2000, 32767, 4};
    f.refresh(d, 0, true, true, g.keys);
    CHECK(f.device() == sim::JoystickDevice{true, true, true});

    const sim::JoystickReading now = sim::joystickReadingOf(std::span<const int16_t>(d[0].axes).first(4), 0, {});

    CHECK(f.reading() == now);
    CHECK(f.takeNews().size() == 1);
    CHECK(g.given.empty());

    d[0].pressed = 1;
    d[0].hats[0] = data::kHatUp;
    f.refresh(d, 1000, true, true, g.keys);
    CHECK(f.moved());
    CHECK(g.given == "+Space +Num8 ");
    CHECK(f.reading() == now); // the buttons are keys
    g.given.clear();
    f.refresh(d, 200000, true, true, g.keys);
    CHECK(g.given.empty());
    f.refresh(d, 1000 + FlightControls::kAgainFirstUs, true, true, g.keys);
    CHECK(g.given == "*Num8 ");
    f.refresh(d, 1000 + FlightControls::kAgainFirstUs + FlightControls::kAgainUs, true, true, g.keys);
    CHECK(g.given == "*Num8 *Num8 ");
    g.given.clear();

    // Taken away: what it held is let go.
    f.refresh({}, 2000000, true, true, g.keys);
    CHECK(g.given == "-Space -Num8 ");
    CHECK_FALSE(f.anyAxis());
    CHECK(f.takeNews().size() == 1);
}

TEST_CASE("flight controls: a button held since before, or for a page, does nothing until it is pressed anew")
{
    Game g;
    FlightControls f(g.controls, {});
    std::array<data::DeviceState, 1> d{stick()};

    d[0].pressed = 1;
    f.refresh(d, 0, true, true, g.keys);
    f.refresh(d, 10, true, true, g.keys);
    CHECK(g.given.empty());
    d[0].pressed = 0;
    f.refresh(d, 20, true, true, g.keys);
    d[0].pressed = 1;
    f.refresh(d, 30, false, true, g.keys); // the page's
    f.refresh(d, 40, true, true, g.keys);
    CHECK(g.given.empty());
    d[0].pressed = 0;
    f.refresh(d, 50, true, true, g.keys);
    d[0].pressed = 1;
    f.refresh(d, 60, true, true, g.keys);
    CHECK(g.given == "+Space ");
    d[0].pressed = 0;
    f.refresh(d, 70, false, true, g.keys); // let go goes through
    CHECK(g.given == "+Space -Space ");
}

TEST_CASE("flight controls: the window left, what a device holds is let go in the game and waits to be pressed anew")
{
    Game g;
    data::DeviceProfile own;

    own.id = stick(1).id;
    REQUIRE(own.bind(control("button1"), fn("fire")));
    REQUIRE(own.bind(control("button2"), fn("trim-forward")));
    REQUIRE(g.controls.keep(own));

    std::array<data::DeviceState, 1> d{stick(1)};
    FlightControls f(g.controls, {});

    f.refresh(d, 0, true, true, g.keys);
    d[0].pressed = 3;
    f.refresh(d, 1, true, true, g.keys);
    CHECK(g.given == "+Space +Ctrl +Semicolon ");

    // (The system tells nothing of a device's buttons when the window is left, as it does of the keyboard's keys.)
    g.given.clear();
    f.letGo(g.keys);
    g.keys.clear();
    CHECK(g.given == "-Ctrl -Space +Ctrl +Semicolon -Semicolon -Ctrl ");

    // Still held, and let go later: nothing; pressed anew: the function again.
    g.given.clear();
    f.refresh(d, 2, true, true, g.keys);
    d[0].pressed = 0;
    f.refresh(d, 3, true, true, g.keys);
    CHECK(g.given.empty());
    d[0].pressed = 1;
    f.refresh(d, 4, true, true, g.keys);
    CHECK(g.given == "+Space ");
}

TEST_CASE("flight controls: assigned anew in the flight, nothing stays held and the axes wait in their middle")
{
    Game g;
    FlightControls f(g.controls, {});
    std::array<data::DeviceState, 1> d{stick()};

    d[0].axes = {20000, -20000, 8000, 9000};
    f.refresh(d, 0, true, true, g.keys);
    CHECK(f.takeNews().size() == 1);

    const sim::JoystickReading before = f.reading();

    d[0].pressed = 1;
    f.refresh(d, 10, true, true, g.keys);
    CHECK(g.given == "+Space ");

    // The page: the stick and the rudder in the middle, the throttle as it was, whatever is moved.
    f.setAside(true);
    d[0].axes = {-30000, 30000, -30000, -30000};
    f.refresh(d, 20, false, true, g.keys);
    CHECK_FALSE(f.moved());
    CHECK(f.reading().x == data::kJoystickReadingCentre);
    CHECK(f.reading().y == data::kJoystickReadingCentre);
    CHECK(f.reading().rudder == data::kJoystickReadingCentre);
    CHECK(f.reading().throttle == before.throttle);

    // The button is another function's, the throttle nobody's.
    data::DeviceProfile profile;

    profile.id = d[0].id;
    profile.setName("Stick");
    REQUIRE(profile.bind(control("axis1"), data::kAxisRoll, {}));
    REQUIRE(profile.bind(control("axis2"), data::kAxisPitch, {}));
    REQUIRE(profile.bind(control("button1"), fn("gear"), {}));
    REQUIRE(g.controls.keep(profile));
    f.changed();
    g.given.clear();
    f.refresh(d, 30, false, true, g.keys);
    CHECK(g.given == "-Space ");
    f.setAside(false);
    f.refresh(d, 40, true, true, g.keys);
    CHECK(g.given == "-Space "); // still held since the page
    CHECK(f.reading().x < data::kJoystickReadingCentre);
    CHECK(f.reading().rudder == data::kJoystickReadingCentre);
    CHECK(f.reading().throttle == before.throttle);
    CHECK(f.takeNews().empty());
    d[0].pressed = 0;
    f.refresh(d, 50, true, true, g.keys);
    d[0].pressed = 1;
    f.refresh(d, 60, true, true, g.keys);
    CHECK(g.given == "-Space +G ");
}

TEST_CASE("flight controls: a stick, a lever and pedals of three devices are one joystick")
{
    Game g;
    data::DeviceProfile lever;

    lever.id = stick(2).id;
    REQUIRE(lever.bind(control("axis1"), data::kAxisThrottle));
    REQUIRE(g.controls.keep(lever));

    data::DeviceProfile pedals;

    pedals.id = stick(3).id;

    data::AxisTuning reversed;

    reversed.reversed = true;
    REQUIRE(pedals.bind(control("axis3"), data::kAxisRudder, reversed));
    REQUIRE(g.controls.keep(pedals));

    std::array<data::DeviceState, 3> d{stick(2), stick(3), stick(1)};

    d[0].axes[0] = -32768;
    d[1].axes[2] = 32767;

    FlightControls f(g.controls, {});

    f.refresh(d, 0, true, true, g.keys);
    CHECK(f.device() == sim::JoystickDevice{true, true, true});
    CHECK(f.reading().throttle == 0);
    CHECK(f.reading().rudder == 0);

    // The usual joystick has a throttle and a rudder too: the one a hand moved last counts.
    d[2].axes[2] = 32767;
    f.refresh(d, 1, true, true, g.keys);
    CHECK(f.reading().throttle == 0x3FFF);
    d[0].axes[0] = 0;
    f.refresh(d, 2, true, true, g.keys);
    CHECK(f.reading().throttle == 0x2000);

    // The lever alone: no stick.
    f.refresh(std::span(d).first(1), 3, true, true, g.keys);
    CHECK(f.device() == sim::JoystickDevice{false, true, false});
}

TEST_CASE("flight controls: an axis not squared says so to the simulation, a change of it at once")
{
    Game g;
    data::DeviceProfile own;

    own.id = stick(1).id;

    data::AxisTuning straight;

    straight.linear = true;
    REQUIRE(own.bind(control("axis1"), data::kAxisRoll, straight));
    REQUIRE(own.bind(control("axis2"), data::kAxisPitch));
    REQUIRE(own.bind(control("axis3"), data::kAxisRudder, straight));
    REQUIRE(g.controls.keep(own));

    std::array<data::DeviceState, 1> d{stick(1)};
    FlightControls f(g.controls, {});

    f.refresh(d, 0, true, true, g.keys);
    CHECK(f.reading().linear == (data::kJoystickAxisX | data::kJoystickAxisRudder));

    // The virtual joystick beside a stick without a rudder: its own rudder is squared.
    const scene::VirtualStick virtualStick;

    CHECK(app::virtualReading(virtualStick, &f.reading(), {true, false, false}).linear == data::kJoystickAxisX);
    CHECK(app::virtualReading(virtualStick, nullptr, {}).linear == 0);

    REQUIRE(own.bind(control("axis1"), data::kAxisRoll));
    REQUIRE(g.controls.keep(own));
    f.changed();
    f.refresh(d, 1, true, true, g.keys);
    CHECK(f.reading().linear == data::kJoystickAxisRudder);
}

TEST_CASE("flight controls: what is assigned of a gamepad leaves its layout")
{
    Game g;
    data::DeviceProfile pad;

    pad.id = {0x045E, 0x02A1, 0, true};
    REQUIRE(pad.bind(control("button2"), fn("gear")));
    REQUIRE(pad.bind(control("axis5+"), fn("wheel-brakes")));
    REQUIRE(g.controls.keep(pad));

    std::array<data::DeviceState, 1> d{};

    d[0].id = pad.id;
    d[0].axisCount = 6;
    d[0].buttonCount = 14;

    FlightControls f(g.controls, {});

    f.refresh(d, 0, true, true, g.keys);
    CHECK(f.padButtons() == 2);
    CHECK(f.padAxes() == 1u << 4);
    CHECK_FALSE(f.anyAxis());
    d[0].pressed = 3;
    d[0].axes[4] = 32767;
    f.refresh(d, 1, true, false, g.keys); // a pad also where the joysticks are not read
    CHECK(g.given == "+G +W ");
    CHECK_FALSE(f.moved());
}

TEST_CASE("flight controls: a gamepad's assigned stick is no joystick: it lies over the pad's own virtual one")
{
    Game g;
    data::DeviceProfile pad;

    pad.id = {0x045E, 0x02A1, 0, true};

    data::AxisTuning reversed;

    reversed.reversed = true;
    REQUIRE(pad.bind(control("axis1"), data::kAxisRoll));
    REQUIRE(pad.bind(control("axis2"), data::kAxisPitch, reversed));
    REQUIRE(g.controls.keep(pad));

    data::DeviceProfile real;

    real.id = stick(1).id;
    REQUIRE(real.bind(control("axis1"), data::kAxisRoll));
    REQUIRE(real.bind(control("axis2"), data::kAxisPitch));
    REQUIRE(real.bind(control("axis3"), data::kAxisThrottle));
    REQUIRE(real.bind(control("axis4"), data::kAxisRudder));
    REQUIRE(g.controls.keep(real));

    std::array<data::DeviceState, 2> d{};

    d[0].id = pad.id;
    d[0].axisCount = 6;
    d[0].buttonCount = 14;
    d[0].axes[1] = 32767;
    d[1] = stick(1);

    FlightControls f(g.controls, {});

    f.refresh(std::span(d).first(1), 0, true, true, g.keys);
    CHECK(f.device() == sim::JoystickDevice{true, false, false});
    CHECK(f.padDevice() == sim::JoystickDevice{true, false, false});
    CHECK_FALSE(f.stick());
    CHECK_FALSE(f.moved());

    // Over the virtual joystick: the stick the pad's assigned one, tuned; the throttle and the rudder the virtual
    // one's.
    scene::VirtualStick own;

    own.setThrottle(0x400);

    const sim::JoystickReading flown = app::virtualReading(own, &f.reading(), f.device());

    CHECK(flown.y == 0);
    CHECK(flown.x == data::kJoystickReadingCentre);
    CHECK(flown.throttle == own.reading().throttle);
    CHECK(flown.throttle != f.reading().throttle);

    // A real joystick beside it: that one is the flight's. While the pad's own layout flies in its place, what the
    // pad has assigned stays, the joystick's own axes do not.
    d[1].axes[2] = 32767;
    f.refresh(d, 1, true, true, g.keys);
    CHECK(f.stick());
    CHECK(f.device() == sim::JoystickDevice{true, true, true});
    CHECK(f.padDevice() == sim::JoystickDevice{true, false, false});

    const sim::JoystickReading over = app::virtualReading(own, &f.reading(), f.padDevice());

    CHECK(over.y == 0);
    CHECK(over.throttle == own.reading().throttle);
}

TEST_CASE("flight controls: a script's joystick")
{
    std::vector<app::DeviceEntry> entries;
    std::string wrong;

    REQUIRE(app::readDeviceScript("button5@10+3,hat1-up@11,axis1@0=-50+100", entries, wrong));
    REQUIRE(entries.size() == 3);

    data::DeviceState d = app::scriptedDevice(entries, 11);

    CHECK(d.pressed == 1u << 4);
    CHECK(d.hats[0] == data::kHatUp);
    CHECK(d.axes[0] == -16383);
    d = app::scriptedDevice(entries, 13);
    CHECK(d.pressed == 0);
    CHECK(d.hats[0] == 0);

    for (const char* const bad :
         {"button17@1", "button1", "button1@x", "button1@1=5", "hat2-up@1", "axis1@1=200", "a@1"})
    {
        CAPTURE(bad);
        CHECK_FALSE(app::readDeviceScript(bad, entries, wrong));
        CHECK(wrong == bad);
    }
}
