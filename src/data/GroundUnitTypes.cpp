#include "data/GroundUnitTypes.h"

#include "data/PeImage.h"
#include "data/SimTables.h"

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

// The index of the record an address points at in a table of `count` records of `size` bytes from `base`, or nothing
// when it points at none.
std::optional<uint8_t> indexIn(uint32_t address, uint32_t base, uint32_t size, size_t count)
{
    if (address < base || (address - base) % size != 0 || (address - base) / size >= count)
    {
        return std::nullopt;
    }

    return static_cast<uint8_t>((address - base) / size);
}

std::optional<uint8_t> radarTypeAt(uint32_t address)
{
    return indexIn(address, kRadarTypesAddress, sizeof(RadarTypeRecord), kRadarTypes);
}

// A radar type's address, 0 for none.
std::optional<uint8_t> radarTypeOrNone(uint32_t address)
{
    return address == 0 ? std::optional<uint8_t>(kNoRadarType) : radarTypeAt(address);
}

RadarTypeData radarTypeData(const RadarTypeRecord& record)
{
    RadarTypeData radar;

    radar.flags = record.flags;
    radar.targetSlots = record.targetSlots;
    radar.searchRange = record.searchRange;
    radar.searchMinimum = record.searchMinimum;
    radar.highest = record.highest;
    radar.lowest = record.lowest;
    radar.trackRange = record.trackRange;
    radar.trackMinimum = record.trackMinimum;
    radar.fastest = record.fastest;
    radar.slowest = record.slowest;
    radar.searchPeriod = record.searchPeriod;
    radar.holdTime = record.holdTime;
    radar.beamCosine = record.beamCosine;
    radar.elevationSine = record.elevationSine;
    radar.handOffRange = record.handOffRange;

    return radar;
}

// The weapon types' slot whose address is the given one (the first such), or nothing.
std::optional<uint8_t> weaponTypeAt(const PeImage& image, uint32_t address)
{
    if (address == 0)
    {
        return std::nullopt;
    }

    for (size_t i = 0; i < kWeaponTypes; ++i)
    {
        const std::optional<uint32_t> slot =
            recordAt<uint32_t>(image, kWeaponTypesAddress + static_cast<uint32_t>(i * 4));

        if (!slot)
        {
            return std::nullopt;
        }

        if (*slot == address)
        {
            return static_cast<uint8_t>(i);
        }
    }

    return std::nullopt;
}

bool readUnitType(const PeImage& image, const GroundUnitTypeRecord& record, GroundUnitTables& tables,
                  GroundUnitTypeData& type)
{
    const std::optional<uint8_t> sensor = radarTypeOrNone(record.sensor);

    if (!sensor || tables.mountCount + record.mountCount > kMaxUnitMounts ||
        tables.channelCount + record.channelCount > kMaxUnitChannels)
    {
        return false;
    }

    type.kind = record.kind;
    type.name = record.name;
    type.classFlags = record.classFlags;
    type.sensor = *sensor;
    type.system = record.channels;
    type.firstMount = static_cast<uint16_t>(tables.mountCount);
    type.mountCount = record.mountCount;

    for (uint32_t i = 0; i < record.mountCount; ++i)
    {
        const std::optional<MountRecord> mount =
            recordAt<MountRecord>(image, record.mounts + i * static_cast<uint32_t>(sizeof(MountRecord)));

        if (!mount)
        {
            return false;
        }

        const std::optional<uint8_t> mountType =
            indexIn(mount->type, kMountTypesAddress, sizeof(MountTypeRecord), kMountTypes);
        const std::optional<uint8_t> radar = radarTypeOrNone(mount->radar);

        if (!mountType || !radar)
        {
            return false;
        }

        tables.mounts[tables.mountCount++] = {
            *mountType, {mount->x, mount->y, mount->z}, mount->coneCosine, mount->side, *radar};
    }

    type.firstChannel = static_cast<uint16_t>(tables.channelCount);
    type.channelCount = record.channelCount;

    for (uint32_t i = 0; i < record.channelCount; ++i)
    {
        const std::optional<uint32_t> address = recordAt<uint32_t>(image, record.channels + 4 * i);
        const std::optional<uint8_t> radar = address ? radarTypeAt(*address) : std::nullopt;

        if (!radar)
        {
            return false;
        }

        tables.channels[tables.channelCount++] = *radar;
    }

    return true;
}
} // namespace

std::string_view GroundUnitTypeData::nameText() const
{
    size_t length = 0;

    while (length < name.size() && name[length] != 0)
    {
        ++length;
    }

    return {name.data(), length};
}

std::optional<GroundUnitTables> readGroundUnitTables(std::span<const uint8_t> fsim)
{
    const std::optional<PeImage> image = PeImage::parse(fsim);

    if (!image)
    {
        return std::nullopt;
    }

    GroundUnitTables tables;

    for (size_t i = 0; i < kRadarTypes; ++i)
    {
        const std::optional<RadarTypeRecord> record =
            recordAt<RadarTypeRecord>(*image, kRadarTypesAddress + static_cast<uint32_t>(i * sizeof(RadarTypeRecord)));

        if (!record)
        {
            return std::nullopt;
        }

        tables.radarTypes[i] = radarTypeData(*record);
    }

    for (size_t i = 0; i < kMountTypes; ++i)
    {
        const std::optional<MountTypeRecord> record =
            recordAt<MountTypeRecord>(*image, kMountTypesAddress + static_cast<uint32_t>(i * sizeof(MountTypeRecord)));
        const std::optional<uint8_t> weapon = record ? weaponTypeAt(*image, record->weapon) : std::nullopt;

        if (!weapon)
        {
            return std::nullopt;
        }

        MountTypeData& mount = tables.mountTypes[i];

        mount.reach = record->reach;
        mount.weaponType = *weapon;
        mount.rounds = record->rounds;
        mount.delay = record->delay;
        mount.highestSine = record->highestSine;
        mount.lowestSine = record->lowestSine;
        mount.reloadTime = record->reloadTime;
        mount.muzzle = record->muzzle;
    }

    for (size_t i = 0; i < kGroundUnitTypes; ++i)
    {
        const std::optional<GroundUnitTypeRecord> record = recordAt<GroundUnitTypeRecord>(
            *image, kGroundUnitTypesAddress + static_cast<uint32_t>(i * sizeof(GroundUnitTypeRecord)));

        if (!record || !readUnitType(*image, *record, tables, tables.types[i]))
        {
            return std::nullopt;
        }
    }

    return tables;
}

} // namespace reborn::data
