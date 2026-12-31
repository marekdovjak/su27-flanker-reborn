// What a start does: where the game folder comes from, what runs, whether a person is asked (.claude/docs/app.md "The
// start"). Without files, dialogs or the platform, so that the unit tests check every case.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

namespace reborn::app
{

struct StartFacts
{
    // Dialogs and boxes may open (attendedStart).
    bool attended = false;
    // What the command line names.
    bool flight = false; // --play or --mission
    bool view = false;   // --view without a flight
    bool frames = false; // --frames
    bool script = false; // an option of a script's or a test's run: it ends by itself
    // The system leaves an ended program on the screen, black (the iPad, the iPhone): it goes on with the list.
    bool staysOpen = false;
    // The game folders known.
    bool gameGiven = false;      // --game
    bool gameInSettings = false; // reborn.ini's game
    bool gameByProgram = false;  // the program's own folder or its subfolder game holds it
};

enum class StartGame
{
    None,     // runs without it
    Given,    // the command line's
    Settings, // reborn.ini's
    Program,  // the program's folder or its subfolder
    Ask,      // the person chooses it
    Missing   // needed, not known, and nobody to ask: an error
};

enum class StartRun
{
    Nothing,      // nothing named and nobody to ask: an error
    Flight,       // the flight named, then the end
    Viewer,       // the data viewer
    EmptyWindow,  // the window of one colour (--frames alone)
    AskedFlights, // the missions and tracks a person chooses, one after another; the one named first, if any
};

struct StartPlan
{
    StartGame game = StartGame::None;
    StartRun run = StartRun::Nothing;
};

// Whether a person sits at this start, to be asked and told: no option says what runs (a script's or a test's start),
// or the answers come from a file (--dialog-answers, --menu-script); never with the dialogs off (REBORN_NO_DIALOGS).
// Read from the raw arguments, so that it is known for a wrong command line too.
bool attendedStart(std::span<const char* const> arguments, bool dialogsOff);

StartPlan planStart(const StartFacts& facts);

// The seed of a mission flown from the menu or the editor (mission.md, the head's stamp): the one --seed gave; else,
// with a menu's script, the options' own 0, so that a script's run is the same each time; else `now`, the system's
// time, as the original takes it for a mission flown: what a mission leaves to chance comes out anew at each flight.
uint32_t menuFlightSeed(bool given, uint32_t seed, bool scripted, uint32_t now);

// The object detail of a flight from the menu or the editor (the map's objects the simulation and the pictures keep):
// the one --object-detail gave; else, with a menu's script, the game's own (su27.ini's, as every comparison with the
// original flies); else the settings' `object-detail`, which is all of them unless the player says otherwise.
int32_t menuFlightObjectDetail(bool given, int32_t detail, bool scripted, int32_t setting);

enum class FlightKind
{
    None, // neither: not a file to fly
    Mission,
    Track
};
// What a file is, by its extension (*.mis flown, *.trk played, in any case).
FlightKind flightKindOf(std::string_view path);

} // namespace reborn::app
