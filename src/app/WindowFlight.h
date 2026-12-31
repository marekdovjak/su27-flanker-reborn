// A flight in the window (--play, --mission without --headless): the simulation's frames paced by the wall clock as the
// original paces its pictures, the window's keys into the key queue, each frame's classic flat picture shown at every
// refresh of the display (.claude/docs/app.md "A flight in the window").
#pragma once

#include "app/CommandLine.h"
#include "data/FlightNotes.h"
#include "data/ProgramSettings.h"
#include "platform/Platform.h"

#include <cstdint>
#include <string>
#include <vector>

namespace reborn::app
{

class Display;

// The window a flight needs, by the options and the settings; without its title and its function keys.
platform::WindowSettings flightWindow(const Options& options, const data::ProgramSettings& settings);

// What the menu tells of a flight beside its exit code.
struct FlightNews
{
    bool began = false;   // the world stood and, in a network game, the other side was there
    // The window's GL context was made anew in the flight (the system took it, Android; --press's `renew`): what the
    // caller keeps of GL over the flight is gone with the old one, and the flight's own check of it is used up.
    bool renewed = false;
    std::string gameOver; // a network game the host or the network ended: why; empty when the player ended it
    // For the debriefing's page: the file as it was written (empty: none was), and what the flight keeps beside it,
    // when the menu gives it room.
    std::vector<uint8_t> debriefing;
    data::FlightNotes* notes = nullptr;
};

// The flight of the options in a window; the exit code (0 flown, 1 a file, the game's data, the window or GL that
// cannot be had). `shared`: the menu's window, open as flightWindow says, flown in and left open with nothing of the
// flight in it; null: a window of its own. `news`, when given, is filled.
int runWindowFlight(const Options& options, Display* shared = nullptr, FlightNews* news = nullptr);

} // namespace reborn::app
