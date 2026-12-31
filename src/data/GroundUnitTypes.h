// The ground units' tables in the player's FSIM.LBB, read at their places (.claude/docs/data.md "The ground unit
// types"): the 30 ground unit types, the radar types their sensors and fire channels are, the mount types and each
// type's weapon mounts. The tables' pointers become indices: a radar type, a mount type, a weapon type. Nothing of the
// original is copied.
#pragma once

#include "core/FixedMath.h"
#include "core/Types.h"

#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <string_view>

namespace reborn::data
{

// The places of the tables in SCE 1.5's FSIM.LBB: addresses of its loaded image.
inline constexpr uint32_t kGroundUnitTypesAddress = 0x468B90; // 30 records
inline constexpr uint32_t kRadarTypesAddress = 0x467E48;      // 14 records
inline constexpr uint32_t kMountTypesAddress = 0x4681C8;      // 19 records

inline constexpr size_t kGroundUnitTypes = 30; // a unit record's type below this indexes them
inline constexpr size_t kRadarTypes = 14;
inline constexpr size_t kMountTypes = 19;
// What this program keeps of the types' lists, all types together (SCE 1.5: 82 mounts, 45 fire channels).
inline constexpr size_t kMaxUnitMounts = 128;
inline constexpr size_t kMaxUnitChannels = 64;

#pragma pack(push, 1)

// A ground unit type (0x24 bytes).
struct REBORN_PACKED GroundUnitTypeRecord
{
    int16_t kind;              // the object kind its units are
    std::array<char, 16> name; // up to its first 0 byte
    uint16_t classFlags;       // the class (low 4 bits) and kGroundUnitSamSite
    uint32_t sensor;           // the radar type of its sensor (0: none)
    uint16_t mountCount;
    uint32_t mounts; // its first mount (MountRecord), the others after it
    uint16_t channelCount;
    uint32_t channels; // its fire channels: a list of radar types' addresses
};

// A radar type (0x40 bytes): a sensor or a fire channel. Distances and heights in the world's units, speeds in an
// object's speed's.
struct REBORN_PACKED RadarTypeRecord
{
    uint16_t flags;        // RadarTypeFlag bits, the low 4 bits the radar warning's kind of it
    int32_t targetSlots;   // the targets a fire channel of it holds at once
    int32_t searchRange;   // the farthest target its search sees
    int32_t searchMinimum; // the nearest
    int32_t highest;       // the highest target it sees
    int32_t lowest;        // the lowest (less near the unit)
    int32_t trackRange;    // the farthest target it tracks
    int32_t trackMinimum;
    int32_t fastest;       // the fastest target its search sees
    int32_t slowest;       // the slowest target it sees
    int32_t searchPeriod;  // steps from one search to the next
    int32_t holdTime;      // a fire channel's target stays held so long after it was last seen
    int32_t beamCosine;    // a fire channel sees its targets within it of its antenna (2.14)
    int32_t elevationSine; // the highest elevation it looks at (2.14)
    int32_t handOffRange;  // a combat unit gives a contact this near to a fire channel of it (its low bit left out)
    std::array<uint8_t, 6> unused3A; // read by nothing found
};

// A mount type (0x28 bytes): a launcher or a gun.
struct REBORN_PACKED MountTypeRecord
{
    int32_t reach;                    // its range (its low bit left out); bit 0: a gun
    uint32_t weapon;                  // its weapon type's record
    int32_t rounds;                   // the missiles or the shells it holds
    int32_t delay;                    // steps at least between two launches, a gun's pause between its bursts
    int32_t highestSine;              // the highest elevation it fires at (2.14)
    int32_t lowestSine;               // the lowest
    int32_t reloadTime;               // steps until a launcher that fired its last round is full again
    int16_t muzzle;                   // its rounds leave it this far along the aim
    std::array<uint8_t, 10> unused1E; // read by nothing found
};

// A weapon mount of a type (0x12 bytes).
struct REBORN_PACKED MountRecord
{
    uint32_t type; // its mount type
    int16_t x;     // its place on the unit, in the unit's axes
    int16_t y;
    int16_t z;
    int16_t coneCosine; // the aim kept within this cosine of the unit's nose (0: anywhere)
    int16_t side;       // the aim kept off one side: -1 or 1 (0: either)
    uint32_t radar;     // the fire channel's radar type that directs it
};

#pragma pack(pop)

static_assert(sizeof(GroundUnitTypeRecord) == 0x24);
static_assert(offsetof(GroundUnitTypeRecord, kind) == 0x00);
static_assert(offsetof(GroundUnitTypeRecord, name) == 0x02);
static_assert(offsetof(GroundUnitTypeRecord, classFlags) == 0x12);
static_assert(offsetof(GroundUnitTypeRecord, sensor) == 0x14);
static_assert(offsetof(GroundUnitTypeRecord, mountCount) == 0x18);
static_assert(offsetof(GroundUnitTypeRecord, mounts) == 0x1A);
static_assert(offsetof(GroundUnitTypeRecord, channelCount) == 0x1E);
static_assert(offsetof(GroundUnitTypeRecord, channels) == 0x20);
static_assert(sizeof(RadarTypeRecord) == 0x40);
static_assert(offsetof(RadarTypeRecord, targetSlots) == 0x02);
static_assert(offsetof(RadarTypeRecord, searchRange) == 0x06);
static_assert(offsetof(RadarTypeRecord, searchMinimum) == 0x0A);
static_assert(offsetof(RadarTypeRecord, highest) == 0x0E);
static_assert(offsetof(RadarTypeRecord, lowest) == 0x12);
static_assert(offsetof(RadarTypeRecord, trackRange) == 0x16);
static_assert(offsetof(RadarTypeRecord, trackMinimum) == 0x1A);
static_assert(offsetof(RadarTypeRecord, fastest) == 0x1E);
static_assert(offsetof(RadarTypeRecord, slowest) == 0x22);
static_assert(offsetof(RadarTypeRecord, searchPeriod) == 0x26);
static_assert(offsetof(RadarTypeRecord, holdTime) == 0x2A);
static_assert(offsetof(RadarTypeRecord, beamCosine) == 0x2E);
static_assert(offsetof(RadarTypeRecord, elevationSine) == 0x32);
static_assert(offsetof(RadarTypeRecord, handOffRange) == 0x36);
static_assert(offsetof(RadarTypeRecord, unused3A) == 0x3A);
static_assert(sizeof(MountTypeRecord) == 0x28);
static_assert(offsetof(MountTypeRecord, weapon) == 0x04);
static_assert(offsetof(MountTypeRecord, rounds) == 0x08);
static_assert(offsetof(MountTypeRecord, delay) == 0x0C);
static_assert(offsetof(MountTypeRecord, highestSine) == 0x10);
static_assert(offsetof(MountTypeRecord, lowestSine) == 0x14);
static_assert(offsetof(MountTypeRecord, reloadTime) == 0x18);
static_assert(offsetof(MountTypeRecord, muzzle) == 0x1C);
static_assert(offsetof(MountTypeRecord, unused1E) == 0x1E);
static_assert(sizeof(MountRecord) == 0x12);
static_assert(offsetof(MountRecord, x) == 0x04);
static_assert(offsetof(MountRecord, y) == 0x06);
static_assert(offsetof(MountRecord, z) == 0x08);
static_assert(offsetof(MountRecord, coneCosine) == 0x0A);
static_assert(offsetof(MountRecord, side) == 0x0C);
static_assert(offsetof(MountRecord, radar) == 0x0E);

// The class of a ground unit type (its class flags' low 4 bits): what the load makes of a unit record.
enum class GroundUnitClass : uint8_t
{
    None = 0,              // nothing past the SAM site
    Combat = 1,            // a sensor, weapon mounts and fire channels: the guns, the short-range SAMs, every ship
    Launcher = 2,          // its first mount
    LauncherRadar = 3,     // its first fire channel and its first mount
    SearchRadar = 4,       // its sensor
    TrackRadar = 5,        // its first fire channel
    SearchTrackRadar = 6,  // its first fire channel and its sensor
    EarlyWarningRadar = 7, // its sensor
};

// A class flag: a SAM site is made over the unit first.
inline constexpr uint16_t kGroundUnitSamSite = 0x10;

// The radar type's flags.
inline constexpr uint16_t kRadarWarningKindMask = 0x000F; // the radar warning's kind it shows as (0: none)
inline constexpr uint16_t kRadarEmits = 0x0010;           // a radar: its reach by the target's size and jamming
inline constexpr uint16_t kRadarOptical = 0x0020;         // a sight: its reach by the target's jamming alone
inline constexpr uint16_t kRadarEarlyWarning = 0x0400;    // its contacts go to its side's table

// A mount type's reach bit: a gun.
inline constexpr int32_t kMountGun = 1;

// No radar type (a type without a sensor, a mount no channel directs).
inline constexpr uint8_t kNoRadarType = 0xFF;

struct RadarTypeData
{
    uint16_t flags = 0;
    int32_t targetSlots = 0;
    int32_t searchRange = 0;
    int32_t searchMinimum = 0;
    int32_t highest = 0;
    int32_t lowest = 0;
    int32_t trackRange = 0;
    int32_t trackMinimum = 0;
    int32_t fastest = 0;
    int32_t slowest = 0;
    int32_t searchPeriod = 0;
    int32_t holdTime = 0;
    int32_t beamCosine = 0;
    int32_t elevationSine = 0;
    int32_t handOffRange = 0;
};

struct MountTypeData
{
    int32_t reach = 0;      // as the file holds it: its low bit kMountGun
    uint8_t weaponType = 0; // the slot of SimTables::weaponTypes that holds its weapon
    int32_t rounds = 0;
    int32_t delay = 0;
    int32_t highestSine = 0;
    int32_t lowestSine = 0;
    int32_t reloadTime = 0;
    int16_t muzzle = 0;
};

struct UnitMountData
{
    uint8_t mountType = 0; // its mount type
    core::fixed::Vector3s place{};
    int16_t coneCosine = 0;
    int16_t side = 0;
    uint8_t radarType = kNoRadarType; // the radar type of the fire channel that directs it
};

struct GroundUnitTypeData
{
    int16_t kind = 0;
    std::array<char, 16> name{};
    uint16_t classFlags = 0;
    uint8_t sensor = kNoRadarType; // its sensor's radar type
    // Its mounts and fire channels: their places in GroundUnitTables' lists.
    uint16_t firstMount = 0;
    uint16_t mountCount = 0;
    uint16_t firstChannel = 0;
    uint16_t channelCount = 0;
    // Its fire channels' list's address: the types that have the same one are one system (a SAM site links them).
    uint32_t system = 0;

    GroundUnitClass unitClass() const
    {
        return static_cast<GroundUnitClass>(classFlags & 0xF);
    }

    std::string_view nameText() const;
};

struct GroundUnitTables
{
    std::array<GroundUnitTypeData, kGroundUnitTypes> types{};
    std::array<RadarTypeData, kRadarTypes> radarTypes{};
    std::array<MountTypeData, kMountTypes> mountTypes{};
    std::array<UnitMountData, kMaxUnitMounts> mounts{}; // every type's mounts, type after type
    size_t mountCount = 0;
    std::array<uint8_t, kMaxUnitChannels> channels{}; // every type's fire channels' radar types, type after type
    size_t channelCount = 0;
};

// The tables from the bytes of FSIM.LBB; nothing when the file is not a PE file holding them all: a list or a weapon
// type outside the image, a pointer that is not a record of its table, a weapon that is no weapon type's, more mounts
// or channels than this program keeps.
std::optional<GroundUnitTables> readGroundUnitTables(std::span<const uint8_t> fsim);

} // namespace reborn::data
