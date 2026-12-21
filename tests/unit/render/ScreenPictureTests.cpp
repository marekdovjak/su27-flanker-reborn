// render/classic's picture on a small screen (src/render/classic/ScreenPicture.h): the weights of the scaling, the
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
    uint8_t frame[kWidth * kHeight];
    uint32_t screen[640 * 360];
    FramePalette palette{};
};

std::span<const uint8_t> frameOf(const Pictures& pictures)
{
    return std::span<const uint8_t>(pictures.frame, sizeof(pictures.frame));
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

TEST_CASE("screen picture: the scaling's weights and the bars")
{
    Made made;
    Pictures& p = *made;
    p.palette[1] = {200, 100, 40};
    p.palette[2] = {0, 0, 0};
    p.palette[3] = {255, 255, 255};
    // Columns in fours: 1, 2, 2, 2; rows in fours: the first all 3, then 1, 2, 2, 2 by column as above.
    for (int32_t y = 0; y < kHeight; ++y)
    {
        for (int32_t x = 0; x < kWidth; ++x)
        {
            p.frame[y * kWidth + x] = static_cast<uint8_t>(y % 4 == 0 ? 3 : x % 4 == 0 ? 1 : 2);
        }
    }
    for (uint32_t& word : p.screen)
    {
        word = 0x123456;
    }
    REQUIRE(showOnScreen(frameOf(p), p.palette, targetOf(p, 640, 360, ScreenTurn::None)));
    // The bars: 80 columns each side.
    CHECK(p.screen[0] == 0);
    CHECK(p.screen[79] == 0);
    CHECK(p.screen[560] == 0);
    CHECK(p.screen[359 * 640 + 639] == 0);
    // Row 0 of the picture: source rows 0 (white) and 1 with 3:1; row 1: rows 1 and 2, 2:2 (no white).
    // Its column 0: source columns 0 and 1 with 3:1.
    // Row 1, column 0: (3 * colour 1 + 1 * black) / 4 per channel, the halves up: 150, 75, 30.
    CHECK(p.screen[1 * 640 + 80] == 0x964B1Eu);
    // Row 1, column 1: columns 1 and 2, both black.
    CHECK(p.screen[1 * 640 + 81] == 0);
    // Row 0, column 0: the rows first: white 3:1 with colour 1 (255*3+200+2)/4 = 241, (765+100+2)/4 = 216,
    // (765+40+2)/4 = 201; then white 3:1 with black: 191, 191, 191; columns 3:1: (723+191+2)/4 = 229, (648+191+2)/4 =
    // 210, (603+191+2)/4 = 199.
    CHECK(p.screen[80] == 0xE5D2C7u);
    // Row 2, column 2: rows 2 and 3 (1:3), columns 2 and 3 (1:3): black.
    CHECK(p.screen[2 * 640 + 82] == 0);
    // The picture repeats every 3 rows and columns.
    CHECK(p.screen[4 * 640 + 83] == p.screen[1 * 640 + 80]);
    CHECK(p.screen[358 * 640 + 557] == p.screen[1 * 640 + 80]);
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
    REQUIRE(showOnScreen(frameOf(p), p.palette, targetOf(p, 360, 640, ScreenTurn::Clockwise)));
    CHECK(p.screen[80 * 360 + 359] == 0xFF0000u); // the picture's top left at the right edge's top
    CHECK(p.screen[80 * 360 + 358] == 0xFF0000u);
    CHECK(p.screen[82 * 360 + 359] == 0xFF0000u);
    CHECK(p.screen[79 * 360 + 359] == 0);
    CHECK(p.screen[80 * 360 + 0] == 0);
    REQUIRE(showOnScreen(frameOf(p), p.palette, targetOf(p, 360, 640, ScreenTurn::Anticlockwise)));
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
    CHECK_FALSE(showOnScreen(frameOf(p), p.palette, targetOf(p, 360, 640, ScreenTurn::None)));
    CHECK_FALSE(showOnScreen(frameOf(p), p.palette, targetOf(p, 640, 360, ScreenTurn::Clockwise)));
    // A frame of another size; words too few for the rows.
    CHECK_FALSE(showOnScreen(frameOf(p).first(kWidth * 10), p.palette, targetOf(p, 640, 360, ScreenTurn::None)));
    ScreenTarget small = targetOf(p, 640, 360, ScreenTurn::None);
    small.pixels = small.pixels.first(1000);
    CHECK_FALSE(showOnScreen(frameOf(p), p.palette, small));
    CHECK(p.screen[0] == 7);
    // A wider stride: the words between the rows are left alone.
    ScreenTarget wide = targetOf(p, 480, 360, ScreenTurn::None);
    wide.stride = 640;
    wide.pixels = std::span<uint32_t>(p.screen, 640 * 360);
    p.screen[600] = 7;
    CHECK(showOnScreen(frameOf(p), p.palette, wide));
    CHECK(p.screen[600] == 7);
}
