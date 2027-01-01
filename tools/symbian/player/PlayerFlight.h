// A flight as the menu asks for it (PlayerMenu.cpp), flown or played by PlayerRun.cpp, and what it leaves for the
// menu's pages. Portable.
#pragma once

#include "FlightIo.h"
#include "PlayerBridge.h"

#include "data/Corrections.h"
#include "data/FlightNotes.h"
#include "data/Mission.h"
#include "data/ProgramSettings.h"
#include "sim/HeadlessFlight.h"

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

namespace reborn::player
{

struct FlightOrder
{
    std::string_view file;   // the mission's or the recording's, its whole path
    bool plays = false;      // a recording
    std::string_view trace;  // the flight's trace, its whole path; empty: none
    std::string_view record; // the mission flown written as a recording, its whole path; empty: not, and
                             // not beside a trace (the phone writes one file as the flight goes)
    // Of a mission flown: its seed, the original's bugs fixed, and the map's objects that the simulation and the
    // picture keep (0 to 3, or the game's su27.ini's). A recording has its own.
    uint32_t seed = 0;
    data::Corrections corrections;
    int32_t objectDetail = data::kGameObjectDetail;
    sim::MirrorsUse mirrors = sim::MirrorsUse::Game;
    bool sideColours = false; // the sides' markings in colours
    // What the modern picture draws (ground-distance to render-scale); null: classic flat's.
    const data::ProgramSettings* modern = nullptr;
    const data::ProgramSettings* sound = nullptr; // how it is heard; null: not
    data::FlightNotes* notes = nullptr;           // what the debriefing's page needs beside the file
};

struct FlightNews
{
    bool began = false;                  // its first picture was shown
    std::optional<uint32_t> soundVolume; // set by the phone's keys in the flight, %
    std::span<const uint8_t> debriefing; // debrf.tmp as the original writes it, in the flight's memory
};

// The flight flown by hand or the recording played. Again: a recording to its end; Ended: flown to its end, or left.
Ending flyOrder(bridge::Io& io, Screen& screen, const FlightOrder& order, FlightNews& news);

} // namespace reborn::player
