// The joystick without the game: its calibration's file (data), an axis's deflection on values worked out by hand, the
// reader each step (the buttons' table, the stick round the trims, the rudder and the throttle by the joystick or by
// their keys), the centring, the reader's choice, a device's axes made the original's readings, the joystick script;
// every platform (.claude/docs/sim.md "The joystick", "Tests").
#include "data/JoystickCalibration.h"
#include "data/Settings.h"
#include "data/TraceKeys.h"
#include "sim/Input.h"
#include "sim/Joystick.h"

#include "unit/Test.h"

#include <array>
#include <cstdint>

using namespace reborn;
using namespace reborn::sim;

namespace
{
// A calibration as the original's editor writes one for a 14-bit stick and an 8-bit rudder and throttle.
data::JoystickCalibration calibration()
{
    data::JoystickCalibration c = data::defaultJoystickCalibration();

    c.x = {8192, 0, 200, 16383};
    c.y = {8192, 0, 150, 16383};
    c.rudder = {128, 0, 40, 255};
    c.throttlePairs = 2;
    c.throttle = {20, 0x1000, 250, 0, 0, 0, 0, 0, 0, 0, 0, 0};

    return c;
}

PlayerInput joystickInput(const data::JoystickCalibration& c, const JoystickReading& start,
                          const JoystickDevice& device = {true, true, true})
{
    PlayerInput input;

    input.joystick = start;
    input.selectReader({true, device, c});

    return input;
}
} // namespace

TEST_CASE("joystick: the calibration's 86 bytes read and written; another size refused; the default")
{
    const data::JoystickCalibration c = calibration();
    const auto bytes = data::joystickCalibrationBytes(c);

    CHECK(bytes.size() == 86);
    CHECK(bytes[1] == 0x0F);
    CHECK(bytes[0x22] == 0x00);
    CHECK(bytes[0x23] == 0x20); // x's centre 8192
    CHECK(bytes[0x3C] == 2);    // the throttle's pairs

    const auto read = data::readJoystickCalibration(bytes);

    REQUIRE(read.has_value());
    CHECK(*read == c);
    CHECK_FALSE(data::readJoystickCalibration(std::span<const uint8_t>(bytes).first(85)).has_value());

    std::array<uint8_t, 87> longer{};

    for (size_t i = 0; i < bytes.size(); ++i)
        longer[i] = bytes[i];

    CHECK_FALSE(data::readJoystickCalibration(longer).has_value());

    const data::JoystickCalibration d = data::defaultJoystickCalibration();

    CHECK(d.axes == 0x0F);
    CHECK(d.buttons[0] == 0);
    CHECK(d.buttons[1] == 0x1);
    CHECK(d.buttons[2] == 0x2);
    CHECK(d.buttons[4] == 0x100);
    CHECK(d.buttons[8] == 0x200);
    CHECK(d.buttons[15] == 0x303);
    CHECK(d.x == data::JoystickAxisCalibration{0x2000, 0, 0, 0x3FFF});
    CHECK(d.throttle[0] == 0);
    CHECK(d.throttle[1] == 0x1000);
    CHECK(d.throttle[2] == 0x3FFF);
    CHECK(d.throttle[3] == 0);
}

TEST_CASE("joystick: su27.ini's option to fly with the joystick, the block's byte 0x34")
{
    std::array<uint8_t, 8 + data::kSettingsBlock + data::kSettingsNetwork + 5> file{};

    file[0] = 'S';
    file[1] = 'U';
    file[2] = '2';
    file[3] = '7';
    file[4] = 0x0A;
    file[5] = 0x01;
    CHECK_FALSE(data::readSettings(file).flyWithJoystick);
    file[8 + 0x34] = 1;
    CHECK(data::readSettings(file).read);
    CHECK(data::readSettings(file).flyWithJoystick);
    file[4] = 0x0B; // another version: the block does not count
    CHECK_FALSE(data::readSettings(file).flyWithJoystick);
}

TEST_CASE("joystick: an axis's deflection, squared, past the dead zone, held at the ends")
{
    const JoystickAxis axis = joystickAxis({8192, 0, 192, 16384}); // below 8000, above 8192

    CHECK(axis.below == 8000);
    CHECK(axis.above == 8192);
    CHECK(joystickDeflection(axis, 8192) == 0);

    // Half way up: (4096 << 12) / 8192 = 2048, doubled 4096, squared >> 14 = 1024.
    CHECK(joystickDeflection(axis, 8192 + 4096) == 0x400);
    CHECK(joystickDeflection(axis, 16384) == 0x1000);
    CHECK(joystickDeflection(axis, 20000) == 0x1000);

    // Half way down: (4000 << 12) / 8000 = 2048: -1024.
    CHECK(joystickDeflection(axis, 8192 - 4000) == -0x400);
    CHECK(joystickDeflection(axis, 0) == -0x1000);

    // A step of one: (1 << 12) / 8192 = 0.
    CHECK(joystickDeflection(axis, 8193) == 0);
    CHECK(joystickDeflection(axis, 8194) == 0);       // 1 doubled 2, squared >> 14 = 0
    CHECK(joystickDeflection(axis, 8192 + 64) == 0);  // 32 doubled 64: 4096 >> 14 = 0
    CHECK(joystickDeflection(axis, 8192 + 128) == 1); // 64, 128: 16384 >> 14 = 1

    JoystickAxis dead = axis;

    dead.deadZone = 100;
    CHECK(joystickDeflection(dead, 8192 + 100) == 0);
    CHECK(joystickDeflection(dead, 8192 - 100) == 0);
    CHECK(joystickDeflection(dead, 8192 + 100 + 4096) == 0x400);
    CHECK(joystickDeflection(dead, 8192 - 100 - 4000) == -0x400);

    // No distance above: every reading above the centre the whole.
    JoystickAxis flat = axis;

    flat.above = 0;
    CHECK(joystickDeflection(flat, 8193) == 0x1000);
}

TEST_CASE("joystick: an axis not squared: its share of the way itself, the dead zone and the ends the same")
{
    const JoystickAxis axis = joystickAxis({8192, 0, 192, 16384}); // below 8000, above 8192

    CHECK(joystickDeflection(axis, 8192, true) == 0);
    CHECK(joystickDeflection(axis, 8192 + 4096, true) == 0x800);
    CHECK(joystickDeflection(axis, 8192 - 4000, true) == -0x800);
    CHECK(joystickDeflection(axis, 8194, true) == 1);
    CHECK(joystickDeflection(axis, 16384, true) == 0x1000);
    CHECK(joystickDeflection(axis, 20000, true) == 0x1000);
    CHECK(joystickDeflection(axis, 0, true) == -0x1000);

    JoystickAxis dead = axis;

    dead.deadZone = 100;
    CHECK(joystickDeflection(dead, 8192 + 100, true) == 0);
    CHECK(joystickDeflection(dead, 8192 - 100 - 4000, true) == -0x800);

    // The reader: each axis as its bit says, from the step it says it, about the centre taken at the start.
    PlayerInput input = joystickInput(calibration(), {8000, 8000, 120, 255, 0});

    input.joystick = {8000 + 4096, 8000 + 4096, 120, 255, 0};
    input.readJoystick();

    const int16_t squared = input.roll;

    CHECK(squared < 0);
    CHECK(input.pitch == squared);
    input.joystick.linear = data::kJoystickAxisX;
    input.readJoystick();
    CHECK(input.roll == -joystickDeflection(input.joystickX, 8000 + 4096, true));
    CHECK(input.roll < squared);
    CHECK(input.pitch == squared);
    input.joystick.linear = 0;
    input.readJoystick();
    CHECK(input.roll == squared);
}

TEST_CASE("joystick: the reader: the stick round the trims, the rudder, the throttle by its table, the buttons")
{
    const data::JoystickCalibration c = calibration();
    PlayerInput input = joystickInput(c, {8000, 8300, 120, 255, 0});

    // Centred where the stick was: the centres the reading, the distances the file's.
    CHECK(input.joystickReads);
    CHECK(input.joystickX.centre == 8000);
    CHECK(input.joystickX.below == 8192 - 200);
    CHECK(input.joystickY.centre == 8300);
    CHECK(input.joystickRudder.centre == 120);
    input.trimRoll = 0x100;
    input.trimPitch = -0x80;
    input.trimRudder = 0x40;
    input.joystick = {8000 + 4096, 8300, 120, 20, 0};
    input.readJoystick();

    // Right: a deflection of (4096 << 12) / 8191 = 2048, 1024; the roll the trim minus it.
    CHECK(input.roll == 0x100 - 0x400);
    CHECK(input.pitch == -0x80);
    CHECK(input.rudder == 0x40);
    CHECK(input.throttle == 0x1000);
    input.joystick = {8000, 8300 + 8191, 120 - 88, 255, 0}; // each at its end
    input.readJoystick();
    CHECK(input.roll == 0x100);
    CHECK(input.pitch == -0x80 - 0x1000); // pulled back: the nose up
    CHECK(input.rudder == 0x40 + 0x1000);
    CHECK(input.throttle == 0);
    input.joystick.throttle = 139; // the line between 20 and 250
    input.readJoystick();
    CHECK(input.throttle == (0 - 0x1000) * (139 - 20) / (250 - 20) + 0x1000);

    // The buttons by the table: a button's bit on while held; the keys' own bits kept but those it let go.
    input.buttons = 0x10; // the lock key held
    input.joystick.buttons = 0x1 | 0x4;
    input.readJoystick();
    CHECK(input.buttons == (0x10 | 0x1 | 0x100));
    CHECK(input.joystickButtons == (0x1 | 0x100));
    input.joystick.buttons = 0x4;
    input.readJoystick();
    CHECK(input.buttons == (0x10 | 0x100));
    input.buttons |= 0x1; // Space held: the joystick's buttons unchanged leave it
    input.readJoystick();
    CHECK(input.buttons == (0x10 | 0x100 | 0x1));
    input.joystick.buttons = 0x0;
    input.readJoystick();
    CHECK(input.buttons == (0x10 | 0x1));

    // Through updateTrims: the buttons that changed copied into the keys pressed.
    input.keys = 0;
    input.buttonsCopied = 0x10;
    input.joystick.buttons = 0x8;
    input.updateTrims();
    CHECK((input.keys & 0x200) != 0);
}

TEST_CASE("joystick: without the rudder's or the throttle's axis in the calibration their keys move them")
{
    data::JoystickCalibration c = calibration();

    c.axes = data::kJoystickAxisX | data::kJoystickAxisY;

    PlayerInput input = joystickInput(c, {8192, 8192, 128, 100, 0});

    input.heldControls = kHeldRudderLeft | kHeldThrottleUp;
    input.throttle = 0x100;
    input.readJoystick();
    CHECK(input.rudder == 0x80);
    CHECK(input.throttle == 0x120);

    // The keyboard's pitch keys do nothing with the joystick's reader.
    input.heldControls = kHeldUp;
    input.readJoystick();
    CHECK(input.pitch == 0);
    CHECK(input.pitchStep == PlayerInput::kInitialPitchStep);
}

TEST_CASE("joystick: this program's own calibration reads only the axes the device has: the keys move the others")
{
    const data::JoystickCalibration whole = data::defaultJoystickCalibration();

    CHECK(joystickCalibrationFor({true, true, true}).axes == whole.axes);
    CHECK(joystickCalibrationFor({true, true, true}).throttle == whole.throttle);

    const uint8_t stick = data::kJoystickAxisX | data::kJoystickAxisY;

    CHECK(joystickCalibrationFor({true, false, true}).axes == (stick | data::kJoystickAxisRudder));
    CHECK(joystickCalibrationFor({true, true, false}).axes == (stick | data::kJoystickAxisThrottle));

    // A stick of two axes: the throttle stays where it is and its keys move it, as the rudder's do.
    const JoystickDevice two{true, false, false};
    PlayerInput input = joystickInput(joystickCalibrationFor(two), {0x2000, 0x2000, 0, 0, 0}, two);

    input.throttle = 0x100;
    input.readJoystick();
    CHECK(input.throttle == 0x100);
    input.heldControls = kHeldRudderLeft | kHeldThrottleUp;
    input.readJoystick();
    CHECK(input.throttle == 0x120);
    CHECK(input.rudder == 0x80);
}

TEST_CASE("joystick: a device without a throttle reads 0 there: the table's first value (the original's)")
{
    const data::JoystickCalibration c = calibration();
    PlayerInput input = joystickInput(c, {8192, 8192, 128, 200, 0}, {true, false, false});

    input.joystick = {8192, 8192, 200, 200, 0};
    input.readJoystick();
    CHECK(input.throttle == 0x1000);         // the reading 0 at or below the table's first
    CHECK(input.joystickRudder.centre == 0); // centred at 0
    CHECK(input.rudder == 0);                // the reading 0 at its centre
}

TEST_CASE("joystick: Ctrl+C centres it where it is and clears the trims; the keyboard's reader only the trims")
{
    const data::JoystickCalibration c = calibration();
    PlayerInput input = joystickInput(c, {8192, 8192, 128, 255, 0});

    input.trimRoll = 0x200;
    input.joystick = {9000, 7000, 100, 30, 0};
    input.centreJoystick();
    CHECK(input.trimRoll == 0);
    CHECK(input.joystickX.centre == 9000);
    CHECK(input.joystickY.centre == 7000);
    CHECK(input.joystickRudder.centre == 100);
    CHECK(input.joystickX.below == 8192 - 200);
    input.readJoystick();
    CHECK(input.roll == 0);
    CHECK(input.pitch == 0);
    CHECK(input.rudder == 0);

    PlayerInput keyboard;

    keyboard.trimPitch = 0x40;
    keyboard.joystick = {1, 2, 3, 4, 0};
    keyboard.centreJoystick();
    CHECK(keyboard.trimPitch == 0);
    CHECK(keyboard.joystickX.centre == 0);
}

TEST_CASE("joystick: the reader chosen: the keyboard's unless the setup selects the joystick")
{
    PlayerInput input;

    input.selectReader({});
    CHECK_FALSE(input.joystickReads);
    input.heldControls = kHeldLeft;
    input.updateTrims();
    CHECK(input.roll == 0x80); // the keyboard's
    input.joystick = {0x2000, 0x2000, 0x2000, 0x3FFF, 0};
    input.selectReader({true, {true, true, true}, data::defaultJoystickCalibration()});
    CHECK(input.joystickReads);
    input.updateTrims();
    CHECK(input.roll == 0);
    CHECK(input.throttle == 0);
}

TEST_CASE("joystick: a device's axes made the original's readings by the map")
{
    const JoystickAxisMap map{};

    CHECK(joystickDeviceOf(2, map) == JoystickDevice{true, false, false});
    CHECK(joystickDeviceOf(3, map) == JoystickDevice{true, true, false});
    CHECK(joystickDeviceOf(4, map) == JoystickDevice{true, true, true});
    CHECK_FALSE(joystickDeviceOf(1, map).present);

    const JoystickAxisMap none{0, 1, -1, -1};

    CHECK(joystickDeviceOf(6, none) == JoystickDevice{true, false, false});

    const std::array<int16_t, 4> axes{-32768, 32767, 0, -1};
    const JoystickReading reading = joystickReadingOf(axes, 0x35, map);

    CHECK(reading.x == 0);
    CHECK(reading.y == 0x3FFF);
    CHECK(reading.throttle == 0x2000);
    CHECK(reading.rudder == 0x1FFF);
    CHECK(reading.buttons == 0x5);

    const JoystickReading swapped = joystickReadingOf(axes, 0, JoystickAxisMap{1, 0, 3, 2});

    CHECK(swapped.x == 0x3FFF);
    CHECK(swapped.throttle == 0x1FFF);
    CHECK(joystickReadingOf(std::span<const int16_t>(axes).first(2), 0, map).throttle == 0);
}

TEST_CASE("joystick: an axis turned round reads the highest at the device's lowest, the middle mirrored")
{
    const std::array<int16_t, 4> axes{-32768, 32767, 0, -1};
    const JoystickAxisMap all{0, 1, 2, 3, true, true, true, true};
    const JoystickReading inverted = joystickReadingOf(axes, 0x3, all);

    CHECK(inverted.x == 0x3FFF);
    CHECK(inverted.y == 0);
    CHECK(inverted.throttle == 0x1FFF);
    CHECK(inverted.rudder == 0x2000);
    CHECK(inverted.buttons == 0x3);

    // Each one by its own: the other three as they are.
    const JoystickReading straight = joystickReadingOf(axes, 0, JoystickAxisMap{});
    const JoystickReading throttle = joystickReadingOf(axes, 0, JoystickAxisMap{0, 1, 2, 3, false, false, true, false});

    CHECK(throttle.x == straight.x);
    CHECK(throttle.y == straight.y);
    CHECK(throttle.rudder == straight.rudder);
    CHECK(throttle.throttle == data::kJoystickReadingMost - straight.throttle);

    // Every reading of the device mirrored: the two ends swapped, a step either way the same step back.
    for (int32_t value = -32768; value <= 32767; value += 257)
    {
        const std::array<int16_t, 1> one{static_cast<int16_t>(value)};
        const JoystickAxisMap map{0, -1, -1, -1, true};

        CHECK(joystickReadingOf(one, 0, map).x ==
              data::kJoystickReadingMost - joystickReadingOf(one, 0, JoystickAxisMap{0, -1, -1, -1}).x);
    }

    // An axis the device has not reads 0 turned round or not; the map's axis turned round follows the axis it names.
    CHECK(joystickReadingOf(std::span<const int16_t>(axes).first(2), 0, all).throttle == 0);

    const JoystickReading swapped = joystickReadingOf(axes, 0, JoystickAxisMap{1, 0, 3, 2, true, false, false, false});

    CHECK(swapped.x == 0);
    CHECK(swapped.y == 0);
}

TEST_CASE("joystick: the script of readings and the trace's names")
{
    std::array<data::ScriptedJoystick, 8> out{};
    size_t badAt = 0;
    const auto count = data::parseJoystickScript("x=100@5,Y=16383@0,buttons=3@5,throttle=0@2", out, badAt);

    REQUIRE(count.has_value());
    CHECK(*count == 4);
    CHECK(out[0].step == 0);
    CHECK(out[0].input == data::JoystickInput::Y);
    CHECK(out[1].input == data::JoystickInput::Throttle);
    CHECK(out[2].input == data::JoystickInput::X);
    CHECK(out[2].value == 100);
    CHECK(out[3].input == data::JoystickInput::Buttons);
    CHECK_FALSE(data::parseJoystickScript("buttons=16@0", out, badAt).has_value());
    CHECK(data::parseJoystickScript("linear=7@0", out, badAt).has_value());
    CHECK_FALSE(data::parseJoystickScript("linear=8@0", out, badAt).has_value());
    CHECK(data::traceJoystickInput("joy.linear") == data::JoystickInput::Linear);
    CHECK_FALSE(data::parseJoystickScript("x=32768@0", out, badAt).has_value());
    CHECK_FALSE(data::parseJoystickScript("x=1@0,z=1@0", out, badAt).has_value());
    CHECK(badAt == 6);
    CHECK_FALSE(data::parseJoystickScript("x@1=0", out, badAt).has_value());
    CHECK(data::traceJoystickName(data::JoystickInput::Rudder) == "joy.rudder");
    CHECK(data::traceJoystickInput("joy.buttons") == data::JoystickInput::Buttons);
    CHECK_FALSE(data::traceJoystickInput("joy.z").has_value());
}
