// An AI aircraft's target and weapons (.claude/docs/ai.md "An AI aircraft's target and weapons"): the search for a
// target and the answer to an attacker, its radar's modes and lock, the guided body launched at an aircraft, the gun.
#include "core/Pose.h"
#include "core/X86.h"
#include "sim/AiAircraft.h"
#include "sim/GameData.h"
#include "sim/GunLead.h"
#include "sim/Sensors.h"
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
// The aircraft types' flags.
constexpr uint32_t kTypeTailGunner = 0x40;
constexpr uint32_t kTypeCloseMode = 0x200; // its radar's mode near by is the third, else the fourth

// The radars' kinds that have a mode of their own far off (AircraftAiData::radarKind).
constexpr uint16_t kRadarFirst = 0x2001;
constexpr uint16_t kRadarSecond = 0x1001;
constexpr uint16_t kRadarWarningKind = 0xF; // a radar's kind's part the radar warning shows

// The radar's modes (SimTables::aiRadarModes).
constexpr size_t kModeFirst = 0;
constexpr size_t kModeSecond = 1;
constexpr size_t kModeOther = 2;
constexpr size_t kModeClose = 3;
constexpr size_t kModeCloseOther = 4;
constexpr size_t kModeEyes = 5;

// The search.
constexpr int32_t kSideCosine = 0x2923;       // less than it off the nose: beside or behind
constexpr int32_t kSideReach = 480000;        // seen there only within it
constexpr int32_t kSearchReach = 800000;      // 25 km
constexpr int32_t kWatchReach = 3200000;      // the tasks that watch the sky, with its side's contacts
constexpr int32_t kWatchReachBlind = 2240000; // and without
constexpr int32_t kHitReachBlind = 320000;    // a hit taken without contacts
constexpr uint32_t kTasksWatch = 0x18;        // intercept, ground alert

// The answer to an attacker.
constexpr int32_t kAnswerReach = 384000;
constexpr int32_t kAnswerReachHanded = 64000; // more for one handed on
constexpr int32_t kAnswerReachTracked = 128000;
constexpr int32_t kAnswerReachPlayer = 160000; // more for the player (its flag)

constexpr int32_t kTailGunnerReach = 32000;
constexpr int32_t kTailGunnerWait = 0xA0;
constexpr int32_t kModeFarDistance = 0x4E200; // farther, the radar's own mode
constexpr int32_t kModeFarRange = 0x4E2;      // the same as a range

// The lock.
constexpr int32_t kLockSteps = 0x18;
constexpr int32_t kSlowTarget = 0x28;
constexpr int32_t kLockNearest = 0x32;
constexpr int32_t kBeamCosine = 0x3FF6; // the player this near the line to the target is in the beam too
constexpr int32_t kLaunchLock = 0x20;   // a lock older than it launches
constexpr int32_t kLeastClosing = 200;
constexpr int32_t kClosingLoss = 150;
constexpr int32_t kShortestFlight = 0x70;
constexpr int32_t kLongestFlight = 0x3C0;

constexpr int32_t kShellSteps = 0x50;
constexpr int32_t kTurretBehind = -0x2924; // a target nearer the nose than this cosine: the turret straight back

int16_t lowWord(int32_t value)
{
    return static_cast<int16_t>(value);
}

int32_t quotient(int32_t a, int32_t b)
{
    return x86::idiv(x86::Dividend<int32_t>{a}, b).quotient;
}

bool knownTo(const SimObject& object, uint8_t side)
{
    return (object.reportedTo & (1u << (side & 7))) != 0;
}

// The radar's own mode, far from its target.
size_t farMode(uint16_t radarKind)
{
    if (radarKind == kRadarFirst)
    {
        return kModeFirst;
    }

    return radarKind == kRadarSecond ? kModeSecond : kModeOther;
}

// How far a guided body of the reach `range` gets to a target seen so: nose to nose farther, less what the target runs
// away.
int32_t launchReach(int16_t range, int32_t facing, int32_t rangeRate)
{
    const int32_t quarter = static_cast<int16_t>(range >> 2);

    return sub(sub(mul(quarter, 3), sar(mul(facing, quarter), 14)), rangeRate);
}
} // namespace

SimObject* AiAircraft::nearestTarget(World& world, int32_t why, int32_t& distance)
{
    const data::AircraftTypeData& type = world.game.tables.aircraftTypes[typeIndex];
    int32_t sideReach = kSideReach;

    if (world.version > data::MissionVersion::FM11 && type.ai.radarKind != 0)
    {
        // (The mode's range is a distance >> 8: the original takes it as a distance.)
        sideReach = world.game.tables.aiRadarModes[farMode(type.ai.radarKind)].searchRange;

        if (world.corrections.has(data::Correction::SearchReach))
        {
            sideReach = shl(sideReach, 8);
        }
    }

    const SideContacts* table = world.contacts.peek(side);
    const bool contacts = table != nullptr && table->count != 0;
    int32_t reach = kSearchReach;

    if ((taskMask & kTasksWatch) != 0)
    {
        reach = contacts ? kWatchReach : kWatchReachBlind;
    }

    if (why == kMessageDamaged)
    {
        reach = contacts ? kSearchReach : kHitReachBlind;
    }

    SimObject* nearest = nullptr;

    for (SimObject* object = world.objects.first(); object != nullptr; object = object->next())
    {
        if ((object->flags & kObjectMoving) == 0 || !isEnemyInTheAir(*object) ||
            memberTargeting(world, object->id) != nullptr)
        {
            continue;
        }

        const Vector3i offset = core::fixed::sub(object->pose.position, pose.position);
        const int32_t away = approxLength3(offset.x, offset.y, offset.z);

        if ((type.flags & kTypeTailGunner) == 0 && !contacts)
        {
            Vector3s direction{};

            scaleTo14(offset, direction);
            normalize(direction);

            if (dot14(pose.axes.axis[0], direction) < kSideCosine && sideReach < away)
            {
                continue;
            }
        }

        if (away < reach)
        {
            reach = away;
            nearest = object;
        }
    }

    distance = reach;

    return nearest;
}

SimObject* AiAircraft::findTarget(World& world, SimObject* attacker, int32_t why)
{
    const data::AircraftTypeData& type = world.game.tables.aircraftTypes[typeIndex];
    SimObject* found = attacker;
    int32_t distance = 0;

    if (attacker == nullptr)
    {
        found = nearestTarget(world, why, distance);
    }
    else
    {
        Vector3s direction{};

        distance = directionTo(direction, attacker->pose.position, pose.position);

        if (why != kMessageAttack)
        {
            int32_t reach = kAnswerReachTracked;

            if (why != kMessageTracked)
            {
                reach = kAnswerReach + (why == kMessageHandedOn ? kAnswerReachHanded : 0);
            }

            if ((attacker->flags & kObjectPlayer) != 0)
            {
                reach += kAnswerReachPlayer;
            }

            // Ahead it is up to 16 km farther than behind.
            distance = add(distance, shl(add(dot14(direction, pose.axes.axis[0]), 0x4000), 4));

            if (reach < distance)
            {
                return nullptr;
            }
        }
    }

    if ((type.flags & kTypeTailGunner) != 0)
    {
        // The tail gunner's: near enough at once, else its countdown to the next look (the lock's age, as the original
        // reads it in place of the distance).
        if (distance < kTailGunnerReach)
        {
            radarIn = 0;
            return found;
        }

        const int32_t wait = world.corrections.has(data::Correction::GunnerWait)
                                 ? sar(sub(distance, kTailGunnerReach / 2), 10)
                                 : lockTime;

        radarIn = wait < kTailGunnerWait ? wait : kTailGunnerWait;

        return nullptr;
    }

    if (found != nullptr)
    {
        if (type.ai.radarKind == 0)
        {
            radarMode = kModeEyes;
        }
        else if (distance <= kModeFarDistance)
        {
            radarMode = (type.flags & kTypeCloseMode) != 0 ? kModeClose : kModeCloseOther;
        }
        else
        {
            radarMode = world.version == data::MissionVersion::FM10 ? kModeOther : farMode(type.ai.radarKind);
        }
    }

    return found;
}

void AiAircraft::lockAndLaunch(World& world)
{
    radarIn = sub(radarIn, 1);

    if (radarIn >= 0)
    {
        return;
    }

    const data::AircraftTypeData& type = world.game.tables.aircraftTypes[typeIndex];
    const data::AiRadarMode& radar = world.game.tables.aiRadarModes[radarMode];
    const uint16_t radarKind = type.ai.radarKind;
    const int16_t warning = static_cast<int16_t>(radarKind & kRadarWarningKind);
    const SimObject& at = *target.get();
    const bool seen = (at.flags & kObjectSeenByRadar) != 0;

    if (lockTime == 0)
    {
        radarIn = radar.period;

        if (radar.searchRange > targetRange && seen && radar.searchCosine < targetCos && at.speed > kSlowTarget &&
            lineOfSight(world, pose.position, at.pose.position))
        {
            if (radar.trackRange > targetRange)
            {
                // Within the track's range: locked, the less skilled by chance.
                if (static_cast<uint16_t>(world.random.draw(lowWord(skillShift + 1))) == 0)
                {
                    lockTime = add(lockTime, 1);
                }
            }
            else if (radarKind != 0 && !knownTo(at, side))
            {
                world.messages.send({id, at.id, kMessageSearched, 0});
            }

            return;
        }

        // Not seen: the mode for its range.
        if (radarKind == 0)
        {
            return;
        }

        if (targetRange > kModeFarRange)
        {
            radarMode = world.version > data::MissionVersion::FM11 ? farMode(radarKind) : kModeOther;
        }
        else
        {
            radarMode = (type.flags & kTypeCloseMode) != 0 ? kModeClose : kModeCloseOther;
        }

        return;
    }

    lockTime = add(lockTime, kLockSteps);
    radarIn = kLockSteps;

    if (radar.trackRange < targetRange || radar.trackCosine > targetCos || targetRange < kLockNearest || !seen ||
        at.speed < kSlowTarget || !lineOfSight(world, pose.position, at.pose.position))
    {
        lockTime = 0;
        world.messages.send({id, at.id, kMessageGuidanceLost, 0});
    }
    else if (radarKind != 0)
    {
        const PlayerAircraft& player = world.player;

        if ((player.flags & kObjectAlive) != 0 && player.side != side)
        {
            // The player in the beam: warned too.
            Vector3s direction{};
            const int32_t distance = directionTo(direction, player.pose.position, pose.position);

            if (dot14(direction, toPoint) > kBeamCosine && radar.trackRange > sar(distance, 8))
            {
                world.messages.send({id, player.id, kMessageEmission, warning});
            }
        }

        world.messages.send({id, at.id, kMessageLocked, warning});
    }

    if (missileTime != 0 || lockTime <= kLaunchLock)
    {
        return;
    }

    // Launched when the one chosen reaches: of those that do, the one of the shortest reach.
    const auto& types = world.game.weapons.types;
    const data::WeaponType* chosen = &types[static_cast<size_t>(stations.selectedWeapon)];
    const int32_t facing = lowWord(dot14(pose.axes.axis[0], at.pose.axes.axis[0]));

    if (launchReach(chosen->range(), facing, rangeRate) <= targetRange ||
        sub(kLockNearest, sar(rangeRate, 2)) >= targetRange)
    {
        return;
    }

    int32_t from = -1;

    for (int32_t n = 0; n < type.stationCount && n < static_cast<int32_t>(Stations::kCount); ++n)
    {
        const Station& station = stations.station[static_cast<size_t>(n)];

        if (station.weapon < 0 || station.count == 0)
        {
            continue;
        }

        const data::WeaponType& weapon = types[static_cast<size_t>(station.weapon)];

        if ((weapon.kind & Stations::kFamily) == Stations::kFamilyAtAircraft && weapon.seekerCosine() < targetCos &&
            chosen->range() >= weapon.range() && chosen->seekerCosine() < targetCos &&
            launchReach(weapon.range(), facing, rangeRate) > targetRange)
        {
            chosen = &weapon;
            from = n;
        }
    }

    if (from <= 0)
    {
        return; // (Never from station 0: the original's slip.)
    }

    int32_t closing = sub(sub(int32_t{chosen->meanSpeed()}, rangeRate), kClosingLoss);

    if (closing <= kLeastClosing)
    {
        closing = kLeastClosing;
    }

    int32_t flight = quotient(shl(targetRange, 8), closing);

    if (flight < kShortestFlight)
    {
        flight = kShortestFlight;
    }
    else if (flight >= kLongestFlight)
    {
        flight = kLongestFlight;
    }

    missileTime = flight;
    stations.launch(world, *this, from, target.get());
    radioSay(world, *this, kCallGuidedAway);
}

bool AiAircraft::turretAim(const World& world, int16_t& azimuth, int16_t& elevation) const
{
    const data::AircraftTypeData& type = world.game.tables.aircraftTypes[typeIndex];
    const Station& gun = stations.station[0];

    if ((type.flags & kTypeTailGunner) == 0 || static_cast<uint16_t>(gun.count) == 0)
    {
        return false;
    }

    azimuth = 0;
    elevation = 0;

    const SimObject* const at = target.get();

    // (No weapon at the station: the original reads through none, never so.)
    if (at == nullptr || at == this || targetCos > kTurretBehind || gun.weapon < 0)
    {
        return true;
    }

    // The lead from the gun's place, in its own axes.
    const Vector3s place = toOuter(pose.axes, world.game.weapons.stationLayouts[typeIndex].places[0]);
    const Vector3i muzzle = core::fixed::add(pose.position, Vector3i{place.x, place.y, place.z});
    Vector3s along{};

    gunLead(along, muzzle, world.game.weapons.types[static_cast<size_t>(gun.weapon)].muzzleSpeed(), *at, *this);

    const Vector3s inner = toInner(pose.axes, along);
    const TrigTables& trig = world.game.trigTables();

    azimuth = static_cast<int16_t>(arctangent(trig, inner.z, -int32_t{inner.x}));
    elevation =
        static_cast<int16_t>(arctangent(trig, -int32_t{inner.y}, static_cast<int32_t>(length2(inner.x, inner.z))));

    return true;
}

void AiAircraft::fireGun(World& world)
{
    const data::AircraftTypeData& type = world.game.tables.aircraftTypes[typeIndex];

    if (missileTime < 2 && (type.flags & kTypeTailGunner) == 0)
    {
        ++missileTime;
    }

    const SimObject& at = *target.get();

    if ((world.clock & 0x1F) == 0 && type.ai.radarKind != 0)
    {
        world.messages.send({id, at.id, kMessageLocked, static_cast<int16_t>(type.ai.radarKind & kRadarWarningKind)});
    }

    const Station& gun = stations.station[0];

    if ((world.clock & 3) != 0 || gun.count == 0 || gun.weapon < 0)
    {
        return;
    }

    const uint8_t slot = static_cast<uint8_t>(gun.weapon);
    const Vector3s place = toOuter(pose.axes, world.game.weapons.stationLayouts[typeIndex].places[0]);
    const Vector3i muzzle = core::fixed::add(pose.position, Vector3i{place.x, place.y, place.z});
    Vector3s along{};

    gunLead(along, muzzle, world.game.weapons.types[slot].muzzleSpeed(), at, *this);
    radioSay(world, *this, kCallGun);

    // (The rounds are never counted: the original's.)
    if (Shell* shell = world.newShell(); shell != nullptr)
    {
        shell->makeAimed(world, along, muzzle, slot, this, kShellSteps);
        world.objects.add(*shell);
    }
}

} // namespace reborn::sim
