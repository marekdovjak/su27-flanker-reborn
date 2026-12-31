#include "sim/DropBody.h"

#include "core/X86.h"
#include "sim/BombFall.h"
#include "sim/World.h"

namespace reborn::sim
{

using namespace core;
using namespace core::fixed;
using x86::add;
using x86::mul;
using x86::sar;
using x86::shl;
using x86::sub;

namespace
{
constexpr uint8_t kFirstCheck = 0x10; // steps to the first collision check
constexpr int32_t kFastest = -100;
constexpr int32_t kFastestParachute = -0x46;
constexpr int32_t kNoseTurn = 0x33;
constexpr int32_t kNoseTurnParachute = 0x66;
constexpr int32_t kFallPull = 0x4E7A;  // off the fine fall each step while it is slower than the fastest
constexpr int32_t kBrakePull = 0x9CF;  // back onto it while it is faster
constexpr int32_t kLeastDrag = 0x9CF;  // the level speed's loss a step << 14
constexpr int32_t kSteepDrag = 0x1A28; // the target nearly below
constexpr int32_t kParachuteDrag = 0x139E8;
constexpr int32_t kRocketKindDrag = 0x9CF4;
constexpr int32_t kNearlyBelow = 0x80;
constexpr int32_t kPushShift = 13;
constexpr int32_t kRocketFastest = 400;
constexpr int32_t kRocketGain = 4;
constexpr int16_t kRocketSteepNose = -0x1555; // steeper than it the nose is pitched up again

int16_t low16(int32_t value)
{
    return static_cast<int16_t>(value);
}

int32_t divide(int32_t a, int32_t b)
{
    return x86::idiv(x86::Dividend<int32_t>{a}, b).quotient;
}

int16_t part(int16_t v, int32_t factor)
{
    return low16(sar(mul(int32_t{v}, factor), 14));
}
} // namespace

int32_t DropBody::decelerationTo(const World& world, const SimObject& target)
{
    levelSteps = bombFall(type(world).kind, pose.position, velocity).time;

    const int32_t dx = sub(target.pose.position.x, pose.position.x);
    const int32_t dz = sub(target.pose.position.z, pose.position.z);

    scaleTo14({dx, 0, dz}, direction);
    normalize(direction);

    // Along the longer of the two ways.
    const bool alongZ = detail::magnitude(dz) > detail::magnitude(dx);
    const int32_t way = alongZ ? dz : dx;
    const int32_t share = alongZ ? direction.z : direction.x;
    const int32_t level14 = shl(levelSpeed, 14);
    int32_t braking = 0;

    if (divide(level14, kLeastDrag) > levelSteps)
    {
        // Still moving when it lands: the way made in the fall's steps.
        const int32_t left = sub(divide(shl(way, 9), levelSteps), sar(mul(share, levelSpeed), 5));

        braking = x86::neg(divide(shl(left, 6), levelSteps));
    }
    else if (way > -kNearlyBelow && way < kNearlyBelow)
    {
        braking = kSteepDrag;
    }
    else
    {
        // At rest before it lands: the way made until then.
        const int32_t along = mulShift14Wide(level14, share);

        braking = sar(mul(sar(along, 13), divide(shl(along, 6), sar(way, 3))), 11);
    }

    return divShift14WideShortDivisor(braking, share).value;
}

void DropBody::stateRead(const World& world)
{
    const uint32_t bodyKind = type(world).kind;
    const bool slowed = bodyKind == kBombParachute || bodyKind == kBombRocket;

    fastestFall = slowed ? kFastestParachute : kFastest;
    noseTurn = slowed ? kNoseTurnParachute : kNoseTurn;
    levelSpeed = static_cast<int32_t>(length2(velocity.x, velocity.z));
}

void DropBody::make(const World& world, const SimObject& shooter, const Vector3s& offset, uint8_t slot,
                    const SimObject* target)
{
    weaponType = slot;

    const data::WeaponType& body = type(world);

    constructMoving(world, static_cast<uint32_t>(body.shotKindWhole()));
    changed = kStateAll;
    collision.init(kCollideTerrain | kCollideCellObjects, kFirstCheck);
    side = shooter.side;
    shooterId = shooter.id;
    pose = shooter.pose;

    const Vector3s out = toOuter(shooter.pose.axes, offset);

    pose.position = {add(pose.position.x, int32_t{out.x}), add(pose.position.y, int32_t{out.y}),
                     add(pose.position.z, int32_t{out.z})};
    speed = shooter.speed;
    velocity = shooter.velocity;
    fallFine = shl(int32_t{velocity.y}, 14);
    levelSpeed = static_cast<int32_t>(length2(velocity.x, velocity.z));
    fastestFall = kFastest;
    noseTurn = kNoseTurn;
    state = kFalling;
    levelSteps = 0;

    if (target != nullptr)
    {
        deceleration = decelerationTo(world, *target);
    }
    else
    {
        // (The push is not in the fine fall: the original's.)
        const Vector3s& up = shooter.pose.axes.axis[1];

        velocity = {low16(velocity.x - (up.x >> kPushShift)), low16(velocity.y - (up.y >> kPushShift)),
                    low16(velocity.z - (up.z >> kPushShift))};
        direction = {pose.axes.axis[0].x, 0, pose.axes.axis[0].z};
        normalize(direction);
        deceleration = kLeastDrag;

        if (body.kind == kBombParachute || body.kind == kBombRocket)
        {
            fastestFall = kFastestParachute;
            noseTurn = kNoseTurnParachute;
            state = kParachute;
            deceleration = body.kind == kBombRocket ? kRocketKindDrag : kParachuteDrag;
        }
    }

    if (deceleration > 0)
    {
        levelSteps = divide(shl(levelSpeed, 14), deceleration);

        if (levelSteps == 0)
        {
            levelSteps = 1;
        }
    }

    releaseX = pose.position.x;
    releaseZ = pose.position.z;
    age = 0;
    placed();
}

// The curve's velocity: level by the way made since the release, down toward the fastest fall; the nose after it.
void DropBody::follow()
{
    if (levelSteps >= age)
    {
        const int32_t made = sub(mul(levelSpeed, age), sar(mul(sar(mul(deceleration, age), 4), age), 11));

        velocity.x = low16(add(sub(mulShift14Wide(made, direction.x), pose.position.x), releaseX));
        velocity.z = low16(add(sub(mulShift14Wide(made, direction.z), pose.position.z), releaseZ));

        Vector3s& nose = pose.axes.axis[0];

        if (levelSteps == age)
        {
            velocity.x = 0;
            velocity.z = 0;
            nose = {0, -0x4000, 0};
        }
        else
        {
            Vector3s along = velocity;

            normalize(along);

            Vector3s away{low16(along.x - nose.x), low16(along.y - nose.y), low16(along.z - nose.z)};

            if (low16(0x4000 - dot14(nose, along)) > noseTurn)
            {
                normalize(away);
                nose = {low16(nose.x + part(away.x, noseTurn)), low16(nose.y + part(away.y, noseTurn)),
                        low16(nose.z + part(away.z, noseTurn))};
            }
            else
            {
                nose = along;
            }
        }

        orthonormalize(pose.axes);
    }

    if (velocity.y != fastestFall)
    {
        fallFine = velocity.y < fastestFall ? add(fallFine, kBrakePull) : sub(fallFine, kFallPull);
        velocity.y = low16(sar(fallFine, 14));
    }

    speed = approxLength3(velocity.x, velocity.y, velocity.z);
}

// The rocket's drive: faster along the nose, the nose pitched toward the steep angle.
void DropBody::drive()
{
    if (speed < kRocketFastest)
    {
        speed = add(speed, kRocketGain);
    }

    state = kRocket;

    Vector3s& nose = pose.axes.axis[0];
    const int32_t s = low16(speed);

    velocity = {part(nose.x, s), part(nose.y, s), part(nose.z, s)};

    const Vector3s& up = pose.axes.axis[1];
    const int32_t sign = nose.y < kRocketSteepNose ? 1 : -1;

    nose = {low16(nose.x + sign * (up.x >> 4)), low16(nose.y + sign * (up.y >> 4)), low16(nose.z + sign * (up.z >> 4))};
    orthonormalize(pose.axes);
}

StepResult DropBody::step(World& world)
{
    age = add(age, int32_t{1});

    if (health <= 0 || (flags & kObjectAlive) == 0)
    {
        return StepResult::Finished;
    }

    collision.countdown = low16(collision.countdown - 1);

    if (collision.countdown < 1 && collision.check(world, *this) != CollisionHit::None)
    {
        goOff(world, nullptr);
        return StepResult::Finished;
    }

    const data::WeaponType& body = type(world);

    if (pose.position.y > body.burstHeight())
    {
        follow();
        return StepResult::Going;
    }

    if (body.kind == kBombRocket)
    {
        drive();
        return StepResult::Going;
    }

    goOff(world, nullptr);

    return StepResult::Finished;
}

} // namespace reborn::sim
