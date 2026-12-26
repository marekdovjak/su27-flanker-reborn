// The player's callsign in one place (app.md "The callsign"): the menu's setting and the network game's option.
#pragma once

#include "data/ProgramSettings.h"

#include <string_view>

namespace reborn::app
{

// The option of this start when it is given, else the settings'; empty: su27.ini's, as the simulation reads it
// (sim::GameData::callsign). The option is checked (data::isCallsign) where the command line is read.
std::string_view playerCallsign(std::string_view option, const data::ProgramSettings& settings);

} // namespace reborn::app
