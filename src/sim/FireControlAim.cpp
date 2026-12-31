// The fire control's aim modes (.claude/docs/avionics.md "The aim modes"): each step's marks, ranges, time of flight
// and whether the weapon chosen can fire; and the geometry they and the radar modes share.
#include "sim/FireControl.h"

#include "core/Pose.h"
#include "core/X86.h"
#include "sim/BombFall.h"
#include "sim/Effect.h"
#include "sim/GroundRay.h"
#include "sim/GunLead.h"
#include "sim/SeekerPick.h"
#include "sim/Sensors.h"
#include "sim/World.h"

namespace reborn::sim
{

using namespace core;
using namespace core::fixed;
using core::fixed::detail::cosine16;
using core::fixed::detail::magnitude;
using core::fixed::detail::sine16;
using x86::add;
using x86::mul;
using x86::sar;
using x86::shl;
using x86::sub;

namespace
{
constexpr uint32_t kSightPeriod = 0xF;        // the ground between is looked at every 16th step
constexpr int32_t kNoRange = 0x270FC;         // the distance of an aim that meets no ground
constexpr uint32_t kKindRearInfrared = 0x411; // the missiles that home by themselves
constexpr uint32_t kKindInfrared = 0x412;
constexpr uint32_t kKindActive = 0x414;
constexpr uint32_t kKindRockets = 0x320;

constexpr int32_t kSlowestClosing = 200;
constexpr int32_t kLongestFlight = 0x3C0;
constexpr int16_t kActiveOwnRange = 0x753; // the active missile without the radar: its own seeker nearer than this
constexpr int16_t kMostCrossing = 0x199;
constexpr int32_t kSeekerFarthest = 0x4E200;
constexpr int16_t kBoresightCone = 0x3FE9;
constexpr int32_t kHelmetCone = 0x88;
constexpr int32_t kPickRadius = 0x593; // the ground target within this part (1.14) of the distance of the aim point
constexpr uint16_t kNotAircraftKinds = 0x3000;
constexpr uint16_t kAnyAltitudeGuidance = 0x208;
constexpr int32_t kGunFarthest = 0xAF00;
constexpr int32_t kGunNoLeadTime = 0x14;
constexpr int32_t kDiveLeast = -0x5B;
constexpr int32_t kBombsFastest = 600;
constexpr uint16_t kPointKeyWait = 0x20; // the trigger held this long after a shot lays the bombs' point down
constexpr int32_t kPointRayAhead = 0x3F07;
constexpr int16_t kPointRayDown = -0xB1D;
constexpr int16_t kSteerMost = 0x3E9;
constexpr int32_t kReleaseTime = 8;
constexpr int32_t kLongestFall = 0x5F0;
constexpr int16_t kPointBehind = 0x1000;
constexpr int32_t kGuidedBombFarthest = 0x9C400;
constexpr int16_t kGuidedBombSide = 0x2AA;
constexpr int16_t kGuidedBombLowest = -0x555;
constexpr int16_t kGuidedBombMark = 0xE3;
constexpr int16_t kSeekerStep = 4;
constexpr int16_t kSeekerMost = 500;

int32_t divide(int32_t a, int32_t b)
{
    return x86::idiv(x86::Dividend<int32_t>{a}, b).quotient;
}

int16_t magnitude16(int16_t value)
{
    return static_cast<int16_t>(value < 0 ? -int32_t{value} : int32_t{value});
}

int32_t approxLength(const Vector3i& v)
{
    return approxLength3(v.x, v.y, v.z);
}

// A distance as the weapons' ranges count it.
int16_t rangeOf(int32_t distance)
{
    return static_cast<int16_t>(sar(distance, 8));
}

Vector3s unit(const Vector3i& v)
{
    Vector3s out;

    scaleTo14(v, out);
    normalize(out);

    return out;
}

// The angles of a direction in the body's axes.
int16_t sideAngle(const TrigTables& trig, const Vector3s& v)
{
    return static_cast<int16_t>(arctangent(trig, v.z, v.x));
}

int16_t upAngle(const TrigTables& trig, const Vector3s& v)
{
    return static_cast<int16_t>(arctangent(trig, v.y, static_cast<int32_t>(length2(int32_t{v.x}, int32_t{v.z}))));
}

// The player's speed over the ground without the wind, the way ahead level along the flight path.
int32_t speedAcross(const PlayerAircraft& player)
{
    const int32_t x = player.airVelocity.x;
    const int32_t z = player.airVelocity.z;

    return static_cast<int32_t>(squareRoot(static_cast<uint32_t>(add(mul(z, z), mul(x, x)))));
}

Vector3s pathAhead(const PlayerAircraft& player)
{
    Vector3s ahead{player.fmPose.axes.axis[0].x, 0, player.fmPose.axes.axis[0].z};

    normalize(ahead);

    return ahead;
}

// The lock key taken: was it down?
bool takeLockKey(World& world)
{
    const bool down = (world.input.keys & kButtonLock) != 0;

    world.input.keys = static_cast<uint16_t>(world.input.keys & ~kButtonLock);

    return down;
}

SimObject* groundObjectNear(World& world, const Vector3i& point, int32_t radius, int16_t filter, uint16_t notFlags)
{
    if (world.groundStore == nullptr)
    {
        return nullptr;
    }

    return heldGroundObject(world, findNearestGround(world.groundStore->cells, world.game.kinds, point.z, point.x,
                                                     radius, static_cast<uint16_t>(filter), notFlags));
}

// The original's wide line of sight from the player to a point.
int16_t sightTo(World& world, const Vector3i& point)
{
    return lineOfSight(world, world.player.pose.position, point) ? int16_t{1} : int16_t{0};
}
} // namespace

void FireControl::aimStep(World& world)
{
    // (The original reads a weapon chosen in every mode but the first and the last.)
    static const data::WeaponType kNone{};
    const int32_t selected = world.player.stations.selectedWeapon;
    const data::WeaponType& weapon = selected < 0 ? kNone : world.game.weapons.types[static_cast<size_t>(selected)];

    switch (aimMode)
    {
    case kAimMissile:
        aimMissile(world, weapon);
        break;
    case kAimSeeker:
        aimSeeker(world, weapon);
        break;
    case kAimTvMissile:
        aimTvMissile(world, weapon);
        break;
    case kAimAntiRadar:
        aimAntiRadar(world, weapon);
        break;
    case kAimRadarMissile:
        aimRadarMissile(world, weapon);
        break;
    case kAimGunAir:
        aimGunAir(world, weapon);
        break;
    case kAimGunGround:
        aimGunGround(world, weapon);
        break;
    case kAimBombs:
        aimBombs(world, weapon);
        break;
    case kAimBombsAtPoint:
        aimBombsAtPoint(world, weapon);
        break;
    case kAimGuidedBomb:
        aimGuidedBomb(world, weapon);
        break;
    case kAimCleared:
        aimCleared(world);
        break;
    default:
        break;
    }
}

void FireControl::aimCleared(const World& world)
{
    aimMarkX = 0; // (its height stays: the original's slip)

    if (world.corrections.has(data::Correction::AimMarks))
    {
        aimMarkY = 0;
    }

    flightTime = 0;
    markElevation = 0;
    markAzimuth = 0;
    maxRange = 0;
    minRange = 0;
    aimMode = kAimNothing;
}

void FireControl::aimMissile(World& world, const data::WeaponType& weapon)
{
    PlayerAircraft& player = world.player;

    if ((flags & kSensorOn) == 0)
    {
        aimMode = kAimCleared;
        readyStations = 0;

        return;
    }

    if (selectedStations == 0)
    {
        aimMode = kAimCleared;
        return;
    }

    const SimObject& object = *target.get();
    const int16_t range = rangeOf(distance);
    const int32_t c = cosine(world.game.trigTables(), player.bank);

    markAzimuth = static_cast<int16_t>(sar(mul(int32_t{player.alpha}, c), 14) + (zoneAzimuth >> 1));
    markElevation = static_cast<int16_t>(zoneElevation >> 1);

    if (offNose <= weapon.launchCosine())
    {
        readyStations = 0;
    }
    else if (weapon.kind == kKindRearInfrared || weapon.kind == kKindInfrared)
    {
        // Its own seeker must see the target: within two thirds of its heat's range. (Farther the stations stay as
        // they are.)
        if (divide(shl(infraredRange(object, direction), 1), 3) > distance)
        {
            readyStations = selectedStations;
        }
    }
    else if ((flags & kRadarOn) != 0)
    {
        readyStations = selectedStations;
    }
    else if (weapon.kind != kKindActive)
    {
        readyStations = 0;
    }
    else if (range < kActiveOwnRange)
    {
        readyStations = selectedStations;
    }

    int32_t closing = int32_t{weapon.meanSpeed()} - closingSpeed;

    if (closing <= kSlowestClosing)
    {
        closing = kSlowestClosing;
    }

    flightTime = divide(distance, closing);

    if (flightTime >= kLongestFlight)
    {
        flightTime = kLongestFlight;
    }

    player.hudSymbols |= kHudSymbolFlightTime;

    const int32_t quarter = weapon.range() >> 2;
    const int16_t doubled = static_cast<int16_t>(aspect * 2);
    const int16_t turned = static_cast<int16_t>(aspect < 0 ? -int32_t{doubled} : int32_t{doubled});
    const int16_t fromBehind = static_cast<int16_t>((kHalfTurn - turned) * 2);

    maxRange = static_cast<int16_t>(sar(mul(int32_t{fromBehind}, quarter), 14) + quarter * 3 - closingSpeed);
    minRange = static_cast<int16_t>(weapon.minRange() - (closingSpeed >> 3));

    if (object.side == player.side)
    {
        return;
    }

    if ((player.hudSymbols & kHudSymbolNoRange) != 0)
    {
        if (readyStations != 0)
        {
            canFire = 1;
        }

        return;
    }

    if (range < minRange)
    {
        player.hudSymbols |= kHudSymbolTooNear;
    }
    else if (readyStations != 0 && range < maxRange && crossingRate < kMostCrossing)
    {
        canFire = 1;
        player.hudSymbols |= kHudSymbolMayFire;
    }
}

void FireControl::aimSeeker(World& world, const data::WeaponType& weapon)
{
    PlayerAircraft& player = world.player;

    player.hudSymbols |= kHudSymbolNoRange;

    if (readyStations != 0)
    {
        const SimObject& object = *groundTarget.get();

        if (object.side == player.side)
        {
            player.hudSymbols |= kHudSymbolOwnSide;
        }
        else
        {
            canFire = 1;
        }

        directionTo(world, object);
        bodyAngles(world);
        markAzimuth = static_cast<int16_t>(azimuth >> 2);
        markElevation = static_cast<int16_t>(elevation >> 2);

        // (The lock key is taken only while the seeker still holds it.)
        if (offNose < weapon.launchCosine() || distance > kSeekerFarthest || (object.flags & kObjectAlive) == 0 ||
            (object.flags & kObjectSeenByInfrared) == 0 || takeLockKey(world))
        {
            readyStations = 0;
            groundTarget.set(nullptr);
            markElevation = 0;
            markAzimuth = 0;
        }

        return;
    }

    if ((world.input.keys & kButtonLock) == 0)
    {
        return;
    }

    // Every moving object with heat, the player's own too: the last that fits is kept (the original's slips; corrected,
    // the first, and never its own).
    const bool first = world.corrections.has(data::Correction::LockSearch);

    for (SimObject* object = world.objects.first(); object != nullptr; object = object->next())
    {
        if ((object->flags & kObjectMoving) == 0 || (object->flags & kObjectSeenByInfrared) == 0 ||
            (first && object == &player))
        {
            continue;
        }

        directionTo(world, *object);
        bodyAngles(world);

        if (distance > kSeekerFarthest || weapon.launchCosine() > offNose)
        {
            continue;
        }

        if (world.keys.masterMode == kMasterBoresight)
        {
            if (offNose <= kBoresightCone)
            {
                continue;
            }
        }
        else if ((player.failures & kFailHelmet) != 0 ||
                 magnitude(int32_t{azimuth} - world.input.lookAzimuth) >= kHelmetCone ||
                 magnitude(int32_t{elevation} - world.input.lookElevation) >= kHelmetCone)
        {
            continue;
        }

        takeLockKey(world);
        readyStations = selectedStations;
        groundTarget.set(object);

        if (first)
        {
            return;
        }
    }
}

void FireControl::aimRadarMissile(World& world, const data::WeaponType& weapon)
{
    if ((flags & kRadarOn) == 0)
    {
        aimMode = kAimCleared;
        readyStations = 0;

        return;
    }

    if (selectedStations == 0)
    {
        aimMode = kAimCleared;
        return;
    }

    maxRange = weapon.range();
    minRange = weapon.minRange();
    missileZone(world, *target.get());
}

void FireControl::aimTvMissile(World& world, const data::WeaponType& weapon)
{
    maxRange = weapon.range();
    minRange = weapon.minRange();

    if (readyStations == 0)
    {
        if (steerSeeker(world) && distance <= int32_t{maxRange} * 0x100 && takeLockKey(world))
        {
            groundTarget.set(groundObjectNear(world, aimPoint, mulShift14Wide(distance, kPickRadius), targetFilter,
                                              kNotAircraftKinds));

            if (groundTarget.get() != nullptr)
            {
                readyStations = selectedStations;
            }
        }

        return;
    }

    aimPoint = groundTarget.get()->pose.position;

    if (trackAimPoint(world) && missileZone(world, *groundTarget.get()) && !takeLockKey(world))
    {
        return;
    }

    setAimMode(world);
}

void FireControl::aimAntiRadar(World& world, const data::WeaponType& weapon)
{
    const PlayerAircraft& player = world.player;
    const RadarWarning& heard = player.radarWarning;

    maxRange = weapon.range();

    if ((weapon.guidance & kAnyAltitudeGuidance) == 0)
    {
        maxRange = static_cast<int16_t>(sar(mul(int32_t{weapon.range()}, player.pose.position.y), 19) + maxRange);
    }

    minRange = weapon.minRange();

    if ((flags & kRadarSearching) != 0)
    {
        groundTarget.set(nullptr);
        distance = kNoRange;

        return;
    }

    if (readyStations == 0)
    {
        if ((world.input.keys & kButtonLock) == 0)
        {
            return;
        }

        int16_t best = weapon.launchCosine();
        SimObject* found = nullptr;

        for (int32_t i = 0; i < heard.radarCount && i < static_cast<int32_t>(RadarWarning::kRadars); ++i)
        {
            SimObject* const object = world.objects.find(heard.radar[static_cast<size_t>(i)]);

            if (object == nullptr || (object->flags & kObjectAlive) == 0 || (object->flags & kObjectOnGround) == 0)
            {
                continue;
            }

            direction = unit(fixed::sub(object->pose.position, player.pose.position));
            offNose = static_cast<int16_t>(dot14(direction, player.pose.axes.axis[0]));

            if (weapon.launchCosine() <= offNose && best < offNose)
            {
                found = object;
                best = offNose;
            }
        }

        if (found != nullptr)
        {
            takeLockKey(world);
            groundTarget.set(found);
            readyStations = selectedStations;

            if (world.corrections.has(data::Correction::LockSearch))
            {
                // (The search left the last radar's; corrected, the one found.)
                directionTo(world, *found);
                bodyAngles(world);
            }
        }

        return;
    }

    if (groundTarget.get() == nullptr)
    {
        // The stations ready and no target: the player's radar searched for a step and let it go. The original reads
        // through the empty reference here and ends; this program begins the aim anew (`avionics.md`).
        setAimMode(world);

        return;
    }

    const SimObject& object = *groundTarget.get();

    missileZone(world, object);

    bool listed = false;

    for (int32_t i = 0; i < heard.radarCount && i < static_cast<int32_t>(RadarWarning::kRadars) && !listed; ++i)
    {
        listed = object.id != 0 && heard.radar[static_cast<size_t>(i)] == object.id;
    }

    if (!listed || (object.flags & kObjectAlive) == 0 || takeLockKey(world))
    {
        setAimMode(world);
    }
}

void FireControl::directionTo(const World& world, const SimObject& object)
{
    const Vector3i away = fixed::sub(object.pose.position, world.player.pose.position);

    direction = unit(away);
    distance = approxLength(away);
}

void FireControl::bodyAngles(const World& world)
{
    const TrigTables& trig = world.game.trigTables();
    const Axes& axes = world.player.pose.axes;
    const Vector3s inBody = toInner(axes, direction);

    azimuth = sideAngle(trig, inBody);
    elevation = upAngle(trig, inBody);
    offNose = static_cast<int16_t>(dot14(axes.axis[0], direction));
}

void FireControl::levelAngles(const World& world)
{
    const TrigTables& trig = world.game.trigTables();
    const int32_t c = cosine16(trig, world.player.heading);
    const int32_t s = sine16(trig, world.player.heading);
    const auto part = [](int16_t v, int32_t factor) { return static_cast<int16_t>(sar(mul(int32_t{v}, factor), 14)); };
    const int32_t ahead = static_cast<int16_t>(part(direction.x, c) - part(direction.z, s));
    const int32_t aside = static_cast<int16_t>(part(direction.z, c) + part(direction.x, s));

    azimuth = static_cast<int16_t>(arctangent(trig, aside, ahead));
    elevation = static_cast<int16_t>(arctangent(trig, direction.y, static_cast<int32_t>(length2(ahead, aside))));
}

bool FireControl::missileZone(World& world, const SimObject& object)
{
    PlayerAircraft& player = world.player;
    const data::WeaponType& weapon = world.game.weapons.types[static_cast<size_t>(player.stations.selectedWeapon)];

    directionTo(world, object);
    bodyAngles(world);
    markAzimuth = static_cast<int16_t>(azimuth >> 2);
    markElevation = static_cast<int16_t>(elevation >> 2);
    flightTime = divide(distance, weapon.meanSpeed());
    player.hudSymbols |= kHudSymbolFlightTime;

    const int16_t range = rangeOf(distance);

    if (maxRange < range || offNose < weapon.launchCosine())
    {
        readyStations = 0;
        markElevation = 0;
        markAzimuth = 0;

        return false;
    }

    if (range < minRange)
    {
        player.hudSymbols |= kHudSymbolTooNear;
        return true;
    }

    canFire = 1;
    player.hudSymbols |= kHudSymbolMayFire;
    readyStations = selectedStations;

    return true;
}

void FireControl::aimGunAir(World& world, const data::WeaponType& weapon)
{
    PlayerAircraft& player = world.player;

    canFire = 1;

    if ((flags & kSensorOn) == 0)
    {
        return;
    }

    const SimObject& object = *target.get();

    markAzimuth = azimuth;
    markElevation = elevation;
    maxRange = weapon.farRange();
    minRange = weapon.nearRange();

    if (object.side != player.side)
    {
        const int16_t range = rangeOf(distance);

        if (range < minRange)
        {
            player.hudSymbols |= kHudSymbolTooNear;
        }
        else if (range < maxRange)
        {
            player.hudSymbols |= kHudSymbolMayFire;
        }
    }

    if (distance >= kGunFarthest)
    {
        aimMarkX = 0;
        aimMarkY = 0;
        flightTime = kGunNoLeadTime;

        return;
    }

    const TrigTables& trig = world.game.trigTables();
    const Vector3s place = toOuter(player.pose.axes, world.game.weapons.stationLayouts[player.typeIndex].places[0]);
    const Vector3i gun{add(player.pose.position.x, int32_t{place.x}), add(player.pose.position.y, int32_t{place.y}),
                       add(player.pose.position.z, int32_t{place.z})};
    Vector3s lead;
    const int16_t time = gunLead(lead, gun, weapon.muzzleSpeed(), object, player);
    const Vector3s inBody = toInner(player.pose.axes, lead);

    aimMarkX = static_cast<int16_t>(azimuth - sideAngle(trig, inBody));
    aimMarkY = static_cast<int16_t>(elevation - upAngle(trig, inBody));
    flightTime = time >> 4; // (seconds, and only here: the other aims' is in 1/16 s)
}

void FireControl::aimGunGround(World& world, const data::WeaponType& weapon)
{
    PlayerAircraft& player = world.player;
    int16_t far16 = 0;
    int16_t near16 = 0;

    if (weapon.kind == kKindRockets)
    {
        if (selectedStations == 0)
        {
            markElevation = 0;
            markAzimuth = 0;
            aimMode = kAimCleared;
            aimMarkX = 0;
            aimMarkY = 0;
            maxRange = 0;
            minRange = 0;

            return;
        }

        far16 = weapon.farRange();
        near16 = weapon.nearRange();
    }
    else
    {
        canFire = 1;
        far16 = weapon.groundFarRange();
        near16 = weapon.groundNearRange();
    }

    groundRangeAhead(world);

    const Vector3s& nose = player.pose.axes.axis[0];
    const auto shot = [&](int16_t own, int16_t along)
    { return static_cast<int16_t>(own + sar(mul(int32_t{along}, int32_t{weapon.muzzleSpeed()}), 14)); };
    const Vector3s v{shot(player.airVelocity.x, nose.x), shot(player.airVelocity.y, nose.y),
                     shot(player.airVelocity.z, nose.z)};

    // The shot's time to the ground, held within the times of the weapon's near and far ranges.
    int16_t time = shotFallTime(player.pose.position.y, v.y);
    const int32_t speed = static_cast<int16_t>(length(v));
    const int16_t longest = static_cast<int16_t>(divide(shl(int32_t{far16}, 8), speed));
    const int16_t shortest = static_cast<int16_t>(divide(shl(int32_t{near16}, 8), speed));

    if (time < shortest)
    {
        time = shortest;
    }
    else if (longest <= time)
    {
        time = longest;
    }

    const int32_t t = time;
    const TrigTables& trig = world.game.trigTables();
    const Vector3s inBody = toInner(
        player.pose.axes, unit({mul(int32_t{v.x}, t), sub(mul(int32_t{v.y}, t), shotDrop(t)), mul(int32_t{v.z}, t)}));

    markAzimuth = sideAngle(trig, inBody);
    markElevation = upAngle(trig, inBody);

    if (world.corrections.has(data::Correction::AimMarks))
    {
        aimMarkX = markAzimuth;
        aimMarkY = markElevation;
    }
    else
    {
        aimMarkX = markElevation; // (the height into the side's field, its own left as it was: the original's slip)
    }

    maxRange = far16;
    minRange = near16;

    const int16_t range = rangeOf(distance);

    if (range < near16)
    {
        player.hudSymbols |= kHudSymbolTooNear;
    }
    else if (range < far16 && player.pitch < kDiveLeast && readyStations != 0)
    {
        canFire = 1;
        player.hudSymbols |= kHudSymbolMayFire;
    }
}

void FireControl::aimBombs(World& world, const data::WeaponType& weapon)
{
    if (readyStations == 0)
    {
        return;
    }

    PlayerAircraft& player = world.player;
    const data::PlayerRadar& radar = world.game.weapons.radar;

    aimPoint = bombFall(weapon.kind, player.pose.position, player.airVelocity).impact;
    trackAimPoint(world);
    aimMarkX = azimuth;
    markAzimuth = azimuth;
    aimMarkY = elevation;
    markElevation = elevation;
    maxRange = 0;
    minRange = 0;

    if (distance > 0)
    {
        const bool level =
            player.pose.axes.axis[1].y > 0 && elevation < radar.closeCombatTop && player.speed < kBombsFastest;
        const bool inSight = elevation > radar.closeCombatBottom;

        if (level && inSight)
        {
            if (player.accel.y > 0)
            {
                canFire = 1;
                player.hudSymbols |= kHudSymbolMayFire;
            }
        }
        else if (level)
        {
            // The impact below the HUD: its mark drawn in by the 4th power of the elevation's cosine; the trigger held
            // lays the point ahead down and the bombs fall at it.
            const TrigTables& trig = world.game.trigTables();
            const int16_t c = static_cast<int16_t>(cosine(trig, elevation));
            const int32_t square = c < 0 ? 0 : static_cast<int16_t>(sar(mul(int32_t{c}, int32_t{c}), 14));

            markAzimuth = static_cast<int16_t>(sar(mul(sar(mul(square, square), 14), int32_t{markAzimuth}), 14));

            const int16_t waited =
                static_cast<int16_t>(static_cast<uint16_t>(world.clock) - static_cast<uint16_t>(lastShotClock));

            if ((world.input.keys & kButtonFire) != 0 && waited > kPointKeyWait)
            {
                const Vector3s ray{static_cast<int16_t>(sar(mul(cosine16(trig, markAzimuth), kPointRayAhead), 14)),
                                   kPointRayDown,
                                   static_cast<int16_t>(sar(mul(sine16(trig, markAzimuth), kPointRayAhead), 14))};

                if (rayToGround(aimPoint, player.pose.position, toOuter(player.pose.axes, ray)))
                {
                    aimMode = kAimBombsAtPoint;
                }
            }
        }
    }

    if (markElevation <= radar.closeCombatBottom)
    {
        markElevation = radar.closeCombatBottom;
    }
}

void FireControl::aimBombsAtPoint(World& world, const data::WeaponType& weapon)
{
    if (takeLockKey(world))
    {
        aimMode = kAimBombs;
        return;
    }

    if (readyStations == 0)
    {
        return;
    }

    PlayerAircraft& player = world.player;
    const TrigTables& trig = world.game.trigTables();

    player.hudSymbols |= kHudSymbolFlightTime;

    const Vector3i impact = bombFall(weapon.kind, player.pose.position, player.airVelocity).impact;

    // The time until the impact point reaches the point: the way between them along the path over the ground's speed.
    const Vector3i between = fixed::sub(aimPoint, impact);
    const int32_t along = mulShift14Wide(approxLength(between), dot14(unit(between), pathAhead(player)));

    flightTime = magnitude16(static_cast<int16_t>(divide(along, speedAcross(player))));

    Vector3i toPoint = fixed::sub(aimPoint, player.pose.position);

    distance = approxLength(toPoint);
    toPoint.y = 0;

    Vector3i toImpact = fixed::sub(impact, player.pose.position);

    maxRange = rangeOf(approxLength(toImpact));
    toImpact.y = 0;

    const Vector3s impactWay = unit(toImpact);
    const Vector3s pointWay = unit(toPoint);
    const int16_t aside =
        static_cast<int16_t>(arctangent(trig, cross14(pointWay, impactWay).y, dot14(pointWay, impactWay)));
    const int16_t steer = aside < -kSteerMost  ? static_cast<int16_t>(-kSteerMost)
                          : aside > kSteerMost ? kSteerMost
                                               : aside;

    aimMarkX = static_cast<int16_t>(steer >> 1);
    markAzimuth = aimMarkX;
    aimMarkY = 0;
    markElevation = 0;
    minRange = 0;
    canFire = 0;

    if (distance < 1)
    {
        player.hudSymbols |= kHudSymbolTooNear;
    }
    else
    {
        player.hudSymbols |= kHudSymbolMayFire;

        if (player.pose.axes.axis[1].y > 0 && flightTime < kReleaseTime && player.accel.y > 0)
        {
            canFire = 1;
        }
    }

    if (flightTime > kLongestFall || (canFire == 0 && couldFire == 1) || magnitude16(aside) > kPointBehind)
    {
        distance = 0;
        aimMode = kAimBombs;
        maxRange = 0;
    }

    couldFire = canFire;
}

void FireControl::aimGuidedBomb(World& world, const data::WeaponType& weapon)
{
    if (readyStations == 0)
    {
        if (steerSeeker(world) && distance <= kGuidedBombFarthest && takeLockKey(world))
        {
            groundTarget.set(groundObjectNear(world, aimPoint, mulShift14Wide(distance, kPickRadius), targetFilter, 0));

            if (groundTarget.get() != nullptr)
            {
                readyStations = selectedStations;
            }
        }

        return;
    }

    PlayerAircraft& player = world.player;

    aimPoint = groundTarget.get()->pose.position;
    trackAimPoint(world);

    const BombFall fall = bombFall(weapon.kind, player.pose.position, player.airVelocity);

    maxRange = rangeOf(approxLength(fixed::sub(player.pose.position, fall.impact)));
    minRange = rangeOf(approxLength(fixed::sub(player.pose.position, fall.nearest)));
    markAzimuth = azimuth;
    markElevation = static_cast<int16_t>(elevation / 3);

    const int32_t between = approxLength(fixed::sub(groundTarget.get()->pose.position, fall.nearest));
    const int32_t along = mulShift14Wide(between, dot14(direction, pathAhead(player)));

    flightTime = magnitude(divide(along, speedAcross(player)));
    player.hudSymbols |= kHudSymbolFlightTime;

    if (lineOfSight == 0 || distance > kGuidedBombFarthest || azimuth > kGuidedBombSide || azimuth < -kGuidedBombSide ||
        elevation > 0 || elevation < kGuidedBombLowest || takeLockKey(world))
    {
        setAimMode(world);
        return;
    }

    const int16_t range = rangeOf(distance);

    if (range <= maxRange && minRange <= range && magnitude16(markAzimuth) < kGuidedBombMark &&
        player.pose.axes.axis[1].y > 0 && player.accel.y > 0)
    {
        canFire = 1;
        player.hudSymbols |= kHudSymbolMayFire;
    }
}

void FireControl::projectAimPoint(World& world)
{
    const Vector3i& from = world.player.pose.position;

    direction = toOuter(world.player.pose.axes, seekerAxis);
    normalize(direction);

    if (direction.y < kRayLevel && add(int32_t{direction.y} * 0x40, from.y) <= 0)
    {
        lineOfSight = rayToGround(aimPoint, from, direction) ? int16_t{1} : int16_t{0};
        distance = approxLength(fixed::sub(from, aimPoint));

        return;
    }

    distance = kNoRange;
    lineOfSight = 0;
}

bool FireControl::steerSeeker(World& world)
{
    const uint16_t buttons = world.input.buttons;

    if ((flags & kRadarSearching) == 0 && (buttons & kButtonCursors) != 0)
    {
        if ((buttons & kButtonCursorLeft) != 0)
        {
            azimuth = static_cast<int16_t>(azimuth - kSeekerStep);
        }

        if ((buttons & kButtonCursorRight) != 0)
        {
            azimuth = static_cast<int16_t>(azimuth + kSeekerStep);
        }

        if ((buttons & kButtonCursorUp) != 0)
        {
            elevation = static_cast<int16_t>(elevation - kSeekerStep);
        }

        if ((buttons & kButtonCursorDown) != 0)
        {
            elevation = static_cast<int16_t>(elevation + kSeekerStep);
        }

        azimuth = azimuth < -kSeekerMost  ? static_cast<int16_t>(-kSeekerMost)
                  : azimuth > kSeekerMost ? kSeekerMost
                                          : azimuth;
        elevation = elevation < -kSeekerMost  ? static_cast<int16_t>(-kSeekerMost)
                    : elevation > seekerLimit ? seekerLimit
                                              : elevation;
        seekerAxisFromAngles(world);
    }

    if ((world.clock & kSightPeriod) == 0)
    {
        projectAimPoint(world);

        if (lineOfSight != 0)
        {
            lineOfSight = sightTo(world, aimPoint);
        }
    }
    else if (lineOfSight != 0)
    {
        projectAimPoint(world);
    }

    markAzimuth = azimuth;
    markElevation = elevation;

    return lineOfSight != 0;
}

bool FireControl::trackAimPoint(World& world)
{
    const TrigTables& trig = world.game.trigTables();
    const PlayerAircraft& player = world.player;

    distance = sim::directionTo(direction, aimPoint, player.pose.position);
    seekerAxis = toInner(player.pose.axes, direction);
    azimuth = sideAngle(trig, seekerAxis);
    elevation = upAngle(trig, seekerAxis);

    if ((world.clock & kSightPeriod) == 0)
    {
        lineOfSight = sightTo(world, aimPoint);
    }

    return lineOfSight != 0;
}

void FireControl::seekerAxisFromAngles(const World& world)
{
    const TrigTables& trig = world.game.trigTables();
    const int32_t level = cosine16(trig, elevation);

    seekerAxis = {static_cast<int16_t>(sar(mul(cosine16(trig, azimuth), level), 14)),
                  static_cast<int16_t>(sine(trig, elevation)),
                  static_cast<int16_t>(sar(mul(sine16(trig, azimuth), level), 14))};
}

} // namespace reborn::sim
