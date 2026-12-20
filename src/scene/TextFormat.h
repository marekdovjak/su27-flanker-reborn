// The original's texts made as its C library's sprintf makes them (.claude/docs/scene.md "The texts"), for the
// conversions its formats of the HUD and the status line use: %d and %ld (a 32-bit value), %s, the flags '-' and
// '0', a width and a precision. The format is the game's own, read from FSIM.LBB.
#pragma once

#include "core/Types.h"

#include <span>
#include <string_view>

namespace reborn::scene
{

// An argument: a number, or a text.
struct FormatArg
{
    int32_t number = 0;
    std::string_view text;
    bool isText = false;

    constexpr FormatArg(int32_t value) : number(value) {}
    constexpr FormatArg(std::string_view value) : text(value), isText(true) {}
};

// The text into `out` (cut at its size); returns its length, as sprintf's result. A conversion the formats do not use
// (or an argument missing) writes nothing for it.
size_t formatText(std::span<char> out, std::string_view format, std::span<const FormatArg> args);

} // namespace reborn::scene
