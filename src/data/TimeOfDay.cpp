#include "data/TimeOfDay.h"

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
} // namespace

std::optional<TimeOfDayTables> readTimeOfDayTables(std::span<const uint8_t> fsim)
{
    const std::optional<PeImage> image = PeImage::parse(fsim);

    if (!image)
    {
        return std::nullopt;
    }

    TimeOfDayTables tables;

    for (size_t i = 0; i < kTimeKeys; ++i)
    {
        const std::optional<TimeKeyEntryRecord> entry = recordAt<TimeKeyEntryRecord>(
            *image, kTimeKeysAddress + static_cast<uint32_t>(i * sizeof(TimeKeyEntryRecord)));

        if (!entry || timeKeyName(*entry).size() == entry->name.size())
        {
            return std::nullopt;
        }

        tables.keys[i] = *entry;
    }

    for (size_t i = 0;; ++i)
    {
        if (i == kTimeWindowsMax)
        {
            return std::nullopt;
        }

        const std::optional<TimeWindowRecord> window = recordAt<TimeWindowRecord>(
            *image, kTimeWindowsAddress + static_cast<uint32_t>(i * sizeof(TimeWindowRecord)));

        if (!window)
        {
            return std::nullopt;
        }

        if (window->flags == 0)
        {
            tables.windowCount = i;
            break;
        }

        tables.windows[i] = *window;
    }

    const std::optional<std::array<int32_t, 4>> times =
        recordAt<std::array<int32_t, 4>>(*image, kCockpitLightTimesAddress);

    if (!times)
    {
        return std::nullopt;
    }

    tables.cockpitLightTimes = *times;

    return tables;
}

std::string_view timeKeyName(const TimeKeyEntryRecord& entry)
{
    size_t length = 0;

    while (length < entry.name.size() && entry.name[length] != '\0')
    {
        ++length;
    }

    return std::string_view(entry.name.data(), length);
}

TimeKeyPair timeKeysAround(const TimeOfDayTables& tables, int32_t time)
{
    size_t after = 1;

    if (time > tables.keys[1].time)
    {
        do
        {
            ++after;
        } while (after + 1 < kTimeKeys && tables.keys[after].time < time);
    }

    return {after - 1, after};
}

uint16_t timeFlags(const TimeOfDayTables& tables, int32_t time)
{
    uint16_t flags = 0;

    for (size_t i = 0; i < tables.windowCount; ++i)
    {
        const TimeWindowRecord& window = tables.windows[i];

        if (window.from <= time && time <= window.to)
        {
            flags = static_cast<uint16_t>(flags | window.flags);
        }
    }

    return flags;
}

std::optional<TimeKeyRecord> readTimeKey(std::span<const uint8_t> file)
{
    if (file.size() != kTimeKeyFileSize)
    {
        return std::nullopt;
    }

    std::array<uint8_t, sizeof(TimeKeyRecord)> plain{};

    for (size_t i = 0; i < plain.size(); ++i)
    {
        plain[i] = file[i];
    }

    return std::bit_cast<TimeKeyRecord>(plain);
}

} // namespace reborn::data
