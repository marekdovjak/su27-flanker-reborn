// The tables of the original's mission editor in the player's SU27.EXE, read at their places (.claude/docs/editor.md):
// the aircraft types' names, numbers and loads, the weapons' names and weights, the object kinds' names and where
// each can be put. Nothing of the original is copied.
#pragma once

#include "core/Types.h"
#include "data/ObjectKinds.h"

#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <string_view>

namespace reborn::data
{

// The pointers to the aircraft types' records in SCE 1.5's SU27.EXE: an address of its loaded image.
inline constexpr uint32_t kEditorAircraftAddress = 0x45C670;
inline constexpr size_t kEditorAircraft = 14; // the types past them are the Su-27 again
inline constexpr uint32_t kEditorWeaponsAddress = 0x451CA0;
inline constexpr size_t kEditorWeapons = 52; // by the weapon's number; 0 is none
inline constexpr size_t kEditorLoadValues = 12;
inline constexpr size_t kEditorMostLoads = 128;             // of a type; SCE 1.5 has at most 48
inline constexpr uint32_t kEditorObjectsAddress = 0x453A38; // a record of 0x1B bytes for each object kind

#pragma pack(push, 1)
struct REBORN_PACKED EditorAircraftRecord
{
    std::array<char, 12> name; // up to its first 0 byte
    uint16_t slowest;          // 1/2 m/s
    uint16_t usualSpeed;
    uint16_t fastest;
    uint16_t fastestMach; // 1024: the speed of sound
    uint16_t lowest;      // m
    uint16_t usualHeight;
    uint16_t highest;
    uint32_t emptyKg;
    uint32_t fuelKg;
    uint32_t rangeKm;
    uint16_t tasks; // a bit each
    uint32_t loads; // the address of its loads
};
#pragma pack(pop)
static_assert(sizeof(EditorAircraftRecord) == 0x2C);

// A load an aircraft can be given whole.
struct EditorLoad
{
    std::array<char, 20> name{};
    uint16_t tasks = 0;                               // it is for, a bit each
    uint16_t usual = 0;                               // of them those it is the first offered for
    std::array<uint32_t, kEditorLoadValues> values{}; // a flight group's extra values, a station each

    std::string_view nameText() const;
};

struct EditorWeapon
{
    std::array<char, 16> name{};
    uint16_t kg = 0; // of one
    uint16_t kind = 0;

    std::string_view nameText() const;
};

inline constexpr uint16_t kEditorWeaponGun = 0x10; // of `kind`

struct EditorAircraft
{
    std::array<char, 12> name{};
    int32_t slowest = 0; // 1/2 m/s
    int32_t usualSpeed = 0;
    int32_t fastest = 0;     // near the ground
    int32_t fastestMach = 0; // 1024: the speed of sound
    int32_t lowest = 0;      // m
    int32_t usualHeight = 0;
    int32_t highest = 0;
    uint32_t emptyKg = 0;
    uint32_t fuelKg = 0;
    uint32_t rangeKm = 0;
    uint16_t tasks = 0;
    uint32_t loads = 0; // where they lie, for readEditorLoads

    std::string_view nameText() const;
};

using EditorAircraftTable = std::array<EditorAircraft, kEditorAircraft>;

// From the bytes of SU27.EXE; nothing when it is not a PE file holding them all with names of plain letters.
std::optional<EditorAircraftTable> readEditorAircraft(std::span<const uint8_t> exe);
// A type's loads into `loads`; how many: 0 when they are not where the type says or do not fit.
size_t readEditorLoads(std::span<const uint8_t> exe, const EditorAircraft& type, std::span<EditorLoad> loads);

using EditorWeaponTable = std::array<EditorWeapon, kEditorWeapons>;
std::optional<EditorWeaponTable> readEditorWeapons(std::span<const uint8_t> exe);

// What of the object kinds the editor offers (`places`).
enum EditorPlaces : uint8_t
{
    kEditorAirDefence = 0x1,
    kEditorShip = 0x2,
    kEditorRadar = 0x4,
    kEditorAircraftKind = 0x8,
    kEditorStanding = 0x10, // can be put as an object that only stands there
};

// A kind's part of the original's encyclopedia (`part`): its group, and whether it is shown there.
enum EncyclopediaPart : uint8_t
{
    kPartVehicle = 0x0,
    kPartAirDefence = 0x1,
    kPartShip = 0x2,
    kPartRadar = 0x4,
    kPartAircraft = 0x8,
    kPartWeapon = 0x20,
    kPartShown = 0x40,
};

struct EditorObject
{
    std::array<char, 24> name{}; // empty: none
    uint8_t unitType = 0;        // the ground unit's type, for one of the first three
    uint8_t places = 0;
    uint8_t part = 0;

    std::string_view nameText() const;
};

using EditorObjectTable = std::array<EditorObject, kObjectKinds>; // by the kind
// True when `table` was filled.
bool readEditorObjects(std::span<const uint8_t> exe, EditorObjectTable& table);

} // namespace reborn::data
