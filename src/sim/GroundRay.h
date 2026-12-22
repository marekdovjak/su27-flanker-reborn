// Where a look or a shot reaches the ground, taken as the height 0 (.claude/docs/weapons.md "Shells and rockets"): a
// ray's point, and the time a shot falls under gravity. The fire control's ground radar, seekers and ground aims use
// them.
#pragma once

#include "core/Pose.h"
#include "core/Types.h"

namespace reborn::sim
{

// Only a direction whose y (1.14) is below this reaches the ground: about 32 km for each km of height.
inline constexpr int32_t kRayLevel = -0x358;

// The point the ray from `from` along `direction` (1.14) meets the height 0 at; false, and `point` left as it is, for
// a ray that is not steep enough.
bool rayToGround(core::fixed::Vector3i& point, const core::fixed::Vector3i& from,
                 const core::fixed::Vector3s& direction);

// The time (1/16 s, 16 bits) a shot at the height `height` with the vertical velocity `vy` (units per 1/16 s) needs to
// the height 0.
int16_t shotFallTime(int32_t height, int32_t vy);

// How far a shot falls below its straight path in `time`.
int32_t shotDrop(int32_t time);

} // namespace reborn::sim
