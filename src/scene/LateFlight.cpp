#include "scene/LateFlight.h"

#include "core/Pose.h"

namespace reborn::scene
{

namespace
{
namespace fixed = core::fixed;

// The place seen from 700 m behind it and 150 m above, looking down to it (world units, 1/32 m; a slope of 0.2).
constexpr int32_t kBehind = 700 * 32;
constexpr int32_t kAbove = 150 * 32;
constexpr int16_t kDown = 0x4000 / 5;

// The first group among the events still to come whose first aircraft is the player's; null: none.
const sim::FlightGroup* waitingGroup(const sim::World& world)
{
    for (const sim::Event* event = world.events.first(); event != nullptr; event = sim::EventList::next(*event))
    {
        if (event->type() == sim::EventType::FlightGroup)
        {
            const auto* group = static_cast<const sim::FlightGroup*>(event);

            if (group->pilotByte(0) == sim::FlightGroup::kPilotPlayer)
            {
                return group;
            }
        }
    }

    return nullptr;
}

// The player's group among the events still to come; null: none, or it comes with no aircraft.
const sim::FlightGroup* playersGroup(const sim::World& world)
{
    for (const sim::Event* event = world.events.first(); event != nullptr; event = sim::EventList::next(*event))
    {
        if (event->type() != sim::EventType::FlightGroup)
        {
            continue;
        }

        const auto* group = static_cast<const sim::FlightGroup*>(event);

        // As FlightGroup::read has it: a Su-27, or a kind past the types' table.
        if ((group->record.type == 0 || group->record.type > 0xD) &&
            group->pilotByte(0) == sim::FlightGroup::kPilotPlayer)
        {
            return group->left > 0 ? group : nullptr;
        }
    }

    return nullptr;
}
} // namespace

bool LateFlight::start(const sim::World& world)
{
    // One that chance keeps away waits here too, without an aircraft.
    on_ = !world.playerPlaced && waitingGroup(world) != nullptr;
    placed_ = false;
    outsideTaken_ = false;

    return on_;
}

bool LateFlight::findPlace(const sim::World& world, sim::Ground& ground)
{
    const sim::FlightGroup* const waiting = waitingGroup(world);

    if (placed_ || waiting == nullptr || waiting->record.waypoints == 0)
    {
        return placed_;
    }

    const sim::FlightGroup& group = *waiting;

    const auto groundAt = [&ground](int32_t x, int32_t z)
    {
        const sim::GroundHeight h = ground.height(z, x);

        return h.fault == core::x86::DivisionFault::None ? h.height : 0;
    };

    const auto& from = group.route[0].position;

    // Towards the route's next point; north without one.
    fixed::Vector3s ahead{0x4000, 0, 0};

    if (group.record.waypoints > 1)
    {
        int64_t x = int64_t{group.route[1].position.x} - from.x;
        int64_t z = int64_t{group.route[1].position.z} - from.z;

        while (x > 0x3FFF || x < -0x3FFF || z > 0x3FFF || z < -0x3FFF)
        {
            x /= 2;
            z /= 2;
        }

        if (x != 0 || z != 0)
        {
            ahead = {static_cast<int16_t>(x), 0, static_cast<int16_t>(z)};
            fixed::normalize(ahead);
        }
    }

    fixed::Vector3i eye{from.x - ahead.x * kBehind / 0x4000, 0, from.z - ahead.z * kBehind / 0x4000};
    const int32_t atPlace = groundAt(from.x, from.z);
    const int32_t underEye = groundAt(eye.x, eye.z);
    const int32_t base = from.y > atPlace ? from.y : atPlace;

    eye.y = (base > underEye ? base : underEye) + kAbove;
    camera_ = ViewCamera{};
    camera_.pose.position = eye;
    camera_.pose.axes =
        fixed::lookAlong({ahead.x, static_cast<int16_t>(-kDown), ahead.z}, {0, -0x4000, 0}, 0xFF, {0, -0x4000, 0});
    setWholeScreen(camera_, world.game.views);
    placed_ = true;

    return true;
}

bool LateFlight::takesOutsideView(const sim::World& world, const FrameSnapshot& snapshot)
{
    if (!on_ || outsideTaken_ || snapshot.viewDrawn || (world.viewKeysAllowed & 1) == 0)
    {
        return false;
    }

    for (const sim::SimObject* object = world.objects.first(); object != nullptr; object = object->next())
    {
        if ((object->flags & sim::kObjectAlive) != 0 && (object->flags & sim::kObjectAircraft) != 0)
        {
            outsideTaken_ = true;
            return true;
        }
    }

    return false;
}

void LateFlight::showPlace(FrameSnapshot& snapshot) const
{
    snapshot.viewDrawn = true;
    snapshot.worldDrawn = true;
    snapshot.view = ViewKind::Outside;
    snapshot.camera = camera_;
    snapshot.eyeHeight = camera_.pose.position.y;
}

void LateFlight::say(std::string_view words)
{
    for (const char c : words)
    {
        if (length_ < words_.size())
        {
            words_[length_++] = c;
        }
    }
}

std::string_view LateFlight::look(const sim::World& world, bool keys)
{
    length_ = 0;

    if (!on_ || world.playerPlaced)
    {
        on_ = false;
        return {};
    }

    if (const sim::FlightGroup* group = playersGroup(world))
    {
        const uint32_t second = group->due() / 16 % (24 * 60 * 60);
        std::array<char, 8> time{'0', '0', ':', '0', '0', ':', '0', '0'};

        const auto two = [&time](size_t at, uint32_t value)
        {
            time[at] = static_cast<char>('0' + value / 10);
            time[at + 1] = static_cast<char>('0' + value % 10);
        };

        two(0, second / 3600);
        two(3, second / 60 % 60);
        two(6, second % 60);
        say("Your flight comes at ");
        say({time.data(), time.size()});
        say(keys ? ". Ctrl+A: faster, Ctrl+Q: end" : "");
    }
    else
    {
        say("Your flight does not come");
        say(keys ? ". Ctrl+Q: end" : "");
    }

    return {words_.data(), length_};
}

} // namespace reborn::scene
