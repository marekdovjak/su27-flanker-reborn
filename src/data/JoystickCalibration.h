// The joystick's calibration in the format of the original's `joywin.ini` (.claude/docs/data.md "The joystick's
// calibration"): 86 bytes, the axes used, a table of the buttons' 16 combinations, the stick's two axes and the
// rudder's (each its centre, dead zone, lowest and highest reading), the throttle's table of pairs. The original's
// editor writes it; the simulator reads it whole or not at all.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace reborn::data
{

inline constexpr char kJoystickCalibrationName[] = "joywin.ini";
inline constexpr size_t kJoystickCalibrationSize = 0x56;

// JoystickCalibration::axes: the axes the simulator reads from the joystick (without the rudder's bit the rudder
// keys move the rudder, without the throttle's the throttle keys the throttle).
enum JoystickAxisBit : uint8_t
{
    kJoystickAxisX = 0x1,
    kJoystickAxisY = 0x2,
    kJoystickAxisRudder = 0x4,
    kJoystickAxisThrottle = 0x8,
};

// An axis as the file keeps it, in the joystick's own readings.
struct JoystickAxisCalibration
{
    int16_t centre = 0;
    int16_t deadZone = 0;
    int16_t lowest = 0;
    int16_t highest = 0;

    bool operator==(const JoystickAxisCalibration&) const = default;
};

struct JoystickCalibration
{
    static constexpr size_t kButtonCombinations = 16;
    static constexpr size_t kMaxThrottlePairs = 6;

    uint8_t first = 0; // the file's first byte (its meaning not known; not read by the simulator)
    uint8_t axes = 0;  // JoystickAxisBit
    // The control buttons (sim's InputButton bits) of each combination of the joystick's four buttons (bit 0 the
    // first).
    std::array<uint16_t, kButtonCombinations> buttons{};
    JoystickAxisCalibration x;
    JoystickAxisCalibration y;
    JoystickAxisCalibration rudder;
    uint16_t unknown = 0; // the word at 0x3A (not read by the simulator)
    // The throttle's reading to the throttle's control: `throttlePairs` pairs (reading, control) by rising reading.
    int16_t throttlePairs = 0;
    std::array<int16_t, 2 * kMaxThrottlePairs> throttle{};

    bool operator==(const JoystickCalibration&) const = default;
};

// The calibration of a file's bytes: nothing unless it has exactly 86 bytes (as the original reads it).
std::optional<JoystickCalibration> readJoystickCalibration(std::span<const uint8_t> file);
// Its 86 bytes.
std::array<uint8_t, kJoystickCalibrationSize> joystickCalibrationBytes(const JoystickCalibration& calibration);

// The joystick's readings this program gives (the platform's axes made the original's readings): every axis 0 to
// kJoystickReadingMost, its middle kJoystickReadingCentre.
inline constexpr int16_t kJoystickReadingMost = 0x3FFF;
inline constexpr int16_t kJoystickReadingCentre = 0x2000;

// The calibration without a file of the player's: every axis read, each over the whole range with its centre in the
// middle and no dead zone, the throttle full at the lowest reading and idle at the highest (as the original's joysticks
// give it: the lever forward reads low), the four buttons the trigger, "next", the gun mode and the air brake (the
// table the original's editor writes, bit for bit a button each).
JoystickCalibration defaultJoystickCalibration();

} // namespace reborn::data
