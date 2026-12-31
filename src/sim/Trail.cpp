#include "sim/Trail.h"

#include "core/X86.h"
#include "sim/World.h"

#include <new>

namespace reborn::sim
{

namespace x86 = core::x86;
namespace fixed = core::fixed;

namespace
{
// The flags a trail steps with (in the world, the 1/16 s step): nothing else of its kind's.
constexpr uint32_t kTrailObjectFlags = kObjectAlive | kObjectSteps;
// The T key's smoke: the colours of the first and the second trail, their width's shift and width.
constexpr uint8_t kSmokeColourA = 0xC;
constexpr uint8_t kSmokeColourB = 9;
constexpr uint8_t kSmokeWidthShift = 2;
constexpr int32_t kSmokeWidth = 0;

constexpr uint32_t kBodyTrailEnd = 0x70;

int16_t low16(int32_t value)
{
    return static_cast<int16_t>(value);
}
} // namespace

void Trail::make(const World& world, SimObject* object, uint8_t trailColour, uint8_t trailWidthShift,
                 int32_t trailWidth, uint8_t trailFlags)
{
    // The object as the original's construction makes one of kind 0 (its id given when added).
    const data::ObjectKind& kind0 = world.game.kinds[0];

    id = 0;
    side = 0;
    kind = 0;
    flags = kind0.flags & 0xFFFF07FFu;
    health = static_cast<uint16_t>(kind0.health);
    pose = {fixed::identityAxes(), {0, 0, 0}};
    drawn = pose;
    poseFine = {fixed::toFine(fixed::identityAxes()), {0, 0, 0}};
    velocity = {0, 0, 0};
    speed = 0;
    aircraftVelocity = {0, 0, 0};

    kindFlags = static_cast<uint8_t>(trailFlags & ~kTrailOffset);
    widthShift = trailWidthShift;
    colour = trailColour;
    width = trailWidth;
    offset = {0, 0, 0};
    points = {};
    followed = object;
    begin();
}

void Trail::makeAt(const World& world, SimObject* object, const fixed::Vector3s& atOffset, uint8_t trailColour,
                   uint8_t trailWidthShift, int32_t trailWidth, uint8_t trailFlags)
{
    make(world, object, trailColour, trailWidthShift, trailWidth, trailFlags);

    // The original's construction with an offset sets these before its init, which reads neither.
    kindFlags = static_cast<uint8_t>(kindFlags | kTrailOffset);
    offset = {low16(x86::sar(int32_t{atOffset.x}, 3)), low16(x86::sar(int32_t{atOffset.y}, 3)),
              low16(x86::sar(int32_t{atOffset.z}, 3))};
}

void Trail::begin()
{
    tail = kLastPoint;
    head = kLastPoint;
    flags = kTrailObjectFlags;
    steps = kFirstSteps;
    age = 0;

    if ((kindFlags & kTrailMissile) != 0 && (followed == nullptr || !followed->isMissile()))
    {
        kindFlags = static_cast<uint8_t>(kindFlags & ~kTrailMissile);
    }

    pose = {fixed::identityAxes(), {0, 0, 0}};
    moveOrigin();
}

void Trail::moveOrigin()
{
    if (followed == nullptr)
    {
        return; // (the original's callers never move a trail without its object)
    }

    const fixed::Pose& at = followed->pose;
    const fixed::Vector3i origin{x86::add(at.position.x, x86::mul(int32_t{at.axes.axis[0].x}, 8)),
                                 x86::add(at.position.y, x86::mul(int32_t{at.axes.axis[0].y}, 8)),
                                 x86::add(at.position.z, x86::mul(int32_t{at.axes.axis[0].z}, 8))};

    // The places from the newest to the ring's end shifted by the move (none when the ring has wrapped past its first
    // place: the step moves the origin only when the newest is at place 0, and so they all are).
    if (tail != head && head < tail)
    {
        const int16_t dx = low16(x86::sar(x86::sub(pose.position.x, origin.x), 3));
        const int16_t dy = low16(x86::sar(x86::sub(pose.position.y, origin.y), 3));
        const int16_t dz = low16(x86::sar(x86::sub(pose.position.z, origin.z), 3));

        for (int16_t i = head; i < tail; ++i)
        {
            fixed::Vector3s& p = points[static_cast<size_t>(i)];

            p.x = low16(int32_t{p.x} + dx);
            p.y = low16(int32_t{p.y} + dy);
            p.z = low16(int32_t{p.z} + dz);
        }
    }

    pose.position = origin;
    poseFine.position = fixed::positionToFine(origin);
    drawn = pose;
}

StepResult Trail::step(World& world)
{
    if (followed == nullptr || (followed->flags & kObjectAlive) == 0)
    {
        age += 1;
        return age >= kAgeEnd ? StepResult::Finished : StepResult::Going;
    }

    if ((kindFlags & kTrailMissile) != 0)
    {
        // A guided body's: while its motor does not burn yet it only goes along; burnt out (or at the trail's step
        // 0x70, which it never reaches from its first) it is let go.
        const GuidedBody* body = followed->weapon() != nullptr ? followed->weapon()->guidedBody() : nullptr;
        const bool burns = body != nullptr && body->burning(world);

        if (body != nullptr && !burns && steps == kFirstSteps)
        {
            moveOrigin();
            return StepResult::Going;
        }

        if (body != nullptr && (!burns || steps == kBodyTrailEnd))
        {
            letGo();
            steps += 1;

            return StepResult::Going;
        }
    }

    steps += 1;

    if ((steps & 3) == 0)
    {
        if (head == 0)
        {
            moveOrigin();
            head = kLastPoint;
        }
        else
        {
            head = static_cast<int16_t>(head - 1);
        }

        if (head == tail)
        {
            tail = static_cast<int16_t>(tail - 1);

            if (tail < 0)
            {
                tail = kLastPoint;
            }
        }
    }

    const SimObject& object = *followed;
    fixed::Vector3s& p = points[static_cast<size_t>(head)];

    p.x = low16(x86::sar(x86::sub(object.pose.position.x, pose.position.x), 3));
    p.y = low16(x86::sar(x86::sub(object.pose.position.y, pose.position.y), 3));
    p.z = low16(x86::sar(x86::sub(object.pose.position.z, pose.position.z), 3));

    if ((kindFlags & kTrailOffset) != 0)
    {
        const fixed::Vector3s turned = fixed::toOuter(object.pose.axes, offset);

        p.x = low16(int32_t{p.x} + x86::sar(int32_t{object.velocity.x}, 3) + turned.x);
        p.y = low16(int32_t{p.y} + x86::sar(int32_t{object.velocity.y}, 3) + turned.y);
        p.z = low16(int32_t{p.z} + x86::sar(int32_t{object.velocity.z}, 3) + turned.z);

        if (object.speed < kLeastSpeed || object.speed > kMostSpeed)
        {
            letGo();

            for (Trail*& smoke : world.playerSmoke)
            {
                if (smoke == this)
                {
                    smoke = nullptr;
                }
            }
        }
    }

    return StepResult::Going;
}

void TrailStore::reset()
{
    for (size_t i = 0; i < trails.size(); ++i)
    {
        if (made[i])
        {
            trails[i].~Trail();
            new (&trails[i]) Trail();
            made[i] = false;
        }
    }
}

void toggleSmoke(World& world)
{
    std::array<Trail*, 2>& smoke = world.playerSmoke;

    if (smoke[0] == nullptr && smoke[1] == nullptr)
    {
        const std::array<fixed::Vector3s, 2>& offsets = world.game.tables.smokeOffsets;
        const std::array<uint8_t, 2> colours{kSmokeColourA, kSmokeColourB};

        for (size_t i = 0; i < smoke.size(); ++i)
        {
            smoke[i] = world.newTrail();

            if (smoke[i] != nullptr)
            {
                smoke[i]->makeAt(world, &world.player, offsets[i], colours[i], kSmokeWidthShift, kSmokeWidth, 0);
            }
        }

        for (Trail* trail : smoke)
        {
            if (trail != nullptr)
            {
                world.objects.add(*trail);
            }
        }

        return;
    }

    for (Trail*& trail : smoke)
    {
        if (trail != nullptr)
        {
            trail->letGo();
            trail = nullptr;
        }
    }
}

} // namespace reborn::sim
