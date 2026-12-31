#include "data/Settings.h"

namespace reborn::data
{

namespace
{
uint32_t read32(std::span<const uint8_t> bytes, size_t at)
{
    return uint32_t{bytes[at]} | uint32_t{bytes[at + 1]} << 8 | uint32_t{bytes[at + 2]} << 16 |
           uint32_t{bytes[at + 3]} << 24;
}
} // namespace

bool isCallsign(std::string_view name)
{
    if (name.empty() || name.size() >= kCallsignSize || name.front() == ' ' || name.back() == ' ')
    {
        return false;
    }

    for (const char c : name)
    {
        if (c < ' ' || c > '~' || c == '#')
        {
            return false;
        }
    }

    return true;
}

Settings readSettings(std::span<const uint8_t> file)
{
    Settings settings;
    constexpr size_t kBlockAt = 8;

    if (file.size() < kBlockAt || read32(file, 0) != kSettingsMagic || read32(file, 4) != kSettingsVersion)
    {
        return settings;
    }

    // The original reads the network settings over its own as far as the file goes, whole or not.
    constexpr size_t kCallsignAt = kBlockAt + kSettingsBlock + kSettingsCallsign;

    for (size_t i = 0; i < kCallsignSize && kCallsignAt + i < file.size(); ++i)
    {
        settings.callsign[i] = file[kCallsignAt + i];
    }

    if (file.size() < kBlockAt + kSettingsBlock + kSettingsNetwork)
    {
        return settings;
    }

    settings.read = true;
    settings.objectDetail = file[kBlockAt + kSettingsObjectDetail] & 3;
    settings.flyWithJoystick = file[kBlockAt + kSettingsJoystick] != 0;
    settings.mirrors = file[kBlockAt + kSettingsMirrors] != 0;

    return settings;
}

} // namespace reborn::data
