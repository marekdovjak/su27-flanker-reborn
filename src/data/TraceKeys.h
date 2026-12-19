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

} // namespace reborn::data
