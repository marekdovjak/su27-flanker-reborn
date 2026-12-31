#include "scene/PictureLooks.h"

#include "core/X86.h"

#include <bit>

namespace reborn::scene
{

namespace x86 = core::x86;

namespace
{
constexpr int16_t kBelowEverything = static_cast<int16_t>(0x8201);
} // namespace

uint32_t SkyBands::setGroundLevels(int32_t y)
{
    uint32_t past = 0;

    const auto setLevel = [&](int32_t index, int16_t level)
    {
        if (index < 0 || index >= count_)
        {
            ++past;
            return;
        }

        bands_[static_cast<size_t>(index)].level = level;
    };

    int16_t left = x86::sub(head_.groundCount, int16_t{1});
    int32_t index = int32_t{head_.groundFirst} + left;
    int32_t level = x86::neg(x86::sar(y, 1));

    setLevel(index, kBelowEverything);
    --index;

    for (left = x86::sub(left, int16_t{1}); left >= 0; left = x86::sub(left, int16_t{1}), --index)
    {
        setLevel(index, level >= -0x4000 ? static_cast<int16_t>(level) : kBelowEverything);
        level = x86::sub(level, x86::sar(level, 2));
    }

    return past;
}

int32_t meshFarStyle(int16_t beyond)
{
    const int16_t steps = beyond >= 0x36B0 ? int16_t{7} : static_cast<int16_t>(int32_t{beyond} / 0x6D6);

    return int32_t{steps} + 1;
}

const data::SkyBandRecord* horizonSkyBand(const data::PictureTables& tables)
{
    const int32_t index = int32_t{tables.skyBandsHead.groundFirst} - 1;

    return index < 0 || static_cast<size_t>(index) >= tables.skyBandCount() ||
                   static_cast<size_t>(index) >= tables.skyBands.size()
               ? nullptr
               : &tables.skyBands[static_cast<size_t>(index)];
}

data::Rgb bandColour(const data::PictureTables& tables, const data::SkyBandRecord& band,
                     const data::FramePalette& palette)
{
    // The set bits of the pattern's 4 x 4 (each row's low 4 bits), of 16.
    uint32_t set = 16;

    if (band.pattern < tables.fillPatterns.size())
    {
        set = 0;

        for (size_t row = 0; row < 4; ++row)
        {
            set += static_cast<uint32_t>(
                std::popcount(static_cast<uint32_t>(tables.fillPatterns[band.pattern][row] & 0x0F)));
        }
    }

    const data::Rgb& a = palette[static_cast<uint8_t>(band.colour + data::kGameColourBase)];
    const data::Rgb& b = palette[static_cast<uint8_t>(band.colour2 + data::kGameColourBase)];
    const auto mix = [set](uint8_t x, uint8_t y)
    { return static_cast<uint8_t>((uint32_t{x} * set + uint32_t{y} * (16 - set) + 8) / 16); };

    return {mix(a.r, b.r), mix(a.g, b.g), mix(a.b, b.b)};
}

} // namespace reborn::scene
