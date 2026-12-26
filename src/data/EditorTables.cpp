#include "data/EditorTables.h"

#include "data/PeImage.h"

#include <bit>

namespace reborn::data
{

namespace
{
constexpr uint32_t kLoadSize = 0x48;

template <size_t kSize>
std::string_view upToZero(const std::array<char, kSize>& name)
{
    size_t length = 0;
    while (length < name.size() && name[length] != 0)
    {
        ++length;
    }
    return {name.data(), length};
}

bool isPlain(std::string_view name)
{
    for (const char letter : name)
    {
        if (letter < ' ' || letter > '~')
        {
            return false;
        }
    }
    return true;
}

uint32_t number(std::span<const uint8_t> bytes, size_t at, size_t size)
{
    uint32_t value = 0;
    for (size_t b = 0; b < size; ++b)
    {
        value |= static_cast<uint32_t>(bytes[at + b]) << (8 * b);
    }
    return value;
}

template <size_t kSize>
void copyLetters(std::span<const uint8_t> bytes, size_t at, std::array<char, kSize>& name)
{
    for (size_t i = 0; i < kSize; ++i)
    {
        name[i] = static_cast<char>(bytes[at + i]);
    }
}
} // namespace

std::string_view EditorAircraft::nameText() const
{
    return upToZero(name);
}

std::string_view EditorLoad::nameText() const
{
    return upToZero(name);
}

std::string_view EditorWeapon::nameText() const
{
    return upToZero(name);
}

size_t readEditorLoads(std::span<const uint8_t> exe, const EditorAircraft& type, std::span<EditorLoad> loads)
{
    const std::optional<PeImage> image = PeImage::parse(exe);
    for (size_t i = 0; image && i <= loads.size(); ++i)
    {
        const auto bytes = image->bytesAt(type.loads + static_cast<uint32_t>(i) * kLoadSize, kLoadSize);
        if (bytes && (*bytes)[0] == 0)
        {
            return i; // the list ends by an empty name
        }
        if (!bytes || i == loads.size())
        {
            break;
        }
        EditorLoad& load = loads[i];
        copyLetters(*bytes, 0, load.name);
        load.tasks = static_cast<uint16_t>(number(*bytes, 0x14, 2));
        load.usual = static_cast<uint16_t>(number(*bytes, 0x16, 2));
        for (size_t k = 0; k < load.values.size(); ++k)
        {
            load.values[k] = number(*bytes, 0x18 + 4 * k, 4);
        }
        if (!isPlain(load.nameText()))
        {
            break;
        }
    }
    return 0;
}

std::optional<EditorWeaponTable> readEditorWeapons(std::span<const uint8_t> exe)
{
    constexpr size_t kSize = 0x14;
    const std::optional<PeImage> image = PeImage::parse(exe);
    const auto bytes = image ? image->bytesAt(kEditorWeaponsAddress, kSize * kEditorWeapons) : std::nullopt;
    if (!bytes)
    {
        return std::nullopt;
    }
    EditorWeaponTable table{};
    for (size_t i = 0; i < table.size(); ++i)
    {
        EditorWeapon& weapon = table[i];
        copyLetters(*bytes, kSize * i, weapon.name);
        weapon.kg = static_cast<uint16_t>(number(*bytes, kSize * i + 0x10, 2));
        weapon.kind = static_cast<uint16_t>(number(*bytes, kSize * i + 0x12, 2));
        if (!isPlain(weapon.nameText()) || weapon.nameText().empty() != (i == 0))
        {
            return std::nullopt;
        }
    }
    return table;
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
        const auto bytes = image->bytesAt(number(*pointers, 4 * i, 4), sizeof(EditorAircraftRecord));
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
        type.fastestMach = record.fastestMach;
        type.lowest = record.lowest;
        type.usualHeight = record.usualHeight;
        type.highest = record.highest;
        type.emptyKg = record.emptyKg;
        type.fuelKg = record.fuelKg;
        type.rangeKm = record.rangeKm;
        type.tasks = record.tasks;
        type.loads = record.loads;
        const std::string_view name = type.nameText();
        if (name.empty() || !isPlain(name))
        {
            return std::nullopt;
        }
    }
    return table;
}

} // namespace reborn::data
