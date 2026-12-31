#include "data/WeaponTables.h"

#include "data/PeImage.h"

#include <bit>

namespace reborn::data
{

namespace
{
// A packed record (or a plain array) at an address of the image, or nothing.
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

std::string_view textOf(const std::array<char, 12>& text)
{
    size_t length = 0;

    while (length < text.size() && text[length] != 0)
    {
        ++length;
    }

    return {text.data(), length};
}

// A motor table's address as its offset in the motor tables, or nothing when it leaves no room there for the entry
// and the one after it (the walk reads both).
std::optional<uint16_t> motorOffset(uint32_t address)
{
    if (address < kMotorTablesAddress || address - kMotorTablesAddress > kMotorTablesSize - 2 * kMotorStepSize)
    {
        return std::nullopt;
    }

    return static_cast<uint16_t>(address - kMotorTablesAddress);
}

WeaponType weaponType(const WeaponRecord& record)
{
    WeaponType type;

    type.present = true;
    type.kind = record.kind;
    type.label = record.label;
    type.name = record.name;
    type.fireInterval = record.fireInterval;
    type.mass = record.mass;
    type.drag = record.drag;
    type.pylonKind = record.pylonKind;
    type.warhead = {record.warheadKind, record.warheadDamage, record.warheadRadius};
    type.shotKind = record.shotKind;
    type.tail = {record.tail0, record.tail1, record.tail2, record.tail3, record.tail4};
    type.guideAfter = record.guideAfter;
    type.flightTime = record.flightTime;
    type.turnLimit = record.turnLimit;
    type.guidance = record.guidance;
    type.collisionFlags = record.collisionFlags;

    return type;
}

PlayerRadar playerRadar(const PlayerRadarRecord& record)
{
    PlayerRadar radar;

    radar.kind = record.kind;
    radar.searchRange = record.searchRange;
    radar.trackRange = record.trackRange;
    radar.searchHalfWidth = record.searchHalfWidth;
    radar.searchHalfHeight = record.searchHalfHeight;
    radar.scanHalfHeight = record.scanHalfHeight;
    radar.searchPeriod = record.searchPeriod;
    radar.closeCombatRange = record.closeCombatRange;
    radar.closeCombatHalfWidth = record.closeCombatHalfWidth;
    radar.closeCombatTop = record.closeCombatTop;
    radar.closeCombatBottom = record.closeCombatBottom;
    radar.closeCombatPeriod = record.closeCombatPeriod;
    radar.helmetLockCone = record.helmetLockCone;
    radar.helmetLookLimit = record.helmetLookLimit;
    radar.groundHalfWidth = record.groundHalfWidth;
    radar.groundHalfHeight = record.groundHalfHeight;
    radar.contactLimit = record.contactLimit;

    return radar;
}

// The weapon types by their slots, the later motor table's two types found by their records' addresses.
bool readWeaponTypes(const PeImage& image, WeaponTables& tables)
{
    for (size_t i = 0; i < kWeaponTypes; ++i)
    {
        const std::optional<uint32_t> address =
            recordAt<uint32_t>(image, kWeaponTypesAddress + static_cast<uint32_t>(i * 4));

        if (!address)
        {
            return false;
        }

        if (*address == 0)
        {
            continue;
        }

        const std::optional<WeaponRecord> record = recordAt<WeaponRecord>(image, *address);

        if (!record)
        {
            return false;
        }

        WeaponType& type = tables.types[i];

        type = weaponType(*record);

        if (type.category() == WeaponCategory::Missile)
        {
            const std::optional<uint16_t> motor = motorOffset(record->motor);

            if (!motor)
            {
                return false;
            }

            type.motor = *motor;
        }

        for (size_t later = 0; later < kLaterMotorTypeAddresses.size(); ++later)
        {
            if (*address == kLaterMotorTypeAddresses[later] && tables.laterMotorTypes[later] == kNoWeaponSlot)
            {
                tables.laterMotorTypes[later] = static_cast<uint8_t>(i);
            }
        }
    }

    return true;
}

// Each aircraft type's stations' layout (its address 0: none).
bool readStationLayouts(const PeImage& image, WeaponTables& tables)
{
    for (size_t i = 0; i < kAircraftTypes; ++i)
    {
        const std::optional<AircraftTypeRecord> type = recordAt<AircraftTypeRecord>(
            image, kAircraftTypesAddress + static_cast<uint32_t>(i * sizeof(AircraftTypeRecord)));

        if (!type)
        {
            return false;
        }

        if (type->stationLayout == 0)
        {
            continue;
        }

        // The count, then each station's x, y, z.
        const std::optional<std::array<int16_t, 1 + 3 * kStations>> layout =
            recordAt<std::array<int16_t, 1 + 3 * kStations>>(image, type->stationLayout);

        if (!layout)
        {
            return false;
        }

        StationLayout& stations = tables.stationLayouts[i];

        stations.present = true;
        stations.count = (*layout)[0];

        for (size_t s = 0; s < kStations; ++s)
        {
            stations.places[s] = {(*layout)[1 + 3 * s], (*layout)[2 + 3 * s], (*layout)[3 + 3 * s]};
        }
    }

    return true;
}
} // namespace

std::string_view WeaponType::labelText() const
{
    return textOf(label);
}

std::string_view WeaponType::nameText() const
{
    return textOf(name);
}

MotorStep MotorTables::at(int32_t offset) const
{
    if (offset < 0 || static_cast<size_t>(offset) + kMotorStepSize > bytes.size())
    {
        return {};
    }

    const size_t entry = static_cast<size_t>(offset);
    const uint32_t age = static_cast<uint32_t>(bytes[entry]) | static_cast<uint32_t>(bytes[entry + 1]) << 8 |
                         static_cast<uint32_t>(bytes[entry + 2]) << 16 | static_cast<uint32_t>(bytes[entry + 3]) << 24;
    const uint16_t acceleration = static_cast<uint16_t>(bytes[entry + 4] | bytes[entry + 5] << 8);

    return {static_cast<int32_t>(age), static_cast<int16_t>(acceleration)};
}

std::optional<WeaponTables> readWeaponTables(std::span<const uint8_t> fsim)
{
    const std::optional<PeImage> image = PeImage::parse(fsim);

    if (!image)
    {
        return std::nullopt;
    }

    WeaponTables tables;
    const std::optional<std::span<const uint8_t>> motors = image->bytesAt(kMotorTablesAddress, kMotorTablesSize);
    const std::optional<uint16_t> laterMotor = motorOffset(kLaterMotorAddress);
    const std::optional<std::array<int16_t, 3>> crash = recordAt<std::array<int16_t, 3>>(*image, kCrashWarheadAddress);
    const std::optional<PlayerRadarRecord> radar = recordAt<PlayerRadarRecord>(*image, kPlayerRadarAddress);
    const std::optional<std::array<int16_t, kApproachTables * kApproachBands>> approach =
        recordAt<std::array<int16_t, kApproachTables * kApproachBands>>(*image, kApproachSpeedsAddress);

    if (!motors || !laterMotor || !crash || !radar || !approach || !readWeaponTypes(*image, tables) ||
        !readStationLayouts(*image, tables))
    {
        return std::nullopt;
    }

    for (size_t i = 0; i < kMotorTablesSize; ++i)
    {
        tables.motors.bytes[i] = (*motors)[i];
    }

    tables.laterMotor = *laterMotor;
    tables.crashWarhead = {(*crash)[0], (*crash)[1], (*crash)[2]};
    tables.radar = playerRadar(*radar);

    for (size_t t = 0; t < kApproachTables; ++t)
    {
        for (size_t band = 0; band < kApproachBands; ++band)
        {
            tables.approachSpeeds[t][band] = (*approach)[t * kApproachBands + band];
        }
    }

    return tables;
}

} // namespace reborn::data
