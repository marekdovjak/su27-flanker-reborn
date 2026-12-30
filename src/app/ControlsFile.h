// The player's assignments in the user's folder (controls.ini, data's Controls; .claude/docs/controls.md "The file"),
// and the platform's devices as they know them.
#pragma once

#include "app/CommandLine.h"
#include "data/Controls.h"
#include "data/ProgramSettings.h"
#include "menu/ControlsPage.h"
#include "platform/Platform.h"

#include <array>
#include <cstddef>
#include <string>

namespace reborn::app
{

// The usual ones without a file; what does not read is logged and left out.
void loadControls(const Options& options, data::Controls& controls);
// False with the reason in error. With everything as usual no file is made.
bool keepControls(const Options& options, const data::Controls& controls, std::string& error);

// What reborn.ini says of the axes of a joystick nobody assigned yet.
data::UsualAxes usualAxes(const data::ProgramSettings& settings);

// What the keyboard's layout writes with each key now, for the table.
menu::ControlsPage::Letters keyLetters();

// The devices connected; the states' names live here.
class Devices
{
public:
    std::span<const data::DeviceState> read();

private:
    std::array<platform::DeviceState, platform::kMaxDevices> raw_{};
    std::array<data::DeviceState, platform::kMaxDevices> states_{};
};

} // namespace reborn::app
