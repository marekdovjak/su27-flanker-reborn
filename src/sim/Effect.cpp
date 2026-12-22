#include "sim/Effect.h"

#include "core/X86.h"
#include "sim/World.h"

#include <new>

namespace reborn::sim
{

namespace x86 = core::x86;
namespace fixed = core::fixed;
using fixed::Vector3i;
using fixed::Vector3s;

namespace
{
// The decoys' puff and the decoys: their steps and drags.
constexpr int32_t kPuffSteps = 0x140;
constexpr int32_t kPuffDrag = 0x2333;
constexpr int32_t kDecoySteps = 0xA0;
constexpr int32_t kRightDecoyDrag = 0x51E;
constexpr int32_t kLeftDecoyDrag = 0x3D7;
// A decoy's trail: its colour, its width's shift and width, its kind (a missile's and short: the first is dropped).
constexpr uint8_t kDecoyTrailColour = 7;
constexpr uint8_t kDecoyTrailWidthShift = 4;
constexpr int32_t kDecoyTrailWidth = 0x10;
constexpr uint8_t kDecoyTrailFlags = kTrailMissile | kTrailShort;
// The drag chute's steps.
constexpr int32_t kChuteSteps = 0x280;

int16_t low16(int32_t value)
{
    return static_cast<int16_t>(value);
}

Vector3i fine14(const Vector3s& v)
{
    return {x86::shl(int32_t{v.x}, 14), x86::shl(int32_t{v.y}, 14), x86::shl(int32_t{v.z}, 14)};
}

// The nose along `direction`, the up axis straight up; a vertical direction gets the up axis along x instead, a zero
// one the nose along x (the third axis is the orthonormalising's).
void noseAlong(fixed::Axes& axes, const Vector3s& direction)
{
    axes.axis[0] = direction;
    axes.axis[1] = {0, 0x4000, 0};
    if (direction.x == 0 && direction.z == 0)
    {
        if (direction.y == 0)
        {
            axes.axis[0].x = 0x4000;
        }
        else
        {
            axes.axis[1].x = 0x4000;
        }
    }
}
} // namespace

void Effect::construct(const World& world, uint32_t effectKind)
{
    const data::ObjectKind& objectKind = world.game.kinds[effectKind & 0x1FF];
    id = 0;
    side = 0;
    kind = effectKind;
    flags = (static_cast<uint32_t>(objectKind.flags) & ~uint32_t{data::kKindOwnBits}) | kObjectMovingParts;
    health = static_cast<uint16_t>(objectKind.health);
    reportedTo = 0;
    ecm = 0;
    pose = {fixed::identityAxes(), {0, 0, 0}};
    drawn = pose;
    poseFine = fixed::identityPoseFine();
    velocity = {0, 0, 0};
    speed = 0;
    aircraftVelocity = {0, 0, 0};
    created = world.clock;
    age = 0;
    lifetime = 0;
    scale = 0;
    drag = 0;
    velocityFine = {0, 0, 0};
    droppedStore = false;
}

void Effect::makeAlong(const World& world, uint32_t effectKind, const Vector3i& position, int32_t alongSpeed,
                       const Vector3s& direction, int32_t steps, int32_t effectDrag)
{
    construct(world, effectKind);
    lifetime = steps;
    drag = x86::sar(effectDrag, 4);
    noseAlong(pose.axes, direction);
    const int32_t s = static_cast<int16_t>(alongSpeed);
    speed = alongSpeed;
    // The nose's x as made (after a vertical direction's fix), the direction's y and z.
    velocity = {low16(x86::sar(x86::mul(int32_t{pose.axes.axis[0].x}, s), 14)),
                low16(x86::sar(x86::mul(int32_t{direction.y}, s), 14)),
                low16(x86::sar(x86::mul(int32_t{direction.z}, s), 14))};
    pose.position = position;
    velocityFine = fine14(velocity);
    fixed::orthonormalize(pose.axes);
    poseFine.axes = fixed::toFine(pose.axes);
    poseFine.position = fixed::positionToFine(pose.position);
    drawn = pose;
}

void Effect::makeMoving(World& world, uint32_t effectKind, const Vector3i& position, const Vector3s& moving,
                        int32_t steps, int32_t effectDrag, int32_t effectScale)
{
    construct(world, effectKind);
    lifetime = steps;
    drag = x86::sar(effectDrag, 4);
    scale = effectScale;
    if (scale == 0 && world.version != data::MissionVersion::FM10)
    {
        // (Its whole state to send: the network game's.) The decoys' flags kept by chance.
        if ((flags & kObjectSeenByRadar) != 0)
        {
            if (static_cast<int16_t>(world.random.draw(3)) == 0)
            {
                flags &= ~uint32_t{kObjectSeenByRadar};
            }
        }
        else if ((flags & kObjectSeenByInfrared) != 0)
        {
            if (static_cast<int16_t>(world.random.draw(2)) == 0)
            {
                flags &= ~uint32_t{kObjectSeenByInfrared};
            }
        }
    }
    noseAlong(pose.axes, moving);
    velocity = moving;
    speed = static_cast<int16_t>(fixed::length(velocity));
    pose.position = position;
    velocityFine = fine14(velocity);
    fixed::orthonormalize(pose.axes);
    flags |= kObjectSteps | kObjectFlightModel;
    poseFine.axes = fixed::toFine(pose.axes);
    poseFine.position = fixed::positionToFine(pose.position);
    drawn = pose;
}

void Effect::makeStill(const World& world, uint32_t effectKind, const Vector3i& position, int32_t steps,
                       int32_t effectScale)
{
    construct(world, effectKind);
    lifetime = steps;
    scale = effectScale;
    drag = kNeverMoves;
    pose = {fixed::identityAxes(), position};
    velocity = {0, 0, 0};
    speed = 0;
    flags |= kObjectSteps | kObjectFlightModel;
    // (Its fine velocity is what the original's memory held: nothing reads it while it stands.)
    poseFine.axes = fixed::toFine(pose.axes);
    poseFine.position = fixed::positionToFine(pose.position);
    drawn = pose;
}

StepResult Effect::step(World&)
{
    age = x86::add(age, int32_t{1});
    if (lifetime < age)
    {
        return StepResult::Finished;
    }
    if (age == kInfraredUntil)
    {
        flags &= ~uint32_t{kObjectSeenByInfrared};
    }
    if (age == kRadarUntil)
    {
        flags &= ~uint32_t{kObjectSeenByRadar};
    }
    if (speed == 0)
    {
        return StepResult::Going;
    }
    if (pose.position.y <= 0)
    {
        // On the ground: it lies there; a weapon's (a store jettisoned) is finished.
        velocity = {0, 0, 0};
        speed = 0;
        pose.position.y = 0;
        return (flags & kObjectWeapon) != 0 ? StepResult::Finished : StepResult::Going;
    }
    if (drag > 0)
    {
        velocityFine.y = x86::sub(velocityFine.y, kGravity);
        velocityFine.x = x86::sub(velocityFine.x, fixed::mulShift14Wide(velocityFine.x, drag));
        velocityFine.y = x86::sub(velocityFine.y, fixed::mulShift14Wide(velocityFine.y, drag));
        velocityFine.z = x86::sub(velocityFine.z, fixed::mulShift14Wide(velocityFine.z, drag));
    }
    else if (drag == 0)
    {
        velocityFine.y = x86::sub(velocityFine.y, kGravity);
    }
    else
    {
        return StepResult::Going;
    }
    velocity = {low16(x86::sar(velocityFine.x, 14)), low16(x86::sar(velocityFine.y, 14)),
                low16(x86::sar(velocityFine.z, 14))};
    if ((age & 3) == 0)
    {
        fixed::scaleTo14(velocityFine, pose.axes.axis[0]);
        fixed::orthonormalize(pose.axes);
        speed = static_cast<int16_t>(fixed::length(velocity));
    }
    return StepResult::Going;
}

void Effect::oldStep(World&)
{
    pose.position = {x86::add(pose.position.x, int32_t{velocity.x}), x86::add(pose.position.y, int32_t{velocity.y}),
                     x86::add(pose.position.z, int32_t{velocity.z})};
}

void Effect::flightModelStep(World&)
{
    poseFine.position = {x86::add(poseFine.position.x, int32_t{velocity.x}),
                         x86::add(poseFine.position.y, int32_t{velocity.y}),
                         x86::add(poseFine.position.z, int32_t{velocity.z})};
    pose.position = fixed::positionFromFine(poseFine.position);
}

void EffectStore::reset()
{
    for (size_t i = 0; i < effects.size(); ++i)
    {
        if (made[i])
        {
            effects[i].~Effect();
            new (&effects[i]) Effect();
            made[i] = false;
        }
    }
}

void dropDragChute(World& world, const SimObject& aircraft)
{
    Effect* chute = world.newEffect();
    if (chute == nullptr)
    {
        return;
    }
    const Vector3i at{aircraft.pose.position.x, 0, aircraft.pose.position.z};
    chute->makeAlong(world, kKindDragChute, at, 0, aircraft.pose.axes.axis[0], kChuteSteps, Effect::kNeverMoves);
    world.objects.add(*chute);
}

void dropDecoys(World& world, const SimObject& aircraft)
{
    const fixed::Pose& at = aircraft.pose;
    const int32_t radius = world.game.kinds[aircraft.kind & 0x1FF].radius;
    const Vector3i back{x86::idiv(x86::Dividend<int32_t>{x86::shl(radius, 5)}, int32_t{-3}).quotient, 0, 0};
    const Vector3i centre = fixed::toOuter(at, back);
    const fixed::Axes& axes = at.axes;
    const Vector3s moving{low16(x86::sar(int32_t{axes.axis[1].x}, 8) + aircraft.velocity.x),
                          low16(x86::sar(int32_t{axes.axis[1].y}, 8) + aircraft.velocity.y),
                          low16(x86::sar(int32_t{axes.axis[1].z}, 8) + aircraft.velocity.z)};
    const Vector3s thrown{low16(x86::sar(int32_t{axes.axis[2].x}, 10)), low16(x86::sar(int32_t{axes.axis[2].y}, 10)),
                          low16(x86::sar(int32_t{axes.axis[2].z}, 10))};
    const Vector3s aside{low16(x86::sar(int32_t{axes.axis[2].x}, 7)), low16(x86::sar(int32_t{axes.axis[2].y}, 7)),
                         low16(x86::sar(int32_t{axes.axis[2].z}, 7))};

    if (Effect* puff = world.newEffect(); puff != nullptr)
    {
        puff->makeMoving(world, kKindDecoyPuff, centre, moving, kPuffSteps, kPuffDrag, 0);
        world.objects.add(*puff);
    }
    // The two decoys, to the right and to the left, each followed by its trail. (A decoy not made still gets its trail,
    // as the original's: it follows nothing and ages.)
    for (const int32_t sign : {1, -1})
    {
        Effect* decoy = world.newEffect();
        if (decoy != nullptr)
        {
            const Vector3i place{x86::add(centre.x, sign * aside.x), x86::add(centre.y, sign * aside.y),
                                 x86::add(centre.z, sign * aside.z)};
            const Vector3s away{low16(moving.x + sign * thrown.x), low16(moving.y + sign * thrown.y),
                                low16(moving.z + sign * thrown.z)};
            decoy->makeMoving(world, kKindDecoy, place, away, kDecoySteps, sign > 0 ? kRightDecoyDrag : kLeftDecoyDrag,
                              0);
            world.objects.add(*decoy);
        }
        if (Trail* trail = world.newTrail(); trail != nullptr)
        {
            trail->make(world, decoy, kDecoyTrailColour, kDecoyTrailWidthShift, kDecoyTrailWidth, kDecoyTrailFlags);
            world.objects.add(*trail);
        }
    }
}

} // namespace reborn::sim
