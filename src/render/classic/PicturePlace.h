// Where a classic picture lies in the window's drawing area and how it is scaled into it
// (.claude/docs/render-classic.md "The frame presenter"): as large as fits with its shape kept, or by a whole factor.
// Portable, no GL.
#pragma once

#include "core/Types.h"

namespace reborn::render::classic
{

// How large the picture is drawn (the setting classic-size).
enum class PictureFit : uint8_t
{
    Fill,  // as large as fits: the area's whole height (or its whole width when it is narrower than the picture)
    Whole, // by the largest whole factor that fits; an area smaller than the picture: as Fill
};

// The picture's rectangle in the area, from the area's top left, centred, its shape kept. All 0 for an empty area or
// picture.
struct PicturePlace
{
    int32_t x = 0;
    int32_t y = 0;
    int32_t width = 0;
    int32_t height = 0;
};

PicturePlace picturePlace(int32_t areaWidth, int32_t areaHeight, int32_t pictureWidth, int32_t pictureHeight,
                          PictureFit fit);

// The factor of the picture scaled up with the nearest pixel before a linear filter takes it down to `place`: the
// smallest whole one whose size is not smaller than the place's, less when its picture would pass `mostTexels` a side
// (at least 1). 0: the place is a whole multiple of the picture itself, or empty; the nearest pixel alone draws it.
int32_t sharpFactor(const PicturePlace& place, int32_t pictureWidth, int32_t pictureHeight, int32_t mostTexels);

} // namespace reborn::render::classic
