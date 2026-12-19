// The air the player's aircraft flies in: the Mach number and the density at a height, the wind and the turbulence
// (.claude/docs/flight-model.md "The atmosphere"). From the mission's weather record, or FSIM.LBB's atmosphere
// without one.
#pragma once

#include "core/FixedMath.h"
#include "data/Mission.h"

namespace reborn::sim
{

struct AirData
{
    int16_t mach = 0;    // 0x1000 = Mach 1
    int32_t density = 0; // 0x1000 = the sea level's of the standard air
};

struct Wind
{
    int32_t turbulence = 0;
    core::fixed::Vector3s wind{}; // in units per 1/16 s
};

// The Mach number of `speed` (units per 1/16 s) and the air's density at `altitude` (metres, 1..23,000).
AirData airAt(const data::WeatherRecord& atmosphere, int32_t altitude, int32_t speed);

// The turbulence of the height band and the wind at the height `height` (world units).
Wind windAt(const data::WeatherRecord& atmosphere, int32_t height);

} // namespace reborn::sim
