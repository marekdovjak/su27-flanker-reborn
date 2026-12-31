// An AI aircraft's air combat (.claude/docs/ai.md "An AI aircraft's modes that fight"): the route with its search, the
// target taken or given to a member of its flight, the fight by the pursuit, the guided bodies and the gun, its end.
#include "core/X86.h"
#include "sim/AiAircraft.h"
#include "sim/World.h"

namespace reborn::sim
{

using namespace core;
using namespace core::fixed;
using x86::sub;

namespace
{
constexpr int32_t kSearchPeriod = 0xA0;
constexpr int32_t kFightRange = 0x233; // without a guided body it goes on only nearer than this
constexpr int32_t kFightLowest = 0xE0; // a target lower than it is let go
constexpr int32_t kGunRange = 100;     // nearer: the gun
constexpr int32_t kGunCosine = 0x3F07; // the target this near its nose
constexpr uint32_t kShareClock = 0x7F; // the clock's bits 0: the target shared with a wingman
constexpr int32_t kShareRange = 0x4E2;
constexpr int32_t kShareReach = 384000;     // a wingman farther from the target is not asked
constexpr int32_t kShareNear = 0x1F400;     // one without a guided body only within it
constexpr int32_t kEndManoeuvreTime = 0x10; // the level-off's
constexpr uint8_t kCollidesInFormation = kCollideCellObjects | kCollideTerrain;
} // namespace

void AiAircraft::unlockAltitude()
{
    aiFlags &= ~kAiAltitudeLocked;
    collision.flags = static_cast<uint8_t>(collision.flags & ~kCollidesInFormation);
}

void AiAircraft::lookForTarget(World& world)
{
    SimObject* const found = findTarget(world, nullptr, 0);

    if (found == nullptr)
    {
        return;
    }

    const auto take = [this, &world, found]
    {
        if (chooseGuided(world))
        {
            ++phase;
            target.set(found);
            aiFlags &= ~kAiFollowsTerrain;
        }
    };

    if (tailId == 0)
    {
        take();
        return;
    }

    // From its flight's tail up: the first member without a target that has a guided body gets it; itself takes it too
    // on the way.
    for (Aircraft* member = flightTail(world); member != nullptr; member = member->leader)
    {
        const bool own = member == this;
        const bool asked =
            (member->flightFlags & kFlightJoined) != 0 || (world.version != data::MissionVersion::FM10 && own);

        if (member->targetId != 0 || !asked)
        {
            continue;
        }

        if (own)
        {
            take();

            if (target.get() == found && world.corrections.has(data::Correction::FlightOrders))
            {
                break; // (the original sends a leader above it at the same one too)
            }
        }
        else if (member->chooseGuided(world))
        {
            world.messages.send({id, member->id, kMessageAttack, static_cast<int16_t>(found->id)});
            break;
        }
    }
}

void AiAircraft::shareTarget(World& world)
{
    // The joined wingman nearest to the target that can fight it is sent at it too.
    const SimObject& at = *target.get();
    int32_t nearest = kShareReach;
    const Aircraft* chosen = nullptr;

    for (Aircraft* member = asAircraft(world.objects.find(tailId)); member != nullptr && member != this;
         member = member->leader)
    {
        if ((member->flightFlags & kFlightJoined) == 0)
        {
            continue;
        }

        const Vector3i offset = core::fixed::sub(member->pose.position, at.pose.position);
        const int32_t distance = approxLength3(offset.x, offset.y, offset.z);
        const bool armed = member->chooseGuided(world);

        if ((armed || distance <= kShareNear) && distance < nearest)
        {
            nearest = distance;
            chosen = member;
        }
    }

    if (chosen != nullptr)
    {
        world.messages.send({id, chosen->id, kMessageAttack, static_cast<int16_t>(at.id)});
    }
}

void AiAircraft::fight(World& world)
{
    // No target at all (a tail gunner's search let it go since the last step): the original reads through none and
    // faults; here it ends as a target gone does (ai.md "An AI aircraft's modes that fight": the original's slip).
    if (target.get() == nullptr || (target.get()->flags & kObjectTarget) == 0)
    {
        ++phase;
        return;
    }

    const SimObject& at = *target.get();

    engage(world, at);

    const bool armed = stations.selectedWeapon >= 0;

    if ((targetRange >= kFightRange && !armed) || at.pose.position.y <= kFightLowest)
    {
        phase = kCombatEnd;
        return;
    }

    if (targetRange < kGunRange)
    {
        aiFlags |= kAiInFormation;

        if (targetCos > kGunCosine && aspectCos > 0)
        {
            fireGun(world);
        }
    }
    else if (!armed)
    {
        aiFlags |= kAiInFormation;
    }
    else
    {
        aiFlags &= ~kAiInFormation;
        lockAndLaunch(world);
    }

    if ((world.clock & kShareClock) == 0 && targetRange < kShareRange && leader == nullptr && tailId != 0)
    {
        shareTarget(world);
    }

    // Its guided body's flight counted down; over, the fight begins anew the step after.
    if (missileTime > 0)
    {
        missileTime = sub(missileTime, 1);

        if (missileTime == 0)
        {
            missileTime = -1;
        }
    }
    else if (missileTime < 0)
    {
        missileTime = 0;
        --phase;
    }
}

int32_t AiAircraft::modeAirCombat(World& world)
{
    switch (phase)
    {
    case kCombatRoute:
        if (modeRoute(world) == -1)
        {
            return -1;
        }

        searchIn = sub(searchIn, 1);

        if (searchIn < 1)
        {
            lookForTarget(world);
            searchIn = kSearchPeriod;
        }

        return 0;

    case kCombatBegin:
        unlockAltitude();
        chooseGuided(world);
        manoeuvreTime = 0;
        ++phase;
        targetId = target.id();
        [[fallthrough]];

    case kCombatFight:
        fight(world);
        break;

    case kCombatEnd:
        lockTime = 0;
        target.set(nullptr);
        targetId = 0;
        ++phase;

        if (world.version < data::MissionVersion::FM12)
        {
            // A waypoint back: the end of this mode goes on to it again.
            --waypoint;
            aiFlags = (aiFlags | kAiBusy) & ~kAiOffRoute;
        }

        manoeuvre = kManoeuvreLevelOff;
        manoeuvreTime = kEndManoeuvreTime;
        world.messages.send({id, topLeader()->id, kMessageFree, static_cast<int16_t>(id)});
        break;

    default:
        break;
    }

    return pursue(world, target.get()) != 0 && phase == kCombatOver ? -1 : 0;
}

} // namespace reborn::sim
