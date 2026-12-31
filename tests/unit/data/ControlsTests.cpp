// data's controls (controls.md): the table of the functions, the keys and devices assigned, an axis's tuning, the file
// written and read back and read leniently; every platform.
#include "data/Controls.h"
#include "sim/Joystick.h"

#include "unit/Test.h"

#include <array>
#include <string_view>

using namespace reborn::data;

namespace
{
constexpr KeyChord key(uint16_t place, uint8_t with = 0)
{
    return {place, with};
}

uint8_t fn(std::string_view id)
{
    const uint8_t function = controlFunctionOf(id);

    REQUIRE(function != kNoFunction);

    return function;
}

DeviceControl control(std::string_view name)
{
    const DeviceControl read = deviceControlOf(name);

    REQUIRE(read.kind != DeviceControl::Kind::None);

    return read;
}

DeviceState stick(uint16_t vendor = 0x1234, uint16_t product = 0x5678)
{
    DeviceState d;

    d.id = {vendor, product, 0, false};
    d.name = "Stick of the test";
    d.axisCount = 4;
    d.buttonCount = 16;
    d.hatCount = 1;

    return d;
}

std::array<char, kMaxControlsText> file;

std::string_view written(const Controls& controls)
{
    const size_t length = writeControls(controls, file);

    REQUIRE(length != 0);

    return {file.data(), length};
}
} // namespace

TEST_CASE("controls: every function once, each with its own key and no key twice")
{
    const auto functions = controlFunctions();

    for (size_t i = 0; i < functions.size(); ++i)
    {
        CAPTURE(i);
        CHECK(controlFunctionOf(functions[i].id) == i);
        CHECK_FALSE(functions[i].name.empty());
        CHECK((functions[i].group == ControlGroup::Axes) == (i < kAxisFunctions));
        CHECK((functions[i].gives.place == 0) == (i < kAxisFunctions));
        CHECK(functions[i].usual[0] == functions[i].gives);

        for (const KeyChord& chord : functions[i].usual)
        {
            if (chord.place != 0)
            {
                CHECK(Controls().keyFunction(chord) == i);
            }
        }
    }

    CHECK(controlFunctionOf("GEAR") == controlFunctionOf("gear"));
    CHECK(controlFunctionOf("no-such") == kNoFunction);
}

TEST_CASE("controls: the names of keys and of a device's controls go there and back")
{
    std::array<char, 8> scratch{};

    for (uint16_t place = 1; place < 0x200; ++place)
    {
        CAPTURE(place);
        CHECK(keyPlaceOf(keyPlaceName(place, scratch)) == place);
    }

    CHECK(keyPlaceOf("numplus") == 0x4E);
    CHECK(keyPlaceOf("nothing") == 0);
    CHECK(keyPlaceOf("0x300") == 0);

    std::array<char, 16> name{};

    for (const std::string_view text : {"button1", "button64", "hat1-up", "hat4-right", "hat1-down", "hat2-left",
                                        "axis1", "axis16", "axis3+", "axis3-"})
    {
        CHECK(deviceControlName(control(text), name) == text);
    }

    for (const std::string_view text :
         {"button0", "button65", "button", "hat1", "hat5-up", "hat1-in", "axis17", "axis", "x"})
    {
        CHECK(deviceControlOf(text) == DeviceControl{});
    }
}

TEST_CASE("controls: a key given to a function is taken from the one that had it")
{
    Controls c;

    CHECK(c.setKey(fn("eject"), key(0x22), false) == fn("gear"));
    CHECK(c.keys[fn("gear")] == FunctionKeys{});
    CHECK(c.keys[fn("eject")] == FunctionKeys{key(0x22)});
    CHECK(c.keyFunction(key(0x12, kWithCtrl)) == kNoFunction);

    CHECK(c.setKey(fn("eject"), key(0x23), true) == fn("autopilot-altitude"));
    CHECK(c.setKey(fn("eject"), key(0x31), true) == kNoFunction);
    CHECK(c.keys[fn("eject")] == FunctionKeys{key(0x22), key(0x23), key(0x31)});
    c.setKey(fn("eject"), key(0x31, kWithShift), true); // no room: the oldest goes
    CHECK(c.keys[fn("eject")] == FunctionKeys{key(0x23), key(0x31), key(0x31, kWithShift)});
    CHECK(c.setKey(fn("eject"), key(0x31), true) == kNoFunction); // its own again
    CHECK(c.keys[fn("eject")] == FunctionKeys{key(0x23), key(0x31, kWithShift), key(0x31)});

    c.usualKeys(fn("gear"));
    CHECK(c.keyFunction(key(0x22)) == fn("gear"));
    c.usualKeys(fn("autopilot-altitude"));
    CHECK(c.keys[fn("eject")] == FunctionKeys{key(0x31, kWithShift), key(0x31)});
}

TEST_CASE("controls: an axis as the device gives it reads as before, to the last reading")
{
    const reborn::sim::JoystickAxisMap map;
    reborn::sim::JoystickAxisMap turned;

    turned.invertX = true;

    AxisTuning reversed;

    reversed.reversed = true;

    bool same = true;

    for (int32_t raw = -32768; raw <= 32767; ++raw)
    {
        const std::array<int16_t, 4> axes{static_cast<int16_t>(raw), 0, static_cast<int16_t>(raw), 0};
        const auto plain = reborn::sim::joystickReadingOf(axes, 0, map);

        same = same && tunedReading({}, axes[0], false) == plain.x && tunedReading({}, axes[0], true) == plain.throttle;
        same = same && tunedReading(reversed, axes[0], false) == reborn::sim::joystickReadingOf(axes, 0, turned).x;
    }

    CHECK(same);
}

TEST_CASE("controls: the dead zone, the range, the output and the curve")
{
    AxisTuning t;

    t.deadZone = 10;
    CHECK(tunedDeflection(t, 0.1) == doctest::Approx(0.0));
    CHECK(tunedDeflection(t, 0.55) == doctest::Approx(0.5));
    CHECK(tunedDeflection(t, 1.0) == doctest::Approx(1.0));
    CHECK(tunedReading(t, 3000, false) == 0x2000);
    CHECK(tunedReading(t, -3000, false) == 0x2000);
    CHECK(tunedReading(t, 32767, false) == 0x3FFF);
    CHECK(tunedReading(t, -32768, false) == 0);
    t = {};
    t.range = 50;
    CHECK(tunedDeflection(t, 0.25) == doctest::Approx(0.5));
    CHECK(tunedDeflection(t, 0.6) == doctest::Approx(1.0));
    t = {};
    t.output = 50;
    CHECK(tunedDeflection(t, 1.0) == doctest::Approx(0.5));
    CHECK(tunedReading(t, 32767, false) == 0x2000 + 0x1000);
    t = {};
    t.curve = 100;
    CHECK(tunedDeflection(t, 0.5) == doctest::Approx(0.125));
    t.curve = -100;
    CHECK(tunedDeflection(t, 0.5) == doctest::Approx(0.875));

    // Whatever the tuning, more of the way never gives less, and the readings stay in their range.
    bool rises = true;

    for (const int32_t curve : {-100, -30, 0, 40, 100})
    {
        for (const int32_t dead : {0, 7, 50})
        {
            for (const int32_t range : {10, 60, 100})
            {
                for (const bool lever : {false, true})
                {
                    AxisTuning any;

                    any.curve = static_cast<int8_t>(curve);
                    any.deadZone = static_cast<uint8_t>(dead);
                    any.range = static_cast<uint8_t>(range);

                    int32_t last = 0;

                    for (int32_t raw = -32768; raw <= 32767; raw += 37)
                    {
                        const int32_t now = tunedReading(any, static_cast<int16_t>(raw), lever);

                        rises = rises && now >= last && now <= 0x3FFF;
                        last = now;
                    }
                }
            }
        }
    }

    CHECK(rises);

    // The throttle has no middle: its dead zone lies at idle, the high end.
    t = {};
    t.deadZone = 10;
    CHECK(tunedReading(t, 32767, true) == 0x3FFF);
    CHECK(tunedReading(t, 28000, true) == 0x3FFF);
    CHECK(tunedReading(t, 0, true) < 0x2800);
    CHECK(tunedReading(t, -32768, true) == 0);
}

TEST_CASE("controls: the page's place of an axis is what the simulation has in the end")
{
    const auto calibration = reborn::data::defaultJoystickCalibration();
    const reborn::sim::JoystickAxis axis = reborn::sim::joystickAxis(calibration.x);
    AxisTuning tuned;

    tuned.deadZone = 5;
    tuned.curve = 40;
    tuned.output = 80;

    bool same = true;

    for (AxisTuning t : {AxisTuning{}, tuned})
    {
        for (const bool linear : {false, true})
        {
            t.linear = linear;

            for (int32_t raw = -32768; raw <= 32767; raw += 11)
            {
                const auto at = static_cast<int16_t>(raw);
                const double flown =
                    0.5 + reborn::sim::joystickDeflection(axis, tunedReading(t, at, false), linear) / 8192.0;
                const double off = flownPlace(t, at, false) - flown;

                same = same && off < 0.001 && off > -0.001;
            }
        }
    }

    CHECK(same);

    // Half the way: a quarter of the deflection, or a half of it. The throttle is never squared.
    AxisTuning straight;

    straight.linear = true;
    CHECK(flownPlace({}, 16384, false) == doctest::Approx(0.625).epsilon(0.001));
    CHECK(flownPlace(straight, 16384, false) == doctest::Approx(0.75).epsilon(0.001));
    CHECK(flownPlace({}, 0, true) == doctest::Approx(0.5).epsilon(0.001));
    CHECK(tunedReading(straight, 12345, false) == tunedReading({}, 12345, false));
}

TEST_CASE("controls: what is held on a device")
{
    DeviceState d = stick();

    d.pressed = 1u << 4;
    d.hats[0] = kHatUp | kHatRight;
    d.axes[2] = 30000;
    CHECK(deviceControlHeld(d, control("button5")));
    CHECK_FALSE(deviceControlHeld(d, control("button4")));
    CHECK(deviceControlHeld(d, control("hat1-up")));
    CHECK(deviceControlHeld(d, control("hat1-right")));
    CHECK_FALSE(deviceControlHeld(d, control("hat1-down")));
    CHECK_FALSE(deviceControlHeld(d, control("hat2-up")));
    CHECK(deviceControlHeld(d, control("axis3+")));
    CHECK_FALSE(deviceControlHeld(d, control("axis3-")));
    CHECK_FALSE(deviceControlHeld(d, control("axis3")));
}

TEST_CASE("controls: a joystick nobody assigned yet flies, the second one does not, a gamepad keeps its layout")
{
    std::array<DeviceProfile, 4> profiles;
    std::array<DeviceState, 3> devices{stick(), stick(0x044F, 0xB10A), stick(1, 2)};

    devices[2].id.gamepad = true;

    Controls c;
    UsualAxes axes;

    REQUIRE(connectedProfiles(c, devices, axes, profiles) == 3);
    CHECK(profiles[0].findFunction(kAxisThrottle)->control == control("axis3"));
    CHECK(profiles[0].find(control("button1"))->function == fn("fire"));
    CHECK(profiles[0].find(control("hat1-left"))->function == fn("look-left"));
    CHECK(profiles[1].count == 0);
    CHECK(profiles[2].count == 0);

    // The T.16000M's own order, unless the settings say another.
    REQUIRE(connectedProfiles(c, std::span(devices).subspan(1), axes, profiles) == 2);
    CHECK(profiles[0].findFunction(kAxisRudder)->control == control("axis3"));
    CHECK(profiles[0].findFunction(kAxisThrottle)->control == control("axis4"));
    axes.usual = false;
    axes.axes = {0, 1, 2, -1};
    axes.reversed[1] = true;
    REQUIRE(connectedProfiles(c, std::span(devices).subspan(1), axes, profiles) == 2);
    CHECK(profiles[0].findFunction(kAxisThrottle)->control == control("axis3"));
    CHECK(profiles[0].findFunction(kAxisRudder) == nullptr);
    CHECK(profiles[0].findFunction(kAxisPitch)->tuning.reversed);

    // The player's own second one flies: the first does nothing by itself.
    DeviceProfile own;

    own.id = devices[1].id;
    REQUIRE(own.bind(control("axis1"), kAxisRoll));
    REQUIRE(c.keep(own));
    REQUIRE(connectedProfiles(c, devices, axes, profiles) == 3);
    CHECK(profiles[0].count == 0);
    CHECK(profiles[1].count == 1);

    // Pedals of the player's own leave the first one flying.
    own.unbindFunction(kAxisRoll);
    REQUIRE(own.bind(control("axis1"), kAxisRudder));
    REQUIRE(c.keep(own));
    connectedProfiles(c, devices, axes, profiles);
    CHECK(profiles[0].findFunction(kAxisRoll) != nullptr);
}

TEST_CASE("controls: the file written and read back")
{
    Controls c;

    CHECK(written(c).find("\n[keyboard]\n") == std::string_view::npos);
    c.setKey(fn("eject"), key(0x22, kWithShift | kWithAlt), true);
    c.setKey(fn("fire"), key(0x1C), false);
    c.clearKeys(fn("jammer"));

    DeviceProfile d;

    d.id = {0x044F, 0xB10A, 1, false};
    d.setName("Thrustmaster T.16000M");

    AxisTuning tuning;

    tuning.reversed = true;
    tuning.deadZone = 5;
    tuning.curve = -20;
    tuning.range = 90;
    tuning.output = 80;

    AxisTuning straight;

    straight.linear = true;
    REQUIRE(d.bind(control("axis1"), kAxisRoll, straight));
    REQUIRE(d.bind(control("axis2"), kAxisPitch, tuning));
    REQUIRE(d.bind(control("button1"), fn("fire")));
    REQUIRE(d.bind(control("hat1-up"), fn("fire")));
    REQUIRE(c.keep(d));

    DeviceProfile pad;

    pad.id = {0x045E, 0x02A1, 0, true};
    REQUIRE(c.keep(pad)); // one with nothing assigned stays so

    const std::string_view text = written(c);

    CHECK(text.find("eject = Ctrl+E, Shift+Alt+G\n") != std::string_view::npos);
    CHECK(text.find("jammer = none\n") != std::string_view::npos);
    CHECK(text.find("[joystick 044f:b10a#2 Thrustmaster T.16000M]\n") != std::string_view::npos);
    CHECK(text.find("pitch = axis2 reverse dead-zone 5 curve -20 range 90 output 80\n") != std::string_view::npos);
    CHECK(text.find("roll = axis1 linear\n") != std::string_view::npos);
    CHECK(text.find("fire = button1, hat1-up\n") != std::string_view::npos);
    CHECK(text.find("[gamepad 045e:02a1]\n") != std::string_view::npos);

    Controls back;
    std::array<ControlsProblem, 4> problems;

    REQUIRE(readControls(text, back, problems) == 0);
    CHECK(back.keys == c.keys);
    REQUIRE(back.deviceCount == 2);
    CHECK(back.devices[0].id == d.id);
    CHECK(back.devices[0].nameText() == "Thrustmaster T.16000M");
    REQUIRE(back.devices[0].count == d.count);

    for (size_t i = 0; i < d.count; ++i)
    {
        CHECK(back.devices[0].bindings[i] == d.bindings[i]);
    }

    CHECK(back.devices[1].count == 0);
}

TEST_CASE("controls: a file read leniently")
{
    Controls c;
    std::array<ControlsProblem, 16> problems;
    const std::string_view text = "\xEF\xBB\xBF# mine\r\n"
                                  "[Keyboard]\r\n"
                                  "gear = n\r\n"
                                  "flaps = Ctrl + Shift + F9 , Wrong\r\n" // 4
                                  "nonsense = A\r\n"                      // 5
                                  "roll = A\r\n"                          // 6
                                  "[joystick 1:2 A stick]\r\n"
                                  "roll = axis1 curve 200\r\n" // 8
                                  "pitch = button1\r\n"        // 9
                                  "fire = axis2\r\n"           // 10
                                  "gun = button2 , axis3+\r\n"
                                  "[typewriter]\r\n" // 12
                                  "gun = button9\r\n"
                                  "[joystick 1:zz]\r\n"; // 14
    const size_t wrong = readControls(text, c, problems);

    REQUIRE(wrong == 8);

    constexpr std::array<uint32_t, 8> kLines{4, 5, 6, 8, 9, 10, 12, 14};

    for (size_t i = 0; i < kLines.size(); ++i)
    {
        CHECK(problems[i].line == kLines[i]);
    }

    CHECK(c.keys[fn("gear")] == FunctionKeys{key(0x31)});
    CHECK(c.keys[fn("flaps")] == FunctionKeys{key(0x43, kWithCtrl | kWithShift)});
    REQUIRE(c.deviceCount == 1);
    CHECK(c.devices[0].count == 2);
    CHECK(c.devices[0].find(control("axis3+"))->function == fn("gun"));
    CHECK(readControls("", c, problems) == 0);
    CHECK(c.keys == Controls().keys);
}
