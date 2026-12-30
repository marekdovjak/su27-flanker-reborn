// The trace's names of the keys (.claude/docs/trace.md "CTRL"): a key code of the original's key queue (the PC
// keyboard's scan code, an extended key's code + 0x20) and its name in a scripted control `key.<name>`.
#pragma once

#include "core/Types.h"

#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <string_view>

namespace reborn::data
{

inline constexpr std::string_view kTraceKeyPrefix = "key.";

// A key's name without the prefix: its own (`escape`, `pageup`, ...) or `0xNN` (two lower-case hexadecimal digits) for
// a code without one. Codes from 0x80 (a key let go) have none: a control's value says pressed or let go.
std::string_view traceKeyName(uint8_t code, std::array<char, 4>& scratch);

// The code of a name without the prefix (its own, or `0xNN` with two hexadecimal digits of a code below 0x80); nothing
// for any other.
std::optional<uint8_t> traceKeyCode(std::string_view name);

// A key of a key script: from the start of `step` on (the trace's CTRL step) pressed or let go.
struct ScriptedKey
{
    uint32_t step = 0;
    uint8_t code = 0;
    bool pressed = false;
};

// The recorder's key script (`verification.md` "Recording a reference"): `Name@step[+held],...`, a key pressed at the
// start of the flight's step `step` and let go `held` steps later (1 when not given); the original handles each after
// that step, so its CTRL step is one more. Name: the trace's (case ignored), the names of the keys the recorder's
// script takes where they differ (`Add`, `Subtract`, `D1`, `NumPad5`, `Next`, ...), or `0x<code>`. The keys sorted by
// their step, the file's order kept among one step's. Nothing (badAt: the entry's offset) for a wrong entry or more
// keys than `out` holds.
std::optional<size_t> parseKeyScript(std::string_view script, std::span<ScriptedKey> out, size_t& badAt);

// The joystick's readings as scripted controls (trace.md "CTRL"): `joy.x`, `joy.y`, `joy.rudder`, `joy.throttle` (an
// axis's reading, 0 to 0x7FFF), `joy.buttons` (the four buttons' bits, 0 to 15) and `joy.linear` (the axes not squared,
// JoystickAxisBit's bits of the stick and the rudder, 0 to 7; 0 unless it is there), each from the start of its step
// on.
inline constexpr std::string_view kTraceJoystickPrefix = "joy.";
enum class JoystickInput : uint8_t
{
    X,
    Y,
    Rudder,
    Throttle,
    Buttons,
    Linear,
};
inline constexpr size_t kJoystickInputs = 6;
// The head's properties of a flight whose controls the joystick read (trace.md "HEAD"): the device's axes (`x y`,
// then `throttle` and `rudder` when it has them) and the calibration's 86 bytes in hexadecimal.
inline constexpr std::string_view kTraceJoystick = "joystick";
inline constexpr std::string_view kTraceJoystickCalibration = "joystick.calibration";

// The control's whole name (`joy.x`, ...).
std::string_view traceJoystickName(JoystickInput input);
// The input of a whole name; nothing for another.
std::optional<JoystickInput> traceJoystickInput(std::string_view name);
// The highest value of an input (0x7FFF an axis, 15 the buttons, 7 the axes not squared).
int32_t joystickInputMost(JoystickInput input);

// A reading of a joystick script: from the start of `step` on the input has `value`.
struct ScriptedJoystick
{
    uint32_t step = 0;
    JoystickInput input = JoystickInput::X;
    int32_t value = 0;
};

// A joystick script (`--joystick`): `name=value@step,...`, the names those of the controls without `joy.` (case
// ignored), the value in decimal within the input's range; sorted by their step, the file's order kept among one
// step's. Nothing (badAt: the entry's offset) for a wrong entry or more than `out` holds.
std::optional<size_t> parseJoystickScript(std::string_view script, std::span<ScriptedJoystick> out, size_t& badAt);

} // namespace reborn::data
