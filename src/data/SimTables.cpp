#include "data/SimTables.h"

#include "data/PeImage.h"

#include <bit>

namespace reborn::data
{

namespace
{
// A packed record at an address of the image, or nothing.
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

std::optional<uint32_t> wordAt(const PeImage& image, uint32_t address)
{
    const std::optional<std::span<const uint8_t>> bytes = image.bytesAt(address, 4);
    if (!bytes)
    {
        return std::nullopt;
    }
    return static_cast<uint32_t>((*bytes)[0]) | static_cast<uint32_t>((*bytes)[1]) << 8 |
           static_cast<uint32_t>((*bytes)[2]) << 16 | static_cast<uint32_t>((*bytes)[3]) << 24;
}

std::optional<AirfieldData> airfieldAt(const PeImage& image, uint32_t address)
{
    const std::optional<AirfieldRecord> record = recordAt<AirfieldRecord>(image, address);
    if (!record)
    {
        return std::nullopt;
    }
    AirfieldData airfield;
    airfield.busyUntil = record->busyUntil;
    airfield.position = {record->x, record->y, record->z};
    airfield.length = record->length;
    airfield.heading = record->heading;
    return airfield;
}
} // namespace

std::optional<SimTables> readSimTables(std::span<const uint8_t> fsim)
{
    const std::optional<PeImage> image = PeImage::parse(fsim);
    if (!image)
    {
        return std::nullopt;
    }
    SimTables tables;
    for (size_t i = 0; i < kAircraftTypes; ++i)
    {
        const std::optional<AircraftTypeRecord> record = recordAt<AircraftTypeRecord>(
            *image, kAircraftTypesAddress + static_cast<uint32_t>(i * sizeof(AircraftTypeRecord)));
        if (!record)
        {
            return std::nullopt;
        }
        tables.aircraftTypes[i] = {record->kind, record->flags, record->groundHeight};
    }
    for (size_t i = 0; i < kAirfieldSlots; ++i)
    {
        const std::optional<uint32_t> address = wordAt(*image, kAirfieldSlotsAddress + static_cast<uint32_t>(i * 4));
        const std::optional<AirfieldData> airfield = address ? airfieldAt(*image, *address) : std::nullopt;
        if (!airfield)
        {
            return std::nullopt;
        }
        tables.airfields[i] = *airfield;
    }
    const std::optional<AirfieldData> older = airfieldAt(*image, kOlderAirfieldAddress);
    if (!older)
    {
        return std::nullopt;
    }
    tables.olderAirfield = *older;
    for (size_t i = 0; i < kWeaponTypes; ++i)
    {
        const std::optional<uint32_t> address = wordAt(*image, kWeaponTypesAddress + static_cast<uint32_t>(i * 4));
        if (!address)
        {
            return std::nullopt;
        }
        if (*address == 0)
        {
            continue;
        }
        const std::optional<WeaponTypeRecord> record = recordAt<WeaponTypeRecord>(*image, *address);
        if (!record)
        {
            return std::nullopt;
        }
        WeaponTypeData& weapon = tables.weaponTypes[i];
        weapon.present = true;
        weapon.kind = record->kind;
        weapon.drag = record->drag;
        weapon.pylonKind = record->pylonKind;
        weapon.shotKind = record->shotKind;
        weapon.shotKindWhole =
            static_cast<int32_t>(static_cast<uint32_t>(static_cast<uint16_t>(record->shotKind)) |
                                 static_cast<uint32_t>(record->shotKindHigh) << 16);
    }
    const std::optional<GearContactRecord> gear = recordAt<GearContactRecord>(*image, kGearContactAddress);
    const std::optional<std::span<const uint8_t>> travel = image->bytesAt(kSwitchTravelAddress, 2 * kSwitchParts);
    const std::optional<uint32_t> clouds = wordAt(*image, kCloudGeneratorAddress);
    if (!gear || !travel || !clouds)
    {
        return std::nullopt;
    }
    tables.gearContact = {gear->contactHeight, gear->poseHeight, {gear->pointX, gear->pointY, gear->pointZ}};
    for (size_t i = 0; i < kSwitchParts; ++i)
    {
        tables.switchTravel[i] = static_cast<int16_t>((*travel)[2 * i] | (*travel)[2 * i + 1] << 8);
    }
    tables.cloudGenerator = *clouds;
    for (size_t i = 0; i < kCloudKinds; ++i)
    {
        const std::optional<uint32_t> kind = wordAt(*image, kCloudKindsAddress + static_cast<uint32_t>(i * 4));
        if (!kind)
        {
            return std::nullopt;
        }
        tables.cloudKinds[i] = *kind;
    }
    return tables;
}

} // namespace reborn::data
