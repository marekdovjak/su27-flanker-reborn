// The simulation's rates in one place (.claude/docs/sim.md "The rates"): the world's step a second (the objects, the AI,
// the older modes' move, the player's 1/16 s step) and the player's live flight-model sub-steps in each (FM15's 128 Hz
// move). The defaults are the original's and every reference flight runs on them; another value is a back door for a
// later option (decisions.md 2026-12-19), not used yet: the quantities that assume 1/16 s are listed in sim.md.
#pragma once

#include "core/Types.h"

namespace reborn::sim
{

struct SimRates
{
    uint16_t stepsPerSecond = 16;    // the world's steps a second (the clock counts them)
    uint8_t flightModelSubSteps = 8; // the player's flight-model steps in each (FM15), split around the objects' step

    // The sub-steps a second (128): the clock's 1/128 s units.
    uint32_t subStepsPerSecond() const
    {
        return uint32_t{stepsPerSecond} * flightModelSubSteps;
    }
};

} // namespace reborn::sim
