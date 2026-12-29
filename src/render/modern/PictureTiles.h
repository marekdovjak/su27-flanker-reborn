// A cockpit's picture as rectangles of the target's pixels (.claude/docs/render-modern.md "The cockpit's tiles"): where
// it has only gaps nothing is drawn, and where it has none the world under it need not be drawn. Portable, no GL.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

namespace reborn::render::modern
{

struct PictureTile
{
    int32_t left = 0; // pixels of the picture's region of the target, from its top left; right and bottom past it
    int32_t top = 0;
    int32_t right = 0;
    int32_t bottom = 0;
    bool opaque = false; // no gap in it; else some
};

// Where the region's pixels lie in the picture's: its left and top edge, and the picture's pixels to one of the
// target's.
struct PicturePlace
{
    float left = 0.0f;
    float top = 0.0f;
    float step = 1.0f;
};

// The rectangles that show anything of the picture (`drawn`: 0 a gap, a byte a pixel in rows), at most out.size();
// 0: nothing of it shows or they are more, then the region is drawn whole. The pixels a scaling reads beside a
// fragment's own are looked at too, and beside the picture lies a gap.
size_t pictureTiles(std::span<const uint8_t> drawn, int32_t width, int32_t height, const PicturePlace& place,
                    int32_t regionWidth, int32_t regionHeight, std::span<PictureTile> out);

} // namespace reborn::render::modern
