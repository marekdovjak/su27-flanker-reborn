// The missions and recordings of the game's folder and of the player's own, found and read for the menu's list
// (.claude/docs/menu.md).
#pragma once

#include "menu/MissionList.h"

#include <string>
#include <vector>

namespace reborn::app
{

struct MissionFolders
{
    std::string game;   // the game's folder: its MISSION and every other folder in it
    std::string player; // the user's folder: its missions and tracks
};

// The list made anew of the files of both, without their lines yet. A folder that is not there gives none.
void findMissions(const MissionFolders& folders, menu::MissionList& list);

// The file of an entry.
std::string missionPath(const MissionFolders& folders, const menu::MissionEntry& entry);

// Lines read until all are or so many microseconds are gone, one at least: a part between two pictures. False when
// none was missing. A file that cannot be read is damaged.
bool readMissions(const MissionFolders& folders, menu::MissionList& list, uint64_t microseconds);

} // namespace reborn::app
