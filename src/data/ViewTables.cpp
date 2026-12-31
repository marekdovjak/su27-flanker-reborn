#include "data/ViewTables.h"

#include "data/PeImage.h"

namespace reborn::data
{

namespace
{
// Count 16-bit values from an address, little-endian.
template <size_t Count>
bool shortsAt(const PeImage& image, uint32_t address, std::array<int16_t, Count>& out)
{
    const std::optional<std::span<const uint8_t>> bytes = image.bytesAt(address, static_cast<uint32_t>(2 * Count));

    if (!bytes)
    {
        return false;
    }

    for (size_t i = 0; i < Count; ++i)
    {
        out[i] = static_cast<int16_t>(static_cast<uint16_t>((*bytes)[2 * i] | (*bytes)[2 * i + 1] << 8));
    }

    return true;
}
} // namespace

std::optional<ViewTables> readViewTables(std::span<const uint8_t> fsim)
{
    const std::optional<PeImage> image = PeImage::parse(fsim);

    if (!image)
    {
        return std::nullopt;
    }

    ViewTables tables;

    if (!shortsAt(*image, kCockpitViewRectAddress, tables.cockpitViewRect) ||
        !shortsAt(*image, kScreenAspectAddress, tables.screenAspect) ||
        !shortsAt(*image, kCockpitBottomsAddress, tables.cockpitBottoms) ||
        !shortsAt(*image, kPadlockFloorAddress, tables.padlockFloor) ||
        !shortsAt(*image, kPilotEyeAddress, tables.pilotEye))
    {
        return std::nullopt;
    }

    return tables;
}

} // namespace reborn::data
