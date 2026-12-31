// The game's fonts (*.fnt in FS.LBB) in either of their two forms in the file, converted into the form the original
// draws text from: a head of 6 bytes (a kind, the glyphs' width and height) and 256 glyphs of `height` rows of
// (width + 7) / 8 bytes each, every byte's bits in the opposite order, so the leftmost pixel is bit 0
// (.claude/docs/pictures.md "The fonts"). Reads the bytes given whole.
#pragma once

#include "core/Types.h"

#include <cstddef>
#include <span>
#include <string_view>

namespace reborn::data
{

// The fonts the original loads by name (from FS.LBB, as any data file): the western font at the start (the radio's
// messages, the status line; a missing one ends the game), the 8x8 font (the text's default) and the 8x16 font as the
// drawing starts.
inline constexpr std::string_view kWesternFontName = "fint8x16.fnt";
inline constexpr std::string_view kFont8x8Name = "font8x8.fnt";
inline constexpr std::string_view kFont8x16Name = "font8x16.fnt";

#pragma pack(push, 1)
// The head of the drawing form, in the file and after the conversion. The kind is not read by the original's text
// drawing; the conversion of the older form writes 1.
struct REBORN_PACKED FontHeadRecord
{
    uint16_t kind;
    uint16_t width;  // pixels of a glyph's row (unsigned)
    uint16_t height; // rows of a glyph (unsigned)
};

// The head of the older form: a 0 byte, the rows of a glyph (signed); its glyphs are 8 pixels wide.
struct REBORN_PACKED FontRowsHeadRecord
{
    uint8_t zero;
    int16_t height;
};
#pragma pack(pop)

static_assert(sizeof(FontHeadRecord) == 6);
static_assert(offsetof(FontHeadRecord, kind) == 0);
static_assert(offsetof(FontHeadRecord, width) == 2);
static_assert(offsetof(FontHeadRecord, height) == 4);
static_assert(sizeof(FontRowsHeadRecord) == 3);
static_assert(offsetof(FontRowsHeadRecord, zero) == 0);
static_assert(offsetof(FontRowsHeadRecord, height) == 1);

enum class FontForm : uint8_t
{
    Rows,   // the older form: byte 0 is 0, the height, then each row across all 256 glyphs (8 pixels wide)
    Glyphs, // the drawing form: byte 0 is not 0, the head, then glyph after glyph
};

enum class FontError : uint8_t
{
    None,
    NoHead,         // shorter than its form's head
    WrongSize,      // the file's size is not the one its head gives for either form
    Empty,          // no rows or no columns (the original takes them: its text drawing divides by the width)
    BufferTooSmall, // the caller's bytes are fewer than the converted font
    NotOpen,        // convert before a successful open
};

std::string_view fontErrorText(FontError error);

class Font
{
public:
    static constexpr size_t kGlyphs = 256;
    static constexpr size_t kHeadSize = sizeof(FontHeadRecord);
    static constexpr size_t kRowsHeadSize = sizeof(FontRowsHeadRecord);
    static constexpr uint16_t kRowsWidth = 8;     // the older form's glyphs
    static constexpr uint16_t kConvertedKind = 1; // the kind the conversion of the older form writes

    // The head checked against the file's size as the original checks it (and Empty refused); the bytes must live
    // while the font is used.
    FontError open(std::span<const uint8_t> file);

    FontForm form() const
    {
        return form_;
    }

    uint16_t width() const
    {
        return width_;
    }

    uint16_t height() const
    {
        return height_;
    }

    // The bytes of a glyph's row and of a whole glyph.
    size_t rowBytes() const
    {
        return (static_cast<size_t>(width_) + 7) / 8;
    }

    size_t glyphSize() const
    {
        return rowBytes() * height_;
    }

    // The bytes of the converted font: the head and the 256 glyphs (the older form's file + 3).
    size_t convertedSize() const
    {
        return kHeadSize + kGlyphs * glyphSize();
    }

    // The font in the original's drawing form into the start of the buffer: the older form transposed glyph by glyph
    // under a head {1, 8, height}, the drawing form's head as the file has it; every glyph byte's bits reversed.
    FontError convert(std::span<uint8_t> drawing) const;

private:
    std::span<const uint8_t> file_;
    FontForm form_ = FontForm::Glyphs;
    uint16_t width_ = 0;
    uint16_t height_ = 0;
};

// A pixel of a glyph of a converted font (its head read from the bytes): bit x % 8 of byte x / 8 of row y. False
// outside the glyph or the bytes.
bool fontPixel(std::span<const uint8_t> drawing, uint8_t glyph, uint32_t x, uint32_t y);

// A byte's bits in the opposite order (bit 7 to bit 0, ...), as the original's conversion turns every glyph byte.
constexpr uint8_t reversedBits(uint8_t value)
{
    uint8_t reversed = 0;

    for (int bit = 0; bit < 8; ++bit)
    {
        reversed = static_cast<uint8_t>(reversed | (((value >> bit) & 1) << (7 - bit)));
    }

    return reversed;
}

} // namespace reborn::data
