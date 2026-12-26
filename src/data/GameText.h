// The game's texts (a mission's title and briefing) made UTF-8 and back: one byte a letter in the files, Windows'
// Western code page (.claude/docs/mission.md "A mission's line in a list"). Portable.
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

// The other way, for a text the player typed: the length in `out`, cut before a letter (a line's end counts as one)
// that does not fit. A letter the code page has not, or bytes that are no UTF-8, become '?', counted in `lost`; a
// briefing's lines end with CR LF, as the game's do. As many bytes as the text has, and one more for each line, do.
size_t gameTextFromUtf8(std::string_view utf8, GameTextLines lines, std::span<char> out, size_t& lost);

} // namespace reborn::data
