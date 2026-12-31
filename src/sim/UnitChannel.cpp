// The fire channels (.claude/docs/ai.md "The targets of a fire channel").
#include "core/X86.h"
#include "sim/GroundObjects.h"
#include "sim/Sensors.h"
#include "sim/UnitFire.h"
#include "sim/World.h"

namespace reborn::sim
{

using namespace core;
using namespace core::fixed;

namespace
{
constexpr int32_t kTrackPeriod = 0x20;     // a channel tracks every so many steps
constexpr int32_t kSameDirection = 0x3FF6; // two targets this near each other are one to it, and its beam's middle
constexpr int32_t kAimTogether = 0x2000;   // the later targets that count for its aim: within 60 degrees of the first

const data::RadarTypeData& typeOf(const World& world, const UnitChannel& channel)
{
    static const data::RadarTypeData none{};
    const auto& types = world.game.groundUnits.radarTypes;

    return channel.type < types.size() ? types[channel.type] : none;
}

int16_t warningKind(const data::RadarTypeData& type)
{
    return static_cast<int16_t>(type.flags & data::kRadarWarningKindMask);
}

Vector3s directionFrom(const GroundObject& owner, const SimObject& object)
{
    Vector3s direction{};

    directionTo(direction, object.pose.position, owner.pose.position);

    return direction;
}
} // namespace

void ChannelTarget::set(World& world, SimObject* object)
{
    mount = -1;
    timer = 0;
    mountOwner = 0;
    phase = Phase::Choose;
    target.set(object);
    tracked = object != nullptr;

    if (shot.get() != nullptr)
    {
        world.messages.send({0, shot.id(), kMessageGuidanceLost, 0});
    }

    shot.set(nullptr);
    seen = 0;
}

void ChannelTarget::take(World& world, SimObject& object)
{
    set(world, &object);
}

void ChannelTarget::clear(World& world)
{
    set(world, nullptr);
}

ChannelTarget* UnitChannel::freePlace()
{
    for (int32_t i = 0; i < slots; ++i)
    {
        if (ChannelTarget& place = targets[static_cast<size_t>(i)]; !place.used())
        {
            return &place;
        }
    }

    return nullptr;
}

bool UnitChannel::aim(const GroundObject& owner, Vector3s& direction, bool between) const
{
    int32_t i = 0;

    while (i < slots && !targets[static_cast<size_t>(i)].used())
    {
        ++i;
    }

    if (i >= slots)
    {
        return false;
    }

    direction = directionFrom(owner, *targets[static_cast<size_t>(i)].target.get());

    Vector3i sum{direction.x, direction.y, direction.z};

    for (++i; i < slots; ++i)
    {
        const SimObject* other = targets[static_cast<size_t>(i)].target.get();

        if (other == nullptr)
        {
            continue;
        }

        const Vector3s toOther = directionFrom(owner, *other);

        if (dot14(direction, toOther) <= kAimTogether)
        {
            continue;
        }

        const Vector3s& added = between ? toOther : direction;
        const int32_t less = (other->flags & kObjectTarget) != 0 ? 1 : 2;

        sum = add(sum, Vector3i{added.x >> less, added.y >> less, added.z >> less});
    }

    directionTo(direction, sum, {});

    return true;
}

void UnitChannel::track(World& world, const GroundObject& owner)
{
    countdown = x86::sub(countdown, 1);

    if (countdown > 0)
    {
        return;
    }

    countdown = kTrackPeriod;

    Vector3s beam{};

    if (!aim(owner, beam, world.corrections.has(data::Correction::AntennaAim)))
    {
        return;
    }

    const data::RadarTypeData& radar = typeOf(world, *this);
    const bool emits = (radar.flags & data::kRadarEmits) != 0;
    const SimObject& player = world.player;

    if (emits && (player.flags & kObjectAlive) != 0 && player.side != owner.side)
    {
        Vector3s toPlayer{};
        const int32_t distance = directionTo(toPlayer, player.pose.position, owner.pose.position);

        if (distance < x86::sar(radar.searchRange, 1) && dot14(toPlayer, beam) > kSameDirection)
        {
            world.messages.send({owner.id, player.id, kMessageEmission, warningKind(radar)});
        }
    }

    for (int32_t i = 0; i < slots; ++i)
    {
        ChannelTarget& place = targets[static_cast<size_t>(i)];
        const SimObject* object = place.target.get();

        if (object == nullptr)
        {
            continue;
        }

        if ((object->flags & kObjectTarget) == 0)
        {
            place.tracked = false;
            continue;
        }

        Vector3s direction{};
        int32_t distance = 0;
        const bool sees = radarSees(world, radar, owner, *object, direction, distance, false, false, true);
        const bool inBeam = dot14(direction, beam) >= radar.beamCosine;

        place.seen = sees && inBeam ? radar.holdTime : x86::sub(place.seen, kTrackPeriod);

        if (place.shot.get() != nullptr && place.shot.get()->health < 0)
        {
            place.shot.set(nullptr);
        }

        if (place.seen <= 0)
        {
            place.tracked = false;
        }
        else if (emits)
        {
            world.messages.send({owner.id, object->id, kMessageLocked, warningKind(radar)});
        }
    }
}

bool UnitChannel::engage(World& world, const GroundObject& owner, SimObject& object)
{
    ChannelTarget* place = freePlace();
    Vector3s beam{};

    // (Corrected, a new contact is measured against where the antenna looks then: between its targets.)
    if (aim(owner, beam, world.corrections.has(data::Correction::AntennaAim)))
    {
        const data::RadarTypeData& radar = typeOf(world, *this);
        bool taken = false;
        Vector3s direction{};

        if (place == nullptr)
        {
            direction = directionFrom(owner, object);
        }
        else
        {
            int32_t distance = 0;
            const bool sees = radarSees(world, radar, owner, object, direction, distance, true, false, false);

            taken = sees && radar.beamCosine < dot14(direction, beam);
        }

        // One it has already in the same direction: the two would be one to it, and the new one hears the radar.
        for (int32_t i = 0; i < slots; ++i)
        {
            const SimObject* other = targets[static_cast<size_t>(i)].target.get();

            if (other != nullptr && dot14(directionFrom(owner, *other), direction) > kSameDirection)
            {
                taken = false;
                world.messages.send({owner.id, object.id, kMessageEmission, warningKind(radar)});
            }
        }

        if (!taken)
        {
            return false;
        }
    }

    // (Without a place and a target, a channel of none: the original writes before its first; nothing here.)
    if (place == nullptr)
    {
        return false;
    }

    place->take(world, object);

    return true;
}

} // namespace reborn::sim
