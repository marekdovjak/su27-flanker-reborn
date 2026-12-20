#include "app/Settings.h"

#include "app/Files.h"
#include "platform/Platform.h"

#include <array>
#include <string>
#include <vector>

namespace reborn::app
{

data::ProgramSettings loadSettings(const Options& options)
{
    data::ProgramSettings settings;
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
            const size_t length = data::writeProgramSettings(settings, text);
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
                std::array<data::ProgramSettingsProblem, 8> problems{};
                const size_t count = data::readProgramSettings(
                    std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size()), settings, problems);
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
    if (!options.smooth.empty())
    {
        data::smoothSettingOf(options.smooth, settings.smooth);
    }
    return settings;
}

} // namespace reborn::app
