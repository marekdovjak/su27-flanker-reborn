// Classic flat's 8-bit picture shown on a small screen without GL (the Symbian player's, a 640 x 360 phone): the
// 640 x 480 frame through its palette, scaled to three quarters (480 x 360), centred in a target of the screen's size
// with black bars, optionally turned a quarter (the landscape picture on a screen in portrait). Portable, every
// platform (.claude/docs/render-classic.md "The picture on a small screen").
//
// The scaling: each 4 x 4 block of the frame becomes 3 x 3 pixels; along each axis the three take their two source
// pixels with the weights 3:1, 2:2 and 1:3. The rows first, then the columns, each sum of four rounded to a whole
// colour ((sum + 2) / 4, the halves up), every channel alike: a target pixel is exactly what tools/symbian/player/
// compare-screen.py computes from the frame.
#pragma once

#include "data/Palette.h"

#include <cstddef>
#include <cstdint>
#include <span>

namespace reborn::render::classic
{

// How the picture lies on the target: as it is, or turned a quarter clockwise or anticlockwise (its top row at the
// target's right or left edge).
enum class ScreenTurn : uint8_t
{
    None,
    Clockwise,
    Anticlockwise,
};

struct ScreenTarget
{
    std::span<uint32_t> pixels; // 0x00RRGGBB words, row after row
    int32_t width = 0;
    int32_t height = 0;
    int32_t stride = 0; // words from a row to the next
    ScreenTurn turn = ScreenTurn::None;
};

inline constexpr int32_t kScreenPictureWidth = 480;
inline constexpr int32_t kScreenPictureHeight = 360;

// The frame (640 x 480 indices, top down) through the palette into the target: the picture 480 x 360 in the middle of
// the target as turned, the rest black. False, the target untouched, when the frame is not 640 x 480, the target's
// words do not hold its rows, or the turned target is smaller than the picture.
bool showOnScreen(std::span<const uint8_t> frame, const data::FramePalette& palette, const ScreenTarget& target);

} // namespace reborn::render::classic
