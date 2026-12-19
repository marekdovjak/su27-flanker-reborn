#include "sim/PlayerAircraft.h"

#include "core/X86.h"
#include "sim/GameData.h"
#include "sim/World.h"

namespace reborn::sim
{

using namespace core;
using namespace core::fixed;

namespace
{
constexpr int32_t kOnGroundBelow = 0x140;   // a place lower than this stands on the ground
constexpr int32_t kSmallAlpha = 0xE3;       // below it the nose is pushed, not turned
constexpr int32_t kAlphaPushDivisor = 0xA2F;
} // namespace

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

bool PlayerAircraft::place(World& world, const Vector3i& position, uint16_t heading, size_t type,
                           const FlightGroup& flightGroup, int16_t firstWaypoint, bool leader)
{
    const GameData& game = world.game;
    const TrigTables trig = game.trigTables();
    const data::AircraftTypeData& aircraftType = game.tables.aircraftTypes[type];

    // PlayerAircraft_init's own part before the aircraft's: no failures, no cockpit flags; the group's extra values.
    failures = 0;
    cockpit = 0;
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
    turnHeading(trig, pose.axes, static_cast<int16_t>(heading));
    const int32_t along = static_cast<int16_t>(speed);
    velocity = {static_cast<int16_t>(x86::sar(x86::mul(int32_t{pose.axes.axis[0].x}, along), 14)),
                static_cast<int16_t>(x86::sar(x86::mul(int32_t{pose.axes.axis[0].y}, along), 14)),
                static_cast<int16_t>(x86::sar(x86::mul(int32_t{pose.axes.axis[0].z}, along), 14))};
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
    // (The jammer pod's ECM: with the weapons.)

    // PlayerAircraft_init's part after it.
    if (world.version > data::MissionVersion::FM12)
    {
        flags |= kObjectPlayer;
    }
    fmPose = pose;
    path = transpose(fmPose.axes);
    fmPoseFine.axes = toFine(fmPose.axes);
    pathFine = transpose(fmPoseFine.axes);
    speedFine = x86::shl(speed, 14);
    // (The altitude, the atmosphere, the engines and the fuel: the flight model's, M3 step 7.)
    if ((switches.on & Switches::kGear) != 0)
    {
        regime = kRegimeGround;
    }
    else
    {
        regime = kRegimeFlight;
        // (The engines at military power and alpha = 0x2EA7C / qScaled need the atmosphere: M3 step 7.)
    }
    updatePose(game);
    oldPosition = {x86::shl(fmPose.position.x, 2), x86::shl(fmPose.position.y, 2), x86::shl(fmPose.position.z, 2)};
    fmPosition = {x86::shl(oldPosition.x, 3), x86::shl(oldPosition.y, 3), x86::shl(oldPosition.z, 3)};
    // The stations of the record's extra count (the original's loop, not the stations' own count).
    storesDrag = stations.storesDrag(flightGroup.record.extraCount, game.tables);
    world.playerPlaced = true;
    cockpit = 0x800;
    if (world.bareKindFlag && storesDrag == 0)
    {
        kind = 0xFF;
    }
    return true;
}

void PlayerAircraft::updatePose(const GameData& game)
{
    const TrigTables trig = game.trigTables();
    if (regime != kRegimeFalling)
    {
        pose.axes = fmPose.axes;
        turnHeading(trig, pose.axes, beta);
        const int16_t a = alpha;
        const int16_t magnitudeOfA = a < 0 ? x86::neg(a) : a;
        if (magnitudeOfA < kSmallAlpha)
        {
            // |a| < 0xE3: a << 14 fits and the division cannot fault.
            const int32_t pushBy = static_cast<int16_t>(x86::shl(int32_t{a}, 14) / kAlphaPushDivisor);
            Vector3s& nose = pose.axes.axis[0];
            const Vector3s& up = pose.axes.axis[1];
            nose.x = x86::add(nose.x, static_cast<int16_t>(x86::sar(x86::mul(int32_t{up.x}, pushBy), 14)));
            nose.y = x86::add(nose.y, static_cast<int16_t>(x86::sar(x86::mul(int32_t{up.y}, pushBy), 14)));
            nose.z = x86::add(nose.z, static_cast<int16_t>(x86::sar(x86::mul(int32_t{up.z}, pushBy), 14)));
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
        fmPoseFine.position.y = x86::shl(gear.contactHeight, 3);
        const Vector3s contact = toOuter(pose.axes, gear.point);
        pose.position = {x86::sub(fmPose.position.x, int32_t{contact.x}),
                         x86::sub(gear.poseHeight, int32_t{contact.y}),
                         x86::sub(fmPose.position.z, int32_t{contact.z})};
    }
    else
    {
        pose.position = fmPose.position;
    }
    poseFine.axes = toFine(pose.axes);
    poseFine.position = positionToFine(pose.position);
}

} // namespace reborn::sim
