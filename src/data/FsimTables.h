// The original's tables of numbers that core's math needs, read from the player's FSIM.LBB (.claude/docs/data.md
// "FSIM.LBB as data").
#pragma once

#include "core/FixedMath.h"
#include "core/Types.h"

#include <array>
#include <optional>
#include <span>

namespace reborn::data
{

// The places of the tables in SCE 1.5's FSIM.LBB: addresses of its loaded image.
inline constexpr uint32_t kSineTableAddress = 0x462454;
inline constexpr uint32_t kArctangentTableAddress = 0x462658;

struct TrigTableData
{
    std::array<uint16_t, core::fixed::TrigTables::kSineEntries> sine;
    std::array<uint16_t, core::fixed::TrigTables::kArctangentEntries> arctangent;

    // The tables as core takes them; valid while this object lives.
    core::fixed::TrigTables tables() const
    {
        return {sine, arctangent};
    }
};

// The sine and arctangent tables from the bytes of FSIM.LBB; nothing when the file is not a PE file holding them.
std::optional<TrigTableData> readTrigTables(std::span<const uint8_t> fsim);

} // namespace reborn::data
