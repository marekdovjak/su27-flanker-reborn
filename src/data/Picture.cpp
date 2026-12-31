#include "data/Picture.h"

#include <array>

namespace reborn::data
{

namespace
{
uint16_t read16(std::span<const uint8_t> bytes, size_t at)
{
    return static_cast<uint16_t>(bytes[at] | bytes[at + 1] << 8);
}

uint32_t read32(std::span<const uint8_t> bytes, size_t at)
{
    return static_cast<uint32_t>(read16(bytes, at)) | static_cast<uint32_t>(read16(bytes, at + 2)) << 16;
}

// A row of form 2 checked: its count of runs and every run inside the picture's size.
bool rowInside(std::span<const uint8_t> bytes, uint32_t at, uint32_t start, uint32_t size)
{
    if (at < start || at > size || size - at < 2)
    {
        return false;
    }

    const uint32_t runs = read16(bytes, at);

    if (runs >= 0x8000)
    {
        return false;
    }

    at += 2;

    for (uint32_t run = 0; run < runs; ++run)
    {
        if (size - at < 4)
        {
            return false;
        }

        const uint32_t length = read16(bytes, at + 2);

        at += 4;

        if (length > Picture::kMaxRun || size - at < length)
        {
            return false;
        }

        at += length;
    }

    return true;
}
} // namespace

std::string_view pictureErrorText(PictureError error)
{
    switch (error)
    {
    case PictureError::None:
        return "no error";
    case PictureError::NoHead:
        return "shorter than a picture's head";
    case PictureError::NotPicture:
        return "not a picture (no 'I')";
    case PictureError::UnknownForm:
        return "a picture of an unknown form";
    case PictureError::Colours:
        return "a picture's count of colours is out of range";
    case PictureError::CutShort:
        return "the picture is cut short";
    case PictureError::Rows:
        return "a row of the picture lies outside it";
    }

    return "unknown error";
}

PictureError Picture::open(std::span<uint8_t> bytes)
{
    bytes_ = {};

    if (bytes.size() < kPlainHeadSize)
    {
        return PictureError::NoHead;
    }

    const uint16_t kind = read16(bytes, 0);

    if ((kind & 0xFF) != kTag)
    {
        return PictureError::NotPicture;
    }

    if ((kind >> 8) > 2)
    {
        return PictureError::UnknownForm;
    }

    const PictureForm form = static_cast<PictureForm>(kind >> 8);
    const uint16_t width = read16(bytes, 2);
    const uint16_t height = read16(bytes, 4);
    const uint64_t pixels = static_cast<uint64_t>(width) * height;
    int16_t hotX = 0;
    int16_t hotY = 0;
    uint16_t colours = 0;
    uint64_t pixelsAt = kPlainHeadSize;
    uint64_t size = 0;

    if (form != PictureForm::Plain)
    {
        if (bytes.size() < kHeadSize)
        {
            return PictureError::NoHead;
        }

        hotX = static_cast<int16_t>(read16(bytes, 6));
        hotY = static_cast<int16_t>(read16(bytes, 8));

        const int16_t count = static_cast<int16_t>(read16(bytes, 10));

        if (count < 0 || count > 255)
        {
            return PictureError::Colours;
        }

        colours = static_cast<uint16_t>(count);
        pixelsAt = kHeadSize + static_cast<uint64_t>(colours) * kColourSize;
    }

    if (form == PictureForm::Runs)
    {
        const uint64_t tableEnd = pixelsAt + (static_cast<uint64_t>(height) + 1) * 4;

        if (bytes.size() < tableEnd)
        {
            return PictureError::CutShort;
        }

        size = read32(bytes, static_cast<size_t>(pixelsAt + static_cast<uint64_t>(height) * 4));

        if (size > bytes.size())
        {
            return PictureError::CutShort;
        }

        for (uint32_t row = 0; row < height; ++row)
        {
            const uint32_t at = read32(bytes, static_cast<size_t>(pixelsAt + row * 4));

            if (!rowInside(bytes, at, static_cast<uint32_t>(tableEnd), static_cast<uint32_t>(size)))
            {
                return PictureError::Rows;
            }
        }
    }
    else
    {
        size = pixelsAt + pixels;

        if (size > bytes.size())
        {
            return PictureError::CutShort;
        }
    }

    bytes_ = bytes;
    form_ = form;
    width_ = width;
    height_ = height;
    hotX_ = hotX;
    hotY_ = hotY;
    colourCount_ = colours;
    pixelsAt_ = static_cast<uint32_t>(pixelsAt);
    size_ = static_cast<uint32_t>(size);

    return PictureError::None;
}

PictureColourRecord Picture::colour(uint16_t index) const
{
    const size_t at = kHeadSize + static_cast<size_t>(index) * kColourSize;

    return {bytes_[at], bytes_[at + 1], bytes_[at + 2], bytes_[at + 3]};
}

uint32_t Picture::rowOffset(uint16_t row) const
{
    return read32(bytes_, pixelsAt_ + static_cast<size_t>(row) * 4);
}

void Picture::remap(const GamePalette& palette, const PictureLight& light)
{
    if (!isOpen() || form_ == PictureForm::Plain)
    {
        return;
    }

    std::array<uint8_t, 256> table{};

    for (uint16_t i = 0; i < colourCount_; ++i)
    {
        const size_t at = kHeadSize + static_cast<size_t>(i) * kColourSize;
        const uint8_t colour = pictureColour(palette, light, bytes_[at + 1], bytes_[at + 2], bytes_[at + 3]);

        table[bytes_[at]] = static_cast<uint8_t>(kGameColourBase + colour);
        bytes_[at] = table[bytes_[at]];
    }

    if (form_ == PictureForm::Colours)
    {
        const size_t count = static_cast<size_t>(width_) * height_;

        for (size_t i = 0; i < count; ++i)
        {
            uint8_t& pixel = bytes_[pixelsAt_ + i];

            pixel = table[pixel];
        }

        return;
    }

    for (uint16_t row = 0; row < height_; ++row)
    {
        size_t at = rowOffset(row);
        const uint32_t runs = read16(bytes_, at);

        at += 2;

        for (uint32_t run = 0; run < runs; ++run)
        {
            const uint32_t length = read16(bytes_, at + 2);

            at += 4;

            for (uint32_t i = 0; i < length; ++i, ++at)
            {
                bytes_[at] = table[bytes_[at]];
            }
        }
    }
}

bool Picture::expand(std::span<uint8_t> pixels, std::span<uint8_t> drawn) const
{
    const size_t count = static_cast<size_t>(width_) * height_;

    if (!isOpen() || pixels.size() < count || (!drawn.empty() && drawn.size() < count))
    {
        return false;
    }

    if (form_ != PictureForm::Runs)
    {
        for (size_t i = 0; i < count; ++i)
        {
            pixels[i] = bytes_[pixelsAt_ + i];

            if (!drawn.empty())
            {
                drawn[i] = 1;
            }
        }

        return true;
    }

    for (size_t i = 0; !drawn.empty() && i < count; ++i)
    {
        drawn[i] = 0;
    }

    for (uint16_t row = 0; row < height_; ++row)
    {
        const size_t line = static_cast<size_t>(row) * width_;
        size_t at = rowOffset(row);
        const uint32_t runs = read16(bytes_, at);

        at += 2;

        uint32_t x = 0;

        for (uint32_t run = 0; run < runs; ++run)
        {
            x += read16(bytes_, at);

            const uint32_t length = read16(bytes_, at + 2);

            at += 4;

            for (uint32_t i = 0; i < length; ++i, ++x)
            {
                if (x < width_)
                {
                    pixels[line + x] = bytes_[at + i];

                    if (!drawn.empty())
                    {
                        drawn[line + x] = 1;
                    }
                }
            }

            at += length;
        }
    }

    return true;
}

} // namespace reborn::data
