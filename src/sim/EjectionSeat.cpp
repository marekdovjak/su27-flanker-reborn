#include "sim/EjectionSeat.h"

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
// The pitch the seat and the parachute are made with, from the axes of what they come from (0x4000 the full turn).
constexpr int32_t kSeatPitch = 0x305;
constexpr int32_t kParachutePitch = -0x800;
// The up axis turns against the way by this part of the difference's direction a step (of 0x4000), and lies on it at
// once when they are closer than kClose.
constexpr int32_t kTurnRate = 0x133;
constexpr int32_t kClose = 0xCD;
// Straight (the cosine of 2.7 degrees).
constexpr int32_t kStraight = 0x3FEA;

int16_t low16(int32_t value)
{
    return static_cast<int16_t>(value);
}

void makeAndAdd(World& world, SimObject& from, const Vector3i& offset, uint32_t seatKind, bool ofPlayer)
{
    EjectionSeat* seat = world.newSeat();

    if (seat == nullptr)
    {
        return;
    }

    seat->make(world, from, offset, seatKind, ofPlayer);
    world.objects.add(*seat);

    if (world.viewKeys != nullptr)
    {
        world.viewKeys->seatMade(world, from, *seat);
    }
}
} // namespace

void EjectionSeat::make(World& world, SimObject& from, const Vector3i& offset, uint32_t seatKind, bool ofPlayer)
{
    const data::ObjectKind& objectKind = world.game.kinds[seatKind & 0x1FF];

    id = 0;
    side = from.side;
    kind = seatKind;
    flags = (static_cast<uint32_t>(objectKind.flags) & ~uint32_t{data::kKindOwnBits}) | kObjectMovingParts;
    health = static_cast<uint16_t>(objectKind.health);
    reportedTo = 0;
    ecm = 0;
    changed = seatKind == kKindSeat ? uint8_t{kStateAll} : uint8_t{0}; // (the parachute is each computer's own)
    aircraftVelocity = {0, 0, 0};
    created = world.clock;
    age = 0;
    phase = kRocket;
    parachuteToCome = seatKind == kKindSeat;
    pose.axes = from.pose.axes;
    pose.position = fixed::toOuter(from.pose, offset);

    if (seatKind == kKindSeat)
    {
        fixed::turnPitch(world.game.trigTables(), pose.axes, kSeatPitch);
    }
    else
    {
        fixed::turnPitch(world.game.trigTables(), pose.axes, kParachutePitch);
        from.flags &= ~kFollowed;
    }

    speed = from.speed;
    velocity = from.velocity;
    velocityFine = {x86::shl(int32_t{velocity.x}, 14), x86::shl(int32_t{velocity.y}, 14),
                    x86::shl(int32_t{velocity.z}, 14)};
    playersOwn = ofPlayer;

    if (ofPlayer)
    {
        flags |= kFollowed;
    }

    drawn = pose;
    poseFine.axes = fixed::toFine(pose.axes);
    poseFine.position = fixed::positionToFine(pose.position);
}

void EjectionSeat::begin(const World& world)
{
    id = 0;
    side = 0;
    kind = 0;
    flags = 0;
    health = 0;
    reportedTo = 0;
    ecm = 0;
    changed = 0;
    pose = {fixed::identityAxes(), {0, 0, 0}};
    poseFine = fixed::identityPoseFine();
    drawn = pose;
    velocity = {0, 0, 0};
    aircraftVelocity = {0, 0, 0};
    speed = 0;
    created = world.clock;
    playersOwn = false;
    stateRead();
}

void EjectionSeat::stateRead()
{
    age = 0;
    phase = kRocket;
    parachuteToCome = true;
    velocityFine = {x86::shl(int32_t{velocity.x}, 14), x86::shl(int32_t{velocity.y}, 14),
                    x86::shl(int32_t{velocity.z}, 14)};
}

StepResult EjectionSeat::step(World& world)
{
    const int32_t ageBefore = age;

    age = x86::add(age, int32_t{1});

    if (pose.position.y < kGroundHeight || ((flags & kNoAgeLimit) == 0 && age > kAgeEnd))
    {
        return StepResult::Finished;
    }

    if (phase == kSteady)
    {
        return StepResult::Going;
    }

    const data::SeatMotion& motion = world.game.tables.seatMotions[kind == kKindParachute ? 1 : 0];
    bool over = false;

    switch (phase)
    {
    case kRocket:
    {
        const Vector3s& up = pose.axes.axis[1];

        velocityFine.x = x86::add(velocityFine.x, fixed::mulShift14Wide(motion.thrust, up.x));
        velocityFine.y = x86::sub(x86::add(velocityFine.y, fixed::mulShift14Wide(motion.thrust, up.y)), kGravity);
        velocityFine.z = x86::add(velocityFine.z, fixed::mulShift14Wide(motion.thrust, up.z));
        over = age >= motion.rocketSteps;

        break;
    }

    case kOverTop:
        age = ageBefore;
        velocityFine.y = x86::sub(velocityFine.y, kGravity);
        over = velocity.y < 0; // the velocity of the step before
        break;

    case kDrag:
        over = fall(world, motion.drag);
        break;

    default:
        break;
    }

    if (over)
    {
        ++phase;
    }

    velocity = {low16(x86::sar(velocityFine.x, 14)), low16(x86::sar(velocityFine.y, 14)),
                low16(x86::sar(velocityFine.z, 14))};
    speed = low16(static_cast<int32_t>(fixed::length(velocity)));

    return StepResult::Going;
}

bool EjectionSeat::fall(World& world, int32_t drag)
{
    velocityFine.x = x86::sub(velocityFine.x, fixed::mulShift14Wide(velocityFine.x, drag));
    velocityFine.y = x86::sub(x86::sub(velocityFine.y, fixed::mulShift14Wide(velocityFine.y, drag)), kGravity);
    velocityFine.z = x86::sub(velocityFine.z, fixed::mulShift14Wide(velocityFine.z, drag));

    // Against its way.
    Vector3s back{};

    fixed::scaleTo14(velocityFine, back);
    fixed::normalize(back);
    back = {x86::neg(back.x), x86::neg(back.y), x86::neg(back.z)};

    Vector3s& up = pose.axes.axis[1];
    const int32_t along = low16(fixed::dot14(up, back));

    if (low16(x86::sub(int32_t{fixed::kOne14}, along)) < kClose)
    {
        up = back;
    }
    else
    {
        Vector3s difference{low16(back.x - up.x), low16(back.y - up.y), low16(back.z - up.z)};

        fixed::normalize(difference);
        up = {low16(up.x + x86::sar(difference.x * kTurnRate, 14)),
              low16(up.y + x86::sar(difference.y * kTurnRate, 14)),
              low16(up.z + x86::sar(difference.z * kTurnRate, 14))};
    }

    pose.axes.axis[0] = fixed::cross14(up, pose.axes.axis[2]);
    fixed::orthonormalize(pose.axes);

    if (along < kStraight)
    {
        return false;
    }

    if (parachuteToCome)
    {
        if (pose.position.y < kParachuteHeight)
        {
            parachuteToCome = false;
            makeAndAdd(world, *this, {0, 0, 0}, kKindParachute, playersOwn);
        }

        return false;
    }

    return back.y >= kStraight;
}

void EjectionSeat::oldStep(World&)
{
    pose.position = {x86::add(pose.position.x, int32_t{velocity.x}), x86::add(pose.position.y, int32_t{velocity.y}),
                     x86::add(pose.position.z, int32_t{velocity.z})};
}

void EjectionSeat::flightModelStep(World&)
{
    poseFine.position = {x86::add(poseFine.position.x, int32_t{velocity.x}),
                         x86::add(poseFine.position.y, int32_t{velocity.y}),
                         x86::add(poseFine.position.z, int32_t{velocity.z})};
    pose.position = fixed::positionFromFine(poseFine.position);
}

void ejectSeat(World& world, SimObject& aircraft)
{
    const std::array<int16_t, 3>& eye = world.game.views.pilotEye;

    makeAndAdd(world, aircraft, {eye[0], eye[1], 0}, EjectionSeat::kKindSeat, &aircraft == &world.player);
}

} // namespace reborn::sim
