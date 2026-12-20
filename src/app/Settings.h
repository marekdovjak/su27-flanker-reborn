// The program's settings (reborn.ini in the user's folder, data's ProgramSettings) read at the start, made with the
// defaults when missing, and the command line put above them (.claude/docs/app.md "The settings").
#pragma once

#include "app/CommandLine.h"
#include "data/ProgramSettings.h"

namespace reborn::app
{

// The settings of the user's folder with the options above them. A file that cannot be read or written, a line that
// does not read: logged, the defaults kept (the program runs on).
data::ProgramSettings loadSettings(const Options& options);

} // namespace reborn::app
