// A flight in the window (--play, --mission without --headless): the simulation's frames paced by the wall clock as the
// original paces its pictures, the window's keys into the key queue, each frame's classic flat picture shown at every
// refresh of the display (.claude/docs/app.md "A flight in the window").
#pragma once

#include "app/CommandLine.h"

namespace reborn::app
{

// The flight of the options in a window; the exit code (0 flown, 1 a file, the game's data, the window or GL that
// cannot be had).
int runWindowFlight(const Options& options);

} // namespace reborn::app
