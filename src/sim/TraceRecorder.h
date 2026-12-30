// The simulation's state trace (.claude/docs/trace.md): the head of a run, then after every step the step's fields and
// the object list, by name, through data's TraceWriter. Writes the fields the simulation computes so far; a field the
// reference has and this trace not is noted by trace-diff, not compared.
#pragma once

#include "data/Trace.h"
#include "sim/World.h"

#include <span>
#include <string_view>

namespace reborn::sim
{

// The run as the head names it.
struct TraceRunInfo
{
    std::string_view writer;     // "reborn <version>"
    std::string_view flight;     // "track" or "mission"
    std::string_view flightFile; // the file's own name
    std::string_view sha256;     // its 64 hex digits
    std::string_view mode;       // "FM10" .. "FM15"
    std::string_view split;      // "none", "forced N" or "clock"
    std::string_view seed;       // the stamp, in decimal
    std::string_view rates;      // "player <n>, world <n>" when not the original's (sim.md "The rates"); empty: none
    // The original's mistakes put right, by name (corrections.md); empty: none.
    std::string_view corrections;
    // The joystick that read the controls (trace.md "HEAD": `joystick`, `joystick.calibration`); empty: none.
    std::string_view joystick;
    std::string_view joystickCalibration;
    std::span<const data::TraceControl> controls; // the scripted controls (a mission flown by a script)
    bool timeField = false; // the step field time.ms: the time the clock gave the step's frame (the split `clock`)
};

class TraceRecorder
{
public:
    explicit TraceRecorder(data::TraceSink& sink) : writer_(sink) {}

    data::TraceWriteError begin(const TraceRunInfo& info);
    // The state after step `step` (0 the first).
    data::TraceWriteError record(const World& world, uint32_t step);
    data::TraceWriteError finish(data::TraceEnd end, std::string_view reason = {});

    uint32_t stepCount() const
    {
        return writer_.stepCount();
    }

private:
    data::TraceWriter writer_;
    bool timeField_ = false;
};

} // namespace reborn::sim
