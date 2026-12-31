#include "data/PictureTables.h"

#include "data/PeImage.h"

#include <bit>

namespace reborn::data
{

namespace
{
template <typename Record>
std::optional<Record> recordAt(const PeImage& image, uint32_t address)
{
    const std::optional<std::span<const uint8_t>> bytes = image.bytesAt(address, static_cast<uint32_t>(sizeof(Record)));

    if (!bytes)
    {
        return std::nullopt;
    }

    std::array<uint8_t, sizeof(Record)> plain{};

    for (size_t i = 0; i < plain.size(); ++i)
    {
        plain[i] = (*bytes)[i];
    }

    return std::bit_cast<Record>(plain);
}

// Count records one after another from an address.
template <typename Record, size_t Count>
bool recordsAt(const PeImage& image, uint32_t address, size_t count, std::array<Record, Count>& records)
{
    for (size_t i = 0; i < count; ++i)
    {
        const std::optional<Record> record =
            recordAt<Record>(image, address + static_cast<uint32_t>(i * sizeof(Record)));

        if (!record)
        {
            return false;
        }

        records[i] = *record;
    }

    return true;
}

// The address a slot of the view camera's tables holds.
std::optional<uint32_t> tableAddress(const PeImage& image, uint32_t slot)
{
    return recordAt<uint32_t>(image, kColourTablesAddress + slot);
}
} // namespace

std::optional<PictureTables> readPictureTables(std::span<const uint8_t> fsim)
{
    const std::optional<PeImage> image = PeImage::parse(fsim);

    if (!image)
    {
        return std::nullopt;
    }

    PictureTables tables;

    const std::optional<uint32_t> bands = tableAddress(*image, kSkyBandsSlot);
    const std::optional<SkyBandsHead> head = bands ? recordAt<SkyBandsHead>(*image, *bands) : std::nullopt;

    if (!head || head->groundFirst < 0 || head->groundCount < 0)
    {
        return std::nullopt;
    }

    tables.skyBandsHead = *head;

    const uint32_t firstBand = *bands + static_cast<uint32_t>(sizeof(SkyBandsHead));

    if (tables.skyBandCount() > kSkyBandsMax || !recordsAt(*image, firstBand, tables.skyBandCount(), tables.skyBands))
    {
        return std::nullopt;
    }

    // The record after the table, as the smooth driver's sky reads the last band's next colour there.
    if (tables.skyBandCount() < kSkyBandsMax)
    {
        const std::optional<SkyBandRecord> after = recordAt<SkyBandRecord>(
            *image, firstBand + static_cast<uint32_t>(sizeof(SkyBandRecord) * tables.skyBandCount()));

        if (after)
        {
            tables.skyBands[tables.skyBandCount()] = *after;
        }
    }

    const std::optional<uint32_t> ground = tableAddress(*image, kGroundStylesSlot);
    const std::optional<uint32_t> mesh = tableAddress(*image, kMeshStylesSlot);

    if (!ground || !mesh || !recordsAt(*image, *ground, kGroundStyles, tables.groundStyles) ||
        !recordsAt(*image, *mesh, kMeshStyles, tables.meshStyles) ||
        !recordsAt(*image, kTvGroundStylesAddress, kGroundStyles, tables.tvGroundStyles) ||
        !recordsAt(*image, kScopeGroundStylesAddress, kGroundStyles, tables.scopeGroundStyles))
    {
        return std::nullopt;
    }

    const std::optional<std::array<uint8_t, kColourRamps>> radarRamps =
        recordAt<std::array<uint8_t, kColourRamps>>(*image, kRadarColourRampsAddress);

    if (!radarRamps)
    {
        return std::nullopt;
    }

    tables.radarColourRamps = *radarRamps;

    const std::optional<std::array<uint8_t, kColourRamps>> scale =
        recordAt<std::array<uint8_t, kColourRamps>>(*image, kRampScaleAddress);

    if (!scale)
    {
        return std::nullopt;
    }

    tables.rampScale = *scale;

    const std::optional<uint32_t> ramps = recordAt<uint32_t>(*image, kColourRampsAddress);
    const std::optional<std::array<uint8_t, kColourRamps>> rampTable =
        ramps ? recordAt<std::array<uint8_t, kColourRamps>>(*image, *ramps) : std::nullopt;
    const std::optional<std::array<int16_t, kDefaultColours>> brightness =
        recordAt<std::array<int16_t, kDefaultColours>>(*image, kDefaultBrightnessAddress);
    const std::optional<std::array<uint8_t, kDefaultColours>> defaultRamps =
        recordAt<std::array<uint8_t, kDefaultColours>>(*image, kDefaultRampsAddress);

    if (!rampTable || !brightness || !defaultRamps)
    {
        return std::nullopt;
    }

    tables.colourRamps = *rampTable;
    tables.defaultBrightness = *brightness;
    tables.defaultRamps = *defaultRamps;

    for (size_t i = 0; i < kDotSymbols; ++i)
    {
        const std::optional<uint32_t> address =
            recordAt<uint32_t>(*image, kDotSymbolsAddress + static_cast<uint32_t>(4 * i));
        const std::optional<SymbolHeadRecord> symbolHead =
            address ? recordAt<SymbolHeadRecord>(*image, *address) : std::nullopt;

        if (!symbolHead)
        {
            return std::nullopt;
        }

        // The head says how many bytes the symbol has; they must fit their room and read as a symbol.
        const auto plain = std::bit_cast<std::array<uint8_t, sizeof(SymbolHeadRecord)>>(*symbolHead);
        Symbol probe;
        std::array<uint8_t, sizeof(DotSymbolBytes::bytes)> room{};

        for (size_t k = 0; k < plain.size(); ++k)
        {
            room[k] = plain[k];
        }

        if (probe.open(room) != SymbolError::None)
        {
            return std::nullopt;
        }

        const std::optional<std::span<const uint8_t>> bytes =
            image->bytesAt(*address, static_cast<uint32_t>(probe.size()));

        if (!bytes)
        {
            return std::nullopt;
        }

        for (size_t k = 0; k < bytes->size(); ++k)
        {
            tables.dotSymbols[i].bytes[k] = (*bytes)[k];
        }
    }

    if (!recordsAt(*image, kFillPatternsAddress, kFillPatterns, tables.fillPatterns))
    {
        return std::nullopt;
    }

    const std::optional<std::array<uint16_t, kModelColourSlots>> colours =
        recordAt<std::array<uint16_t, kModelColourSlots>>(*image, kDefaultModelColoursAddress);

    if (!colours)
    {
        return std::nullopt;
    }

    tables.defaultModelColours = *colours;

    if (!recordsAt(*image, kGroundDotPointsAddress, kGroundDotPoints, tables.groundDotPoints) ||
        !recordsAt(*image, kTileRadiiAddress, kTileLevels, tables.tileRadii) ||
        !recordsAt(*image, kSceneSlotsAddress, kSceneSlots, tables.sceneSlots))
    {
        return std::nullopt;
    }

    const std::optional<uint8_t> lodShift = recordAt<uint8_t>(*image, kModelLodShiftAddress);
    const std::optional<uint32_t> seed = recordAt<uint32_t>(*image, kDrawSeedAddress);
    const std::optional<int32_t> detail = recordAt<int32_t>(*image, kObjectDetailAddress);

    if (!lodShift || !seed || !detail)
    {
        return std::nullopt;
    }

    tables.modelLodShift = *lodShift;
    tables.drawSeed = *seed;
    tables.objectDetail = *detail & 3;

    return tables;
}

} // namespace reborn::data
