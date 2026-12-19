// A flight run without a window (--play, --mission with --headless): the game's data and the flight's file loaded into
// the simulation, its steps run as fast as they go, its state trace written (.claude/docs/app.md "A flight without a
// window").
#pragma once

#include "app/CommandLine.h"

namespace reborn::app
{

// The flight of the options; the exit code (0 run, 1 a file or the game's data that cannot be had or loaded).
int runHeadlessFlight(const Options& options);

} // namespace reborn::app
