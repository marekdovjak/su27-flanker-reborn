// The mission flown last, kept in a file of its own in the user's folder (.claude/docs/menu.md "The mission flown
// last"): not a choice of the player's, so not among the settings.
#pragma once

#include "app/CommandLine.h"
#include "menu/MissionList.h"

#include <string>

namespace reborn::app
{

inline constexpr const char* kLastMissionName = "last-mission.txt";

struct LastMission
{
    menu::MissionPlace place = menu::MissionPlace::Game;
    std::string path; // within the place's folder; empty: none was flown
};

// None when the file is not there or does not say one.
LastMission readLastMission(const Options& options);
// A file that cannot be written is logged; the flight goes on.
void keepLastMission(const Options& options, const LastMission& last);

} // namespace reborn::app
