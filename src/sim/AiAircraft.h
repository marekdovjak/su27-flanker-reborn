// A computer's aircraft (.claude/docs/sim.md "AI aircraft"): made by its flight group's spawn, flown by its own flight
// model (the speed held between its limits by the indicated speed, the pitch's limit by the corner speed, the rates
// eased toward the wanted ones) and its two moves, by its mode, with its collision check; its target, its radar's lock
// and its weapons in the air, a missile evaded, its attacks on the ground, the AWACS's reports, a tail gunner
// (.claude/docs/ai.md).
#pragma once

#include "core/FixedMath.h"
#include "sim/Aircraft.h"
#include "sim/Airfields.h"
#include "sim/Collision.h"
#include "sim/ObjectHold.h"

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

// The phases of the formation and of the air combat (AiAircraft::phase); of the rockets' mode the one an order begins.
enum AiFormationPhase : int32_t
{
    kFormationMeasure = 1,
    kFormationJoin = 2,
    kFormationGlued = 3,
    kFormationBreak = 4,
    kFormationOrder = 5,
};
enum AiCombatPhase : int32_t
{
    kCombatRoute = 1,
    kCombatBegin = 2,
    kCombatFight = 3,
    kCombatEnd = 4,
    kCombatOver = 5,
};
inline constexpr int32_t kRocketsWeapon = 3;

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

// The manoeuvres of the pursuit (AiAircraft::manoeuvre; flyTo counts its own steps in the same field).
enum AiManoeuvre : int32_t
{
    kManoeuvreTurnAway = 1,        // the wanted up away horizontally
    kManoeuvreLiftAway = 2,        // the lift away from the other (an overshoot)
    kManoeuvreLiftCross = 3,       // the lift across the line to it
    kManoeuvreBehind = 4,          // aimed behind it
    kManoeuvrePursuitOffAngle = 5, // flown as the pursuit
    kManoeuvrePursuit = 6,         // aimed at it (raised when far)
    kManoeuvrePursuitLevel = 7,    // the same, the turn kept level
    kManoeuvreUnder = 8,           // aimed 3 km under it
    kManoeuvreStraightUp = 9,
    kManoeuvreMirrorX = 0xA,  // the aim mirrored in x
    kManoeuvreMirrorZ = 0xB,  // in z
    kManoeuvreClimbOut = 0xC, // the wings level, pull up, climb, level off
    kManoeuvreLevelOff = 0xD,
    kManoeuvreBeamNoseSide = 0xE, // across the line from a missile, to the nose's side, climbing
    kManoeuvreBeamPure = 0xF,     // straight across it
    kManoeuvreBeamLevelA = 0x10,  // across, to one side, level
    kManoeuvreBeamLevelB = 0x11,  // to the other side
    kManoeuvreBeamClimbA = 0x12,  // to one side, climbing
    kManoeuvreBeamClimbB = 0x13,  // to the other side
    kManoeuvreBeam14 = 0x14,      // counted with them, no aim of its own
    kManoeuvreStraightAway = 0x15,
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
              FlightGroup& flightGroup, int16_t firstWaypoint, Aircraft* flightLeader);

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

    // The other modes of M6a (AiModes.cpp): the take-off (then its flight joined, or -1), the landing to the end of
    // its flight (1 there) and its final approach, the formation on its leader, the wingmen let go (-1 at their end),
    // the destroyed aircraft's dive.
    int32_t modeTakeOff(World& world);
    int32_t modeLanding(World& world);
    void flyFinal(World& world);
    int32_t modeFormation(World& world);
    int32_t modeWingmenOff(World& world);
    int32_t modeDestroyed(World& world);
    // The AWACS (mode 9): every 128 steps the moving objects its radar sees reported to its side's contacts, then the
    // route.
    int32_t modeAwacs(World& world);
    // The pursuit (AiPursuit.cpp), of its leader in formation: its distance and angles to the other (targetDistance,
    // targetCos, aspectCos, targetRange, rangeRate; in formation to its slot behind its leader; the offset's height
    // >> 8), the manoeuvre and the speed chosen when its time has run out, the manoeuvre flown, the pull-out near
    // the ground; pursue's 1 when the manoeuvre's time has run out.
    int32_t measureAspect(const SimObject& other);
    void engage(World& world, const SimObject& other);
    void flyManoeuvre(World& world, const SimObject& other);
    int32_t lowPullUp(World& world, int32_t ground);
    int32_t climbOut(World& world);
    // (Without an object only a climb-out or a level-off is flown.)
    int32_t pursue(World& world, const SimObject* other);
    // Its waypoint its top leader's (one on when let go under an AI top leader), within 1 .. the last.
    void followTopLeader(World& world);
    // The air combat (AiCombat.cpp): the route with a search, the target taken or given to its flight, the fight, its
    // end (-1).
    int32_t modeAirCombat(World& world);
    // The altitude unlocked: its height its own again, no collision with the ground looked for.
    void unlockAltitude();

    // Its target and weapons (AiWeapons.cpp; ai.md "An AI aircraft's target and weapons"). The target for `why` (a
    // message's kind, 0 for its own search): the nearest enemy, or `attacker` when it is near enough to answer; its
    // radar's mode for it. Null for none (a tail gunner's: its countdown to the next look too).
    SimObject* findTarget(World& world, SimObject* attacker, int32_t why);
    // At its radar's countdown: the target painted, locked, warned or lost; a lock old enough launches the guided body
    // that reaches it. (With a target and a weapon chosen.)
    void lockAndLaunch(World& world);
    // The gun at its target: the lock's message, every 4th step a shell along the lead. (With a target.)
    void fireGun(World& world);

    // A missile aimed at it (AiDefence.cpp; ai.md "A missile evaded"). Told of one: its near leader's to answer, or the
    // defence ordered to itself, or its target fought on (from FM15 on the missile kept in mind).
    void evade(World& world, SimObject& body);
    // The defence begun: off its route, its target dropped.
    void defendAgainst(World& world, SimObject* body);
    // The missile defence: across the missile's line, its flight parted, then the nearest enemy fought or its end (-1);
    // a large aircraft only turns away.
    int32_t modeDefence(World& world);

    // The messages (AiMessages.cpp): those of its flight (rejoin, the close formation, the leader left or landed, the
    // orders to break off, to attack, a member free again), a lock, a sight, a hit answered, a launch at it.
    void receive(World& world, const Message& message) override;
    // An attack of `attacker` answered by itself: a new target taken, or handed to its wingman.
    void answerAttack(World& world, SimObject& attacker, int32_t why);

    // Its target while its radar's lock on it lasts.
    SimObject* radarTarget(World& world) override;

    // A tail gunner's turret (the picture's state words 26 and 27 of its model): with rounds at its first station,
    // turned onto the lead at its target behind it (the azimuth and the elevation in its own axes), else straight back
    // (0, 0); false for a type without one or with no rounds (the words are not written).
    bool turretAim(const World& world, int16_t& azimuth, int16_t& elevation) const;

    // The attacks on the ground (AiAttack.cpp; ai.md "An AI aircraft's modes that fight"): a bombing or anti-ship run
    // and a missile's run (modes 5 and 6) at the nearest ground object to its waypoint, its claim, the climb, the run,
    // the aim and the releases; the rockets' (mode 7) at one object after another, or at one that shoots. -1 at their
    // end.
    int32_t modeAttack(World& world);
    int32_t modeRockets(World& world);
    // Its distance and angles to another (targetDistance, targetCos, targetRange: the distance >> 8 without
    // measureAspect's 1, rangeRate).
    void measure(const SimObject& other);
    // engage's manoeuvre at an object on the ground.
    void engageGround(World& world, const SimObject& other);
    // Its weapon at a ground target (AiAttack.cpp): a guided body launched when its reach (higher, longer) holds the
    // target in its seeker's cone, after the weapon's delay and its reaction, the wings level; rockets nearly ahead
    // between their two ranges, from the chosen station and the next in turn, the nose on the lead for the shot.
    void launchAtGround(World& world);
    void fireRockets(World& world);
    // An object on the ground that shoots attacked (mode 7 from its weapon's choice) with its guided body at radars;
    // without one it attacks the ground no more.
    void attackGround(World& world, SimObject& object);
    // Its target dropped: in an attack's run the object at its aim point, whose claim is let go after `hold`.
    void dropTarget(World& world, int16_t hold);
    // Its shots kept in its route's point (as it leaves its route for an errand).
    void keepShots();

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
    size_t radarMode = 0;  // SimTables::aiRadarModes
    // The objects it refers to: its target, the missile it defends against, the missile aimed at it.
    ObjectHold target;
    ObjectHold target2;
    ObjectHold threat;
    int32_t approachSlot = -1; // the airfield whose approach it lands on (held to the end of its flight), -1 none

private:
    // The ground's coarse height of its 4 km cell.
    int32_t groundRegion(World& world) const;
    // The approach of approachSlot.
    Approach approachPoint(const World& world) const;
    int32_t runMode(World& world);
    void slowPart(World& world);
    // A tail gunner's step (type flag 0x40): its target followed, its gun at one close behind, a new search when it is
    // gone, far or waited on, or at the countdown's end without one.
    void tailGunnerStep(World& world);
    // The nearest enemy in the air within the reach `why` gives, that no member of its flight has as its target; its
    // distance (none: the reach).
    SimObject* nearestTarget(World& world, int32_t why, int32_t& distance);
    // The time to its decoys drawn, unless it runs.
    void drawDecoys(World& world, int32_t more);
    // The missile kept in mind, every step: evaded as soon as it can be, its decoys meanwhile.
    void watchThreat(World& world);
    // The defence's manoeuvre chosen, its flight split, its next enemy.
    void beginDefence(World& world);
    void partFlight(World& world);
    void defendNext(World& world);
    // The air combat's search, its fight's step, its target shared with a wingman.
    void lookForTarget(World& world);
    void fight(World& world);
    void shareTarget(World& world);
    // An attack on a member of its flight, or one handed on, answered by the members that can fight it.
    // An attacker on the ground answered for the flight (none when one of it has it as its target already).
    void answerOnGround(World& world, const Message& message, SimObject& attacker, AiAircraft& first, bool taken);
    void answerForFlight(World& world, const Message& message, SimObject& attacker);
    // An attacker handed on to its wingman (a top leader's that can lead): false when it cannot.
    bool handToWingman(World& world, uint16_t attacker);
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

// This computer's AI aircraft that an object is, null for any other: the player's, another computer's (a network game).
AiAircraft* aiAircraft(const World& world, SimObject* object);

} // namespace reborn::sim
