// The flight model's regimes, each the 1/16 s step's last part: the wheels, flight (also slow and falling), the
// departure, the Cobra, destroyed (.claude/docs/flight-model.md "The regimes"). Each returns 2 when the flight ends.
#include "core/X86.h"
#include "sim/GameData.h"
#include "sim/PlayerAircraft.h"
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
constexpr int32_t kLeastPerMass = 0xF;  // the pressure per mass the regimes divide by, at least
constexpr int32_t kSlowPressure = 0xE1; // the scaled pressure below which the controls weaken
constexpr int32_t kNearAirfield = 48000;
constexpr int32_t kOneG = 0x80;
// The loads that shake the cockpit: the scaled pressure above the first, above the second with the flaps or the
// airbrake out, or the angle of attack above this one with some pressure.
constexpr int32_t kShakeAboveQ = 10000;
constexpr int32_t kShakePartsAboveQ = 0x1194;
constexpr int32_t kShakeAboveAlpha = 0x42D;
constexpr int32_t kShakeAlphaAboveQ = 0x46;

int32_t divide(int32_t a, int32_t b)
{
    return x86::idiv(x86::Dividend<int32_t>{a}, b).quotient;
}

int16_t magnitude16(int32_t v)
{
    const int16_t s = static_cast<int16_t>(v);

    return static_cast<int16_t>(s < 0 ? x86::neg(int32_t{s}) : int32_t{s});
}

int16_t short16(int32_t v)
{
    return static_cast<int16_t>(v);
}

// The controls' weakening below the slow pressure: 0x4000 above it.
int32_t lowSpeedScale(int32_t qScaled)
{
    return qScaled > kSlowPressure ? 0x4000 : divide(shl(qScaled, 14), kSlowPressure);
}

// The value held within -limit..limit as the original compares: below -limit it is -limit, else at most limit.
int32_t within(int32_t value, int32_t limit)
{
    if (value < -limit)
    {
        return -limit;
    }

    return value >= limit ? limit : value;
}

// The drag polar's sum for a lift.
int32_t polar(int32_t lift, const Aerodynamics& aero, int32_t enginesDrag, int32_t switchDrag)
{
    const int32_t cl = sar(mul(lift, lift), 12);

    return add(
        add(add(add(add(sar(mul(cl, cl), 17), sar(mul(cl, aero.inducedDrag), 15)), enginesDrag), aero.zeroLiftDrag),
            aero.storesDrag),
        switchDrag);
}

// Whether a failed engine's thrust pulls to a side: 1 the left failed, -1 the right, 0 both or none.
int32_t engineAsymmetry(uint32_t failures)
{
    int32_t engines = (failures & kFailLeftEngine) != 0 ? 1 : 0;

    if ((failures & kFailRightEngine) != 0)
    {
        engines = engines - 1;
    }

    return engines;
}
} // namespace

int32_t PlayerAircraft::ground(World& world)
{
    const data::FlightModelTables& tables = world.game.tables.flight;
    const int32_t perMass4 = mul(pressurePerMass, 4); // before the least is applied

    if (pressurePerMass < kLeastPerMass)
    {
        pressurePerMass = kLeastPerMass;
    }

    beta = 0;

    const int16_t a = alpha;
    const int32_t lift = sar(mul(aero.liftSlope, int32_t{a}), 12);
    const int16_t lifted = x86::add(short16(sar(mul(add(switchEffects.lift, lift), perMass4), 12)),
                                    short16(sar(mul(int32_t{bodyAxes.axis[0].y}, thrust), 14)));

    accel.y = lifted;

    const int32_t rolling = speed < 10 ? 0x266 : 0x7A;
    const int32_t braking = wheelBrake != 0 ? sar(mul(emptyMassRatio, wheelBrake), 14) : 0;
    const int32_t friction = sar(
        static_cast<int32_t>(static_cast<uint32_t>(mul(sub(kOneG, int32_t{lifted}), add(rolling, braking))) << 7), 19);
    const int32_t thrustX = sar(mul(int32_t{bodyAxes.axis[0].x}, thrust), 14);
    int32_t resist = friction;

    if (speed == 0)
    {
        resist = thrustX < friction ? thrustX : friction;
    }

    const int32_t target = x86::neg(divide(shl(resist, 14), emptyMassRatio));

    alphaTarget = target;

    const int32_t drag = polar(lift, aero, engines.dragMean, switchEffects.drag);

    accel.x = x86::add(x86::sub(short16(sar(x86::neg(mul(drag, perMass4)), 12)), short16(resist)), short16(thrustX));

    if (speed == 0 && accel.x == 0)
    {
        speedFine = 0;
    }

    bool rotating = false;

    if (add(divide(0x90000, emptyMassRatio), int32_t{0x35}) < speed)
    {
        int32_t wanted = 0;

        if ((failures & kFailFlightControl) == 0)
        {
            int32_t load = sar(
                mul(sar(mul(pressureControl, int32_t{controls.pitch}), 13), divide(shl(aero.liftSlopeBase, 12), 15000)),
                12);

            load = x86::neg(mul(load, emptyMassRatio));

            // The load masked before its shift: the original's slip.
            const uint32_t kept = world.corrections.has(data::Correction::TakeoffLoad) ? 0xFFFFFFFFu : 0xFFFFC00Fu;

            load = sar(static_cast<int32_t>(static_cast<uint32_t>(load) & kept), 4);
            wanted = add(divide(shl(divide(load, pressurePerMass), 12), aero.liftSlope), target);
        }
        else
        {
            wanted = x86::neg(sar(mul(mul(int32_t{controls.pitch}, aero.alphaLimit), 4), 14));
        }

        alphaTarget = wanted;

        const int32_t trimmed =
            add(divide(shl(sub(aero.pitchMoment, switchEffects.pitchMoment), 12), aero.pitchStability), alphaTarget);
        const int32_t error = within(sub(int32_t{a}, trimmed), 0x5B);

        alphaTarget = trimmed;

        int32_t rate = alphaRate;
        const int32_t moment = add(sar(mul(aero.pitchStability, error), 12), sar(mul(aero.pitchDamping, rate), 15));

        rate = add(rate, sar(mul(moment, divide(dynamicPressure, 25)), 11));
        alphaRate = rate;

        if (static_cast<int32_t>(static_cast<uint32_t>(rate) & 0xFFFFFFF0u) >= -0x90)
        {
            rate = sar(rate, 4);
            alphaRate = rate >= 8 ? 8 : rate;
            rotating = true;
        }
    }

    if (!rotating)
    {
        alphaRate = -9;
    }

    if (tables.groundAlphaMax < a)
    {
        alpha = static_cast<int16_t>(tables.groundAlphaMax);
        alphaRate = 0;
    }
    else if (a <= 0)
    {
        const int32_t error = sub(alphaTarget, int32_t{a});

        alphaRate = error > 5 ? 5 : error < -6 ? -6 : error;
    }

    const int16_t next = x86::add(alpha, short16(alphaRate));

    if (next < -0x88)
    {
        alpha = -0x88;
    }
    else
    {
        alpha = static_cast<int16_t>(next >= tables.groundAlphaMax ? tables.groundAlphaMax : next);
    }

    if (lifted <= kOneG)
    {
        // Rolling: away from the airfield it stood at the flight ends (none: the original reads nothing there).
        if (airfield < 0 ||
            roughDistance(world.airfields.slot(static_cast<size_t>(airfield)).position, pose.position) >= kNearAirfield)
        {
            world.flightEnd = kFlightCrashed;
            return 2;
        }

        accel.y = kOneG;
    }
    else
    {
        // The take-off.
        oldPosition = {shl(pose.position.x, 2), shl(pose.position.y, 2), shl(pose.position.z, 2)};
        fmPosition = {shl(poseFine.position.x, 2), shl(poseFine.position.y, 2), shl(poseFine.position.z, 2)};
        regime = kRegimeFlight;
    }

    rates.x = 0;

    return 0;
}

int32_t PlayerAircraft::flight(World& world)
{
    const TrigTables trig = world.game.trigTables();
    const int32_t absAlpha = magnitude16(alpha);
    const int32_t perMass4 = shl(pressurePerMass, 2);

    shake.loadsIn = sub(shake.loadsIn, 1);

    if (shake.loadsIn <= 0 && shake.pictures == 0)
    {
        shake.loadsIn = CockpitShake::kLoadsEvery;

        if (qScaled > kShakeAboveQ ||
            (qScaled > kShakePartsAboveQ && (switches.on & (Switches::kFlaps | Switches::kAirbrake)) != 0) ||
            (absAlpha > kShakeAboveAlpha && qScaled > kShakeAlphaAboveQ))
        {
            shake.pictures = CockpitShake::kLoads;
            shake.loadsIn = 1;
        }
    }

    if (pressurePerMass < kLeastPerMass)
    {
        pressurePerMass = kLeastPerMass;
    }

    const int32_t lowQ = lowSpeedScale(qScaled);
    const int32_t nose0 = bodyAxes.axis[0].y;
    const int32_t thrustY = sar(mul(thrust, nose0), 14);

    // The pitch control: the stick asks for a load, alphaTarget is that load's angle of attack.
    if ((failures & kFailFlightControl) == 0)
    {
        int32_t load =
            sar(mul(sar(mul(pressureControl, int32_t{controls.pitch}), 13), divide(shl(aero.liftSlopeBase, 12), 11500)),
                12);

        load = sar(x86::neg(mul(load, emptyMassRatio)), 14);

        int32_t limited = load;

        if (load < -0x180)
        {
            limited = -0x180;
        }
        else if (load >= 0x680)
        {
            limited = 0x680;
        }

        int32_t target = divide(shl(divide(shl(limited, 10), pressurePerMass), 12), aero.liftSlope);

        alphaTarget = target;

        if ((lamps & kLampAutopilots) == 0 && (failures & kFailAutopilot) == 0)
        {
            int32_t machScale = 0x1000;

            if (mach > 0x800)
            {
                machScale = add(sar(sub(int32_t{mach}, int32_t{0x800}), 1), int32_t{0x1000});
            }

            machScale = sar(mul(machScale, qScaled), 12);

            const int32_t rateGain = machScale < 0xC00 ? mul(sub(int32_t{0xE00}, machScale), 2) : 0x400;
            const int32_t loadGain = machScale < 0x1A00 ? sub(int32_t{0x1E00}, machScale) : 0x400;

            target = sub(target, sar(mul(add(int32_t{rates.z}, sar(alphaRate, 2)), rateGain), 12));
            target = sub(target, sar(mul(sub(int32_t{accel.y}, kOneG), loadGain), 14));
            alphaTarget = target;
        }
    }
    else
    {
        alphaTarget = x86::neg(sar(mul(mul(int32_t{controls.pitch}, aero.alphaLimit), 4), 14));
    }

    const int32_t trimmed =
        add(alphaTarget, divide(shl(sub(aero.pitchMoment, switchEffects.pitchMoment), 12), aero.pitchStability));

    alphaTarget = trimmed;

    int32_t rollRate = -0x4CC;

    if (rates.x >= -0x4CC)
    {
        rollRate = rates.x >= 0x4CC ? 0x4CC : rates.x;
    }

    int32_t limited = -0x38E;

    if (trimmed >= -0x38E)
    {
        limited = aero.alphaLimit >= trimmed ? trimmed : aero.alphaLimit;
    }

    alphaTarget =
        add(sar(mul(sar(mul(int32_t{bodyAxes.axis[1].y}, nose0), 14), sar(mul(rollRate, rollRate), 12)), 14), limited);

    int32_t kick = 0;

    if (regime == kRegimeFlight)
    {
        const int16_t a = alpha;
        const int32_t error = within(sub(int32_t{a}, alphaTarget), 0x88);
        int32_t rate = alphaRate;
        const int32_t moment = add(sar(mul(aero.pitchStability, error), 12), sar(mul(aero.pitchDamping, rate), 15));
        int32_t pressure = divide(dynamicPressure, 25);

        if (pressure > 0x400)
        {
            pressure = 0x400;
        }

        rate = add(rate, sar(sar(mul(pressure, moment), 7), 4));
        alphaRate = within(rate, 0x2AA);
        alpha = static_cast<int16_t>(add(sar(alphaRate, 4), int32_t{a}));

        if (qScaled < kSlowPressure)
        {
            regime = kRegimeSlow;
        }

        if (sub(int32_t{0x5B0}, int32_t{static_cast<int16_t>(magnitude16(controls.roll) >> 5)}) < absAlpha)
        {
            regime = kRegimeDeparture;
        }

        if (sub(int32_t{0x7D2}, int32_t{magnitude16(beta)}) < absAlpha)
        {
            regime = kRegimeDeparture;
        }
    }
    else if (regime == kRegimeSlow)
    {
        const int16_t a = alpha;
        int32_t rate = alphaRate;

        rate = add(rate, sar(mul(sar(sub(sar(sub(alphaTarget, int32_t{a}), 1), rate), 4), lowQ), 14));
        alphaRate = within(rate, 0x38E);

        const int32_t r = alphaRate;
        const int16_t next = static_cast<int16_t>(add(sar(r, 4), int32_t{a}));

        alpha = next;

        if (qScaled > 0x124)
        {
            regime = kRegimeFlight;
        }
        else if (qScaled <= 0x46)
        {
            regime = kRegimeFalling;
        }

        if ((next > 0x49F && magnitude16(beta) > 0x222) || next < -0x471)
        {
            regime = kRegimeDeparture;
        }

        kick = sar(x86::neg(r), 2);
    }
    else if (regime == kRegimeFalling)
    {
        if (speedFine < 0)
        {
            // The first falling step: the path set straight down.
            speedFine = 1;
            speed = 0;
            fmPose.axes.axis[0] = {0, -0x3FFF, 0};
            fmPose.axes.axis[1] = cross14(fmPose.axes.axis[2], fmPose.axes.axis[0]);
            orthonormalize(fmPose.axes);
            path = transpose(fmPose.axes);
            fmPoseFine.axes.axis[0] = {0, -kOne17, 0};
            fmPoseFine.axes.axis[1] = crossFine(fmPoseFine.axes.axis[2], fmPoseFine.axes.axis[0]);
            orthonormalizeFine(fmPoseFine.axes);
            pathFine = transpose(fmPoseFine.axes);
        }

        int32_t push = 0;

        if (absAlpha < 0x71C)
        {
            push = sar(mul(add(int32_t{alpha}, alphaTarget), 0x1D09), 12);
        }
        else
        {
            push = sub(int32_t{0x2307}, sar(mul(absAlpha, 0x4ED0), 12));

            if (alpha < 0)
            {
                push = x86::neg(push);
            }
        }

        const int32_t rate = add(divide(mul(qScaled, push), 0x12C0), alphaRate);

        alphaRate = rate;

        const int32_t turn = static_cast<int16_t>(sar(rate, 4));
        const Vector3s& up = pose.axes.axis[1];
        const Vector3s delta{short16(sar(mul(int32_t{up.x}, turn), 14)), short16(sar(mul(int32_t{up.y}, turn), 14)),
                             short16(sar(mul(int32_t{up.z}, turn), 14))};

        pose.axes.axis[0] = {x86::add(pose.axes.axis[0].x, delta.x), x86::add(pose.axes.axis[0].y, delta.y),
                             x86::add(pose.axes.axis[0].z, delta.z)};
        orthonormalize(pose.axes);
        poseFine.axes.axis[0] = fixed::add(poseFine.axes.axis[0], toFine(delta));
        orthonormalizeFine(poseFine.axes);

        const Vector3s along = toInner(pose.axes, fmPose.axes.axis[0]);

        alpha = static_cast<int16_t>(arctangent(trig, x86::neg(int32_t{along.y}), along.x));

        const int32_t c = cosine(trig, alpha);
        const int32_t s = sine(trig, alpha);

        beta = static_cast<int16_t>(
            arctangent(trig, along.z, sub(sar(mul(int32_t{along.x}, c), 14), sar(mul(int32_t{along.y}, s), 14))));
        kick = divide(alphaRate, -60);

        if (qScaled > 0x46)
        {
            // Flying again: the path the pose turned back by alpha and beta.
            alphaRate = sar(mul(alphaRate, 0xA2F), 14);
            fmPose = pose;
            turnPitch(trig, fmPose.axes, static_cast<int16_t>(x86::neg(int32_t{alpha})));
            turnHeading(trig, fmPose.axes, static_cast<int16_t>(x86::neg(int32_t{beta})));
            path = transpose(fmPose.axes);
            fmPoseFine = poseFine;
            turnPitch(trig, fmPoseFine.axes, static_cast<int16_t>(x86::neg(int32_t{alpha})));
            turnHeading(trig, fmPoseFine.axes, static_cast<int16_t>(x86::neg(int32_t{beta})));
            pathFine = transpose(fmPoseFine.axes);
            regime = kRegimeSlow;
        }
    }

    // The lift and the drag.
    const int16_t a = alpha;
    int32_t angle = within(add(int32_t{a}, aero.zeroLiftAlpha), 0x555);

    if (angle > 0x333)
    {
        angle = sub(angle, sar(sub(angle, int32_t{0x333}), 1));
    }

    const int32_t lift = sar(mul(aero.liftSlope, angle), 12);
    const int32_t pressureTerm = add(divide(shl(qScaled, 14), -12000), int32_t{0x4000});
    const int32_t liftTerm = add(sar(mul(sar(mul(pressureTerm, switchEffects.lift), 14), lowQ), 14), lift);

    accel.y = x86::add(short16(thrustY), short16(sar(mul(liftTerm, perMass4), 12)));

    if ((failures & kFailHydraulics) != 0 && accel.y > 0x340)
    {
        accel.y = 0x340;
    }

    const int32_t drag = polar(lift, aero, engines.dragMean, switchEffects.drag);

    accel.x = x86::add(short16(sar(x86::neg(mul(drag, perMass4)), 12)),
                       short16(sar(mul(int32_t{bodyAxes.axis[0].x}, thrust), 14)));

    // The yaw and the sideslip.
    int32_t rollAdd = 0;
    int32_t yaw = sar(mul(int32_t{bodyAxes.axis[1].y}, int32_t{controls.rudder}), 12);

    if (absAlpha > 0x38E)
    {
        int32_t adverse = bodyAxes.axis[0].y;

        if (a <= 0)
        {
            adverse = x86::neg(adverse);
        }

        adverse = sub(mul(adverse, 2), int32_t{0x2BC6});

        if (adverse >= 0x128F)
        {
            adverse = 0x128F;
        }

        const int32_t fromRoll = sar(mul(int32_t{controls.roll}, adverse), 12);

        rollAdd = sub(fromRoll, sar(mul(adverse, yaw), 16));
        yaw = sub(yaw, mul(fromRoll, 2));
    }

    const int32_t betaStep = sar(mul(lowQ, 17), 14);
    int32_t wanted = sar(mul(sar(mul(sar(mul(yaw, 0x471), 12), pressureTerm), 14), aero.rudderYaw), 12);
    const int32_t asymmetric = engineAsymmetry(failures);

    if (asymmetric != 0)
    {
        int32_t q = qScaled;

        if (q >= 0x46)
        {
            q = 0x46;
        }

        int32_t asymmetry = divide(shl(engines.meanThrust, 5), q);

        if (asymmetry >= 0x555)
        {
            asymmetry = 0x555;
        }

        wanted = asymmetric > 0 ? add(wanted, asymmetry) : sub(wanted, asymmetry);
    }

    wanted = within(wanted, 0x555);

    const int16_t b = beta;
    const int32_t toward = sub(wanted, int32_t{b});

    if (x86::neg(betaStep) > toward)
    {
        betaDelta = x86::neg(betaStep);
    }
    else
    {
        betaDelta = toward >= betaStep ? betaStep : toward;
    }

    const int16_t nextBeta = x86::add(short16(betaDelta), b);

    beta = nextBeta;

    const int32_t beyond = sub(int32_t{magnitude16(nextBeta)}, int32_t{0x1C7});

    if (beyond > 0)
    {
        rollAdd = nextBeta > 0 ? sub(rollAdd, beyond) : add(rollAdd, beyond);
    }

    // The roll.
    int32_t rollGain = 0x4000;

    if (qScaled >= 4000)
    {
        rollGain = sub(int32_t{0x4000}, sar(sub(qScaled, int32_t{4000}), 1));
    }

    rollGain = sar(mul(sar(mul(rollGain, aero.rollGain), 14), lowQ), 14);

    if (absAlpha > 0x2AA)
    {
        // alpha after this step's regime against |alpha| before it: the original's slip, kept.
        int16_t change = a;

        if (change > 0)
        {
            change = x86::sub(change, static_cast<int16_t>(absAlpha));
        }
        else
        {
            change = static_cast<int16_t>(x86::neg(int32_t{x86::add(change, static_cast<int16_t>(absAlpha))}));
        }

        if (change >= 0x155)
        {
            change = 0x155;
        }

        rollGain = add(rollGain, divide(mul(int32_t{change}, rollGain), -0x2AA));
    }

    const int16_t rx = rates.x;

    rates.x = x86::add(
        short16(sar(add(sub(x86::neg(sar(mul(sub(int32_t{controls.roll}, rollAdd), rollGain), 12)), int32_t{rx}), kick),
                    2)),
        rx);

    // The touchdown: the path below the ground.
    const int16_t noseY = pose.axes.axis[0].y;
    const data::GearContact& gear = world.game.tables.gearContact;

    if (add(fmPose.position.y, int32_t{airVelocity.y}) <
        sub(gear.contactHeight, int32_t{static_cast<int16_t>(noseY >> 7)}))
    {
        int16_t leastVy = 0;
        int16_t leastNose = 0;

        if (world.lenientLanding != 0)
        {
            leastVy = -24;
            leastNose = -0x593;
        }
        else
        {
            leastVy = static_cast<int16_t>(x86::sub(int16_t{4}, short16(sar(mul(emptyMassRatio, 20), 14))));
            leastNose = 0;
        }

        if (velocity.y < leastVy || noseY < leastNose || pose.axes.axis[1].y < 0x3C23 ||
            (static_cast<uint8_t>(switches.on) & Switches::kGear) == 0)
        {
            world.flightEnd = kFlightCrashed;
            return 2;
        }

        shake.pictures = CockpitShake::kTouchdown;
        path.axis[1] = {0, kOne14, 0};
        path.axis[2].y = 0;
        path.axis[0].y = 0;
        normalize(path.axis[0]);
        beta = 0;
        alpha = static_cast<int16_t>(arctangent(
            trig, pose.axes.axis[0].y, static_cast<int32_t>(length2(pose.axes.axis[0].x, pose.axes.axis[0].z))));
        path.axis[2] = cross14(path.axis[0], path.axis[1]);
        fmPose.axes = transpose(path);
        pathFine = toFine(path);
        fmPoseFine.axes = transpose(pathFine);

        const int32_t onGround = shl(gear.contactHeight, 2);

        oldPosition.y = onGround;
        fmPosition.y = shl(onGround, 3);
        pose = fmPose;
        poseFine = fmPoseFine;
        airVelocity.y = 0;
        accel.y = kOneG;
        speed = static_cast<int16_t>(length(velocity));
        rates = {0, 0, 0};
        regime = kRegimeGround;
        world.sounds.queue(kSoundTouchdown);

        const int32_t nearest = world.airfields.nearest(pose.position);

        airfield = nearest >= 0 && roughDistance(world.airfields.slot(static_cast<size_t>(nearest)).position,
                                                 pose.position) < kNearAirfield
                       ? nearest
                       : -1;

        if (airfield < 0)
        {
            world.flightEnd = kFlightCrashed;
            return 2;
        }

        tellWingman(world, kMessageLeaderLanded, 0);
    }

    return 0;
}

int32_t PlayerAircraft::departure(World& world)
{
    const int32_t lowQ = lowSpeedScale(qScaled);
    const int32_t start = alpha;
    const int32_t absAlpha = magnitude16(alpha);
    int32_t liftK = 0x2000;

    if (absAlpha <= 0x71C)
    {
        liftK = sar(shl(absAlpha, 14), 12);
    }

    if (alpha < 0)
    {
        liftK = x86::neg(liftK);
    }

    const int32_t roll = rates.x;
    const int32_t up1 = bodyAxes.axis[1].y;
    const int32_t up0 = bodyAxes.axis[0].y;

    // The roll rate squared masked before its shift: the original's slip.
    const uint32_t kept = world.corrections.has(data::Correction::Rounding) ? 0xFFFFFFFFu : 0xFFFFF3FFu;
    int32_t target = add(
        sar(mul(sar(static_cast<int32_t>(static_cast<uint32_t>(mul(roll, roll)) & kept), 10), sar(mul(up0, up1), 14)),
            14),
        sar(x86::neg(int32_t{controls.pitch}), 4));

    alphaTarget = target;
    target = add(target, alpha > 0 ? int32_t{0x4FA} : int32_t{-0x4FA});
    alphaTarget = target;

    const int32_t rate = sar(mul(sar(sub(target, start), 5), lowQ), 14);

    alphaRate = rate;

    const int16_t next = x86::add(alpha, short16(rate));

    alpha = next;
    accel.y = x86::add(short16(sar(mul(add(sar(mul(up1, liftK), 14), switchEffects.lift), pressurePerMass4), 12)),
                       short16(sar(mul(up0, thrust), 14)));
    accel.x = x86::add(
        short16(
            sar(mul(sub(sar(mul(int32_t{bodyAxes.axis[1].x}, liftK), 14), aero.zeroLiftDrag), pressurePerMass4), 12)),
        short16(sar(mul(int32_t{bodyAxes.axis[0].x}, thrust), 14)));

    int32_t spin = magnitude16(roll);

    if (spin < 0x266)
    {
        spin = add(sar(x86::neg(spin), 2), int32_t{0x99});
    }
    else if (absAlpha > 0x8E3)
    {
        spin = sub(absAlpha, int32_t{0x2AA});
    }
    else if (absAlpha > 0x71C)
    {
        spin = sub(absAlpha, int32_t{0x38E});
    }
    else
    {
        spin = sub(absAlpha, int32_t{0x1C7});
    }

    if (spin >= 0x800)
    {
        spin = 0x800;
    }

    int32_t yaw = sar(x86::neg(mul(int32_t{short16(divide(controls.rudder, 3))}, up1)), 14);

    if (next > 0 && controls.pitch < 0)
    {
        yaw = sub(yaw, sar(mul(int32_t{controls.pitch}, yaw), 14));
    }

    yaw = add(yaw, mul(int32_t{3}, sar(mul(int32_t{static_cast<int16_t>(controls.roll >> 3)}, spin), 13)));

    const int32_t asymmetric = engineAsymmetry(failures);

    if (asymmetric != 0)
    {
        int32_t asymmetry = engines.meanThrust;

        if (asymmetric > 0)
        {
            asymmetry = x86::neg(asymmetry);
        }

        yaw = add(yaw, sar(asymmetry, 1));
    }

    if (rates.x < 0)
    {
        spin = x86::neg(spin);
    }

    if (next < 0)
    {
        yaw = x86::neg(yaw);
    }

    spin = add(spin, yaw);

    if (spin >= 0x800)
    {
        spin = 0x800;
    }

    betaTarget = sar(spin, 2);
    rates.x = x86::add(short16(sar(sub(spin, roll), 6)), rates.x);

    if (world.version != data::MissionVersion::FM10)
    {
        betaTarget = x86::neg(sar(spin, 2));
    }

    if (next < 0)
    {
        betaTarget = x86::neg(betaTarget);
    }

    const int16_t b = beta;
    const int32_t most = sar(mul(lowQ, 17), 14);
    int32_t toward = sub(betaTarget, int32_t{b});

    if (x86::neg(most) > toward)
    {
        beta = x86::sub(b, short16(most));
    }
    else
    {
        if (toward >= most)
        {
            toward = most;
        }

        beta = x86::add(short16(toward), b);
    }

    if (absAlpha < 0x4E3)
    {
        regime = kRegimeSlow;
    }

    warnings.set(Warnings::kCaution, Warnings::kCautionSteps);

    if (add(fmPose.position.y, int32_t{airVelocity.y}) < world.game.tables.gearContact.contactHeight)
    {
        world.flightEnd = kFlightCrashed;
        return 2;
    }

    return 0;
}

int32_t PlayerAircraft::cobra(World& world)
{
    const int16_t a = alpha;
    int32_t liftK = 0x2000;

    if (a <= 0x71C)
    {
        liftK = sar(shl(int32_t{a}, 14), 12); // alpha not made positive: the original's
    }

    if (cobraPhase == 0)
    {
        shake.loadsIn = sub(shake.loadsIn, 1);

        if (shake.loadsIn <= 0 && shake.pictures == 0 && a > kShakeAboveAlpha)
        {
            shake.pictures = CockpitShake::kCobra;
            shake.loadsIn = 1;
        }

        if (alpha >= 0x1000)
        {
            cobraPhase = add(cobraPhase, 1);
        }
    }
    else if (cobraPhase == 1)
    {
        const int32_t rate = sub(alphaRate, sar(cobraRate, 2));

        alphaRate = rate;

        if (x86::neg(cobraRate) >= rate)
        {
            cobraPhase = add(cobraPhase, 1);
        }
    }
    else if (cobraPhase == 2)
    {
        if (a < 0x1C7)
        {
            cobraPhase = 0;
            regime = kRegimeFlight;
            alphaRate = 0;
        }
    }

    alpha = x86::add(alpha, short16(alphaRate));

    const uint32_t least = squareRoot(static_cast<uint32_t>(divide(0x4B00000, airDensity)));

    if (speed < static_cast<int32_t>(least))
    {
        speedFine = static_cast<int32_t>(least << 14);
    }

    accel.y = x86::add(
        short16(
            sar(mul(add(sar(mul(int32_t{bodyAxes.axis[1].y}, liftK), 14), switchEffects.lift), pressurePerMass4), 12)),
        short16(sar(mul(int32_t{bodyAxes.axis[0].y}, thrust), 14)));

    const int32_t along =
        sub(sub(sub(sub(sar(mul(int32_t{bodyAxes.axis[1].x}, liftK), 14), engines.dragMean), aero.zeroLiftDrag),
                aero.storesDrag),
            switchEffects.drag);

    accel.x = x86::add(short16(sar(mul(along, pressurePerMass4), 12)),
                       short16(sar(mul(int32_t{bodyAxes.axis[0].x}, thrust), 14)));

    const int16_t rx = rates.x;

    rates.x = x86::sub(rx, static_cast<int16_t>(rx >> 4));

    if (add(fmPose.position.y, int32_t{airVelocity.y}) < world.game.tables.gearContact.contactHeight)
    {
        world.flightEnd = kFlightCrashed;
        return 2;
    }

    return 0;
}

int32_t PlayerAircraft::destroyed(World& world)
{
    const int16_t nose = fmPose.axes.axis[0].y;

    if (nose > 0x3C23)
    {
        path.axis[0].x = x86::add(path.axis[0].x, int16_t{0x133});
        path.axis[0].z = x86::add(path.axis[0].z, int16_t{0x133});
    }
    else if (nose > -0x3106)
    {
        path.axis[0].y = x86::sub(path.axis[0].y, int16_t{0x133});
    }

    pathFine = toFine(path);

    const int16_t a = alpha;

    alpha = x86::add(short16(sar(sub(alphaTarget, int32_t{a}), 4)), a);

    const int16_t b = beta;

    beta = x86::add(short16(sar(sub(betaTarget, int32_t{b}), 4)), b);

    if (add(int32_t{airVelocity.y}, fmPose.position.y) < world.game.tables.gearContact.contactHeight)
    {
        world.flightEnd = kFlightCrashed;
        return 2;
    }

    return 0;
}

} // namespace reborn::sim
