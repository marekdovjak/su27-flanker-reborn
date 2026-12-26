// A moving object that is no aircraft (.claude/docs/sim.md "Objects"): what the effects (sim/Effect.h) and the weapons
// (sim/Weapon.h) are made from, and the way both move, by their velocity alone.
#pragma once

#include "sim/SimObject.h"

namespace reborn::sim
{

class World;

class MovingObject : public SimObject
{
public:
    // Its velocity on its position once a step (below FM15), or on its fine position each 128 Hz step, the position
    // from it (FM15).
    void oldStep(World& world) override;
    void flightModelStep(World& world) override;

    // An empty one of kind 0, to read another computer's state into (a network game).
    void begin(const World& world)
    {
        constructMoving(world, 0);
    }

    uint32_t created = 0; // the clock it was made at

protected:
    ~MovingObject() = default;

    // The object of `objectKind` as the original's construction of a moving object makes one: the kind's flags (bits
    // 11..15 left out) with kObjectMovingParts, the kind's health, side 0, still at the origin, the clock taken.
    void constructMoving(const World& world, uint32_t objectKind);
    // Where its making puts it: the fine pose and the drawn pose from the pose.
    void placed();
};

} // namespace reborn::sim
