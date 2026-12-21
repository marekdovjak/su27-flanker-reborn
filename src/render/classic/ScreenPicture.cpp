// Classic flat's picture on a small screen (ScreenPicture.h).
#include "render/classic/ScreenPicture.h"

#include <array>

namespace reborn::render::classic
{

namespace
{
constexpr int32_t kFrameWidth = 640;
constexpr int32_t kFrameHeight = 480;

// A colour's three channels in one word, ten bits each (red, green, blue from bit 0): a sum of four 8-bit channels
// with weights adding to 4 stays inside its field.
constexpr uint32_t kFieldMask = 0xFFu | (0xFFu << 10) | (0xFFu << 20);
constexpr uint32_t kHalf = 2u | (2u << 10) | (2u << 20);

uint32_t pack(const data::Rgb& colour)
{
    return uint32_t{colour.r} | (uint32_t{colour.g} << 10) | (uint32_t{colour.b} << 20);
}

// Two packed colours with the weights (3 - k) and (1 + k), each channel rounded back to 8 bits.
uint32_t blend(uint32_t a, uint32_t b, uint32_t k)
{
    return (((3u - k) * a + (1u + k) * b + kHalf) >> 2) & kFieldMask;
}

uint32_t toWord(uint32_t packed)
{
    return ((packed & 0xFFu) << 16) | (((packed >> 10) & 0xFFu) << 8) | ((packed >> 20) & 0xFFu);
}
} // namespace

bool showOnScreen(std::span<const uint8_t> frame, const data::FramePalette& palette, const ScreenTarget& target)
{
    if (frame.size() != static_cast<size_t>(kFrameWidth) * kFrameHeight || target.width <= 0 || target.height <= 0 ||
        target.stride < target.width ||
        target.pixels.size() < static_cast<size_t>(target.stride) * static_cast<size_t>(target.height - 1) +
                                   static_cast<size_t>(target.width))
    {
        return false;
    }
    const bool turned = target.turn != ScreenTurn::None;
    // The picture's own width and height on the target (its landscape sides).
    const int32_t wide = turned ? target.height : target.width;
    const int32_t high = turned ? target.width : target.height;
    if (wide < kScreenPictureWidth || high < kScreenPictureHeight)
    {
        return false;
    }
    for (int32_t y = 0; y < target.height; ++y)
    {
        uint32_t* row = target.pixels.data() + static_cast<size_t>(y) * static_cast<size_t>(target.stride);
        for (int32_t x = 0; x < target.width; ++x)
        {
            row[x] = 0;
        }
    }
    std::array<uint32_t, 256> colours{};
    for (size_t i = 0; i < colours.size(); ++i)
    {
        colours[i] = pack(palette[i]);
    }
    const int32_t left = (wide - kScreenPictureWidth) / 2;
    const int32_t top = (high - kScreenPictureHeight) / 2;
    // A picture's pixel (x, y) at the target's index first + x * across + y * down.
    const ptrdiff_t stride = target.stride;
    ptrdiff_t first = 0;
    ptrdiff_t across = 1;
    ptrdiff_t down = stride;
    switch (target.turn)
    {
    case ScreenTurn::None:
        first = top * stride + left;
        break;
    case ScreenTurn::Clockwise: // the picture's top row at the target's right edge, its left column at the top
        first = left * stride + (target.width - 1 - top);
        across = stride;
        down = -1;
        break;
    case ScreenTurn::Anticlockwise: // the top row at the left edge, the left column at the bottom
        first = (target.height - 1 - left) * stride + top;
        across = -stride;
        down = 1;
        break;
    }
    uint32_t* const pixels = target.pixels.data();
    std::array<uint32_t, kFrameWidth> rows{};
    for (int32_t y = 0; y < kScreenPictureHeight; ++y)
    {
        // The two source rows of this row, blended.
        const uint32_t k = static_cast<uint32_t>(y % 3);
        const size_t source = static_cast<size_t>(y / 3 * 4) + k;
        const uint8_t* a = frame.data() + source * kFrameWidth;
        const uint8_t* b = a + kFrameWidth;
        for (size_t x = 0; x < rows.size(); ++x)
        {
            rows[x] = blend(colours[a[x]], colours[b[x]], k);
        }
        uint32_t* out = pixels + first + y * down;
        for (int32_t x = 0; x < kScreenPictureWidth; x += 3)
        {
            const uint32_t* in = rows.data() + static_cast<size_t>(x / 3 * 4);
            out[0] = toWord(blend(in[0], in[1], 0));
            out[across] = toWord(blend(in[1], in[2], 1));
            out[2 * across] = toWord(blend(in[2], in[3], 2));
            out += 3 * across;
        }
    }
    return true;
}

} // namespace reborn::render::classic
