#include "scene/LateFlight.h"

namespace reborn::scene
{

namespace
{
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
    on_ = false;
    if (!world.playerPlaced)
    {
        for (const sim::Event* event = world.events.first(); event != nullptr; event = sim::EventList::next(*event))
        {
            // One that chance keeps away waits here too, without an aircraft.
            on_ = on_ || (event->type() == sim::EventType::FlightGroup &&
                          static_cast<const sim::FlightGroup*>(event)->pilotByte(0) == sim::FlightGroup::kPilotPlayer);
        }
    }
    return on_;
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
