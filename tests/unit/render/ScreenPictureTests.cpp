// render/classic's picture on a small screen (src/render/classic/ScreenPicture.h): the pixels taken, the
// bars, the two turns, what is refused; every platform. The 640 x 480 frame and the targets live on the heap of the
// case (Symbian's unit program keeps its statics small: build.md "Traps").
#include "render/classic/ScreenPicture.h"

#include "unit/Test.h"

#include <cstdint>
#include <span>

using namespace reborn::render::classic;
using reborn::data::FramePalette;

namespace
{
constexpr int32_t kWidth = 640;
constexpr int32_t kHeight = 480;

struct Pictures
{
    alignas(4) uint8_t frame[kWidth * kHeight];
    alignas(4) uint8_t picture[kScreenPictureBytes];
    uint32_t screen[640 * 360];
    FramePalette palette{};
};

std::span<const uint8_t> frameOf(const Pictures& pictures)
{
    return std::span<const uint8_t>(pictures.frame, sizeof(pictures.frame));
}

// The frame made smaller, then shown.
bool shown(Pictures& p, const ScreenTarget& target)
{
    return shrinkFrame(frameOf(p), p.picture) && showOnScreen(p.picture, p.palette, target);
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

TEST_CASE("screen picture: the pixels taken, none smoothed, and the bars")
{
    Made made;
    Pictures& p = *made;
    // Sixteen colours, one for each place in a block of 4 x 4: index 1 + column + 4 * row.
    for (uint32_t i = 0; i < 16; ++i)
    {
        p.palette[1 + i] = {static_cast<uint8_t>(200 + i), static_cast<uint8_t>(100 + i), static_cast<uint8_t>(i)};
    }
    for (int32_t y = 0; y < kHeight; ++y)
    {
        for (int32_t x = 0; x < kWidth; ++x)
        {
            p.frame[y * kWidth + x] = static_cast<uint8_t>(1 + x % 4 + y % 4 * 4);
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
            // The first three columns and rows of each block as they are, the fourth left out.
            const uint32_t place = static_cast<uint32_t>((x - 80) % 3 + y % 3 * 4);
            const uint32_t wanted = x < 80 || x >= 560 ? 0u : 0xC86400u + place * 0x010101u;
            wrong += p.screen[y * 640 + x] == wanted ? 0 : 1;
        }
    }
    CHECK(wrong == 0);
    // A block of its own at the picture's end: the last pixel is the frame's column 638 of row 478.
    p.frame[478 * kWidth + 638] = 0;
    p.frame[479 * kWidth + 639] = 0;
    p.palette[0] = {1, 2, 3};
    REQUIRE(shown(p, targetOf(p, 640, 360, ScreenTurn::None)));
    CHECK(p.screen[359 * 640 + 559] == 0x010203u);
}

TEST_CASE("screen picture: the bars on every side of a larger screen, turned or not")
{
    Made made;
    Pictures& p = *made;
    p.palette[5] = {9, 8, 7};
    for (uint8_t& index : p.frame)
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
    for (uint8_t& index : p.frame)
    {
        index = 0;
    }
    // The frame's top left block of 4 x 4 red: the picture's pixel (0, 0) pure red.
    for (int32_t y = 0; y < 4; ++y)
    {
        for (int32_t x = 0; x < 4; ++x)
        {
            p.frame[y * kWidth + x] = 9;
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

TEST_CASE("screen picture: the same pixels taken wherever the bytes lie")
{
    Made made;
    Pictures& p = *made;
    uint32_t next = 1;
    for (uint8_t& index : p.frame)
    {
        next = next * 1664525u + 1013904223u;
        index = static_cast<uint8_t>(next >> 24);
    }
    // On four bytes the words' way, a byte further the bytes' own (the screen's words lend the room).
    uint8_t* const bytes = reinterpret_cast<uint8_t*>(p.screen);
    const std::span<uint8_t> beside(bytes + 1, kScreenPictureBytes);
    REQUIRE(shrinkFrame(frameOf(p), p.picture));
    REQUIRE(shrinkFrame(frameOf(p), beside));
    int32_t wrong = 0;
    for (int32_t y = 0; y < 360; ++y)
    {
        for (int32_t x = 0; x < 480; ++x)
        {
            const uint8_t wanted = p.frame[(y / 3 * 4 + y % 3) * kWidth + x / 3 * 4 + x % 3];
            const size_t at = static_cast<size_t>(y) * 480 + static_cast<size_t>(x);
            wrong += p.picture[at] == wanted && beside[at] == wanted ? 0 : 1;
        }
    }
    CHECK(wrong == 0);
}

TEST_CASE("screen picture: what is refused")
{
    Made made;
    Pictures& p = *made;
    p.screen[0] = 7;
    // A screen smaller than the picture, unturned or turned.
    CHECK_FALSE(shown(p, targetOf(p, 360, 640, ScreenTurn::None)));
    CHECK_FALSE(shown(p, targetOf(p, 640, 360, ScreenTurn::Clockwise)));
    // A frame or a picture of another size; words too few for the rows.
    p.picture[0] = 8;
    p.frame[0] = 9;
    const std::span<uint8_t> picture(p.picture);
    CHECK_FALSE(shrinkFrame(frameOf(p).first(kWidth * 10), picture));
    CHECK_FALSE(shrinkFrame(frameOf(p), picture.first(kScreenPictureBytes - 1)));
    CHECK(p.picture[0] == 8);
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
