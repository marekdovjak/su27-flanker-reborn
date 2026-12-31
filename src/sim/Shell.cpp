#include "sim/Shell.h"

#include "core/X86.h"
#include "sim/World.h"

namespace reborn::sim
{

namespace x86 = core::x86;
namespace fixed = core::fixed;
using fixed::Vector3i;
using fixed::Vector3s;

namespace
{
constexpr uint32_t kLongTimeKinds = 0x300; // a type's kind with one of these bits (guns, rockets): the long time
constexpr int32_t kLongTime = 0x90;
constexpr int32_t kShortTime = 0x50;
constexpr uint8_t kFiredCountdown = 2; // steps to the first collision check
constexpr uint8_t kAimedCountdown = 1;

int16_t low16(int32_t value)
{
    return static_cast<int16_t>(value);
}

// A part of the nose (1.14) at the speed.
int16_t along(int16_t nose, int16_t speed)
{
    return low16(x86::sar(x86::mul(int32_t{nose}, int32_t{speed}), 14));
}
} // namespace

void Shell::launched()
{
    changed = kStateAll;
    speed = low16(static_cast<int32_t>(fixed::length(velocity)));
    velocityFine = {x86::shl(int32_t{velocity.x}, 14), x86::shl(int32_t{velocity.y}, 14),
                    x86::shl(int32_t{velocity.z}, 14)};
    placed();
}

void Shell::make(const World& world, const SimObject& shooter, const Vector3s& offset, uint8_t slot)
{
    weaponType = slot;

    const data::WeaponType& weapon = type(world);

    constructMoving(world, static_cast<uint32_t>(int32_t{weapon.shotKind}));
    collision.init(kCollideCellObjects | kCollideObjects | kCollideSkipKinds, kFiredCountdown);
    shooterId = shooter.id;
    lifetime = (weapon.kind & kLongTimeKinds) != 0 ? kLongTime : kShortTime;
    pose = shooter.pose;

    const Vector3s out = fixed::toOuter(shooter.pose.axes, offset);

    pose.position = {x86::add(pose.position.x, int32_t{out.x}), x86::add(pose.position.y, int32_t{out.y}),
                     x86::add(pose.position.z, int32_t{out.z})};

    const Vector3s& nose = shooter.pose.axes.axis[0];
    const int16_t muzzle = weapon.muzzleSpeed();

    velocity = {low16(along(nose.x, muzzle) + shooter.velocity.x), low16(along(nose.y, muzzle) + shooter.velocity.y),
                low16(along(nose.z, muzzle) + shooter.velocity.z)};

    if (&shooter == &world.player)
    {
        collision.flags = static_cast<uint8_t>(collision.flags | kCollideTerrain);
    }

    launched();
}

void Shell::makeAimed(const World& world, const Vector3s& axis, const Vector3i& position, uint8_t slot,
                      const SimObject* shooter, int32_t steps)
{
    weaponType = slot;

    const data::WeaponType& weapon = type(world);

    constructMoving(world, static_cast<uint32_t>(int32_t{weapon.shotKind}));
    lifetime = steps;
    collision.init(kCollideObjects, kAimedCountdown);

    if (world.version != data::MissionVersion::FM10)
    {
        collision.flags = static_cast<uint8_t>(collision.flags | kCollideTerrain);
    }

    shooterId = shooter != nullptr ? shooter->id : uint16_t{0};
    pose.axes.axis[0] = axis;
    pose.axes.axis[1] = axis.x == 0 && axis.z == 0 ? Vector3s{0, 0, 0x4000} : Vector3s{0, 0x4000, 0};
    fixed::orthonormalize(pose.axes);
    pose.position = position;

    const Vector3s& nose = pose.axes.axis[0];
    const int16_t muzzle = weapon.muzzleSpeed();

    velocity = {along(nose.x, muzzle), along(nose.y, muzzle), along(nose.z, muzzle)};
    launched();
}

StepResult Shell::step(World& world)
{
    if ((flags & kObjectAlive) == 0)
    {
        return StepResult::Finished;
    }

    velocity = {low16(x86::sar(velocityFine.x, 14)), low16(x86::sar(velocityFine.y, 14)),
                low16(x86::sar(velocityFine.z, 14))};
    velocityFine.y = x86::sub(velocityFine.y, kGravity);
    speed = fixed::approxLength3(velocity.x, velocity.y, velocity.z);
    collision.countdown = low16(collision.countdown - 1);

    if (collision.countdown < 1)
    {
        const CollisionHit hit = collision.check(world, *this);

        if (hit != CollisionHit::None)
        {
            goOff(world, hit == CollisionHit::Object ? world.objects.find(collision.hitObject) : nullptr);
            return StepResult::Finished;
        }
    }

    lifetime = x86::sub(lifetime, int32_t{1});

    if (lifetime < 1)
    {
        goOff(world, nullptr);
        return StepResult::Finished;
    }

    return StepResult::Going;
}

} // namespace reborn::sim
