#include "sim/Events.h"

#include "core/X86.h"
#include "sim/World.h"

namespace reborn::sim
{

using namespace core;

void EventList::schedule(Event& event, uint32_t delay, uint32_t clock)
{
    event.due_ = x86::add(clock, delay);
    Event** link = &first_;
    while (*link != nullptr && x86::sub((*link)->due_, clock) < delay)
    {
        link = &(*link)->next_;
    }
    event.next_ = *link;
    *link = &event;
}

void EventList::runDue(World& world)
{
    while (first_ != nullptr && first_->due_ <= world.clock)
    {
        Event& event = *first_;
        first_ = event.next_;
        event.next_ = nullptr;
        const uint32_t delay = event.run(world);
        if (delay != 0)
        {
            schedule(event, delay, world.clock);
        }
    }
}

bool EventList::missionPending() const
{
    for (const Event* event = first_; event != nullptr; event = event->next_)
    {
        const EventType type = event->type();
        if (type == EventType::FlightGroup || type == EventType::AircraftDestruction ||
            type == EventType::Destruction)
        {
            return true;
        }
    }
    return false;
}

} // namespace reborn::sim
