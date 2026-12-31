#include "data/OverlayTables.h"

#include "data/PeImage.h"

namespace reborn::data
{

namespace
{
std::optional<uint32_t> dwordAt(const PeImage& image, uint32_t address)
{
    const std::optional<std::span<const uint8_t>> bytes = image.bytesAt(address, 4);

    if (!bytes)
    {
        return std::nullopt;
    }

    return static_cast<uint32_t>((*bytes)[0] | (*bytes)[1] << 8 | (*bytes)[2] << 16 |
                                 static_cast<uint32_t>((*bytes)[3]) << 24);
}

std::optional<int16_t> shortAt(const PeImage& image, uint32_t address)
{
    const std::optional<std::span<const uint8_t>> bytes = image.bytesAt(address, 2);

    if (!bytes)
    {
        return std::nullopt;
    }

    return static_cast<int16_t>(static_cast<uint16_t>((*bytes)[0] | (*bytes)[1] << 8));
}

// The text at the address up to its first 0 byte, which must come within kMaxText bytes.
bool textAt(const PeImage& image, uint32_t address, OverlayText& text)
{
    for (size_t i = 0; i < OverlayText::kMaxText; ++i)
    {
        const std::optional<std::span<const uint8_t>> byte = image.bytesAt(address + static_cast<uint32_t>(i), 1);

        if (!byte)
        {
            return false;
        }

        if ((*byte)[0] == 0)
        {
            text.length = static_cast<uint8_t>(i);
            return true;
        }

        text.bytes[i] = static_cast<char>((*byte)[0]);
    }

    return false;
}

// The text an address at the place points to; an address of 0 gives an empty text.
bool textThrough(const PeImage& image, uint32_t place, OverlayText& text)
{
    const std::optional<uint32_t> address = dwordAt(image, place);

    if (!address)
    {
        return false;
    }

    if (*address == 0)
    {
        text = OverlayText{};
        return true;
    }

    return textAt(image, *address, text);
}

// The mode's name's bytes an address at the place points to.
bool nameThrough(const PeImage& image, uint32_t place, std::array<char, kModeNameBytes>& name)
{
    const std::optional<uint32_t> address = dwordAt(image, place);

    if (!address)
    {
        return false;
    }

    const std::optional<std::span<const uint8_t>> bytes = image.bytesAt(*address, kModeNameBytes);

    if (!bytes)
    {
        return false;
    }

    for (size_t i = 0; i < kModeNameBytes; ++i)
    {
        name[i] = static_cast<char>((*bytes)[i]);
    }

    return true;
}
} // namespace

std::optional<OverlayTables> readOverlayTables(std::span<const uint8_t> fsim)
{
    const std::optional<PeImage> image = PeImage::parse(fsim);

    if (!image)
    {
        return std::nullopt;
    }

    OverlayTables t;
    bool ok = textAt(*image, kStatusLineFormatAddress, t.statusLineFormat);

    for (size_t i = 0; ok && i < kViewNames; ++i)
    {
        ok = textThrough(*image, kViewNamesAddress + static_cast<uint32_t>(4 * i), t.viewNames[i]);
    }

    for (size_t i = 0; ok && i < t.sideTexts.size(); ++i)
    {
        ok = textAt(*image, kSideTextsAddress + static_cast<uint32_t>(8 * i), t.sideTexts[i]);
    }

    ok = ok && textAt(*image, kNoSideTextAddress, t.noSide) && textAt(*image, kNoNameTextAddress, t.noName) &&
         textAt(*image, kBlankNameAddress, t.blankName);

    for (size_t i = 0; ok && i < kHudFormats; ++i)
    {
        ok = textAt(*image, kHudFormatsAddress + static_cast<uint32_t>(4 * i), t.hudFormats[i]);
    }

    for (size_t i = 0; ok && i < kMasterModes; ++i)
    {
        ok = nameThrough(*image, kMasterModeNamesAddress + static_cast<uint32_t>(4 * i), t.masterModeNames[i]);
    }

    for (size_t i = 0; ok && i < kNavModes; ++i)
    {
        ok = nameThrough(*image, kNavModeNamesAddress + static_cast<uint32_t>(4 * i), t.navModeNames[i]);
    }

    const std::optional<int16_t> scaleX = shortAt(*image, kHudAngleScaleAddress);
    const std::optional<int16_t> scaleY = shortAt(*image, kHudAngleScaleAddress + 4);
    const std::optional<std::span<const uint8_t>> colour = image->bytesAt(kHudColourAddress, 1);

    ok = ok && scaleX && scaleY && colour && textAt(*image, kFont8x8NameAddress, t.font8x8Name) &&
         textAt(*image, kFont8x16NameAddress, t.font8x16Name) &&
         textAt(*image, kStatusFontNameAddress, t.statusFontName) &&
         textAt(*image, kCockpitPictureNameAddress, t.cockpitPictureName);

    for (size_t i = 0; ok && i < kRadioTexts; ++i)
    {
        ok = textThrough(*image, kRadioTextsAddress + static_cast<uint32_t>(4 * i), t.radioTexts[i]);
    }

    if (!ok)
    {
        return std::nullopt;
    }

    t.hudAngleScaleX = *scaleX;
    t.hudAngleScaleY = *scaleY;
    t.hudColour = (*colour)[0];

    return t;
}

} // namespace reborn::data
