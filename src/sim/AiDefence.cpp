// An AI aircraft against a missile aimed at it (.claude/docs/ai.md "A missile evaded"): whether it breaks off for it,
// the target it drops, the defence flown across the missile's line with its flight parted, back into the fight.
#include "core/Pose.h"
#include "core/X86.h"
#include "sim/AiAircraft.h"
#include "sim/GameData.h"
#include "sim/GuidedBody.h"
#include "sim/Sensors.h"
#include "sim/World.h"

#include <array>

namespace reborn::sim
{

using namespace core;
using namespace core::fixed;
using x86::add;
using x86::mul;
using x86::sub;

namespace
{
constexpr uint32_t kTypeClass = 0xF;
constexpr uint32_t kFirstFighterClass = 4; // the classes below it only turn away

constexpr int32_t kFlightNear = 16000; // a leader or a wingman nearer is told, and parted from
constexpr int32_t kKeptNear = 0x27100; // an aircraft this near as its target is fought on
constexpr int32_t kAttackBegun = 3;    // the rockets' mode from this phase on is not left
constexpr int32_t kDecoysFirst = 0x20;
constexpr int32_t kDecoysTurning = 0x10; // the draws of the time to its decoys: more than its reaction time
constexpr int32_t kDecoysDefending = 0x20;
constexpr int32_t kTurnAwayTime = 0xA0;
constexpr int32_t kDefenceTime = 0x140;
constexpr int32_t kFlightPartsAt = 0x136; // the defence's time left at which its flight is split
constexpr int32_t kLevelOffTime = 0x10;
constexpr uint32_t kTargetedClock = 0x3F; // the clock's bits 0: a missile gone astray let go
constexpr int32_t kNextTargetReach = 320000;

enum DefencePhase : int32_t
{
    kDefenceBegin = 1,
    kDefenceFlown = 2,
    kDefenceNext = 3,
    kDefenceEnd = 4,
    kDefenceOver = 5,
};

bool isAlive(const SimObject* object)
{
    return object != nullptr && (object->flags & kObjectAlive) != 0;
}

// A missile on its way to an aircraft.
bool goesForAircraft(const SimObject& object)
{
    if (!object.isMissile())
    {
        return false;
    }

    const SimObject* const at = static_cast<const GuidedBody&>(object).target.get();

    return at != nullptr && (at->flags & kObjectAircraft) != 0;
}
} // namespace

void AiAircraft::drawDecoys(World& world, int32_t more)
{
    if (decoyIn == 0)
    {
        const int16_t range = static_cast<int16_t>(add(reactionTime, more));

        decoyIn = int32_t{static_cast<uint16_t>(world.random.draw(range))} + kDecoysFirst;
    }
}

void AiAircraft::evade(World& world, SimObject& body)
{
    if (leader != nullptr)
    {
        const Vector3i apart = core::fixed::sub(pose.position, leader->pose.position);

        if (approxLength3(apart.x, apart.y, apart.z) < kFlightNear)
        {
            // Its near leader's to answer.
            world.messages.send({id, leader->id, kMessageLaunched, static_cast<int16_t>(body.id)});

            return;
        }
    }

    const bool latest = world.version > data::MissionVersion::FM12;
    const bool busy = (aiFlags & kAiBusy) != 0 && mode != kAiFormation;

    if (!latest)
    {
        if (mode == kAiMissileDefence || busy)
        {
            return;
        }
    }
    else if (busy && (mode != kAiRockets || (missileTime == 0 && phase >= kAttackBegun)))
    {
        threat.set(&body);
    }

    const SimObject* const at = target.get();

    if (at != nullptr && (at->flags & kObjectMoving) != 0)
    {
        const Vector3i apart = core::fixed::sub(at->pose.position, pose.position);

        if (missileTime != 0 || approxLength3(apart.x, apart.y, apart.z) <= kKeptNear)
        {
            return;
        }
    }
    else if (at != nullptr)
    {
        // An attack on one that shoots goes on with nothing of its own on the way; from FM15 on the missile is kept
        // in mind (the rockets' only with a lock).
        if ((at->flags & kObjectSteps) != 0 && missileTime == 0 && (!latest || mode != kAiRockets || lockTime != 0))
        {
            if (latest)
            {
                threat.set(&body);
            }

            return;
        }

        dropTarget(world, 0);
    }

    world.messages.send({id, id, kMessageDefend, static_cast<int16_t>(body.id)});
}

void AiAircraft::defendAgainst(World& world, SimObject* body)
{
    if ((aiFlags & kAiOffRoute) == 0 && waypoint != 0)
    {
        keepShots();
    }

    resetMode(world);
    mode = kAiMissileDefence;
    aiFlags |= kAiOffRoute | kAiBusy;
    target2.set(body);
    target.set(nullptr);
    targetId = 0;
}

void AiAircraft::watchThreat(World& world)
{
    SimObject* const body = threat.get();

    if (body == nullptr)
    {
        return;
    }

    if (isAlive(body) && goesForAircraft(*body))
    {
        evade(world, *body);

        if (target2.get() != threat.get())
        {
            drawDecoys(world, kDecoysDefending);
            return;
        }
    }

    threat.set(nullptr);
}

void AiAircraft::beginDefence(World& world)
{
    const auto near = [this](const Aircraft* other)
    {
        if (other == nullptr)
        {
            return false;
        }

        const Vector3i apart = core::fixed::sub(other->pose.position, pose.position);
        const int32_t distance = approxLength3(apart.x, apart.y, apart.z);

        return distance != 0 && distance < kFlightNear;
    };

    const Aircraft* const follower = wingman(world);
    const bool nearLeader = near(leader);
    const bool nearWingman = near(follower);

    if (!nearLeader && !nearWingman)
    {
        // Alone: by chance, the less skilled of more kinds.
        switch (static_cast<uint16_t>(world.random.draw(static_cast<int16_t>(skillShift + 3))))
        {
        case 0:
            manoeuvre = kManoeuvreBeamNoseSide;
            break;
        case 1:
            manoeuvre = kManoeuvreBeamLevelB;
            break;
        case 2:
            manoeuvre = kManoeuvreBeamLevelA;
            break;
        default:
            manoeuvre = kManoeuvreBeamPure;
            break;
        }
    }
    else
    {
        // Beside one of its flight: apart from it, each place in the flight to its own side; its wingman told.
        flightFlags = static_cast<uint16_t>(flightFlags & ~(kFlightJoined | kFlightGlued));

        if (nearWingman)
        {
            tellWingman(world, kMessageDefend, static_cast<int16_t>(target2.id()));
        }

        constexpr int32_t kPlaces = 4;
        constexpr std::array<int32_t, kPlaces> kFromBehind{kManoeuvreBeamLevelA, kManoeuvreBeamClimbA,
                                                           kManoeuvreBeamClimbB, kManoeuvreBeamLevelB};
        constexpr std::array<int32_t, kPlaces> kFromAhead{kManoeuvreBeamLevelB, kManoeuvreBeamClimbB,
                                                          kManoeuvreBeamClimbA, kManoeuvreBeamLevelA};
        int32_t place = flightPosition() - 1;

        if (world.corrections.has(data::Correction::FlightOrders))
        {
            place &= kPlaces - 1; // (one beyond the fourth keeps the manoeuvre it had; corrected, the four again)
        }

        if (place < kPlaces)
        {
            manoeuvre = (targetCos > 0 ? kFromAhead : kFromBehind)[static_cast<size_t>(place)];
        }
    }

    wantedSpeed = world.game.tables.aircraftTypes[typeIndex].ai.cornerSpeed;
    manoeuvreTime = kDefenceTime;
}

void AiAircraft::partFlight(World& world)
{
    Aircraft* const top = topLeader();
    Aircraft* const follower = wingman(world);
    Aircraft* const tail = flightTail(world);

    if (follower == nullptr)
    {
        return;
    }

    if (top == this)
    {
        // The lead to its wingman, itself behind the flight's tail.
        follower->leader = nullptr;
        follower->tailId = id;

        const int32_t last = sub(int32_t{waypointCount}, 1);

        follower->waypoint =
            waypoint < 1 ? int16_t{1} : static_cast<int16_t>(last < waypoint ? last : int32_t{waypoint});

        AiAircraft* const own = aiAircraft(world, follower);

        if (own != nullptr && own->mode == kAiFormation)
        {
            own->setWaypoint(world, route[own->waypoint].kind);
        }

        follower->flightFlags = static_cast<uint16_t>(follower->flightFlags & ~kFlightJoined);
        leader = tail;

        return;
    }

    if (tail == this)
    {
        return;
    }

    top->tailId = id;
    follower->leader = leader;
    leader = tail;
}

void AiAircraft::defendNext(World& world)
{
    // The nearest enemy in the air fought next; none: the end.
    SimObject* nearest = nullptr;
    int32_t distance = kNextTargetReach;

    for (SimObject* object = world.objects.first(); object != nullptr; object = object->next())
    {
        if ((object->flags & kObjectMoving) == 0 || !isEnemyInTheAir(*object))
        {
            continue;
        }

        Vector3s direction{};
        const int32_t away = directionTo(direction, object->pose.position, pose.position);

        if (away < distance)
        {
            distance = away;
            nearest = object;
        }
    }

    if (nearest == nullptr)
    {
        ++phase;
        return;
    }

    target.set(nearest);
    resetMode(world);
    phase = kCombatBegin;
    mode = kAiAirCombat;
    flightFlags = static_cast<uint16_t>(flightFlags & ~kFlightJoined);
    aiFlags = (aiFlags | kAiOffRoute) & ~kAiBusy;
    findTarget(world, nearest, kMessageAttack); // (its radar's mode)
}

int32_t AiAircraft::modeDefence(World& world)
{
    const SimObject* const body = target2.get();

    if ((world.game.tables.aircraftTypes[typeIndex].flags & kTypeClass) < kFirstFighterClass)
    {
        // The large ones turn away from it, level.
        if (!isAlive(body))
        {
            return -1;
        }

        const Vector3i& own = pose.position;
        const Vector3i& from = body->pose.position;
        const Vector3i away{sub(mul(own.x, 17), mul(from.x, 16)), own.y, sub(mul(own.z, 17), mul(from.z, 16))};

        manoeuvreTime = kTurnAwayTime;
        drawDecoys(world, kDecoysTurning);

        return turnTo(world, away) == 0 ? 0 : -1;
    }

    switch (phase)
    {
    case kDefenceBegin:
        if (isAlive(body))
        {
            measureAspect(*body);

            if (manoeuvreTime <= 0)
            {
                beginDefence(world);
            }

            ++phase;
        }

        break;

    case kDefenceFlown:
        if (!isAlive(body) || (!goesForAircraft(*body) && (world.clock & kTargetedClock) == 0))
        {
            ++phase;
            break;
        }

        measureAspect(*body);
        drawDecoys(world, kDecoysDefending);

        if (manoeuvreTime <= 0)
        {
            manoeuvre = manoeuvre == kManoeuvreStraightAway ? kManoeuvreBeamPure : kManoeuvreStraightAway;
            manoeuvreTime = kDefenceTime;
        }
        else if (manoeuvreTime == kFlightPartsAt)
        {
            partFlight(world);
        }

        break;

    case kDefenceNext:
        defendNext(world);
        break;

    case kDefenceEnd:
        target2.set(nullptr);
        ++phase;
        aiFlags |= kAiOffRoute;
        decoyIn = 0;
        manoeuvre = kManoeuvreLevelOff;
        manoeuvreTime = kLevelOffTime;
        world.messages.send({id, topLeader()->id, kMessageFree, static_cast<int16_t>(id)});
        break;

    default:
        break;
    }

    return pursue(world, target2.get()) != 0 && phase == kDefenceOver ? -1 : 0;
}

} // namespace reborn::sim
