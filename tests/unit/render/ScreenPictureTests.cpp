// render/classic's picture on a small screen (src/render/classic/ScreenPicture.h): the colours, the bars, the two
// turns, what is refused; every platform. The picture and the targets live on the heap of the case (Symbian's unit
// program keeps its statics small: build.md "Traps").
#include "render/classic/ScreenPicture.h"

#include "unit/Test.h"

#include <cstdint>
#include <span>

using namespace reborn::render::classic;
using reborn::data::FramePalette;

namespace
{
constexpr int32_t kWidth = kScreenPictureWidth;
constexpr int32_t kHeight = kScreenPictureHeight;

struct Pictures
{
    uint8_t picture[kScreenPictureBytes];
    uint32_t screen[640 * 360];
    FramePalette palette{};
};

bool shown(Pictures& p, const ScreenTarget& target)
{
    return showOnScreen(p.picture, p.palette, target);
}

// The pictures on the heap, freed with the case.
class Made
{
public:
    Made() : pictures_(new Pictures) {}
    ~Made()
    {
        delete pictures_;
    }

    Made(const Made&) = delete;
    Made& operator=(const Made&) = delete;

    Pictures& operator*()
    {
        return *pictures_;
    }

private:
    Pictures* pictures_;
};

ScreenTarget targetOf(Pictures& pictures, int32_t width, int32_t height, ScreenTurn turn)
{
    ScreenTarget target;

    target.pixels = std::span<uint32_t>(pictures.screen, static_cast<size_t>(width) * static_cast<size_t>(height));
    target.width = width;
    target.height = height;
    target.stride = width;
    target.turn = turn;

    return target;
}
} // namespace

TEST_CASE("screen picture: each pixel by the palette, and the bars")
{
    Made made;
    Pictures& p = *made;

    for (uint32_t i = 0; i < 256; ++i)
    {
        p.palette[i] = {static_cast<uint8_t>(i), static_cast<uint8_t>(255 - i), static_cast<uint8_t>(i ^ 0x55u)};
    }

    const auto indexAt = [](int32_t x, int32_t y) { return static_cast<uint32_t>(x * 7 + y * 13) & 0xFFu; };

    for (int32_t y = 0; y < kHeight; ++y)
    {
        for (int32_t x = 0; x < kWidth; ++x)
        {
            p.picture[y * kWidth + x] = static_cast<uint8_t>(indexAt(x, y));
        }
    }

    for (uint32_t& word : p.screen)
    {
        word = 0x123456;
    }

    REQUIRE(shown(p, targetOf(p, 640, 360, ScreenTurn::None)));

    // The bars: 80 columns each side, nothing else touched by them.
    int32_t wrong = 0;

    for (int32_t y = 0; y < 360; ++y)
    {
        for (int32_t x = 0; x < 640; ++x)
        {
            const uint32_t i = indexAt(x - 80, y);
            const uint32_t wanted = x < 80 || x >= 560 ? 0u : i << 16 | (255u - i) << 8 | (i ^ 0x55u);

            wrong += p.screen[y * 640 + x] == wanted ? 0 : 1;
        }
    }

    CHECK(wrong == 0);
}

TEST_CASE("screen picture: the bars on every side of a larger screen, turned or not")
{
    Made made;
    Pictures& p = *made;

    p.palette[5] = {9, 8, 7};

    for (uint8_t& index : p.picture)
    {
        index = 5;
    }

    // 501 x 451 and 371 x 501, with an odd bar to share: every word is the picture's colour or black, as many as due.
    const auto count = [&p](int32_t width, int32_t height, ScreenTurn turn)
    {
        for (uint32_t& word : p.screen)
        {
            word = 0x123456;
        }

        REQUIRE(shown(p, targetOf(p, width, height, turn)));

        int32_t picture = 0;
        int32_t black = 0;

        for (int32_t i = 0; i < width * height; ++i)
        {
            picture += p.screen[i] == 0x090807u ? 1 : 0;
            black += p.screen[i] == 0 ? 1 : 0;
        }

        CHECK(picture == 480 * 360);
        CHECK(black == width * height - 480 * 360);
    };

    count(501, 451, ScreenTurn::None);
    count(371, 501, ScreenTurn::Clockwise);
    count(371, 501, ScreenTurn::Anticlockwise);
}

TEST_CASE("screen picture: turned a quarter on a screen in portrait")
{
    Made made;
    Pictures& p = *made;

    p.palette[0] = {0, 0, 0};
    p.palette[9] = {255, 0, 0};

    for (uint8_t& index : p.picture)
    {
        index = 0;
    }

    // The picture's top left 3 x 3 pixels red.
    for (int32_t y = 0; y < 3; ++y)
    {
        for (int32_t x = 0; x < 3; ++x)
        {
            p.picture[y * kWidth + x] = 9;
        }
    }

    // 360 wide, 640 high: 80 rows of bars above and below.
    REQUIRE(shown(p, targetOf(p, 360, 640, ScreenTurn::Clockwise)));
    CHECK(p.screen[80 * 360 + 359] == 0xFF0000u); // the picture's top left at the right edge's top
    CHECK(p.screen[80 * 360 + 358] == 0xFF0000u);
    CHECK(p.screen[82 * 360 + 359] == 0xFF0000u);
    CHECK(p.screen[79 * 360 + 359] == 0);
    CHECK(p.screen[80 * 360 + 0] == 0);
    REQUIRE(shown(p, targetOf(p, 360, 640, ScreenTurn::Anticlockwise)));
    CHECK(p.screen[559 * 360 + 0] == 0xFF0000u); // the top left at the left edge's bottom
    CHECK(p.screen[557 * 360 + 2] == 0xFF0000u);
    CHECK(p.screen[560 * 360 + 0] == 0);
    CHECK(p.screen[80 * 360 + 359] == 0);
}

TEST_CASE("screen picture: what is refused")
{
    Made made;
    Pictures& p = *made;

    p.screen[0] = 7;

    // A screen smaller than the picture, unturned or turned.
    CHECK_FALSE(shown(p, targetOf(p, 360, 640, ScreenTurn::None)));
    CHECK_FALSE(shown(p, targetOf(p, 640, 360, ScreenTurn::Clockwise)));

    // A picture of another size; words too few for the rows.
    const std::span<uint8_t> picture(p.picture);

    CHECK_FALSE(
        showOnScreen(picture.first(kScreenPictureBytes - 1), p.palette, targetOf(p, 640, 360, ScreenTurn::None)));
    CHECK_FALSE(showOnScreen(picture.first(480 * 10), p.palette, targetOf(p, 640, 360, ScreenTurn::None)));

    ScreenTarget small = targetOf(p, 640, 360, ScreenTurn::None);

    small.pixels = small.pixels.first(1000);
    CHECK_FALSE(shown(p, small));
    CHECK(p.screen[0] == 7);

    // A wider stride: the words between the rows are left alone.
    ScreenTarget wide = targetOf(p, 480, 360, ScreenTurn::None);

    wide.stride = 640;
    wide.pixels = std::span<uint32_t>(p.screen, 640 * 360);
    p.screen[600] = 7;
    CHECK(shown(p, wide));
    CHECK(p.screen[600] == 7);
}
