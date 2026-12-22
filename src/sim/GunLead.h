// The gun's lead (.claude/docs/weapons.md "Shells and rockets"): where to point a gun so that its shell meets a moving
// target, and the time of flight. The player's gun outside ЗЕМЛЯ uses it; the AI's and the units' guns do the same.
#pragma once

#include "core/Pose.h"
#include "core/Types.h"

namespace reborn::sim
{

class SimObject;

// The direction (1.14) from the gun at `gun` for a shell of `muzzleSpeed` fired by `shooter` at `target`: along the
// line of sight, less the target's motion across it seen from the shooter (an aircraft's turn with it), up by the
// shell's fall. The result: the time of flight in 1/16 s.
int16_t gunLead(core::fixed::Vector3s& direction, const core::fixed::Vector3i& gun, int16_t muzzleSpeed,
                const SimObject& target, const SimObject& shooter);

} // namespace reborn::sim
