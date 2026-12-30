#include "app/ControlsFile.h"

#include "app/Files.h"
#include "app/Settings.h"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <iterator>
#include <span>
#include <system_error>
#include <vector>

namespace reborn::app
{

namespace
{
bool pathOf(const Options& options, std::string& path)
{
    std::string folder;
    if (!userFolder(options, folder))
    {
        return false;
    }
    path = pathIn(folder, data::kControlsName);
    return true;
}

bool isThere(const std::string& path)
{
    std::error_code wrong;
    return std::filesystem::exists(std::filesystem::path(std::u8string(path.begin(), path.end())), wrong);
}
} // namespace

void loadControls(const Options& options, data::Controls& controls)
{
    controls = data::Controls();
    std::string path;
    if (!pathOf(options, path) || !isThere(path))
    {
        return;
    }
    std::vector<uint8_t> bytes;
    std::string error;
    if (!readWholeFile(path, bytes, error))
    {
        platform::log(("The controls are not read: " + error).c_str());
        return;
    }
    std::array<data::ControlsProblem, 16> problems;
    const size_t wrong =
        data::readControls({reinterpret_cast<const char*>(bytes.data()), bytes.size()}, controls, problems);
    for (size_t i = 0; i < std::min(wrong, problems.size()); ++i)
    {
        platform::log((path + ", line " + std::to_string(problems[i].line) + ": " + std::string(problems[i].reason) +
                       "; left out")
                          .c_str());
    }
}

bool keepControls(const Options& options, const data::Controls& controls, std::string& error)
{
    std::string path;
    if (!pathOf(options, path))
    {
        error = "the user's folder cannot be had";
        return false;
    }
    if (controls.deviceCount == 0 && controls.keys == data::Controls().keys && !isThere(path))
    {
        return true;
    }
    std::vector<char> text(data::kMaxControlsText);
    const size_t length = data::writeControls(controls, text);
    if (length == 0)
    {
        error = "too many assignments";
        return false;
    }
    return writeWholeFile(path, std::span<const uint8_t>(reinterpret_cast<const uint8_t*>(text.data()), length), error);
}

data::UsualAxes usualAxes(const data::ProgramSettings& settings)
{
    data::UsualAxes axes;
    axes.usual = settings.joystickAxes == data::ProgramSettings{}.joystickAxes;
    axes.axes = settings.joystickAxes;
    axes.reversed = settings.joystickInvert;
    return axes;
}

menu::ControlsPage::Letters keyLetters()
{
    menu::ControlsPage::Letters letters{};
    for (uint16_t place = 1; place < letters.size(); ++place)
    {
        char letter[16];
        platform::keyLetter(place, letter);
        std::copy(std::begin(letter), std::end(letter), letters[place].begin());
    }
    return letters;
}

std::span<const data::DeviceState> Devices::read()
{
    const size_t count = platform::deviceStates(raw_);
    for (size_t i = 0; i < count; ++i)
    {
        const platform::DeviceState& raw = raw_[i];
        data::DeviceState& state = states_[i];
        state = {};
        state.id = {raw.vendor, raw.product, 0, raw.gamepad};
        for (size_t before = 0; before < i; ++before)
        {
            const data::DeviceId& other = states_[before].id;
            state.id.ordinal = static_cast<uint8_t>(state.id.ordinal + (other.vendor == raw.vendor &&
                                                                        other.product == raw.product &&
                                                                        other.gamepad == raw.gamepad));
        }
        state.name = raw.name;
        state.axisCount = std::min<uint32_t>(raw.axisCount, data::DeviceState::kMostAxes);
        state.buttonCount = std::min<uint32_t>(raw.buttonCount, data::DeviceState::kMostButtons);
        state.hatCount = std::min<uint32_t>(raw.hatCount, data::DeviceState::kMostHats);
        std::copy_n(raw.axes, state.axes.size(), state.axes.begin());
        std::copy_n(raw.hats, state.hats.size(), state.hats.begin());
        state.pressed = raw.pressed;
    }
    return {states_.data(), count};
}

} // namespace reborn::app
