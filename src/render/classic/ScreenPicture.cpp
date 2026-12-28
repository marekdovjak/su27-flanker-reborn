// Classic flat's picture on a small screen (ScreenPicture.h).
#include "render/classic/ScreenPicture.h"

#include "core/Bytes.h"

#include <array>

namespace reborn::render::classic
{

namespace
{
constexpr int32_t kFrameWidth = 640;
constexpr int32_t kFrameHeight = 480;

uint32_t toWord(const data::Rgb& colour)
{
    return (uint32_t{colour.r} << 16) | (uint32_t{colour.g} << 8) | uint32_t{colour.b};
}
} // namespace

bool shrinkFrame(std::span<const uint8_t> frame, std::span<uint8_t> picture)
{
    if (frame.size() != static_cast<size_t>(kFrameWidth) * kFrameHeight || picture.size() != kScreenPictureBytes)
    {
        return false;
    }
    uint8_t* out = picture.data();
    const bool words = core::onWord(frame.data()) && core::onWord(out);
    for (int32_t y = 0; y < kScreenPictureHeight; ++y)
    {
        const uint8_t* in = frame.data() + static_cast<size_t>(y / 3 * 4 + y % 3) * kFrameWidth;
        if (words)
        {
            // Four blocks at once, four words into three (a phone's processor writes single bytes slowly).
            for (int32_t x = 0; x < kScreenPictureWidth; x += 12)
            {
                core::readSoon(in + 96);
                const uint32_t a = core::wordAt(in);
                const uint32_t b = core::wordAt(in + 4);
                const uint32_t c = core::wordAt(in + 8);
                const uint32_t d = core::wordAt(in + 12);
                core::putWord(out, (a & 0xFFFFFFu) | (b << 24));
                core::putWord(out + 4, (b >> 8 & 0xFFFFu) | (c << 16));
                core::putWord(out + 8, (c >> 16 & 0xFFu) | (d << 8));
                in += 16;
                out += 12;
            }
            continue;
        }
        for (int32_t x = 0; x < kScreenPictureWidth; x += 3)
        {
            out[0] = in[0];
            out[1] = in[1];
            out[2] = in[2];
            in += 4;
            out += 3;
        }
    }
    return true;
}

bool showOnScreen(std::span<const uint8_t> picture, const data::FramePalette& palette, const ScreenTarget& target)
{
    if (picture.size() != kScreenPictureBytes || target.width <= 0 || target.height <= 0 ||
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
    std::array<uint32_t, 256> colours{};
    for (size_t i = 0; i < colours.size(); ++i)
    {
        colours[i] = toWord(palette[i]);
    }
    const int32_t left = (wide - kScreenPictureWidth) / 2;
    const int32_t top = (high - kScreenPictureHeight) / 2;
    // A picture's pixel (x, y) at the target's index first + x * across + y * down.
    const ptrdiff_t stride = target.stride;
    ptrdiff_t first = 0;
    ptrdiff_t across = 1;
    ptrdiff_t down = stride;
    // The picture's first column and row on the target as it lies there; around it the bars.
    int32_t column = left;
    int32_t line = top;
    switch (target.turn)
    {
    case ScreenTurn::None:
        first = top * stride + left;
        break;
    case ScreenTurn::Clockwise: // the picture's top row at the target's right edge, its left column at the top
        first = left * stride + (target.width - 1 - top);
        across = stride;
        down = -1;
        column = target.width - top - kScreenPictureHeight;
        line = left;
        break;
    case ScreenTurn::Anticlockwise: // the top row at the left edge, the left column at the bottom
        first = (target.height - 1 - left) * stride + top;
        across = -stride;
        down = 1;
        column = top;
        line = target.height - left - kScreenPictureWidth;
        break;
    }
    uint32_t* const pixels = target.pixels.data();
    const int32_t columns = turned ? kScreenPictureHeight : kScreenPictureWidth;
    const int32_t lines = turned ? kScreenPictureWidth : kScreenPictureHeight;
    for (int32_t y = 0; y < target.height; ++y)
    {
        uint32_t* row = pixels + y * stride;
        const bool beside = y >= line && y < line + lines;
        for (int32_t x = 0; x < (beside ? column : target.width); ++x)
        {
            row[x] = 0;
        }
        for (int32_t x = beside ? column + columns : target.width; x < target.width; ++x)
        {
            row[x] = 0;
        }
    }
    for (int32_t y = 0; y < kScreenPictureHeight; ++y)
    {
        const uint8_t* in = picture.data() + static_cast<size_t>(y) * kScreenPictureWidth;
        uint32_t* out = pixels + first + y * down;
        for (int32_t x = 0; x < kScreenPictureWidth; x += 3)
        {
            out[0] = colours[in[0]];
            out[across] = colours[in[1]];
            out[2 * across] = colours[in[2]];
            in += 3;
            out += 3 * across;
        }
    }
    return true;
}

} // namespace reborn::render::classic
