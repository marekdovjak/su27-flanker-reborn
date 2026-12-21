#include "sim/PlayerAircraft.h"

#include "core/X86.h"
#include "sim/Atmosphere.h"
#include "sim/GameData.h"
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
constexpr int32_t kOnGroundBelow = 0x140; // a place lower than this stands on the ground
constexpr int32_t kSmallAlpha = 0xE3;     // below it the nose is pushed, not turned
constexpr int32_t kAlphaPushDivisor = 0xA2F;
constexpr int32_t kHighestAltitude = 23000; // metres
constexpr int32_t kTrimmedAlpha = 0x2EA7C;  // in the air: alpha = this / the scaled pressure
constexpr int32_t kCobraLeastPressure = 500;
constexpr int32_t kCobraMostPressure = 0x4B0;
constexpr int32_t kCobraMostMach = 0xD99;
constexpr int16_t kMilitaryThrottle = 0xDE8; // in the air the throttle starts at military power
constexpr uint32_t kJammerPod = 0x28; // the weapon type of the jammer pod (Sorb)
constexpr int32_t kApproachEntry = 640000;   // the approach's first point out along the runway
} // namespace

// The altitude in metres of a height in world units, 1..23,000.
int32_t altitudeOfHeight(int32_t y)
{
    if (static_cast<int32_t>(static_cast<uint32_t>(y) & 0xFFFFFFE0u) < 0x20)
    {
        return 1;
    }
    const int32_t metres = sar(y, 5);
    return metres >= kHighestAltitude ? kHighestAltitude : metres;
}

void Switches::reset(uint16_t bits, uint32_t now, const std::array<int16_t, 7>& wholeTravel)
{
    moving = 0;
    on = static_cast<uint16_t>(bits & kParts);
    clock = static_cast<int32_t>(now);
    for (size_t i = 0; i < travel.size(); ++i)
    {
        travel[i] = (bits & 1) != 0 ? wholeTravel[i] : int16_t{0};
        bits = static_cast<uint16_t>(bits >> 1);
    }
}

void Switches::advance(uint32_t now, const std::array<int16_t, 7>& wholeTravel)
{
    const int32_t clockNow = static_cast<int32_t>(now);
    if ((moving & kParts) != 0)
    {
        const int32_t ticks = x86::sub(clockNow, clock);
        if (ticks == 0)
        {
            return;
        }
        // The clocks compared signed.
        if (clockNow < clock || ticks > kLongestTicks)
        {
            reset(on, now, wholeTravel);
            return;
        }
        for (size_t i = 0; i < travel.size(); ++i)
        {
            const uint16_t bit = static_cast<uint16_t>(1u << i);
            if ((moving & bit) == 0)
            {
                continue;
            }
            if ((on & bit) != 0)
            {
                travel[i] = static_cast<int16_t>(static_cast<uint16_t>(travel[i] + ticks));
                if (wholeTravel[i] <= travel[i])
                {
                    travel[i] = wholeTravel[i];
                    moving = static_cast<uint16_t>(moving & ~bit);
                }
            }
            else if (travel[i] > ticks)
            {
                travel[i] = static_cast<int16_t>(travel[i] - ticks);
            }
            else
            {
                travel[i] = 0;
                moving = static_cast<uint16_t>(moving & ~bit);
            }
        }
    }
    clock = clockNow;
}

void Switches::startMoving(uint16_t bits)
{
    const uint16_t now = static_cast<uint16_t>((bits & kParts) | moving);
    moving = (now & kParts) != 0 ? static_cast<uint16_t>(now | kChanged) : now;
}

void Switches::set(uint16_t bits, uint32_t now, const std::array<int16_t, 7>& wholeTravel)
{
    advance(now, wholeTravel);
    startMoving(bits);
    on = static_cast<uint16_t>(on | bits);
}

void Switches::clear(uint16_t bits, uint32_t now, const std::array<int16_t, 7>& wholeTravel)
{
    advance(now, wholeTravel);
    startMoving(bits);
    on = static_cast<uint16_t>(on & ~bits);
}

void Switches::toggle(uint16_t bits, uint32_t now, const std::array<int16_t, 7>& wholeTravel)
{
    advance(now, wholeTravel);
    startMoving(bits);
    on = static_cast<uint16_t>(on ^ bits);
}

bool PlayerAircraft::place(World& world, const Vector3i& position, uint16_t startHeading, size_t type,
                           const FlightGroup& flightGroup, int16_t firstWaypoint, bool leader)
{
    const GameData& game = world.game;
    const data::FlightModelTables& tables = game.tables.flight;
    const TrigTables trig = game.trigTables();
    const data::AircraftTypeData& aircraftType = game.tables.aircraftTypes[type];

    // PlayerAircraft_init's own part before the aircraft's: the aerodynamics' constants and the tables' first rows,
    // no failures, no cockpit flags, the leading edge in; the group's extra values. (The keys' state and the controls'
    // reader: M3 steps 5 and 8. The decoys: M6c.)
    aero = Aerodynamics{};
    aero.betaSideForce = tables.betaSideForce;
    aero.rudderYaw = tables.rudderYaw;
    aero.pitchStabilityBase = tables.pitchStabilityBase;
    aero.pitchDamping = tables.pitchDamping;
    aero.groundLift = tables.groundLift;
    aero.groundPitch = tables.groundPitch;
    // The pilot's controls cleared (the keyboard reads them: the joystick comes with the platform's input).
    world.input.clear();
    failures = 0;
    cockpit = 0;
    leadingEdge = 0;
    leadingEdgeTarget = 0;
    groupExtra = flightGroup.extra;

    // Aircraft_init.
    group = flightGroup.record;
    typeIndex = type;
    route = flightGroup.route.data();
    hasLeader = leader;
    joinId = 0;
    flags = (static_cast<uint32_t>(game.kinds[aircraftType.kind & 0x1FF].flags) & ~uint32_t{data::kKindOwnBits}) |
            kObjectAircraft | kObjectMovingParts;
    number = flightGroup.record.number;
    waypointCount = flightGroup.record.waypoints;
    side = flightGroup.record.side;
    speed = flightGroup.route[0].speed;

    pose.axes = identityAxes();
    pose.position = position;
    turnHeading(trig, pose.axes, static_cast<int16_t>(startHeading));
    const int32_t along = static_cast<int16_t>(speed);
    velocity = {static_cast<int16_t>(sar(mul(int32_t{pose.axes.axis[0].x}, along), 14)),
                static_cast<int16_t>(sar(mul(int32_t{pose.axes.axis[0].y}, along), 14)),
                static_cast<int16_t>(sar(mul(int32_t{pose.axes.axis[0].z}, along), 14))};
    alpha = 0;
    beta = 0;
    tailId = 0;
    targetId = 0;
    flightFlags = 0;
    rates = {0, 0, 0};
    if (pose.position.y < kOnGroundBelow)
    {
        switches.reset(Switches::kGear, world.clock, game.tables.switchTravel);
        waypoint = 0;
        pose.position.y = aircraftType.groundHeight;
    }
    else
    {
        switches.reset(0, world.clock, game.tables.switchTravel);
        waypoint = firstWaypoint == 0 ? int16_t{1} : firstWaypoint;
        if (leader)
        {
            waypoint = 0;
        }
    }
    poseFine.position = positionToFine(pose.position);
    poseFine.axes = toFine(pose.axes);
    drawn = pose;
    if (!stations.load(flightGroup.extra, game.tables))
    {
        return false;
    }
    // A jammer pod carried jams (its level 2).
    if (stations.select(kJammerPod, static_cast<uint16_t>(aircraftType.stationCount), game.tables) >= 0)
    {
        ecm = static_cast<uint8_t>(ecm | kEcmPod | kEcmPodChanged);
    }

    // PlayerAircraft_init's part after it.
    if (world.version > data::MissionVersion::FM12)
    {
        flags |= kObjectPlayer;
    }
    fmPose = pose;
    path = transpose(fmPose.axes);
    fmPoseFine.axes = toFine(fmPose.axes);
    pathFine = transpose(fmPoseFine.axes);
    speedFine = shl(speed, 14);
    altitude = altitudeOfHeight(pose.position.y);
    heightAboveGround = 0;
    groundHeight = 0;
    smoothedAltitude = altitude;
    accel = {0, 0x80, 0};
    wind = {0, 0, 0};
    turbulence = 0;
    alphaRate = 0;
    slowStepIn = 0;
    airDensity = 0x1000;
    const AirData air = airAt(world.atmosphere, altitude, speed);
    mach = air.mach;
    airDensity = air.density;
    engines.reset();
    engines.maxThrust = tables.thrustRows[0].maxThrust;
    engines.afterburnerThrust = tables.thrustRows[0].afterburnerThrust;
    // The fuel: the group's pilot bytes 4..7 as a 32-bit value, in kg.
    const std::array<uint8_t, 8>& pilots = flightGroup.record.pilots;
    const uint32_t fuelKg = static_cast<uint32_t>(pilots[4]) | static_cast<uint32_t>(pilots[5]) << 8 |
                            static_cast<uint32_t>(pilots[6]) << 16 | static_cast<uint32_t>(pilots[7]) << 24;
    engines.fuel = shl(static_cast<int32_t>(fuelKg), 10);
    engines.state = {EngineState::Running, EngineState::Running};
    engines.thrustAndFuel(tables, world.atmosphere, mach, altitude);
    if ((switches.on & Switches::kGear) != 0)
    {
        regime = kRegimeGround;
    }
    else
    {
        regime = kRegimeFlight;
        engines.rpm = {Engines::kMilitaryRpm, Engines::kMilitaryRpm};
        engines.thrust = {engines.maxThrust, engines.maxThrust};
        world.input.throttle = kMilitaryThrottle;
        qScaled = sar(mul(sar(mul(airDensity, speed), 12), speed), 6);
        if (qScaled != 0)
        {
            alpha = static_cast<int16_t>(x86::idiv(x86::Dividend<int32_t>{kTrimmedAlpha}, qScaled).quotient);
        }
    }
    updatePose(game);
    oldPosition = {shl(fmPose.position.x, 2), shl(fmPose.position.y, 2), shl(fmPose.position.z, 2)};
    fmPosition = {shl(oldPosition.x, 3), shl(oldPosition.y, 3), shl(oldPosition.z, 3)};
    // The stores of the record's extra count (the original's loop, not the stations' own count).
    massFine =
        add(add(engines.fuel, tables.emptyMass), stations.storesMass(flightGroup.record.extraCount, game.tables));
    aero.storesDrag = stations.storesDrag(flightGroup.record.extraCount, game.tables);
    mass = sar(massFine, 12);
    emptyMassRatio =
        x86::idiv(
            x86::Dividend<int32_t>{shl(static_cast<int32_t>(static_cast<uint32_t>(tables.emptyMass) & 0xFFFFF000u), 2)},
            mass)
            .quotient;
    // (The collision check's state: with the collisions, M6.)
    autopilot.reset();
    // (The fire control: M6c.)
    initNavigation(world);
    updateSwitches(world);
    world.playerPlaced = true;
    cockpit = static_cast<uint16_t>((cockpit & ~kCockpitEjected) | kCockpitMessages);
    if (world.bareKindFlag && aero.storesDrag == 0)
    {
        kind = 0xFF;
    }
    return true;
}

void PlayerAircraft::initNavigation(const World& world)
{
    navigation.mode = 0;
    // The route's last point (a route of no points: its first, where the original reads before the route).
    const int32_t home = world.airfields.nearest(route[waypointCount == 0 ? 0 : waypointCount - 1].position);
    navigation.home = home;
    if (home >= 0)
    {
        const data::AirfieldData& homeField = world.airfields.slot(static_cast<size_t>(home));
        const TrigTables trig = world.game.trigTables();
        const int32_t sin = static_cast<int16_t>(sine(trig, homeField.heading));
        const int32_t cos = static_cast<int16_t>(cosine(trig, homeField.heading));
        navigation.approachEntry = {sub(homeField.position.x, mulShift14Wide(kApproachEntry, cos)),
                                    homeField.position.y,
                                    sub(homeField.position.z, mulShift14Wide(kApproachEntry, sin))};
    }
    airfield = (switches.on & Switches::kGear) == 0 ? -1 : world.airfields.nearest(pose.position);
}

void PlayerAircraft::updateSwitches(const World& world)
{
    const std::array<int16_t, 7>& whole = world.game.tables.switchTravel;
    switches.advance(world.clock, whole);
    switches.moving = static_cast<uint16_t>(switches.moving & (Switches::kParts | Switches::kChanged));
    // (The switches' lamps, the moving ones blinking: with the cockpit, M6c.)
    switchEffects.drag = 0;
    switchEffects.lift = 0;
    switchEffects.pitchMoment = 0;
    for (size_t i = 0; i < data::kSwitchEffects; ++i)
    {
        const data::SwitchEffect& effect = world.game.tables.flight.switchEffects[i];
        const int32_t part = static_cast<int16_t>(
            x86::idiv(x86::Dividend<int32_t>{shl(int32_t{switches.travel[i]}, 14)}, int32_t{whole[i]}).quotient);
        switchEffects.drag = add(switchEffects.drag, sar(mul(effect.drag, part), 14));
        switchEffects.lift = add(switchEffects.lift, sar(mul(effect.lift, part), 14));
        switchEffects.pitchMoment = add(switchEffects.pitchMoment, sar(mul(effect.pitchMoment, part), 14));
    }
}

void PlayerAircraft::startCobra()
{
    if (regime == kRegimeFlight && qScaled > kCobraLeastPressure && qScaled < kCobraMostPressure &&
        mach < kCobraMostMach && (lamps & kLampAutopilots) == 0 && (failures & kFailEngines) == 0)
    {
        const int32_t rate = x86::idiv(x86::Dividend<int32_t>{mul(qScaled, 20)}, speed).quotient;
        cobraRate = rate;
        regime = kRegimeCobra;
        alphaRate = rate;
        // (The cockpit's alert: M6c.)
    }
}

void PlayerAircraft::startFalling()
{
    rates.x = 0xCC;
    regime = kRegimeDestroyed;
    accel = {0, 0, 0};
    betaTarget = 0;
    alphaTarget = 0;
}

void PlayerAircraft::updatePose(const GameData& game)
{
    const TrigTables trig = game.trigTables();
    bodyAxes = identityAxes();
    turnHeading(trig, bodyAxes, beta);
    turnPitch(trig, bodyAxes, alpha);
    if (regime != kRegimeFalling)
    {
        pose.axes = fmPose.axes;
        turnHeading(trig, pose.axes, beta);
        const int16_t a = alpha;
        const int16_t magnitudeOfA = a < 0 ? x86::neg(a) : a;
        if (magnitudeOfA < kSmallAlpha)
        {
            // |a| < 0xE3: a << 14 fits and the division cannot fault.
            const int32_t pushBy = static_cast<int16_t>(shl(int32_t{a}, 14) / kAlphaPushDivisor);
            Vector3s& nose = pose.axes.axis[0];
            const Vector3s& up = pose.axes.axis[1];
            nose.x = x86::add(nose.x, static_cast<int16_t>(sar(mul(int32_t{up.x}, pushBy), 14)));
            nose.y = x86::add(nose.y, static_cast<int16_t>(sar(mul(int32_t{up.y}, pushBy), 14)));
            nose.z = x86::add(nose.z, static_cast<int16_t>(sar(mul(int32_t{up.z}, pushBy), 14)));
            orthonormalize(pose.axes);
        }
        else
        {
            turnPitch(trig, pose.axes, a);
        }
    }
    if (regime == kRegimeGround)
    {
        const data::GearContact& gear = game.tables.gearContact;
        fmPose.position.y = gear.contactHeight;
        fmPoseFine.position.y = shl(gear.contactHeight, 3);
        const Vector3s contact = toOuter(pose.axes, gear.point);
        pose.position = {sub(fmPose.position.x, int32_t{contact.x}), sub(gear.poseHeight, int32_t{contact.y}),
                         sub(fmPose.position.z, int32_t{contact.z})};
    }
    else
    {
        pose.position = fmPose.position;
    }
    poseFine.axes = toFine(pose.axes);
    poseFine.position = positionToFine(pose.position);
}

void Warnings::set(int32_t warning, int32_t warningSteps)
{
    const uint32_t bit = 1u << (static_cast<uint32_t>(warning) & 0x1F);
    if ((bit & kAll) == 0)
    {
        return;
    }
    bits = static_cast<uint16_t>(bits | bit);
    if (warning >= kCaution && warning <= kLaunch)
    {
        steps[static_cast<size_t>(warning - kCaution)] = warningSteps;
    }
}

void Warnings::clear()
{
    bits = 0;
    steps = {0, 0, 0};
}

void Warnings::countDown()
{
    if (bits == 0)
    {
        return;
    }
    uint16_t left = bits;
    for (int32_t warning = kCaution; warning <= kLaunch; ++warning)
    {
        const uint16_t bit = static_cast<uint16_t>(1u << warning);
        int32_t& count = steps[static_cast<size_t>(warning - kCaution)];
        if ((bits & bit) != 0)
        {
            count = x86::sub(count, 1);
            if (count <= 0)
            {
                left = static_cast<uint16_t>(left & ~bit);
            }
        }
    }
    bits = left;
}

} // namespace reborn::sim
