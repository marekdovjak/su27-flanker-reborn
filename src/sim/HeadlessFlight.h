// A flight run without a window, the same in every program that runs one (reborn --headless, reborn-headless, the
// Symbian program): the game's data loaded, the flight's file read and loaded into a world, its steps run as fast as
// they go, its state trace written (.claude/docs/sim.md "A flight run headless"). The program gives the files' bytes,
// the memory, the log and the trace's output (FlightHost); nothing here reads a file or allocates by itself.
#pragma once

#include "data/Trace.h"
#include "sim/GameData.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace reborn::sim
{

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
struct FlightSetup
{
    bool play = false;                 // --play: a track played (or a file without step records flown without keys)
    std::string_view path;             // the flight's file as found, for messages
    std::span<const uint8_t> file;     // its bytes
    std::string_view controlsPath;     // --controls-from's file, for messages
    std::span<const uint8_t> controls; // its bytes; empty: no scripted controls
    std::string_view keys;             // --keys: a key script (Name@step[+held],...); empty: none
    std::string_view clockPath;        // --clock-from's file, for messages
    std::span<const uint8_t> clock;    // its bytes: each step's frame at its time.ms; empty: a picture after each step
    int64_t irregularPictures = -1;    // --irregular-pictures: the seed of the pictures put between; -1: none
    int64_t steps = -1;                // --steps; -1: a track's own
    uint32_t seed = 0;                 // --seed
    int32_t split = -1;                // --split; -1: 0
    std::string_view writer;           // the trace's writer, "<program> <version>"
    data::TraceSink* trace = nullptr;  // the trace written into it; null: none
    bool time = false;                 // every step timed (FlightHost::ticks), the slowest logged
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

// The flight of the setup with the game's files. Logs as reborn --headless does (.claude/docs/app.md "A flight
// without a window"); the trace is finished in the sink, which the program then closes or writes.
FlightOutcome runFlight(GameFiles& files, const FlightSetup& setup, FlightHost& host);

// The command line of a headless flight (reborn-headless and the Symbian program; reborn's own takes the same):
//   --game <folder> (--play <track> | --mission <file>) [--headless] [--trace <file>] [--steps <n>] [--seed <n>]
//   [--split <n>] [--controls-from <trace> | --keys <script>] [--clock-from <trace>] [--irregular-pictures <seed>]
//   [--time]
struct FlightArguments
{
    std::string_view game;
    std::string_view play;
    std::string_view mission;
    std::string_view trace;
    std::string_view controlsFrom;
    std::string_view keys;
    std::string_view clockFrom;
    int64_t irregularPictures = -1;
    int64_t steps = -1;
    uint32_t seed = 0;
    int32_t split = -1;
    bool time = false;
};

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

// The usage of that command line after the program's name, lines ending with '\n'.
std::string_view flightArgumentsUsage();

} // namespace reborn::sim
