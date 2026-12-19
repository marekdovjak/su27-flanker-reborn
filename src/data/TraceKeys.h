// The trace's names of the keys (.claude/docs/trace.md "CTRL"): a key code of the original's key queue (the PC
// keyboard's scan code, an extended key's code + 0x20) and its name in a scripted control `key.<name>`.
#pragma once

#include "core/Types.h"

#include <array>
#include <optional>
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

} // namespace reborn::data
