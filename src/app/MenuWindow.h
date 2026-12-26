// The program that starts in its menu (.claude/docs/menu.md): the menu's window, the missions and recordings found and
// read for it, each flight in a window of its own and the menu again after it.
#pragma once

#include "app/CommandLine.h"

#include <string>

namespace reborn::app
{

// The menu until the person ends it; a mission or a track the options name is flown before it. The game's folder is
// found and checked already, the video started. The exit code.
int runMenu(const Options& options, const std::string& logFile);

} // namespace reborn::app
