// The weapons' and the avionics' tables in the player's FSIM.LBB, read at their places (.claude/docs/data.md "The
// weapons' and the avionics' tables"): the weapon types whole (the head, the warhead and the tails of the guns,
// rockets, bombs and missiles), the missiles' motor tables, the later motor table and the types that get it, the
// crash's warhead, the aircraft types' stations' layouts, the player's radar's numbers and the landing's approach
// speeds. Nothing of the original is copied.
#pragma once

#include "core/FixedMath.h"
#include "core/Types.h"
#include "data/SimTables.h"

#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <string_view>

namespace reborn::data
{

// The places of the tables in SCE 1.5's FSIM.LBB: addresses of its loaded image (the weapon types' slots and the
// aircraft types: data/SimTables.h).
inline constexpr uint32_t kMotorTablesAddress = 0x466950; // the missiles' motor tables, one after another
inline constexpr uint32_t kMotorTablesSize = 0x258;       // up to the first weapon type's record
inline constexpr uint32_t kLaterMotorAddress = 0x466AB0;  // the motor table two types fly with after FM12
inline constexpr std::array<uint32_t, 2> kLaterMotorTypeAddresses{0x467070, 0x4670B8}; // those two types' records
inline constexpr uint32_t kCrashWarheadAddress = 0x4663C8;   // an aircraft's crash or destruction
inline constexpr uint32_t kPlayerRadarAddress = 0x4638F8;    // the player's radar's and EOS's numbers
inline constexpr uint32_t kApproachSpeedsAddress = 0x462B58; // three tables of four speeds

inline constexpr size_t kStations = 12;      // an aircraft's stations, station 0 the gun
inline constexpr size_t kApproachTables = 3; // by the aircraft's mass
inline constexpr size_t kApproachBands = 4;  // by the height above the runway
inline constexpr size_t kMotorStepSize = 6;  // a motor table's entry: from the age (32 bits), the acceleration (16)

#pragma pack(push, 1)

// A weapon type (0x48 bytes: a missile's; a gun's and a bomb's record is 0x40 bytes, a rocket's 0x38, a tank's and a
// jammer's 0x30, the records one after another). The tail from +0x2F is the category's; the original reads its
// words by the views of a union, so every view is read for every type here and only the category's mean anything.
struct REBORN_PACKED WeaponRecord
{
    uint8_t index; // the slot, written by the program's start
    uint32_t kind; // the guidance in the low byte, the category in bits 8..15
    std::array<char, 12> label;
    std::array<char, 12> name;
    uint8_t fireInterval; // the steps at least between two shots
    int32_t mass;         // kg
    uint8_t drag;         // the drag a store of it adds
    int32_t pylonKind;    // the object kind of the store on the pylon
    int16_t warheadKind;
    int16_t warheadDamage;
    int16_t warheadRadius;
    int16_t shotKind; // guns, rockets, bombs: the kind of what it fires or drops; missiles: the range >> 8
    int16_t tail0;    // the tail's five words (an odd place: plain fields, not an array)
    int16_t tail1;
    int16_t tail2;
    int16_t tail3;
    int16_t tail4;
    uint8_t guideAfter; // missiles: the steps it flies straight before it guides
    int32_t flightTime; // missiles: the steps until it goes off by itself
    int16_t turnLimit;  // missiles: how far its nose turns to the aim point in a step (/0x4000)
    uint32_t motor;     // missiles: its motor table's address
    uint16_t guidance;  // missiles: the guidance word
    uint8_t collisionFlags;
    uint8_t unused47; // read by nothing found
};

// The player's radar and EOS (0x2C bytes). Distances in the world's units, angles in 16 bits for a turn (0x4000 a
// quarter), cosines 2.14.
struct REBORN_PACKED PlayerRadarRecord
{
    uint16_t kind;            // the radar warning's kind it shows as
    int32_t searchRange;      // the search's reach (ДВБ)
    int32_t trackRange;       // the track's
    int16_t searchHalfWidth;  // the search zone's half width
    int16_t searchHalfHeight; // and half height
    int16_t scanHalfHeight;   // the scan bar's and the EOS's half height
    int32_t searchPeriod;     // steps from one search to the next
    int32_t closeCombatRange; // БВБ, ШЛЕМ
    int16_t closeCombatHalfWidth;
    int16_t closeCombatTop;
    int16_t closeCombatBottom; // negative
    int32_t closeCombatPeriod; // steps from one look to the next
    int16_t helmetLockCone;    // ШЛЕМ: the lock's cone round where the pilot looks
    int16_t helmetLookLimit;   // ШЛЕМ: how far the pilot's look counts
    int16_t groundHalfWidth;   // the ground radar's cursor limits
    int16_t groundHalfHeight;
    int16_t contactLimit; // the contacts used, of 10
};

#pragma pack(pop)

static_assert(sizeof(WeaponRecord) == 0x48);
static_assert(offsetof(WeaponRecord, index) == 0x00);
static_assert(offsetof(WeaponRecord, kind) == 0x01);
static_assert(offsetof(WeaponRecord, label) == 0x05);
static_assert(offsetof(WeaponRecord, name) == 0x11);
static_assert(offsetof(WeaponRecord, fireInterval) == 0x1D);
static_assert(offsetof(WeaponRecord, mass) == 0x1E);
static_assert(offsetof(WeaponRecord, drag) == 0x22);
static_assert(offsetof(WeaponRecord, pylonKind) == 0x23);
static_assert(offsetof(WeaponRecord, warheadKind) == 0x27);
static_assert(offsetof(WeaponRecord, warheadDamage) == 0x29);
static_assert(offsetof(WeaponRecord, warheadRadius) == 0x2B);
static_assert(offsetof(WeaponRecord, shotKind) == 0x2D);
static_assert(offsetof(WeaponRecord, tail0) == 0x2F);
static_assert(offsetof(WeaponRecord, tail1) == 0x31);
static_assert(offsetof(WeaponRecord, tail2) == 0x33);
static_assert(offsetof(WeaponRecord, tail3) == 0x35);
static_assert(offsetof(WeaponRecord, tail4) == 0x37);
static_assert(offsetof(WeaponRecord, guideAfter) == 0x39);
static_assert(offsetof(WeaponRecord, flightTime) == 0x3A);
static_assert(offsetof(WeaponRecord, turnLimit) == 0x3E);
static_assert(offsetof(WeaponRecord, motor) == 0x40);
static_assert(offsetof(WeaponRecord, guidance) == 0x44);
static_assert(offsetof(WeaponRecord, collisionFlags) == 0x46);
static_assert(offsetof(WeaponRecord, unused47) == 0x47);
static_assert(sizeof(PlayerRadarRecord) == 0x2C);
static_assert(offsetof(PlayerRadarRecord, kind) == 0x00);
static_assert(offsetof(PlayerRadarRecord, searchRange) == 0x02);
static_assert(offsetof(PlayerRadarRecord, trackRange) == 0x06);
static_assert(offsetof(PlayerRadarRecord, searchHalfWidth) == 0x0A);
static_assert(offsetof(PlayerRadarRecord, searchHalfHeight) == 0x0C);
static_assert(offsetof(PlayerRadarRecord, scanHalfHeight) == 0x0E);
static_assert(offsetof(PlayerRadarRecord, searchPeriod) == 0x10);
static_assert(offsetof(PlayerRadarRecord, closeCombatRange) == 0x14);
static_assert(offsetof(PlayerRadarRecord, closeCombatHalfWidth) == 0x18);
static_assert(offsetof(PlayerRadarRecord, closeCombatTop) == 0x1A);
static_assert(offsetof(PlayerRadarRecord, closeCombatBottom) == 0x1C);
static_assert(offsetof(PlayerRadarRecord, closeCombatPeriod) == 0x1E);
static_assert(offsetof(PlayerRadarRecord, helmetLockCone) == 0x22);
static_assert(offsetof(PlayerRadarRecord, helmetLookLimit) == 0x24);
static_assert(offsetof(PlayerRadarRecord, groundHalfWidth) == 0x26);
static_assert(offsetof(PlayerRadarRecord, groundHalfHeight) == 0x28);
static_assert(offsetof(PlayerRadarRecord, contactLimit) == 0x2A);

// A weapon type's category (its kind's bits 8..15).
enum class WeaponCategory : uint8_t
{
    None = 0,
    Gun = 1,
    Bomb = 2,
    Rocket = 3,
    Missile = 4,
    FuelTank = 8,
    Jammer = 0x10,
};

// No motor table (a type that is no missile), no slot (a later motor type not found).
inline constexpr uint16_t kNoMotor = 0xFFFF;
inline constexpr uint8_t kNoWeaponSlot = 0xFF;

struct Warhead
{
    int16_t kind = 0;   // which effects and sound the explosion makes
    int16_t damage = 0; // taken off the health of what it hits
    int16_t radius = 0; // m
};

// A weapon type whole. The tail's words are one set of five read by every view: a gun's or rockets' muzzle speed
// and ranges, a bomb's burst height, a missile's ranges, cosines and speeds.
struct WeaponType
{
    bool present = false; // its slot's address is not 0
    uint32_t kind = 0;
    std::array<char, 12> label{}; // the HUD's short name in the game's font
    std::array<char, 12> name{};
    uint8_t fireInterval = 0;
    int32_t mass = 0;
    uint8_t drag = 0;
    int32_t pylonKind = 0;
    Warhead warhead{};
    int16_t shotKind = 0;
    std::array<int16_t, 5> tail{};
    uint8_t guideAfter = 0;
    int32_t flightTime = 0;
    int16_t turnLimit = 0;
    uint16_t motor = kNoMotor; // a missile's motor table: its byte offset in MotorTables
    uint16_t guidance = 0;
    uint8_t collisionFlags = 0;

    WeaponCategory category() const
    {
        return static_cast<WeaponCategory>((kind >> 8) & 0xFF);
    }

    std::string_view labelText() const;
    std::string_view nameText() const;

    // The shot's kind as 32 bits (the bombs' slip: the 2 bytes after it are its high half).
    int32_t shotKindWhole() const
    {
        return static_cast<int32_t>(static_cast<uint32_t>(static_cast<uint16_t>(shotKind)) |
                                    static_cast<uint32_t>(static_cast<uint16_t>(tail[0])) << 16);
    }

    // Guns and rockets: the muzzle speed added along the nose; the near and far ranges (distance >> 8) of the aim in
    // the air (a gun's) or of the rockets'; a gun's at the ground.
    int16_t muzzleSpeed() const
    {
        return tail[0];
    }

    int16_t farRange() const
    {
        return tail[1];
    }

    int16_t nearRange() const
    {
        return tail[2];
    }

    int16_t groundFarRange() const
    {
        return tail[3];
    }

    int16_t groundNearRange() const
    {
        return tail[4];
    }

    // Bombs: the height it goes off at (or the BetAB's rocket fires at); 0 on the ground or a hit.
    int32_t burstHeight() const
    {
        return static_cast<int32_t>(static_cast<uint32_t>(static_cast<uint16_t>(tail[1])) |
                                    static_cast<uint32_t>(static_cast<uint16_t>(tail[2])) << 16);
    }

    // Missiles: the range is the shot kind; the shortest range (distance >> 8), the launch's and the seeker's cones
    // (cosines 2.14), the mean speed (the time of flight's) and the largest.
    int16_t range() const
    {
        return shotKind;
    }

    int16_t minRange() const
    {
        return tail[0];
    }

    int16_t launchCosine() const
    {
        return tail[1];
    }

    int16_t seekerCosine() const
    {
        return tail[2];
    }

    int16_t meanSpeed() const
    {
        return tail[3];
    }

    int16_t maxSpeed() const
    {
        return tail[4];
    }
};

// An entry of a motor table: from this age (steps) on, the speed changes by the acceleration each step.
struct MotorStep
{
    int32_t fromAge = 0;
    int16_t acceleration = 0;
};

// The missiles' motor tables as FSIM.LBB holds them, one after another with the gaps between them: a missile walks
// its table by entries of kMotorStepSize bytes and may walk on into the next table, as the original does.
struct MotorTables
{
    std::array<uint8_t, kMotorTablesSize> bytes{};

    // The entry at a byte offset of the tables; 0s when it does not lie inside them.
    MotorStep at(int32_t offset) const;
};

// An aircraft type's stations: how many it has (the model's stores' words), each one's place in the aircraft's axes
// (all twelve as the file holds them).
struct StationLayout
{
    bool present = false; // the aircraft type has a layout
    int16_t count = 0;
    std::array<core::fixed::Vector3s, kStations> places{};
};

struct PlayerRadar
{
    uint16_t kind = 0;
    int32_t searchRange = 0;
    int32_t trackRange = 0;
    int16_t searchHalfWidth = 0;
    int16_t searchHalfHeight = 0;
    int16_t scanHalfHeight = 0;
    int32_t searchPeriod = 0;
    int32_t closeCombatRange = 0;
    int16_t closeCombatHalfWidth = 0;
    int16_t closeCombatTop = 0;
    int16_t closeCombatBottom = 0;
    int32_t closeCombatPeriod = 0;
    int16_t helmetLockCone = 0;
    int16_t helmetLookLimit = 0;
    int16_t groundHalfWidth = 0;
    int16_t groundHalfHeight = 0;
    int16_t contactLimit = 0;
};

struct WeaponTables
{
    std::array<WeaponType, kWeaponTypes> types{}; // by slot
    MotorTables motors{};
    uint16_t laterMotor = kNoMotor; // the later motor table's offset in `motors`
    // The slots of the two types that fly with the later motor table in tracks newer than FM12 (kNoWeaponSlot: no
    // slot's address is that record's).
    std::array<uint8_t, kLaterMotorTypeAddresses.size()> laterMotorTypes{kNoWeaponSlot, kNoWeaponSlot};
    Warhead crashWarhead{};
    std::array<StationLayout, kAircraftTypes> stationLayouts{}; // by aircraft type
    PlayerRadar radar{};
    // The landing's approach speeds: [table][band], the table by the aircraft's mass, the band by its height above
    // the runway (avionics.md "The navigation").
    std::array<std::array<int16_t, kApproachBands>, kApproachTables> approachSpeeds{};
};

// The tables from the bytes of FSIM.LBB; nothing when the file is not a PE file holding them all: a weapon type's
// slot or record, an aircraft type or its layout outside the image, a missile's motor table (or the later one) not
// inside the motor tables with room for two entries.
std::optional<WeaponTables> readWeaponTables(std::span<const uint8_t> fsim);

} // namespace reborn::data
