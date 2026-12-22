// What a seeker sees (.claude/docs/weapons.md "Missiles"): how far an object is seen by its heat, and the object a
// seeker takes near the one it follows (a decoy near its target). The fire control's track and EOS use them; the
// missiles' guidance does the same.
#pragma once

#include "core/Pose.h"
#include "core/Types.h"

namespace reborn::sim
{

class World;
class SimObject;

// How far `target` is seen by its heat along `direction` (to it, 1.14): 30 km from behind, 0 head-on.
int32_t infraredRange(const SimObject& target, const core::fixed::Vector3s& direction);

// The moving object with one of the kind flags `seen` (DecoyFlag), no weapon, nearest to the seeker within its cone (the
// cosine `cone` of its angle off `direction`) and within 0x5780 of `distance`, no farther than `current`'s distance +
// 0x5780; the last of equally near ones. `current` when none fits: the pick itself never loses a target.
SimObject* seekerPick(const World& world, uint32_t seen, int16_t cone, int32_t distance, const SimObject& seeker,
                      SimObject* current, const core::fixed::Vector3s& direction);

} // namespace reborn::sim
