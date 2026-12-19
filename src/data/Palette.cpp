#include "data/Palette.h"

#include "core/X86.h"
#include "data/PeImage.h"

#include <bit>

namespace reborn::data
{

namespace
{
int32_t distance(uint32_t a, uint32_t b)
{
    const int32_t difference = static_cast<int32_t>(a) - static_cast<int32_t>(b);
    return difference < 0 ? -difference : difference;
}
} // namespace

Rgb GamePalette::frameColour(uint8_t frameIndex) const
{
    if (frameIndex < kGameColourBase || frameIndex >= kGameColourBase + kColours)
    {
        return {};
    }
    return colours[frameIndex - kGameColourBase];
}

std::optional<GamePalette> readGamePalette(std::span<const uint8_t> fsim)
{
    const std::optional<PeImage> image = PeImage::parse(fsim);
    if (!image)
    {
        return std::nullopt;
    }
    const auto colours = image->bytesAt(kGameColoursAddress, GamePalette::kColours * 3);
    const auto count = image->bytesAt(kNearestCountAddress, 4);
    const auto kept = image->bytesAt(kKeptColoursAddress, GamePalette::kKeptColours * sizeof(KeptColourRecord));
    if (!colours || !count || !kept)
    {
        return std::nullopt;
    }
    GamePalette palette;
    for (size_t i = 0; i < GamePalette::kColours; ++i)
    {
        palette.colours[i] = {(*colours)[3 * i], (*colours)[3 * i + 1], (*colours)[3 * i + 2]};
    }
    std::array<uint8_t, 4> countBytes;
    for (size_t i = 0; i < countBytes.size(); ++i)
    {
        countBytes[i] = (*count)[i];
    }
    palette.nearestCount = std::bit_cast<int32_t>(countBytes);
    if (palette.nearestCount < 1 || palette.nearestCount > static_cast<int32_t>(GamePalette::kColours))
    {
        return std::nullopt;
    }
    for (size_t i = 0; i < GamePalette::kKeptColours; ++i)
    {
        std::array<uint8_t, sizeof(KeptColourRecord)> plain;
        for (size_t j = 0; j < plain.size(); ++j)
        {
            plain[j] = (*kept)[i * sizeof(KeptColourRecord) + j];
        }
        const KeptColourRecord record = std::bit_cast<KeptColourRecord>(plain);
        palette.kept[i] = {record.r, record.g, record.b, record.index};
    }
    return palette;
}

uint8_t nearestColour(const GamePalette& palette, uint32_t r, uint32_t g, uint32_t b)
{
    r &= 0xFC;
    g &= 0xFC;
    b &= 0xFC;
    uint8_t best = 0;
    int32_t bestDistance = 1000;
    for (int32_t i = 0; i < palette.nearestCount; ++i)
    {
        const Rgb& colour = palette.colours[static_cast<size_t>(i)];
        const int32_t sum =
            distance(colour.b & 0xFCu, b) + distance(colour.g & 0xFCu, g) + distance(colour.r & 0xFCu, r);
        if (sum == 0)
        {
            return static_cast<uint8_t>(i);
        }
        if (sum < bestDistance)
        {
            bestDistance = sum;
            best = static_cast<uint8_t>(i);
        }
    }
    return best;
}

uint8_t pictureColour(const GamePalette& palette, const PictureLight& light, uint32_t r, uint32_t g, uint32_t b)
{
    if (light.kept != 0)
    {
        const size_t kept = light.kept < GamePalette::kKeptColours ? light.kept : GamePalette::kKeptColours;
        for (size_t i = 0; i < kept; ++i)
        {
            const KeptColour& colour = palette.kept[i];
            if (colour.r == r && colour.g == g && colour.b == b)
            {
                return colour.index;
            }
        }
        if (light.brightness != 0x4000)
        {
            // imul and sar 14 in 32 bits, as the original darkens each component.
            r = static_cast<uint32_t>(core::x86::sar(core::x86::mul(light.brightness, static_cast<int32_t>(r)), 14));
            g = static_cast<uint32_t>(core::x86::sar(core::x86::mul(light.brightness, static_cast<int32_t>(g)), 14));
            b = static_cast<uint32_t>(core::x86::sar(core::x86::mul(light.brightness, static_cast<int32_t>(b)), 14));
        }
    }
    return nearestColour(palette, r, g, b);
}

} // namespace reborn::data
