#include "data/Symbol.h"

#include <bit>

namespace reborn::data
{

std::string_view symbolErrorText(SymbolError error)
{
    switch (error)
    {
    case SymbolError::None:
        return "no error";
    case SymbolError::HeadCutShort:
        return "a symbol's head is cut short";
    case SymbolError::Size:
        return "a symbol's width or bytes per row are wrong";
    case SymbolError::RowsCutShort:
        return "a symbol's rows run past its bytes";
    }

    return "an unknown error";
}

SymbolError Symbol::open(std::span<const uint8_t> bytes)
{
    *this = Symbol();

    if (bytes.size() < sizeof(SymbolHeadRecord))
    {
        return SymbolError::HeadCutShort;
    }

    std::array<uint8_t, sizeof(SymbolHeadRecord)> plain{};

    for (size_t i = 0; i < plain.size(); ++i)
    {
        plain[i] = bytes[i];
    }

    const SymbolHeadRecord head = std::bit_cast<SymbolHeadRecord>(plain);

    if (head.width < 0 || head.bytesPerRow < 0 || head.width > 8 * int32_t{head.bytesPerRow})
    {
        return SymbolError::Size;
    }

    const size_t rows = static_cast<size_t>(head.height & ~kSymbolDrawingOrder);
    const size_t size = rows * static_cast<size_t>(head.bytesPerRow);

    if (bytes.size() - sizeof(SymbolHeadRecord) < size)
    {
        return SymbolError::RowsCutShort;
    }

    head_ = head;
    rows_ = bytes.subspan(sizeof(SymbolHeadRecord), size);

    return SymbolError::None;
}

bool Symbol::pixel(int32_t x, int32_t y) const
{
    const uint8_t byte =
        rows_[static_cast<size_t>(y) * static_cast<size_t>(head_.bytesPerRow) + static_cast<size_t>(x >> 3)];
    const int32_t bit = (head_.height & kSymbolDrawingOrder) != 0 ? (x & 7) : 7 - (x & 7);

    return ((byte >> bit) & 1) != 0;
}

} // namespace reborn::data
