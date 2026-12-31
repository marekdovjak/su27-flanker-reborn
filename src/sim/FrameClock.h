// The flight's time as the original keeps it beside the simulation: the milliseconds each picture moves it by, the
// world's steps and the flight-model sub-steps' part they reach, and the pictures' pacing that makes each picture's
// advance (the period by levels, a late picture's lateness, the speed, the pause, fast time). The simulation's steps
// never read it: a picture's advance is the clock's input (.claude/docs/sim.md "The time loop", architecture.md
// "Time").
#pragma once

#include "core/Types.h"
#include "data/SimTables.h"
#include "sim/Rates.h"

#include <array>

namespace reborn::sim
{

class FrameClock
{
public:
    static constexpr int32_t kResumeLevel = 5;
    static constexpr int32_t kAccelerateBelowLevel = 15;
    static constexpr uint16_t kAccelerateBelowSpeed = 0x80;
    static constexpr int32_t kMaxLateness = 1000;   // ms a late picture adds at most
    static constexpr int64_t kMaxPredictAhead = 20; // ms

    void setRates(const SimRates& simRates)
    {
        rates = simRates;
    }

    // The levels and fast time's first advance from FSIM.LBB (data::SimTables).
    void setTables(const std::array<data::FrameLevel, data::kFrameLevels>& levels, uint32_t fastTimeStepMs);

    // The time set to a step's start (the mission head's clock, an empty world's jump): the original's milliseconds and
    // back through whole 1/8 s, so an even step and part 0 (its slip, harmless: the next advance computes them anew);
    // no lateness, the next picture due a period after the next pacing's moment. Returns the step.
    uint32_t set(uint32_t stepCount);
    // The time set to a moment (a network game's shared time): its step and its sub-steps' part, no lateness, the next
    // picture due a period after the next pacing's moment.
    void setMs(int64_t ms);

    // The time on by a picture's advance (ms): the step it reaches and its sub-steps' part; with `predict` (the files
    // below FM15) the part 0 and the drawn poses predicted ahead by the ms past the step's start, at most 20.
    void advance(int64_t advanceMs);

    // The ms at a step's start, rounded down (the prediction's measure), and the first whole ms in the step (a time
    // that reaches it with part 0).
    int64_t stepStartMs(uint32_t step) const;
    int64_t firstMsOfStep(uint32_t step) const;

    // The pictures' pacing (the wall clock in ms, any origin, wrapping at 32 bits). `pace` at a picture's start gives
    // the picture's advance: the level's period times the speed plus the last picture's lateness (at most a second,
    // none while stopped); in fast time its own advance, kept near a second of the wall clock. `present` at its end
    // gives the ms to wait until it is due: 0 when late (a level slower, the lateness kept for the next advance); with
    // more than `spare` ms left more than `times` pictures in a row, a level faster.
    int64_t pace(uint32_t nowMs);
    // The frame about to be paced, due at nextDueMs: the wall clock's ms past that moment its time will stand for.
    // The pacing adds the lateness of the picture before to the frame's advance, so its time is that much later than
    // its due moment (in the wall clock's ms: less by the speed when the time runs faster). Whoever keeps "the frame's
    // moment" for the pictures between the frames (the smooth motion) adds this to the due moment.
    int32_t advanceLatenessMs() const;
    uint32_t present(uint32_t nowMs);
    // The window's pacing by the steps (app.md "A flight in the window"; never headless, never the steps'): after
    // `present`, the next picture's due moment moved so that its time is the first ms of the step nearest to where
    // the period takes it, when that is within half a period (as many pictures as the original's pacing, each step's
    // state then known at its moment). The move is added to that picture's advance. Only at the normal speed, not in
    // fast time, not paused; the steps the pictures run are the same.
    void alignNextToStep();

    // The level 0..17 (kept in fast time).
    void setLevel(int32_t newLevel);
    // The flight running at the normal speed from level 5, no lateness (its start, a dialog closed).
    void resume();
    // Ctrl+A: the speed up by itself, by at most 4, unless the pictures are slow (level 15 and up).
    void accelerate();
    // S: stopped, or the normal speed again (from any speed).
    void togglePause();
    // The window left and back: stopped with the speed kept, then the speed back; no picture runs meanwhile.
    void pause();
    void resumeAfterPause();

    SimRates rates;

    // The time.
    int64_t timeMs = 0;         // since the flight's day began
    uint32_t steps = 0;         // the world's steps the time reaches
    int32_t part = 0;           // the sub-steps past them (0 with `predict`)
    int32_t predictAheadMs = 0; // the drawn poses ahead of the simulation (the files below FM15)
    bool predict = false;       // the files below FM15

    // The pacing.
    uint16_t speed = 0; // 0 stopped, 1 the normal speed, more: accelerated
    int32_t level = kResumeLevel;
    int32_t lateness = 0;    // ms the last picture was late
    uint32_t nextDueMs = 0;  // the wall clock when the next picture is due (0: not known yet)
    bool dueFromNow = false; // set: the next pacing makes the next picture due a period from its moment
    int32_t quietPictures = 0;
    bool fastTime = false; // the clock view's fast time
    uint32_t fastTimeStepMs = 0;
    bool paused = false;
    uint16_t speedBeforePause = 0;
    int32_t alignMs = 0; // alignNextToStep's move, added to the next picture's advance

private:
    int32_t period() const;

    std::array<data::FrameLevel, data::kFrameLevels> levels_{};
};

} // namespace reborn::sim
