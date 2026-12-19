// The player's aircraft: placed by its flight group's spawn (.claude/docs/sim.md "The player's aircraft"). Its flight
// model, its keys and its avionics come with M3's later steps; until then it stands where it was placed.
#pragma once

#include "core/FixedMath.h"
#include "core/Pose.h"
#include "data/Mission.h"
#include "sim/FlightGroup.h"
#include "sim/SimObject.h"
#include "sim/Stations.h"

#include <array>

namespace reborn::sim
{

struct GameData;

// The aircraft's moving parts and switches: what is set, what still moves, each part's travel.
struct Switches
{
    static constexpr uint16_t kGear = 0x1;
    static constexpr uint16_t kParts = 0x7F; // bits 0..6: the parts that move

    uint16_t on = 0;
    uint16_t moving = 0;
    int32_t clock = 0; // when the parts last moved
    std::array<int16_t, 7> travel{};

    // Every part at once where `bits` puts it (its whole travel or 0), none moving.
    void reset(uint16_t bits, uint32_t now, const std::array<int16_t, 7>& wholeTravel);
};

class PlayerAircraft final : public SimObject
{
public:
    // The regimes of the flight model.
    enum Regime : int32_t
    {
        kRegimeGround = 0,
        kRegimeFlight = 1,
        kRegimeSlow = 2,
        kRegimeFalling = 3,
        kRegimeDeparture = 4,
        kRegimeCobra = 5,
        kRegimeDestroyed = 6,
    };

    // The aircraft's place for a flight (PlayerAircraft_init with Aircraft_init): at `position` turned to `heading`,
    // standing on the ground below the height 0x140, else in the air heading for `firstWaypoint`; its flags from its
    // kind; the flight path and the flight model's positions from the pose; kind 0xFF when the mission head asks and it
    // carries no stores' drag. False when its stations hold a weapon type past the table (the original's fatal error 6).
    bool place(World& world, const core::fixed::Vector3i& position, uint16_t heading, size_t typeIndex,
               const FlightGroup& group, int16_t firstWaypoint, bool hasLeader);

    // The pose from the flight path turned by the sideslip and the angle of attack; on the ground (regime 0) at the gear's
    // contact height, the drawn pose's position less the contact point turned.
    void updatePose(const GameData& game);

    // The aircraft's part.
    data::FlightGroupRecord group{};
    std::array<uint32_t, 12> groupExtra{};
    size_t typeIndex = 0;
    const Waypoint* route = nullptr;
    uint8_t waypointCount = 0;
    int16_t waypoint = 0;
    uint8_t number = 0;
    uint16_t joinId = 0;
    uint16_t tailId = 0;
    uint16_t targetId = 0;
    uint16_t flightFlags = 0;
    bool hasLeader = false;
    int16_t alpha = 0; // the angle of attack: the body turned from the flight path
    int16_t beta = 0;  // the sideslip
    core::fixed::Vector3s rates{};
    Switches switches;
    Stations stations;
    core::fixed::Pose drawn{};

    // The flight model's part (its 1/16 s and 128 Hz steps come with M3's later steps).
    int32_t regime = kRegimeGround;
    core::fixed::Pose fmPose{};          // the flight path: its axes and position
    core::fixed::PoseFine fmPoseFine{};  // the same, fine
    core::fixed::Axes path{};            // the flight path's axes transposed (the older step turns these)
    core::fixed::AxesFine pathFine{};    // the same, fine (the 128 Hz step turns these)
    core::fixed::Vector3i fmPosition{};  // live flight's position, in 1/32 unit
    core::fixed::Vector3i oldPosition{}; // the older modes' position, in 1/4 unit
    int32_t speedFine = 0;               // the speed << 14
    int32_t storesDrag = 0;
    uint32_t failures = 0; // the systems failed
    uint16_t cockpit = 0;  // the cockpit's flags
};

} // namespace reborn::sim
