// A computer's aircraft (.claude/docs/sim.md "AI aircraft"): made by its flight group's spawn, flown by its own flight
// model (the speed held between its limits by the indicated speed, the pitch's limit by the corner speed, the rates
// eased toward the wanted ones) and its two moves, by its mode (the route; the other modes come with M6a's later steps
// and M6b), with its collision check.
#pragma once

#include "core/FixedMath.h"
#include "sim/Aircraft.h"
#include "sim/Collision.h"

#include <array>
#include <cstddef>

namespace reborn::sim
{

struct GameData;

// The AI's modes (AiAircraft::mode).
enum AiMode : int32_t
{
    kAiRoute = 0,
    kAiTakeOff = 1,
    kAiLanding = 2,
    kAiAirCombat = 3,
    kAiFormation = 4,
    kAiAttack = 5,
    kAiAttackMissile = 6,
    kAiRockets = 7,
    kAiAntiRadar = 8,
    kAiAwacs = 9,
    kAiDestroyed = 10,
    kAiWingmenOff = 11,
    kAiMissileDefence = 12,
};

// The AI's flags (AiAircraft::aiFlags).
enum AiFlag : uint32_t
{
    kAiCanAttackGround = 0x1,
    kAiOffRoute = 0x2,
    kAiBusy = 0x4,
    kAiAfterburner = 0x8,
    kAiInFormation = 0x10,
    kAiPursuing = 0x20,
    kAiFollowsTerrain = 0x40,
    kAiClosingIn = 0x80,
    kAiAltitudeLocked = 0x100,
    kAiNoGroundCheck = 0x200,
};

// The waypoints' kinds the AI turns into its modes (FlightGroup's WaypointKind has the editor's first ones).
enum AiWaypointKind : int16_t
{
    kAiPointBombing = 3,
    kAiPointMissileGround = 4,
    kAiPointMissileShip = 5,
    kAiPointRockets = 6,
    kAiPointLoopBegin = 7,
    kAiPointLoopEnd = 8,
    kAiPointWingmenOff = 0xA,
    kAiPointLockAltitude = 0xB,
    kAiPointUnlockAltitude = 0xC,
    kAiPointFollow = 0xD, // a wingman's take-off, landing and wingmen on: the formation
    kAiPointDestroyed = 0xF,
};

class AiAircraft final : public Aircraft
{
public:
    // The tasks of its group (taskMask: 1 << the task).
    static constexpr uint32_t kTasksAirToAir = 0x5E;
    static constexpr uint32_t kTaskAntiRadar = 1u << 8;
    static constexpr uint32_t kTaskAwacs = 1u << 11;

    // The original's AI aircraft made: an aircraft of the type (its kind's flags and health), its collision check
    // looking at nothing yet, the skill shift 2, its group's task; the aircraft's init; the first waypoint's mode; the
    // type's fuel. False when its stations hold a weapon type past the table (the original's fatal error 6).
    bool make(World& world, const core::fixed::Vector3i& position, uint16_t heading, size_t type,
              const FlightGroup& flightGroup, int16_t firstWaypoint, Aircraft* flightLeader);

    // The 1/16 s step: the speed's limits every 16th step, the air data, the speed and the pitch's limit, the terrain
    // ahead, the mode, the angle of attack and the wanted rates held to their limits, the next waypoint, the collision
    // check, the velocity.
    StepResult step(World& world) override;
    // The older modes' move: the position on by the velocity, the rates eased, the axes turned and made orthonormal.
    void oldStep(World& world) override;
    // Live flight's 128 Hz move: the same on the fine pose.
    void flightModelStep(World& world) override;
    // The drawn pose: the pose, its position `aheadMs` on by the aircraft velocity while the flight runs.
    void predictDrawn(int32_t aheadMs, bool running) override;

    // A new waypoint of the kind: the mode's counters reset, the targets dropped, its speed and height wanted, the
    // mode its kind gives (a wingman's take-off, landing and wingmen on: the formation).
    void setWaypoint(World& world, int32_t pointKind);
    // A new mode's first step: the counters, the terrain's look in 16 steps, the type's speed change, the switches of
    // the parts 0x77 off, the AI's flags of a mode cleared.
    void resetMode(World& world);

    // The flying's building blocks (AiFlight.cpp); turnStep counts their steps, flyTo's in manoeuvre.
    int32_t levelOff(World& world);
    int32_t rollToWantedUp(World& world);
    int32_t climbTo(World& world, int32_t height, int32_t pitch);
    int32_t turnTo(World& world, const core::fixed::Vector3i& point);
    int32_t flyTo(World& world, const core::fixed::Vector3i& point);
    // The route (modes 0 and 8): turn to the waypoint, then fly to it; -1 there.
    int32_t modeRoute(World& world);

    // The terrain ahead (along the nose's next 32 units): the steps until it climbs (0: now, 0x50: near it), and the
    // height it wants.
    int32_t terrainAhead(World& world, int32_t steepest, int32_t& height, int32_t floor, int32_t ground);

    Collision collision;
    int32_t skillShift = 0;   // 3 less the pilot's skill: 0 the best
    int32_t reactionTime = 0; // 0x10 << skillShift
    int32_t pitchLimitBase = 0;
    int32_t reaimIn = 0;
    int32_t manoeuvreTime = 0;
    int32_t fuel = 0; // seconds
    int32_t terrainIn = 0;
    int32_t wantedHeight = 0;
    int32_t targetRange = 0;
    int32_t rangeRate = 0;
    int32_t targetCos = 0;
    int32_t aspectCos = 0;
    core::fixed::Vector3s toPoint{};
    core::fixed::Vector3s wantedUp{};
    int32_t wantedSpeed = 0;
    int32_t pitchLimit = 0;
    int32_t minSpeed = 0;
    int32_t maxSpeed = 0;
    int32_t modeStep = 0;
    int32_t nearPoint = 0;
    int32_t manoeuvre = 0;
    int32_t phase = 0;
    int32_t turnStep = 0;
    int32_t slowIn = 0; // steps to the work done every 16th step
    int32_t accel = 0;
    int32_t trimAlpha = 0;
    core::fixed::Vector3s wantedRates{};
    int32_t targetDistance = 0;
    int32_t startHeight = 0;
    core::fixed::Vector3i aimPoint{};
    int32_t finalDistance = 0;
    uint32_t aiFlags = 0;
    int32_t decoyIn = 0;
    int32_t searchIn = 0;
    int32_t radarIn = 0;
    int32_t lockTime = 0;
    int32_t missileTime = 0;
    int32_t shots = 0;
    uint32_t targetFlags = 0;
    uint32_t taskMask = 0;
    int32_t mode = kAiRoute;
    int32_t holdSteps = 0; // steps it only flies on
    // The objects it refers to (M6b): its target, the missile it defends against, the missile aimed at it.
    uint16_t target = 0;
    uint16_t target2 = 0;
    uint16_t threat = 0;

private:
    int32_t runMode(World& world);
    void slowPart(World& world);
};

// The AI aircraft of one flight: this code's pool, apart from the world (from the host's memory: LoadOptions::aiStore;
// about 160 KB). An aircraft stays in it for the whole flight: the aircraft refer to each other.
struct AiStore
{
    // This code's limit (the original's: its memory).
    static constexpr size_t kMaxAircraft = 256;

    // A new flight: every aircraft made again as new.
    void reset();
    // A new aircraft; null when all kMaxAircraft are made.
    AiAircraft* newAircraft();
    // The aircraft an object is, null for any other object.
    const AiAircraft* find(const SimObject* object) const;

    std::array<AiAircraft, kMaxAircraft> aircraft{};
    size_t count = 0;
};

} // namespace reborn::sim
