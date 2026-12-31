// An AI aircraft's attacks on the ground (.claude/docs/ai.md "An AI aircraft's modes that fight", "At the ground"): a
// bombing or anti-ship run and a guided body's run (modes 5 and 6), the rockets' attack (mode 7) on the objects near
// its waypoint or on one that shoots at its flight, their weapons, the claims of their targets.
#include "core/Pose.h"
#include "core/X86.h"
#include "sim/AiAircraft.h"
#include "sim/BombFall.h"
#include "sim/GameData.h"
#include "sim/GroundObjects.h"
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
// The phases of a run (modes 5 and 6) and of the rockets (mode 7).
enum AttackPhase : int32_t
{
    kAttackLevelOff = 1,
    kAttackFind = 2,
    kAttackTurn = 3,
    kAttackClimb = 4,
    kAttackApproach = 5,
    kAttackRunIn = 6,
    kAttackAim = 7,
    kAttackRelease = 8,
    kAttackDone = 9,
};
enum RocketsPhase : int32_t
{
    kRocketsRoute = 1,
    kRocketsFind = 2,
    kRocketsChoose = kRocketsWeapon,
    kRocketsFire = 4,
    kRocketsDone = 5,
    kRocketsOver = 6,
};

// The weapons' kinds (a weapon type's kind: the category in bits 8..15, the guidance below).
constexpr uint32_t kDropBit = 0x200;        // bombs (and rockets, 0x300: the original's test)
constexpr uint32_t kGuidedBit = 0x400;      // guided bodies
constexpr uint32_t kAtRadarsBit = 0x80;     // a guided body at radars
constexpr uint32_t kDecoyingGuided = 0x489; // the guided body whose launch drops decoys (SCE 1.5's Kh-31P)
constexpr uint16_t kReachKept = 0x208;      // a guided body's guidance bits that keep its reach from the height
constexpr int16_t kPiercingWarhead = 7;     // its targets are those without the kinds' flag 4

// The ground objects a run looks for.
constexpr uint16_t kKindFlagFour = 0x4; // a kind's flag (its meaning not read): a drop body's targets have it
constexpr uint16_t kAtRadarsTargetFlag = kObjectWeapon; // a kind's flag 0x100: no drop body's target
constexpr int32_t kRunArea = 320000;                    // 10 km round its waypoint
constexpr int32_t kRocketsArea = 96000;                 // 3 km
constexpr int32_t kAtAim = 0xA0;                        // the object at its aim point

constexpr int32_t kFlightAskPeriod = 0x70; // a leader asks its flight back to its route first
constexpr int32_t kGiveUpTime = 0x100;     // a wingman without a target waits so long
constexpr int32_t kAboveGround = 0x640;    // the run's height over the ground's highest (50 m)
constexpr int32_t kLockedRunHeight = 0x500;
constexpr int32_t kHighestRun = 320000;
constexpr int32_t kScatterDraw = 0x80;
constexpr int32_t kScatterMost = 0x2580;
constexpr int32_t kRunMargin = 40000;
constexpr int16_t kLongMinRange = 0x2EE; // a guided body that needs so much room flies its run once more
constexpr int32_t kLaunchLock = 0x20;
constexpr int32_t kRunInMost = 0x70;
constexpr int32_t kBayOpenWithin = 0xF0;
constexpr int32_t kAimMost = 0x10;
constexpr int32_t kAfterDrop = 0x10;
constexpr int32_t kAfterGuided = 0x80;
constexpr int32_t kAfterFall = 0xA0;
constexpr int32_t kLevelOffTime = 0x10;
constexpr uint16_t kBay = Switches::kPart6;
constexpr int32_t kFirstAttackClass = 4; // a type of a lower class runs at a target with its guided body, the others
                                         // attack it as rockets

// At the ground's weapons.
constexpr int32_t kNearestShot = 0xFA;
constexpr int32_t kWingsLevel = 0x66; // the roll rate below it
constexpr int32_t kUpright = 0x2923;  // the up axis's height above it
constexpr int32_t kShortestFlight = 0x70;
constexpr int32_t kAfterLaunch = 0x20; // the reaction's wait after a guided body, the decoys'
constexpr int32_t kRocketsCosine = 0x3FC1;
constexpr uint32_t kTypeClass = 0xF;

int32_t quotient(int32_t a, int32_t b)
{
    return x86::idiv(x86::Dividend<int32_t>{a}, b).quotient;
}

// The magnitude's low 16 bits (-0x8000 stays negative).
int16_t magnitude16(int16_t v)
{
    return static_cast<int16_t>(v < 0 ? -static_cast<int32_t>(v) : v);
}

int32_t lengthOf(const Vector3i& v)
{
    return approxLength3(v.x, v.y, v.z);
}

// The ground objects' nearest to (z, x) within `radius` with the kinds' flags `flags` (with 0x800 one no attacker has
// claimed), none of `notFlags`: its ground object (a map's own made for the while), null for none.
GroundObject* nearestGround(World& world, int32_t z, int32_t x, int32_t radius, uint16_t flags, uint16_t notFlags)
{
    if (world.groundStore == nullptr)
    {
        return nullptr;
    }

    return heldGroundObject(
        world, findNearestGround(world.groundStore->cells, world.game.kinds, z, x, radius, flags, notFlags));
}

// The ground's highest along the way and a region's height there (0 without the map's ground).
int32_t highestAlong(World& world, const Vector3i& from, const Vector3i& to)
{
    return world.ground != nullptr ? world.ground->maxHeightAlong(from, to) : 0;
}

int32_t regionAt(World& world, const Vector3i& at, RegionDetail detail)
{
    return world.ground != nullptr ? world.ground->regionHeight(at.z, at.x, detail).height : 0;
}

// The axes made orthonormal after a block set them, from FM15 on.
void renormalize(const World& world, AiAircraft& aircraft)
{
    if (world.version > data::MissionVersion::FM12)
    {
        orthonormalize(aircraft.pose.axes);
        orthonormalizeFine(aircraft.poseFine.axes);
    }
}

// One way of the scatter: a draw's square, by the skill and the height, held to its most. The square is never below 0,
// so the original's aim only ever moves to one side; corrected it keeps the draw's sign.
int32_t scattered(World& world, int32_t skill, int32_t height)
{
    const int32_t off = 0x40 - static_cast<int32_t>(static_cast<uint16_t>(world.random.draw(kScatterDraw)));
    const int32_t by = mul(mul(sar(mul(off, off), 6), skill), height);

    return off < 0 && world.corrections.has(data::Correction::DropScatter) ? x86::neg(by) : by;
}

void scatterOne(int32_t& coordinate, int32_t by)
{
    if (by < -kScatterMost)
    {
        coordinate = sub(coordinate, kScatterMost);
        return;
    }

    if (by >= kScatterMost)
    {
        by = kScatterMost;
    }

    coordinate = add(coordinate, by);
}
} // namespace

void AiAircraft::keepShots()
{
    route[waypoint].count = static_cast<uint16_t>(shots);
}

void AiAircraft::measure(const SimObject& other)
{
    Vector3s direction{};

    targetDistance = directionTo(direction, other.pose.position, pose.position);
    targetCos = dot14(direction, pose.axes.axis[0]);
    targetRange = sar(targetDistance, 8);

    const Vector3s relative{static_cast<int16_t>(other.velocity.x - velocity.x),
                            static_cast<int16_t>(other.velocity.y - velocity.y),
                            static_cast<int16_t>(other.velocity.z - velocity.z)};

    rangeRate = dot14(relative, direction);
}

void AiAircraft::dropTarget(World& world, int16_t hold)
{
    if ((mode == kAiAttack || mode == kAiAttackMissile) && phase > kAttackLevelOff)
    {
        // A run's target is the object at its aim point (the old one let go before the search).
        target.set(nullptr);
        target.set(nearestGround(world, aimPoint.z, aimPoint.x, kAtAim, 0, 0));
    }

    SimObject* const object = target.get();

    if (object != nullptr && (object->flags & kObjectOnGround) != 0)
    {
        if (GroundObject* const ground = object->groundObject(); ground != nullptr)
        {
            ground->releaseClaim(world, hold);
        }
    }

    target.set(nullptr);
}

void AiAircraft::attackGround(World& world, SimObject& object)
{
    if (fuel == 0)
    {
        return;
    }

    if (!chooseGuided(world, Stations::kFamilyAtRadars))
    {
        aiFlags &= ~kAiCanAttackGround;
        return;
    }

    if ((aiFlags & kAiOffRoute) == 0)
    {
        keepShots();
    }

    dropTarget(world, 0);
    resetMode(world);
    target.set(&object);
    targetId = object.id;

    if (GroundObject* const ground = object.groundObject(); ground != nullptr)
    {
        // (The object named as its own attacker, the original's slip: its claim outlives the aircraft.)
        ground->claim(world,
                      world.corrections.has(data::Correction::GroundClaim) ? static_cast<SimObject&>(*this) : object);
    }

    phase = kRocketsChoose;
    shots = 1;
    mode = kAiRockets;
    aiFlags |= world.version > data::MissionVersion::FM12 ? kAiOffRoute : kAiOffRoute | kAiBusy;
}

void AiAircraft::launchAtGround(World& world)
{
    if (stations.selectedWeapon < 0)
    {
        return; // (the original reads through its weapon: its callers have chosen one)
    }

    const data::WeaponType& weapon = world.game.weapons.types[static_cast<size_t>(stations.selectedWeapon)];
    int16_t reach = weapon.range();

    if ((weapon.guidance & kReachKept) == 0)
    {
        // Higher, farther.
        reach = static_cast<int16_t>(reach + static_cast<int16_t>(sar(mul(pose.position.y, int32_t{reach}), 19)));
    }

    if (targetRange < reach && weapon.seekerCosine() < targetCos && targetRange > kNearestShot)
    {
        aiFlags |= kAiBusy;
        lockTime = add(lockTime, 1);

        if (missileTime == 0 && add(int32_t{weapon.fireInterval}, reactionTime) < lockTime &&
            magnitude16(rates.x) < kWingsLevel && pose.axes.axis[1].y > kUpright)
        {
            lockTime = 0;
            stations.launch(world, *this, stations.selectedStation, target.get());
            radioSay(world, *this, kCallGuidedAway);
            shots = sub(shots, 1);

            int32_t flight = sar(targetRange, 2);

            if (flight <= kShortestFlight)
            {
                flight = kShortestFlight;
            }

            missileTime = flight;

            if (mode == kAiRockets)
            {
                // (The original reads the target's flags without asking whether it has one.)
                SimObject* const object = target.get();

                if (object != nullptr && (object->flags & kObjectOnGround) != 0)
                {
                    if (GroundObject* const ground = object->groundObject(); ground != nullptr)
                    {
                        ground->releaseClaim(world, static_cast<int16_t>(flight));
                    }
                }

                if ((weapon.kind & kAtRadarsBit) == 0)
                {
                    // Not one at radars: the wait its reaction's, up to FM11 at most, then at least.
                    const int32_t wait = add(reactionTime, kAfterLaunch);

                    if (world.version <= data::MissionVersion::FM11 ? wait < missileTime : missileTime < wait)
                    {
                        missileTime = wait;
                    }
                }
            }
        }
    }
    else
    {
        lockTime = 0;
        aiFlags &= ~kAiBusy;
    }

    if (weapon.kind == kDecoyingGuided)
    {
        aiFlags |= kAiBusy;

        if (decoyIn == 0)
        {
            decoyIn = add(reactionTime, kAfterLaunch);
        }
    }
}

void AiAircraft::fireRockets(World& world)
{
    const int32_t slot = stations.selectedWeapon;

    if (slot < 0)
    {
        return; // (as launchAtGround)
    }

    const data::WeaponType& weapon = world.game.weapons.types[static_cast<size_t>(slot)];

    if (weapon.farRange() <= targetRange || targetCos <= kRocketsCosine || weapon.nearRange() >= targetRange ||
        magnitude16(rates.x) >= kWingsLevel)
    {
        lockTime = 0;
        return;
    }

    lockTime = add(lockTime, 1);

    if (int32_t{weapon.fireInterval} >= lockTime)
    {
        return;
    }

    // The nose on the lead (from the gun's place) for the shot alone.
    const Vector3s gun = toOuter(pose.axes, world.game.weapons.stationLayouts[typeIndex].places[0]);
    const Vector3i muzzle = core::fixed::add(pose.position, Vector3i{gun.x, gun.y, gun.z});
    Vector3s lead{};

    gunLead(lead, muzzle, weapon.muzzleSpeed(), *target.get(), *this);

    const Vector3s nose = pose.axes.axis[0];

    pose.axes.axis[0] = lead;

    if (missileTime == 0)
    {
        lockTime = weapon.fireInterval >> 1;
        stations.release(world, *this, stations.selectedStation, nullptr);
        radioSay(world, *this, kCallRocketsAway);
    }
    else
    {
        // The next station's in turn, when it holds the same.
        const int16_t next = static_cast<int16_t>(stations.selectedStation + 1);

        if (next < world.game.weapons.stationLayouts[typeIndex].count &&
            next < static_cast<int16_t>(Stations::kCount) && stations.station[static_cast<size_t>(next)].weapon == slot)
        {
            stations.release(world, *this, next, nullptr);
        }

        lockTime = 0;
    }

    pose.axes.axis[0] = nose;
    missileTime = weapon.fireInterval;
}

int32_t AiAircraft::modeAttack(World& world)
{
    const data::AircraftTypeData& type = world.game.tables.aircraftTypes[typeIndex];
    const auto& weapons = world.game.weapons.types;

    // The weapon chosen as the step began: the fall's (the original's).
    const int32_t entryWeapon = stations.selectedWeapon;
    const uint32_t entryKind = entryWeapon >= 0 ? weapons[static_cast<size_t>(entryWeapon)].kind : 0;
    const auto chosenKind = [this, &weapons]
    { return stations.selectedWeapon >= 0 ? weapons[static_cast<size_t>(stations.selectedWeapon)].kind : 0u; };

    const auto giveUp = [this, &world]
    {
        // A wingman waits and ends; a leader goes on along its route.
        if (leader != nullptr)
        {
            manoeuvreTime = kGiveUpTime;
            phase = kAttackDone;
        }
        else
        {
            resetMode(world);
            mode = kAiRoute;
        }
    };

    switch (phase)
    {
    case kAttackLevelOff:
        if (levelOff(world) != 0)
        {
            ++phase;
        }

        break;

    case kAttackFind:
    {
        aiFlags |= kAiFollowsTerrain;
        searchIn = sub(searchIn, 1);

        if (searchIn >= 1)
        {
            break;
        }

        if ((flightFlags & kFlightCanLead) != 0 && (flightFlags & kFlightJoined) == 0 && leader == nullptr &&
            tellFlight(world, kMessageOrderRoute, 0))
        {
            // Its flight asked back to its route first.
            searchIn = kFlightAskPeriod;

            break;
        }

        const Waypoint& point = route[waypoint];

        if (stations.selectedWeapon < 0)
        {
            giveUp();
        }
        else if (chosenKind() == kBombRocket)
        {
            aimPoint = point.position;
            ++phase;
        }
        else
        {
            const data::WeaponType& weapon = weapons[static_cast<size_t>(stations.selectedWeapon)];
            const uint32_t bodyKind = weapon.kind;
            GroundObject* found = nullptr;
            const uint16_t claimed = kObjectOnGround;

            if ((bodyKind & kDropBit) != 0)
            {
                // A drop body's: the kinds with flag 4 (a piercing warhead's: without it), not those at radars (but
                // for the guided one); one not claimed first.
                uint16_t wanted = 0;
                uint16_t notFlags = 0;

                if (weapon.warhead.kind == kPiercingWarhead)
                {
                    notFlags = kKindFlagFour;
                }
                else
                {
                    wanted = kKindFlagFour;
                }

                wanted = static_cast<uint16_t>(wanted | static_cast<uint16_t>(targetFlags) | kObjectTarget);
                notFlags = bodyKind == kBombGuided ? notFlags : static_cast<uint16_t>(notFlags | kAtRadarsTargetFlag);
                found = nearestGround(world, point.position.z, point.position.x, kRunArea,
                                      static_cast<uint16_t>(wanted | claimed), notFlags);

                if (found == nullptr)
                {
                    found = nearestGround(world, point.position.z, point.position.x, kRunArea, wanted, notFlags);
                }
            }
            else
            {
                const uint16_t wanted = static_cast<uint16_t>(static_cast<uint16_t>(targetFlags) | kObjectTarget);

                found = nearestGround(world, point.position.z, point.position.x, kRunArea,
                                      static_cast<uint16_t>(wanted | claimed), 0);

                if (found == nullptr)
                {
                    found = nearestGround(world, point.position.z, point.position.x, kRunArea, wanted, 0);
                }
            }

            // (Held for the while: a map's own object made for it is let go below unless claimed.)
            ObjectHold held;

            held.set(found);

            if (found != nullptr)
            {
                aimPoint = found->pose.position;
                found->claim(world, *this);
                ++phase;
            }
            else
            {
                giveUp();
            }

            held.set(nullptr);
        }

        target.set(nullptr);

        break;
    }

    case kAttackTurn:
    {
        aiFlags |= kAiFollowsTerrain;

        if (static_cast<int16_t>(turnTo(world, aimPoint)) == 0)
        {
            break;
        }

        ++phase;

        // The run's height: over the ground's highest on the way (a drop body's also over the region's at the aim
        // point), at least the waypoint's (at most 10 km); with the altitude locked its own.
        const int32_t highest = highestAlong(world, pose.position, aimPoint);

        if ((aiFlags & kAiAltitudeLocked) != 0)
        {
            startHeight = kLockedRunHeight;
        }
        else if ((chosenKind() & kDropBit) != 0)
        {
            int32_t region = regionAt(world, aimPoint, RegionDetail::Quarter);

            if (region <= highest)
            {
                region = highest;
            }

            startHeight = add(region, kAboveGround);
        }
        else
        {
            startHeight = add(highest, kAboveGround);
        }

        int32_t pointHeight = route[waypoint].position.y;

        if (startHeight <= pointHeight)
        {
            if (pointHeight >= kHighestRun)
            {
                pointHeight = kHighestRun;
            }

            startHeight = pointHeight;
        }

        aimPoint.y = startHeight;
        aiFlags &= ~kAiFollowsTerrain;

        break;
    }

    case kAttackClimb:
    {
        if (climbTo(world, startHeight, 0) == 0)
        {
            break;
        }

        manoeuvreTime = 0;
        ++phase;

        const uint32_t bodyKind = chosenKind();

        if (world.version <= data::MissionVersion::FM11 || (bodyKind & kDropBit) == 0 || bodyKind == kBombGuided)
        {
            break;
        }

        // A drop body's aim scattered by the skill and the height.
        const int32_t skill = add(skillShift, 1);
        const int32_t height = sar(startHeight, 10);
        const int32_t alongX = scattered(world, skill, height);
        const int32_t alongZ = scattered(world, skill, height);

        scatterOne(aimPoint.x, alongX);
        scatterOne(aimPoint.z, alongZ);

        break;
    }

    case kAttackApproach:
    {
        const int16_t there = static_cast<int16_t>(flyTo(world, aimPoint));

        if (there == 0)
        {
            break;
        }

        // (The old target let go before the search, as the original's.)
        target.set(nullptr);
        target.set(nearestGround(world, aimPoint.z, aimPoint.x, kAtAim, 0, 0));
        aimPoint.y = 0;
        manoeuvreTime = 0;

        const int32_t was = phase;

        phase = kAttackRunIn;

        if (stations.selectedWeapon < 0)
        {
            break; // (the original reads through its weapon: phase 2 chose one)
        }

        const data::WeaponType& weapon = weapons[static_cast<size_t>(stations.selectedWeapon)];

        if ((weapon.kind & kDropBit) != 0)
        {
            // The run-in's length: the turn's radius at the wanted speed and the fall's way, with a margin.
            const Vector3i impact = bombFall(entryKind, pose.position, velocity).impact;
            const Vector3i fall{sub(pose.position.x, impact.x), 0, sub(pose.position.z, impact.z)};
            const int32_t radius = sar(mul(sar(mul(type.ai.turnFactor, wantedSpeed), 14), wantedSpeed), 1);

            targetDistance = add(add(radius, lengthOf(fall)), kRunMargin);

            if (there != -2)
            {
                break;
            }

            // Lined up with the fall ahead: to the aim at once.
            manoeuvre = 0;

            const Vector3i left{sub(aimPoint.x, impact.x), 0, sub(aimPoint.z, impact.z)};
            Vector3s direction{};

            scaleTo14(left, direction);

            if (static_cast<int16_t>(dot14(pose.axes.axis[0], direction)) <= 0)
            {
                break;
            }

            ++phase;
            lockTime = quotient(lengthOf(left), speed);

            break;
        }

        if (weapon.minRange() < kLongMinRange)
        {
            if (static_cast<int32_t>(type.flags & kTypeClass) >= kFirstAttackClass)
            {
                // A fighter's: the rockets' attack on it.
                resetMode(world);
                mode = kAiRockets;
                phase = kRocketsFire;

                break;
            }

            if (there == -1)
            {
                return -1;
            }

            manoeuvre = 0;
            lockTime = kLaunchLock;
            phase = add(was, 2);

            break;
        }

        if (there != -2)
        {
            return -1;
        }

        if (sar(lengthOf(core::fixed::sub(pose.position, aimPoint)), 8) < weapon.minRange())
        {
            return -1;
        }

        manoeuvre = 0;
        lockTime = kLaunchLock;
        ++phase;

        break;
    }

    case kAttackRunIn:
    {
        if (manoeuvreTime >= 0)
        {
            break;
        }

        const Vector3i toAim{sub(aimPoint.x, pose.position.x), 0, sub(aimPoint.z, pose.position.z)};
        const int32_t left = sub(targetDistance, lengthOf(toAim));

        wantedSpeed = add(type.ai.cornerSpeed, sar(left, 11));

        if (left < 1)
        {
            phase = kAttackTurn;
            break;
        }

        int32_t steps = quotient(left, speed);

        if (steps >= kRunInMost)
        {
            steps = kRunInMost;
        }

        manoeuvreTime = steps;

        break;
    }

    case kAttackAim:
    {
        lockTime = sub(lockTime, 1);

        if (lockTime < 3)
        {
            missileTime = 0;
            lockTime = 0;
            ++phase;

            break;
        }

        if (manoeuvreTime >= 1)
        {
            break;
        }

        // The nose on the aim, the wings level.
        const Vector3i toAim{sub(aimPoint.x, pose.position.x), 0, sub(aimPoint.z, pose.position.z)};

        scaleTo14(toAim, toPoint);
        normalize(toPoint);
        pose.axes.axis[0] = toPoint;
        pose.axes.axis[1] = {0, 0x4000, 0};
        poseFine.axes.axis[0] = toFine(toPoint);
        poseFine.axes.axis[1] = {0, 0x20000, 0};
        renormalize(world, *this);

        // The steps to the release: a drop body's where its fall meets the aim, a guided body's at its range.
        if (stations.selectedWeapon < 0)
        {
            break; // (as in phase 5)
        }

        int32_t distance = 0;
        const data::WeaponType& weapon = weapons[static_cast<size_t>(stations.selectedWeapon)];

        if ((weapon.kind & kDropBit) != 0)
        {
            const Vector3i impact = bombFall(entryKind, pose.position, velocity).impact;

            distance = lengthOf(core::fixed::sub(aimPoint, impact));
        }
        else
        {
            distance = sub(lengthOf(toAim), mul(int32_t{weapon.shotKind}, 0x100));
        }

        manoeuvreTime = quotient(distance, speed);

        // (Its releases' time taken before the steps are held at 0: the original's.)
        lockTime = sub(manoeuvreTime, sar(shots, 1));

        if (manoeuvreTime < 0)
        {
            manoeuvreTime = 0;
        }

        if (manoeuvreTime < kBayOpenWithin && (switches.on & kBay) == 0)
        {
            aiFlags |= kAiBusy;
            switches.set(kBay, world.clock, world.game.tables.switchTravel);
        }

        if (manoeuvreTime >= kAimMost)
        {
            manoeuvreTime = kAimMost;
        }

        break;
    }

    case kAttackRelease:
    {
        const bool drops = (entryKind & kDropBit) != 0;

        if (drops)
        {
            radioSay(world, *this, kCallDropAway);

            const int16_t chosen = stations.selectedStation;
            const auto n = static_cast<size_t>(chosen);
            const int32_t atStation = stations.station[n].weapon;

            if (atStation >= 0 && weapons[static_cast<size_t>(atStation)].kind == kBombGuided)
            {
                shots = 1;
                stations.release(world, *this, chosen, target.get());
            }
            else
            {
                // From the next station when it holds as many of the same, else from the chosen one (empty: the
                // choice made again; none left: its last shot).
                const size_t next = n + 1;

                if (next < Stations::kCount && stations.station[next].weapon == stations.selectedWeapon &&
                    static_cast<uint16_t>(stations.station[n].count) <=
                        static_cast<uint16_t>(stations.station[next].count))
                {
                    stations.release(world, *this, static_cast<int32_t>(next), nullptr);
                }
                else
                {
                    stations.release(world, *this, chosen, nullptr);

                    if (stations.station[static_cast<size_t>(stations.selectedStation)].count == 0)
                    {
                        chooseWeapon(world, stations.selectedWeapon);

                        if (stations.selectedWeapon < 0)
                        {
                            shots = 1;
                        }
                    }
                }
            }

            shots = sub(shots, 1);

            if (shots == 0)
            {
                lockTime = 0;
                missileTime = add(bombFall(entryKind, pose.position, velocity).time, kAfterFall);
            }
            else
            {
                lockTime = add(lockTime, 1);
            }
        }
        else if (SimObject* const object = target.get(); object != nullptr)
        {
            measure(*object);
            launchAtGround(world);
        }
        else
        {
            // (No object at the aim point: the original measures through none. Out of reach.)
            lockTime = 0;
            aiFlags &= ~kAiBusy;
        }

        if (lockTime != 0)
        {
            break;
        }

        manoeuvreTime = add(reactionTime, drops ? kAfterDrop : kAfterGuided);

        SimObject* const object = target.get();

        if (drops && object != nullptr)
        {
            if (GroundObject* const ground = object->groundObject(); ground != nullptr)
            {
                ground->releaseClaim(world, static_cast<int16_t>(missileTime));
            }
        }

        missileTime = 0;
        phase = kAttackDone;
        switches.clear(kBay, world.clock, world.game.tables.switchTravel);
        target.set(nullptr);

        break;
    }

    case kAttackDone:
        if (manoeuvreTime >= 0)
        {
            break;
        }

        aiFlags &= ~(kAiOffRoute | kAiBusy);
        world.messages.send({id, topLeader()->id, kMessageFree, static_cast<int16_t>(id)});

        return -1;

    default:
        break;
    }

    return 0;
}

int32_t AiAircraft::modeRockets(World& world)
{
    switch (phase)
    {
    case kRocketsRoute:
        if (modeRoute(world) == -1)
        {
            ++phase;
        }

        return 0;

    case kRocketsFind:
    {
        searchIn = sub(searchIn, 1);

        if (searchIn >= 1)
        {
            break;
        }

        if ((flightFlags & kFlightCanLead) != 0 && (flightFlags & kFlightJoined) == 0 && leader == nullptr &&
            tellFlight(world, kMessageOrderRoute, 0))
        {
            searchIn = kFlightAskPeriod;
            break;
        }

        target.set(nullptr);
        lockTime = 0;
        manoeuvre = kManoeuvreLevelOff;
        manoeuvreTime = kLevelOffTime;

        if (shots < 1)
        {
            phase = kRocketsDone;
            break;
        }

        // The nearest target to its waypoint, one not claimed first.
        const Waypoint& point = route[waypoint];
        const uint16_t wanted = static_cast<uint16_t>(static_cast<uint16_t>(targetFlags) | kObjectTarget);
        GroundObject* found = nearestGround(world, point.position.z, point.position.x, kRocketsArea,
                                            static_cast<uint16_t>(wanted | kObjectOnGround), 0);

        if (found == nullptr)
        {
            found = nearestGround(world, point.position.z, point.position.x, kRocketsArea, wanted, 0);
        }

        if (found == nullptr)
        {
            phase = kRocketsDone;
            break;
        }

        aimPoint = found->pose.position;
        aiFlags &= ~kAiFollowsTerrain;
        target.set(found);
        found->claim(world, *this);
        ++phase;

        break;
    }

    case kRocketsChoose:
        unlockAltitude();
        chooseWeapon(world, stations.selectedWeapon);

        if (stations.selectedWeapon < 0)
        {
            phase = kRocketsDone;
            break;
        }

        manoeuvreTime = 0;
        ++phase;
        [[fallthrough]];

    case kRocketsFire:
    {
        SimObject* const object = target.get();

        if (object == nullptr || (object->flags & kObjectTarget) == 0)
        {
            // Gone: the next (a shot less), or an errand's end.
            if ((aiFlags & kAiOffRoute) == 0)
            {
                phase = kRocketsFind;
                shots = sub(shots, 1);
            }
            else
            {
                phase = kRocketsDone;
            }

            break;
        }

        engage(world, *object);

        // (Phase 3 chose its weapon.)
        if (stations.selectedWeapon >= 0 &&
            (world.game.weapons.types[static_cast<size_t>(stations.selectedWeapon)].kind & kGuidedBit) != 0)
        {
            launchAtGround(world);
        }
        else
        {
            fireRockets(world);
        }

        // Its shot's time counted down; over, the weapon chosen again the step after.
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

        break;
    }

    case kRocketsDone:
    {
        ++phase;
        target.set(nullptr);

        const uint32_t before = aiFlags;

        if ((before & kAiOffRoute) != 0)
        {
            // An errand: its target forgotten (before FM12 a waypoint back, flown again).
            if (world.version < data::MissionVersion::FM12)
            {
                waypoint = static_cast<int16_t>(waypoint - 1);
            }

            targetId = 0;
        }

        aiFlags = before & ~kAiFollowsTerrain;

        if (world.version < data::MissionVersion::FM12)
        {
            aiFlags = (before & ~(kAiFollowsTerrain | kAiOffRoute)) | kAiBusy;
        }

        manoeuvre = kManoeuvreLevelOff;
        manoeuvreTime = kLevelOffTime;
        world.messages.send({id, topLeader()->id, kMessageFree, static_cast<int16_t>(id)});

        break;
    }

    default:
        break;
    }

    return pursue(world, target.get()) != 0 && phase == kRocketsOver ? -1 : 0;
}

} // namespace reborn::sim
