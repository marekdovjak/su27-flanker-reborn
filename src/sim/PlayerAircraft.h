// The player's aircraft: placed by its flight group's spawn (.claude/docs/sim.md "The player's aircraft") and flown by
// its flight model, the older mode's 1/16 s step and move and the 128 Hz step (.claude/docs/flight-model.md). Its keys
// come with the key handler (M3 step 5), its weapons and most of its avionics with M6.
#pragma once

#include "core/FixedMath.h"
#include "core/Pose.h"
#include "data/Mission.h"
#include "sim/Controls.h"
#include "sim/Engines.h"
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

class PlayerAircraft;

// The autopilot: its functions allowed (modes) and running (active), which the keys A and H start and release and the
// flight model runs each step through the controls (.claude/docs/flight-model.md "The controls and the autopilot"),
// and the trims it moves, which the controls add to the pilot's.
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
    int16_t targetPitch = 0;
    int16_t targetBank = 0;
    int16_t trimPitch = 0;
    int16_t trimRoll = 0;
    int16_t trimRudder = 0;
    int16_t trimThrottle = 0;
    int32_t targetAltitude = 0;

    // As the aircraft is placed: nothing running, the gains 3 (bank) and 6 (pitch), engage, release and the altitude
    // allowed.
    void reset();
    // The functions allowed and running, in the original's order: engage, release, the altitude, the bank, the pitch
    // (`active` taken once before any of them changes it).
    void run(const PlayerAircraft& player, const core::fixed::TrigTables& trig);

private:
    void engage(const PlayerAircraft& player);
    void release();
    void holdBank(const PlayerAircraft& player);
    void holdPitch(const PlayerAircraft& player);
    void holdAltitude(const PlayerAircraft& player, const core::fixed::TrigTables& trig);
};

// The systems that fail (PlayerAircraft::failures) the flight model and the keys look at.
enum Failure : uint32_t
{
    kFailRadarWarning = 0x2, // the radar warning: no more of its lamps
    kFailHydraulics = 0x10, // no flaps, air brake or gear; the lift at most 0x340
    kFailAutopilot = 0x20,  // the pitch control's damping left out
    kFailLeftEngine = 0x40,
    kFailRightEngine = 0x80,
    kFailEngines = 0xC0,
    kFailPitot = 0x100,         // the pressure the controls feel doubled
    kFailFlightControl = 0x800, // the stick moves alpha directly
    kFailJammer = 0x1000,
    kFailWithWarning = 0x76FF, // the failures that sound the master warning: all but the pitot's, 0x800 and 0x8000
};

// The cockpit's flags (PlayerAircraft::cockpit) the flight model and the keys set or read.
enum CockpitFlag : uint16_t
{
    kCockpitOnGround = 0x1,
    kCockpitTrimmed = 0x2, // the pilot's three trims 0
    kCockpitJamming = 0x4,
    kCockpitJammerFailed = 0x8,
    kCockpitLamps = 0xF,
    kCockpitMessages = 0x800, // the radio's messages shown
    kCockpitReload = 0x1000,  // the gear went down or the stores were jettisoned: Ctrl+W on the ground reloads
    kCockpitNearGround = 0x2000,
    kCockpitChuteUsed = 0x4000,
    kCockpitEjected = 0x8000,
};

// The warnings (.claude/docs/flight-model.md "The warnings"): warning n is bit 1 << n of `bits`, each with its sound
// (audio) and its lamp (the cockpit's, M6e): 1 the master warning (a failure, the fuel low; it stays), 2 the caution
// (the gear down too fast, near the ground, a departure, a radar's search seen), 3 a radar locked on (M6b), 4 a
// missile launched at us (M6c); 2 to 4 end when their steps have run out. M clears them all.
struct Warnings
{
    enum Warning : int32_t
    {
        kMaster = 1,
        kCaution = 2,
        kLocked = 3,
        kLaunch = 4,
    };
    static constexpr uint16_t kCautionBit = 1u << kCaution;
    static constexpr uint16_t kLockedBit = 1u << kLocked;
    static constexpr uint16_t kLaunchBit = 1u << kLaunch;
    static constexpr uint16_t kAll = 0x1E;
    // The steps a warning lasts as the original sets it.
    static constexpr int32_t kMasterSteps = 32000;
    static constexpr int32_t kCautionSteps = 0x10;

    // Warning 1..4 on, its steps (2..4) set. As the original: the bit of `warning` modulo 32, nothing for a bit
    // outside the four.
    void set(int32_t warning, int32_t steps);
    // M: every warning off.
    void clear();
    // Each step (after the cockpit's flags): the caution's, the lock's and the launch's steps counted down, each
    // warning off when its steps run out.
    void countDown();

    uint16_t bits = 0;
    std::array<int32_t, 3> steps{}; // the caution's, the lock's, the launch's
};

// The radar warning (.claude/docs/sim.md "The radar warning"): its lamps (bit 0 a lock, 1..10 the directions around,
// 11..15 the radar's kind), each lit until its clock, looked at again at `checkAt`; and the radars that locked on to
// us or whose beam we are in, each for 0x60 steps.
struct RadarWarning
{
    static constexpr size_t kLamps = 16;
    static constexpr size_t kRadars = 10;

    uint32_t lamps = 0;
    std::array<int32_t, kLamps> lampUntil{};
    int32_t checkAt = 0;
    std::array<uint16_t, kRadars> radar{}; // their ids
    std::array<int32_t, kRadars> radarUntil{};
    int32_t radarCount = 0;
};

// The flight model's aerodynamic values: the tables' rows at the Mach number, the constants, what the step computes.
struct Aerodynamics
{
    size_t dragRow = 0;  // the drag table's row at or below the Mach number
    size_t limitRow = 0; // the limit table's
    int32_t betaSideForce = 0;
    int32_t rudderYaw = 0;
    int32_t pitchStabilityBase = 0;
    int32_t pitchDamping = 0;
    int32_t groundLift = 0;
    int32_t groundPitch = 0;
    int32_t zeroLiftDrag = 0;   // by Mach (the engines add their own)
    int32_t inducedDrag = 0;    // per lift squared, by Mach
    int32_t liftSlopeBase = 0;  // by Mach
    int32_t pitchMoment = 0;    // moving to the switches' a 16th a step
    int32_t liftSlope = 0;      // with the ground effect
    int32_t pitchStability = 0; // with the ground effect
    int32_t zeroLiftAlpha = 0;  // the turbulence's gust as an angle of attack
    int32_t storesDrag = 0;
    int32_t rollGain = 0;   // by Mach
    int32_t alphaLimit = 0; // by Mach
};

// What the switches' parts add by their travel.
struct SwitchEffects
{
    int32_t drag = 0;
    int32_t lift = 0;
    int32_t pitchMoment = 0;
};

// The navigation computer's state the flight model reads (its modes: with the avionics, M6c).
struct Navigation
{
    int32_t mode = 0;                      // 0 none
    int32_t home = -1;                     // the airfield slot nearest to the route's last point
    core::fixed::Vector3i approachEntry{}; // its approach's first point, 20 km out along the runway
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
    // kind; the flight path and the flight model's positions from the pose; the atmosphere, the engines, the fuel,
    // the mass; kind 0xFF when the mission head asks and it carries no stores' drag. False when its stations hold a
    // weapon type past the table (the original's fatal error 6).
    bool place(World& world, const core::fixed::Vector3i& position, uint16_t heading, size_t typeIndex,
               const FlightGroup& group, int16_t firstWaypoint, bool hasLeader);

    // The 1/16 s step: the controls, the air data, every 16th step the atmosphere, the tables by Mach, the fuel and
    // the wind, then the path's step, the engines, the ground effect and the regime's step.
    StepResult step(World& world) override;
    // The older modes' move (below FM15): the path turned by the rates once a step, the position on by the path's step.
    void oldStep(World& world) override;
    // Live flight's 128 Hz move (FM15).
    void flightModelStep(World& world) override;
    // The drawn pose and the drawn flight path: the pose and the path, both positions `aheadMs` on by the aircraft's
    // velocity (units per 1/16 s) while the flight runs.
    void predictDrawn(int32_t aheadMs, bool running) override;

    // The pose from the flight path turned by the sideslip and the angle of attack; on the ground (regime 0) at the
    // gear's contact height, the drawn pose's position less the contact point turned.
    void updatePose(const GameData& game);
    // The switches' parts moved on, and what they add to the drag, the lift and the pitch moment.
    void updateSwitches(const World& world);
    // The Cobra (the key K): only in flight within its limits of pressure and Mach, without the autopilot or a failed
    // engine.
    void startCobra();
    // A command of the pilot: a key's code from the key handler (sim.md "The aircraft's commands"); nothing once
    // ejected.
    void command(World& world, uint8_t key);
    // Ejected (Ctrl+E): the controls but the throttle cleared, the flight's end 4.
    void eject(World& world);
    // Destroyed: the wreck rolls and falls.
    void startFalling();
    // The step's last part: the regime's own (the wheels, flight, the departure, the Cobra, destroyed); 2 when the
    // flight ends.
    int32_t regimeStep(World& world);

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
    int16_t indicatedSpeed = 0;
    int16_t mach = 0;              // 0x1000 = Mach 1
    core::fixed::Vector3s rates{}; // the flight path's turn rates per move: roll, yaw, pitch
    int32_t heading = 0;           // of the pose, 14 bits
    int32_t bank = 0;
    int32_t pitch = 0;
    Switches switches;
    Stations stations;
    core::fixed::Pose fmDrawn{}; // the flight path where the picture draws it (predictDrawn)

    // The flight model's part.
    int32_t regime = kRegimeGround;
    int32_t heightAboveGround = 0; // metres
    int32_t groundHeight = 0;      // metres, 16 m ahead, as last looked up
    int32_t smoothedAltitude = 0;
    int32_t groundCheckIn = 0;
    int32_t slowStepIn = 0;
    int32_t alphaTarget = 0;
    int32_t betaTarget = 0;
    int32_t turnRatePerG = 0;
    int32_t airfield = -1; // the airfield slot it stands at (on the ground), -1 none
    int32_t alphaRate = 0;
    int32_t betaDelta = 0;
    int32_t speedFine = 0;               // the speed << 14
    core::fixed::Vector3s airVelocity{}; // the path's step without the wind, >> 2
    core::fixed::Vector3s fmStep{};      // the path's step with the wind, per 1/16 s in 1/4 unit
    core::fixed::Vector3i oldPosition{}; // the older modes' position, in 1/4 unit
    core::fixed::Vector3i fmPosition{};  // live flight's position, in 1/32 unit
    core::fixed::Pose fmPose{};          // the flight path: its axes and position
    core::fixed::Axes path{};            // the flight path's axes transposed (the older step turns these)
    core::fixed::PoseFine fmPoseFine{};  // the flight path, fine
    core::fixed::AxesFine pathFine{};    // the path's axes transposed, fine (the 128 Hz step turns these)
    core::fixed::Axes bodyAxes{};        // the body turned from the path by the sideslip and the angle of attack
    core::fixed::Vector3s accel{};       // in the path's axes: along it, the lift (0x80 = 1 g), the side force
    core::fixed::Vector3s bodyAccel{};   // the same in the body's axes
    int32_t altitude = 0;                // metres, 1..23,000
    int32_t airDensity = 0;
    int32_t dynamicPressure = 0;
    int32_t qScaled = 0;         // the dynamic pressure >> 5
    int32_t pressureControl = 0; // the same as the controls feel it (doubled with the pitot failed)
    int32_t thrust = 0;          // the engines' mean thrust per mass
    int32_t pressureArea = 0;
    int32_t pressurePerMass = 0;
    int32_t pressurePerMass4 = 0;
    int32_t massFine = 0; // the mass << 12, in 4 kg units
    int32_t mass = 0;
    int32_t emptyMassRatio = 0; // the empty mass over the mass, 0x4000 = 1, smoothed
    core::fixed::Vector3s wind{};
    int32_t turbulence = 0;
    int32_t slip = 0; // the ball: the body's side acceleration as an angle

    // The flight model's globals in the original: one player, so here.
    Aerodynamics aero;
    Engines engines;
    SwitchEffects switchEffects;
    int32_t leadingEdge = 0;
    int32_t leadingEdgeTarget = 0;
    int32_t cobraPhase = 0;
    int32_t cobraRate = 0;
    uint32_t lamps = 0;     // the status lamps (StatusLamp)
    uint32_t failures = 0;  // the systems failed (Failure)
    uint16_t cockpit = 0;   // the cockpit's flags (CockpitFlag)
    Warnings warnings;      // the warnings (their sounds: audio)
    RadarWarning radarWarning;
    int32_t wheelBrake = 0; // the wheel brakes' friction: W held
    Autopilot autopilot;
    Controls controls;
    Navigation navigation;

    // A message to the player's aircraft: a radar's lock, paint or beam (the radar warning). (A wingman's message
    // forwarded, a hit, a launch at it, its destruction: M6b..d.)
    void receive(World& world, const Message& message) override;
    // The radar warning's lamps put out and its radars forgotten when their time is up (looked at every 0x30 steps or
    // sooner; the player's step calls it).
    void radarWarningStep(const World& world);

private:
    int32_t update(World& world);
    int32_t ground(World& world);
    int32_t flight(World& world);
    int32_t departure(World& world);
    int32_t cobra(World& world);
    int32_t destroyed(World& world);
    void turnRates(int32_t rollRate);
    void poseAngles(const core::fixed::TrigTables& trig);
    int32_t groundProximity() const;
    void initNavigation(const World& world);
};

} // namespace reborn::sim
