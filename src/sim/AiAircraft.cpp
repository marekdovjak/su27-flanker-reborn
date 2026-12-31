#include "sim/AiAircraft.h"

#include "core/Pose.h"
#include "core/X86.h"
#include "sim/Atmosphere.h"
#include "sim/GameData.h"
#include "sim/Hits.h"
#include "sim/TerrainAhead.h"
#include "sim/World.h"

#include <new>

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
constexpr int32_t kOnGroundBelow = 0x140;     // a height at or below it: on the ground
constexpr int32_t kLowHeight = 0x500;         // below it the least speed grows from the ground
constexpr int32_t kLeastSpeedHeight = 0x4000; // from it up the type's least speed
constexpr int32_t kHighestAltitude = 20000;   // metres: the air data's highest
constexpr int32_t kLeastPitchLimit = 0x47;
constexpr int32_t kMostRate = 0x1E;         // the wanted yaw and pitch rates' bound
constexpr int32_t kTerrainGround = 0x5A0;   // the terrain's look takes no ground below this height
constexpr int32_t kTerrainLookAgain = 0x20; // the steps to the next look after a climb over the terrain
constexpr int32_t kTerrainStepsEach = 0x10;
constexpr int32_t kTurnStepUpright = 2;
constexpr int32_t kLevelTurnRate = 0x4E7A; // a level turn's rate times the speed
constexpr uint16_t kSwitchesOfModes = 0x77;
constexpr uint32_t kModeFlags = 0x2FE; // the AI's flags a new mode clears
constexpr uint32_t kShipTarget = 0x200;
constexpr uint32_t kWeaponTarget = 0x100;
constexpr int32_t kFighterClass = 6;
constexpr int32_t kGlued = 3;              // the formation's phase glued to its leader
constexpr int32_t kLedSearchDelay = 0x100; // a wingman's first look for the target of a guided body's point
constexpr uint32_t kTypeTailGunner = 0x40;
// The tail gunner: its gun within 800 m (a range >> 8) at a target behind it; beyond 1.4 km, or after it has waited, a
// new search.
constexpr int32_t kTailGunReach = 100;
constexpr int32_t kTailGunBehind = -0x376C;
constexpr int32_t kTailGunLetGo = 0xB0;
constexpr int32_t kTailGunWait = 0xA0;

// The weapons the attacks' points choose: slots of the weapon types' table (SCE 1.5's FAB-250, Kh-29, Kh-31A, S-13).
constexpr int32_t kPointDropWeapon = 0x11;
constexpr int32_t kPointGroundGuided = 0xA;
constexpr int32_t kPointShipGuided = 0xC;
constexpr int32_t kPointRockets = 0x16;

int32_t quotient(int32_t a, int32_t b)
{
    return x86::idiv(x86::Dividend<int32_t>{a}, b).quotient;
}

// A rate moved halfway to the wanted one; a half of 0 or -1 lands on it.
void halfWay(int16_t& rate, int16_t wanted)
{
    const int16_t half = static_cast<int16_t>(sar(sub(int32_t{wanted}, int32_t{rate}), 1));

    rate = half == 0 || half == -1 ? wanted : static_cast<int16_t>(rate + half);
}

// The velocity along the nose at the speed's 16 bits.
Vector3s alongNose(const Axes& axes, int32_t speed)
{
    const int32_t s = static_cast<int16_t>(speed);

    return {static_cast<int16_t>(sar(mul(int32_t{axes.axis[0].x}, s), 14)),
            static_cast<int16_t>(sar(mul(int32_t{axes.axis[0].y}, s), 14)),
            static_cast<int16_t>(sar(mul(int32_t{axes.axis[0].z}, s), 14))};
}
} // namespace

bool AiAircraft::make(World& world, const Vector3i& position, uint16_t heading, size_t type, FlightGroup& flightGroup,
                      int16_t firstWaypoint, Aircraft* flightLeader)
{
    const data::AircraftTypeData& aircraftType = world.game.tables.aircraftTypes[type];
    const data::ObjectKind& objectKind = world.game.kinds[aircraftType.kind & 0x1FF];

    kind = aircraftType.kind;
    flags = (static_cast<uint32_t>(objectKind.flags) & ~uint32_t{data::kKindOwnBits}) | kObjectMovingParts |
            kObjectAircraft;
    health = static_cast<uint16_t>(objectKind.health);
    collision.init(0, 0);
    skillShift = 2;
    target.set(nullptr);
    target2.set(nullptr);
    threat.set(nullptr);
    taskMask = 1u << (flightGroup.record.task & 0x1F);

    if (!initAircraft(world, position, heading, type, flightGroup, firstWaypoint, flightLeader))
    {
        return false;
    }

    mach = 0;
    holdSteps = 0;
    decoyIn = 0;
    aiFlags = kAiCanAttackGround;
    setWaypoint(world, route[waypoint].kind);
    fuel = aircraftType.ai.fuel;

    return true;
}

void AiAircraft::resetMode(World& world)
{
    turnStep = 1;
    phase = 1;
    modeStep = 1;
    nearPoint = 1;
    reaimIn = 0;
    searchIn = 0;
    missileTime = 0;
    lockTime = 0;
    radarIn = 0;
    manoeuvreTime = 0;
    manoeuvre = 0;
    slowIn = 0;
    terrainIn = 0x10;
    accel = world.game.tables.aircraftTypes[typeIndex].ai.acceleration;
    switches.clear(kSwitchesOfModes, world.clock, world.game.tables.switchTravel);
    aiFlags &= ~kModeFlags;
}

void AiAircraft::setWaypoint(World& world, int32_t pointKind)
{
    resetMode(world);
    target.set(nullptr);
    target2.set(nullptr);
    stations.selectedWeapon = -1;
    targetFlags = 0;

    const Waypoint& point = route[waypoint];

    shots = 1;
    wantedSpeed = point.speed;

    const int32_t height = pose.position.y;

    wantedHeight = point.position.y;
    startHeight = height;
    mode = kAiRoute;

    if (leader != nullptr)
    {
        // A wingman's take-off (glued to its leader), landing (unless let go) and wingmen on: the formation.
        if (pointKind == kWaypointTakeOff)
        {
            phase = kGlued;
            pointKind = kAiPointFollow;
        }
        else if (pointKind == kWaypointLanding)
        {
            if ((flightFlags & kFlightFree) == 0)
            {
                pointKind = kAiPointFollow;
            }
        }
        else if (pointKind == kWaypointWingmenOn)
        {
            pointKind = kAiPointFollow;
        }
    }

    switch (pointKind)
    {
    case kWaypointTurn:
    case kAiPointLoopBegin:
    case kAiPointLoopEnd:
        if ((taskMask & kTasksAirToAir) != 0)
        {
            mode = kAiAirCombat;
        }
        else if ((taskMask & kTaskAntiRadar) != 0)
        {
            mode = kAiAntiRadar;
        }
        else if ((taskMask & kTaskAwacs) != 0)
        {
            mode = kAiAwacs;
        }

        break;

    case kWaypointTakeOff:
        mode = kAiTakeOff;
        switches.reset(Switches::kGear, world.clock, world.game.tables.switchTravel);
        aiFlags |= kAiBusy;
        break;

    case kWaypointLanding:
        mode = kAiLanding;
        break;

    case kAiPointBombing:
    {
        // Its drop bodies chosen, their count on the station and on the next one with the same its shots.
        mode = kAiAttack;

        if (!chooseWeapon(world, kPointDropWeapon))
        {
            shots = 0;
            break;
        }

        const auto n = static_cast<size_t>(stations.selectedStation);
        const int32_t count = static_cast<uint16_t>(stations.station[n].count);

        shots = count;

        // (Past the last station the original reads on into the aircraft: nothing there is a weapon.)
        if (n + 1 < Stations::kCount && stations.station[n + 1].weapon == stations.selectedWeapon)
        {
            shots = static_cast<uint16_t>(stations.station[n + 1].count) + count;
        }

        break;
    }

    case kAiPointMissileGround:
        if (leader != nullptr)
        {
            searchIn = kLedSearchDelay;
        }

        mode = kAiAttackMissile;
        chooseWeapon(world, kPointGroundGuided);

        if ((taskMask & kTaskAntiRadar) != 0)
        {
            targetFlags = kWeaponTarget;
        }

        break;

    case kAiPointMissileShip:
        mode = kAiAttack;
        chooseWeapon(world, kPointShipGuided);
        targetFlags = kShipTarget;
        break;

    case kAiPointRockets:
        mode = kAiRockets;
        chooseWeapon(world, kPointRockets);
        break;

    case kAiPointWingmenOff:
        mode = kAiWingmenOff;
        break;

    case kAiPointFollow:
        mode = kAiFormation;

        if (height <= kOnGroundBelow)
        {
            switches.reset(leader->switches.on, world.clock, world.game.tables.switchTravel);
        }

        aiFlags |= kAiBusy | kAiInFormation;
        flightFlags = static_cast<uint16_t>((flightFlags | (kFlightCanLead | kFlightJoined)) & ~kFlightFree);
        break;

    case kAiPointDestroyed:
        mode = kAiDestroyed;
        aiFlags |= kAiBusy;
        break;

    default:
        break;
    }
}

int32_t AiAircraft::runMode(World& world)
{
    switch (mode)
    {
    case kAiRoute:
    case kAiAntiRadar:
        // (The anti-radar route's attack on a radar that lights it: its message, AiMessages.cpp.)
        return modeRoute(world);
    case kAiTakeOff:
        return modeTakeOff(world);
    case kAiLanding:
        return modeLanding(world);
    case kAiAirCombat:
        return modeAirCombat(world);
    case kAiFormation:
        return modeFormation(world);
    case kAiMissileDefence:
        return modeDefence(world);
    case kAiAttack:
    case kAiAttackMissile:
        return modeAttack(world);
    case kAiRockets:
        return modeRockets(world);
    case kAiWingmenOff:
        return modeWingmenOff(world);
    case kAiDestroyed:
        return modeDestroyed(world);
    case kAiAwacs:
        return modeAwacs(world);
    default:
        return 0;
    }
}

void AiAircraft::slowPart(World& world)
{
    const data::AircraftTypeData& type = world.game.tables.aircraftTypes[typeIndex];

    reactionTime = shl(int32_t{0x10}, skillShift & 0x1F);

    if (fuel < 10 && fuel != 0)
    {
        // Short of fuel: to the route's last point.
        radioSay(world, *this, kCallLowFuel);

        const int16_t count = waypointCount;

        fuel = 0;

        if (count - 1 > waypoint)
        {
            waypoint = static_cast<int16_t>(count - 1);
            setWaypoint(world, route[waypoint].kind);
        }
    }

    int32_t altitude = 1;

    if (static_cast<int32_t>(static_cast<uint32_t>(pose.position.y) & 0xFFFFFFE0u) >= 0x20)
    {
        altitude = sar(pose.position.y, 5);

        if (altitude >= kHighestAltitude)
        {
            altitude = kHighestAltitude;
        }
    }

    const AirData air = airAt(world.atmosphere, altitude, speed);

    mach = air.mach;

    const int32_t density = air.density;
    const int32_t root = static_cast<int16_t>(squareRoot(static_cast<uint32_t>(shl(density, 12))));
    const int32_t oldSpeed = speed;

    indicatedSpeed = static_cast<int16_t>(sar(mul(oldSpeed, root), 12));

    if (indicatedSpeed < minSpeed)
    {
        speed = static_cast<int32_t>(
            squareRoot(static_cast<uint32_t>(mul(quotient(shl(minSpeed, 12), density), minSpeed))));
    }
    else if (maxSpeed < oldSpeed)
    {
        wantedSpeed = maxSpeed;
    }

    // The pitch's limit: the type's rate by the air, highest at the corner speed (the less skilled's corner faster).
    const int32_t base = sar(mul(type.ai.pitchRate, root), 12);

    pitchLimitBase = base;
    pitchLimit = base;

    const int32_t corner = add(type.ai.cornerSpeed, shl(int32_t{0xC}, skillShift & 0x1F));

    pitchLimit = corner > speed ? quotient(mul(speed, base), corner) : quotient(mul(corner, base), speed);

    int32_t limit = pitchLimit;

    if (limit <= kLeastPitchLimit)
    {
        limit = kLeastPitchLimit;
    }

    pitchLimit = limit;

    // The speed's change: between the drag's and the thrust's by the indicated speed and the climb.
    const int16_t climb = static_cast<int16_t>(sar(int32_t{pose.axes.axis[0].y}, 10));
    int16_t drag = static_cast<int16_t>(quotient(indicatedSpeed, -40) - climb);
    int16_t thrust = static_cast<int16_t>(quotient(indicatedSpeed, -70) - climb);

    if (accel < 0)
    {
        drag = static_cast<int16_t>(accel);
    }
    else
    {
        thrust = static_cast<int16_t>(thrust + static_cast<int16_t>(accel));
    }

    if ((aiFlags & kAiPursuing) != 0)
    {
        // The pull's load against the thrust, the fighters of skill 0 and 1 pulling harder.
        int32_t load = sub(int32_t{static_cast<int16_t>(sar(int32_t{pose.axes.axis[1].y}, 5))}, 0x200);

        load = sar(mul(load, quotient(kLevelTurnRate, speed)), 10);

        const int16_t pull = static_cast<int16_t>(load + rates.z);

        if (static_cast<int32_t>(type.flags & 0xF) == kFighterClass)
        {
            if (skillShift == 0)
            {
                pitchLimit = quotient(mul(limit, 14), 10);
            }
            else if (skillShift == 1)
            {
                pitchLimit = quotient(mul(limit, 12), 10);
            }
        }

        const int32_t base2 = add(sar(base, 4), base);

        pitchLimitBase = base2;

        const int16_t share = static_cast<int16_t>(quotient(shl(int32_t{pull}, 14), base2));
        const int16_t square = static_cast<int16_t>(sar(mul(int32_t{share}, int32_t{share}), 14));
        int16_t left = -0x4000;

        if (square >= 0)
        {
            left = static_cast<int16_t>(0x4000 - square);
        }

        const int32_t lift = sar(mulShift14Wide(shl(accel, 10), left), 10);

        thrust = static_cast<int16_t>(thrust - static_cast<int16_t>(accel));
        thrust = static_cast<int16_t>(thrust + static_cast<int16_t>(lift));

        if ((aiFlags & kAiAfterburner) != 0)
        {
            thrust = static_cast<int16_t>(thrust + static_cast<int16_t>(sar(type.ai.acceleration, 1)));
        }
        else
        {
            fuel = sub(fuel, 2);
        }
    }

    if (manoeuvre == kManoeuvreClimbOut || manoeuvre == kManoeuvreLiftAway)
    {
        pitchLimit = sar(mul(pitchLimitBase, 3), 1);
    }

    const int32_t now = speed;
    const int32_t change = sub(wantedSpeed, now);
    int32_t by = drag;

    if (change >= drag)
    {
        by = thrust;

        if (thrust >= change)
        {
            by = change;
        }
    }

    slowIn = 0xF;
    speed = add(by, now);

    if ((aiFlags & kAiAltitudeLocked) == 0 && (aiFlags & kAiFollowsTerrain) != 0)
    {
        terrainIn = sub(terrainIn, kTerrainStepsEach);

        if (terrainIn <= 0)
        {
            terrainIn = terrainAhead(world, *this, type.ai.climbSine, wantedHeight, startHeight, kTerrainGround);

            if (terrainIn == 0)
            {
                turnStep = kTurnStepUpright;
            }
        }
    }

    aiFlags &= ~(kAiPursuing | kAiFollowsTerrain);
}

StepResult AiAircraft::step(World& world)
{
    const data::AircraftTypeData& type = world.game.tables.aircraftTypes[typeIndex];

    wantedRates = {0, 0, 0};

    if (slowIn == 0)
    {
        // The speed's limits by the height: the least rising from the ground's (the smaller of the rotation's and the
        // landing's speed) to the type's, the most by 64 km bands of height.
        int32_t low = type.ai.rotateSpeed;

        if (low >= type.ai.approachSpeed)
        {
            low = type.ai.approachSpeed;
        }

        if (fuel != 0 && fuel > 8)
        {
            fuel = sub(fuel, 1);
        }

        if ((aiFlags & kAiAfterburner) != 0)
        {
            fuel = sub(fuel, 4);
        }

        const int32_t height = pose.position.y;

        if (height < kLowHeight)
        {
            minSpeed = sar(shl(mul(sub(height, 0x100), low), 4), 14);
        }
        else
        {
            int32_t floor = type.ai.minSpeed;

            if (height < kLeastSpeedHeight)
            {
                floor = add(mulShift14Wide(
                                height, static_cast<int16_t>(static_cast<int16_t>(floor) - static_cast<int16_t>(low))),
                            low);
            }

            minSpeed = floor;
        }

        int32_t band = sar(pose.position.y, 16);

        if (band >= 7)
        {
            band = 7;
        }

        // Below the height 0 the original reads the words before its table (a destroyed aircraft's dive into the sea,
        // `DUR_ASHP`: band -1, 0 there); below -8 bands (16 km down, never reached) the farthest of them is taken.
        const int32_t kBands = static_cast<int32_t>(data::kAircraftSpeedBands);

        maxSpeed = band >= 0 ? type.ai.maxSpeeds[static_cast<size_t>(band)]
                             : type.ai.belowMaxSpeeds[static_cast<size_t>(band < -kBands ? 0 : kBands + band)];
    }

    int32_t result = 0;

    if (mode == kAiFormation && phase == kGlued)
    {
        if (--slowIn < 0)
        {
            slowIn = 0xF;
        }

        result = runMode(world);
    }
    else
    {
        velocity = alongNose(pose.axes, speed);

        if (holdSteps > 0)
        {
            --holdSteps;
            return StepResult::Going;
        }

        trimAlpha = 0;
        rates.x = 0;

        if (--slowIn < 0)
        {
            slowPart(world);
        }

        manoeuvreTime = sub(manoeuvreTime, 1);
        reaimIn = sub(reaimIn, 1);

        if (terrainIn != 0)
        {
            result = runMode(world);
        }
        else
        {
            // The terrain ahead asked to climb now.
            if (climbTo(world, wantedHeight, 0) != 0)
            {
                terrainIn = kTerrainLookAgain;
            }

            result = 0;
        }

        // The angle of attack toward twice the pitch rate and the trim, -5..+4 a step.
        const int16_t current = alpha;
        int16_t towards = static_cast<int16_t>(rates.z * 2 - current + static_cast<int16_t>(trimAlpha));

        if (towards < -5)
        {
            alpha = static_cast<int16_t>(current - 5);
        }
        else
        {
            if (towards >= 4)
            {
                towards = 4;
            }

            alpha = static_cast<int16_t>(towards + current);
        }

        const int16_t yaw = wantedRates.y;

        if (yaw < -kMostRate)
        {
            wantedRates.y = -kMostRate;
        }
        else
        {
            wantedRates.y = yaw >= kMostRate ? static_cast<int16_t>(kMostRate) : yaw;
        }

        const int16_t pitchRate = wantedRates.z;

        if (pitchRate < -kMostRate)
        {
            wantedRates.z = -kMostRate;
        }
        else
        {
            int32_t capped = pitchLimit;

            if (capped >= pitchRate)
            {
                capped = pitchRate;
            }

            wantedRates.z = static_cast<int16_t>(capped);
        }
    }

    if (result == -1)
    {
        // The waypoint done: the next (an end of a loop with fuel back to the loop's beginning; in files after FM11 a
        // waypoint kept while off the route); past the last the aircraft leaves its flight and is finished.
        if (route[waypoint].kind == kAiPointLoopEnd && fuel != 0)
        {
            const int16_t count = waypointCount;
            int32_t index = 0;

            if (count > 0)
            {
                while (route[index].kind != kAiPointLoopBegin)
                {
                    ++index;

                    if (count <= index)
                    {
                        break;
                    }
                }
            }

            if (count > index)
            {
                waypoint = static_cast<int16_t>(index - 1);
            }
        }

        if (world.version <= data::MissionVersion::FM11 || (aiFlags & kAiOffRoute) == 0)
        {
            ++waypoint;
        }
        else
        {
            aiFlags &= ~kAiOffRoute;
        }

        result = 0;

        if (waypointCount <= waypoint)
        {
            --waypoint;
            result = 1;
            leaveFlight(world);
        }

        setWaypoint(world, route[waypoint].kind);
    }

    if ((type.flags & kTypeTailGunner) != 0)
    {
        tailGunnerStep(world);
    }

    // The decoys its missile defence asked for, when their time comes.
    if (decoyIn != 0)
    {
        decoyIn = sub(decoyIn, 1);

        if (decoyIn == 0)
        {
            dropDecoys(world, *this);
        }
    }

    watchThreat(world);

    collision.countdown = static_cast<int16_t>(collision.countdown - 1);

    if (collision.countdown <= 0 && collision.check(world, *this) != CollisionHit::None)
    {
        // The crash explodes where it is (the check put it onto the ground), then the flight goes on without it.
        explode(world, *this, pose.position, world.game.weapons.crashWarhead, nullptr);
        leaveFlight(world);

        return StepResult::Finished;
    }

    aircraftVelocity = alongNose(pose.axes, speed);

    if (result == 1)
    {
        return StepResult::Finished;
    }

    return result == 2 ? StepResult::FlightOver : StepResult::Going;
}

void AiAircraft::tailGunnerStep(World& world)
{
    SimObject* const followed = target.get();

    if (followed == nullptr)
    {
        // Its search at the countdown's end.
        radarIn = sub(radarIn, 1);

        if (radarIn >= 0)
        {
            return;
        }
    }
    else
    {
        if ((followed->flags & kObjectMoving) == 0)
        {
            return;
        }

        if ((followed->flags & kObjectTarget) == 0)
        {
            target.set(nullptr);
            return;
        }

        measure(*followed);

        if (targetRange < kTailGunReach)
        {
            if (targetCos < kTailGunBehind && mode != kAiDestroyed)
            {
                fireGun(world);
            }

            return;
        }

        if (targetRange < kTailGunLetGo)
        {
            const int32_t waited = radarIn;

            radarIn = add(waited, 1);

            if (waited <= kTailGunWait)
            {
                return;
            }
        }
    }

    target.set(findTarget(world, nullptr, 0));
}

void AiAircraft::oldStep(World&)
{
    pose.position = add(pose.position, Vector3i{velocity.x, velocity.y, velocity.z});

    const int16_t roll = wantedRates.x;

    rates.x = roll;
    halfWay(rates.z, wantedRates.z);
    halfWay(rates.y, wantedRates.y);

    Axes& a = pose.axes;
    const int32_t k = roll;
    const int32_t ax = a.axis[2].x;
    const int32_t ay = a.axis[2].y;
    const int32_t az = a.axis[2].z;

    // The up axis rolled about the nose, then the nose turned by the yaw about axis 2 and the pitch about the new up.
    const int16_t upY = static_cast<int16_t>(sar(mul(ay, k), 14) + a.axis[1].y);

    a.axis[1].y = upY;

    const int16_t upX = static_cast<int16_t>(sar(mul(ax, k), 14) + a.axis[1].x);

    a.axis[1].x = upX;

    const int16_t upZ = static_cast<int16_t>(sar(mul(az, k), 14) + a.axis[1].z);

    a.axis[1].z = upZ;

    const int32_t yaw = static_cast<int16_t>(-rates.y);
    const int32_t pitch = rates.z;
    const int16_t noseX = static_cast<int16_t>(sar(mul(ax, yaw), 14) + a.axis[0].x);
    const int16_t noseY = static_cast<int16_t>(sar(mul(ay, yaw), 14) + a.axis[0].y);
    const int16_t noseZ = static_cast<int16_t>(sar(mul(az, yaw), 14) + a.axis[0].z);

    a.axis[0].x = static_cast<int16_t>(sar(mul(int32_t{upX}, pitch), 14) + noseX);
    a.axis[0].y = static_cast<int16_t>(sar(mul(int32_t{upY}, pitch), 14) + noseY);
    a.axis[0].z = static_cast<int16_t>(sar(mul(int32_t{upZ}, pitch), 14) + noseZ);
    orthonormalize(a);
}

void AiAircraft::flightModelStep(World&)
{
    poseFine.position = add(poseFine.position, Vector3i{velocity.x, velocity.y, velocity.z});
    pose.position = positionFromFine(poseFine.position);

    const int16_t roll = wantedRates.x;

    rates.x = roll;
    halfWay(rates.z, wantedRates.z);
    halfWay(rates.y, wantedRates.y);

    AxesFine& a = poseFine.axes;

    addScaledFine(a.axis[1], roll, a.axis[2]);
    addScaledFine(a.axis[0], -int32_t{rates.y}, a.axis[2]);
    addScaledFine(a.axis[0], rates.z, a.axis[1]);
    orthonormalizeFine(a);
    pose.axes = fromFine(a);
}

void AiAircraft::predictDrawn(int32_t aheadMs, bool running)
{
    drawn = pose;

    if (running)
    {
        drawn.position = add(drawn.position, predictedShift(aircraftVelocity, aheadMs));
    }
}

SimObject* AiAircraft::radarTarget(World&)
{
    return lockTime != 0 ? target.get() : nullptr;
}

void AiStore::reset()
{
    for (size_t i = 0; i < count; ++i)
    {
        aircraft[i].~AiAircraft();
        new (&aircraft[i]) AiAircraft();
    }

    count = 0;
}

AiAircraft* AiStore::newAircraft()
{
    return count < aircraft.size() ? &aircraft[count++] : nullptr;
}

const AiAircraft* AiStore::find(const SimObject* object) const
{
    for (size_t i = 0; i < count; ++i)
    {
        if (object == &aircraft[i])
        {
            return &aircraft[i];
        }
    }

    return nullptr;
}

} // namespace reborn::sim
