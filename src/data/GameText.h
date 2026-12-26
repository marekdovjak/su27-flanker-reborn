// The game's texts (a mission's title and briefing) made UTF-8: one byte a letter in the files, Windows' Western code
// page (.claude/docs/mission.md "A mission's line in a list"). Portable.
#pragma once

#include "core/Types.h"

#include <cstddef>
#include <span>
#include <string_view>

namespace reborn::data
{

enum class GameTextLines : uint8_t
{
    One,  // a title: every control byte a space, none at the ends
    Many, // a briefing: "\n" between the lines whatever the file has, other control bytes but the tab a space
};

// The text in UTF-8; its length in `out`, cut at a whole letter when it does not fit. Three bytes a letter always do.
size_t gameTextToUtf8(std::string_view text, GameTextLines lines, std::span<char> out);

} // namespace reborn::data
