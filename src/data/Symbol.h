// A symbol (a glyph of the HUD, the dots of the ground and far objects): a head of five 16-bit words and its rows of
// bits, one bit a pixel (.claude/docs/models.md "Symbols"). Holds a view of the bytes given.
#pragma once

#include "core/Types.h"

#include <array>
#include <cstddef>
#include <span>
#include <string_view>

namespace reborn::data
{

#pragma pack(push, 1)

struct REBORN_PACKED SymbolHeadRecord
{
    int16_t width;
    uint16_t height; // the rows; bit 15: the rows' bits are already in drawing order (lowest first)
    int16_t hotX;    // the point of the symbol at the place it is drawn at
    int16_t hotY;
    int16_t bytesPerRow;
};

#pragma pack(pop)

static_assert(sizeof(SymbolHeadRecord) == 10);
static_assert(offsetof(SymbolHeadRecord, width) == 0);
static_assert(offsetof(SymbolHeadRecord, height) == 2);
static_assert(offsetof(SymbolHeadRecord, hotX) == 4);
static_assert(offsetof(SymbolHeadRecord, hotY) == 6);
static_assert(offsetof(SymbolHeadRecord, bytesPerRow) == 8);

// The height's bit that says the rows are in drawing order (the original's first drawing reverses each byte's bits
// and sets it).
inline constexpr uint16_t kSymbolDrawingOrder = 0x8000;

enum class SymbolError : uint8_t
{
    None,
    HeadCutShort, // fewer bytes than the head
    Size,         // a width or bytes per row below 0, or a width wider than its rows' bits
    RowsCutShort, // the rows run past the bytes
};

std::string_view symbolErrorText(SymbolError error);

class Symbol
{
public:
    // The symbol from the bytes' start (bytes after its rows are not its own).
    SymbolError open(std::span<const uint8_t> bytes);

    const SymbolHeadRecord& head() const
    {
        return head_;
    }

    int32_t rows() const
    {
        return head_.height & ~kSymbolDrawingOrder;
    }

    // Its bytes, the head and the rows.
    size_t size() const
    {
        return sizeof(SymbolHeadRecord) + static_cast<size_t>(rows()) * static_cast<size_t>(head_.bytesPerRow);
    }

    // A pixel (x < width, y < rows()): in the file's order the high bit of a row's first byte is its leftmost pixel,
    // in drawing order the low bit.
    bool pixel(int32_t x, int32_t y) const;

private:
    std::span<const uint8_t> rows_;
    SymbolHeadRecord head_{};
};

} // namespace reborn::data
