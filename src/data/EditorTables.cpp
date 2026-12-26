#include "data/EditorTables.h"

#include "data/PeImage.h"

#include <bit>

namespace reborn::data
{

std::string_view EditorAircraft::nameText() const
{
    size_t length = 0;
    while (length < name.size() && name[length] != 0)
    {
        ++length;
    }
    return {name.data(), length};
}

std::optional<EditorAircraftTable> readEditorAircraft(std::span<const uint8_t> exe)
{
    const std::optional<PeImage> image = PeImage::parse(exe);
    const auto pointers = image ? image->bytesAt(kEditorAircraftAddress, 4 * kEditorAircraft) : std::nullopt;
    if (!pointers)
    {
        return std::nullopt;
    }
    EditorAircraftTable table{};
    for (size_t i = 0; i < table.size(); ++i)
    {
        uint32_t address = 0;
        for (size_t b = 0; b < 4; ++b)
        {
            address |= static_cast<uint32_t>((*pointers)[4 * i + b]) << (8 * b);
        }
        const auto bytes = image->bytesAt(address, sizeof(EditorAircraftRecord));
        if (!bytes)
        {
            return std::nullopt;
        }
        std::array<uint8_t, sizeof(EditorAircraftRecord)> plain{};
        for (size_t b = 0; b < plain.size(); ++b)
        {
            plain[b] = (*bytes)[b];
        }
        const auto record = std::bit_cast<EditorAircraftRecord>(plain);
        EditorAircraft& type = table[i];
        type.name = record.name;
        type.slowest = record.slowest;
        type.usualSpeed = record.usualSpeed;
        type.fastest = record.fastest;
        type.lowest = record.lowest;
        type.usualHeight = record.usualHeight;
        type.highest = record.highest;
        type.emptyKg = record.emptyKg;
        type.fuelKg = record.fuelKg;
        type.rangeKm = record.rangeKm;
        type.tasks = record.tasks;
        const std::string_view name = type.nameText();
        if (name.empty())
        {
            return std::nullopt;
        }
        for (const char letter : name)
        {
            if (letter < ' ' || letter > '~')
            {
                return std::nullopt;
            }
        }
    }
    return table;
}

} // namespace reborn::data
