// The look at the terrain ahead of a flying object (.claude/docs/sim.md): the AI aircraft that follow the terrain and
// the guided bodies that cruise over it (sim/GuidedBody.h) use it.
#pragma once

#include "core/Types.h"

namespace reborn::sim
{

class World;
class SimObject;

// The terrain ahead of `object` (along its nose's next 32 units): the steps until it climbs (0: now, 0x50: near it),
// and the height it wants.
int32_t terrainAhead(World& world, const SimObject& object, int32_t steepest, int32_t& height, int32_t floor,
                     int32_t ground);

} // namespace reborn::sim
