// The joystick as the simulation reads it (.claude/docs/sim.md "The joystick"): the readings of its axes and buttons
// that a step sees, the device that answered at the flight's start, the calibration chosen for the flight, and an
// axis's deflection by its calibration (the original's arithmetic, in 16 bits as the original's).
#pragma once

#include "data/JoystickCalibration.h"

#include <cstdint>
#include <span>

namespace reborn::sim
{

// The joystick's readings as the original's platform gives them: the four axes in the joystick's own units
// (data::kJoystickReadingMost at most in this program), the four buttons' bits (bit 0 the first).
struct JoystickReading
{
    int16_t x = 0;
    int16_t y = 0;
    int16_t rudder = 0;   // the twist (the device's R axis)
    int16_t throttle = 0; // the slider (the device's Z axis)
    uint8_t buttons = 0;
    // The player's own choice (controls.md "The square"), none in the original: the axes (data::JoystickAxisBit: the
    // stick's two, the rudder) whose deflection is not squared.
    uint8_t linear = 0;

    bool operator==(const JoystickReading&) const = default;
};

// What answered at the flight's start: a joystick, and of its axes whether it has a throttle and a rudder (without
// one its reading is 0).
struct JoystickDevice
{
    bool present = false;
    bool throttle = false;
    bool rudder = false;

    bool operator==(const JoystickDevice&) const = default;
};

// Whether a joystick the program finds reads the controls: never, as the game's su27.ini says (the original's option
// to fly with the joystick), or whenever one answers.
enum class JoystickUse : uint8_t
{
    Off,
    Game,
    On,
};

// The flight's joystick, decided once before the load: `selected` when the joystick reads the controls (the original's
// rule: the option to fly with it, a calibration read whole, a joystick that answers), the device, the calibration.
struct JoystickSetup
{
    bool selected = false;
    JoystickDevice device;
    data::JoystickCalibration calibration;
};

// This program's own calibration for a device (the player has none): data::defaultJoystickCalibration, reading only
// the axes the device has, so that the keys move a rudder or a throttle it lacks.
data::JoystickCalibration joystickCalibrationFor(const JoystickDevice& device);

// An axis as the controls read it: the calibration's lowest and highest made the distances from the centre below and
// above it (16 bits).
struct JoystickAxis
{
    int16_t centre = 0;
    int16_t deadZone = 0;
    int16_t below = 0;
    int16_t above = 0;
};

JoystickAxis joystickAxis(const data::JoystickAxisCalibration& calibration);

// The axis's deflection at a reading: the reading's distance from the centre past the dead zone over the distance to
// the end on its side, squared, times 0x1000, with its sign (-0x1000..0x1000; 0 within the dead zone; the whole beyond
// the end). `linear`: not squared, this program's own (JoystickReading::linear).
int16_t joystickDeflection(const JoystickAxis& axis, int16_t reading, bool linear = false);

// The readings as the device gives them: an axis it has not reads 0, only the four buttons count.
JoystickReading joystickRead(const JoystickDevice& device, const JoystickReading& reading);

// A device as the platform gives it (sim.md "The joystick"): its axes each -32768..32767, its buttons' bits. Which of
// its axes are the original's stick across (x) and along (y), the throttle and the rudder (-1: none), and which of
// those four are turned round on this device (the setting joystick-invert).
struct JoystickAxisMap
{
    int8_t x = 0;
    int8_t y = 1;
    int8_t throttle = 2;
    int8_t rudder = 3;
    bool invertX = false;
    bool invertY = false;
    bool invertThrottle = false;
    bool invertRudder = false;
};

// The device of so many axes: a joystick when it has the stick's two, a throttle and a rudder when it has theirs.
JoystickDevice joystickDeviceOf(uint32_t axisCount, const JoystickAxisMap& map);
// Its readings: each axis's -32768..32767 made 0..data::kJoystickReadingMost (a quarter, the lowest the lowest; turned
// round, the highest the lowest: kJoystickReadingMost less it), an axis it has not 0; the first four buttons the
// original's four.
JoystickReading joystickReadingOf(std::span<const int16_t> axes, uint32_t pressed, const JoystickAxisMap& map);

} // namespace reborn::sim
