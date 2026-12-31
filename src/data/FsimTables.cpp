#include "data/FsimTables.h"

#include "data/PeImage.h"

namespace reborn::data
{

namespace
{
template <size_t N>
bool readEntries(const PeImage& image, uint32_t address, std::array<uint16_t, N>& entries)
{
    const std::optional<std::span<const uint8_t>> bytes = image.bytesAt(address, static_cast<uint32_t>(N * 2));

    if (!bytes)
    {
        return false;
    }

    for (size_t i = 0; i < N; ++i)
    {
        entries[i] = static_cast<uint16_t>((*bytes)[2 * i] | (*bytes)[2 * i + 1] << 8);
    }

    return true;
}
} // namespace

std::optional<TrigTableData> readTrigTables(std::span<const uint8_t> fsim)
{
    const std::optional<PeImage> image = PeImage::parse(fsim);
    TrigTableData data{};

    if (!image || !readEntries(*image, kSineTableAddress, data.sine) ||
        !readEntries(*image, kArctangentTableAddress, data.arctangent))
    {
        return std::nullopt;
    }

    return data;
}

} // namespace reborn::data
