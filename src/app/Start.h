// The start by a person (.claude/docs/app.md "The start"): the game folder found or asked for and kept in the settings,
// the missions and tracks chosen in a dialog and flown one after another.
#pragma once

#include "app/CommandLine.h"
#include "app/Dialogs.h"
#include "app/StartPlan.h"

#include <string>

namespace reborn::app
{

// The log's file without a console: reborn.log in the user's folder, this run's alone (the last run's kept as
// reborn.old.log). Its path; empty with a console, or when it cannot be made (logged).
std::string startLogFile(const Options& options);

// The folders of the plan's facts that the command line does not name: the settings' (empty: none), and the program's
// own, its subfolder game, the folder shared with the person and those in it (empty: none of them holds the game).
std::string gameFolderOfSettings(const Options& options);
std::string gameFolderByProgram();

// The game's folder checked and logged; false with what is wrong with it, a line each, in problems.
bool checkGame(const std::string& folder, std::string& problems);

enum class Asked
{
    Done,
    Quit,  // the person chose to end the program
    Failed // logged
};
// The game's folder: options.gameFolder checked, or (empty, or not the game) asked for until one is it; one chosen is
// kept in the settings.
Asked findGame(Options& options, Dialogs& dialogs);

// The start's screen (alone, a game hosted or joined), then the missions and tracks chosen, each flown or played, until
// the screen's Quit; the flight the options name first, without asking. The exit code.
int runAskedFlights(const Options& options, Dialogs& dialogs, const std::string& logFile);

// A failure as a box shows it: what failed, the log's last line, where the log is.
std::string failureText(const std::string& what, const std::string& logFile);

} // namespace reborn::app
