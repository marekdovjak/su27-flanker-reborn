// The views' tables of the player's FSIM.LBB (.claude/docs/scene.md "The views"): the cockpit view's rectangle,
// the screen's aspect, the cockpit's 3D picture's bottom by the pan's column, the padlock's lowest pan, the pilot's
// eye. Nothing of the original
// is copied: the values are read at their places.
#pragma once

#include "core/Types.h"

#include <array>
#include <optional>
#include <span>

namespace reborn::data
{

// The places in SCE 1.5's FSIM.LBB.
inline constexpr uint32_t kCockpitViewRectAddress = 0x463198; // left, top, width, height (16 bits each)
inline constexpr uint32_t kScreenAspectAddress = 0x47E29A;    // the screen's aspect: two 16-bit values
inline constexpr uint32_t kCockpitBottomsAddress = 0x4631B8;  // the 3D picture's bottom by |pan across| / 0x140
inline constexpr uint32_t kPadlockFloorAddress = 0x4631C8;    // the lowest pan up with a padlock on, by |pan across|
inline constexpr uint32_t kPilotEyeAddress = 0x4638B0;        // the eye in the aircraft's axes (x, y, z, 16 bits)

// The pan's columns: |the pan across| / 0x140, 0..4.
inline constexpr size_t kCockpitPanColumns = 5;

// The points of the padlock's floor (the last beyond every pan; two zeros follow in the file).
inline constexpr size_t kPadlockFloorPoints = 5;

struct ViewTables
{
    std::array<int16_t, 4> cockpitViewRect{}; // left, top, width, height
    std::array<int16_t, 2> screenAspect{};    // the corners' height is scaled by [0] / [1]
    std::array<int16_t, kCockpitPanColumns> cockpitBottoms{};
    std::array<int16_t, 2 * kPadlockFloorPoints> padlockFloor{}; // |pan across|, the lowest pan up; straight between
    std::array<int16_t, 3> pilotEye{};
};

// The tables from FSIM.LBB's bytes; nothing when a place is not in the file.
std::optional<ViewTables> readViewTables(std::span<const uint8_t> fsim);

} // namespace reborn::data
