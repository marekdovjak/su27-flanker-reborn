// What the sound reads of a flight and where it plays (.claude/docs/audio.md "The sound of a flight"): the flight's
// state after a simulation frame (the engines' rpm, the warnings, whether the player flies and the clock runs) and
// the steps' requests, read from the simulation and never written back; the output a style puts its samples into (the
// platform's sound stream in the program, a recording in the tests); the sound's switches and the sound key's cycle,
// the same in both styles.
#pragma once

#include "core/Types.h"
#include "sim/SoundRequests.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace reborn::sim
{
class World;
}

namespace reborn::audio
{

// The flight as the sound sees it after a simulation frame.
struct FlightState
{
    std::array<int32_t, 2> rpm{}; // the engines' rpm (0x1000: military power)
    uint16_t warnings = 0;        // the warnings' bits (sim's Warnings)
    bool playerPlaced = false;    // the player's aircraft is in the flight
    bool running = false;         // the clock runs (S stops it: the sound is silent)
    bool playerOut = false;       // the player ejected or destroyed: the sound goes off
};

FlightState readFlight(const sim::World& world);

// The steps' requests not read yet, read in their order.
class RequestReader
{
public:
    // From the latest written on (a flight's start: none of before).
    void start(const sim::SoundRequests& requests)
    {
        next_ = requests.written();
    }

    // The next request not read; false when none. Those the reader fell behind on (more than the requests keep) are
    // lost and counted.
    bool next(const sim::SoundRequests& requests, sim::SoundRequest& request);

    uint32_t lost() const
    {
        return lost_;
    }

private:
    uint32_t next_ = 0;
    uint32_t lost_ = 0;
};

// The samples' formats an output takes: one channel.
enum class SampleFormat : uint8_t
{
    Unsigned8, // the original's: 0x80 silence
    Float32,   // -1 to 1
};

// Where a style puts its samples: a stream played in its order.
class SoundOutput
{
public:
    virtual ~SoundOutput() = default;
    // The samples a second the device plays at (the modern style's rate); 0 unknown.
    virtual uint32_t deviceRate() const = 0;
    // The stream's format and rate; false when it cannot be had (logged by the output).
    virtual bool start(SampleFormat format, uint32_t rate) = 0;
    // Samples added at the end.
    virtual void put(std::span<const uint8_t> bytes) = 0;
    // The bytes put and not played yet.
    virtual uint32_t queuedBytes() const = 0;
    // What was put and not played dropped (the original's device closed).
    virtual void clear() = 0;

    // How often the device ran out of samples since the start; 0 where it cannot (a file).
    virtual uint32_t gaps() const
    {
        return 0;
    }

    // A clock in ms that only goes on, for the gaps' reason; still where there are none.
    virtual uint32_t now() const
    {
        return 0;
    }
};

// The sound's switches (the original's flags): the output had at the start; the sound on; the engine's sound on.
struct SoundSwitches
{
    bool available = false;
    bool on = false;
    bool engine = false;

    // The flight's start (the player's aircraft placed): on with the engine, when the output is had.
    void startFlight()
    {
        if (available)
        {
            on = true;
            engine = true;
        }
    }

    // What the sound key does to the output.
    enum class Output : uint8_t
    {
        Keep,  // the output is not had: nothing
        Open,  // opened (or kept open)
        Close, // closed
    };

    // The sound key (Ctrl+S), when the output is had: off -> on with the engine (when its sound is there) -> on
    // without it -> off. Each step on opens the output again (no change when open), the step off closes it.
    Output toggle(bool engineSound)
    {
        if (!available)
        {
            return Output::Keep;
        }

        if (!on && !engine)
        {
            on = true;
            engine = engineSound;

            return Output::Open;
        }

        if (engine)
        {
            engine = false;
            return Output::Open;
        }

        on = false;

        return Output::Close;
    }
};

} // namespace reborn::audio
