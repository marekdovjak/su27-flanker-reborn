// The simulation's tables in the player's FSIM.LBB, read at their places (.claude/docs/data.md "FSIM.LBB as data"):
// the aircraft types, the airfields, the weapon types, the gear's contact, the moving parts' travel, the clouds'
// generator's first state and the clouds' kinds. Only what the simulation reads of each; nothing of the original is copied.
#pragma once

#include "core/FixedMath.h"
#include "core/Pose.h"
#include "core/Types.h"

#include <array>
#include <cstddef>
#include <optional>
#include <span>

namespace reborn::data
{

// The places of the tables in SCE 1.5's FSIM.LBB: addresses of its loaded image.
inline constexpr uint32_t kAircraftTypesAddress = 0x4663E0;  // 14 records
inline constexpr uint32_t kAirfieldSlotsAddress = 0x463708;  // 6 addresses of airfield records
inline constexpr uint32_t kOlderAirfieldAddress = 0x463608;  // the sixth slot's airfield for files below FM15
inline constexpr uint32_t kWeaponTypesAddress = 0x467D30;    // 70 addresses of weapon type records (0: none)
inline constexpr uint32_t kGearContactAddress = 0x463B84;    // the contact height, the pose's height, the point
inline constexpr uint32_t kSwitchTravelAddress = 0x465948;   // 7 16-bit travels
inline constexpr uint32_t kCloudGeneratorAddress = 0x47BAA0; // the clouds' generator's state before any flight
inline constexpr uint32_t kCloudKindsAddress = 0x47BA80;     // 8 object kinds a cloud is drawn from

inline constexpr size_t kAircraftTypes = 14;
inline constexpr size_t kAirfieldSlots = 6;
inline constexpr size_t kWeaponTypes = 70;
inline constexpr size_t kSwitchParts = 7;
inline constexpr size_t kCloudKinds = 8;

#pragma pack(push, 1)

// An aircraft type (0x63 bytes); the AI's numbers between are not read here.
struct REBORN_PACKED AircraftTypeRecord
{
    uint32_t kind;                     // the object kind its aircraft get
    uint32_t flags;                    // the class (low 4 bits) and AircraftTypeFlag bits
    std::array<char, 8> name;          // up to its first 0 byte
    std::array<uint8_t, 0x2B> aiPart;  // the AI's numbers (+0x10..+0x3A)
    int32_t groundHeight;              // the height its aircraft stand at on the ground
    std::array<uint8_t, 0x18> aiPart2; // +0x3F..+0x56
    uint32_t tableA;                   // addresses of the type's own tables
    uint32_t stationLayout;            // its stations' layout
    uint32_t tableC;
};

// An airfield's first part (its record is 0x80 bytes): when its runway is free again and its approach's base.
struct REBORN_PACKED AirfieldRecord
{
    int32_t unused0;
    int16_t unused4;
    int32_t busyUntil; // the clock its runway is free again
    int32_t x;         // the runway's reference point
    int32_t y;
    int32_t z;
    int32_t length;  // from the reference point to the touchdown, along the heading
    int32_t unused1A;
    int16_t heading; // the runway's heading (14 bits)
};

// A weapon type's first part, as far as its stations read it.
struct REBORN_PACKED WeaponTypeRecord
{
    uint8_t index;
    uint32_t kind;                   // its category in bits 8..15 (1 a gun, 2 a bomb, 3 rockets, 4 a missile, ...)
    std::array<char, 12> label;
    std::array<char, 12> name;
    uint8_t fireInterval;
    int32_t mass;
    uint8_t drag;      // the drag a store of it adds
    int32_t pylonKind; // the kind of the pylon it hangs on
    std::array<uint8_t, 6> warhead;
    int16_t shotKind; // the kind of what it fires or drops (read as 32 bits for a bomb)
    uint16_t shotKindHigh;
};

// The gear's contact with the ground (regime 0): the flight path's height there, the drawn pose's height, and the
// contact point in the aircraft's axes.
struct REBORN_PACKED GearContactRecord
{
    int32_t contactHeight;
    int32_t poseHeight;
    int16_t pointX;
    int16_t pointY;
    int16_t pointZ;
};

#pragma pack(pop)

static_assert(sizeof(AircraftTypeRecord) == 0x63);
static_assert(offsetof(AircraftTypeRecord, kind) == 0x00);
static_assert(offsetof(AircraftTypeRecord, flags) == 0x04);
static_assert(offsetof(AircraftTypeRecord, name) == 0x08);
static_assert(offsetof(AircraftTypeRecord, aiPart) == 0x10);
static_assert(offsetof(AircraftTypeRecord, groundHeight) == 0x3B);
static_assert(offsetof(AircraftTypeRecord, aiPart2) == 0x3F);
static_assert(offsetof(AircraftTypeRecord, tableA) == 0x57);
static_assert(offsetof(AircraftTypeRecord, stationLayout) == 0x5B);
static_assert(offsetof(AircraftTypeRecord, tableC) == 0x5F);
static_assert(sizeof(AirfieldRecord) == 0x20);
static_assert(offsetof(AirfieldRecord, busyUntil) == 0x06);
static_assert(offsetof(AirfieldRecord, x) == 0x0A);
static_assert(offsetof(AirfieldRecord, y) == 0x0E);
static_assert(offsetof(AirfieldRecord, z) == 0x12);
static_assert(offsetof(AirfieldRecord, length) == 0x16);
static_assert(offsetof(AirfieldRecord, unused1A) == 0x1A);
static_assert(offsetof(AirfieldRecord, heading) == 0x1E);
static_assert(sizeof(WeaponTypeRecord) == 0x31);
static_assert(offsetof(WeaponTypeRecord, kind) == 0x01);
static_assert(offsetof(WeaponTypeRecord, label) == 0x05);
static_assert(offsetof(WeaponTypeRecord, name) == 0x11);
static_assert(offsetof(WeaponTypeRecord, fireInterval) == 0x1D);
static_assert(offsetof(WeaponTypeRecord, mass) == 0x1E);
static_assert(offsetof(WeaponTypeRecord, drag) == 0x22);
static_assert(offsetof(WeaponTypeRecord, pylonKind) == 0x23);
static_assert(offsetof(WeaponTypeRecord, warhead) == 0x27);
static_assert(offsetof(WeaponTypeRecord, shotKind) == 0x2D);
static_assert(offsetof(WeaponTypeRecord, shotKindHigh) == 0x2F);
static_assert(sizeof(GearContactRecord) == 14);
static_assert(offsetof(GearContactRecord, poseHeight) == 4);
static_assert(offsetof(GearContactRecord, pointX) == 8);

// The aircraft type flag the spawn reads: the group's aircraft are made together, each following the one before.
inline constexpr uint32_t kAircraftTypeFlightTogether = 0x100;

struct AircraftTypeData
{
    uint32_t kind = 0;
    uint32_t flags = 0;
    int32_t groundHeight = 0;
};

struct AirfieldData
{
    int32_t busyUntil = 0;
    core::fixed::Vector3i position{};
    int32_t length = 0;
    int16_t heading = 0;
};

struct WeaponTypeData
{
    bool present = false; // the table's address is not 0
    uint32_t kind = 0;
    uint8_t drag = 0;
    int32_t pylonKind = 0;
    int16_t shotKind = 0;      // as 16 bits (guns, rockets)
    int32_t shotKindWhole = 0; // the same 2 bytes and the 2 after them as 32 bits (bombs)
};

struct GearContact
{
    int32_t contactHeight = 0;
    int32_t poseHeight = 0;
    core::fixed::Vector3s point{};
};

struct SimTables
{
    std::array<AircraftTypeData, kAircraftTypes> aircraftTypes{};
    std::array<AirfieldData, kAirfieldSlots> airfields{}; // the six slots
    AirfieldData olderAirfield{};                         // the sixth slot of the files below FM15
    std::array<WeaponTypeData, kWeaponTypes> weaponTypes{};
    GearContact gearContact{};
    std::array<int16_t, kSwitchParts> switchTravel{}; // each moving part's whole travel
    uint32_t cloudGenerator = 0;
    std::array<uint32_t, kCloudKinds> cloudKinds{};
};

// The tables from the bytes of FSIM.LBB; nothing when the file is not a PE file holding them all (an address of a
// slot outside the image included).
std::optional<SimTables> readSimTables(std::span<const uint8_t> fsim);

} // namespace reborn::data
