#include "data/HudLayout.h"

#include <bit>

namespace reborn::data
{

namespace
{
template <typename Record>
Record recordAt(std::span<const uint8_t> bytes, size_t at)
{
    std::array<uint8_t, sizeof(Record)> plain;

    for (size_t i = 0; i < plain.size(); ++i)
    {
        plain[i] = bytes[at + i];
    }

    return std::bit_cast<Record>(plain);
}
} // namespace

std::string_view hudLayoutErrorText(HudLayoutError error)
{
    switch (error)
    {
    case HudLayoutError::None:
        return "no error";
    case HudLayoutError::CutShort:
        return "the HUD's layout is shorter than its head";
    case HudLayoutError::Glyph:
        return "a glyph of the HUD's layout does not read";
    case HudLayoutError::Shape:
        return "the HUD's aircraft symbol runs past the file";
    }

    return "an unknown error";
}

HudLayoutError HudLayout::open(std::span<const uint8_t> file)
{
    *this = HudLayout();

    if (file.size() < sizeof(HudLayoutRecord))
    {
        return HudLayoutError::CutShort;
    }

    const HudLayoutRecord head = recordAt<HudLayoutRecord>(file, 0);

    // Every glyph the layout names, with the byte of the word that names it.
    struct Named
    {
        uint16_t offset;
        size_t at;
    };

    std::array<Named, 22> glyphs{};
    size_t count = 0;

    for (size_t i = 0; i < head.glyphs.size(); ++i)
    {
        glyphs[count++] = {head.glyphs[i], 2 * i};
    }

    glyphs[count++] = {head.headingTapeLayout.frameGlyph,
                       offsetof(HudLayoutRecord, headingTapeLayout) + offsetof(HudTapeRecord, frameGlyph)};
    glyphs[count++] = {head.headingTapeLayout.ticksGlyph,
                       offsetof(HudLayoutRecord, headingTapeLayout) + offsetof(HudTapeRecord, ticksGlyph)};
    glyphs[count++] = {head.rangeScaleLayout.glyph,
                       offsetof(HudLayoutRecord, rangeScaleLayout) + offsetof(HudScaleRecord, glyph)};
    glyphs[count++] = {head.rangeMarkGlyph, offsetof(HudLayoutRecord, rangeMarkGlyph)};
    glyphs[count++] = {head.landingScaleLayout.glyph,
                       offsetof(HudLayoutRecord, landingScaleLayout) + offsetof(HudScaleRecord, glyph)};
    glyphs[count++] = {head.landingMarkGlyph, offsetof(HudLayoutRecord, landingMarkGlyph)};

    for (size_t i = 0; i < count; ++i)
    {
        if (glyphs[i].offset == 0)
        {
            continue;
        }

        Symbol symbol;

        if (glyphs[i].offset < kHudOffsetBase || glyphs[i].offset - kHudOffsetBase > file.size() ||
            symbol.open(file.subspan(glyphs[i].offset - kHudOffsetBase)) != SymbolError::None)
        {
            badOffset_ = glyphs[i].at;
            return HudLayoutError::Glyph;
        }
    }

    if (head.aircraftSymbol != 0)
    {
        const size_t at = static_cast<size_t>(head.aircraftSymbol) - kHudOffsetBase;

        if (head.aircraftSymbol < kHudOffsetBase || at > file.size() || file.size() - at < sizeof(HudShapeHead))
        {
            badOffset_ = offsetof(HudLayoutRecord, aircraftSymbol);
            return HudLayoutError::Shape;
        }

        const HudShapeHead shape = recordAt<HudShapeHead>(file, at);

        if (shape.count < 0 ||
            (file.size() - at - sizeof(HudShapeHead)) / sizeof(HudPlace) < static_cast<size_t>(shape.count))
        {
            badOffset_ = at;
            return HudLayoutError::Shape;
        }
    }

    file_ = file;
    head_ = head;

    return HudLayoutError::None;
}

Symbol HudLayout::glyph(uint16_t offset) const
{
    Symbol symbol;

    symbol.open(file_.subspan(offset - kHudOffsetBase));

    return symbol;
}

HudShapeHead HudLayout::aircraftSymbolHead() const
{
    if (head_.aircraftSymbol == 0)
    {
        return {};
    }

    return recordAt<HudShapeHead>(file_, head_.aircraftSymbol - kHudOffsetBase);
}

HudPlace HudLayout::aircraftSymbolPoint(int32_t index) const
{
    return recordAt<HudPlace>(file_, head_.aircraftSymbol - kHudOffsetBase + sizeof(HudShapeHead) +
                                         sizeof(HudPlace) * static_cast<size_t>(index));
}

} // namespace reborn::data
