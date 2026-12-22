// The hits (.claude/docs/weapons.md "Hits"): a warhead going off at a point with its effects, its sound's request and
// its crater, the damage to one object and to the ground's objects around, the destruction of a ground object in its
// stages (a wait, a fire, a plume, an explosion, the wreck) and of an aircraft (a fire and a plume, a trail, an
// explosion, the pieces), and the lists of the hits and the craters the map keeps.
#pragma once

#include "core/Pose.h"
#include "data/WeaponTables.h"
#include "sim/EjectionSeat.h"
#include "sim/Events.h"
#include "sim/SmokePlume.h"

#include <array>
#include <cstddef>

namespace reborn::sim
{

class World;
class SimObject;
class GroundObject;

// A warhead's kind (data::Warhead::kind): its effects and its sound.
enum WarheadKind : int16_t
{
    kWarheadShell = 1,
    kWarheadHeavyShell = 2,
    kWarheadAirToAir = 3,
    kWarheadAirToAir4 = 4,
    kWarheadBlast = 5,         // the bombs, the missiles against the ground
    kWarheadFragmentation = 6, // the rockets, the cluster bombs
    kWarheadPenetrating = 7,   // the runway's bombs
    kWarheadIncendiary = 8,
    kWarheadBomblet = 9,
    kWarheadAircraft = 10, // an aircraft that crashes: the source itself
};

// A weapon of `source` (its own type's warhead) goes off at `at`: the one entry of the shells, the rockets, the bombs
// and the missiles (M6c step 5) and of an aircraft that crashes. Nothing with a warhead without damage. Else its
// effects by the warhead's kind, its sound as far off as the player hears it, a crater when the point is lower than the
// warhead's radius and the source's kind has one, and then (not for another computer's source) either the damage to
// `hit`, when that is no object of the ground, or the damage to the ground's objects around, a hit kept for the map
// and the damage to every aircraft within the radius and 10 m (1000 to the player when the source is the player's
// aircraft itself: its crash).
// `at` may be the source's own position, and usually is: a blast 100 m or lower puts it on height 0.
void explode(World& world, SimObject& source, core::fixed::Vector3i& at, const data::Warhead& warhead, SimObject* hit);

// The damage taken off one object's health (nothing once it has none): told to it with the damage while it has some
// left, else that it is destroyed; an aircraft's destruction (AircraftDestructionEvent) begins 2 steps later. `fromId`:
// the object that did it, for the debriefing alone.
void damageObject(World& world, SimObject& object, int32_t damage, uint16_t fromId);

// The damage of a warhead off every object of the ground whose distance across (not up) from the point is below its
// kind's radius and the warhead's, but one destroyed before the mission or without health: a unit told (the damage,
// or that it is destroyed), a runway hit busy for a while, and at 0 or less the object's destruction 2 steps later,
// from its stage by the warhead and the kind. `fromId`: the object that did it, for the debriefing alone.
void damageAround(World& world, const core::fixed::Vector3i& at, const data::Warhead& warhead, uint16_t fromId);

// The destruction of a ground object, from a stage on: each run is a stage, the steps to the next its result. At its
// first run a mission's object leaves the world: its record marked destroyed with its wreck's kind, its cell's entry
// left without it (the original's slip: the entry keeps its old kind and health until the wreck, so another hit finds
// a whole object there again).
class DestructionEvent final : public Event
{
public:
    enum Stage : uint8_t
    {
        kWait = 0,      // 24 steps
        kFire = 1,      // a fire, 20 steps
        kPlume = 2,     // a smoke plume, and at once the next stage
        kExplosion = 3, // an explosion, 32 steps; none for a kind of a detail level, 12 steps
        kWreck = 4,     // the entry is the kind's wreck, or none
    };

    uint32_t run(World& world) override;
    EventType type() const override
    {
        return EventType::Destruction;
    }

    // Held (holdGroundObject), and not let go at the end while its entry is there: the wreck (the original's slip).
    // Null: the slot is free.
    GroundObject* object = nullptr;
    uint8_t stage = kWait;

private:
    uint32_t runStage(World& world);
};

// The destruction of an aircraft without health, found again by its id at every run (none any more: the end): each run
// is a stage, the steps to the next its result. It flies on until its pieces, unless it meets the ground first.
class AircraftDestructionEvent final : public Event
{
public:
    enum Stage : uint8_t
    {
        kFire = 0,      // a fire moving with it and a smoke plume that follows it, 48 steps
        kSmoke = 1,     // a trail, 32 to 240 steps: the longer the draw of its lost health is smaller
        kExplosion = 2, // the crash's explosion in the air and a larger fire, 20 steps
        kPieces = 3,    // its type's four pieces, each with a trail; the aircraft leaves the world
    };

    uint32_t run(World& world) override;
    EventType type() const override
    {
        return EventType::AircraftDestruction;
    }

    uint16_t aircraft = 0; // its id
    uint8_t stage = kFire;
    bool going = false; // false: the slot is free

private:
    uint32_t runStage(World& world, SimObject& object);
};

// A hit the map keeps: where, the warhead's damage and radius, the clock.
struct MapHit
{
    core::fixed::Vector3i position{};
    int16_t damage = 0;
    int16_t radius = 0;
    uint32_t clock = 0;
};

// An object an explosion put on the map (its source's kind's wreck: a crater, an aircraft's wreck).
struct Crater
{
    uint16_t kind = 0;
    core::fixed::Vector3i position{};
    int16_t heading = 0;
    uint32_t clock = 0;
};

// What the hits of a flight keep, beside the world (as the effects' store): the hits and the craters on the map (the
// mission's, then the flight's, the oldest first), the destructions going on, the smoke plumes, the ejection seats.
struct HitStore
{
    // This code's limits (the original's: its memory).
    static constexpr size_t kMaxMapHits = 4096;
    static constexpr size_t kMaxCraters = 4096;
    static constexpr size_t kMaxDestructions = 1024;
    static constexpr size_t kMaxAircraftDestructions = 257; // every aircraft of a flight: each is destroyed once

    // A new flight: nothing kept, every slot free.
    void reset();

    std::array<MapHit, kMaxMapHits> mapHits{};
    size_t mapHitCount = 0;
    std::array<Crater, kMaxCraters> craters{};
    size_t craterCount = 0;
    std::array<DestructionEvent, kMaxDestructions> destructions{};
    std::array<AircraftDestructionEvent, kMaxAircraftDestructions> aircraftDestructions{};
    PlumeStore plumes;
    SeatStore seats;
};

} // namespace reborn::sim
