#include "sim/GuidedBody.h"

#include "core/X86.h"
#include "sim/SeekerPick.h"
#include "sim/Sensors.h"
#include "sim/TerrainAhead.h"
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
// The guidance word.
enum Guidance : uint32_t
{
    kDropped = 0x2,
    kStraightUp = 0x4,
    kCruise = 0x8,
    kLead = 0x10,
    kClimb = 0x20,
    kClimbLess = 0x40,
    kWeave = 0x80,
    kOverTerrain = 0x100,
    kDive = 0x200,
};

// The kinds by their seeker.
constexpr uint32_t kRearInfrared = 0x411;
constexpr uint32_t kInfrared = 0x412;
constexpr uint32_t kSemiActive = 0x413;
constexpr uint32_t kActive = 0x414;
constexpr uint32_t kCommand = 0x428;

constexpr uint8_t kFirstCheck = 0x10;
constexpr int32_t kUpSpeed = 0x3C;
constexpr int32_t kAlongSpeed = 10;

constexpr int32_t kSeekerFrom = 0x23; // the seeker works past this age
constexpr uint32_t kSeekerPeriod = 0xF;
constexpr int32_t kSunCosine = 0x3DD1;
constexpr uint32_t kSeenByHeat = 0x1;
constexpr uint32_t kSeenByRadar = 0x2;
constexpr int16_t kHeatCone = 0x3FFD;
constexpr int16_t kRadarCone = 0x3FF6;
constexpr int32_t kWarnWithin = 0x5DC00;     // 12 km
constexpr int32_t kOwnRadarWithin = 0x75300; // 15 km
constexpr int32_t kNoPickWithin = 16000;     // 500 m
constexpr int32_t kLeastClosing = 0x14;
constexpr int32_t kClosingFrom = 0x80; // the age from which it must close
constexpr int32_t kLostSteps = 0x30;   // what a lost one has left

constexpr int32_t kPassingFlag = 0x8; // the target's flag with which a pass goes off at it
constexpr int32_t kAspectLeast = 0xCCC;
constexpr int32_t kLeadLeastClosing = 200;
constexpr int32_t kLoftFrom = 0xFA; // the distance >> 8
constexpr int32_t kClimbAfter = 0x40;
constexpr int32_t kClimbFrom = 32000;
constexpr int32_t kCruiseEnd = 48000; // nearer it is a climbing one
constexpr int32_t kCruiseLowWithin = 0x186A01;
constexpr int32_t kCruiseLow = 0xE0;
constexpr int32_t kCruiseHigh = 0x500;
constexpr int32_t kTerrainClimb = 0x3D7;
constexpr int32_t kTerrainFloor = 0x640;
constexpr int32_t kTerrainOver = 0xC80;
constexpr int32_t kStraightenTurn = 0x99;
constexpr int32_t kWeaveBeyond = 0x3200;
constexpr int32_t kDiveSpeed = 0x514;

constexpr uint32_t kSmokeKind = 0x49;
constexpr int32_t kSmokeSteps = 0x10;
constexpr uint8_t kSmokeColour = 7;
constexpr uint8_t kSmokeWidthShift = 4;
constexpr int32_t kSmokeWidth = 0x10;
constexpr int32_t kEntry = static_cast<int32_t>(data::kMotorStepSize);

int16_t low16(int32_t value)
{
    return static_cast<int16_t>(value);
}

int32_t divide(int32_t a, int32_t b)
{
    return x86::idiv(x86::Dividend<int32_t>{a}, b).quotient;
}

int16_t part(int16_t v, int32_t factor)
{
    return low16(sar(mul(int32_t{v}, factor), 14));
}

Vector3s scaled(const Vector3s& v, int32_t factor)
{
    return {part(v.x, factor), part(v.y, factor), part(v.z, factor)};
}

Vector3s sum(const Vector3s& a, const Vector3s& b)
{
    return {low16(a.x + b.x), low16(a.y + b.y), low16(a.z + b.z)};
}

Vector3s difference(const Vector3s& a, const Vector3s& b)
{
    return {low16(a.x - b.x), low16(a.y - b.y), low16(a.z - b.z)};
}

Vector3s shifted(const Vector3s& v, int32_t count)
{
    return {low16(v.x >> count), low16(v.y >> count), low16(v.z >> count)};
}

// A unit vector along `v`: brought to 14 bits only when it needs more (scaleTo14 also widens a short one).
Vector3s unitAlong(const Vector3i& v)
{
    const int32_t over = bitLength(v) > 14 ? bitLength(v) - 14 : 0;
    Vector3s out{low16(sar(v.x, over)), low16(sar(v.y, over)), low16(sar(v.z, over))};

    normalize(out);

    return out;
}

// The flight's motor table of a type: two types fly with the later one in the files after FM12.
int32_t motorTable(const World& world, uint8_t slot)
{
    const data::WeaponTables& tables = world.game.weapons;

    if (world.version > data::MissionVersion::FM12)
    {
        for (const uint8_t later : tables.laterMotorTypes)
        {
            if (later == slot && tables.laterMotor != data::kNoMotor)
            {
                return tables.laterMotor;
            }
        }
    }

    return tables.types[slot].motor;
}

// The entry lies in the tables with its next (past them the original reads what follows; the walk ends here).
bool inTables(int32_t entry)
{
    return entry >= 0 && entry + 2 * kEntry <= static_cast<int32_t>(data::kMotorTablesSize);
}
} // namespace

bool GuidedBody::burning(const World& world) const
{
    return world.game.weapons.motors.at(motor).acceleration > 0;
}

int32_t GuidedBody::motorEntry(const World& world) const
{
    return (motor - motorTable(world, weaponType)) / kEntry;
}

void GuidedBody::stateRead(const World& world)
{
    motor = motorTable(world, weaponType);
}

void GuidedBody::make(const World& world, SimObject& launcher, const Vector3s& offset, const Vector3s& axis,
                      SimObject& at, uint8_t slot, SimObject* guide)
{
    weaponType = slot;

    const data::WeaponType& body = type(world);

    constructMoving(world, static_cast<uint32_t>(body.pylonKind));
    changed = kStateAll;
    collision.init(body.collisionFlags, kFirstCheck);
    age = 0;
    terrainIn = 0;
    holdHeight = 0;
    state = kToWarn;
    shooterId = launcher.id;
    side = launcher.side;

    Axes& axes = pose.axes;

    if ((launcher.flags & kObjectMoving) != 0)
    {
        pose = launcher.pose;

        const Vector3s& up = axes.axis[1];
        const Vector3s push = (body.guidance & kDropped) != 0
                                  ? Vector3s{low16(-up.x >> 11), low16(-up.y >> 11), low16(-up.z >> 11)}
                                  : shifted(axes.axis[0], 6);

        velocity = sum(launcher.velocity, push);
        speed = low16(static_cast<int32_t>(length(velocity)));
    }
    else
    {
        pose.position = launcher.pose.position;

        if ((body.guidance & kStraightUp) != 0)
        {
            scaleTo14(fixed::sub(at.pose.position, pose.position), axes.axis[1]);
            axes.axis[0] = {0, 0x4000, 0};
            speed = kUpSpeed;
        }
        else
        {
            axes.axis[0] = axis;
            axes.axis[1] = axis.x == 0 && axis.z == 0 ? Vector3s{0x4000, 0, 0} : Vector3s{0, 0x4000, 0};
            speed = kAlongSpeed;
        }

        orthonormalize(axes);
        velocity = scaled(axes.axis[0], speed);
    }

    const Vector3s out = toOuter(launcher.pose.axes, offset);

    pose.position = {add(pose.position.x, int32_t{out.x}), add(pose.position.y, int32_t{out.y}),
                     add(pose.position.z, int32_t{out.z})};
    target.set(&at);
    owner.set(guide != nullptr ? guide : &launcher);
    motor = motorTable(world, slot);

    const Vector3i away = fixed::sub(at.pose.position, pose.position);

    targetDistance = approxLength3(away.x, away.y, away.z);

    if (at.id == 0)
    {
        state |= kAtPoint;
    }

    placed();
}

void GuidedBody::receive(World& world, const Message& message)
{
    const uint32_t seeker = type(world).kind;

    if (message.kind != kMessageGuidanceLost || (seeker != kSemiActive && seeker != kCommand))
    {
        return;
    }

    if (age < 0x20 && !burning(world))
    {
        motor += kEntry;
    }

    lose(world);
    target.set(nullptr);
}

void GuidedBody::lose(World& world)
{
    state |= kLost | kToWarn;
    changed |= kStateTarget;
    world.sendStatesNow = true;
    age = sub(type(world).flightTime, kLostSteps);
}

GuidedBody::Sight GuidedBody::look()
{
    const Pose& at = target.get()->pose;
    Sight sight;

    sight.aspect = dot14(pose.axes.axis[0], at.axes.axis[0]);
    sight.away = fixed::sub(at.position, pose.position);
    sight.distance = approxLength3(sight.away.x, sight.away.y, sight.away.z);
    sight.direction = unitAlong(sight.away);
    sight.closing = sub(targetDistance, sight.distance);
    targetDistance = sight.distance;
    sight.noseCosine = dot14(sight.direction, pose.axes.axis[0]);

    return sight;
}

// Another object near the target in the seeker's cone taken for it; from FM12 it is to be told again.
void GuidedBody::pickAnother(World& world, uint32_t seen, int16_t cone, const Sight& sight)
{
    SimObject* const before = target.get();
    const uint16_t idBefore = before->id;

    target.set(seekerPick(world, seen, cone, targetDistance, *this, before, sight.direction));

    if (target.get() != before)
    {
        changed |= kStateTarget;
        world.sendStatesNow = true;
    }

    if (world.version > data::MissionVersion::FM11 && target.get() != nullptr && target.get()->id != idBefore)
    {
        state |= kToWarn;
    }
}

GuidedBody::Seen GuidedBody::seek(World& world, const Sight& sight)
{
    const data::WeaponType& body = type(world);
    const bool due = (world.clock & kSeekerPeriod) == 0;

    switch (body.kind)
    {
    case kRearInfrared:
    case kInfrared:
        if (world.timeOfDay.state.sunLight != 0 &&
            dot14(sight.direction, world.timeOfDay.state.sunDirection) > kSunCosine)
        {
            state |= kAtSun;
            target.set(nullptr);

            return Seen::Sun;
        }

        if ((due || (target.get()->flags & kSeenByHeat) == 0) && targetDistance < kWarnWithin)
        {
            pickAnother(world, kSeenByHeat, kHeatCone, sight);
        }

        break;

    case kSemiActive:
    case kCommand:
        // (No owner: another computer's body whose owner is not known here, its player gone since.)
        if (owner.get() == nullptr || owner.get()->radarTarget(world) == nullptr ||
            (owner.get()->flags & kObjectAlive) == 0)
        {
            return Seen::Lost;
        }

        [[fallthrough]];

    case kActive:
        if (targetDistance > kOwnRadarWithin)
        {
            if (owner.get() == nullptr || owner.get()->radarTarget(world) == nullptr)
            {
                return Seen::Lost;
            }
        }
        else if (due && targetDistance > kNoPickWithin)
        {
            pickAnother(world, kSeenByRadar, kRadarCone, sight);
        }

        break;

    default:
        break;
    }

    const SimObject* const followed = target.get();
    const bool gone = followed == nullptr || ((followed->flags & kObjectAlive) == 0 && (body.guidance & kLead) != 0);
    const bool outside = body.seekerCosine() > sight.noseCosine;
    const bool notClosing = sight.closing < kLeastClosing && age > kClosingFrom;

    return gone || outside || notClosing ? Seen::Lost : Seen::Kept;
}

// Above a far target: by a part of the level way beyond 1 km.
void GuidedBody::climb(int32_t guidance, Vector3i& away) const
{
    if (age <= kClimbAfter)
    {
        return;
    }

    const int32_t x = detail::magnitude(away.x);
    const int32_t z = detail::magnitude(away.z);
    const int32_t level = z < x ? add(sar(z, 1), x) : add(z, sar(x, 1));
    const int32_t beyond = sub(level, kClimbFrom);
    int32_t up = sar(beyond, 2);

    if ((guidance & kClimbLess) != 0)
    {
        up = sar(beyond, 4);
    }
    else if ((guidance & kDive) != 0)
    {
        up = add(up, sar(beyond, 3));
    }

    if (up > 0)
    {
        away.y = add(away.y, up);
    }
}

// The point it aims at, as the way to it.
void GuidedBody::aim(World& world, Sight& sight)
{
    const uint32_t guidance = type(world).guidance;
    Vector3i& away = sight.away;

    if ((guidance & kCruise) != 0 && sight.distance >= kCruiseEnd)
    {
        int32_t slope = add(sub(sar(sight.distance, 2), pose.position.y), sar(sight.distance, 3));

        slope = slope < 0 ? 0 : slope;

        if ((guidance & kOverTerrain) == 0)
        {
            holdHeight = targetDistance < kCruiseLowWithin ? kCruiseLow : kCruiseHigh;
        }
        else
        {
            terrainIn = sub(terrainIn, int32_t{1});

            if (terrainIn < 1)
            {
                terrainIn = terrainAhead(world, *this, kTerrainClimb, holdHeight, kTerrainFloor, 0);
                holdHeight = add(holdHeight, kTerrainOver);
            }
        }

        const int32_t over = mul(sub(pose.position.y, holdHeight), sar(sight.distance, 16));

        away.y = sub(away.y, slope < over ? slope : over);

        return;
    }

    if ((guidance & (kCruise | kLead)) != kLead)
    {
        if ((guidance & (kCruise | kClimb | kClimbLess)) != 0)
        {
            climb(static_cast<int32_t>(guidance), away);
        }

        return;
    }

    // Where the target will be; jamming shortens the lead; higher when far.
    const SimObject& followed = *target.get();
    const int32_t closing = sight.closing < kLeadLeastClosing ? kLeadLeastClosing : sight.closing;
    int32_t steps = sar(divide(targetDistance, closing), 2);

    if ((followed.ecm & kEcmLevel) != 0 && (guidance & kWeave) == 0)
    {
        steps = sar(steps, followed.ecm & 0x1F);
    }

    away.x = add(away.x, mul(int32_t{followed.velocity.x}, steps));
    away.z = add(away.z, mul(int32_t{followed.velocity.z}, steps));

    const int32_t loft = sub(sar(targetDistance, 8), kLoftFrom);

    away.y = add(away.y, mul(loft < 0 ? 0 : loft, 0x20));

    if (velocity.y > 0)
    {
        away.y = add(away.y, mul(int32_t{followed.velocity.y}, steps));
    }
}

void GuidedBody::turnTo(const World& world, Sight& sight)
{
    const int32_t most = type(world).turnLimit;
    Vector3s& nose = pose.axes.axis[0];

    scaleTo14(sight.away, sight.direction);
    normalize(sight.direction);

    if (most < sub(int32_t{0x4000}, dot14(nose, sight.direction)))
    {
        Vector3s turn = difference(sight.direction, nose);

        normalize(turn);
        nose = sum(nose, scaled(turn, most));
        normalize(nose);
        sight.direction = nose;
    }
    else
    {
        nose = sight.direction;
    }
}

// Before it guides: the nose to the velocity. (The limit is measured by the target's direction: the original's slip;
// corrected, by the velocity's.)
void GuidedBody::straighten(const World& world, Sight& sight)
{
    Vector3s& nose = pose.axes.axis[0];
    Vector3s along = velocity;

    normalize(along);

    const int32_t cosine =
        world.corrections.has(data::Correction::FirstTurn) ? int32_t{dot14(nose, along)} : int32_t{sight.noseCosine};

    if (sub(int32_t{0x4000}, cosine) > kStraightenTurn)
    {
        Vector3s turn = difference(along, nose);

        normalize(turn);
        nose = sum(nose, scaled(turn, kStraightenTurn));
    }
    else
    {
        nose = along;
    }

    sight.direction = along;
}

void GuidedBody::walkMotor(const World& world)
{
    const data::MotorTables& motors = world.game.weapons.motors;

    while (inTables(motor) && motors.at(motor).fromAge > age)
    {
        motor -= kEntry;
    }

    while (inTables(motor) && motors.at(motor + kEntry).fromAge < age)
    {
        motor += kEntry;
    }
}

void GuidedBody::changeSpeed(const World& world)
{
    const data::WeaponType& body = type(world);
    const auto atLeast = [](int32_t change) { return change < -2 ? -2 : change; };

    if (body.maxSpeed() < speed)
    {
        speed = add(speed, atLeast(sar(sub(int32_t{body.maxSpeed()}, speed), 4)));
        return;
    }

    speed = add(speed, int32_t{world.game.weapons.motors.at(motor).acceleration});

    const int16_t noseUp = pose.axes.axis[0].y;

    if ((body.guidance & kDive) != 0 && noseUp < 0)
    {
        int32_t change = -int32_t{noseUp} >> 9;
        const int32_t most = add(sar(pose.position.y, 9), kDiveSpeed);

        if (most < speed)
        {
            change = sar(sub(most, speed), 4);
        }

        speed = add(speed, change > 0 ? 1 : atLeast(change));
    }
}

void GuidedBody::fly(const World& world, Vector3s along)
{
    if ((state & kLost) == 0)
    {
        walkMotor(world);
    }

    changeSpeed(world);

    if ((type(world).guidance & kWeave) != 0 && targetDistance > kWeaveBeyond)
    {
        const Vector3s aside = shifted(pose.axes.axis[2], 5);

        along = (age & 4) != 0 ? sum(along, aside) : difference(along, aside);
    }

    velocity = scaled(along, low16(speed));
    orthonormalize(pose.axes);
}

int32_t GuidedBody::smokeLeft() const
{
    if ((state & kWentOff) == 0)
    {
        return -1;
    }

    return age < kSmokeSteps ? kSmokeSteps - age : 0;
}

// Gone off: a trail where it is, itself a smoke for a while, its motor past the entries that burn.
void GuidedBody::burnOut(World& world)
{
    if (Trail* trail = world.newTrail(); trail != nullptr)
    {
        trail->makeAt(world, this, {0, 0, 0}, kSmokeColour, kSmokeWidthShift, kSmokeWidth, kTrailShort);
        world.objects.add(*trail);
    }

    kind = kSmokeKind;
    age = 0;
    state |= kWentOff;

    while (inTables(motor) && burning(world))
    {
        motor += kEntry;
    }
}

StepResult GuidedBody::finish()
{
    target.set(nullptr);
    owner.set(nullptr);

    return StepResult::Finished;
}

StepResult GuidedBody::step(World& world)
{
    const data::WeaponType& body = type(world);

    age = add(age, int32_t{1});

    if (body.flightTime < age || health < 1)
    {
        if ((state & kWentOff) != 0)
        {
            return finish();
        }

        goOff(world, nullptr);
        burnOut(world);

        return StepResult::Going;
    }

    collision.countdown = low16(collision.countdown - 1);

    if (collision.countdown < 1 && collision.check(world, *this) != CollisionHit::None)
    {
        if ((state & kWentOff) == 0)
        {
            goOff(world, nullptr);
        }

        return finish();
    }

    if ((state & kWentOff) != 0)
    {
        return age > kSmokeSteps ? finish() : StepResult::Going;
    }

    if ((state & kAtSun) != 0)
    {
        age = add(age, int32_t{1});

        Vector3s sun = shifted(world.timeOfDay.state.sunDirection, 4);

        normalize(sun);
        pose.axes.axis[0] = sun;
        fly(world, sun);

        return StepResult::Going;
    }

    // (No target: another computer's body whose new target is not known here yet: straight on until it is.)
    if ((state & kLost) != 0 || target.get() == nullptr)
    {
        fly(world, pose.axes.axis[0]);
        return StepResult::Going;
    }

    if ((state & kToWarn) != 0 && targetDistance < kWarnWithin)
    {
        state = static_cast<uint16_t>(state & ~kToWarn);

        const int16_t arg = world.version > data::MissionVersion::FM11 ? low16(id) : int16_t{0};

        world.messages.send({id, target.get()->id, kMessageLaunched, arg});
    }

    Sight sight = look();

    if ((flags & kObjectRemote) == 0 && age > kSeekerFrom)
    {
        const Seen seen = seek(world, sight);

        if (seen == Seen::Sun)
        {
            fly(world, sight.direction);
            return StepResult::Going;
        }

        if (seen == Seen::Lost)
        {
            lose(world);
            return StepResult::Going;
        }
    }

    if ((body.guidance & kLead) != 0 && detail::magnitude(sight.closing) > divide(sight.distance, 4))
    {
        // It passes the target within this step.
        SimObject& followed = *target.get();

        if ((followed.flags & kPassingFlag) != 0)
        {
            data::Warhead warhead = body.warhead;

            warhead.damage =
                low16(sar(mul(add(detail::magnitude(sight.aspect), kAspectLeast), int32_t{warhead.damage}), 14));
            weaponGoesOff(world, *this, followed.pose.position, warhead, &followed);
            burnOut(world);
        }

        return StepResult::Going;
    }

    if (age > body.guideAfter)
    {
        aim(world, sight);
        turnTo(world, sight);
    }
    else
    {
        straighten(world, sight);
    }

    fly(world, sight.direction);

    return StepResult::Going;
}

} // namespace reborn::sim
