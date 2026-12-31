// The player's aircraft: placed by its flight group's spawn (.claude/docs/sim.md "The player's aircraft") and flown by
// its flight model, the older mode's 1/16 s step and move and the 128 Hz step (.claude/docs/flight-model.md). Its keys
// come with the key handler (M3 step 5), its weapons and most of its avionics with M6.
#pragma once

#include "core/FixedMath.h"
#include "core/Pose.h"
#include "data/Mission.h"
#include "sim/Aircraft.h"
#include "sim/Collision.h"
#include "sim/Controls.h"
#include "sim/Effect.h"
#include "sim/Engines.h"
#include "sim/FireControl.h"
#include "sim/FlightGroup.h"
#include "sim/Navigation.h"
#include "sim/SimObject.h"
#include "sim/Stations.h"

#include <array>

namespace reborn::sim
{

struct GameData;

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
    // (`whole`: Correction::Rounding.)
    void run(const PlayerAircraft& player, const core::fixed::TrigTables& trig, bool whole = false);

private:
    void engage(const PlayerAircraft& player);
    void release();
    void holdBank(const PlayerAircraft& player);
    void holdPitch(const PlayerAircraft& player);
    void holdAltitude(const PlayerAircraft& player, const core::fixed::TrigTables& trig, bool whole);
};

// The systems that fail (PlayerAircraft::failures) the flight model and the keys look at.
enum Failure : uint32_t
{
    kFailRadar = 0x1,         // the radar: off, I does nothing
    kFailRadarWarning = 0x2,  // the radar warning: no more of its lamps
    kFailEos = 0x4,           // the EOS: off, O does nothing
    kFailLaunchWarning = 0x8, // the missile launch warning: silent
    kFailHydraulics = 0x10,   // no flaps, air brake or gear; the lift at most 0x340
    kFailAutopilot = 0x20,    // the pitch control's damping left out
    kFailLeftEngine = 0x40,
    kFailRightEngine = 0x80,
    kFailEngines = 0xC0,
    kFailPitot = 0x100,         // the pressure the controls feel doubled
    kFailDecoys = 0x200,        // the decoys' dispenser: none left, Q drops none
    kFailHelmet = 0x400,        // the helmet's sight
    kFailFlightControl = 0x800, // the stick moves alpha directly
    kFailJammer = 0x1000,
    kFailRadarScreen = 0x4000, // the radar screen
    kFailWithWarning = 0x76FF, // the failures that sound the master warning: all but the pitot's, 0x800 and 0x8000
};

// The cockpit's shake (flight-model.md "The cockpit's shake"): so many pictures more, counted down by the views at each
// picture (sim.md "What the simulation reads from the picture": nothing but the next shake depends on it). A hit
// always sets it; the loads of the flight and the Cobra's angle only while it does not shake, looked at every 32
// steps and at each step after a shake they set.
struct CockpitShake
{
    static constexpr int16_t kLight = 5; // a hit's pictures, by a damage under kStrongDamage
    static constexpr int16_t kStrong = 9;
    static constexpr int32_t kStrongDamage = 11;
    static constexpr int16_t kLoads = 2;
    static constexpr int16_t kCobra = 3;
    static constexpr int16_t kTouchdown = 3;
    static constexpr int32_t kLoadsEvery = 32; // steps

    int16_t pictures = 0;
    int32_t loadsIn = 0;    // steps to the next look at the loads (its first at once)
    uint32_t hits = 0;      // the hits since the flight began
    bool strongHit = false; // one of kStrong since the last picture (the palette reddened in a view of the cockpit)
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
// (audio) and its lamp (WarningLamp): 1 the master warning (a failure, the fuel low; it stays), 2 the caution
// (the gear down too fast, near the ground, a departure, a radar's search seen), 3 a radar locked on, 4 a
// missile launched at us; 2 to 4 end when their steps have run out. M clears them all.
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

// The warning panel's lamps past the failures' (bits 0..5, as Failure's) and the status lamps' (StatusLamp).
enum WarningLamp : uint32_t
{
    kWarningLampFailures = 0x3F,
    kWarningLampFlightControl = 0x20, // the flight control's failure too
    kWarningLampLaunch = 0x2000,      // blinking: a missile launched at us
    kWarningLampRound = 0x4000,       // blinking: the master warning, the caution or a radar locked on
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

class PlayerAircraft final : public Aircraft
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
               FlightGroup& group, int16_t firstWaypoint, Aircraft* leader);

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

    // What a wingman keeps its place by: the flight path.
    const core::fixed::Pose& flightPose() const override
    {
        return fmPose;
    }

    const core::fixed::PoseFine& flightPoseFine() const override
    {
        return fmPoseFine;
    }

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
    // The stores (Ctrl+W): on the ground at rest after a jettison or the gear's going down (kCockpitReload) the
    // stations loaded again from the group's record, the mass and the stores' drag summed again (the drag onto the drag
    // there: the original's slip) and the decoys filled; in the air, rolling and pulling little, the first loaded pair
    // of stations jettisoned (sim/Stations.h) and kCockpitReload set.
    void storesKey(World& world);
    // A store released from a station (the original's ReleaseStore): its mass and drag off the flight model's.
    void releaseStore(const data::WeaponTypeData& weapon);
    // Systems failed (Failure bits): what each new one does at once (the autopilot's gains, the air brake, an engine on
    // fire, a sensor off, the lamps, the jammer, the decoys), and the master warning.
    void fail(World& world, uint32_t systems);
    // Both engines' steps; one burnt out lets its smoke's trail go.
    void stepEngines(World& world, const Engines::Inputs& inputs);
    // Destroyed: the wreck rolls and falls.
    void startFalling();
    // The step's last part: the regime's own (the wheels, flight, the departure, the Cobra, destroyed); 2 when the
    // flight ends.
    int32_t regimeStep(World& world);

    // The aircraft's part (with Aircraft's).
    int32_t heading = 0; // of the pose, 14 bits
    int32_t bank = 0;
    int32_t pitch = 0;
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
    uint32_t lamps = 0; // the status lamps (StatusLamp)
    // What only the cockpit's instruments show (scene.md "The instruments"): the warning panel's lamps (WarningLamp)
    // and the switches' (the parts on, the moving ones blinking), the g-meter's marks (the least and the most load).
    uint32_t warningLamps = 0;
    uint32_t switchLamps = 0;
    int32_t leastLoad = 0x80;
    int32_t mostLoad = 0x80;
    uint32_t failures = 0; // the systems failed (Failure)
    uint16_t cockpit = 0;  // the cockpit's flags (CockpitFlag)
    int16_t ejections = 0; // of the flight (1 at most)
    CockpitShake shake;
    Warnings warnings; // the warnings (their sounds: audio)
    RadarWarning radarWarning;
    int32_t wheelBrake = 0; // the wheel brakes' friction: W held
    Autopilot autopilot;
    Controls controls;
    Collision collision;     // what it meets: another object, the ground, an object on it
    Navigation navigation;   // the master mode НАВ's computer (avionics.md "The navigation")
    FireControl fireControl; // the other master modes' (avionics.md "The fire control")
    uint32_t hudSymbols = 0; // what the avionics ask the HUD to show (HudSymbol)
    PlayerDecoys decoys;     // the decoys left (Q)

    // A message to the player's aircraft: a radar's lock, paint or beam (the radar warning), a launch at it or at a
    // wingman near it (the launch's warning), a wingman free again (freeWingman); a wingman's lock, hit, launch or
    // sight forwarded to it said on the radio. A hit: its systems' damage (hitSystems). Destroyed: it falls, the radio
    // closed, its pilot ejects, its wingman is told to lead.
    void receive(World& world, const Message& message) override;

    // The fire control's lock.
    SimObject* radarTarget(World&) override
    {
        return fireControl.target.get();
    }

    // The radar warning's lamps put out and its radars forgotten when their time is up (looked at every 0x30 steps or
    // sooner; the player's step calls it).
    void radarWarningStep(const World& world);

private:
    // A hit of `damage` that left it flying: a system drawn (the simulation's generator) loses it of its strength
    // (World::systemStrengths); one that had less fails and the rest goes on to another drawn, up to 16 in all from
    // FM15 on. Those that failed do so together (fail).
    void hitSystems(World& world, int32_t damage);
    int32_t update(World& world);
    // The master-mode button (1..6) taken: НАВ again, or another master mode entered.
    void masterModeButton(World& world);
    // [ and ] in the air with a flight: the sensors' contact to the flight, or the nearest enemy aircraft ahead ([) or
    // behind (]) to the nearest member that can fight it; none: its first member says no.
    void orderAttack(World& world, uint8_t key);
    int32_t ground(World& world);
    int32_t flight(World& world);
    int32_t departure(World& world);
    int32_t cobra(World& world);
    int32_t destroyed(World& world);
    void turnRates(int32_t rollRate);
    void poseAngles(const core::fixed::TrigTables& trig);
    int32_t groundProximity() const;
    void startNavigation(const World& world);
};

} // namespace reborn::sim
