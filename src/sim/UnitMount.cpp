// The weapon mounts (.claude/docs/ai.md "A mount's fire").
#include "core/X86.h"
#include "sim/GroundObjects.h"
#include "sim/GunLead.h"
#include "sim/Sensors.h"
#include "sim/Trail.h"
#include "sim/UnitFire.h"
#include "sim/World.h"

namespace reborn::sim
{

using namespace core;
using namespace core::fixed;
using x86::add;
using x86::mul;
using x86::sar;
using x86::sub;

namespace
{
constexpr int32_t kFirstTry = 0x18; // the countdown of a mount given a target

// A launcher.
constexpr uint32_t kLaunchClock = 0xF; // it launches when these bits of the clock are 0
constexpr int16_t kLongRange = 0x753;  // from this range (>> 8) on the closing speed no longer counts
constexpr int32_t kShortFlight = 0x70; // a time of flight up to it counts as kLeastFlight
constexpr int32_t kLeastFlight = 0x50;
constexpr int32_t kDistanceAStep = 3000; // the distance's part in the time the target may take to get low
constexpr int32_t kLowAhead = 0x50;
constexpr uint32_t kStraightUp = 0x4; // the guidance word's bit of one that leaves upwards
constexpr int32_t kNextLaunch = 0x10; // the unit's next launch
constexpr uint8_t kLaunchTrailColour = 0xF;

// A gun.
constexpr int32_t kBurst = 16;    // the shells of a burst
constexpr int32_t kAfterLead = 3; // a shell's life past its time of flight

const data::UnitMountData& placeOf(const World& world, const UnitMount& mount)
{
    return world.game.groundUnits.mounts[mount.mount];
}

const data::MountTypeData& typeOf(const World& world, const UnitMount& mount)
{
    return world.game.groundUnits.mountTypes[placeOf(world, mount).mountType];
}

const data::WeaponType& weaponOf(const World& world, const UnitMount& mount)
{
    return world.game.weapons.types[typeOf(world, mount).weaponType];
}

int16_t low16(int32_t value)
{
    return static_cast<int16_t>(value);
}

int16_t part14(int16_t v, int32_t factor)
{
    return low16(sar(mul(int32_t{v}, factor), 14));
}

Vector3s scaled(const Vector3s& v, int32_t factor)
{
    return {part14(v.x, factor), part14(v.y, factor), part14(v.z, factor)};
}

Vector3s difference(const Vector3s& a, const Vector3s& b)
{
    return {low16(a.x - b.x), low16(a.y - b.y), low16(a.z - b.z)};
}

// The mount's place in the world: its offset turned (in 16 bits), then the unit's position.
Vector3i placeInWorld(const GroundObject& owner, const Vector3s& place)
{
    const Vector3s turned = toOuter(owner.pose.axes, place);

    return fixed::add(owner.pose.position, Vector3i{turned.x, turned.y, turned.z});
}

// The unit's nose, for a negative cone its tail, and the cone's size.
struct Cone
{
    Vector3s middle{};
    int16_t size = 0;
};

Cone coneOf(const GroundObject& owner, int16_t cosine)
{
    Cone cone{owner.pose.axes.axis[0], cosine};

    if (cosine < 0)
    {
        cone.size = low16(-cosine);
        cone.middle = {low16(-cone.middle.x), low16(-cone.middle.y), low16(-cone.middle.z)};
    }

    return cone;
}

// A direction's part across the unit points to the side the mount is kept off. (The direction turned as from the unit's
// axes to the world's, not back: the original's.)
bool offSide(const Vector3s& turned, int16_t side)
{
    return (side < 0 && turned.z < 0) || (side > 0 && turned.z > 0);
}
} // namespace

void UnitMount::giveTarget(SimObject* object)
{
    target.set(object);
    countdown = kFirstTry;
    wait = 0;
    burst = 0;
}

bool UnitMount::isGun(const World& world) const
{
    return (typeOf(world, *this).reach & data::kMountGun) != 0;
}

int32_t UnitMount::fire(World& world, GroundObject& owner, int32_t& launchDelay, SimObject* guide, SimObject*& shot)
{
    const SimObject* object = target.get();

    if (object == nullptr)
    {
        return 0; // (the original reads through it: another unit's step took the mount's target away)
    }

    Vector3s line{};

    distance = directionTo(line, object->pose.position, owner.pose.position);

    const Sight sight{dot14(object->velocity, line), dot14(line, object->pose.axes.axis[0])};

    countdown = sub(countdown, 1);

    return isGun(world) ? fireGun(world, owner, shot) : launch(world, owner, launchDelay, guide, sight, shot);
}

int32_t UnitMount::launch(World& world, GroundObject& owner, int32_t& launchDelay, SimObject* guide, const Sight& sight,
                          SimObject*& shot)
{
    if ((world.clock & kLaunchClock) != 0 || countdown >= 0 || launchDelay > 0)
    {
        return 0;
    }

    Vector3s direction{};
    SimObject& object = *target.get();

    if (aimLauncher(world, owner, direction) == 0 || (object.flags & kObjectTarget) == 0)
    {
        return 0;
    }

    const data::MountTypeData& type = typeOf(world, *this);
    const data::WeaponType& weapon = weaponOf(world, *this);

    // The launch zone, in distance >> 8 as 16 bits.
    const int32_t half = sub(int32_t{0x4000}, sar(sight.aspect, 1));
    const int16_t facing = low16(half < 0 ? x86::neg(half) : half);
    const int16_t range = weapon.range();
    const int16_t reach = range < kLongRange ? low16(range - low16(sar(mul(sight.closing, facing), 14)))
                                             : low16(sar(mul(int32_t{low16(range / 3)}, facing), 13) & ~1);
    const int16_t away = low16(sar(distance, 8));

    if (weapon.minRange() >= away || reach <= away)
    {
        return 0;
    }

    const int32_t flight =
        x86::idiv(x86::Dividend<int32_t>{distance}, sub(int32_t{weapon.meanSpeed()}, sight.closing)).quotient;

    countdown = flight;

    if (flight <= kShortFlight)
    {
        countdown = kLeastFlight;
    }
    else if (add(sar(sight.aspect, 6), distance / kDistanceAStep) > flight &&
             low16(low16(sar(object.pose.position.y, 6)) + kLowAhead) < flight)
    {
        countdown = 0;
        return 0;
    }

    if ((weapon.guidance & kStraightUp) != 0)
    {
        direction = {0, 0x4000, 0};
    }

    const Vector3s& place = placeOf(world, *this).place;
    const Vector3s muzzle = toInner(owner.pose.axes, scaled(direction, type.muzzle));
    const Vector3s offset{low16(muzzle.x + place.x), low16(muzzle.y + place.y), low16(muzzle.z + place.z)};

    countdown = add(add(int32_t{low16(weapon.meanSpeed() >> 5)}, owner.skillDelay), countdown);
    countdown = countdown < type.delay ? type.delay : countdown;

    // The round's bit of the 16: a round counted from 16 (or below 0, taken 5 bits) has none. (Not one expression:
    // MSVC's x86 build made the 16-bit xor of the 32-bit shift a 16-bit bit test, which counts the bit modulo 16.)
    if (const uint32_t bit = static_cast<uint32_t>(rounds) & 0x1F; bit < 16)
    {
        antenna.bits = static_cast<uint16_t>(antenna.bits ^ (1u << bit));
    }

    rounds = sub(rounds, 1);

    if (rounds < 1)
    {
        reloadLater(world, owner);
    }

    shot = nullptr;

    if (GuidedBody* body = world.newGuidedBody(); body != nullptr)
    {
        body->make(world, owner, offset, direction, object, type.weaponType, guide);
        world.objects.add(*body);
        shot = body;

        if (Trail* trail = world.newTrail(); trail != nullptr)
        {
            trail->make(world, body, kLaunchTrailColour, 0, 0, kTrailMissile | kTrailShort);
            world.objects.add(*trail);
        }
    }

    launchDelay = kNextLaunch;

    return countdown;
}

int32_t UnitMount::fireGun(World& world, GroundObject& owner, SimObject*& shot)
{
    if (countdown >= 0)
    {
        return 0;
    }

    Vector3s direction{};
    Vector3i muzzle{};
    const int32_t life = aimGun(world, owner, direction, muzzle);

    if (life == 0)
    {
        return 0;
    }

    const data::MountTypeData& type = typeOf(world, *this);
    const data::WeaponType& weapon = weaponOf(world, *this);

    countdown = weapon.fireInterval;

    if (sar(distance, 8) >= weapon.farRange())
    {
        burst = 0;
        return 0;
    }

    const Vector3s barrel = scaled(direction, type.muzzle);

    muzzle = fixed::add(muzzle, Vector3i{barrel.x, barrel.y, barrel.z});
    direction.y = low16(direction.y + (burst % 5) * 4 - 8);
    shot = nullptr;

    if (Shell* shell = world.newShell(); shell != nullptr)
    {
        shell->makeAimed(world, direction, muzzle, type.weaponType, &owner, life);
        world.objects.add(*shell);
        shot = shell;
    }

    antenna.bits = static_cast<uint16_t>(antenna.bits | Antenna::kGunFiring);
    burst = add(burst, 1);

    if (burst < kBurst)
    {
        return 0;
    }

    rounds = sub(rounds, burst);

    if (rounds < 1)
    {
        reloadLater(world, owner);
    }

    burst = 0;
    countdown = add(type.delay, owner.skillDelay);

    return countdown;
}

int32_t UnitMount::aimGun(const World& world, const GroundObject& owner, Vector3s& direction, Vector3i& muzzle) const
{
    const data::UnitMountData& place = placeOf(world, *this);

    muzzle = placeInWorld(owner, place.place);

    const int16_t lead = gunLead(direction, muzzle, weaponOf(world, *this).muzzleSpeed(), *target.get(), owner);
    const int32_t highest = typeOf(world, *this).highestSine;

    if (direction.y < 0 || direction.y >= highest)
    {
        direction.y = direction.y < 0 ? int16_t{0} : low16(highest);
        return 0;
    }

    if (place.coneCosine == 0)
    {
        if (place.side != 0 && offSide(toOuter(owner.pose.axes, direction), place.side))
        {
            return 0;
        }
    }
    else
    {
        const Cone cone = coneOf(owner, place.coneCosine);
        const Vector3s off = difference(direction, cone.middle);

        // (In 16 bits, so away from the cone too, near twice a unit vector: the original's slip.)
        const int32_t size = approxLength3(off.x, off.y, off.z);

        if ((world.corrections.has(data::Correction::GunCone) ? size : int32_t{low16(size)}) < cone.size)
        {
            return 0;
        }
    }

    return lead + kAfterLead;
}

int32_t UnitMount::aimLauncher(const World& world, const GroundObject& owner, Vector3s& direction) const
{
    const data::UnitMountData& place = placeOf(world, *this);
    const data::MountTypeData& type = typeOf(world, *this);
    const SimObject& object = *target.get();
    const int32_t lead = low16(sar(distance, 13));
    Vector3i line = fixed::sub(object.pose.position, placeInWorld(owner, place.place));

    line.x = add(line.x, mul(int32_t{object.velocity.x}, lead));
    line.z = add(line.z, mul(int32_t{object.velocity.z}, lead));
    scaleTo14(line, direction);
    normalize(direction);

    if (direction.y <= type.lowestSine)
    {
        direction.y = low16(type.lowestSine);
    }
    else if (direction.y >= type.highestSine)
    {
        direction.y = low16(type.highestSine);
    }

    if (place.coneCosine == 0)
    {
        if (Vector3s turned = toOuter(owner.pose.axes, direction); place.side != 0 && offSide(turned, place.side))
        {
            turned.z = 0;
            direction = toInner(owner.pose.axes, turned);
        }
    }
    else
    {
        // Pushed out of the cone, level.
        const Cone cone = coneOf(owner, place.coneCosine);
        Vector3s level{direction.x, 0, direction.z};

        normalize(level);

        Vector3s off = difference(level, cone.middle);
        const int32_t apart = static_cast<int32_t>(length(off)); // (in 16 bits, as the gun's)
        const int32_t size = world.corrections.has(data::Correction::GunCone) ? apart : int32_t{low16(apart)};

        if (size < cone.size)
        {
            if (size == 0)
            {
                off = owner.pose.axes.axis[2];
            }
            else
            {
                normalize(off);
            }

            direction.x = low16(part14(off.x, cone.size) + cone.middle.x);
            direction.z = low16(part14(off.z, cone.size) + cone.middle.z);
        }
    }

    normalize(direction);

    return lead;
}

void UnitMount::reloadLater(World& world, const GroundObject& owner)
{
    MountReload* reload = world.newMountReload();

    if (reload == nullptr)
    {
        return;
    }

    reload->unit = owner.id;
    reload->mount = world.unitMountIndex(*this);
    world.events.schedule(*reload, static_cast<uint32_t>(typeOf(world, *this).reloadTime), world.clock);
}

uint32_t MountReload::run(World& world)
{
    going = false;

    if (world.objects.find(unit) != nullptr)
    {
        UnitMount& full = world.unitMount(mount);

        full.rounds = typeOf(world, full).rounds;
        full.antenna.bits = Antenna::kMissiles;
    }

    return 0;
}

} // namespace reborn::sim
