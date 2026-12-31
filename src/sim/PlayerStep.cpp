// The player's aircraft's 1/16 s step, its own part of the step (the ground below, the autopilot's release on the
// ground, the controls, the cockpit's flags) and the two moves: the older modes' once a step and live flight's 128 Hz
// one (.claude/docs/flight-model.md "The step", "The moves").
#include "core/X86.h"
#include "sim/Atmosphere.h"
#include "sim/GameData.h"
#include "sim/Ground.h"
#include "sim/Hits.h"
#include "sim/PlayerAircraft.h"
#include "sim/Trail.h"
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

int32_t altitudeOfHeight(int32_t y);

namespace
{
constexpr int32_t kSlowStep = 0x10;           // the work done every 16th step
constexpr int32_t kGearWarningAboveQ = 0x708; // the gear down above this pressure: the caution
constexpr int32_t kAreaShift = 5;             // the pressure per mass: ((qArea / mass) << 5) / 0x9C
constexpr int32_t kPerMassDivisor = 0x9C;
constexpr int32_t kPitotMost = 0xAAA;      // the doubled pressure the controls feel at most
constexpr int32_t kTurbulenceAbove = 0x14; // metres above the ground: below them no turbulence
constexpr int32_t kWindFromGround = 0x800; // metres above the ground: below them a wind up from the ground
constexpr int32_t kWindFromGroundMost = 0x14;
constexpr int32_t kLeadingEdgeMach = 0xE66; // above it the leading edge stays in
constexpr int32_t kLeadingEdgeOut = 0x222;  // its full travel
constexpr int32_t kLeadingEdgeFrom = 0xB6;  // by alpha from here
constexpr int32_t kLeadingEdgeTo = 0x2D8;
constexpr int32_t kGroundEffectBelow = 0x20; // metres
constexpr int32_t kGroundEffectLeast = 0x800;
constexpr int32_t kChuteSlowest = 0x32; // the chute drops below this speed and above the next
constexpr int32_t kChuteFastest = 200;
constexpr int32_t kAfterburnerRpm = 0x1004; // switch 0x20 follows the left engine's rpm above it
constexpr int32_t kRefuelStep = 0x3200;
constexpr int32_t kFuelMost = 0x8CA000;
constexpr int32_t kRollStep = 0x200;     // a larger roll rate is turned in steps of it
constexpr int32_t kSpeedOfGForce = 0x9C; // the speed's change per acceleration unit
constexpr int32_t kTurnPerG = 0x4E7A;    // the turn rate per g: this / the speed
constexpr uint32_t kSightClock = 0x7F;   // the clock's bits 0: the enemies near see the player
constexpr int32_t kSightReach = 160000;

int32_t divide(int32_t a, int32_t b)
{
    return x86::idiv(x86::Dividend<int32_t>{a}, b).quotient;
}

// |v| of a 16-bit value in 16 bits: -0x8000 stays itself.
int16_t magnitude16(int16_t v)
{
    return static_cast<int16_t>(v < 0 ? x86::neg(int32_t{v}) : int32_t{v});
}

int16_t short16(int32_t v)
{
    return static_cast<int16_t>(v);
}

// Short axes 0 and 1 turned by a rate (the cross product added), then corrected.
void turnShortAxes(Axes& axes, const Vector3s& rate)
{
    const Vector3s nose = cross14(axes.axis[0], rate);
    const Vector3s up = cross14(axes.axis[1], rate);

    axes.axis[0] = {x86::add(axes.axis[0].x, nose.x), x86::add(axes.axis[0].y, nose.y),
                    x86::add(axes.axis[0].z, nose.z)};
    axes.axis[1] = {x86::add(axes.axis[1].x, up.x), x86::add(axes.axis[1].y, up.y), x86::add(axes.axis[1].z, up.z)};
    reorthogonalize(axes);
}

void turnFineAxes(AxesFine& axes, const Vector3s& rate)
{
    const Vector3i nose = crossFine(axes.axis[0], rate);
    const Vector3i up = crossFine(axes.axis[1], rate);

    axes.axis[0] = fixed::add(axes.axis[0], nose);
    axes.axis[1] = fixed::add(axes.axis[1], up);
    reorthogonalizeFine(axes);
}

// The path's axes turned by the rates: a roll rate above kRollStep in steps of it, the rest first with the other
// rates.
template <typename AxesType, typename Turn>
void turnByRates(AxesType& axes, const Vector3s& rates, int32_t rollRate, Turn turn)
{
    if (rollRate <= kRollStep)
    {
        turn(axes, rates);
        return;
    }

    uint32_t steps = static_cast<uint32_t>(rollRate - 1) >> 9;
    int32_t first = sub(rollRate, static_cast<int32_t>(steps << 9));
    int32_t step = kRollStep;

    if (rates.x < 0)
    {
        first = x86::neg(first);
        step = -kRollStep;
    }

    turn(axes, Vector3s{static_cast<int16_t>(first), rates.y, rates.z});

    const Vector3s roll{static_cast<int16_t>(step), 0, 0};

    for (; steps != 0; --steps)
    {
        turn(axes, roll);
    }
}
} // namespace

StepResult PlayerAircraft::step(World& world)
{
    const GameData& game = world.game;
    const data::FlightModelTables& tables = game.tables.flight;
    const TrigTables trig = game.trigTables();
    int32_t result = 0;

    if (health > 0)
    {
        // The cursor buttons pressed (the keys , / ; . or a track's) turn the current view: numpad 4, 6, 8, 2.
        if (!world.viewKeysBlocked && (world.input.keys & kButtonCursors) != 0)
        {
            constexpr uint16_t kButtons[] = {kButtonCursorLeft, kButtonCursorRight, kButtonCursorUp, kButtonCursorDown};
            constexpr uint8_t kTurns[] = {kKeyNum4, kKeyNum6, kKeyNum8, kKeyNum2};

            for (size_t i = 0; i < 4; ++i)
            {
                if ((world.input.keys & kButtons[i]) != 0 && world.viewKeys != nullptr)
                {
                    world.viewKeys->viewCommand(world, kTurns[i]);
                }
            }

            world.input.keys = static_cast<uint16_t>(world.input.keys & ~kButtonCursors);
        }

        // The joystick's buttons for the commands of the keys C and B (a track's too).
        if ((world.input.keys & (kButtonGun | kButtonAirbrake)) != 0)
        {
            if ((world.input.keys & kButtonGun) != 0)
            {
                command(world, kKeyC);
            }

            if ((world.input.keys & kButtonAirbrake) != 0)
            {
                command(world, kKeyB);
            }

            world.input.keys = static_cast<uint16_t>(world.input.keys & ~(kButtonGun | kButtonAirbrake));
        }

        result = update(world);
    }

    if (switches.moving != 0)
    {
        updateSwitches(world);
    }

    const int32_t y = pose.position.y;
    const int32_t fineSpeed = sar(speedFine, 14);

    speed = fineSpeed;
    altitude = altitudeOfHeight(y);
    heightAboveGround = sub(altitude, groundHeight);
    smoothedAltitude = add(sar(sub(altitude, smoothedAltitude), 5), smoothedAltitude);
    dynamicPressure = sar(mul(sar(mul(airDensity, fineSpeed), 12), fineSpeed), 1);

    const int16_t indicated = static_cast<int16_t>(squareRoot(static_cast<uint32_t>(mul(dynamicPressure, 2))));

    indicatedSpeed = indicated;

    const int32_t pressure = dynamicPressure;
    const int32_t scaled = sar(pressure, 5);

    pressureControl = scaled;
    qScaled = scaled;

    if ((failures & kFailPitot) != 0)
    {
        indicatedSpeed = static_cast<int16_t>(x86::sub(indicated, static_cast<int16_t>(indicated >> 2)));

        const int32_t doubled = mul(scaled, 2);

        pressureControl = doubled >= kPitotMost ? kPitotMost : doubled;
    }

    pressureArea = mul(tables.areaFactor, pressure);
    pressurePerMass = divide(shl(divide(pressureArea, mass), kAreaShift), kPerMassDivisor);
    pressurePerMass4 = shl(pressurePerMass, 2);
    bodyAccel = toInner(bodyAxes, accel);

    const bool wholeNumbers = world.corrections.has(data::Correction::Rounding);
    const int32_t sideways =
        bodyAccel.z != -1 || wholeNumbers ? int32_t{bodyAccel.z} : 0; // -1 counts as 0: the original's slip

    slip = arctangent(trig, sideways, magnitude16(bodyAccel.y));

    if (slowStepIn == 0)
    {
        const int32_t emptyNow =
            divide(shl(static_cast<int32_t>(static_cast<uint32_t>(tables.emptyMass) & 0xFFFFF000u), 2), mass);

        emptyMassRatio = add(sar(sub(emptyNow, emptyMassRatio), 3), emptyMassRatio);

        const AirData air = airAt(world.atmosphere, altitude, speed);

        mach = air.mach;
        airDensity = air.density;

        // The tables' rows at or below the Mach number (this code stops at the tables' ends; no flight reaches them).
        while (aero.dragRow > 0 && mach < tables.dragRows[aero.dragRow].mach)
        {
            --aero.dragRow;
        }

        while (aero.dragRow + 1 < data::kDragRows && tables.dragRows[aero.dragRow + 1].mach < mach)
        {
            ++aero.dragRow;
        }

        const data::DragRow& drag = tables.dragRows[aero.dragRow];
        int32_t above = sub(int32_t{mach}, drag.mach);

        aero.zeroLiftDrag = add(sar(mul(drag.zeroLiftDragSlope, above), 12), drag.zeroLiftDrag);
        aero.inducedDrag = add(sar(mul(drag.inducedDragSlope, above), 12), drag.inducedDrag);
        aero.liftSlopeBase = add(sar(mul(drag.liftSlopeSlope, above), 12), drag.liftSlope);

        while (aero.limitRow > 0 && mach < tables.limitRows[aero.limitRow].mach)
        {
            --aero.limitRow;
        }

        while (aero.limitRow + 1 < data::kLimitRows && tables.limitRows[aero.limitRow + 1].mach < mach)
        {
            ++aero.limitRow;
        }

        const data::LimitRow& limit = tables.limitRows[aero.limitRow];

        // (The original goes on from the drag row's Mach number.)
        above = sub(int32_t{mach}, world.corrections.has(data::Correction::AlphaLimit) ? limit.mach : drag.mach);
        aero.rollGain = add(sar(mul(limit.rollGainSlope, above), 12), limit.rollGain);
        aero.alphaLimit = add(sar(mul(limit.alphaLimitSlope, above), 12), limit.alphaLimit);

        massFine = sub(massFine, engines.thrustAndFuel(tables, world.atmosphere, mach, altitude));
        mass = sar(massFine, 12);

        const Wind there = windAt(world.atmosphere, pose.position.y);

        turbulence = there.turbulence;
        wind = there.wind;

        const int32_t region =
            world.ground != nullptr
                ? world.ground->regionHeight(pose.position.z, pose.position.x, RegionDetail::Cell).height
                : 0;

        if (region != 0 && turbulence == 0)
        {
            const int32_t aboveGround = heightAboveGround;

            if (aboveGround < kTurbulenceAbove)
            {
                turbulence = 0;
            }
            else if (mul(region, 2) > pose.position.y)
            {
                const int32_t gust = static_cast<int16_t>(static_cast<int16_t>(length(wind)) >> 1);
                const int32_t most = world.atmosphere.turbulenceLimit;

                turbulence = most >= gust ? gust : most;
            }
            else if (aboveGround < kWindFromGround)
            {
                turbulence = 0;

                int32_t up = sar(groundHeight, 3);

                if (up >= kWindFromGroundMost)
                {
                    up = kWindFromGroundMost;
                }

                wind.y = static_cast<int16_t>(
                    sar(mul(sub(kWindFromGround, aboveGround), int32_t{static_cast<int16_t>(up)}), 12));
            }
        }

        aero.zeroLiftAlpha = 0;

        if (mach > kLeadingEdgeMach)
        {
            leadingEdgeTarget = 0;
        }
        else if ((switches.on & Switches::kFlaps) != 0)
        {
            leadingEdgeTarget = kLeadingEdgeOut;
        }
        else if (alpha < kLeadingEdgeFrom)
        {
            leadingEdgeTarget = 0;
        }
        else if (alpha > kLeadingEdgeTo)
        {
            leadingEdgeTarget = kLeadingEdgeOut;
        }
        else
        {
            leadingEdgeTarget = alpha - kLeadingEdgeFrom;
        }

        slowStepIn = kSlowStep;
    }

    leadingEdge = add(sar(sub(leadingEdgeTarget, leadingEdge), 4), leadingEdge);

    // The path's step: along the path's nose, with the wind and the turbulence's gust off the ground.
    const int32_t along = static_cast<int16_t>(sar(speedFine, 12));
    const int32_t pathX = sar(mul(int32_t{fmPose.axes.axis[0].x}, along), 14);
    const int32_t pathY = sar(mul(int32_t{fmPose.axes.axis[0].y}, along), 14);
    const int32_t pathZ = sar(mul(int32_t{fmPose.axes.axis[0].z}, along), 14);

    if (regime == kRegimeGround)
    {
        fmStep = {short16(pathX), short16(pathY), short16(pathZ)};
    }
    else
    {
        fmStep = {x86::add(short16(mul(int32_t{wind.x}, 4)), short16(pathX)),
                  x86::add(short16(mul(int32_t{wind.y}, 4)), short16(pathY)),
                  x86::add(short16(mul(int32_t{wind.z}, 4)), short16(pathZ))};

        if (turbulence != 0)
        {
            const int32_t gust =
                sar(mul(turbulence, sine(trig, short16(mul(speed, static_cast<int32_t>(world.clock))))), 14);

            aero.zeroLiftAlpha = speed <= 10 ? 0 : sar(divide(shl(gust, 12), speed), 1);
            fmStep.y = x86::add(fmStep.y, short16(shl(gust, 2)));
        }

        speed = static_cast<int16_t>(static_cast<int16_t>(length(fmStep)) >> 2);
    }

    const Vector3s last = velocity;

    velocity = {static_cast<int16_t>(fmStep.x >> 2), static_cast<int16_t>(fmStep.y >> 2),
                static_cast<int16_t>(fmStep.z >> 2)};
    airVelocity = {static_cast<int16_t>(short16(pathX) >> 2), static_cast<int16_t>(short16(pathY) >> 2),
                   static_cast<int16_t>(short16(pathZ) >> 2)};
    aircraftVelocity = {short16(sub(mul(int32_t{velocity.x}, 2), int32_t{last.x})),
                        short16(sub(mul(int32_t{velocity.y}, 2), int32_t{last.y})),
                        short16(sub(mul(int32_t{velocity.z}, 2), int32_t{last.z}))};

    // The engines.
    Engines::Inputs engineInputs;

    engineInputs.throttle = controls.throttle;
    engineInputs.clock = world.clock;
    engineInputs.approachDistance = roughDistance(pose.position, navigation.approach.entry);
    stepEngines(world, engineInputs);

    if (engines.fuelLampLit)
    {
        engines.fuelLampLit = false;
        warnings.set(Warnings::kMaster, Warnings::kMasterSteps);
    }

    engines.meanThrust = sar(add(engines.thrust[0], engines.thrust[1]), 1);
    engines.dragMean = sar(add(engines.drag[0], engines.drag[1]), 1);
    thrust = sar(divide(shl(engines.meanThrust, 12), mass), 5);
    aero.pitchMoment = add(sar(sub(switchEffects.pitchMoment, aero.pitchMoment), 4), aero.pitchMoment);

    // The ground effect below 32 m.
    if (altitude < kGroundEffectBelow)
    {
        int32_t height = shl(fmPose.position.y, 5);

        if (height <= kGroundEffectLeast)
        {
            height = kGroundEffectLeast;
        }

        const int32_t lift = add(sar(divide(shl(aero.groundLift, 12), height), 1), aero.liftSlopeBase);

        if (lift < -0x7FFF)
        {
            aero.liftSlope = -0x7FFF;
        }
        else
        {
            // 0x8000 at the top: the original's.
            const int32_t most = world.corrections.has(data::Correction::Rounding) ? 0x7FFF : 0x8000;

            aero.liftSlope = lift >= most ? most : lift;
        }

        aero.pitchStability = add(sar(divide(shl(aero.groundPitch, 12), height), 1), aero.pitchStabilityBase);
    }
    else
    {
        aero.liftSlope = aero.liftSlopeBase;
        aero.pitchStability = aero.pitchStabilityBase;
    }

    slowStepIn = sub(slowStepIn, 1);

    if (result == 0)
    {
        if (heightAboveGround < 0)
        {
            result = 2;
            world.flightEnd = kFlightCrashed;
        }
        else
        {
            result = regimeStep(world);
        }
    }

    if (result == 2)
    {
        // The flight is over: the outside view (unless the pilot is out), its wingmen go on without it, and a crash
        // explodes.
        if (ejections == 0 && world.viewKeys != nullptr)
        {
            world.viewKeys->flightOver(world);
        }

        leaveFlight(world);

        if (world.flightEnd == kFlightCrashed || world.flightEnd == kFlightCollided ||
            world.flightEnd == kFlightMidAir || world.flightEnd == kFlightEnd9)
        {
            explode(world, *this, pose.position, world.game.weapons.crashWarhead, nullptr);
        }
    }

    return result == 2 ? StepResult::FlightOver : result == 1 ? StepResult::Finished : StepResult::Going;
}

void PlayerAircraft::stepEngines(World& world, const Engines::Inputs& inputs)
{
    for (size_t engine = 0; engine < 2; ++engine)
    {
        const bool burning = engines.state[engine] == EngineState::Burning;

        engines.step(engine, inputs, lamps);

        Trail*& trail = world.engineTrails[engine];

        if (burning && engines.state[engine] == EngineState::Stopped && trail != nullptr)
        {
            trail->letGo();
            trail = nullptr;
        }
    }
}

void PlayerAircraft::masterModeButton(World& world)
{
    if ((world.input.buttons & kButtonMasterMode) == 0)
    {
        return;
    }

    world.input.buttons = static_cast<uint16_t>(world.input.buttons & ~kButtonMasterMode);
    navigation.wantedCourse = 0;
    navigation.distance = 0;
    world.viewKeysBlocked = false;

    if (world.keys.masterMode == kMasterNavigation)
    {
        // НАВ again: its submode to НАВ through the landing's next mode, the fire control reset.
        navigation.mode = Navigation::kLanding;
        navigation.nextMode(*this, world);
        fireControl.reset(world);

        return;
    }

    if ((switches.on & Switches::kGear) != 0)
    {
        // With the gear down only НАВ.
        world.keys.masterMode = kMasterNavigation;

        return;
    }

    // Another master mode: the autopilot keeps only its altitude hold (released when it was not holding it).
    autopilot.active =
        (autopilot.active & Autopilot::kHoldAltitude) != 0 ? Autopilot::kHoldAltitude : Autopilot::kRelease;
    autopilot.modes = Autopilot::kEngage | Autopilot::kRelease | Autopilot::kHoldAltitude;
    lamps &= ~uint32_t{kLampAuto};
    fireControl.enterMasterMode(world);

    // ДВБ and ЗЕМЛЯ take the cursor buttons for the radar's cursor: they turn the view no more.
    if (world.keys.masterMode == kMasterLongRange || world.keys.masterMode == kMasterGround)
    {
        world.viewKeysBlocked = true;
    }
}

int32_t PlayerAircraft::update(World& world)
{
    // The collision check at its countdown: a moving object met (it is looked for no more), or the ground or an object
    // on it; the flight is over (its step makes the crash's explosion).
    collision.countdown = static_cast<int16_t>(collision.countdown - 1);

    if (collision.countdown <= 0)
    {
        const CollisionHit hit = collision.check(world, *this);

        if (hit == CollisionHit::Object)
        {
            collision.flags = static_cast<uint8_t>(collision.flags & ~kCollideObjects);
            world.flightEnd = kFlightMidAir;

            return 2;
        }

        if (hit != CollisionHit::None)
        {
            world.flightEnd = kFlightCollided;
            return 2;
        }
    }

    const int32_t checkIn = groundCheckIn;

    groundCheckIn = sub(groundCheckIn, 1);

    if (checkIn <= 0)
    {
        const int32_t z = add(int32_t{static_cast<int16_t>(fmPose.axes.axis[0].z >> 5)}, pose.position.z);
        const int32_t x = add(int32_t{static_cast<int16_t>(fmPose.axes.axis[0].x >> 5)}, pose.position.x);
        const int32_t height = world.ground != nullptr ? world.ground->height(z, x).height : 0;

        groundHeight = sar(height, 5);

        if (groundHeight > 0)
        {
            // The original sets 0x20, 0x10 or 8 by the height above the ground, then 2 in every case: a slip, kept.
            groundCheckIn = 2;
        }
        else
        {
            groundCheckIn = 0x10;
            groundHeight = 0;
        }
    }

    // The gear down above its pressure: the caution. (The original lights the chute's lamp here too, and the caution
    // puts it out below in the same step.)
    if ((switches.on & Switches::kGear) != 0 && qScaled > kGearWarningAboveQ)
    {
        warnings.set(Warnings::kCaution, Warnings::kCautionSteps);
    }

    masterModeButton(world);

    // The "next" button: in НАВ the next submode, else the next weapon.
    if ((world.input.keys & kButtonNext) != 0)
    {
        world.input.keys = static_cast<uint16_t>(world.input.keys & ~kButtonNext);

        if (world.keys.masterMode == kMasterNavigation)
        {
            navigation.nextMode(*this, world);
        }
        else
        {
            fireControl.nextWeapon(world);
        }
    }

    if (regime == kRegimeGround && autopilot.active != 0)
    {
        autopilot.active = Autopilot::kRelease;
        lamps &= ~uint32_t{kLampAutopilots};
    }

    if ((switches.on & Switches::kChute) != 0 && (speed < kChuteSlowest || speed > kChuteFastest))
    {
        dropDragChute(world, *this);
        switches.toggle(Switches::kChute, world.clock, world.game.tables.switchTravel);
    }

    // In НАВ the navigation's step; in another master mode the fire control's.
    if (world.keys.masterMode == kMasterNavigation)
    {
        navigation.step(*this, world);

        // Any end code but the quit's set by then ends the player's flight here, before its controls and its regime:
        // the ejection's (the key handler's at the step's start, sim.md "The flight's end").
        if (world.flightEnd != kFlightOn && world.flightEnd != kFlightQuit)
        {
            return 2;
        }
    }
    else
    {
        fireControl.step(world);
    }

    controls.update(*this, world.input, world.game.trigTables(), world.corrections.has(data::Correction::Rounding));
    world.radio.tick();
    radarWarningStep(world);

    if ((world.clock & 3) == 0)
    {
        if (accel.y > mostLoad)
        {
            mostLoad = accel.y;
        }
        else if (accel.y < leastLoad)
        {
            leastLoad = accel.y;
        }

        if ((world.clock & 7) == 0)
        {
            if (groundProximity() != 0)
            {
                warnings.set(Warnings::kCaution, Warnings::kCautionSteps);
                cockpit = static_cast<uint16_t>(cockpit | kCockpitNearGround);
            }
            else
            {
                cockpit = static_cast<uint16_t>(cockpit & ~kCockpitNearGround);
            }

            const std::array<int16_t, 7>& whole = world.game.tables.switchTravel;

            if ((switches.on & Switches::kAfterburner) != 0)
            {
                if (engines.rpm[0] <= kAfterburnerRpm)
                {
                    switches.clear(Switches::kAfterburner, world.clock, whole);
                }
            }
            else if (engines.rpm[0] > kAfterburnerRpm)
            {
                switches.set(Switches::kAfterburner, world.clock, whole);
            }

            if ((switches.on & Switches::kRefuel) != 0)
            {
                if (regime == kRegimeGround)
                {
                    if (speed == 0)
                    {
                        engines.fuel = add(engines.fuel, kRefuelStep);

                        if (engines.fuel > kFuelMost)
                        {
                            engines.fuel = kFuelMost;
                        }

                        cockpit = static_cast<uint16_t>(cockpit & ~kCockpitChuteUsed);
                    }
                }
                else
                {
                    engines.fuel = sub(engines.fuel, kRefuelStep);

                    if (engines.fuel < 0)
                    {
                        engines.fuel = 0;
                    }
                }
            }

            cockpit = static_cast<uint16_t>(cockpit & ~kCockpitLamps);

            if (regime == kRegimeGround)
            {
                cockpit = static_cast<uint16_t>(cockpit | kCockpitOnGround);
            }

            if (world.input.trimPitch == 0 && world.input.trimRoll == 0 && world.input.trimRudder == 0)
            {
                cockpit = static_cast<uint16_t>(cockpit | kCockpitTrimmed);
            }

            if ((ecm & kEcmByKey) != 0)
            {
                cockpit = static_cast<uint16_t>(cockpit | kCockpitJamming);
            }

            if ((failures & kFailJammer) != 0)
            {
                cockpit = static_cast<uint16_t>(cockpit | kCockpitJammerFailed);
            }
        }
    }

    warningLamps = (failures & kWarningLampFailures) | lamps;

    if ((failures & kFailFlightControl) != 0)
    {
        warningLamps |= kWarningLampFlightControl;
    }

    if ((warnings.bits & (1u << Warnings::kMaster | Warnings::kCautionBit | Warnings::kLockedBit)) != 0 &&
        (world.clock & 8) != 0)
    {
        warningLamps |= kWarningLampRound;
    }

    if ((warnings.bits & Warnings::kCautionBit) != 0)
    {
        // The chute's lamp out; it stays out until a switch's part moves again (as the original's).
        switchLamps &= ~uint32_t{Switches::kChute};
    }

    if ((warnings.bits & Warnings::kLaunchBit) != 0 && (world.clock & 4) != 0)
    {
        warningLamps |= kWarningLampLaunch;
    }

    warnings.countDown();

    if ((world.clock & kSightClock) == 0)
    {
        // The enemy aircraft within 5 km see it.
        for (const SimObject* object = world.objects.first(); object != nullptr; object = object->next())
        {
            if ((object->flags & kObjectMoving) == 0 || !isEnemyInTheAir(*object))
            {
                continue;
            }

            const Vector3i offset = core::fixed::sub(object->pose.position, pose.position);

            if (approxLength3(offset.x, offset.y, offset.z) < kSightReach)
            {
                world.messages.send({id, object->id, kMessageSighted, 0});
            }
        }
    }

    return 0;
}

int32_t PlayerAircraft::regimeStep(World& world)
{
    switch (regime)
    {
    case kRegimeGround:
        return ground(world);
    case kRegimeFlight:
    case kRegimeSlow:
    case kRegimeFalling:
        return flight(world);
    case kRegimeDeparture:
        return departure(world);
    case kRegimeCobra:
        return cobra(world);
    case kRegimeDestroyed:
        return destroyed(world);
    default:
        return 0;
    }
}

int32_t PlayerAircraft::groundProximity() const
{
    if (heightAboveGround > 2000)
    {
        return 0;
    }

    const int32_t vy = velocity.y;

    if (vy > -14)
    {
        return 0;
    }

    int32_t load = sar(mul(pressurePerMass4, 6250), 12);

    if (load < 0x40)
    {
        load = 0x40;
    }
    else if (load >= 0x2C0)
    {
        load = 0x2C0;
    }

    int32_t lag = divide(mul(sub(load, int32_t{accel.y}), 60), load);

    if (lag < 0)
    {
        lag = 0;
    }

    const int32_t bankSize = bank < 0 ? x86::neg(bank) : bank;
    const int32_t margin = sar(mul(sub(sub(int32_t{-16}, sar(bankSize, 10)), lag), vy), 5);
    const int32_t radius = divide(shl(speed, 10), sar(mul(mul(turnRatePerG, load), 4), 9));
    const int32_t nose = fmPose.axes.axis[0].y;
    const uint32_t lost = squareRoot(
        static_cast<uint32_t>(mul(sar(mul(sub(int32_t{0x4000}, sar(mul(nose, nose), 14)), radius), 14), radius)));
    const int32_t clearance =
        add(add(static_cast<int32_t>(static_cast<uint32_t>(radius) - lost), margin), int32_t{0x1E});

    return clearance > heightAboveGround ? 1 : 0;
}

void PlayerAircraft::poseAngles(const TrigTables& trig)
{
    const Axes& a = pose.axes;

    heading = arctangent(trig, x86::neg(int32_t{a.axis[0].z}), a.axis[0].x) & 0x3FFF;
    bank = arctangent(trig, x86::neg(int32_t{a.axis[2].y}), a.axis[1].y);
    pitch = arctangent(trig, a.axis[0].y, static_cast<int32_t>(length2(a.axis[0].x, a.axis[0].z)));
}

void PlayerAircraft::oldStep(World& world)
{
    const int32_t rollRate = magnitude16(rates.x);

    turnRates(rollRate);
    oldPosition = {add(oldPosition.x, int32_t{fmStep.x}), add(oldPosition.y, int32_t{fmStep.y}),
                   add(oldPosition.z, int32_t{fmStep.z})};
    fmPose.position = {sar(oldPosition.x, 2), sar(oldPosition.y, 2), sar(oldPosition.z, 2)};
    speedFine = add(speedFine, mul(sub(int32_t{accel.x}, int32_t{static_cast<int16_t>(fmPose.axes.axis[0].y >> 7)}),
                                   kSpeedOfGForce));
    turnByRates(path, rates, rollRate, turnShortAxes);
    path.axis[2] = cross14(path.axis[0], path.axis[1]);
    fmPose.axes = transpose(path);
    updatePose(world.game);
    poseAngles(world.game.trigTables());
}

void PlayerAircraft::flightModelStep(World& world)
{
    const int32_t rollRate = magnitude16(rates.x);

    turnRates(rollRate);
    fmPosition = {add(fmPosition.x, int32_t{fmStep.x}), add(fmPosition.y, int32_t{fmStep.y}),
                  add(fmPosition.z, int32_t{fmStep.z})};
    fmPoseFine.position = {sar(fmPosition.x, 2), sar(fmPosition.y, 2), sar(fmPosition.z, 2)};
    fmPose.position = positionFromFine(fmPoseFine.position);

    const int32_t push = accel.x;

    speedFine = add(speedFine,
                    sar(mul(sub(push, int32_t{static_cast<int16_t>(fmPose.axes.axis[0].y >> 7)}), kSpeedOfGForce), 3));

    if (regime == kRegimeGround && speed == 0 && push == 0)
    {
        speedFine = 0;
    }

    turnByRates(pathFine, rates, rollRate, turnFineAxes);
    pathFine.axis[2] = crossFine(pathFine.axis[0], pathFine.axis[1]);
    path = fromFine(pathFine);
    fmPose.axes = transpose(path);
    fmPoseFine.axes = transpose(pathFine);
    updatePose(world.game);
    poseAngles(world.game.trigTables());
}

void PlayerAircraft::predictDrawn(int32_t aheadMs, bool running)
{
    drawn = pose;
    fmDrawn = fmPose;

    if (running)
    {
        const core::fixed::Vector3i shift = predictedShift(aircraftVelocity, aheadMs);

        drawn.position = core::fixed::add(drawn.position, shift);
        fmDrawn.position = core::fixed::add(fmDrawn.position, shift);
    }
}

// Both moves' first part: the path's turn rates. On the wheels the yaw from the rudder, no pitch rate, no side force;
// else the side force from the sideslip and the thrust, the rates from it and the lift less the gravity; a yaw rate
// below 2 and a roll rate below 10 dropped.
void PlayerAircraft::turnRates(int32_t rollRate)
{
    if (regime == kRegimeGround)
    {
        rates.y = speed < 8 ? int16_t{0} : short16(divide(mul(int32_t{controls.rudder}, 2), speed));
        rates.z = 0;
        accel.z = 0;

        return;
    }

    int32_t clamped = -0x38E;

    if (beta >= -0x38E)
    {
        clamped = beta >= 0x38E ? 0x38E : beta;
    }

    const int16_t sideForce = short16(add(sar(mul(sar(mul(clamped, aero.betaSideForce), 12), pressurePerMass4), 12),
                                          sar(mul(int32_t{bodyAxes.axis[0].z}, thrust), 14)));

    accel.z = sideForce;

    const int32_t atLeast = speed <= 8 ? 8 : speed;
    const int32_t perSpeed = divide(kTurnPerG, atLeast);

    turnRatePerG = perSpeed;

    const int16_t yaw = short16(
        sar(mul(sub(int32_t{static_cast<int16_t>(path.axis[1].z >> 5)}, mul(int32_t{sideForce}, 4)), perSpeed), 9));

    rates.y = yaw;
    rates.z = short16(sar(
        mul(sub(mul(int32_t{accel.y}, 4), int32_t{static_cast<int16_t>(fmPose.axes.axis[1].y >> 5)}), perSpeed), 9));

    if (magnitude16(yaw) < 2)
    {
        rates.y = 0;
    }

    if (rollRate < 10)
    {
        rates.x = 0;
    }
}

} // namespace reborn::sim
