// A flight run, the same in every program that runs one (reborn with or without its window, reborn-headless, the
// Symbian program): the game's data loaded, the flight's file read and loaded into a world, its frames run (headless as
// fast as they go, in reborn's window by its clock), its state trace written (.claude/docs/sim.md "A flight run
// headless", "A flight in a window"). The program gives the files' bytes, the memory, the log and the trace's output
// (FlightHost); nothing here reads a file or allocates by itself.
#pragma once

#include "data/Corrections.h"
#include "data/FlightNotes.h"
#include "data/Trace.h"
#include "sim/GameData.h"
#include "sim/Joystick.h"
#include "sim/Rates.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace reborn::sim
{

class NetworkGame;
struct JoinedMission;

// What a flight run needs of the program that runs it.
class FlightHost
{
public:
    // A line of the log, without its line end.
    virtual void log(std::string_view line) = 0;
    // `size` bytes kept until the run ends, aligned for any object; empty when there is no memory.
    virtual std::span<uint8_t> memory(size_t size) = 0;

    // A counter for the steps' times and its ticks a second; 0 a second: no times.
    virtual uint64_t ticks()
    {
        return 0;
    }

    virtual uint64_t ticksPerSecond()
    {
        return 0;
    }

protected:
    ~FlightHost() = default;
};

class World;

// What draws the flight's pictures (the scene and a renderer), told by the frames' loop.
class PictureListener
{
public:
    // After the load: the flight's first picture (its time of day already refreshed by the load).
    virtual void firstPicture(World& world) = 0;
    // After a frame's steps (the drawn poses predicted): the picture, drawn with the time of day as it is.
    virtual void picture(World& world) = 0;
    // After the picture's end in the simulation (World::endPicture, whose result is `coloursChanged`): the palette.
    virtual void pictureEnd(World& world, bool coloursChanged) = 0;

protected:
    ~PictureListener() = default;
};

// The flight as the program found it.
// Whether the cockpit shows the original's rear-view mirrors (scene.md "The mirrors"): never, as the game's su27.ini
// says, or always.
enum class MirrorsUse : uint8_t
{
    Off,
    Game,
    On,
};

// The word of a MirrorsUse (off, game, on) and back; false for another word.
std::string_view mirrorsUseName(MirrorsUse use);
bool mirrorsUseOf(std::string_view word, MirrorsUse& use);

struct FlightSetup
{
    bool play = false;                 // --play: a track played (or a file without step records flown without keys)
    std::string_view path;             // the flight's file as found, for messages
    std::span<const uint8_t> file;     // its bytes
    std::string_view controlsPath;     // --controls-from's file, for messages
    std::span<const uint8_t> controls; // its bytes; empty: no scripted controls
    std::string_view keys;             // --keys: a key script (Name@step[+held],...); empty: none
    // The map's objects the flight keeps (--object-detail): 0 to 3, or data::kGameObjectDetail for the game's own
    // su27.ini, as the original. A track played with a record of its own has that one.
    int32_t objectDetail = data::kGameObjectDetail;
    // The joystick (sim.md "The joystick"). A trace of --controls-from whose controls a joystick read brings its own
    // (its head's device and calibration, its `joy.*` controls). Else --joystick's script of the readings: a joystick
    // that answers, with every axis it names, read whatever su27.ini says. Else the device the window reads
    // (FlightRun::windowJoystick), used as `joystickUse` says. The calibration: the program's file (86 bytes as the
    // original reads it; empty: this program's own for the device, joystickCalibrationFor; another size: no joystick,
    // as the original).
    std::string_view joystick;                    // --joystick: name=value@step,...; empty: none
    std::string_view joystickCalibrationPath;     // the calibration's file, for messages
    std::span<const uint8_t> joystickCalibration; // its bytes
    JoystickUse joystickUse = JoystickUse::Game;
    JoystickDevice windowJoystick;         // a device the window reads; not present: none
    JoystickReading windowJoystickStart;   // its readings when the flight starts
    MirrorsUse mirrors = MirrorsUse::Game; // the rear-view mirrors (World::mirrors)
    bool sideColours = false;              // the sides' markings in colours (World::sideColours)
    bool watchIncoming = false;            // World::watchIncoming
    std::string_view clockPath;            // --clock-from's file, for messages
    std::span<const uint8_t> clock; // its bytes: each step's frame at its time.ms; empty: a picture after each step
    int64_t irregularPictures = -1; // --irregular-pictures: the seed of the pictures put between; -1: none
    int64_t steps = -1;             // --steps; -1: a track's own, the controls' trace's, else no limit
    uint32_t seed = 0;              // --seed
    int32_t split = -1;             // --split; -1: 0, or the clock's with --clock-from
    // --rates: the simulation's rates (sim.md "The rates"); the original's by default. Another is a deliberate
    // deviation, recorded in the trace's head (`rates`); the per-step quantities are not scaled to it yet.
    SimRates rates{};
    // --corrections: the original's bugs fixed in a mission flown (corrections.md); none by default. A track
    // played has its own.
    data::Corrections corrections{};
    std::string_view writer;          // the trace's writer, "<program> <version>"
    data::TraceSink* trace = nullptr; // the trace written into it; null: none
    // A flight in a window with a trace: its head written here at the end, its scripted controls the script's and the
    // keys the window gave (FlightRun::windowKey) at the steps they were read before; the steps and the end into
    // `trace`. Null: the head into `trace` at the start, the window's keys not kept.
    data::TraceSink* traceHead = nullptr;
    // The flight's debriefing written into it at the end (.claude/docs/debriefing.md); null: none kept.
    data::TraceSink* debriefing = nullptr;
    // With `debriefing`: what this program's own debriefing screen needs beside the file (debriefing.md "Beside the
    // file"); null: not kept.
    data::FlightNotes* notes = nullptr;
    // The flight written into it as a track as the original's recorder writes one (a mission flown, not a track
    // played; mission.md "Writing a track"): the head as the mission is loaded, each record as its step ends. Null:
    // not recorded.
    data::TraceSink* track = nullptr;
    // A network game (.claude/docs/network.md): the session, told of the world and of each frame of the window; null:
    // the flight is alone. `joined`: what the host sent, flown in place of `file` (then empty); null: the host's
    // flight.
    NetworkGame* network = nullptr;
    const JoinedMission* joined = nullptr;
    std::string_view callsign;           // the player's; empty: the game's su27.ini says
    bool time = false;                   // every step timed (FlightHost::ticks), the slowest logged
    PictureListener* pictures = nullptr; // told of each picture; none: the pictures' simulation part only
    bool drawnPrediction = true;         // World::drawnPrediction
};

// How a run went.
struct FlightOutcome
{
    int exitCode = 1;        // 0 run; 1 a file or the game's data that cannot be had or loaded, or no memory
    uint32_t steps = 0;      // the steps run
    uint32_t traceSteps = 0; // the steps in the trace
    // With FlightSetup::time: the slowest step (its number and ticks) and all of them, in the host's ticks.
    uint32_t slowestStep = 0;
    uint64_t slowestTicks = 0;
    uint64_t allTicks = 0;
};

// A flight run frame by frame: opened, its frames run (headless one after each step, or by the caller with the wall
// clock: reborn's window), then finished. The setup, the files and the host must live while it runs.
class FlightRun
{
public:
    FlightRun(GameFiles& files, const FlightSetup& setup, FlightHost& host);
    ~FlightRun();
    FlightRun(const FlightRun&) = delete;
    FlightRun& operator=(const FlightRun&) = delete;

    // The game's data, the flight's file and the scripts read, the world loaded with its ground, the trace's head, the
    // flight's first picture, the script's keys of the first step: false when the flight cannot run (the reason logged;
    // finish gives exit code 1).
    bool open();
    // The world (after open).
    World& world();

    // A frame as runFlight runs it: a picture after each step (its time the next step's first ms), or each step's frame
    // at the time the clock's trace gives, with the irregular pictures put between. False when the flight is over.
    bool headlessFrame();

    // A key of the window (the key queue's code, sim.md "The window's keys") before the next frame: into the key queue,
    // read at the top of the frame's loop before the next step; with FlightSetup::traceHead kept for the trace's
    // scripted controls at that step.
    void windowKey(uint8_t code);
    // The window's joystick's readings before the next frame (with FlightSetup::windowJoystick, when it reads the
    // controls): the readings the next steps see from now on (from the second step: the first sees those of the
    // start); with FlightSetup::traceHead each change kept as the trace's `joy.*` controls at the step it is read in.
    void windowJoystick(const JoystickReading& reading);
    // Whether the flight's joystick reads the controls (after open).
    bool joystickReads() const;
    // A frame of the window (sim.md "A flight in a window"): its start (an empty world's jump), the advance its pacing
    // gives at the wall clock's ms (FrameClock::pace), the steps the time reaches (each recorded, the script's keys of
    // the next after it), the picture and its end. False when the flight is over: the game ended it (the quit, a
    // track's end), the step limit, or the trace failed. The caller ends the picture's pacing (FrameClock::present).
    bool windowFrame(uint32_t nowMs);

    // The steps run so far.
    uint32_t stepsDone() const;

    // The flight's end: at its step limit the keys of the next step read in a frame without a step (a quit among them
    // ends the flight as the game does); the log, the trace's end (and its head, with FlightSetup::traceHead).
    FlightOutcome finish();

    struct Parts;

private:
    FlightHost& host_;
    Parts* parts_ = nullptr;
};

// The flight of the setup with the game's files, headless: FlightRun's open, its headless frames and its finish. Logs
// as reborn --headless does (.claude/docs/app.md "A flight without a window"); the trace is finished in the sink, which
// the program then closes or writes.
FlightOutcome runFlight(GameFiles& files, const FlightSetup& setup, FlightHost& host);

// The command line of a headless flight (reborn-headless and the Symbian program; reborn's own takes the same):
//   --game <folder> (--play <track> | --mission <file>) [--headless] [--trace <file>] [--steps <n>] [--seed <n>]
//   [--split <n>] [--controls-from <trace> | --keys <script>] [--clock-from <trace>] [--irregular-pictures <seed>]
//   [--time] [--pictures <folder> --picture-steps <manifest> [--small-pictures]] [--view <view>]
//   [--rates <player>+<world>] [--corrections <which>] [--debriefing <file>] [--record <track>]
//   [--joystick <script> [--joystick-calibration <file>]]
// The pictures and the view are the program's (render/classic's FlightPictures; the view's key at step 0:
// startViewKeys).
struct FlightArguments
{
    std::string_view game;
    std::string_view play;
    std::string_view mission;
    std::string_view trace;
    std::string_view controlsFrom;
    std::string_view keys;
    std::string_view clockFrom;
    std::string_view pictures;             // --pictures <folder>: the pictures at the manifest's steps written there
    std::string_view pictureSteps;         // --picture-steps <manifest>
    bool smallPictures = false;            // --small-pictures: classic flat's pictures at 480 x 360
    std::string_view debriefing;           // --debriefing <file>
    std::string_view record;               // --record <track>: the mission flown written as a track
    std::string_view joystick;             // --joystick <script>
    std::string_view joystickCalibration;  // --joystick-calibration <file>
    std::string_view viewKeys;             // --view <view>: its key at step 0 (startViewKeys), empty: none
    MirrorsUse mirrors = MirrorsUse::Game; // --mirrors off|game|on
    int32_t objectDetail = data::kGameObjectDetail; // --object-detail 0..3|game
    int64_t irregularPictures = -1;
    int64_t steps = -1;
    uint32_t seed = 0;
    int32_t split = -1;
    bool time = false;
    SimRates rates{};                // --rates 128+16 (the original's), 128+128 or 256+256 (FlightSetup::rates)
    data::Corrections corrections{}; // --corrections none|all|<names> (FlightSetup::corrections)
};

// --rates' value: the player's and the world's steps a second, 128+16 (the original's), 128+128 or 256+256; false for
// any other.
bool readRates(std::string_view text, SimRates& rates);

// A command line that cannot be run: the reason, and the word it is about (may be empty).
struct FlightArgumentsError
{
    std::string_view reason;
    std::string_view word;

    explicit operator bool() const
    {
        return !reason.empty();
    }
};

// The words after the program's name.
FlightArgumentsError parseFlightArguments(std::span<const std::string_view> words, FlightArguments& arguments);

// The key script of a view chosen at a flight's first step by its word (--view <view>): outside F2, tower F3, ground
// F4, chase F6, ship F8 ("F2@0"); empty for another word.
std::string_view startViewKeys(std::string_view view);

// The usage of that command line after the program's name, lines ending with '\n'.
std::string_view flightArgumentsUsage();

} // namespace reborn::sim
