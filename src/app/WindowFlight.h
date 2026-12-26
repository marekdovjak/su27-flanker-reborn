// A flight in the window (--play, --mission without --headless): the simulation's frames paced by the wall clock as the
// original paces its pictures, the window's keys into the key queue, each frame's classic flat picture shown at every
// refresh of the display (.claude/docs/app.md "A flight in the window").
#pragma once

#include "app/CommandLine.h"
#include "data/ProgramSettings.h"
#include "platform/Platform.h"

namespace reborn::app
{

class Display;

// The window a flight needs, by the options and the settings; without its title and its function keys.
platform::WindowSettings flightWindow(const Options& options, const data::ProgramSettings& settings);

// The flight of the options in a window; the exit code (0 flown, 1 a file, the game's data, the window or GL that
// cannot be had). `shared`: the menu's window, open as flightWindow says, flown in and left open with nothing of the
// flight in it; null: a window of its own.
int runWindowFlight(const Options& options, Display* shared = nullptr);

} // namespace reborn::app
