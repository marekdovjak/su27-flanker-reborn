#include "sim/Navigation.h"

#include "core/Pose.h"
#include "core/X86.h"
#include "sim/GameData.h"
#include "sim/PlayerAircraft.h"
#include "sim/Sensors.h"
#include "sim/World.h"

namespace reborn::sim
{

using namespace core;
using namespace core::fixed;
using x86::add;
using x86::mul;
using x86::neg;
using x86::sar;
using x86::shl;
using x86::sub;

namespace
{
constexpr uint16_t kAllHolds =
    Autopilot::kEngage | Autopilot::kRelease | Autopilot::kHoldBank | Autopilot::kHoldPitch | Autopilot::kHoldAltitude;
constexpr uint16_t kAltitudeOnly = Autopilot::kEngage | Autopilot::kRelease | Autopilot::kHoldAltitude;
constexpr uint16_t kBankAndPitch = Autopilot::kHoldBank | Autopilot::kHoldPitch;

constexpr int32_t kHeightError = 20000; // half the height's error held within this
constexpr int32_t kNearHeight = 0x200;  // the integral runs while the error with the climb's lead is within this
constexpr int32_t kIntegralMost = 15000;
constexpr int32_t kLeastCosine = 0x15E3;
constexpr int32_t kHighestPitch = 0x555;
constexpr int32_t kLowestPitch = -0x222;
constexpr int32_t kLowestPitchSpeed = 400; // from this speed the lowest pitch is -0x35520 / speed
constexpr int32_t kLowestPitchFactor = -0x35520;
constexpr int32_t kBankMost = 0xAAA;        // the bank the course hold asks for at most
constexpr int32_t kBankFullPressure = 1000; // below this control pressure less
constexpr int32_t kRudderBelow = 0x16C;     // a smaller bank: wings level and the rudder's trim instead
constexpr int32_t kRudderStep = 0x800;
constexpr int32_t kRudderMost = 0x550;
constexpr int32_t kOffsetMost = 8000; // the glide path's side offset, halved, held within this
constexpr int32_t kDriftMost = 0x2580;
constexpr int32_t kCaptureDistance = 960000; // the localizer is flown to from this near the threshold
constexpr int16_t kCaptureCosine = 0x3DD1;   // lined up within this of the glide path
constexpr int16_t kGlideAngle = 0x88;
constexpr int32_t kLeastLandingAltitude = 10; // metres: the glide path from above it
constexpr int32_t kFlareSteps = 0xF0;
constexpr int32_t kHeavy = 0x351E; // the empty mass ratio from which the first approach speeds' table is taken
constexpr int32_t kLight = 0x2CCC; // below it the third
// The approach speeds' bands by the height above the runway in metres.
constexpr int32_t kBandHigh = 0x15E;
constexpr int32_t kBandMiddle = 0xC8;
constexpr int32_t kBandLow = 0x32;
// The return's legs by the distance to the approach's entry: the speed and the height above the runway.
constexpr int32_t kReturnNear = 0x138800; // 40 km
constexpr int32_t kReturnMiddle = 3200000;
constexpr int16_t kReturnNearSpeed = 0x116;
constexpr int16_t kReturnMiddleSpeed = 0x14D;
constexpr int16_t kReturnFarSpeed = 0x185;
constexpr int32_t kReturnNearHeight = 32000; // 1,000 m
constexpr int32_t kReturnMiddleHeight = 64000;
constexpr int32_t kReturnFarHeight = 0x1F400;
constexpr size_t kSlots = 6;

int32_t divide(int32_t a, int32_t b)
{
    return x86::idiv(x86::Dividend<int32_t>{a}, b).quotient;
}

// A course's difference in 14 bits brought into -0x1FFF..0x2000.
uint16_t wrapCourse(uint16_t course)
{
    course = static_cast<uint16_t>(course & 0x3FFF);

    if (static_cast<int16_t>(course) > 0x2000)
    {
        course = static_cast<uint16_t>(course - 0x4000);
    }

    return course;
}

// The bank the autopilot may ask for: kBankMost, less below a control pressure of kBankFullPressure.
int32_t bankLimit(const PlayerAircraft& player)
{
    const int32_t pressure = player.pressureControl;

    if (pressure >= kBankFullPressure)
    {
        return kBankMost;
    }

    return add(divide(mul(sub(pressure, kBankFullPressure), kBankMost), kBankFullPressure), kBankMost);
}

// The level direction from `from` to `to` (normalised) and its length.
int32_t levelDirection(Vector3s& direction, const Vector3i& to, const Vector3i& from)
{
    return directionTo(direction, Vector3i{to.x, from.y, to.z}, from);
}

// Half of a value, held within ±most (a value below -2 most, its lowest bit aside, is -most).
int32_t halfWithin(int32_t value, int32_t most)
{
    if (static_cast<int32_t>(static_cast<uint32_t>(value) & ~uint32_t{1}) < -2 * most)
    {
        return -most;
    }

    const int32_t half = sar(value, 1);

    return half >= most ? most : half;
}

// A product with bits 12 and 13 cleared before the shift by 12 (as the autopilot's climb: the original's slip), or
// whole.
int32_t productShift12(int32_t a, int32_t b, bool whole)
{
    return sar(static_cast<int32_t>(static_cast<uint32_t>(mul(a, b)) & (whole ? 0xFFFFFFFFu : 0xFFFFCFFFu)), 12);
}

// A point's distance at which its speed takes it within reach: speed / 35 (in 16 bits) × speed × 16.
int32_t reach(int16_t speed)
{
    const int16_t part = static_cast<int16_t>(divide(speed, 0x23));

    return sar(shl(mul(int32_t{part}, int32_t{speed}), 5), 1);
}
} // namespace

void Navigation::start(const PlayerAircraft& player, const World& world)
{
    landingPhase = kToThreshold;
    mode = kNone;

    // The route's last point (a route of no points: its first, where the original reads before the route).
    const int32_t home =
        world.airfields.nearest(player.route[player.waypointCount <= 0 ? 0 : player.waypointCount - 1].position);

    airfield = home < 0 ? kNoAirfield : static_cast<int16_t>(home);
    approachSlot = home < 0 ? 0 : home;
    approach = world.airfields.approach(static_cast<size_t>(approachSlot), world.game.trigTables());
}

void Navigation::setLegCourse(const PlayerAircraft& player, const TrigTables& trig)
{
    if (mode == kRoute && player.waypoint != 0)
    {
        const Vector3i& to = player.route[player.waypoint].position;
        const Vector3i& from = player.route[player.waypoint - 1].position;
        Vector3s leg;

        scaleTo14(fixed::sub(to, from), leg);
        legCourse = static_cast<uint16_t>(arctangent(trig, leg.z, leg.x) & 0x3FFF);

        return;
    }

    legCourse = static_cast<uint16_t>(approach.heading);
}

void Navigation::nextMode(PlayerAircraft& player, const World& world)
{
    Autopilot& autopilot = player.autopilot;

    autopilot.modes = kAllHolds;
    autopilot.trimRoll = 0;
    autopilot.targetBank = 0;
    autopilot.targetPitch = 0;
    directorPitch = 0;
    wantedAltitude = player.pose.position.y;
    altitudeError = 0;
    landingPhase = kToThreshold;

    switch (mode)
    {
    case kNone:
        mode = kRoute;

        if (player.waypoint >= player.waypointCount)
        {
            player.waypoint = 0;
        }

        // The first waypoint from the current one not of a take-off or a landing.
        while (player.waypoint < player.waypointCount)
        {
            const int16_t kind = player.route[player.waypoint].kind;

            if (kind != kWaypointTakeOff && kind != kWaypointLanding)
            {
                break;
            }

            ++player.waypoint;
        }

        if (player.waypoint < player.waypointCount)
        {
            break;
        }

        // None to fly to: the return.
        [[fallthrough]];

    case kRoute:
        mode = kReturn;
        autopilot.trimRudder = 0;
        break;

    case kReturn:
        autopilot.modes = kAltitudeOnly;
        mode = kLanding;
        landingPhase = kToThreshold;
        autopilot.trimRudder = 0;
        break;

    case kLanding:
        autopilot.modes = kAltitudeOnly;
        mode = kNone;
        break;

    default:
        break;
    }

    setLegCourse(player, world.game.trigTables());
}

void Navigation::step(PlayerAircraft& player, World& world)
{
    player.hudSymbols = 0;

    switch (mode)
    {
    case kNone:
        directorPitch = 0;
        directorBank = 0;
        break;

    case kRoute:
        route(player, world);
        break;

    case kReturn:
        returnHome(player, world);
        break;

    case kLanding:
        landing(player, world);
        break;

    default:
        break;
    }

    if (player.regime == PlayerAircraft::kRegimeGround)
    {
        player.autopilot.targetPitch = 0;
        player.autopilot.targetBank = 0;
        player.hudSymbols &= ~uint32_t{kHudSymbolRouteData};
    }
}

void Navigation::stepDirectorPitch(const PlayerAircraft& player)
{
    const int32_t towards = sub(sub(int32_t{player.autopilot.targetPitch}, int32_t{directorPitch}), player.pitch);

    directorPitch = static_cast<int16_t>(add(sar(towards, 1), int32_t{directorPitch}));
}

void Navigation::route(PlayerAircraft& player, World& world)
{
    const TrigTables trig = world.game.trigTables();

    player.hudSymbols |= kHudSymbolWaypoint | kHudSymbolRouteData;

    const uint16_t keys = world.input.keys;

    world.input.keys = static_cast<uint16_t>(keys & ~kButtonContact);

    if ((keys & kButtonContact) != 0)
    {
        // The next waypoint not of a take-off or a landing. The original searches for ever when every waypoint is
        // of those kinds; МАРШ is entered only with one that is not, so once round finds it (this code stops there).
        for (int16_t tries = 0; tries < player.waypointCount; ++tries)
        {
            ++player.waypoint;

            if (player.waypoint >= player.waypointCount)
            {
                player.waypoint = 0;
            }

            const int16_t kind = player.route[player.waypoint].kind;

            if (kind != kWaypointTakeOff && kind != kWaypointLanding)
            {
                break;
            }
        }

        setLegCourse(player, trig);
    }

    toPoint(player, trig, player.route[player.waypoint].position);

    const int16_t speed = player.route[player.waypoint].speed;

    wantedSpeed = speed;

    if (reach(speed) > distance)
    {
        ++player.waypoint;

        if (player.waypoint == player.waypointCount)
        {
            // After the last the first, whatever its kind (the key above looks for one to fly to; corrected this too).
            player.waypoint = 0;

            if (world.corrections.has(data::Correction::RouteRound))
            {
                for (int16_t i = 0; i < player.waypointCount; ++i)
                {
                    const int16_t kind = player.route[i].kind;

                    if (kind != kWaypointTakeOff && kind != kWaypointLanding)
                    {
                        player.waypoint = i;
                        break;
                    }
                }
            }
        }
        else if (player.route[player.waypoint].kind == kWaypointLanding)
        {
            nextMode(player, world);
            return;
        }

        setLegCourse(player, trig);
    }

    const int32_t height = player.route[player.waypoint].position.y;

    wantedAltitude = height;
    wantedAltitudeM = static_cast<int16_t>(sar(height, 5));
    holdCourse(player);
    holdAltitude(player, trig, world.corrections.has(data::Correction::Rounding));
    stepDirectorPitch(player);
    directorBank = static_cast<int16_t>(neg(int32_t{courseError}));
    player.autopilot.modes |= Autopilot::kHoldBank;
}

void Navigation::returnHome(PlayerAircraft& player, World& world)
{
    const TrigTables trig = world.game.trigTables();

    player.hudSymbols |= kHudSymbolWaypoint | kHudSymbolRouteData;

    const uint16_t keys = world.input.keys;

    world.input.keys = static_cast<uint16_t>(keys & ~kButtonContact);

    if ((keys & kButtonContact) != 0)
    {
        // The next airfield's slot, and the approach of the airfield nearest to it (the old one let go: nothing).
        airfield = static_cast<int16_t>(airfield + 1);

        if (airfield >= static_cast<int16_t>(kSlots))
        {
            airfield = 0;
        }

        const int32_t nearest = world.airfields.nearest(world.airfields.slot(static_cast<size_t>(airfield)).position);

        approachSlot = nearest < 0 ? 0 : nearest;
        approach = world.airfields.approach(static_cast<size_t>(approachSlot), trig);
        setLegCourse(player, trig);
    }

    toPoint(player, trig, approach.entry);

    int32_t above = 0;

    if (distance < kReturnNear)
    {
        wantedSpeed = kReturnNearSpeed;
        above = kReturnNearHeight;
    }
    else if (distance < kReturnMiddle)
    {
        wantedSpeed = kReturnMiddleSpeed;
        above = kReturnMiddleHeight;
    }
    else
    {
        wantedSpeed = kReturnFarSpeed;
        above = kReturnFarHeight;
    }

    const int32_t height = add(approach.entry.y, above);

    wantedAltitude = height;
    wantedAltitudeM = static_cast<int16_t>(sar(height, 5));
    holdAltitude(player, trig, world.corrections.has(data::Correction::Rounding));
    holdCourse(player);
    stepDirectorPitch(player);
    directorBank = static_cast<int16_t>(neg(int32_t{courseError}));

    if (reach(wantedSpeed) > distance)
    {
        nextMode(player, world);
    }
}

void Navigation::landing(PlayerAircraft& player, World& world)
{
    const TrigTables trig = world.game.trigTables();
    Autopilot& autopilot = player.autopilot;
    const Vector3i& position = player.pose.position;
    Vector3s direction;

    directionTo(direction, position, approach.threshold); // from the threshold to the aircraft
    distance = approxLength2(sub(position.x, approach.threshold.x), sub(position.z, approach.threshold.z));

    const int32_t onGlide = dot14(direction, approach.glide);

    switch (landingPhase)
    {
    case kToThreshold:
    {
        player.hudSymbols |= kHudSymbolWaypoint;
        wantedCourse = static_cast<uint16_t>(arctangent(trig, direction.z, neg(int32_t{direction.x})) & 0x3FFF);

        if (kCaptureDistance > distance)
        {
            levelDirection(direction, approach.threshold, position);
            wantedCourse = static_cast<uint16_t>(arctangent(trig, neg(int32_t{direction.z}), direction.x) & 0x3FFF);

            // The lining up is the direction's before it was made level (the original's).
            if (kCaptureCosine < onGlide && kCaptureDistance > distance && player.altitude > kLeastLandingAltitude)
            {
                landingPhase = kGlidePath;
                autopilot.modes |= kBankAndPitch;

                if (player.emptyMassRatio < kLight)
                {
                    speedTable = 2;
                }
                else
                {
                    speedTable = player.emptyMassRatio >= kHeavy ? 0 : 1;
                }
            }
        }

        courseError = static_cast<int16_t>(wrapCourse(static_cast<uint16_t>(wantedCourse - player.heading)));
        directorPitch = 0;
        directorBank = static_cast<int16_t>(neg(int32_t{courseError}));
        wantedSpeed = static_cast<int16_t>(player.speed);
        autopilot.targetPitch = static_cast<int16_t>(player.pitch);
        autopilot.targetBank = static_cast<int16_t>(player.bank);

        return;
    }

    case kGlidePath:
    {
        const std::array<int16_t, data::kApproachBands>& speeds = world.game.weapons.approachSpeeds[speedTable];

        player.hudSymbols |= kHudSymbolRouteData;

        // Across the localizer: the angle off the runway's axis to the point past its far end.
        levelDirection(direction, approach.beyond, position);

        const Vector3s cross = cross14(approach.along, direction);
        const int32_t ahead = dot14(direction, approach.along);

        wantedCourse = static_cast<uint16_t>(arctangent(trig, neg(int32_t{direction.z}), direction.x) & 0x3FFF);

        const int16_t across =
            static_cast<int16_t>(neg(int32_t{static_cast<int16_t>(arctangent(trig, cross.y, ahead))}));

        localizer = across;
        courseError = across;

        // Above or below the glide path: the angle up from the threshold.
        directionTo(direction, position, approach.threshold);

        const Vector3s back{neg(approach.along.x), neg(approach.along.y), neg(approach.along.z)};
        const int32_t down = dot14(back, direction);

        glidePath = static_cast<int16_t>(
            sub(int32_t{static_cast<int16_t>(arctangent(trig, direction.y, down))}, int32_t{kGlideAngle}));

        const int32_t length = levelDirection(direction, position, approach.touchdown);

        lateral = mulShift14Wide(length, dot14(approach.across, direction));

        const int32_t height = add(approach.touchdown.y, mulShift14Wide(distance, int32_t{approach.glide.y}));

        wantedAltitude = height;

        const int16_t heightM = static_cast<int16_t>(sar(height, 5));

        wantedAltitudeM = heightM;

        const int32_t above = sub(int32_t{heightM}, sar(approach.touchdown.y, 5));

        if (above > kBandHigh)
        {
            wantedSpeed = speeds[0];
        }
        else if (above > kBandMiddle)
        {
            wantedSpeed = speeds[1];
        }
        else if (above > kBandLow)
        {
            wantedSpeed = speeds[2];
        }
        else
        {
            wantedSpeed = speeds[3];
        }

        if (kCaptureCosine > down || kCaptureDistance < distance)
        {
            // Off the cone or too far back: to the threshold again (the steps below still run).
            landingPhase = kToThreshold;
            autopilot.trimRoll = 0;
            autopilot.modes = static_cast<uint16_t>(autopilot.modes & ~kBankAndPitch);
        }

        alignRunway(player, world.corrections.has(data::Correction::Rounding));
        holdAltitude(player, trig, world.corrections.has(data::Correction::Rounding));
        stepDirectorPitch(player);
        directorBank = courseError;

        if (dot14(direction, approach.along) > 0)
        {
            // Past the touchdown: the flare (the side offset turned, which nothing reads any more).
            lateral = neg(lateral);
            wantedAltitude = approach.touchdown.y;
            wantedAltitudeM = static_cast<int16_t>(sar(approach.touchdown.y, 5));
            autopilot.targetBank = 0;
            landingPhase = kFlare;
            flareTimer = kFlareSteps;
            wantedSpeed = speeds[3];
        }

        return;
    }

    case kFlare:
    {
        flareTimer = sub(flareTimer, 1);
        player.hudSymbols |= kHudSymbolWaypoint;

        const uint16_t course = static_cast<uint16_t>(0x4000 - approach.heading);

        wantedCourse = course;
        courseError = static_cast<int16_t>(wrapCourse(static_cast<uint16_t>(course - player.heading)));
        holdAltitude(player, trig, world.corrections.has(data::Correction::Rounding));
        holdCourse(player);
        stepDirectorPitch(player);
        directorBank = static_cast<int16_t>(neg(int32_t{courseError}));

        if (player.regime == PlayerAircraft::kRegimeGround || flareTimer == 0)
        {
            autopilot.modes = static_cast<uint16_t>(autopilot.modes & ~kBankAndPitch);
            landingPhase = kToThreshold;
        }

        return;
    }

    default:
        return;
    }
}

void Navigation::toPoint(const PlayerAircraft& player, const TrigTables& trig, const Vector3i& point)
{
    Vector3i to = fixed::sub(point, player.pose.position);
    Vector3s direction;

    scaleTo14(to, direction);
    normalize(direction);

    Vector3s path{player.fmStep.x, 0, player.fmStep.z};

    normalize(path);

    const Vector3s cross = cross14(path, direction);

    courseError = static_cast<int16_t>(arctangent(trig, cross.y, dot14(direction, path)));
    wantedCourse = static_cast<uint16_t>(arctangent(trig, neg(int32_t{direction.z}), direction.x) & 0x3FFF);
    to.y = 0;
    distance = approxLength3(to.x, to.y, to.z);
}

void Navigation::holdAltitude(PlayerAircraft& player, const TrigTables& trig, bool whole)
{
    const int32_t half = halfWithin(sub(player.pose.position.y, wantedAltitude), kHeightError);
    const int32_t nearness = sub(kHeightError, half < 0 ? neg(half) : half);
    const int32_t climb = productShift12(sar(player.speedFine, 10), int32_t{player.fmPose.axes.axis[0].y}, whole);
    const int32_t lead = add(half, divide(mul(divide(mul(climb, nearness), kHeightError), nearness), kHeightError));
    const bool near = lead >= 0 ? lead < kNearHeight : lead > -kNearHeight;

    if (!near && !(mode == kLanding && landingPhase == kGlidePath))
    {
        altitudeError = 0;
    }
    else
    {
        const int32_t sum = add(sar(half, 4), altitudeError);

        if (sum < -kIntegralMost)
        {
            altitudeError = -kIntegralMost;
        }
        else
        {
            altitudeError = sum >= kIntegralMost ? kIntegralMost : sum;
        }
    }

    int32_t cosBank = static_cast<int16_t>(cosine(trig, player.bank));

    if (cosBank < kLeastCosine)
    {
        cosBank = kLeastCosine;
    }

    const int32_t lowest = player.speed >= kLowestPitchSpeed ? divide(kLowestPitchFactor, player.speed) : kLowestPitch;
    const int32_t pitch =
        sub(sub(add(sar(sub(int32_t{0x4000}, cosBank), 4), int32_t{player.alpha}), sar(altitudeError, 3)), lead);

    if (lowest > pitch)
    {
        player.autopilot.targetPitch = static_cast<int16_t>(lowest);
        return;
    }

    player.autopilot.targetPitch = static_cast<int16_t>(pitch >= kHighestPitch ? kHighestPitch : pitch);
}

void Navigation::holdCourse(PlayerAircraft& player)
{
    Autopilot& autopilot = player.autopilot;

    courseError = static_cast<int16_t>(wrapCourse(static_cast<uint16_t>(courseError)));

    const int16_t error = static_cast<int16_t>(sub(int32_t{courseError}, int32_t{player.beta}));

    courseError = error;

    const int32_t wanted = neg(mul(int32_t{error}, 4));
    const int32_t limit = bankLimit(player);
    int32_t bank = 0;

    if (wanted < neg(limit))
    {
        bank = neg(limit);
    }
    else
    {
        bank = limit >= wanted ? wanted : limit;
    }

    if ((bank < 0 ? neg(bank) : bank) > kRudderBelow)
    {
        autopilot.trimRudder = 0;
        autopilot.targetBank = static_cast<int16_t>(bank);
    }
    else
    {
        const int32_t turn =
            add(add(divide(mul(int32_t{player.rates.y}, 9), 6), mul(int32_t{error}, 3)), player.betaDelta);
        const int32_t step = sar(mul(turn, 2), 3);

        if (step < -kRudderStep)
        {
            autopilot.trimRudder = static_cast<int16_t>(sub(int32_t{autopilot.trimRudder}, kRudderStep));
        }
        else
        {
            const int16_t change = static_cast<int16_t>(step >= kRudderStep ? kRudderStep : step);

            autopilot.trimRudder = static_cast<int16_t>(add(int32_t{autopilot.trimRudder}, int32_t{change}));
        }

        int16_t trim = autopilot.trimRudder;

        if (trim < -kRudderMost)
        {
            trim = static_cast<int16_t>(-kRudderMost);
        }
        else if (trim >= kRudderMost)
        {
            trim = static_cast<int16_t>(kRudderMost);
        }

        autopilot.targetBank = 0;
        autopilot.trimRudder = trim;
    }

    if ((player.lamps & kLampAuto) == 0)
    {
        autopilot.trimRudder = 0;
    }
}

void Navigation::alignRunway(PlayerAircraft& player, bool whole)
{
    const int32_t offset = halfWithin(lateral, kOffsetMost);
    const int32_t side = dot14(player.fmPose.axes.axis[0], approach.across);
    const int16_t wind = static_cast<int16_t>(length(player.wind));
    int32_t drift = productShift12(add(shl(int32_t{wind}, 4), sar(player.speedFine, 10)), side, whole);

    if (drift < -kDriftMost)
    {
        drift = -kDriftMost;
    }
    else if (drift >= kDriftMost)
    {
        drift = kDriftMost;
    }

    const int32_t limit = bankLimit(player);
    const int32_t bank = sar(neg(add(offset, drift)), 2);

    if (neg(limit) > bank)
    {
        player.autopilot.targetBank = static_cast<int16_t>(neg(limit));
        return;
    }

    player.autopilot.targetBank = static_cast<int16_t>(limit >= bank ? bank : limit);
}

} // namespace reborn::sim
