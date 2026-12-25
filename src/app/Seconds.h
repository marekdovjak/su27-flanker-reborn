// The seconds of a flight as a person writes them ("12", "43.5"), for the command line and its scripts.
#pragma once

#include <cstdint>
#include <optional>
#include <string_view>

namespace reborn::app
{

// The text's seconds in milliseconds, rounded: digits, a point and digits, either side of it may be missing; nothing
// for any other text or more than a day. Not std::from_chars for a double: Apple's library has it from macOS 26 only.
std::optional<int64_t> secondsToMs(std::string_view text);

} // namespace reborn::app
