// The tables of the original's mission editor in the player's SU27.EXE, read at their places (.claude/docs/editor.md):
// the aircraft types' names and numbers. Nothing of the original is copied.
#pragma once

#include "core/Types.h"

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

struct EditorAircraft
{
    std::array<char, 12> name{};
    int32_t slowest = 0; // 1/2 m/s
    int32_t usualSpeed = 0;
    int32_t fastest = 0;
    int32_t lowest = 0; // m
    int32_t usualHeight = 0;
    int32_t highest = 0;
    uint32_t emptyKg = 0;
    uint32_t fuelKg = 0;
    uint32_t rangeKm = 0;
    uint16_t tasks = 0;

    std::string_view nameText() const;
};

using EditorAircraftTable = std::array<EditorAircraft, kEditorAircraft>;

// From the bytes of SU27.EXE; nothing when it is not a PE file holding them all with names of plain letters.
std::optional<EditorAircraftTable> readEditorAircraft(std::span<const uint8_t> exe);

} // namespace reborn::data
