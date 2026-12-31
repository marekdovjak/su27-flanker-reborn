// data's fonts on files written here, in both forms, whole and damaged; every platform. The game's own fonts:
// FontGameTests.cpp (the desktop, with the game); the original's own conversion:
// tests/unit/fsimcode/FontsOriginalTests.cpp (Windows x86, with the game).
#include "data/Font.h"

#include "unit/Test.h"

#include <array>
#include <cstdint>
#include <span>

using namespace reborn::data;

namespace
{
// Static: a font of 256 glyphs is more than a Symbian thread's stack should carry.
std::array<uint8_t, 6 + 256 * 2 * 3 + 16> fileBytes;
std::array<uint8_t, 6 + 256 * 2 * 3 + 16> drawnBytes;

std::span<uint8_t> file(size_t size)
{
    return std::span<uint8_t>(fileBytes.data(), size);
}

void set16(size_t at, uint32_t value)
{
    fileBytes[at] = static_cast<uint8_t>(value);
    fileBytes[at + 1] = static_cast<uint8_t>(value >> 8);
}

// A glyph byte made from its place, so that every byte differs from its neighbours.
uint8_t pattern(size_t glyph, size_t row, size_t column)
{
    return static_cast<uint8_t>(glyph * 7 + row * 37 + column * 101 + 1);
}

// The older form: byte 0 is 0, the height, then row r of every glyph (glyph g's byte at 3 + g + 256 r).
std::span<uint8_t> rowsFont(int16_t height)
{
    fileBytes[0] = 0;
    set16(1, static_cast<uint16_t>(height));

    for (size_t row = 0; row < static_cast<size_t>(height); ++row)
    {
        for (size_t glyph = 0; glyph < 256; ++glyph)
        {
            fileBytes[3 + glyph + row * 256] = pattern(glyph, row, 0);
        }
    }

    return file(3 + 256 * static_cast<size_t>(height));
}

// The drawing form: the kind, the width, the height, then glyph after glyph, row after row.
std::span<uint8_t> glyphsFont(uint16_t kind, uint16_t width, uint16_t height)
{
    const size_t rowBytes = (static_cast<size_t>(width) + 7) / 8;

    set16(0, kind);
    set16(2, width);
    set16(4, height);

    for (size_t glyph = 0; glyph < 256; ++glyph)
    {
        for (size_t row = 0; row < height; ++row)
        {
            for (size_t column = 0; column < rowBytes; ++column)
            {
                fileBytes[6 + (glyph * height + row) * rowBytes + column] = pattern(glyph, row, column);
            }
        }
    }

    return file(6 + 256 * rowBytes * height);
}

FontError opened(std::span<const uint8_t> bytes)
{
    Font font;

    return font.open(bytes);
}
} // namespace

TEST_CASE("font: the bits of a byte reversed")
{
    CHECK(reversedBits(0x00) == 0x00);
    CHECK(reversedBits(0x80) == 0x01);
    CHECK(reversedBits(0x01) == 0x80);
    CHECK(reversedBits(0xF0) == 0x0F);
    CHECK(reversedBits(0x38) == 0x1C);
    CHECK(reversedBits(0xA5) == 0xA5);

    for (uint32_t value = 0; value < 256; ++value)
    {
        CHECK(reversedBits(reversedBits(static_cast<uint8_t>(value))) == value);
    }
}

TEST_CASE("font: the older form transposed into glyphs")
{
    const std::span<uint8_t> bytes = rowsFont(3);
    Font font;

    REQUIRE(font.open(bytes) == FontError::None);
    CHECK(font.form() == FontForm::Rows);
    CHECK(font.width() == 8);
    CHECK(font.height() == 3);
    CHECK(font.rowBytes() == 1);
    CHECK(font.glyphSize() == 3);
    CHECK(font.convertedSize() == bytes.size() + 3);

    const std::span<uint8_t> drawing(drawnBytes.data(), font.convertedSize());

    REQUIRE(font.convert(drawing) == FontError::None);

    // The head {1, 8, height}.
    CHECK(drawing[0] == 1);
    CHECK(drawing[1] == 0);
    CHECK(drawing[2] == 8);
    CHECK(drawing[3] == 0);
    CHECK(drawing[4] == 3);
    CHECK(drawing[5] == 0);

    bool same = true;

    for (size_t glyph = 0; glyph < 256; ++glyph)
    {
        for (size_t row = 0; row < 3; ++row)
        {
            same = same && drawing[6 + glyph * 3 + row] == reversedBits(pattern(glyph, row, 0));
        }
    }

    CHECK(same);

    // The file's leftmost pixel is its byte's high bit.
    bool pixels = true;

    for (uint32_t x = 0; x < 8; ++x)
    {
        pixels = pixels && fontPixel(drawing, 'A', x, 2) == (((pattern('A', 2, 0) >> (7 - x)) & 1) != 0);
    }

    CHECK(pixels);
    CHECK_FALSE(fontPixel(drawing, 'A', 8, 0));
    CHECK_FALSE(fontPixel(drawing, 'A', 0, 3));
}

TEST_CASE("font: the drawing form, its bits reversed in each byte")
{
    // 12 pixels wide: two bytes a row, the second's low 4 bits past the width.
    const std::span<uint8_t> bytes = glyphsFont(0x0201, 12, 3);
    Font font;

    REQUIRE(font.open(bytes) == FontError::None);
    CHECK(font.form() == FontForm::Glyphs);
    CHECK(font.width() == 12);
    CHECK(font.height() == 3);
    CHECK(font.rowBytes() == 2);
    CHECK(font.glyphSize() == 6);
    CHECK(font.convertedSize() == bytes.size());

    const std::span<uint8_t> drawing(drawnBytes.data(), font.convertedSize());

    REQUIRE(font.convert(drawing) == FontError::None);

    // The head as the file has it, the kind too.
    for (size_t i = 0; i < 6; ++i)
    {
        CHECK(drawing[i] == bytes[i]);
    }

    bool same = true;

    for (size_t i = 6; i < bytes.size(); ++i)
    {
        same = same && drawing[i] == reversedBits(bytes[i]);
    }

    CHECK(same);

    bool pixels = true;

    for (uint32_t x = 0; x < 12; ++x)
    {
        const uint8_t byte = pattern(200, 1, x / 8);

        pixels = pixels && fontPixel(drawing, 200, x, 1) == (((byte >> (7 - x % 8)) & 1) != 0);
    }

    CHECK(pixels);
    CHECK_FALSE(fontPixel(drawing, 200, 12, 1));
    CHECK_FALSE(fontPixel(drawing.first(5), 0, 0, 0));
    CHECK_FALSE(fontPixel(drawing.first(drawing.size() - 1), 255, 11, 2));

    // 6 pixels wide, one byte a row.
    const std::span<uint8_t> narrow = glyphsFont(1, 6, 2);

    REQUIRE(font.open(narrow) == FontError::None);
    CHECK(font.width() == 6);
    CHECK(font.rowBytes() == 1);
    CHECK(font.convertedSize() == 6 + 512);
    REQUIRE(font.convert(std::span<uint8_t>(drawnBytes.data(), font.convertedSize())) == FontError::None);
    CHECK(drawnBytes[6 + 255 * 2 + 1] == reversedBits(pattern(255, 1, 0)));
}

TEST_CASE("font: damaged fonts")
{
    // Shorter than a head: 0..2 bytes, and 3..5 of the drawing form.
    CHECK(opened(file(0)) == FontError::NoHead);
    fileBytes[0] = 0;
    CHECK(opened(file(2)) == FontError::NoHead);
    fileBytes[0] = 1;
    CHECK(opened(file(2)) == FontError::NoHead);
    CHECK(opened(file(5)) == FontError::NoHead);

    // The older form a byte short and a byte long; a negative height; no rows.
    CHECK(opened(rowsFont(2).first(3 + 512 - 1)) == FontError::WrongSize);
    CHECK(opened(file(3 + 512 + 1)) == FontError::WrongSize);
    rowsFont(2);
    set16(1, 0xFFFF);
    CHECK(opened(file(3)) == FontError::WrongSize);
    set16(1, 0);
    CHECK(opened(file(3)) == FontError::Empty);

    // The drawing form a byte short and a byte long; no columns, no rows.
    CHECK(opened(glyphsFont(1, 8, 2).first(6 + 512 - 1)) == FontError::WrongSize);
    CHECK(opened(file(6 + 512 + 1)) == FontError::WrongSize);
    glyphsFont(1, 0, 2);
    CHECK(opened(file(6)) == FontError::Empty);
    glyphsFont(1, 8, 0);
    CHECK(opened(file(6)) == FontError::Empty);

    // A head whose glyphs the original's 32-bit product wraps to no bytes: (0xFFFF + 7) / 8 * 0x800 * 256.
    glyphsFont(1, 0xFFFF, 0);
    set16(4, 0x800);
    CHECK(opened(file(6)) == FontError::WrongSize);

    // The size of a drawing form with byte 0 of 0: the older form's, which it does not fit.
    glyphsFont(0x0100, 8, 2);
    CHECK(opened(file(6 + 512)) == FontError::WrongSize);

    // Conversion: not open, a failed open, a buffer a byte short.
    Font font;

    CHECK(font.convert(drawnBytes) == FontError::NotOpen);
    REQUIRE(font.open(rowsFont(2)) == FontError::None);
    CHECK(font.convert(std::span<uint8_t>(drawnBytes.data(), 6 + 512 - 1)) == FontError::BufferTooSmall);
    CHECK(font.open(file(2)) == FontError::NoHead);
    CHECK(font.width() == 0);
    CHECK(font.convert(drawnBytes) == FontError::NotOpen);
}
