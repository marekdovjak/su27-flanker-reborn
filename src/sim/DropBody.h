// A falling body let go from a station: the original's bombs (.claude/docs/weapons.md "Bombs"). No free fall but a
// curve in closed form: level it slows down until it stops, down it goes toward its fastest fall; under a parachute
// slower, one kind then driven down by a rocket.
#pragma once

#include "sim/Weapon.h"

namespace reborn::sim
{

class DropBody final : public Weapon
{
public:
    enum State : int16_t
    {
        kFalling = 0,
        kParachute = 1,
        kRocket = 2, // below its burst height, along its nose
    };

    // From `offset` in the shooter's axes (its station's place) with the shooter's axes and velocity: over `target` the
    // level motion is braked to end there, without one the shooter's up axis pushes it off.
    void make(const World& world, const SimObject& shooter, const core::fixed::Vector3s& offset, uint8_t slot,
              const SimObject* target);

    // The step: the collision check at its countdown (a hit: it goes off, on none whatever it met), above its burst
    // height the curve, at it the rocket's drive or its end.
    StepResult step(World& world) override;

    // Another computer's, its type, its velocity and its direction read: what its type and they give.
    void stateRead(const World& world);

    const DropBody* dropBody() const override
    {
        return this;
    }

    int16_t state = kFalling;
    core::fixed::Vector3s direction{}; // level
    int32_t fallFine = 0;              // its velocity's y << 14
    int32_t fastestFall = 0;           // the velocity's y it goes toward
    int32_t noseTurn = 0;              // how far its nose turns to its velocity in a step
    int32_t deceleration = 0;          // of the level speed, << 14 a step
    int32_t levelSpeed = 0;            // at the release
    int32_t age = 0;
    int32_t levelSteps = 0; // the steps until its level motion ends
    int32_t releaseX = 0;
    int32_t releaseZ = 0;

private:
    // The deceleration that brings the level motion to rest over `target`.
    int32_t decelerationTo(const World& world, const SimObject& target);
    void follow();
    void drive();
};

} // namespace reborn::sim
