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

Settings readSettings(std::span<const uint8_t> file)
{
    Settings settings;
    constexpr size_t kBlockAt = 8;
    if (file.size() < kBlockAt + kSettingsBlock + kSettingsNetwork || read32(file, 0) != kSettingsMagic ||
        read32(file, 4) != kSettingsVersion)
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
