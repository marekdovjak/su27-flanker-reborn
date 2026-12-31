#include "sim/Sensors.h"

#include "core/FixedMath.h"
#include "core/X86.h"
#include "sim/World.h"

namespace reborn::sim
{

namespace x86 = core::x86;
using core::fixed::Vector3i;
using core::fixed::Vector3s;

namespace
{
constexpr uint16_t kRadarWarningKind = 0xF;    // a radar type's flags: the kind its radar warning shows
constexpr uint16_t kRadarEmits = 0x10;         // a radar: its reach by radarReach, it sends the radar warning
constexpr uint16_t kRadarSight = 0x20;         // a sight: its reach by the target's jamming
constexpr uint16_t kRadarEarlyWarning = 0x400; // its contacts go to its side's table

constexpr int32_t kSightReachPerJamming = 0x5DC00; // a sight's reach per level of the target's jamming
constexpr int32_t kSightReach = 0x3E800;           // and without jamming
constexpr int32_t kLowTarget = 32000;              // below it the reach is at most (height + 0x9C4) * 0x80
constexpr int32_t kLowReachBase = 0x9C4;
constexpr int32_t kNearLowest = 0x10000; // nearer, the lowest height is scaled down by the distance

constexpr uint32_t kSeenFlags = 0x8 | 0x2; // a target the radars see (the kind's flags)
constexpr int32_t kSameApart = 0x3200;     // a contact this near the last one taken, in its direction, is the same
constexpr int32_t kSameDirection = 0x3FFC;
constexpr int32_t kMostPressing = 0x7FFF;

const data::ObjectKind& kindOf(const World& world, uint32_t kind)
{
    static const data::ObjectKind none{};

    return kind < world.game.kinds.size() ? world.game.kinds[kind] : none;
}
} // namespace

int32_t directionTo(Vector3s& direction, const Vector3i& to, const Vector3i& from)
{
    const Vector3i delta = core::fixed::sub(to, from);
    const int32_t bits = core::fixed::bitLength(delta);
    int32_t shift = 0;

    if (bits < 15)
    {
        direction = {static_cast<int16_t>(delta.x), static_cast<int16_t>(delta.y), static_cast<int16_t>(delta.z)};
    }
    else
    {
        shift = bits - 14;
        direction = {static_cast<int16_t>(x86::sar(delta.x, shift)), static_cast<int16_t>(x86::sar(delta.y, shift)),
                     static_cast<int16_t>(x86::sar(delta.z, shift))};
    }

    const int16_t length = static_cast<int16_t>(core::fixed::normalize(direction));

    return x86::shl(int32_t{length}, shift);
}

int32_t radarReach(const World& world, const SimObject& target, int32_t range, const Vector3s& direction,
                   bool ignoreJamming)
{
    // The size by the kind's half length >> 5: 10 up to 10, 20 below 25, 25 below 35, else 45.
    const int16_t halfLength = static_cast<int16_t>(x86::sar(int32_t{kindOf(world, target.kind).halfLength}, 5));
    int16_t size = 0x2D;

    if (halfLength <= 10)
    {
        size = 10;
    }
    else if (halfLength < 0x19)
    {
        size = 0x14;
    }
    else if (halfLength < 0x23)
    {
        size = 0x19;
    }

    // The aspect: least nose-on and tail-on, 1 broadside, the near side's a little more; in 16 bits as the original
    // (its |-0x8000| is 0x8000, whose halving in 16 bits is -0x4000).
    const int16_t aspect =
        static_cast<int16_t>(-int32_t{static_cast<int16_t>(core::fixed::dot14(target.pose.axes.axis[0], direction))});
    const int32_t magnitude = aspect < 0 ? -int32_t{aspect} : int32_t{aspect};
    const int16_t half = static_cast<int16_t>(static_cast<int16_t>(magnitude) >> 1);
    const int32_t factor =
        x86::sar(x86::mul(0x4000 - int32_t{half}, int32_t{static_cast<int16_t>(aspect >> 4)} + 0x4000), 14);
    const int32_t reach = x86::sar(x86::mul(int32_t{static_cast<int16_t>(factor)}, int32_t{size}), 13);
    int16_t level = static_cast<int16_t>(reach & 0xFFFE);
    const int16_t jamming = ignoreJamming ? int16_t{0} : static_cast<int16_t>((target.ecm & kEcmLevel) * 2);

    level = static_cast<int16_t>(level - jamming);

    if (level > 0x2D)
    {
        level = 0x2D;
    }

    return x86::idiv<int32_t>(int64_t{x86::mul(int32_t{level}, range)}, int32_t{0x2D}).quotient;
}

bool lineOfSight(World& world, const Vector3i& from, const Vector3i& to)
{
    return world.ground == nullptr || world.ground->lineOfSight(from.x, from.y, from.z, to.x, to.y, to.z);
}

bool radarSees(World& world, const data::RadarTypeData& type, const SimObject& owner, const SimObject& target,
               Vector3s& direction, int32_t& distance, bool checkElevation, bool search, bool ignoreJamming)
{
    distance = directionTo(direction, target.pose.position, owner.pose.position);

    const int32_t height = target.pose.position.y;
    const int32_t range = search ? type.searchRange : type.trackRange;
    const int32_t nearest = search ? type.searchMinimum : type.trackMinimum;

    // (A type of neither kind reads what the original's stack held: no type of SCE 1.5 is one.)
    int32_t reach = 0;

    if ((type.flags & kRadarEmits) != 0)
    {
        reach = radarReach(world, target, range, direction, ignoreJamming);
    }
    else if ((type.flags & kRadarSight) != 0)
    {
        reach = x86::mul(int32_t{static_cast<uint8_t>(target.ecm & kEcmLevel)}, kSightReachPerJamming);

        if (reach == 0)
        {
            reach = kSightReach;
        }
    }

    if (height < kLowTarget)
    {
        const int32_t low = x86::mul(x86::add(height, kLowReachBase), 0x80);

        if (low < reach)
        {
            reach = low;
        }
    }

    if (distance > reach || distance < nearest || type.slowest > target.speed)
    {
        return false;
    }

    if (search && type.fastest < target.speed)
    {
        return false;
    }

    int32_t lowest = type.lowest;

    if (distance < kNearLowest)
    {
        lowest = x86::sar(x86::mul(lowest, x86::sar(distance, 8)), 8);
    }

    if (target.pose.position.y < lowest || !lineOfSight(world, owner.pose.position, target.pose.position))
    {
        return false;
    }

    if (checkElevation && (direction.y > type.elevationSine || type.highest < height))
    {
        return false;
    }

    return true;
}

bool sensorScan(World& world, UnitSensor& sensor, GroundObject& owner, SensorContacts& contacts)
{
    const int32_t left = sensor.countdown;

    sensor.countdown = x86::sub(left, 1);

    if (left > 0)
    {
        return false;
    }

    contacts.count = 0;

    if (sensor.type >= world.game.groundUnits.radarTypes.size())
    {
        // (No radar type: the original reads through a null one. No unit of SCE 1.5 has a sensor without a type.)
        sensor.countdown = 0;

        return true;
    }

    const data::RadarTypeData& type = world.game.groundUnits.radarTypes[sensor.type];
    const bool earlyWarning = (type.flags & kRadarEarlyWarning) != 0;
    SideContacts* table = world.contacts.peek(owner.side);
    std::array<int32_t, SensorContacts::kMost> rank{};
    int32_t lastDistance = 0;
    Vector3s last{0, 0, 0};

    // Every moving object of the list as the search begins: of another side (any side for an early-warning radar),
    // one the radars see, within what the type sees.
    for (SimObject* target = world.objects.first(); target != nullptr; target = target->next())
    {
        if ((target->flags & kObjectMoving) != kObjectMoving)
        {
            continue;
        }

        if (owner.side == target->side && !earlyWarning)
        {
            continue;
        }

        if ((target->flags & kSeenFlags) != kSeenFlags)
        {
            continue;
        }

        Vector3s direction{};
        int32_t distance = 0;

        if (!radarSees(world, type, owner, *target, direction, distance, true, true, false))
        {
            continue;
        }

        // The radar warning: an enemy within half the search range is painted.
        if ((type.flags & kRadarEmits) != 0 && x86::sar(type.searchRange, 1) > distance && owner.side != target->side)
        {
            world.messages.send(
                {owner.id, target->id, kMessageSearched, static_cast<int16_t>(type.flags & kRadarWarningKind)});
        }

        // One near the last one taken and in its direction is the same (a formation).
        const int32_t apart = x86::sub(distance, lastDistance);

        if (apart > -kSameApart && apart < kSameApart && core::fixed::dot14(last, direction) > kSameDirection)
        {
            continue;
        }

        lastDistance = distance;
        last = direction;

        if (earlyWarning)
        {
            uint16_t marks = 0;

            if (distance < SideContacts::kNearAircraft && (target->flags & kObjectAircraft) != 0)
            {
                marks = owner.side == target->side ? uint16_t{kContactOwnSide} : uint16_t{kContactOtherSide};
            }

            if (table != nullptr)
            {
                table->report(world, *target, static_cast<uint16_t>(marks | kContactHeading));
            }

            continue;
        }

        // A contact within the track's reach, ranked by its distance and how fast it closes.
        if (radarReach(world, *target, type.trackRange, direction, false) > distance)
        {
            const int32_t closing = static_cast<int16_t>(core::fixed::dot14(target->velocity, direction));
            const int32_t near = static_cast<int16_t>(x86::sar(distance, 8));
            const size_t n = static_cast<size_t>(contacts.count);

            contacts.contact[n] = {target, near, x86::sar(target->pose.position.y, 8)};
            rank[n] = x86::add(x86::idiv<int32_t>(int64_t{x86::mul(closing, near)}, int32_t{2048}).quotient, near);
            ++contacts.count;
        }

        if (contacts.count >= static_cast<int32_t>(SensorContacts::kMost))
        {
            break;
        }
    }

    // The most pressing (the lowest rank below 0x7FFF) first.
    size_t best = 0;
    int32_t lowest = kMostPressing;

    for (size_t i = 0; i < static_cast<size_t>(contacts.count); ++i)
    {
        if (rank[i] < lowest)
        {
            lowest = rank[i];
            best = i;
        }
    }

    if (best != 0)
    {
        const SensorContact first = contacts.contact[0];

        contacts.contact[0] = contacts.contact[best];
        contacts.contact[best] = first;
    }

    sensor.countdown = type.searchPeriod;

    return true;
}

} // namespace reborn::sim
