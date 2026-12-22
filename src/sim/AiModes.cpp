// The AI aircraft's modes beside the route (.claude/docs/sim.md "AI aircraft"): the take-off, the landing to the end
// of its flight with its final approach, the formation on a leader, the wingmen let go, the destroyed aircraft's dive;
// the messages of a flight it answers.
#include "core/Pose.h"
#include "core/X86.h"
#include "sim/AiAircraft.h"
#include "sim/GameData.h"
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
constexpr int16_t kUp = 0x4000;
constexpr uint32_t kTypeEjects = 0x10;      // its pilot ejects when it is destroyed
constexpr uint32_t kTypeAfterburner = 0x20; // the type's flags: it takes off with the afterburner
constexpr uint32_t kTypeDragChute = 0x80;   // a drag chute after its landing
constexpr uint32_t kTypeTogether = 0x100;   // its group's aircraft come together; it lands on a lane of its own
constexpr uint32_t kTypeClass = 0xF;
constexpr int32_t kBomberClass = 3; // the classes above it skip the landing's flight out
constexpr uint16_t kTakeOffFlaps = Switches::kFlaps | Switches::kPart4;
constexpr uint16_t kLandingParts = Switches::kFlaps | Switches::kAirbrake | Switches::kPart4;
constexpr int16_t kTakeOffPitch = 0xB1D; // the take-off's climb of an aircraft that leads a flight
constexpr int32_t kTakeOffHeight = 16000;
constexpr int32_t kGearUpAbove = 800;
constexpr int32_t kFlapsUpAbove = 0xF00;
constexpr int32_t kTakeOffSpeed = 0xF0;
constexpr int32_t kLandingSpeed = 300;
constexpr int32_t kFinalSpeed = 0xDC;
constexpr int32_t kFlyOutDistance = 480000;
constexpr int32_t kFlapsWithin = 480000;
constexpr int32_t kGearWithin = 0x36B00;
constexpr int32_t kAirbrakeWithin = 0xFA00;
constexpr int32_t kClaimWithin = 0x9600;
constexpr int32_t kRunwayHeld = 800;
constexpr int32_t kStoppedWait = 0x50;
constexpr int32_t kChuteBelowSpeed = 0x28;
constexpr int32_t kOnTrack = 0x3CA7;
constexpr int32_t kWingmenOffWait = 0x80;

enum TakeOffStep : int32_t
{
    kTakeOffRoll = 1,
    kTakeOffRotate = 2,
    kTakeOffClimb = 3,
    kTakeOffFlapsUp = 4,
    kTakeOffJoin = 5,
};

enum LandingStep : int32_t
{
    kLandingApproach = 1,
    kLandingTurnOut = 2,
    kLandingClimb = 3,
    kLandingFlyOut = 4,
    kLandingTurnBack = 5,
    kLandingLineUp = 6,
    kLandingTurnFinal = 7,
    kLandingFinal = 8,
    kLandingFinalGear = 9,
    kLandingFinalAirbrake = 10,
    kLandingClaim = 11,
    kLandingFlare = 12,
    kLandingRollOut = 13,
    kLandingChute = 14,
    kLandingStopped = 15,
    kLandingLeave = 16,
    kLandingGoAround = 0x11,
};

enum FormationPhase : int32_t
{
    kFormationMeasure = 1,
    kFormationJoin = 2,
    kFormationGlued = 3,
    kFormationBreak = 4,
    kFormationOrder = 5,
};

int16_t lowWord(int32_t value)
{
    return static_cast<int16_t>(value);
}

// The magnitude in 16 bits, as the original compares it (-0x8000 stays negative).
int16_t magnitude16(int16_t v)
{
    return static_cast<int16_t>(v < 0 ? -int32_t{v} : int32_t{v});
}

// The files above FM12 make the axes orthonormal after the AI sets them directly.
bool afterFm12(const World& world)
{
    return world.version > data::MissionVersion::FM12;
}

// Both up axes straight up.
void upright(AiAircraft& aircraft)
{
    aircraft.pose.axes.axis[1] = {0, kUp, 0};
    aircraft.poseFine.axes.axis[1] = {0, kOne17, 0};
}

// An axis a quarter of the way to the leader's.
void quarterTowards(Vector3s& axis, const Vector3s& leaders)
{
    const auto step = [](int16_t own, int16_t theirs)
    { return lowWord(own + static_cast<int16_t>(static_cast<int16_t>(theirs - own) >> 2)); };
    axis = {step(axis.x, leaders.x), step(axis.y, leaders.y), step(axis.z, leaders.z)};
}

void quarterTowards(Vector3i& axis, const Vector3i& leaders)
{
    axis = {add(axis.x, sar(sub(leaders.x, axis.x), 2)), add(axis.y, sar(sub(leaders.y, axis.y), 2)),
            add(axis.z, sar(sub(leaders.z, axis.z), 2))};
}

// The formation's offset to its slot brought down to a step: shifted right by 5 and its rough length's 1,024s (at
// most 4), in 16 bits.
void shrink(Vector3s& v)
{
    int32_t length = sar(approxLength3(v.x, v.y, v.z), 10);
    if (lowWord(length) >= 4)
    {
        length = 4;
    }
    const int32_t shift = (length + 5) & 0xFF;
    v = {static_cast<int16_t>(sar(int32_t{v.x}, shift)), static_cast<int16_t>(sar(int32_t{v.y}, shift)),
         static_cast<int16_t>(sar(int32_t{v.z}, shift))};
}
} // namespace

int32_t AiAircraft::modeTakeOff(World& world)
{
    const data::AircraftTypeData& type = world.game.tables.aircraftTypes[typeIndex];
    const uint32_t now = world.clock;
    const std::array<int16_t, 7>& travel = world.game.tables.switchTravel;
    // A flight's leader climbs at its own pitch, one alone at its type's steepest.
    int32_t pitch = kTakeOffPitch;
    if (tailId == 0)
    {
        pitch = lowWord(type.ai.climbSine);
    }
    switch (modeStep)
    {
    case kTakeOffRoll:
        wantedSpeed = kTakeOffSpeed;
        accel = type.ai.takeOffAcceleration;
        switches.set(kTakeOffFlaps, now, travel);
        if ((type.flags & kTypeAfterburner) != 0)
        {
            aiFlags |= kAiAfterburner;
            switches.set(Switches::kAfterburner, now, travel);
            wantedSpeed = add(wantedSpeed, 0x28);
        }
        ++modeStep;
        break;
    case kTakeOffRotate:
        if (type.ai.rotateSpeed <= speed)
        {
            accel = type.ai.acceleration;
            ++modeStep;
            return 0;
        }
        if (sub(type.ai.rotateSpeed, speed) < 0x1E)
        {
            // The nose comes up.
            trimAlpha = type.ai.rotateAlpha;
            return 0;
        }
        break;
    case kTakeOffClimb:
        climbTo(world, kTakeOffHeight, pitch);
        if (pose.position.y > kGearUpAbove)
        {
            switches.clear(Switches::kGear, now, travel);
            ++modeStep;
            return 0;
        }
        break;
    case kTakeOffFlapsUp:
        climbTo(world, kTakeOffHeight, pitch);
        if (pose.position.y > kFlapsUpAbove)
        {
            switches.clear(kTakeOffFlaps, now, travel);
            ++modeStep;
            return 0;
        }
        break;
    case kTakeOffJoin:
    {
        if (climbTo(world, kTakeOffHeight, pitch) == 0)
        {
            break;
        }
        // At the height: the afterburner off (the original clears its switch twice), then it joins the aircraft of
        // the run before it when that one flies, else its take-off is done.
        switches.clear(Switches::kAfterburner, now, travel);
        aiFlags &= ~kAiAfterburner;
        switches.clear(Switches::kAfterburner, now, travel);
        if (joinId == 0)
        {
            return -1;
        }
        Aircraft* joined = asAircraft(world.objects.find(joinId));
        if (joined == nullptr ||
            world.game.tables.aircraftTypes[joined->typeIndex].groundHeight == joined->pose.position.y)
        {
            return -1;
        }
        Aircraft* top = joined->topLeader();
        if (tailId != 0)
        {
            // Its own followers come with it.
            top->tailId = tailId;
            tailId = 0;
        }
        else
        {
            top->tailId = id;
        }
        top->flightFlags = static_cast<uint16_t>(top->flightFlags | kFlightCanLead);
        leader = joined;
        // (Both into the wingmen's radio: with the radio, M6b.)
        setWaypoint(world, kWaypointWingmenOn);
        return 0;
    }
    default:
        break;
    }
    return 0;
}

void AiAircraft::flyFinal(World& world)
{
    const data::AircraftTypeData& type = world.game.tables.aircraftTypes[typeIndex];
    const Approach approach = world.airfields.approach(static_cast<size_t>(approachSlot), world.game.trigTables());
    Vector3i toTouchdown = sub(pose.position, approach.touchdown);
    if ((type.flags & kTypeTogether) != 0)
    {
        // Its own lane beside the runway's axis.
        const int16_t alongX = approach.along.x;
        const int16_t alongZ = approach.along.z;
        toTouchdown.x =
            sub(toTouchdown.x, int32_t{lowWord(static_cast<int16_t>(alongX >> 2) + static_cast<int16_t>(alongZ >> 5))});
        toTouchdown.z =
            sub(toTouchdown.z, int32_t{lowWord(static_cast<int16_t>(alongZ >> 2) - static_cast<int16_t>(alongX >> 5))});
    }
    toTouchdown.y = 0;
    Vector3s direction{};
    scaleTo14(toTouchdown, direction);
    normalize(direction);
    finalDistance = add(approxLength3(toTouchdown.x, toTouchdown.y, toTouchdown.z), 0x280);
    if (lowWord(dot14(direction, pose.axes.axis[0])) > 0)
    {
        // Past the touchdown.
        finalDistance = x86::neg(finalDistance);
    }

    // The bank: by the distance off the runway's line and by the drift across it.
    const int32_t lateral = mulShift14Wide(finalDistance, dot14(approach.across, direction));
    int16_t offLine = 0;
    if (static_cast<int32_t>(static_cast<uint32_t>(lateral) & 0xFFFFFFFEu) < -32000)
    {
        offLine = -16000;
    }
    else
    {
        int32_t half = sar(lateral, 1);
        if (half >= 16000)
        {
            half = 16000;
        }
        offLine = lowWord(half);
    }
    const int32_t acrossNose = dot14(pose.axes.axis[0], approach.across);
    // (The original masks bits 12 and 13 of the product away before its shift.)
    int32_t drift =
        sar(static_cast<int32_t>(static_cast<uint32_t>(mul(int32_t{lowWord(shl(speed, 4))}, acrossNose)) & 0xFFFFCFFFu),
            12);
    if (drift < -0x4B00)
    {
        drift = -0x4B00;
    }
    else if (drift >= 0x4B00)
    {
        drift = 0x4B00;
    }
    int32_t sum = add(int32_t{offLine}, drift);
    int16_t bank = 0;
    if (sum > 0x376C)
    {
        bank = -0x376C;
    }
    else
    {
        sum = x86::neg(sum);
        if (sum >= 0x376C)
        {
            sum = 0x376C;
        }
        bank = lowWord(sum);
    }
    wantedUp = {pose.axes.axis[2].x, 0, pose.axes.axis[2].z};
    normalize(wantedUp);
    wantedUp.x = lowWord(sar(mul(int32_t{wantedUp.x}, int32_t{bank}), 14));
    wantedUp.y = kUp;
    wantedUp.z = lowWord(sar(mul(int32_t{wantedUp.z}, int32_t{bank}), 14));
    normalize(wantedUp);
    rollToWantedUp(world);

    // The nose turned by the bank's up axis, the fine nose by the fine one.
    Axes& a = pose.axes;
    a.axis[0].x = lowWord(a.axis[0].x + sar(mul(int32_t{a.axis[1].x}, 0x99), 14));
    a.axis[0].z = lowWord(a.axis[0].z + sar(mul(int32_t{a.axis[1].z}, 0x99), 14));
    const Vector3i sideFine{poseFine.axes.axis[1].x, 0, poseFine.axes.axis[1].z};
    addScaledFine(poseFine.axes.axis[0], 0x4C8, sideFine);
    if (afterFm12(world))
    {
        orthonormalize(pose.axes);
    }

    // The vertical speed toward the glide path, 3/64 of the distance high.
    int32_t climb = sub(sar(mul(finalDistance, 3), 6), pose.position.y);
    if (static_cast<int32_t>(static_cast<uint32_t>(climb) & 0xFFFFFFF8u) < -0xC0)
    {
        velocity.y = lowWord(velocity.y - 0x18);
    }
    else
    {
        climb = sar(climb, 3);
        if (climb >= 0x14)
        {
            climb = 0x14;
        }
        velocity.y = lowWord(velocity.y + climb);
    }
    if (slowIn <= 0)
    {
        wantedSpeed = add(type.ai.approachSpeed, sar(finalDistance, 12));
    }
}

int32_t AiAircraft::modeLanding(World& world)
{
    const data::AircraftTypeData& type = world.game.tables.aircraftTypes[typeIndex];
    const uint32_t now = world.clock;
    const std::array<int16_t, 7>& travel = world.game.tables.switchTravel;
    const auto regionHeight = [&world](const Vector3i& at)
    { return world.ground != nullptr ? world.ground->regionHeight(at.z, at.x, RegionDetail::Quarter).height : 0; };
    if (modeStep < kLandingFinal)
    {
        aiFlags |= kAiFollowsTerrain;
    }
    trimAlpha = sar(sub(int32_t{800}, int32_t{indicatedSpeed}), 2);
    switch (modeStep)
    {
    case kLandingApproach:
        if (approachSlot < 0)
        {
            // The approach of the airfield nearest to the landing's waypoint, held to the end of its flight.
            approachSlot = world.airfields.nearest(route[waypoint].position);
        }
        wantedSpeed = kLandingSpeed;
        ++modeStep;
        [[fallthrough]];
    case kLandingTurnOut:
        if (turnTo(world, approachPoint(world).entry) != 0)
        {
            ++modeStep;
            int32_t height = add(regionHeight(pose.position), 0x12C0);
            if (height <= 0x7D00)
            {
                height = 0x7D00;
            }
            startHeight = height;
            return 0;
        }
        break;
    case kLandingClimb:
        if (climbTo(world, startHeight, 0) != 0)
        {
            ++modeStep;
            if (static_cast<int8_t>(type.flags & kTypeClass) > kBomberClass)
            {
                // The smaller ones turn back at once.
                ++modeStep;
                return 0;
            }
        }
        break;
    case kLandingFlyOut:
        if (slowIn <= 0)
        {
            const Vector3i away = sub(approachPoint(world).entry, pose.position);
            if (approxLength3(away.x, away.y, away.z) > kFlyOutDistance)
            {
                ++modeStep;
                return 0;
            }
        }
        break;
    case kLandingTurnBack:
        if (turnTo(world, approachPoint(world).entry) != 0)
        {
            ++modeStep;
            return 0;
        }
        break;
    case kLandingLineUp:
        if (slowIn <= 0)
        {
            // The nose held on the approach's first point while it is ahead and far.
            const Vector3i entry = approachPoint(world).entry;
            const Vector3i offset{sub(entry.x, pose.position.x), 0, sub(entry.z, pose.position.z)};
            scaleTo14(offset, toPoint);
            normalize(toPoint);
            const int32_t beyond = sub(approxLength3(offset.x, offset.y, offset.z), shl(speed, 5));
            const int32_t ahead = dot14(pose.axes.axis[0], toPoint);
            if (beyond < 0 || lowWord(ahead) < kOnTrack)
            {
                wantedSpeed = kFinalSpeed;
                ++modeStep;
            }
            else
            {
                pose.axes.axis[0] = toPoint;
                poseFine.axes.axis[0] = toFine(toPoint);
            }
            upright(*this);
            if (afterFm12(world))
            {
                orthonormalize(pose.axes);
                orthonormalizeFine(poseFine.axes);
                return 0;
            }
        }
        break;
    case kLandingTurnFinal:
        if (turnTo(world, approachPoint(world).threshold) != 0)
        {
            ++modeStep;
            return 0;
        }
        break;
    case kLandingFinal:
        flyFinal(world);
        if (finalDistance < kFlapsWithin)
        {
            switches.set(kTakeOffFlaps, now, travel);
            ++modeStep;
            return 0;
        }
        break;
    case kLandingFinalGear:
        flyFinal(world);
        if (finalDistance < kGearWithin)
        {
            switches.set(Switches::kGear, now, travel);
            ++modeStep;
            return 0;
        }
        break;
    case kLandingFinalAirbrake:
        flyFinal(world);
        if (finalDistance < kAirbrakeWithin)
        {
            switches.set(Switches::kAirbrake, now, travel);
            ++modeStep;
            return 0;
        }
        break;
    case kLandingClaim:
        flyFinal(world);
        if (finalDistance < kClaimWithin)
        {
            if (world.airfields.claimRunway(world, static_cast<size_t>(approachSlot), kRunwayHeld))
            {
                ++modeStep;
            }
            else
            {
                // The runway busy: the gear up and around, 300 m over the ground's region.
                switches.clear(Switches::kGear, now, travel);
                const int32_t height = regionHeight(pose.position);
                wantedSpeed = kLandingSpeed;
                modeStep = kLandingGoAround;
                startHeight = add(height, 0x2580);
            }
            aiFlags |= kAiBusy;
            return 0;
        }
        break;
    case kLandingFlare:
        trimAlpha = type.ai.rotateAlpha;
        flyFinal(world);
        if (type.groundHeight < pose.position.y)
        {
            return 0;
        }
        velocity.y = 0;
        pose.position.y = type.groundHeight;
        poseFine.position.y = shl(type.groundHeight, 3);
        ++modeStep;
        [[fallthrough]];
    case kLandingRollOut:
    {
        // On the runway: braking, the chute out, level, its wingman told.
        trimAlpha = 0;
        wantedSpeed = 0;
        accel = type.ai.brakeAcceleration;
        switches.set(Switches::kChute, now, travel);
        upright(*this);
        pose.axes.axis[0].y = 0;
        poseFine.axes.axis[0] = toFine(Vector3s{pose.axes.axis[0].x, 0, pose.axes.axis[0].z});
        if (afterFm12(world))
        {
            orthonormalize(pose.axes);
            orthonormalizeFine(poseFine.axes);
        }
        rates = {0, 0, 0};
        tellWingman(world, kMessageLeaderLanded, 0);
        ++modeStep;
        [[fallthrough]];
    }
    case kLandingChute:
        trimAlpha = 0;
        if (speed < kChuteBelowSpeed)
        {
            if ((type.flags & kTypeDragChute) != 0)
            {
                switches.clear(Switches::kChute, now, travel);
                dropDragChute(world, *this);
            }
            ++modeStep;
        }
        break;
    case kLandingStopped:
        trimAlpha = 0;
        if (speed == 0)
        {
            switches.clear(kLandingParts, now, travel);
            manoeuvreTime = kStoppedWait;
            ++modeStep;
            return 0;
        }
        break;
    case kLandingLeave:
        trimAlpha = 0;
        if (manoeuvreTime < 0)
        {
            // Its flight ends here (the original's 1, the step's "finished", where the other modes give -1).
            leaveFlight(world);
            return 1;
        }
        break;
    case kLandingGoAround:
        if (climbTo(world, startHeight, 0) != 0)
        {
            tellWingman(world, kMessageRejoin, 0);
            setWaypoint(world, kWaypointLanding);
            return 0;
        }
        break;
    default:
        break;
    }
    return 0;
}

Approach AiAircraft::approachPoint(const World& world) const
{
    return world.airfields.approach(static_cast<size_t>(approachSlot), world.game.trigTables());
}

int32_t AiAircraft::modeFormation(World& world)
{
    Aircraft* lead = leader;
    if (lead == nullptr)
    {
        // No leader any more: the route's last point.
        waypoint = static_cast<int16_t>(waypointCount - 1);
        setWaypoint(world, route[waypoint].kind);
        return 0;
    }
    if ((topLeader()->flags & kObjectPlayer) != 0 && afterFm12(world))
    {
        // A flight the player leads collides with everything.
        collision.flags =
            static_cast<uint8_t>(collision.flags | kCollideTerrain | kCollideCellObjects | kCollideObjects);
    }
    mach = lead->mach;
    const data::AircraftTypeData& type = world.game.tables.aircraftTypes[typeIndex];
    switch (phase)
    {
    case kFormationMeasure:
        measureAspect(*lead);
        ++phase;
        [[fallthrough]];
    case kFormationJoin:
        if (targetRange < 0x4B && aspectCos > 0x3DD1 && targetCos > 0x3C23)
        {
            // Within 600 m of its slot, lined up: glued.
            ++phase;
            return 0;
        }
        // Into its slot by the pursuit of its leader.
        beta = lowWord(beta - static_cast<int16_t>(beta >> 4));
        engage(world, *lead);
        pursue(world, *lead);
        return 0;
    case kFormationGlued:
    {
        const Pose& leadersPath = lead->flightPose();
        quarterTowards(pose.axes.axis[0], leadersPath.axes.axis[0]);
        quarterTowards(pose.axes.axis[1], leadersPath.axes.axis[1]);
        orthonormalize(pose.axes);
        const PoseFine& leadersFine = lead->flightPoseFine();
        quarterTowards(poseFine.axes.axis[0], leadersFine.axes.axis[0]);
        quarterTowards(poseFine.axes.axis[1], leadersFine.axes.axis[1]);
        orthonormalizeFine(poseFine.axes);
        alpha = lowWord(sar(sub(int32_t{lead->alpha}, int32_t{alpha}), 3) + alpha);
        beta = lowWord(sar(sub(int32_t{lead->beta}, int32_t{beta}), 3) + beta);
        rates = lead->rates;

        if ((world.clock & 0xF) == 0)
        {
            // Every 16 steps the leader's switches taken over.
            const uint16_t changed = static_cast<uint16_t>(switches.on ^ lead->switches.on);
            if (changed != 0)
            {
                if ((changed & Switches::kGear) != 0 && (lead->switches.on & Switches::kGear) != 0)
                {
                    // The leader's gear down: the third of the flight splits off to land on its own, the others
                    // close up.
                    if (flightPosition() == 3)
                    {
                        split(world, 0);
                        waypoint = static_cast<int16_t>(waypointCount - 2);
                        return -1;
                    }
                    flightFlags = static_cast<uint16_t>(flightFlags | kFlightClose);
                }
                // The leader's chute dropped: ours dropped too.
                if ((changed & Switches::kChute) != 0 && (switches.on & Switches::kChute) != 0)
                {
                    dropDragChute(world, *this);
                }
                switches.toggle(changed, world.clock, world.game.tables.switchTravel);
                if ((switches.on & Switches::kAfterburner) != 0)
                {
                    aiFlags |= kAiAfterburner;
                }
                else
                {
                    aiFlags &= ~kAiAfterburner;
                }
            }
        }

        // The step toward its slot, from the leader's position in 16 bits.
        Vector3s slot{lowWord(static_cast<int16_t>(lead->pose.position.x) - static_cast<int16_t>(pose.position.x)),
                      lowWord(static_cast<int16_t>(lead->pose.position.y) - static_cast<int16_t>(pose.position.y)),
                      lowWord(static_cast<int16_t>(lead->pose.position.z) - static_cast<int16_t>(pose.position.z))};
        const int32_t distance = approxLength3(slot.x, slot.y, slot.z);
        const Axes& axis = lead->pose.axes;
        if ((flightFlags & kFlightClose) != 0)
        {
            const auto close = [](int16_t own, int16_t aside, int16_t up, int16_t nose)
            {
                const int16_t offset = lowWord((aside >> 2) - (up >> 4) - (nose >> 2) - (nose >> 1) + aside);
                return lowWord(own + static_cast<int16_t>(offset >> 4));
            };
            slot = {close(slot.x, axis.axis[2].x, axis.axis[1].x, axis.axis[0].x),
                    close(slot.y, axis.axis[2].y, axis.axis[1].y, axis.axis[0].y),
                    close(slot.z, axis.axis[2].z, axis.axis[1].z, axis.axis[0].z)};
            Vector3s local = toInner(axis, slot);
            if (local.z > 0x3C0)
            {
                // Far aside: straight back toward it.
                local.z = local.x > 0x640 ? static_cast<int16_t>(local.z >> 6) : int16_t{0};
                local.x = -16;
                local.y = 0;
            }
            else
            {
                shrink(local);
            }
            slot = toOuter(axis, local);
        }
        else
        {
            const bool gearDown = (switches.on & Switches::kGear) != 0;
            const auto open = [gearDown](int16_t own, int16_t aside, int16_t up, int16_t nose)
            {
                const int16_t out = static_cast<int16_t>(gearDown ? aside >> 2 : aside >> 1);
                return lowWord(own + static_cast<int16_t>(lowWord(out - (up >> 5) - nose) >> 2));
            };
            slot = {open(slot.x, axis.axis[2].x, axis.axis[1].x, axis.axis[0].x),
                    open(slot.y, axis.axis[2].y, axis.axis[1].y, axis.axis[0].y),
                    open(slot.z, axis.axis[2].z, axis.axis[1].z, axis.axis[0].z)};
            shrink(slot);
        }

        // Below its leader near the ground: the climb toward it; on the ground it leaves the flight.
        const int32_t height = pose.position.y;
        const int32_t region =
            world.ground != nullptr
                ? world.ground->regionHeight(pose.position.z, pose.position.x, RegionDetail::Cell).height
                : 0;
        if (lead->pose.position.y > height && add(region, 0xC80) > height)
        {
            if ((flightFlags & kFlightClose) == 0)
            {
                slot.y = lowWord(sar(sub(lead->pose.position.y, pose.position.y), 2));
            }
            if (slot.y >= 10)
            {
                slot.y = 10;
            }
            if (sub(type.groundHeight, 8) > pose.position.y)
            {
                detach(world, 0);
                if ((switches.on & Switches::kGear) != 0 && pose.axes.axis[0].y > -0xB1D &&
                    world.airfields.nearestWithin(pose.position) >= 0)
                {
                    // On a runway: the landing's roll-out.
                    pose.position.y = type.groundHeight;
                    poseFine.position.y = shl(type.groundHeight, 3);
                    setWaypoint(world, kWaypointLanding);
                    modeStep = kLandingRollOut;
                    switches.set(Switches::kGear | kLandingParts, world.clock, world.game.tables.switchTravel);
                }
                else
                {
                    setWaypoint(world, kAiPointDestroyed);
                }
                velocity.y = 0;
                waypoint = waypointCount;
                aiFlags |= kAiBusy;
                return 0;
            }
        }

        // The velocity a quarter of the way to the leader's (half the difference) and the slot's step; on the
        // ground the difference whole, never down.
        Vector3s pull{static_cast<int16_t>(lowWord(lead->velocity.x - velocity.x) >> 1),
                      static_cast<int16_t>(lowWord(lead->velocity.y - velocity.y) >> 1),
                      static_cast<int16_t>(lowWord(lead->velocity.z - velocity.z) >> 1)};
        if (type.groundHeight != pose.position.y)
        {
            velocity.x = lowWord(static_cast<int16_t>(lowWord(pull.x + slot.x) >> 2) + velocity.x);
            velocity.y = lowWord(static_cast<int16_t>(lowWord(pull.y + slot.y) >> 2) + velocity.y);
            velocity.z = lowWord(static_cast<int16_t>(lowWord(pull.z + slot.z) >> 2) + velocity.z);
        }
        else
        {
            if (magnitude16(pull.x) <= 1)
            {
                pull.x = 0;
                velocity.x = lead->velocity.x;
            }
            if (magnitude16(pull.z) <= 1)
            {
                pull.z = 0;
                velocity.z = lead->velocity.z;
            }
            if (pull.y < 0)
            {
                pull.y = 0;
            }
            velocity.x = lowWord(velocity.x + pull.x);
            velocity.y = lowWord(pull.y + velocity.y);
            velocity.z = lowWord(velocity.z + pull.z);
        }
        speed = lowWord(static_cast<int32_t>(length(velocity)));

        if (minSpeed > lead->indicatedSpeed || lead->alpha > 0x555 || lead->alpha < -0x2AA)
        {
            // The leader too slow or pulling too hard: it breaks away.
            ++phase;
            slowIn = 0;
        }
        else
        {
            indicatedSpeed = lead->indicatedSpeed;
            if (distance > 0x5DC0)
            {
                phase = kFormationMeasure;
            }
        }
        flightFlags = static_cast<uint16_t>(flightFlags | kFlightGlued);
        return 0;
    }
    case kFormationBreak:
        switches.clear(0xFFFF, world.clock, world.game.tables.switchTravel);
        manoeuvreTime = 0x60;
        reaimIn = 0;
        manoeuvre = kManoeuvreTurnAway;
        flightFlags = static_cast<uint16_t>(flightFlags & ~kFlightGlued);
        ++phase;
        [[fallthrough]];
    case kFormationOrder:
    {
        if (manoeuvreTime != 0)
        {
            // Turning away from its leader first.
            engage(world, *lead);
            pursue(world, *lead);
            return 0;
        }
        const uint16_t orders = flightFlags;
        // (An attack ordered, kFlightOrderAttack: with the orders, M6b.)
        if ((orders & kFlightOrderRoute) == 0)
        {
            phase = kFormationJoin;
            return 0;
        }
        // Back on the route at its top leader's waypoint; a wingman that answers takes its place behind the leader.
        flightFlags = static_cast<uint16_t>(orders & ~(kFlightJoined | kFlightOrderRoute));
        Aircraft* follower = wingman(world);
        followTopLeader(world);
        setWaypoint(world, route[waypoint].kind);
        if (follower != nullptr && (follower->flightFlags & kFlightJoined) != 0)
        {
            follower->leader = lead;
            leader = flightTail(world);
            topLeader()->tailId = id;
        }
        return 0;
    }
    default:
        break;
    }
    return 0;
}

void AiAircraft::followTopLeader(World& world)
{
    const Aircraft* top = topLeader();
    waypoint = top->waypoint;
    if (top != &world.player && (flightFlags & kFlightFree) != 0)
    {
        ++waypoint;
    }
    if (waypoint < 1)
    {
        waypoint = 1;
    }
    else
    {
        int32_t last = waypointCount - 1;
        if (last >= waypoint)
        {
            last = waypoint;
        }
        waypoint = static_cast<int16_t>(last);
    }
}

int32_t AiAircraft::modeWingmenOff(World& world)
{
    if (phase == 1)
    {
        // The route to its waypoint first.
        if (modeRoute(world) == -1)
        {
            ++phase;
        }
        return 0;
    }
    if (phase != 2)
    {
        return 0;
    }
    if (--searchIn > 0)
    {
        return 0;
    }
    const int32_t at = waypoint;
    if (waypointCount - 1 <= at || route[at + 1].kind == kAiPointWingmenOff)
    {
        return -1;
    }
    // A top leader of a flight tells its wingmen to break off, and waits; else it flies on without the terrain.
    if ((flightFlags & kFlightCanLead) != 0 && (flightFlags & kFlightJoined) == 0 && leader == nullptr &&
        tellFlight(world, kMessageOrderBugout, 0))
    {
        searchIn = kWingmenOffWait;
        return 0;
    }
    aiFlags &= ~kAiFollowsTerrain;
    return -1;
}

int32_t AiAircraft::modeDestroyed(World& world)
{
    // The wreck's nose goes down: pushed aside while it is near vertical (the original pushes x and z alike), then
    // lowered until it points steeply down.
    Axes& a = pose.axes;
    const int32_t step = modeStep;
    if (step == 1)
    {
        if (a.axis[0].y > 0x3C23)
        {
            const int16_t push = lowWord(sar(shl(int32_t{lowWord(pitchLimit)}, 14), 14));
            a.axis[0].x = lowWord(a.axis[0].x + push);
            a.axis[0].z = lowWord(push + a.axis[0].z);
        }
        else
        {
            modeStep = step + 1;
        }
    }
    else if (step == 2)
    {
        const int32_t limit = lowWord(pitchLimit);
        a.axis[0].y = lowWord(sar(x86::neg(sub(shl(limit, 14), limit)), 14) + a.axis[0].y);
        if (a.axis[0].y < -0x3106)
        {
            modeStep = step + 1;
        }
    }
    poseFine.axes = toFine(pose.axes);
    if (afterFm12(world))
    {
        orthonormalize(pose.axes);
        orthonormalizeFine(poseFine.axes);
    }
    return 0;
}

void AiAircraft::receive(World& world, const Message& message)
{
    const data::AircraftTypeData& type = world.game.tables.aircraftTypes[typeIndex];
    switch (message.kind)
    {
    case kMessageLocked:
    case kMessageTracked:
    case kMessageDamaged:
        // A wingman in formation passes it to its top leader, in the air only. (A top leader is never joined itself: the
        // original would call itself without end.)
        if ((flightFlags & kFlightJoined) != 0)
        {
            if (Aircraft* first = topLeader(); first != this && type.groundHeight < pose.position.y)
            {
                first->receive(world, message);
            }
            return;
        }
        // The oldest files' aircraft answers by chance: the draw is made whatever it then does. (The answer, an attack
        // on the one that tracks it, or on a target found after a hit: M6b.)
        if (world.version == data::MissionVersion::FM10)
        {
            world.random.draw(skillShift + 1);
        }
        return;
    case kMessageRejoin:
    {
        // (Each answer on the wingmen's radio: with the radio, M6b.)
        const uint16_t orders = flightFlags;
        if ((orders & kFlightJoined) != 0)
        {
            return;
        }
        if ((orders & kFlightClose) != 0 || ((orders & kFlightFree) == 0 && target != 0))
        {
            return;
        }
        if (type.groundHeight < pose.position.y)
        {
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
    case kMessageDestroyed:
        // It falls: no target of the mission any more, no decoys, its last point the destroyed mode's, the flight on
        // without it. The pilot of a type that ejects leaves. (The radio's call, the target it dropped: M6b.)
        flags &= ~kDestroyedClears;
        if ((type.flags & kTypeEjects) != 0)
        {
            flightFlags = static_cast<uint16_t>(flightFlags | kFlightPilotOut);
            ejectSeat(world, *this);
        }
        decoyIn = 0;
        target = 0;
        setWaypoint(world, kAiPointDestroyed);
        leaveFlight(world);
        return;
    case kMessageCloseFormation:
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
            return;
        }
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
