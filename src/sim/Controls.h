// The player's controls as the flight model reads them: the pilot's (sim/Input.h) with the autopilot's trims added,
// clamped (.claude/docs/flight-model.md "The controls and the autopilot").
#pragma once

#include "core/FixedMath.h"
#include "core/Types.h"

namespace reborn::sim
{

class PlayerAircraft;
struct PlayerInput;

struct Controls
{
    int16_t pitch = 0; // -0x1000..0x800
    int16_t roll = 0;  // -0x1000..0x1000
    int16_t rudder = 0;
    int16_t throttle = 0; // 0..0x1000 (0xDE8 with an engine failed)

    // The autopilot's functions run, then the controls: as given plus the autopilot's trims, clamped; the given pitch
    // itself held at most 0x800.
    void update(PlayerAircraft& player, PlayerInput& input, const core::fixed::TrigTables& trig, bool whole = false);
};

} // namespace reborn::sim
