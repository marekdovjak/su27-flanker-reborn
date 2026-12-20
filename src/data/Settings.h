// The player's settings file su27.ini as the simulation's start reads it (.claude/docs/data.md "The settings"): its
// head ("SU27", version 0x10A), a block of 0x3A bytes, the network settings (0x4E bytes), the sides' map colours.
// The block counts only when the network settings were read whole; of it the picture takes the object detail.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

namespace reborn::data
{

inline constexpr char kSettingsName[] = "su27.ini";
inline constexpr uint32_t kSettingsMagic = 0x37325553; // "SU27"
inline constexpr uint32_t kSettingsVersion = 0x10A;
inline constexpr size_t kSettingsBlock = 0x3A;
inline constexpr size_t kSettingsNetwork = 0x4E;
inline constexpr size_t kSettingsObjectDetail = 0x35; // in the block: the cells' objects kept (its low 2 bits)

struct Settings
{
    bool read = false;         // the block counts (the head right, the network settings whole)
    int32_t objectDetail = 0;  // 0..3, when read
};

// The settings of a file's bytes; `read` false when the file is short, its head or version wrong.
Settings readSettings(std::span<const uint8_t> file);

} // namespace reborn::data
