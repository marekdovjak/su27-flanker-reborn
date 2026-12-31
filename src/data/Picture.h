// The game's pictures (*.IMG; sw00.img .. sw07.img, htan.img, sun.img) in their three forms: the head, the colours
// they name with RGB, the pixels whole or as runs between transparent gaps; the original's mapping of their colours to
// the game's palette, in place as the original does it (.claude/docs/pictures.md). Reads the bytes given whole.
#pragma once

#include "core/Types.h"
#include "data/Palette.h"

#include <cstddef>
#include <span>
#include <string_view>

namespace reborn::data
{

#pragma pack(push, 1)
// The head: the kind ('I', 0x49, in the low byte, the form in the high byte), the size; forms 1 and 2 go on with the
// hot spot and the count of colours (form 0's pixels start at kPlainHeadSize).
struct REBORN_PACKED PictureHeadRecord
{
    uint16_t kind;
    uint16_t width;
    uint16_t height;
    int16_t hotX; // the point of the picture at the place it is drawn at
    int16_t hotY;
    int16_t colours; // the colour records after the head
};

// A colour the picture names: its own index in the pixels and its RGB (the index becomes the game's frame index when
// the picture is mapped).
struct REBORN_PACKED PictureColourRecord
{
    uint8_t index;
    uint8_t r;
    uint8_t g;
    uint8_t b;
};
#pragma pack(pop)

static_assert(sizeof(PictureHeadRecord) == 12);
static_assert(offsetof(PictureHeadRecord, kind) == 0);
static_assert(offsetof(PictureHeadRecord, width) == 2);
static_assert(offsetof(PictureHeadRecord, height) == 4);
static_assert(offsetof(PictureHeadRecord, hotX) == 6);
static_assert(offsetof(PictureHeadRecord, hotY) == 8);
static_assert(offsetof(PictureHeadRecord, colours) == 10);
static_assert(sizeof(PictureColourRecord) == 4);
static_assert(offsetof(PictureColourRecord, index) == 0);
static_assert(offsetof(PictureColourRecord, r) == 1);
static_assert(offsetof(PictureColourRecord, g) == 2);
static_assert(offsetof(PictureColourRecord, b) == 3);

enum class PictureForm : uint8_t
{
    Plain = 0,   // 0x0049: width x height frame indices from byte 6, no colours
    Colours = 1, // 0x0149: the colours, then width x height pixels
    Runs = 2,    // 0x0249: the colours, an offset per row (and the size), each row's runs with transparent gaps
};

enum class PictureError : uint8_t
{
    None,
    NoHead,      // shorter than its form's head
    NotPicture,  // the kind's low byte is not 'I'
    UnknownForm, // a form other than 0, 1, 2
    Colours,     // a count of colours below 0 or above 255 (the original draws none of 256 or more)
    CutShort,    // the colours, the pixels or the row offsets past the end of the bytes
    Rows,        // a row's runs outside the picture, a count of runs of 0x8000 or more, a run longer than 0x8000
};

std::string_view pictureErrorText(PictureError error);

class Picture
{
public:
    static constexpr uint8_t kTag = 0x49; // 'I'
    static constexpr size_t kPlainHeadSize = 6;
    static constexpr size_t kHeadSize = sizeof(PictureHeadRecord);
    static constexpr size_t kColourSize = sizeof(PictureColourRecord);
    // The longest run the original's mapping walks (it counts a run's bytes in 16 signed bits).
    static constexpr uint32_t kMaxRun = 0x8000;

    // The picture in the bytes (the file's, or the library's file, copied by the caller: the mapping changes them),
    // every offset and run checked against them. The bytes must live while the picture is used.
    PictureError open(std::span<uint8_t> bytes);

    bool isOpen() const
    {
        return !bytes_.empty();
    }

    PictureForm form() const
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

    int16_t hotX() const
    {
        return hotX_;
    }

    int16_t hotY() const
    {
        return hotY_;
    }

    uint16_t colourCount() const
    {
        return colourCount_;
    }

    // The picture's bytes as the original counts them from its head (the bytes given may go on after them).
    uint32_t size() const
    {
        return size_;
    }

    // The colour record at the index (index < colourCount()).
    PictureColourRecord colour(uint16_t index) const;

    // The original's mapping of the colours, in place: each colour record's RGB to the game's colour with the light
    // (pictureColour) plus kGameColourBase, its index replaced by that; each pixel by the new index of the record that
    // named its index (the last such record), 0 when none did. Form 0 is left as it is. Mapping a mapped picture
    // again (the cockpit's light changes) works on its mapped indices, as the original's does.
    void remap(const GamePalette& palette, const PictureLight& light);

    // The picture into width x height pixels, row after row: forms 0 and 1 whole, form 2 only its runs' pixels (the
    // gaps left as they are), cut at the picture's width as the original's drawing cuts them. `drawn`, when not empty,
    // gets 1 for each pixel written and 0 for each gap. False when a buffer is too small or nothing is open.
    bool expand(std::span<uint8_t> pixels, std::span<uint8_t> drawn) const;

private:
    uint32_t rowOffset(uint16_t row) const;

    std::span<uint8_t> bytes_;
    PictureForm form_ = PictureForm::Plain;
    uint16_t width_ = 0;
    uint16_t height_ = 0;
    int16_t hotX_ = 0;
    int16_t hotY_ = 0;
    uint16_t colourCount_ = 0;
    uint32_t pixelsAt_ = 0; // forms 0 and 1: the pixels; form 2: the row offsets
    uint32_t size_ = 0;
};

} // namespace reborn::data
