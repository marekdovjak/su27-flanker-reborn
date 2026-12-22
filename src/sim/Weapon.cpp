#include "sim/Weapon.h"

#include "sim/World.h"

namespace reborn::sim
{

const data::WeaponType& Weapon::type(const World& world) const
{
    return world.game.weapons.types[weaponType];
}

void Weapon::goOff(World& world, SimObject* hit)
{
    weaponGoesOff(world, *this, pose.position, type(world).warhead, hit);
}

void weaponGoesOff(World& world, SimObject& source, core::fixed::Vector3i& at, const data::Warhead& warhead,
                   SimObject* hit)
{
    ++world.wentOff.count;
    world.wentOff.source = &source;
    world.wentOff.at = at;
    world.wentOff.warhead = warhead;
    world.wentOff.hit = hit;
}

} // namespace reborn::sim
