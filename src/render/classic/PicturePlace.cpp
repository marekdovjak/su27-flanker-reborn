#include "render/classic/PicturePlace.h"

namespace reborn::render::classic
{

PicturePlace picturePlace(int32_t areaWidth, int32_t areaHeight, int32_t pictureWidth, int32_t pictureHeight,
                          PictureFit fit)
{
    if (pictureWidth <= 0 || pictureHeight <= 0 || areaWidth <= 0 || areaHeight <= 0)
    {
        return {};
    }

    int64_t width = 0;
    int64_t height = 0;
    const int64_t wholeFactor =
        areaWidth / pictureWidth < areaHeight / pictureHeight ? areaWidth / pictureWidth : areaHeight / pictureHeight;

    if (fit == PictureFit::Whole && wholeFactor >= 1)
    {
        width = pictureWidth * wholeFactor;
        height = pictureHeight * wholeFactor;
    }
    else if (static_cast<int64_t>(areaWidth) * pictureHeight <= static_cast<int64_t>(areaHeight) * pictureWidth)
    {
        width = areaWidth;
        height = static_cast<int64_t>(areaWidth) * pictureHeight / pictureWidth;
    }
    else
    {
        height = areaHeight;
        width = static_cast<int64_t>(areaHeight) * pictureWidth / pictureHeight;
    }

    return {static_cast<int32_t>((areaWidth - width) / 2), static_cast<int32_t>((areaHeight - height) / 2),
            static_cast<int32_t>(width), static_cast<int32_t>(height)};
}

int32_t sharpFactor(const PicturePlace& place, int32_t pictureWidth, int32_t pictureHeight, int32_t mostTexels)
{
    if (pictureWidth <= 0 || pictureHeight <= 0 || place.width <= 0 || place.height <= 0)
    {
        return 0;
    }

    if (place.width % pictureWidth == 0 && place.height % pictureHeight == 0 &&
        place.width / pictureWidth == place.height / pictureHeight)
    {
        return 0;
    }

    const int32_t across = (place.width - 1) / pictureWidth + 1;
    const int32_t down = (place.height - 1) / pictureHeight + 1;
    int32_t factor = across > down ? across : down;
    const int32_t longest = pictureWidth > pictureHeight ? pictureWidth : pictureHeight;
    const int32_t most = mostTexels / longest;

    factor = factor < most ? factor : most;

    return factor > 1 ? factor : 1;
}

} // namespace reborn::render::classic
