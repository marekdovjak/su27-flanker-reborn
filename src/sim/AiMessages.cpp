// The messages an AI aircraft answers (.claude/docs/sim.md "AI aircraft", ai.md "An AI aircraft's modes that fight"):
// its flight's orders, a lock, a sight or a hit answered by itself or handed to its flight (in the air or on the
// ground), an attack ordered, a member of its flight free again, a radar's beam on an anti-radar route.
#include "core/X86.h"
#include "sim/AiAircraft.h"
#include "sim/EjectionSeat.h"
#include "sim/GameData.h"
#include "sim/Hits.h"
#include "sim/Sensors.h"
#include "sim/World.h"

namespace reborn::sim
{

using namespace core;
using namespace core::fixed;
using x86::add;

namespace
{
constexpr uint32_t kTypeEjects = 0x10; // its pilot ejects when it is destroyed
constexpr uint32_t kTypeClass = 0xF;
constexpr uint32_t kFirstFighterClass = 4;   // the classes below it answer no attack
constexpr uint32_t kTaskNotSighted = 0x2000; // the group's task that does not answer the player's sight
constexpr int32_t kFightNear = 0x1F400;      // without a guided body, an enemy is fought only within it
constexpr int32_t kFreeReach = 320000;       // the enemies a member free again is sent at
constexpr int32_t kLeadersTargetNear = 0x1B580;
constexpr int32_t kDecoysFirst = 0x20;
constexpr int32_t kDecoysLaunched = 0x30;

int32_t distanceBetween(const SimObject& a, const SimObject& b)
{
    const Vector3i offset = core::fixed::sub(a.pose.position, b.pose.position);

    return approxLength3(offset.x, offset.y, offset.z);
}
} // namespace

AiAircraft* aiAircraft(const World& world, SimObject* object)
{
    Aircraft* const aircraft = asAircraft(object);
    const bool other = aircraft == nullptr || aircraft == &world.player || aircraft->remoteAircraft() != nullptr;

    return other ? nullptr : static_cast<AiAircraft*>(aircraft);
}

bool Aircraft::isEnemyInTheAir(const SimObject& object) const
{
    constexpr uint32_t kSeen = uint32_t{kObjectSeenByRadar} | kObjectTarget | kObjectAircraft;
    constexpr int32_t kLowest = 0x1E0;

    return object.side != side && (object.flags & kSeen) == kSeen && object.pose.position.y >= kLowest;
}

void Aircraft::freeWingman(World& world, uint16_t memberId)
{
    Aircraft* const member = asAircraft(world.objects.find(memberId));

    if (member == nullptr || (member->flightFlags & kFlightFree) != 0)
    {
        return;
    }

    Aircraft* const top = topLeader();
    const Aircraft* const tail = flightTail(world);

    if (top == member)
    {
        return;
    }

    const auto attack = [this, &world, member](uint16_t object)
    { world.messages.send({id, member->id, kMessageAttack, static_cast<int16_t>(object)}); };

    // The choice before it made again, in this aircraft's stations. For the member's own choice the original does so
    // too, though it is the member's stations that chose; corrected in those.
    const auto chooseOwn = [this, &world](int32_t weapon)
    {
        if (weapon >= 0)
        {
            const data::SimTables& tables = world.game.tables;

            stations.choose(weapon, static_cast<size_t>(tables.aircraftTypes[typeIndex].stationCount), tables);
        }
    };

    const auto chooseMembers = [&world, member, &chooseOwn](int32_t weapon)
    {
        if (!world.corrections.has(data::Correction::WingmanWeapon))
        {
            chooseOwn(weapon);
        }
        else if (weapon >= 0)
        {
            const data::SimTables& tables = world.game.tables;
            const size_t count = static_cast<size_t>(tables.aircraftTypes[member->typeIndex].stationCount);

            member->stations.choose(weapon, count, tables);
        }
    };

    bool back = true; // back to its place, past the leaders let go before it
    const SimObject* nearest = nullptr;
    int32_t distance = kFreeReach;

    if (world.version == data::MissionVersion::FM10)
    {
        if (top == &world.player || top->targetId == 0)
        {
            for (const SimObject* object = world.objects.first(); object != nullptr; object = object->next())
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

            if (nearest != nullptr)
            {
                const int32_t membersChoice = member->stations.selectedWeapon;
                const int32_t ownChoice = stations.selectedWeapon;

                if (chooseGuided(world) || distance < kFightNear)
                {
                    chooseOwn(ownChoice);
                    attack(nearest->id);

                    return;
                }

                chooseMembers(membersChoice);
            }
        }
        else
        {
            // Near its leader, which has a target: sent at the same.
            back = false;

            const SimObject* const at =
                distanceBetween(*member, *top) < kFreeReach ? world.objects.find(top->targetId) : nullptr;

            if (at != nullptr && (at->flags & kObjectMoving) != 0)
            {
                const int32_t away = distanceBetween(*at, *member);

                if (member->chooseGuided(world) || away <= kLeadersTargetNear)
                {
                    attack(top->targetId);
                    return;
                }
            }
        }
    }
    else
    {
        const int32_t membersChoice = member->stations.selectedWeapon;

        if (membersChoice >= 0 &&
            (world.game.tables.weaponTypes[static_cast<size_t>(membersChoice)].kind & Stations::kFamilyAtAircraft) != 0)
        {
            // The nearest that no member has as its target; none such: the nearest.
            bool untaken = false;

            for (const SimObject* object = world.objects.first(); object != nullptr; object = object->next())
            {
                if ((object->flags & kObjectMoving) == 0 || !isEnemyInTheAir(*object))
                {
                    continue;
                }

                Vector3s direction{};
                const int32_t away = directionTo(direction, object->pose.position, member->pose.position);
                const bool taken = memberTargeting(world, object->id) != nullptr;

                if (untaken && taken)
                {
                    continue;
                }

                const bool first = !untaken && !taken && away < kFreeReach;

                if (first || away < distance)
                {
                    untaken = untaken || first;
                    distance = away;
                    nearest = object;
                }
            }

            if (nearest != nullptr)
            {
                if (member->chooseGuided(world) || distance < kFightNear)
                {
                    attack(nearest->id);
                    return;
                }

                chooseMembers(membersChoice);
            }
        }

        back = (top->flags & kObjectPlayer) != 0 || top->targetId == 0;
    }

    if (back)
    {
        for (Aircraft* before = member->leader;
             before != nullptr && before != top && (before->flightFlags & kFlightFree) != 0; before = member->leader)
        {
            member->leader = before->leader;
            before->leader = member;

            if (tail == member)
            {
                top->tailId = before->id;
            }
        }
    }

    world.messages.send({id, member->id, kMessageRejoin, 0});
}

bool AiAircraft::handToWingman(World& world, uint16_t attacker)
{
    if ((flightFlags & kFlightCanLead) == 0 || leader != nullptr)
    {
        return false;
    }

    const Aircraft* const follower = wingman(world);

    if (follower == nullptr)
    {
        return false;
    }

    world.messages.send({attacker, follower->id, kMessageHandedOn, 0});

    return true;
}

void AiAircraft::answerForFlight(World& world, const Message& message, SimObject& attacker)
{
    // Asked from the wingman attacked when this is the top leader, else from itself.
    AiAircraft* const first = topLeader() == this ? aiAircraft(world, world.objects.find(message.to)) : this;

    if (first == nullptr || attacker.side == side || attacker.health <= 0)
    {
        return;
    }

    const Aircraft* const other = memberTargeting(world, attacker.id);

    if ((attacker.flags & kObjectMoving) == 0)
    {
        answerOnGround(world, message, attacker, *first, other != nullptr);
        return;
    }

    const SimObject* const found = first->findTarget(world, &attacker, message.kind);

    if (found == nullptr)
    {
        return;
    }

    // Down the wingmen, then up the leaders: the first with a guided body is sent at it and ends the way, each before
    // it near enough too. One of the flight at it already: only the first is asked.
    AiAircraft* member = first;

    for (int32_t way = 0; way < 2; ++way)
    {
        while (member != nullptr)
        {
            if (other != nullptr && member != first)
            {
                return;
            }

            if ((member->flightFlags & kFlightJoined) != 0)
            {
                const int32_t distance = distanceBetween(*found, *member);
                const bool armed = member->chooseGuided(world);

                if (armed || distance < kFightNear)
                {
                    world.messages.send({id, member->id, kMessageAttack, static_cast<int16_t>(found->id)});
                }

                if (armed)
                {
                    break;
                }
            }

            member = aiAircraft(world, way == 0 ? member->wingman(world) : member->leader);
        }

        // (One handed on goes on from where the first way ended: so its leaders are never asked; corrected, they are.)
        if (message.kind != kMessageHandedOn || world.corrections.has(data::Correction::FlightOrders))
        {
            member = first;
        }
    }
}

void AiAircraft::answerOnGround(World& world, const Message& message, SimObject& attacker, AiAircraft& first,
                                bool taken)
{
    if (taken)
    {
        return;
    }

    // Down the wingmen, then up the leaders (one handed on: on from where the first way ended, which is none): the
    // first free to attack the ground with a guided body at radars takes it (the tail of a flight's chain is ordered
    // to), each before it without one attacks the ground no more.
    AiAircraft* member = &first;

    for (int32_t way = 0; way < 2; ++way)
    {
        for (; member != nullptr; member = aiAircraft(world, way == 0 ? member->wingman(world) : member->leader))
        {
            if ((member->aiFlags & kAiOffRoute) != 0 || (member->aiFlags & kAiCanAttackGround) == 0)
            {
                continue;
            }

            if (member->chooseGuided(world, Stations::kFamilyAtRadars))
            {
                if (member->tailId == 0)
                {
                    world.messages.send({id, member->id, kMessageAttack, static_cast<int16_t>(attacker.id)});
                }
                else
                {
                    member->attackGround(world, attacker);
                }

                return;
            }

            member->aiFlags &= ~kAiCanAttackGround;
        }

        if (message.kind != kMessageHandedOn || world.corrections.has(data::Correction::FlightOrders))
        {
            member = &first;
        }
    }
}

void AiAircraft::answerAttack(World& world, SimObject& attacker, int32_t why)
{
    const data::AircraftTypeData& type = world.game.tables.aircraftTypes[typeIndex];

    if (fuel == 0 || (type.flags & kTypeClass) < kFirstFighterClass || attacker.side == side)
    {
        return;
    }

    if ((attacker.flags & kObjectMoving) == 0)
    {
        // One on the ground attacked when it can, else a leader hands it to its wingman.
        if ((aiFlags & kAiCanAttackGround) != 0)
        {
            attackGround(world, attacker);
            return;
        }

        if ((flightFlags & kFlightCanLead) == 0 || leader != nullptr || memberTargeting(world, attacker.id) != nullptr)
        {
            return;
        }

        if (const Aircraft* const follower = wingman(world); follower != nullptr)
        {
            world.messages.send({attacker.id, follower->id, kMessageHandedOn, 0});
        }

        return;
    }

    // It takes a new target when it has none, or another computer's aircraft of a lower class than this one's and no
    // guided body of its own long on its way.
    bool takes = target.get() == nullptr;

    if (!takes)
    {
        const AiAircraft* const current = aiAircraft(world, target.get());
        const AiAircraft* const other = aiAircraft(world, &attacker);
        const auto classOf = [&world](const AiAircraft& aircraft)
        { return world.game.tables.aircraftTypes[aircraft.typeIndex].flags & kTypeClass; };

        takes = current != nullptr && other != nullptr && classOf(*current) < classOf(*other) &&
                missileTime <= reactionTime;
    }

    if (!takes)
    {
        if ((flightFlags & kFlightCanLead) != 0 && leader == nullptr && memberTargeting(world, attacker.id) == nullptr)
        {
            if (const SimObject* const found = findTarget(world, &attacker, why); found != nullptr)
            {
                handToWingman(world, found->id);
            }
        }

        return;
    }

    const int32_t before = stations.selectedWeapon;
    SimObject* const found = findTarget(world, &attacker, why);

    if (found == nullptr)
    {
        if (before >= 0)
        {
            stations.choose(before, static_cast<size_t>(type.stationCount), world.game.tables);
        }

        return;
    }

    if (!chooseGuided(world) && distanceBetween(*found, *this) >= kFightNear)
    {
        handToWingman(world, found->id);
        return;
    }

    target.set(found);

    if ((aiFlags & kAiOffRoute) == 0)
    {
        keepShots();
    }

    resetMode(world);
    phase = kCombatBegin;
    mode = kAiAirCombat;
    flightFlags = static_cast<uint16_t>(flightFlags & ~kFlightJoined);
    aiFlags |= kAiOffRoute;
}

void AiAircraft::receive(World& world, const Message& message)
{
    const data::AircraftTypeData& type = world.game.tables.aircraftTypes[typeIndex];
    SimObject* sender = world.objects.find(message.from);

    if ((flightFlags & kFlightJoined) != 0)
    {
        Aircraft* const first = topLeader();

        switch (message.kind)
        {
        case kMessageLocked:
        case kMessageTracked:
        case kMessageDamaged:
        case kMessageSighted:
            // A wingman in formation passes it to its top leader, in the air only. (A top leader is never joined
            // itself: the original would call itself without end.)
            if (first != this && type.groundHeight < pose.position.y)
            {
                first->receive(world, message);
            }

            return;

        case kMessageLaunched:
            // The player leading it is told of a launch at it too.
            if (first == &world.player)
            {
                first->receive(world, message);
            }

            break;

        default:
            break;
        }
    }

    switch (message.kind)
    {
    case kMessageDamaged:
        // The one that hit it is not named: the nearest enemy.
        sender = findTarget(world, nullptr, kMessageDamaged);
        [[fallthrough]];

    case kMessageLocked:
    case kMessageTracked:
    case kMessageSighted:
        // The oldest files' aircraft answers by chance: the draw is made whatever it then does.
        if (world.version == data::MissionVersion::FM10 &&
            static_cast<int16_t>(world.random.draw(static_cast<int16_t>(skillShift + 1))) != 0)
        {
            return;
        }

        [[fallthrough]];

    case kMessageHandedOn:
        if (sender == nullptr || (message.kind == kMessageSighted && (taskMask & kTaskNotSighted) != 0))
        {
            return;
        }

        if (message.to != id || message.kind == kMessageHandedOn)
        {
            answerForFlight(world, message, *sender);
        }
        else if ((aiFlags & kAiBusy) == 0)
        {
            answerAttack(world, *sender, message.kind);
        }

        return;

    case kMessageLaunched:
        if ((flags & kObjectTarget) == 0)
        {
            return;
        }

        if (world.version > data::MissionVersion::FM11)
        {
            if (SimObject* const body = world.objects.find(static_cast<uint16_t>(message.arg)); body != nullptr)
            {
                evade(world, *body);
            }
        }
        else
        {
            // Up to FM11 it only drops decoys.
            decoyIn = add(static_cast<int32_t>(static_cast<uint16_t>(
                              world.random.draw(static_cast<int16_t>(reactionTime + kDecoysLaunched)))),
                          kDecoysFirst);
        }

        return;

    case kMessageDefend:
        defendAgainst(world, world.objects.find(static_cast<uint16_t>(message.arg)));
        return;

    case kMessageAttack:
    {
        SimObject* const at = world.objects.find(static_cast<uint16_t>(message.arg));

        if (at == nullptr || (flightFlags & kFlightOrderAttack) != 0)
        {
            radioSay(world, *this, kCallNo);
            return;
        }

        radioSay(world, *this, mode == kAiFormation ? kCallYes : kCallSighted);

        // The formation broken off first; then its target (modeFormation).
        flightFlags = static_cast<uint16_t>(flightFlags | kFlightOrderAttack);
        resetMode(world);
        mode = kAiFormation;
        slowIn = 0;
        phase = kFormationBreak;

        if ((at->flags & kObjectMoving) == 0)
        {
            target.set(at);
            aiFlags |= kAiOffRoute | kAiBusy;
            targetId = at->id;

            return;
        }

        target.set(findTarget(world, at, kMessageAttack));

        return;
    }

    case kMessageFree:
        freeWingman(world, static_cast<uint16_t>(message.arg));
        return;

    case kMessageRejoin:
    {
        const uint16_t orders = flightFlags;

        if ((orders & kFlightJoined) != 0)
        {
            radioSay(world, *this, (orders & (kFlightOrderRoute | kFlightOrderAttack)) != 0 ? kCallNo : kCallYes);
            return;
        }

        if ((orders & kFlightClose) != 0 || ((orders & kFlightFree) == 0 && target.get() != nullptr))
        {
            radioSay(world, *this, kCallNo);
            return;
        }

        if (type.groundHeight < pose.position.y)
        {
            radioSay(world, *this, kCallRejoining);
            resetMode(world);

            const uint16_t joined = static_cast<uint16_t>(flightFlags | kFlightJoined);

            flightFlags = joined;
            aiFlags |= kAiBusy | kAiInFormation;
            mode = kAiFormation;
            flightFlags = static_cast<uint16_t>(joined & ~kFlightFree);
        }

        aiFlags &= ~kAiOffRoute;

        return;
    }

    case kMessageEmission:
        // On an anti-radar route, a radar of the other side on the ground that lights it is attacked.
        if (mode == kAiAntiRadar && sender != nullptr && (aiFlags & kAiCanAttackGround) != 0 &&
            (sender->flags & kObjectOnGround) != 0 && sender->side != side)
        {
            attackGround(world, *sender);
        }

        return;

    case kMessageDestroyed:
        // It falls: no target of the mission any more, no decoys, its last point the destroyed mode's, the flight on
        // without it, its target's claim let go. The pilot of a type that ejects leaves.
        flags &= ~kDestroyedClears;
        radioSay(world, *this, kCallEjecting);

        if ((type.flags & kTypeEjects) != 0)
        {
            flightFlags = static_cast<uint16_t>(flightFlags | kFlightPilotOut);
            pilotOutToSend = true;
            ejectSeat(world, *this);
        }

        decoyIn = 0;
        dropTarget(world, 0);
        setWaypoint(world, kAiPointDestroyed);
        leaveFlight(world);

        return;

    case kMessageCloseFormation:
        radioSay(world, *this, kCallYes);
        flightFlags = static_cast<uint16_t>(flightFlags ^ kFlightClose);

        return;

    case kMessageTakeTheLead:
    {
        Aircraft* oldLeader = leader;

        if (oldLeader == nullptr)
        {
            return;
        }

        oldLeader->detach(world, 0);

        if (leader != nullptr || mode != kAiFormation)
        {
            return;
        }

        // Alone in formation: on along the route from its leader's waypoint (on the ground fast enough it is
        // destroyed).
        int16_t first = 1;

        if (pose.position.y <= type.groundHeight)
        {
            if (indicatedSpeed < type.ai.minSpeed)
            {
                first = 0;
            }
            else
            {
                world.messages.send({id, id, kMessageDestroyed, 0});
            }
        }

        const int16_t next = oldLeader->waypoint;

        if (first > next)
        {
            waypoint = first;
        }
        else
        {
            int32_t last = waypointCount - 1;

            if (last >= next)
            {
                last = next;
            }

            waypoint = static_cast<int16_t>(last);
        }

        setWaypoint(world, route[waypoint].kind);

        return;
    }

    case kMessageLeaderLanded:
        // (Without a leader the original faults here: a wingman is told only by its leader.)
        if (leader != nullptr)
        {
            leader->detach(world, 0);
        }

        if (mode == kAiFormation && type.groundHeight < pose.position.y)
        {
            // Flying: to its own landing.
            waypoint = static_cast<int16_t>(waypointCount - 1);
            detach(world, 0);
            setWaypoint(world, route[waypoint].kind);
        }

        return;

    case kMessageOrderBugout:
        flightFlags = static_cast<uint16_t>(flightFlags | kFlightFree);
        [[fallthrough]];

    case kMessageOrderRoute:
    {
        const uint16_t orders = flightFlags;

        if ((orders & kFlightJoined) == 0 || (orders & (kFlightOrderRoute | kFlightOrderAttack)) != 0)
        {
            radioSay(world, *this, kCallNo);
            return;
        }

        radioSay(world, *this, message.kind == kMessageOrderBugout ? kCallLetGo : kCallYes);
        resetMode(world);
        flightFlags = static_cast<uint16_t>(flightFlags | kFlightOrderRoute);
        phase = kFormationBreak;
        slowIn = 0;

        return;
    }

    default:
        return;
    }
}

} // namespace reborn::sim
