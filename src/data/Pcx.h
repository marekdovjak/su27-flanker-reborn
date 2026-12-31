// The PCX picture as the original reads it (the start picture SU27.PCX): 8 bits per pixel, its run-length lines and
// its own palette of 256 colours after them (.claude/docs/pictures.md "The PCX picture"). Reads bytes given whole.
#pragma once

#include "core/Types.h"
#include "data/Palette.h"

#include <array>
#include <cstddef>
#include <span>
#include <string_view>

namespace reborn::data
{

#pragma pack(push, 1)
// The head: the file's first 128 bytes (ZSoft's layout). The original reads only the bits per pixel, the top and the
// bottom, and the bytes per line.
struct REBORN_PACKED PcxHeadRecord
{
    uint8_t maker;        // 0x0A
    uint8_t version;      // 5 in SU27.PCX
    uint8_t encoding;     // 1: run-length
    uint8_t bitsPerPixel; // 8 (the original takes nothing else)
    uint16_t left;        // the window, inclusive
    uint16_t top;
    uint16_t right;
    uint16_t bottom;
    uint16_t dpiAcross;
    uint16_t dpiDown;
    std::array<uint8_t, 48> sixteenColours;
    uint8_t reserved;
    uint8_t planes;
    uint16_t bytesPerLine; // the picture's width as the original takes it
    uint16_t paletteKind;
    uint16_t screenWidth;
    uint16_t screenHeight;
    std::array<uint8_t, 54> filler;
};
#pragma pack(pop)

static_assert(sizeof(PcxHeadRecord) == 128);
static_assert(offsetof(PcxHeadRecord, maker) == 0);
static_assert(offsetof(PcxHeadRecord, version) == 1);
static_assert(offsetof(PcxHeadRecord, encoding) == 2);
static_assert(offsetof(PcxHeadRecord, bitsPerPixel) == 3);
static_assert(offsetof(PcxHeadRecord, left) == 4);
static_assert(offsetof(PcxHeadRecord, top) == 6);
static_assert(offsetof(PcxHeadRecord, right) == 8);
static_assert(offsetof(PcxHeadRecord, bottom) == 10);
static_assert(offsetof(PcxHeadRecord, dpiAcross) == 12);
static_assert(offsetof(PcxHeadRecord, dpiDown) == 14);
static_assert(offsetof(PcxHeadRecord, sixteenColours) == 16);
static_assert(offsetof(PcxHeadRecord, reserved) == 64);
static_assert(offsetof(PcxHeadRecord, planes) == 65);
static_assert(offsetof(PcxHeadRecord, bytesPerLine) == 66);
static_assert(offsetof(PcxHeadRecord, paletteKind) == 68);
static_assert(offsetof(PcxHeadRecord, screenWidth) == 70);
static_assert(offsetof(PcxHeadRecord, screenHeight) == 72);
static_assert(offsetof(PcxHeadRecord, filler) == 74);

enum class PcxError : uint8_t
{
    None,
    NoHead,         // shorter than the head
    NotEightBit,    // not 8 bits per pixel
    NoPixels,       // no lines (the bottom above the top) or no bytes per line
    PixelsCutShort, // the file ends inside the runs
    NoPalette,      // fewer than 769 bytes after the runs
    BufferTooSmall, // the caller's pixels are fewer than width x height
    NotOpen,        // decode before a successful open
};

std::string_view pcxErrorText(PcxError error);

class PcxPicture
{
public:
    static constexpr size_t kHeadSize = sizeof(PcxHeadRecord);
    // The palette after the runs: a marker byte (0x0C, not checked by the original), 256 x RGB.
    static constexpr size_t kPaletteSize = 1 + 256 * 3;

    // The head checked; the bytes must live while the picture is used.
    PcxError open(std::span<const uint8_t> file);

    uint16_t width() const
    {
        return width_;
    }

    uint16_t height() const
    {
        return height_;
    }

    // The pixels (width x height bytes, row after row, into the start of the buffer) and the palette; a run goes on
    // across the end of a line, as the original reads it.
    PcxError decode(std::span<uint8_t> pixels, std::array<Rgb, 256>& palette) const;

private:
    std::span<const uint8_t> file_;
    uint16_t width_ = 0;
    uint16_t height_ = 0;
};

// The frame index of a PCX picture's pixel as the original shows it: the pixel + 10 in a byte, with the picture's
// colours 0..235 in the frame's 10..245 (its colours 236..255 are not shown; a pixel of 246..255 lands on 0..9).
constexpr uint8_t pcxFrameIndex(uint8_t pixel)
{
    return static_cast<uint8_t>(pixel + kGameColourBase);
}

// The frame's palette while the picture is shown: its colours 0..235 at the frame's 10..245, the system's colours
// (systemColour) at the others.
FramePalette pcxFramePalette(const std::array<Rgb, 256>& pictureColours);

} // namespace reborn::data
