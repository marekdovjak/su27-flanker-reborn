// Where a bomb let go would fall (.claude/docs/weapons.md "Bombs"): the fall's time and the point it reaches the
// height 0 at, by the bomb's kind (its drag and its fastest fall), in closed form. The fire control's bomb aims, the
// attacking AI and a bomb's own making use it.
#pragma once

#include "core/Pose.h"
#include "core/Types.h"

namespace reborn::sim
{

// The kinds of bombs that fall their own way.
enum BombKind : uint32_t
{
    kBombParachute = 0x221, // under a parachute
    kBombGuided = 0x222,    // the KAB: steered, so its fall has two ends
    kBombRocket = 0x224,    // under a parachute, then driven down by a rocket (the BetAB)
};

struct BombFall
{
    core::fixed::Vector3i impact{}; // with its least drag; the guided bomb's farthest point
    // The guided bomb's nearest point (with its most drag). The original leaves it unset for the other kinds.
    core::fixed::Vector3i nearest{};
    int32_t time = 0; // 1/16 s, of the point computed last
};

// The fall of a bomb of `kind` from `position` with `velocity` (units per 1/16 s).
BombFall bombFall(uint32_t kind, const core::fixed::Vector3i& position, const core::fixed::Vector3s& velocity);

} // namespace reborn::sim
