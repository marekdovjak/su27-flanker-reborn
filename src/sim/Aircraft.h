// What every aircraft of the world has, the player's and the computer's (.claude/docs/sim.md "The player's aircraft",
// "AI aircraft"): its flight group's record and route, its type, the switches and stations, and its place in its
// flight (the leader links, the flight's tail and flags).
#pragma once

#include "core/FixedMath.h"
#include "data/Mission.h"
#include "sim/FlightGroup.h"
#include "sim/SimObject.h"
#include "sim/Stations.h"

#include <array>

namespace reborn::sim
{

class World;

// The aircraft's moving parts and switches: what is set, what still moves, each part's travel.
struct Switches
{
    static constexpr uint16_t kGear = 0x1;
    static constexpr uint16_t kFlaps = 0x2;
    static constexpr uint16_t kAirbrake = 0x4;
    static constexpr uint16_t kChute = 0x8;
    static constexpr uint16_t kPart4 = 0x10;
    static constexpr uint16_t kAfterburner = 0x20;
    static constexpr uint16_t kPart6 = 0x40;
    static constexpr uint16_t kParts = 0x7F; // bits 0..6: the parts that move
    static constexpr uint16_t kWheelBrakes = 0x100;
    static constexpr uint16_t kRefuel = 0x200;
    static constexpr uint16_t kChanged = 0x8000;   // in moving: a change (to send in a network game)
    static constexpr int32_t kLongestTicks = 0x50; // more ticks since the last move: every part where it goes at once

    uint16_t on = 0;
    uint16_t moving = 0;
    int32_t clock = 0; // when the parts last moved
    std::array<int16_t, 7> travel{};

    // Every part at once where `bits` puts it (its whole travel or 0), none moving.
    void reset(uint16_t bits, uint32_t now, const std::array<int16_t, 7>& wholeTravel);
    // The moving parts on their way by the clock's ticks since `clock`; the clock taken.
    void advance(uint32_t now, const std::array<int16_t, 7>& wholeTravel);
    // The parts of `bits` set on, off or the other way (the switches above bit 6 have no travel): advanced first, then
    // those parts moving, and kChanged when any moves.
    void set(uint16_t bits, uint32_t now, const std::array<int16_t, 7>& wholeTravel);
    void clear(uint16_t bits, uint32_t now, const std::array<int16_t, 7>& wholeTravel);
    void toggle(uint16_t bits, uint32_t now, const std::array<int16_t, 7>& wholeTravel);

private:
    void startMoving(uint16_t bits);
};

// An aircraft's place in its flight (Aircraft::flightFlags).
enum FlightFlag : uint16_t
{
    kFlightCanLead = 0x1, // it can lead: a following run joins it, detach works only for it
    kFlightJoined = 0x2,  // in the formation's chain: it answers the flight's calls
    kFlightClose = 0x4,   // the close formation
    kFlightOrderRoute = 0x8,
    kFlightOrderAttack = 0x10,
    kFlightFree = 0x20, // let go from the formation
    kFlightGlued = 0x40,
};

// The messages between the aircraft of a flight this code sends (the AI's answers to them: sim.md "AI aircraft").
enum AircraftMessage : int16_t
{
    kMessageTakeTheLead = 0xC, // the flight's member that leaves tells its wingman to lead
};

class Aircraft : public SimObject
{
public:
    // The aircraft's init: the group's record and route, the type; its leader; its flags from the type's kind
    // (bits 11..15 left out) with kObjectAircraft and the moving parts; its number, waypoint count and side from the
    // record; its speed the route's first; the identity turned to `heading` at `position`, the velocity along its nose.
    // Below the height 0x140 it stands on the ground (the gear down, waypoint 0, the type's height); else the switches
    // up and the waypoint `firstWaypoint` (0: 1; 0 with a leader). The fine pose and the drawn pose from the pose; the
    // stations from the group's extra values: false when one holds a weapon type past the table (the original's fatal
    // error 6).
    bool initAircraft(World& world, const core::fixed::Vector3i& position, uint16_t heading, size_t type,
                      const FlightGroup& flightGroup, int16_t firstWaypoint, Aircraft* flightLeader);

    // The top of its flight: up the leader links.
    Aircraft* topLeader();
    // The last aircraft of its flight: its top leader's tail by its id, null when it has none.
    Aircraft* flightTail(World& world);
    // The member of its flight whose leader it is (from the tail up), null when none.
    Aircraft* wingman(World& world);
    // A message to its wingman: false when it has none.
    bool tellWingman(World& world, int16_t message, int16_t arg);
    // It leaves its flight: one that is not the flight's tail tells its wingman to lead, the tail detaches itself.
    void leaveFlight(World& world);
    // An aircraft that can lead takes `target` (0: it leaves its flight; its wingman leads or follows its leader).
    void detach(World& world, uint16_t target);

    data::FlightGroupRecord group{};
    std::array<uint32_t, 12> groupExtra{};
    size_t typeIndex = 0;
    const Waypoint* route = nullptr;
    int16_t waypointCount = 0;
    int16_t waypoint = 0;
    uint8_t number = 0;
    Aircraft* leader = nullptr; // the aircraft it follows; null: the top of its flight
    uint16_t joinId = 0;        // the aircraft of the run before that it joins after its take-off
    uint16_t tailId = 0;        // a top leader's: the last aircraft of its flight (0: alone)
    uint16_t targetId = 0;
    uint16_t flightFlags = 0; // FlightFlag
    int16_t alpha = 0;        // the angle of attack: the body turned from the flight path
    int16_t beta = 0;         // the sideslip
    int16_t indicatedSpeed = 0;
    int16_t mach = 0;              // 0x1000 = Mach 1
    core::fixed::Vector3s rates{}; // the turn rates per move: roll, yaw, pitch
    Switches switches;
    Stations stations;

protected:
    ~Aircraft() = default;
};

// The aircraft of an object of the object list, null for any other object (every object with kObjectAircraft is one).
Aircraft* asAircraft(SimObject* object);

} // namespace reborn::sim
