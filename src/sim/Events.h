// The mission's events by their time: a list sorted by when each is due (.claude/docs/sim.md "The events"). The
// events are the caller's: the list only links them.
#pragma once

#include "core/Types.h"

namespace reborn::sim
{

class World;

// The mission record an event comes from (the original's record types).
enum class EventType : int16_t
{
    FlightGroup = 0x1,
    Failure = 0x8,
    TargetMark = 0xC,
    SideContacts = 0x17,
    TargetClaim = 0x18,
    MountReload = 0x19,
    AircraftDestruction = 0x1B,
    Destruction = 0x1C,
};

class Event
{
public:
    Event() = default;
    Event(const Event&) = delete;
    Event& operator=(const Event&) = delete;

    // Run when due, taken off the list: the steps until it runs again, or 0 when it is done.
    virtual uint32_t run(World& world) = 0;
    virtual EventType type() const = 0;

    // The clock it is due at.
    uint32_t due() const
    {
        return due_;
    }

protected:
    // Never destroyed through an Event (the world owns its events by their own types).
    ~Event() = default;

private:
    friend class EventList;
    uint32_t due_ = 0;
    Event* next_ = nullptr;
};

class EventList
{
public:
    void clear()
    {
        first_ = nullptr;
    }

    // Due `delay` steps after `clock`, after every event due sooner: the delays from now are compared unsigned, so a
    // new event goes before those due at its time and a delay "below 0" (wrapped) comes last.
    void schedule(Event& event, uint32_t delay, uint32_t clock);
    // Every event due by the world's clock (`due <= clock`, unsigned), in order: taken off, run, scheduled again by its
    // result.
    void runDue(World& world);

    // When the first is due; 0 with none.
    uint32_t firstDue() const
    {
        return first_ == nullptr ? 0 : first_->due_;
    }

    // Something of the mission still to come: a flight group or a destruction.
    bool missionPending() const;

    Event* first() const
    {
        return first_;
    }

    static Event* next(const Event& event)
    {
        return event.next_;
    }

private:
    Event* first_ = nullptr;
};

} // namespace reborn::sim
