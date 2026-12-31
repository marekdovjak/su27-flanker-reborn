#include "sim/FlightGroup.h"

#include "core/X86.h"
#include "sim/AiAircraft.h"
#include "sim/World.h"

namespace reborn::sim
{

using namespace core;
using namespace core::fixed;

namespace
{
constexpr uint8_t kRecordByChance = 0x40;
constexpr int32_t kNearestContact = 3840000; // a GAI group's enemy among its side's contacts
constexpr int32_t kNearestEnemy = 576000;    // else any enemy aircraft this near its point
constexpr int32_t kTypesInTable = 14;
constexpr uint32_t kKindAboveTypes = 0x141;  // a type past the table: a Su-27 with kind type + this
constexpr uint32_t kBareKind = 0xFF;         // the player's kind with the head's "bare kind" flag
constexpr uint32_t kBareKindWingman = 0x14A; // a wingman of such a leader

// The original's normalizeTo: the vector brought to 14 bits as short (shifted right when it needs more than 14),
// then normalised.
Vector3s normalizeTo(const Vector3i& v)
{
    const int32_t bits = bitLength(v);
    Vector3s out{};

    if (bits < 15)
    {
        out = {static_cast<int16_t>(v.x), static_cast<int16_t>(v.y), static_cast<int16_t>(v.z)};
    }
    else
    {
        const int32_t shift = bits - 14;

        out = {static_cast<int16_t>(x86::sar(v.x, shift)), static_cast<int16_t>(x86::sar(v.y, shift)),
               static_cast<int16_t>(x86::sar(v.z, shift))};
    }

    normalize(out);

    return out;
}
} // namespace

bool FlightGroup::hasTaskGai() const
{
    return ((1u << (record.task & 0x1F)) & (1u << kTaskGai)) != 0;
}

void FlightGroup::read(World& world, const data::MissionFlightGroup& group)
{
    record = group.group;
    extra = group.extra;

    // A player who joined a network game makes the own group alone: the host makes the others.
    if (world.network != nullptr && !world.network->isHost() && record.pilots[0] != kPilotPlayer)
    {
        recordFreed = true;
        return;
    }

    for (size_t i = 0; i < record.waypoints && i < route.size(); ++i)
    {
        const data::WaypointRecord w = group.waypoint(i);

        route[i] = {{w.x, w.y, w.z}, w.speed, w.kind, w.count};
    }

    waypoint = world.version < data::MissionVersion::FM15 ? int16_t{1} : static_cast<int16_t>(group.startWaypoint);

    // The side's contacts made (a joined player's: refreshed from what the host tells).
    const bool joined = world.networkOn() && !world.network->isHost();

    world.contacts.forSide(world, joined ? static_cast<uint8_t>(record.side | SideContacts::kRefreshed) : record.side);

    left = record.countMinus1 + 1;

    if (hasTaskGai() && left >= 2)
    {
        left = 2;
    }

    // By chance: one in eight never comes, the start up to 0xF00 steps later, the skills drawn up to their own.
    if ((record.flags & kRecordByChance) != 0)
    {
        if (static_cast<int16_t>(world.random.draw(8)) == 0)
        {
            left = 0;
        }

        record.startTime =
            x86::add(record.startTime, static_cast<int32_t>(static_cast<uint16_t>(world.random.draw(0xF00))));

        for (int32_t i = 0; i < left; ++i)
        {
            const size_t p = static_cast<size_t>(i);

            record.pilots[p] = static_cast<uint8_t>(
                world.random.draw(static_cast<int32_t>(static_cast<uint16_t>(record.pilots[p] + 1))));
        }
    }

    // The skills between the head's limits; the first pilot byte kept as it was (4: the player).
    const uint8_t firstPilot = record.pilots[0];

    for (int32_t i = 0; i < left; ++i)
    {
        uint8_t& pilot = record.pilots[static_cast<size_t>(i)];

        if (pilot < world.head.minSkill)
        {
            pilot = world.head.minSkill;
        }
        else if (pilot >= world.head.maxSkill)
        {
            pilot = world.head.maxSkill;
        }
    }

    if (!hasTaskGai() || record.waypoints != 1)
    {
        route[0].count = static_cast<uint16_t>(left);
        world.aircraftToCome += left;
    }
    else
    {
        // A GAI group of one point: its own route up to 64,000 and back to land (not counted in aircraftToCome).
        route[0].count = static_cast<uint16_t>(left);
        route[0].kind = kWaypointTakeOff;
        route[0].speed = 0;
        route[1].speed = 1000;
        route[1].position = {0, 64000, 0};
        route[1].kind = kWaypointTurn;
        route[1].count = 1;

        if (world.version == data::MissionVersion::FM10)
        {
            route[2].position = {0, 64000, 0};
            route[2].kind = kWaypointLanding;
            route[2].count = 1;
            route[2].speed = 0;
            record.waypoints = 3;
        }
        else
        {
            route[2].speed = 600;
            route[2].position = {0, 64000, 0};
            route[2].kind = kWaypointTurn;
            route[2].count = 1;
            route[3].position = {0, 64000, 0};
            route[3].kind = kWaypointLanding;
            route[3].speed = 0;
            route[3].count = 1;
            record.waypoints = 4;
        }
    }

    // The first Su-27 group with the other player's pilot byte is that player's: its computer makes it.
    if (world.network != nullptr && record.type == 0 && !world.otherPlayerFound && firstPilot == kPilotOtherPlayer)
    {
        record.pilots[0] = firstPilot;
        world.otherPlayerFound = true;
    }

    // The player's group (a Su-27, or a kind past the types' table): its side is the player's.
    if ((record.type == 0 || record.type > 0xD) && firstPilot == kPilotPlayer && !world.playerPlaced)
    {
        world.playerSide = record.side;
        world.head.playerSide = record.side;
        record.pilots[0] = firstPilot;

        if (record.startTime < 1)
        {
            run(world);
        }
    }

    if (world.version <= data::MissionVersion::FM12)
    {
        world.events.schedule(*this, record.startTime != 0 ? static_cast<uint32_t>(record.startTime) : 1u, world.clock);
    }
    else
    {
        world.events.schedule(*this, static_cast<uint32_t>(record.startTime), world.clock);
    }
}

uint32_t FlightGroup::run(World& world)
{
    if (recordFreed)
    {
        return 0;
    }

    if (left == 0 || (record.waypoints <= 1 && !hasTaskGai()) ||
        (world.network != nullptr && record.pilots[0] == kPilotOtherPlayer))
    {
        recordFreed = true;
        return 0;
    }

    Vector3i position = route[0].position;
    size_t typeIndex = record.type;
    uint32_t kindOverride = 0;

    if (record.type >= kTypesInTable)
    {
        typeIndex = 0;
        kindOverride = record.type + kKindAboveTypes;
    }

    const data::AircraftTypeData& type = world.game.tables.aircraftTypes[typeIndex];
    const bool together = (type.flags & data::kAircraftTypeFlightTogether) != 0;
    int32_t count = together ? left : 1;
    Vector3s step{};
    uint16_t heading = 0;
    uint16_t targetId = 0;
    Vector3i targetPosition{};

    if (route[0].kind != kWaypointTakeOff)
    {
        // In the air: the first point becomes "wingmen on", the aircraft head for the point `waypoint`.
        route[0].kind = kWaypointWingmenOn;

        if (waypoint < 1 || waypoint >= record.waypoints)
        {
            waypoint = 1;
        }

        const Waypoint& towardsPoint = route[static_cast<size_t>(waypoint)];
        const Vector3i towards{x86::sub(route[0].position.x, towardsPoint.position.x), 0,
                               x86::sub(route[0].position.z, towardsPoint.position.z)};

        step = normalizeTo(towards);
        heading = static_cast<uint16_t>(arctangent(world.game.trigTables(), step.z, x86::neg(step.x)) & 0x3FFF);

        // Each next aircraft a quarter of the unit behind and an eighth beside.
        const int32_t x = step.x;

        step.x = static_cast<int16_t>(x86::sar(x86::add(x86::sar(int32_t{step.z}, 1), x), 2));
        step.z = static_cast<int16_t>(x86::sar(x86::sub(int32_t{step.z}, x86::sar(x, 1)), 2));
    }
    else
    {
        if (hasTaskGai())
        {
            // The nearest enemy aircraft among the side's contacts (by its reported place), else the first enemy
            // aircraft near the point.
            if (const SideContacts* table = world.contacts.peek(record.side))
            {
                int32_t nearest = kNearestContact;
                int32_t entriesLeft = table->count;

                for (size_t i = 0; i < SideContacts::kEntries && entriesLeft != 0; ++i)
                {
                    const SideContact& entry = table->entries[i];

                    if (entry.id == 0)
                    {
                        continue;
                    }

                    --entriesLeft;

                    const SimObject* object = world.objects.find(entry.id);

                    if (object == nullptr || record.side == object->side || (object->flags & kObjectAircraft) == 0)
                    {
                        continue;
                    }

                    const int32_t distance = approxLength3(x86::sub(entry.position.x, route[0].position.x),
                                                           x86::sub(entry.position.y, route[0].position.y),
                                                           x86::sub(entry.position.z, route[0].position.z));

                    if (distance < nearest)
                    {
                        targetId = entry.id;
                        nearest = distance;
                        targetPosition = entry.position;
                    }
                }
            }

            for (const SimObject* object = world.objects.first(); object != nullptr && targetId == 0;
                 object = object->next())
            {
                if ((object->flags & kObjectAircraft) == 0 || record.side == object->side)
                {
                    continue;
                }

                if (approxLength3(x86::sub(object->pose.position.x, route[0].position.x),
                                  x86::sub(object->pose.position.y, route[0].position.y),
                                  x86::sub(object->pose.position.z, route[0].position.z)) < kNearestEnemy)
                {
                    targetId = object->id;
                    targetPosition = object->pose.position;
                }
            }

            if (targetId == 0)
            {
                return kNoEnemyAgain;
            }
        }

        if (count > 2)
        {
            count = 2;
        }

        int16_t runwayHeading = 0;

        if (!world.airfields.place(world, position, runwayHeading, count, step))
        {
            return kRunwayBusyAgain;
        }

        heading = static_cast<uint16_t>(runwayHeading);

        if (world.networkOn() && !world.network->isHost() && (record.number & 0xF0) == kJoinedNumber)
        {
            // The host may stand on this runway: its aircraft come only after this one is made.
            Airfields::moveBeside(position, runwayHeading, record.number & 0xF, world.game.trigTables());
        }

        if (targetId != 0)
        {
            // The route: from the runway to the enemy (at least 64,000 high), up to 96,000 over the runway, land.
            route[0].position = position;

            Waypoint* last = nullptr;

            if (world.version == data::MissionVersion::FM10)
            {
                route[1].position = targetPosition;
                last = &route[2];
            }
            else
            {
                route[1].position = {targetPosition.x, targetPosition.y > 64000 ? targetPosition.y : 64000,
                                     targetPosition.z};
                route[2].position = {position.x, 96000, position.z};
                last = &route[3];
            }

            last->position = position;
        }
    }

    // The aircraft the first one follows: the last one made by the run before, if it still flies and can lead.
    Aircraft* leader = nullptr;

    if (leaderId != 0)
    {
        leader = asAircraft(world.objects.find(leaderId));

        if (leader != nullptr && (leader->health < 1 || (leader->flightFlags & kFlightCanLead) == 0))
        {
            leader = nullptr;
        }
    }

    Aircraft* made = nullptr;

    for (int32_t inRun = 0;; ++inRun)
    {
        // A running number, apart for each player of a network game.
        record.number = world.networkOn()
                            ? static_cast<uint8_t>((world.groupNumber + world.network->ownPlayer() * 3) & 0xF)
                            : world.groupNumber;
        world.groupNumber = static_cast<uint8_t>((world.groupNumber + 1) & 0xF);

        if (pilotByte(index) == kPilotPlayer)
        {
            // The player: the systems' strengths by the head's damage level (0..3), the health too.
            const uint8_t shift = world.head.damageLevel >= 3 ? uint8_t{3} : world.head.damageLevel;

            for (size_t i = 0; i < World::kSystems; ++i)
            {
                world.systemStrengths[i] = static_cast<int16_t>((i < 13 ? 10 : 30) << shift);
            }

            world.player.health = 0x50 << shift;

            if (!world.player.place(world, position, heading, typeIndex, *this, waypoint, leader))
            {
                world.fatal = true;
                return 0;
            }

            ++index;
            made = &world.player;
        }
        else
        {
            // An AI aircraft: the first of a run joins the leader of the run before after its take-off (joinId), the
            // next ones follow the one before.
            AiAircraft* aircraft = world.newAiAircraft();

            if (aircraft == nullptr)
            {
                // More than this code keeps: counted, not made.
                ++index;
                ++world.aiAircraftNotMade;
                made = nullptr;
            }
            else
            {
                if (!aircraft->make(world, position, heading, typeIndex, *this, waypoint,
                                    inRun == 0 ? nullptr : leader))
                {
                    world.fatal = true;
                    return 0;
                }

                if (inRun == 0)
                {
                    aircraft->joinId = leader != nullptr ? leader->id : uint16_t{0};
                }
                else if (leader != nullptr && leader->kind == kBareKind)
                {
                    aircraft->kind = kBareKindWingman;
                }

                const uint8_t pilot = pilotByte(index);

                ++index;
                aircraft->skillShift = 3 - (pilot & 3);

                // Its own copy of the record: its pilot first, then the ones after it.
                for (int32_t i = 0; i < 3; ++i)
                {
                    aircraft->group.pilots[static_cast<size_t>(i)] = pilotByte(index - 1 + i);
                }

                radioJoin(world, *aircraft);
                made = aircraft;
            }
        }

        if (made != nullptr)
        {
            if (kindOverride != 0)
            {
                made->kind = kindOverride;
            }

            world.objects.add(*made);
        }

        --count;
        --left;
        --world.aircraftToCome;

        if (count < 1)
        {
            break;
        }

        if (together)
        {
            leader = made;
        }

        position = {x86::add(position.x, int32_t{step.x}), x86::add(position.y, int32_t{step.y}),
                    x86::add(position.z, int32_t{step.z})};
    }

    // The last one made closes the flight: its top leader's tail, the top leader can lead, and the next run follows it.
    if (leader != nullptr && made != nullptr)
    {
        Aircraft* top = made->topLeader();

        top->tailId = made->id;
        top->flightFlags = static_cast<uint16_t>(top->flightFlags | kFlightCanLead);
        radioJoin(world, *made);
        leaderId = made->id;
    }

    return left != 0 ? kNextAircraft : 0;
}

uint8_t FlightGroup::pilotByte(int32_t i) const
{
    // (Past the eight pilot bytes the original reads the start time's: no group has that many aircraft.)
    return i >= 0 && i < static_cast<int32_t>(record.pilots.size()) ? record.pilots[static_cast<size_t>(i)]
                                                                    : uint8_t{0};
}

void FailureEvent::read(World& world, const data::FailureRecord& failure)
{
    failures = failure.failures;

    uint32_t start = failure.time;

    if (start == 0)
    {
        const int32_t range = static_cast<int32_t>(static_cast<uint16_t>(x86::add(failure.upTo >> 8, 1u)));

        start = (static_cast<uint32_t>(world.random.draw(range)) & 0xFFFF) << 8;
    }

    delay = start;
    world.events.schedule(*this, delay, world.clock);
}

uint32_t FailureEvent::run(World& world)
{
    if (delay <= kLongWait)
    {
        world.player.fail(world, failures);
        return 0;
    }

    delay -= kLongWait;

    return kLongWait;
}

} // namespace reborn::sim
