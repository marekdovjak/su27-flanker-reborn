// A flight group of the mission: read from its record, then the event that makes its aircraft when its time comes
// (.claude/docs/sim.md "Flight groups").
#pragma once

#include "core/Pose.h"
#include "data/Mission.h"
#include "sim/Events.h"

#include <array>

namespace reborn::sim
{

// A point of a group's route.
struct Waypoint
{
    core::fixed::Vector3i position{};
    int16_t speed = 0;
    int16_t kind = 0;   // WaypointKind
    uint16_t count = 0; // on the first point: the aircraft still to come
};

enum WaypointKind : int16_t
{
    kWaypointTurn = 0,
    kWaypointTakeOff = 1,
    kWaypointLanding = 2,
    kWaypointWingmenOn = 9, // a group starting in the air: its first point
};

class FlightGroup final : public Event
{
public:
    static constexpr uint8_t kPilotPlayer = 4;      // a pilot byte: the player's aircraft
    static constexpr uint8_t kPilotOtherPlayer = 5; // the other player's in a network game
    // The record's number in the group of one who joins a network game: this and the player's number. The original
    // overwrites what the file holds there (0 to 3 in the game's files), so a recording of the flight keeps it.
    static constexpr uint8_t kJoinedNumber = 0xA0;
    static constexpr int32_t kTaskGai = 4;           // the task whose group takes off with its own route (GAI, a guess)
    static constexpr uint32_t kNextAircraft = 0x1E0; // the steps to the next run while aircraft are left
    static constexpr uint32_t kRunwayBusyAgain = 0x1F0; // the steps to try again when the runway is busy
    static constexpr uint32_t kNoEnemyAgain = 0x200;    // a GAI group's next look for an enemy

    // FlightGroup_read: the record into this group as the original reads it (the chance, the skills, a GAI group's own
    // route, the player's side); the player's group whose time has come makes its aircraft at once. Then scheduled.
    void read(World& world, const data::MissionFlightGroup& group);

    // The event: the group's aircraft made at the first waypoint (the fighters together, else one a run).
    uint32_t run(World& world) override;

    EventType type() const override
    {
        return EventType::FlightGroup;
    }

    bool hasTaskGai() const;
    // The record's pilot byte i (the player's 4, else a skill), 0 past the eight.
    uint8_t pilotByte(int32_t i) const;

    data::FlightGroupRecord record{};
    std::array<uint32_t, 12> extra{};
    std::array<Waypoint, data::Mission::kMaxWaypoints> route{};
    int16_t waypoint = 1;     // the point the aircraft head for first
    int32_t left = 0;         // the aircraft still to make
    int32_t index = 0;        // the next one's pilot byte
    uint16_t leaderId = 0;    // the aircraft the next run follows
    bool recordFreed = false; // done: the original frees the record
};

// FailureEvent: failures of the player's aircraft later in the flight (record 8).
class FailureEvent final : public Event
{
public:
    void read(World& world, const data::FailureRecord& failure);
    uint32_t run(World& world) override;

    EventType type() const override
    {
        return EventType::Failure;
    }

    static constexpr uint32_t kLongWait = 0x4000; // a longer delay is waited out in runs of this

    uint16_t failures = 0;
    uint32_t delay = 0;
};

} // namespace reborn::sim
