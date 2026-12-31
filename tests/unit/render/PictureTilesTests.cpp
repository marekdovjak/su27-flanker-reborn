// A cockpit's picture in tiles (src/render/modern/PictureTiles.cpp; render-modern.md "The cockpit's tiles"): every
// pixel of the target that shows anything of it lies in one tile and in one only, none that a gap reaches in an opaque
// one.
#include "render/modern/PictureTiles.h"

#include "unit/Test.h"

#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace modern = reborn::render::modern;

namespace
{
constexpr int32_t kWidth = 320;
constexpr int32_t kHeight = 240;

// A panel below with a window over it, a post up its middle, a hole of one pixel in the panel.
std::vector<uint8_t> panel()
{
    std::vector<uint8_t> drawn(static_cast<size_t>(kWidth) * kHeight, 0);

    for (int32_t y = 0; y < kHeight; ++y)
    {
        for (int32_t x = 0; x < kWidth; ++x)
        {
            const bool window = (x - 160) * (x - 160) + (y - 60) * (y - 60) < 100 * 100 && !(x >= 150 && x < 156);

            drawn[static_cast<size_t>(y * kWidth + x)] = window || y < 4 || (x == 40 && y == 200) ? 0 : 1;
        }
    }

    return drawn;
}

// Whether of the picture's pixels under the target's (and `more` beside them) some are drawn, and some are gaps.
struct Under
{
    bool pixels = false;
    bool gaps = false;
};

Under under(const std::vector<uint8_t>& drawn, const modern::PicturePlace& place, int32_t x, int32_t y, int32_t more)
{
    Under found;
    const auto from = [&](float edge, int32_t at)
    { return static_cast<int32_t>(std::floor(edge + static_cast<float>(at) * place.step)); };

    for (int32_t v = from(place.top, y) - more; v <= from(place.top, y + 1) + more; ++v)
    {
        for (int32_t u = from(place.left, x) - more; u <= from(place.left, x + 1) + more; ++u)
        {
            const bool inside = u >= 0 && v >= 0 && u < kWidth && v < kHeight;
            const bool pixel = inside && drawn[static_cast<size_t>(v * kWidth + u)] != 0;

            (pixel ? found.pixels : found.gaps) = true;
        }
    }

    return found;
}
} // namespace

TEST_CASE("picture tiles: all that shows of the picture in one tile, nothing under an opaque one seen")
{
    const std::vector<uint8_t> drawn = panel();
    std::array<modern::PictureTile, 384> tiles{};

    struct Size
    {
        modern::PicturePlace place;
        int32_t width;
        int32_t height;
    };

    // As it is; made smaller; enlarged, its left and top edge outside the target; past its right and lower edge.
    for (const Size& size : {Size{{0.0f, 0.0f, 1.0f}, 320, 240}, Size{{0.0f, 0.0f, 4.0f / 3.0f}, 240, 180},
                             Size{{10.3f, 7.6f, 0.45f}, 640, 480}, Size{{0.0f, 0.0f, 1.0f}, 350, 260}})
    {
        CAPTURE(size.width);

        const size_t count = modern::pictureTiles(drawn, kWidth, kHeight, size.place, size.width, size.height, tiles);

        REQUIRE(count > 0);

        std::vector<uint8_t> in(static_cast<size_t>(size.width) * static_cast<size_t>(size.height), 0);
        size_t opaque = 0;
        bool alone = true;

        for (size_t i = 0; i < count; ++i)
        {
            const modern::PictureTile& tile = tiles[i];

            REQUIRE(tile.left >= 0);
            REQUIRE(tile.top >= 0);
            REQUIRE(tile.right <= size.width);
            REQUIRE(tile.bottom <= size.height);

            for (int32_t y = tile.top; y < tile.bottom; ++y)
            {
                for (int32_t x = tile.left; x < tile.right; ++x)
                {
                    uint8_t& at = in[static_cast<size_t>(y * size.width + x)];

                    alone = alone && at == 0;
                    at = tile.opaque ? 2 : 1;
                    opaque += tile.opaque ? 1 : 0;
                }
            }
        }

        CHECK(alone);

        size_t lost = 0;
        size_t seenThrough = 0;

        for (int32_t y = 0; y < size.height; ++y)
        {
            for (int32_t x = 0; x < size.width; ++x)
            {
                const uint8_t at = in[static_cast<size_t>(y * size.width + x)];
                const Under beside = under(drawn, size.place, x, y, 1);

                lost += at == 0 && beside.pixels ? 1 : 0;
                seenThrough += at == 2 && beside.gaps ? 1 : 0;
            }
        }

        CHECK(lost == 0);
        CHECK(seenThrough == 0);

        // Most of the panel hides what is under it.
        CHECK(opaque > in.size() / 4);
    }
}

TEST_CASE("picture tiles: none of a picture with nothing in it, one of a whole one, none when there is no room")
{
    std::array<modern::PictureTile, 384> tiles{};
    const std::vector<uint8_t> none(static_cast<size_t>(kWidth) * kHeight, 0);

    CHECK(modern::pictureTiles(none, kWidth, kHeight, {}, kWidth, kHeight, tiles) == 0);

    const std::vector<uint8_t> whole(static_cast<size_t>(kWidth) * kHeight, 1);
    const size_t count = modern::pictureTiles(whole, kWidth, kHeight, {}, kWidth, kHeight, tiles);

    // Its rim is not opaque: a scaling reads past it there.
    size_t opaque = 0;

    for (size_t i = 0; i < count; ++i)
    {
        opaque += tiles[i].opaque ? 1 : 0;
    }

    CHECK(opaque == 1);

    const std::vector<uint8_t> drawn = panel();
    std::array<modern::PictureTile, 4> few{};

    CHECK(modern::pictureTiles(drawn, kWidth, kHeight, {}, kWidth, kHeight, few) == 0);
    CHECK(modern::pictureTiles(std::span<const uint8_t>(drawn.data(), 100), kWidth, kHeight, {}, kWidth, kHeight,
                               tiles) == 0);
}
