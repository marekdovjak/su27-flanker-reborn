#include "render/modern/PictureTiles.h"

namespace reborn::render::modern
{

namespace
{
constexpr int32_t kLeastSide = 16; // of a tile, in the target's pixels: smaller ones fit closer, but are more corners
constexpr int32_t kMostTiles = 48; // across and down
constexpr int32_t kBeside = 2;     // the picture's pixels a scaling reads past a fragment's own at most

enum class Holds : uint8_t
{
    Gaps,
    Both,
    Pixels,
};

int32_t floorOf(float v)
{
    const int32_t whole = static_cast<int32_t>(v);

    return static_cast<float>(whole) > v ? whole - 1 : whole;
}

Holds holds(std::span<const uint8_t> drawn, int32_t width, int32_t height, int32_t left, int32_t top, int32_t right,
            int32_t bottom)
{
    const bool past = left < 0 || top < 0 || right > width || bottom > height;

    left = left < 0 ? 0 : left;
    top = top < 0 ? 0 : top;
    right = right > width ? width : right;
    bottom = bottom > height ? height : bottom;

    bool gaps = past;
    bool pixels = false;

    for (int32_t y = top; y < bottom; ++y)
    {
        const uint8_t* const row = drawn.data() + static_cast<size_t>(y) * static_cast<size_t>(width);

        for (int32_t x = left; x < right; ++x)
        {
            (row[x] != 0 ? pixels : gaps) = true;
        }

        if (gaps && pixels)
        {
            return Holds::Both;
        }
    }

    return pixels ? Holds::Pixels : Holds::Gaps;
}
} // namespace

size_t pictureTiles(std::span<const uint8_t> drawn, int32_t width, int32_t height, const PicturePlace& place,
                    int32_t regionWidth, int32_t regionHeight, std::span<PictureTile> out)
{
    if (width <= 0 || height <= 0 || drawn.size() < static_cast<size_t>(width) * static_cast<size_t>(height))
    {
        return 0;
    }

    const int32_t longer = regionWidth > regionHeight ? regionWidth : regionHeight;
    const int32_t least = (longer + kMostTiles - 1) / kMostTiles;
    const int32_t side = least > kLeastSide ? least : kLeastSide;
    size_t count = 0;
    size_t above = 0; // the first tile of the row above

    for (int32_t top = 0; top < regionHeight; top += side)
    {
        const int32_t bottom = top + side < regionHeight ? top + side : regionHeight;
        const int32_t from = floorOf(place.top + static_cast<float>(top) * place.step) - kBeside;
        const int32_t to = floorOf(place.top + static_cast<float>(bottom) * place.step) + 1 + kBeside;
        const size_t row = count;

        for (int32_t left = 0; left < regionWidth; left += side)
        {
            const int32_t right = left + side < regionWidth ? left + side : regionWidth;
            const Holds what =
                holds(drawn, width, height, floorOf(place.left + static_cast<float>(left) * place.step) - kBeside, from,
                      floorOf(place.left + static_cast<float>(right) * place.step) + 1 + kBeside, to);

            if (what == Holds::Gaps)
            {
                continue;
            }

            const bool opaque = what == Holds::Pixels;

            if (count > row && out[count - 1].right == left && out[count - 1].opaque == opaque)
            {
                out[count - 1].right = right;
                continue;
            }

            if (count == out.size())
            {
                return 0;
            }

            out[count++] = {left, top, right, bottom, opaque};
        }

        // One with the same sides as one right above it is its lower part.
        size_t kept = row;

        for (size_t i = row; i < count; ++i)
        {
            bool joined = false;

            for (size_t k = above; k < row && !joined; ++k)
            {
                PictureTile& upper = out[k];

                joined = upper.bottom == top && upper.left == out[i].left && upper.right == out[i].right &&
                         upper.opaque == out[i].opaque;
                upper.bottom = joined ? bottom : upper.bottom;
            }

            if (!joined)
            {
                out[kept++] = out[i];
            }
        }

        count = kept;

        // Those above that reach this row may reach the next one too.
        while (above < row && out[above].bottom != bottom)
        {
            ++above;
        }
    }

    return count;
}

} // namespace reborn::render::modern
