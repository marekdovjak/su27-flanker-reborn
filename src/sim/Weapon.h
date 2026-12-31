// What the weapons in the air have in common (.claude/docs/weapons.md): the weapon type, who fired it, the collision
// check, and the one place where they go off. The shells and rockets are sim/Shell.h, the bombs sim/DropBody.h,
// the missiles sim/GuidedBody.h; the flight's slots for them all sim/WeaponStore.h.
#pragma once

#include "core/Pose.h"
#include "data/WeaponTables.h"
#include "sim/Collision.h"
#include "sim/MovingObject.h"

namespace reborn::sim
{

class World;
class Shell;
class DropBody;
class GuidedBody;

class Weapon : public MovingObject
{
public:
    const Weapon* weapon() const override
    {
        return this;
    }

    // The weapon it is, else null.
    virtual const Shell* shell() const
    {
        return nullptr;
    }

    virtual const DropBody* dropBody() const
    {
        return nullptr;
    }

    virtual const GuidedBody* guidedBody() const
    {
        return nullptr;
    }

    // Its type whole.
    const data::WeaponType& type(const World& world) const;

    uint8_t weaponType = 0; // its slot in the weapon types
    uint16_t shooterId = 0; // the object that fired it
    Collision collision;

protected:
    ~Weapon() = default;

    // It goes off where it is, on the object it hit (null: none).
    void goOff(World& world, SimObject* hit);
};

// The last weapon that went off, and how many have: where, with which warhead, on which object (null: none). For the
// tests: the simulation never reads it.
struct WentOff
{
    uint32_t count = 0;
    const SimObject* source = nullptr;
    core::fixed::Vector3i at{};
    data::Warhead warhead{};
    const SimObject* hit = nullptr;
};

// A weapon goes off: `source` with `warhead` at `at` (its own position or its target's), on the object `hit` (null:
// none): noted in World::wentOff, then the explosion and its damage (sim/Hits.h).
void weaponGoesOff(World& world, SimObject& source, core::fixed::Vector3i& at, const data::Warhead& warhead,
                   SimObject* hit);

} // namespace reborn::sim
