#include "data/Pcx.h"

#include <bit>

namespace reborn::data
{

std::string_view pcxErrorText(PcxError error)
{
    switch (error)
    {
    case PcxError::None:
        return "no error";
    case PcxError::NoHead:
        return "shorter than a PCX head";
    case PcxError::NotEightBit:
        return "not a PCX picture of 8 bits per pixel";
    case PcxError::NoPixels:
        return "a PCX picture without lines";
    case PcxError::PixelsCutShort:
        return "the PCX picture's pixels are cut short";
    case PcxError::NoPalette:
        return "the PCX picture has no palette after its pixels";
    case PcxError::BufferTooSmall:
        return "the buffer is smaller than the picture";
    case PcxError::NotOpen:
        return "no PCX picture open";
    }

    return "unknown error";
}

PcxError PcxPicture::open(std::span<const uint8_t> file)
{
    file_ = {};
    width_ = 0;
    height_ = 0;

    if (file.size() < kHeadSize)
    {
        return PcxError::NoHead;
    }

    std::array<uint8_t, kHeadSize> plain;

    for (size_t i = 0; i < plain.size(); ++i)
    {
        plain[i] = file[i];
    }

    const PcxHeadRecord head = std::bit_cast<PcxHeadRecord>(plain);

    if (head.bitsPerPixel != 8)
    {
        return PcxError::NotEightBit;
    }

    // The lines from the top to the bottom inclusive, as 16-bit values (the original's int of their difference + 1).
    const int32_t lines = static_cast<int32_t>(head.bottom) - static_cast<int32_t>(head.top) + 1;

    if (lines < 1 || head.bytesPerLine == 0)
    {
        return PcxError::NoPixels;
    }

    file_ = file;
    width_ = head.bytesPerLine;
    height_ = static_cast<uint16_t>(lines);

    return PcxError::None;
}

PcxError PcxPicture::decode(std::span<uint8_t> pixels, std::array<Rgb, 256>& palette) const
{
    if (width_ == 0)
    {
        return PcxError::NotOpen;
    }

    const size_t count = static_cast<size_t>(width_) * height_;

    if (pixels.size() < count)
    {
        return PcxError::BufferTooSmall;
    }

    size_t at = kHeadSize;
    uint8_t value = 0;
    int32_t repeat = 0;

    for (size_t i = 0; i < count; ++i)
    {
        if (repeat > 0)
        {
            --repeat;
        }
        else
        {
            if (at >= file_.size())
            {
                return PcxError::PixelsCutShort;
            }

            value = file_[at++];

            if ((value & 0xC0) == 0xC0)
            {
                // A count of 0 writes the byte once, as 1 does.
                const int32_t times = value & 0x3F;

                if (at >= file_.size())
                {
                    return PcxError::PixelsCutShort;
                }

                value = file_[at++];
                repeat = times - 1;
            }
        }

        pixels[i] = value;
    }

    if (file_.size() - at < kPaletteSize)
    {
        return PcxError::NoPalette;
    }

    for (size_t i = 0; i < palette.size(); ++i)
    {
        const size_t colour = at + 1 + 3 * i;

        palette[i] = {file_[colour], file_[colour + 1], file_[colour + 2]};
    }

    return PcxError::None;
}

FramePalette pcxFramePalette(const std::array<Rgb, 256>& pictureColours)
{
    FramePalette palette{};

    for (size_t index = 0; index < palette.size(); ++index)
    {
        const uint8_t frameIndex = static_cast<uint8_t>(index);
        const bool game = frameIndex >= kGameColourBase && frameIndex < kGameColourBase + GamePalette::kColours;

        palette[index] = game ? pictureColours[index - kGameColourBase] : systemColour(frameIndex);
    }

    return palette;
}

} // namespace reborn::data
