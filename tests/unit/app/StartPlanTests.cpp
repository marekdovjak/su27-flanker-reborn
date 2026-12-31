// What a start does, case by case (app.md "The start").
#include "app/StartPlan.h"

#include <doctest/doctest.h>

#include <array>
#include <vector>

using namespace reborn::app;

TEST_CASE("start: who is asked")
{
    struct Case
    {
        std::vector<const char*> arguments;
        bool dialogsOff;
        bool attended;
    };

    const Case cases[] = {
        {{"reborn"}, false, true},
        {{"reborn"}, true, false},
        {{"reborn", "--game", "D:\\Flanker"}, false, true},
        {{"reborn", "--user", "u", "--fullscreen"}, false, true},
        {{"reborn", "--no-such-option"}, false, true},
        {{"reborn", "--play", "AIR1.TRK"}, false, false},
        {{"reborn", "--mission", "A.MIS"}, false, false},
        {{"reborn", "--headless"}, false, false},
        {{"reborn", "--game", "g", "--frames", "0"}, false, false},
        {{"reborn", "--view"}, false, false},
        {{"reborn", "--capture", "a.bmp"}, false, false},
        {{"reborn", "--hidden-window"}, false, false},
        {{"reborn", "--pictures", "p"}, false, false},
        {{"reborn", "--help"}, false, false},
        {{"reborn", "-h"}, false, false},
        {{"reborn", "--version"}, false, false},
        // The tests' answers: whatever else is said.
        {{"reborn", "--dialog-answers", "a.txt", "--frames", "2", "--hidden-window"}, true, true},
        {{"reborn", "--hidden-window", "--dialog-answers", "a.txt"}, false, true},
        {{"reborn", "--hidden-window", "--menu-script", "a.txt"}, true, true},
    };

    for (const Case& c : cases)
    {
        CAPTURE(c.arguments.back());
        CHECK(attendedStart(c.arguments, c.dialogsOff) == c.attended);
    }
}

TEST_CASE("start: the game's folder and what runs")
{
    struct Case
    {
        const char* name;
        // attended, flight, view, frames, script, stays open; the game given, in the settings, by the program
        StartFacts facts;
        StartGame game;
        StartRun run;
    };

    const Case cases[] = {
        {"alone",
         {true, false, false, false, false, false, false, false, false},
         StartGame::Ask,
         StartRun::AskedFlights},
        {"--game",
         {true, false, false, false, false, false, true, true, true},
         StartGame::Given,
         StartRun::AskedFlights},
        {"kept",
         {true, false, false, false, false, false, false, true, true},
         StartGame::Settings,
         StartRun::AskedFlights},
        {"beside",
         {true, false, false, false, false, false, false, false, true},
         StartGame::Program,
         StartRun::AskedFlights},
        {"answers",
         {true, false, false, true, false, false, false, true, false},
         StartGame::Settings,
         StartRun::AskedFlights},
        {"a flight, --game",
         {false, true, false, false, false, false, true, true, true},
         StartGame::Given,
         StartRun::Flight},
        {"a flight, kept",
         {false, true, false, true, false, false, false, true, true},
         StartGame::Settings,
         StartRun::Flight},
        {"a flight, beside",
         {false, true, false, false, false, false, false, false, true},
         StartGame::Program,
         StartRun::Flight},
        {"a flight, none",
         {false, true, false, false, false, false, false, false, false},
         StartGame::Missing,
         StartRun::Flight},
        // Where an ended program stays on the screen (the iPad), a named flight goes on with the list; a script's ends.
        {"a flight, stays",
         {false, true, false, false, false, true, false, false, true},
         StartGame::Program,
         StartRun::AskedFlights},
        {"a script, stays",
         {false, true, false, false, true, true, false, false, true},
         StartGame::Program,
         StartRun::Flight},
        {"--view, --game",
         {false, false, true, false, false, false, true, false, false},
         StartGame::Given,
         StartRun::Viewer},
        {"--view, kept",
         {false, false, true, true, false, false, false, true, false},
         StartGame::Settings,
         StartRun::Viewer},
        {"--view, none",
         {false, false, true, false, false, false, false, false, false},
         StartGame::Missing,
         StartRun::Viewer},
        {"--frames",
         {false, false, false, true, false, false, false, false, false},
         StartGame::None,
         StartRun::EmptyWindow},
        {"--frames, kept",
         {false, false, false, true, false, false, false, true, true},
         StartGame::None,
         StartRun::EmptyWindow},
        {"--frames, --game",
         {false, false, false, true, false, false, true, false, false},
         StartGame::Given,
         StartRun::EmptyWindow},
        {"nobody", {false, false, false, false, false, false, false, true, true}, StartGame::None, StartRun::Nothing},
        {"nobody, --game",
         {false, false, false, false, false, false, true, false, false},
         StartGame::Given,
         StartRun::Nothing},
    };

    for (const Case& c : cases)
    {
        CAPTURE(c.name);

        const StartPlan plan = planStart(c.facts);

        CHECK(plan.game == c.game);
        CHECK(plan.run == c.run);
    }
}

TEST_CASE("start: a mission flown from the menu has the time as its seed, a script's or one given its own")
{
    // A person in the menu: another flight each time, as the original's (the system's time).
    CHECK(menuFlightSeed(false, 0, false, 1234567) == 1234567);
    CHECK(menuFlightSeed(false, 0, false, 1234568) == 1234568);

    // --seed is the player's own word, whatever the time; 0 too.
    CHECK(menuFlightSeed(true, 77, false, 1234567) == 77);
    CHECK(menuFlightSeed(true, 0, false, 1234567) == 0);

    // A menu's script (a test, a film) flies the same flight each time.
    CHECK(menuFlightSeed(false, 0, true, 1234567) == 0);
}

TEST_CASE("start: a flight from the menu keeps the settings' object detail, a script's or one given its own")
{
    // A person in the menu: the settings' (3: every house and tree, in the simulation too); "game" there is -1.
    CHECK(menuFlightObjectDetail(false, -1, false, 3) == 3);
    CHECK(menuFlightObjectDetail(false, -1, false, 1) == 1);
    CHECK(menuFlightObjectDetail(false, -1, false, -1) == -1);

    // --object-detail is the player's own word.
    CHECK(menuFlightObjectDetail(true, 0, false, 3) == 0);
    CHECK(menuFlightObjectDetail(true, -1, false, 3) == -1);

    // A menu's script flies with the game's own su27.ini, as the original and every comparison with it.
    CHECK(menuFlightObjectDetail(false, -1, true, 3) == -1);
}

TEST_CASE("start: a file flown or played by its extension")
{
    CHECK(flightKindOf("C:\\Hra\\MISSION\\AIR1.TRK") == FlightKind::Track);
    CHECK(flightKindOf("a.b/quick.Mis") == FlightKind::Mission);
    CHECK(flightKindOf(".mis") == FlightKind::Mission);
    CHECK(flightKindOf("su27.ini") == FlightKind::None);
    CHECK(flightKindOf("mis") == FlightKind::None);
    CHECK(flightKindOf("") == FlightKind::None);
}
