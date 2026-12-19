// The player's aircraft: placed by its flight group's spawn (.claude/docs/sim.md "The player's aircraft"), its
// commands from the keys (sim.md "The aircraft's commands"). Its flight model and its avionics come with M3's later
// steps; until then it stands where it was placed.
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
    static constexpr uint16_t kFlaps = 0x2;
    static constexpr uint16_t kAirbrake = 0x4;
    static constexpr uint16_t kChute = 0x8;
    static constexpr uint16_t kAfterburner = 0x20;
    static constexpr uint16_t kParts = 0x7F; // bits 0..6: the parts that move
    static constexpr uint16_t kWheelBrakes = 0x100;
    static constexpr uint16_t kRefuel = 0x200;
    static constexpr uint16_t kChanged = 0x8000; // in moving: a change (to send in a network game)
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

// The autopilot's functions, allowed (modes) and running (active): the keys A and H start and release them; the flight
// model runs them (M3 step 7).
struct Autopilot
{
    static constexpr uint16_t kEngage = 0x1;
    static constexpr uint16_t kRelease = 0x2;
    static constexpr uint16_t kHoldBank = 0x4;
    static constexpr uint16_t kHoldPitch = 0x8;
    static constexpr uint16_t kHoldAltitude = 0x20;

    uint16_t modes = 0;
    uint16_t active = 0;
    int16_t bankGain = 0;
    int16_t pitchGain = 0;

    // As the aircraft is placed: nothing running, the gains 3 (bank) and 6 (pitch), engage, release and the altitude
    // allowed.
    void reset();
};

// The systems that fail (PlayerAircraft::failures) that the keys look at.
enum Failure : uint32_t
{
    kFailHydraulics = 0x10, // no flaps, air brake or gear
};

// The status lamps (PlayerAircraft::lamps) the keys set.
enum StatusLamp : uint32_t
{
    kLampAuto = 0x80,           // the autopilot holds the bank and the pitch
    kLampAltitudeHold = 0x100, // the autopilot holds the altitude
};

// The cockpit's flags (PlayerAircraft::cockpit) the keys set or read.
enum CockpitFlag : uint16_t
{
    kCockpitMessages = 0x800,  // the radio's messages shown
    kCockpitReload = 0x1000,   // the gear went down or the stores were jettisoned: Ctrl+W on the ground reloads
    kCockpitChuteUsed = 0x4000,
    kCockpitEjected = 0x8000,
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

    // A command of the pilot: a key's code from the key handler (sim.md "The aircraft's commands"); nothing once
    // ejected.
    void command(World& world, uint8_t key);
    // Ejected (Ctrl+E): the controls but the throttle cleared, the flight's end 4.
    void eject(World& world);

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
    uint16_t cockpit = 0;  // the cockpit's flags (CockpitFlag)
    uint32_t lamps = 0;    // the status lamps (StatusLamp)
    int32_t wheelBrake = 0; // the wheel brakes' friction: W held
    int32_t qScaled = 0;    // the dynamic pressure as the gear's key reads it: the flight model's (M3 step 7)
    Autopilot autopilot;
};

} // namespace reborn::sim
