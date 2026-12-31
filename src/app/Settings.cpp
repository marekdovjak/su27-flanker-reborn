#include "app/Settings.h"

#include "app/Files.h"
#include "platform/Platform.h"

#include <array>
#include <string>
#include <utility>
#include <vector>

namespace reborn::app
{

data::ProgramSettings deviceDefaults()
{
    return platform::touchDevice() ? data::weakerDeviceSettings() : data::ProgramSettings{};
}

data::ProgramSettings loadFileSettings(const Options& options, const data::ProgramSettings& defaults)
{
    data::ProgramSettings settings = defaults;
    std::string folder;

    if (userFolder(options, folder))
    {
        const std::string path = pathIn(folder, data::kProgramSettingsName);
        std::vector<uint8_t> bytes;
        std::string error;
        platform::InputFile probe;

        if (!probe.open(path.c_str()))
        {
            // Missing: made with the defaults, for the player to change.
            std::array<char, data::kMaxProgramSettingsText> text{};
            const size_t length = data::writeProgramSettings(settings, defaults, text);

            if (!writeWholeFile(path, std::span<const uint8_t>(reinterpret_cast<const uint8_t*>(text.data()), length),
                                error))
            {
                platform::log(("The settings cannot be written: " + error).c_str());
            }
            else
            {
                platform::log(("Wrote " + path + ": the settings' defaults").c_str());
            }
        }
        else
        {
            probe.close();

            if (!readWholeFile(path, bytes, error))
            {
                platform::log(("The settings cannot be read: " + error).c_str());
            }
            else
            {
                std::string_view text(reinterpret_cast<const char*>(bytes.data()), bytes.size());

                // A file of an earlier version: its values that were the defaults made comments once, so a later
                // default reaches them (data's upgradeProgramSettings).
                std::vector<char> upgraded;

                if (data::programSettingsVersion(text) < data::kProgramSettingsVersion)
                {
                    upgraded.resize(bytes.size() * 2 + data::kMaxProgramSettingsText);

                    size_t changed = 0;
                    const size_t length = data::upgradeProgramSettings(text, defaults, upgraded, changed);

                    if (length != 0 &&
                        writeWholeFile(
                            path, std::span<const uint8_t>(reinterpret_cast<const uint8_t*>(upgraded.data()), length),
                            error))
                    {
                        text = std::string_view(upgraded.data(), length);
                        platform::log(("Updated " + path + " to the settings' version " +
                                       std::to_string(data::kProgramSettingsVersion) + ": " + std::to_string(changed) +
                                       " values that were the defaults made comments, the defaults now in force")
                                          .c_str());
                    }
                    else
                    {
                        platform::log(("The settings cannot be updated: " + error).c_str());
                    }
                }

                std::array<data::ProgramSettingsProblem, 8> problems{};
                const size_t count = data::readProgramSettings(text, settings, problems);

                for (size_t i = 0; i < count && i < problems.size(); ++i)
                {
                    platform::log((path + ", line " + std::to_string(problems[i].line) + ": " +
                                   std::string(problems[i].reason) + "; the default kept")
                                      .c_str());
                }

                if (count > problems.size())
                {
                    platform::log(
                        (path + ": " + std::to_string(count - problems.size()) + " lines more do not read").c_str());
                }
            }
        }
    }

    return settings;
}

data::ProgramSettings loadSettings(const Options& options)
{
    data::ProgramSettings settings = loadFileSettings(options);

    // The command line above them.
    if (!options.renderer.empty())
    {
        data::rendererSettingOf(options.renderer, settings.renderer);
    }

    if (options.fullscreen)
    {
        settings.fullscreen = true;
    }

    if (!options.look.empty())
    {
        data::lookSettingOf(options.look, settings.look);
    }

    if (!options.classicSize.empty())
    {
        data::classicSizeSettingOf(options.classicSize, settings.classicSize);
    }

    if (!options.gamepad.empty())
    {
        data::gamepadSettingOf(options.gamepad, settings.gamepad);
    }

    if (!options.touch.empty())
    {
        data::touchSettingOf(options.touch, settings.touch);
    }

    if (!options.smooth.empty())
    {
        data::smoothSettingOf(options.smooth, settings.smooth);
    }

    if (!options.sound.empty())
    {
        data::soundSettingOf(options.sound, settings.sound);
    }

    if (options.soundVolume >= 0)
    {
        settings.soundVolume = static_cast<uint32_t>(options.soundVolume);
    }

    if (options.soundLatency >= 0)
    {
        settings.soundLatency = static_cast<uint32_t>(options.soundLatency);
    }

    if (!options.soundInterpolation.empty())
    {
        data::soundInterpolationOf(options.soundInterpolation, settings.soundInterpolation);
    }

    if (!options.settingLines.empty())
    {
        std::array<data::ProgramSettingsProblem, 1> problems{};

        data::readProgramSettings(options.settingLines, settings, problems); // read by the command line already
    }

    return settings;
}

bool keepSettings(const Options& options, const data::ProgramSettings& settings,
                  std::span<const std::string_view> names, std::string& error, const data::ProgramSettings& defaults)
{
    std::string folder;

    if (!userFolder(options, folder))
    {
        error = "the user's folder cannot be had";
        return false;
    }

    loadFileSettings(options, defaults); // makes a missing file, brings one of an earlier version up to date

    const std::string path = pathIn(folder, data::kProgramSettingsName);
    std::vector<uint8_t> bytes;

    if (!readWholeFile(path, bytes, error))
    {
        return false;
    }

    std::string text(bytes.begin(), bytes.end());
    const std::string before = text;

    for (const std::string_view name : names)
    {
        std::string changed(text.size() * 4 + data::kMaxSettingLine, '\0');
        const size_t length = data::setProgramSettingLine(text, settings, defaults, name, changed);

        if (length == 0 && !text.empty())
        {
            error = std::string(name) + ": the setting cannot be written";
            return false;
        }

        changed.resize(length);
        text = std::move(changed);
    }

    if (text == before)
    {
        return true;
    }

    return writeWholeFile(path, std::span<const uint8_t>(reinterpret_cast<const uint8_t*>(text.data()), text.size()),
                          error);
}

} // namespace reborn::app
