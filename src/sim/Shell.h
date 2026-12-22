// A shell or a rocket (.claude/docs/weapons.md "Shells and rockets"): fired along the shooter's nose from a station, or
// along an aim, it falls under gravity until it hits or its time is over.
#pragma once

#include "sim/Weapon.h"

namespace reborn::sim
{

class Shell final : public Weapon
{
public:
    // The fine velocity's y less this each step (9.81 m/s^2 in velocity << 14).
    static constexpr int32_t kGravity = 0x4E7A;

    // From `offset` in the shooter's axes (its station's place), with the shooter's axes and its velocity and the
    // type's muzzle speed along its nose. Its side stays 0 (the original's). The player's looks at the ground's relief
    // too.
    void make(const World& world, const SimObject& shooter, const core::fixed::Vector3s& offset, uint8_t slot);
    // From `position` along `axis` at the type's muzzle speed for `steps` (a ground unit's, an AI aircraft's gun);
    // `shooter` may be null.
    void makeAimed(const World& world, const core::fixed::Vector3s& axis, const core::fixed::Vector3i& position,
                   uint8_t slot, const SimObject* shooter, int32_t steps);

    // The step: the velocity from the fine one before this step's gravity, the collision check at its countdown (a hit:
    // it goes off, on the moving object it met or on none), its time (over: it goes off where it is); then finished.
    StepResult step(World& world) override;

    const Shell* shell() const override
    {
        return this;
    }

    int32_t lifetime = 0;                 // the steps left
    core::fixed::Vector3i velocityFine{}; // its velocity << 14

private:
    // The speed (its length) and the fine velocity from the velocity.
    void launched();
};

} // namespace reborn::sim
