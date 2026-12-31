#include "data/Font.h"

#include <array>
#include <bit>

namespace reborn::data
{

std::string_view fontErrorText(FontError error)
{
    switch (error)
    {
    case FontError::None:
        return "no error";
    case FontError::NoHead:
        return "shorter than a font's head";
    case FontError::WrongSize:
        return "the font's size is not the one its head gives";
    case FontError::Empty:
        return "a font without rows or columns";
    case FontError::BufferTooSmall:
        return "the buffer is smaller than the converted font";
    case FontError::NotOpen:
        return "no font open";
    }

    return "unknown error";
}

namespace
{
template <typename Record>
Record readRecord(std::span<const uint8_t> file)
{
    std::array<uint8_t, sizeof(Record)> plain;

    for (size_t i = 0; i < plain.size(); ++i)
    {
        plain[i] = file[i];
    }

    return std::bit_cast<Record>(plain);
}
} // namespace

FontError Font::open(std::span<const uint8_t> file)
{
    file_ = {};
    form_ = FontForm::Glyphs;
    width_ = 0;
    height_ = 0;

    if (file.size() < kRowsHeadSize)
    {
        return FontError::NoHead;
    }

    if (file[0] == 0)
    {
        // The older form: its size is the head and a row of 256 bytes per row of a glyph (the height signed, so a
        // negative one fits no file).
        const FontRowsHeadRecord head = readRecord<FontRowsHeadRecord>(file);

        if (head.height < 0 || static_cast<uint64_t>(head.height) * kGlyphs + kRowsHeadSize != file.size())
        {
            return FontError::WrongSize;
        }

        if (head.height == 0)
        {
            return FontError::Empty;
        }

        form_ = FontForm::Rows;
        width_ = kRowsWidth;
        height_ = static_cast<uint16_t>(head.height);
        file_ = file;

        return FontError::None;
    }

    if (file.size() < kHeadSize)
    {
        return FontError::NoHead;
    }

    // The drawing form. The original multiplies in 32 bits, so a head whose product wraps fits a file far smaller than
    // its glyphs; here the size is exact.
    const FontHeadRecord head = readRecord<FontHeadRecord>(file);
    const uint64_t rowBytes = (static_cast<uint64_t>(head.width) + 7) / 8;

    if (static_cast<uint64_t>(head.height) * rowBytes * kGlyphs + kHeadSize != file.size())
    {
        return FontError::WrongSize;
    }

    if (head.width == 0 || head.height == 0)
    {
        return FontError::Empty;
    }

    form_ = FontForm::Glyphs;
    width_ = head.width;
    height_ = head.height;
    file_ = file;

    return FontError::None;
}

FontError Font::convert(std::span<uint8_t> drawing) const
{
    if (width_ == 0)
    {
        return FontError::NotOpen;
    }

    const size_t size = convertedSize();

    if (drawing.size() < size)
    {
        return FontError::BufferTooSmall;
    }

    if (form_ == FontForm::Glyphs)
    {
        for (size_t i = 0; i < kHeadSize; ++i)
        {
            drawing[i] = file_[i];
        }

        for (size_t i = kHeadSize; i < size; ++i)
        {
            drawing[i] = reversedBits(file_[i]);
        }

        return FontError::None;
    }

    // The older form: the kind 1, the width 8, the file's height; glyph g's row r is byte g of the file's row r.
    drawing[0] = static_cast<uint8_t>(kConvertedKind);
    drawing[1] = static_cast<uint8_t>(kConvertedKind >> 8);
    drawing[2] = static_cast<uint8_t>(kRowsWidth);
    drawing[3] = static_cast<uint8_t>(kRowsWidth >> 8);
    drawing[4] = file_[1];
    drawing[5] = file_[2];

    size_t to = kHeadSize;

    for (size_t glyph = 0; glyph < kGlyphs; ++glyph)
    {
        for (size_t row = 0; row < height_; ++row)
        {
            drawing[to++] = reversedBits(file_[kRowsHeadSize + glyph + row * kGlyphs]);
        }
    }

    return FontError::None;
}

bool fontPixel(std::span<const uint8_t> drawing, uint8_t glyph, uint32_t x, uint32_t y)
{
    if (drawing.size() < Font::kHeadSize)
    {
        return false;
    }

    const FontHeadRecord head = readRecord<FontHeadRecord>(drawing);

    if (x >= head.width || y >= head.height)
    {
        return false;
    }

    const size_t rowBytes = (static_cast<size_t>(head.width) + 7) / 8;
    const size_t at = Font::kHeadSize + (static_cast<size_t>(glyph) * head.height + y) * rowBytes + x / 8;

    if (at >= drawing.size())
    {
        return false;
    }

    return ((drawing[at] >> (x % 8)) & 1) != 0;
}

} // namespace reborn::data
