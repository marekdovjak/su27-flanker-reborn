#include "sim/Aircraft.h"

#include "core/Pose.h"
#include "core/X86.h"
#include "sim/GameData.h"
#include "sim/World.h"

namespace reborn::sim
{

using namespace core;
using namespace core::fixed;

namespace
{
constexpr int32_t kOnGroundBelow = 0x140; // a place lower than this stands on the ground
constexpr uint32_t kJammerPod = 0x28;     // the weapon type of the jammer pod (Sorb)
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

void Switches::moveAll(uint16_t bits, uint32_t now, const std::array<int16_t, 7>& wholeTravel)
{
    advance(now, wholeTravel);
    moving = kParts;
    on = static_cast<uint16_t>(bits & kParts);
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

bool Aircraft::initAircraft(World& world, const Vector3i& position, uint16_t heading, size_t type,
                            FlightGroup& flightGroup, int16_t firstWaypoint, Aircraft* flightLeader)
{
    const GameData& game = world.game;
    const TrigTables trig = game.trigTables();
    const data::AircraftTypeData& aircraftType = game.tables.aircraftTypes[type];

    group = flightGroup.record;
    groupExtra = flightGroup.extra;
    typeIndex = type;
    route = flightGroup.route.data();
    leader = flightLeader;
    joinId = 0;
    flags = (static_cast<uint32_t>(game.kinds[aircraftType.kind & 0x1FF].flags) & ~uint32_t{data::kKindOwnBits}) |
            kObjectAircraft | kObjectMovingParts;
    number = flightGroup.record.number;
    waypointCount = flightGroup.record.waypoints;
    side = flightGroup.record.side;
    speed = flightGroup.route[0].speed;

    pose.axes = identityAxes();
    indicatedSpeed = static_cast<int16_t>(speed);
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
    changed = kStateAll;
    pilotOutToSend = false;
    created = this == &world.player ? 0 : world.clock;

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

        if (leader != nullptr)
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

    // A jammer pod carried jams (its level 2; sim.md "A sensor's search"). The search leaves the station it finds
    // chosen, as the original's does (the player's until a master mode chooses).
    const int32_t pod = stations.select(kJammerPod, aircraftType.stationCount, game.tables);

    stations.selectedWeapon = -1;

    if (pod >= 0)
    {
        stations.selectedStation = static_cast<int16_t>(pod);
        stations.selectedWeapon = stations.station[static_cast<size_t>(pod)].weapon;
        ecm = static_cast<uint8_t>(ecm | kEcmPod | kEcmPodChanged);
    }

    return true;
}

void Aircraft::setName(std::string_view text)
{
    name = {};

    for (size_t i = 0; i < text.size() && i < kNameLength && text[i] != '\0'; ++i)
    {
        name[i] = text[i];
    }
}

std::string_view Aircraft::nameText() const
{
    size_t length = 0;

    while (length < kNameLength && name[length] != '\0')
    {
        ++length;
    }

    return {name.data(), length};
}

Aircraft* asAircraft(SimObject* object)
{
    return object != nullptr && (object->flags & kObjectAircraft) != 0 ? static_cast<Aircraft*>(object) : nullptr;
}

Aircraft* Aircraft::topLeader()
{
    Aircraft* top = this;

    while (top->leader != nullptr)
    {
        top = top->leader;
    }

    return top;
}

Aircraft* Aircraft::flightTail(World& world)
{
    const Aircraft* top = topLeader();

    if (top->tailId == 0)
    {
        return nullptr;
    }

    return asAircraft(world.objects.find(top->tailId));
}

Aircraft* Aircraft::wingman(World& world)
{
    for (Aircraft* member = flightTail(world); member != nullptr; member = member->leader)
    {
        if (member->leader == this)
        {
            return member;
        }
    }

    return nullptr;
}

Aircraft* Aircraft::memberTargeting(World& world, uint16_t object)
{
    Aircraft* member = flightTail(world);

    while (member != nullptr && member->targetId != object)
    {
        member = member->leader;
    }

    return member;
}

bool Aircraft::chooseGuided(World& world, uint32_t family)
{
    return stations.chooseBest(family, static_cast<size_t>(world.game.tables.aircraftTypes[typeIndex].stationCount),
                               world.game.tables);
}

bool Aircraft::chooseWeapon(World& world, int32_t weapon)
{
    return stations.choose(weapon, static_cast<size_t>(world.game.tables.aircraftTypes[typeIndex].stationCount),
                           world.game.tables);
}

bool Aircraft::tellWingman(World& world, int16_t message, int16_t arg)
{
    const Aircraft* follower = wingman(world);

    if (follower == nullptr)
    {
        return false;
    }

    world.messages.send({id, follower->id, message, arg});

    return true;
}

bool Aircraft::tellFollowers(World& world, int16_t message, int16_t arg)
{
    Aircraft* follower = wingman(world);

    if (follower == nullptr)
    {
        return false;
    }

    world.messages.send({id, follower->id, message, arg});
    follower->tellFollowers(world, message, arg);

    return true;
}

bool Aircraft::tellFlight(World& world, int16_t message, int16_t arg)
{
    for (const Aircraft* member = flightTail(world); member != nullptr && member != this; member = member->leader)
    {
        if ((member->flightFlags & kFlightJoined) != 0)
        {
            world.messages.send({id, member->id, message, arg});
            return true;
        }
    }

    return false;
}

int32_t Aircraft::flightPosition() const
{
    int32_t count = 0;

    for (const Aircraft* member = this; member != nullptr; member = member->leader)
    {
        ++count;
    }

    return count;
}

void Aircraft::leaveFlight(World& world)
{
    const Aircraft* tail = flightTail(world);

    if (tail == nullptr)
    {
        return;
    }

    if (tail->id != id)
    {
        tellWingman(world, kMessageTakeTheLead, 0);
        return;
    }

    detach(world, 0);
}

void Aircraft::detach(World& world, uint16_t target)
{
    if ((flightFlags & kFlightCanLead) == 0)
    {
        return;
    }

    targetId = target;
    flightFlags = static_cast<uint16_t>(flightFlags & ~kFlightJoined);

    Aircraft* top = topLeader();
    Aircraft* next = wingman(world);
    Aircraft* tail = flightTail(world);

    // The flags of the low byte only, as the original clears them.
    const auto clearLow = [](uint16_t& value, uint16_t bits) { value = static_cast<uint16_t>(value & ~bits); };

    if (targetId == 0)
    {
        clearLow(flightFlags, kFlightCanLead);

        if (top == this)
        {
            if (next != nullptr)
            {
                next->leader = nullptr;

                if (next->id == tailId)
                {
                    next->tailId = 0;
                    clearLow(next->flightFlags, kFlightCanLead | kFlightJoined);
                }
                else
                {
                    next->tailId = tailId;
                    clearLow(next->flightFlags, kFlightJoined);
                }
            }
        }
        else
        {
            Aircraft* own = leader;

            if (tail == this)
            {
                if (top == own)
                {
                    top->tailId = 0;
                    clearLow(top->flightFlags, kFlightCanLead | kFlightJoined);
                }
                else
                {
                    top->tailId = own->id;
                }
            }
            else if (next != nullptr)
            {
                next->leader = own;
            }
        }

        leader = nullptr;
    }
    else if (next != nullptr)
    {
        top->tailId = id;
        next->leader = leader;
        leader = tail;
    }
}

void Aircraft::split(World& world, uint16_t target)
{
    if ((flightFlags & kFlightCanLead) == 0)
    {
        return;
    }

    Aircraft* top = topLeader();
    Aircraft* tail = flightTail(world);
    Aircraft* next = wingman(world);

    // The flags of the low byte only, as the original clears them.
    const auto clearLow = [](uint16_t& value, uint16_t bits) { value = static_cast<uint16_t>(value & ~bits); };

    clearLow(flightFlags, kFlightJoined);
    targetId = target;

    if (target == 0)
    {
        // (Without a leader the original reads its id from memory 0: a top leader that can lead never splits off.)
        const uint16_t behind = leader != nullptr ? leader->id : 0;

        top->tailId = behind;

        if (top->id == behind)
        {
            clearLow(top->flightFlags, kFlightCanLead);
            top->tailId = 0;
        }

        leader = nullptr;

        if (next == nullptr)
        {
            clearLow(flightFlags, kFlightCanLead);
            tailId = 0;

            return;
        }

        tailId = tail != nullptr ? tail->id : 0;

        return;
    }

    if (next != nullptr && next != tail)
    {
        leader = tail;
        top->tailId = next->id;
        tail->leader = top;
    }
}

} // namespace reborn::sim
