// The player's settings file su27.ini as the simulation's start reads it (.claude/docs/data.md "The settings"): its
// head ("SU27", version 0x10A), a block of 0x3A bytes, the network settings (0x4E bytes), the sides' map colours.
// The block counts only when the network settings were read whole; of it the picture takes the object detail and the
// option of the rear-view mirrors, the controls the option to fly with the joystick; of the network settings a track
// recorded takes the player's callsign.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace reborn::data
{

inline constexpr char kSettingsName[] = "su27.ini";
inline constexpr uint32_t kSettingsMagic = 0x37325553; // "SU27"
inline constexpr uint32_t kSettingsVersion = 0x10A;
inline constexpr size_t kSettingsBlock = 0x3A;
inline constexpr size_t kSettingsNetwork = 0x4E;
inline constexpr size_t kSettingsJoystick = 0x34;     // in the block: fly with the joystick (not 0)
inline constexpr size_t kSettingsObjectDetail = 0x35; // in the block: the cells' objects kept (its low 2 bits)
inline constexpr size_t kSettingsMirrors = 0x39;      // in the block: the rear-view mirrors (not 0: shown)
inline constexpr size_t kSettingsCallsign = 0x3;      // in the network settings: the player's callsign
inline constexpr size_t kCallsignSize = 11;

// Whether a name can be the player's callsign, wherever he gives it (app.md "The callsign"): 1 to 10 of the letters,
// digits and signs of plain ASCII, no '#' (a comment in reborn.ini), no space at an end.
bool isCallsign(std::string_view name);

struct Settings
{
    bool read = false;            // the block counts (the head right, the network settings whole)
    int32_t objectDetail = 0;     // 0..3, when read
    bool flyWithJoystick = false; // the editor's option (sim.md "The joystick"), when read
    bool mirrors = false;         // the editor's option of the rear-view mirrors (scene.md "The mirrors"), when read
    // The player's callsign as the original keeps it (a track recorded writes it, mission.md "Writing a track"): the
    // file's bytes when its head is right, as many as it has; else (and for the bytes it lacks) the original's own
    // "Remote".
    std::array<uint8_t, kCallsignSize> callsign{'R', 'e', 'm', 'o', 't', 'e'};
};

// The settings of a file's bytes; `read` false when the file is short, its head or version wrong.
Settings readSettings(std::span<const uint8_t> file);

} // namespace reborn::data
