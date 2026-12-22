// An effect (.claude/docs/weapons.md "Effects"): an object of the world with its age and its time, a model drawn by its
// kind, moving by a fine velocity with drag and gravity until it lies on the ground: the decoys and their puff, the
// drag chute, the stores jettisoned, and the hits' smoke, fire, debris and splashes (made by the explosions and the
// destructions, M6c step 7 and M6d). Made three ways: along a direction at a speed, moving with a velocity, or still.
#pragma once

#include "core/Pose.h"
#include "sim/SimObject.h"

#include <array>
#include <cstddef>

namespace reborn::sim
{

class World;
class Aircraft;

// The kinds the makers here use (the object kinds of shplib.bin).
enum EffectKind : uint32_t
{
    kKindDecoy = 0x14,     // a decoy: its kind's flag 1 (seen by the infrared seekers); it gets a trail
    kKindDecoyPuff = 0x7F, // the puff thrown first: its kind's flag 2 (seen by the radar's seekers)
    kKindDragChute = 0xAE, // a drag chute dropped on the ground
};

// The object's flags a decoy keeps for a while (from its kind's flags, bits 0..10): the seekers' picks see an object
// with one of them (weapons.md "Missiles").
enum DecoyFlag : uint32_t
{
    kObjectSeenByInfrared = 0x1,
    kObjectSeenByRadar = 0x2,
};

class Effect final : public SimObject
{
public:
    // The fine velocity's y less this each step (9.81 m/s^2 in velocity << 14).
    static constexpr int32_t kGravity = 0x4E7A;
    // The ages at which a decoy's flags go.
    static constexpr int32_t kInfraredUntil = 0x50;
    static constexpr int32_t kRadarUntil = 0x60;
    // A drag that never moves the effect (still, or the drag chute's).
    static constexpr int32_t kNeverMoves = -1;

    Effect() = default;

    // Along `direction` (its nose; a vertical one gets the up axis along x, a zero one the nose along x) at `speed`
    // (the velocity by the speed's low 16 bits: its x from the nose made, its y and z from the direction), the speed
    // kept whole; its drag `drag >> 4`, no scale.
    void makeAlong(const World& world, uint32_t effectKind, const core::fixed::Vector3i& position, int32_t alongSpeed,
                   const core::fixed::Vector3s& direction, int32_t steps, int32_t effectDrag);
    // With `moving` (its nose along it), the speed its length; its drag `drag >> 4`. Without a scale it is the
    // network's to send whole, and from FM11 on a kind with the radar's decoy flag keeps it only on a draw of 3 not 0,
    // else one with the infrared's keeps that only on a draw of 2 not 0 (the simulation's generator).
    void makeMoving(World& world, uint32_t effectKind, const core::fixed::Vector3i& position,
                    const core::fixed::Vector3s& moving, int32_t steps, int32_t effectDrag, int32_t effectScale);
    // Standing: the identity axes, no velocity, never moving (kNeverMoves).
    void makeStill(const World& world, uint32_t effectKind, const core::fixed::Vector3i& position, int32_t steps,
                   int32_t effectScale);

    // The step (1/16 s): the age + 1, finished past its time; the decoy flags gone at their ages; a moving one on the
    // ground (y not above 0) stops there (finished when it is a weapon's, a store jettisoned); else gravity and its
    // drag on the fine velocity, the velocity from it, every 4th step its nose along it and the speed its length.
    StepResult step(World& world) override;
    // Its velocity on its position once a step (below FM15), or on its fine position each 128 Hz step (FM15).
    void oldStep(World& world) override;
    void flightModelStep(World& world) override;

    const Effect* effect() const override
    {
        return this;
    }

    uint32_t created = 0; // the clock it was made at
    int32_t age = 0;
    int32_t lifetime = 0;                 // finished past it
    int32_t scale = 0;                    // 0x4000 = 1: its drawn axes scaled (0: not)
    int32_t drag = 0;                     // of 0x4000 a step; below 0 it never moves
    core::fixed::Vector3i velocityFine{}; // its velocity << 14
    bool droppedStore = false;            // a store jettisoned (drawn with three state words of 0)

private:
    // The object of `effectKind` as the original's construction of a moving object makes one: the kind's flags (bits
    // 11..15 left out) with kObjectMovingParts, the kind's health, side 0, still at the origin, the clock taken.
    void construct(const World& world, uint32_t effectKind);
};

// The effects of a flight, beside the world (as the trails' store): a slot is used again once its effect has left the
// world and no trail follows it.
struct EffectStore
{
    // This code's limit (the original's: its memory).
    static constexpr size_t kMaxEffects = 1024;

    // A new flight: every slot free.
    void reset();

    std::array<Effect, kMaxEffects> effects{};
    std::array<bool, kMaxEffects> made{};
};

// The drag chute (kind kKindDragChute) dropped under an aircraft: on the ground at its x and z (height 0), along its
// nose, 0x280 steps, never moving; added to the world.
void dropDragChute(World& world, const SimObject& aircraft);

// An aircraft's decoys: from a third of its kind's radius behind it, with its velocity and its up axis >> 8, a puff
// (kKindDecoyPuff, 0x140 steps), then two decoys (kKindDecoy, 0xA0 steps) to its sides (its right axis >> 7) thrown
// apart (>> 10), each followed by a trail; added in that order.
void dropDecoys(World& world, const SimObject& aircraft);

// The player's decoys: the count left and the clock of the next drop allowed (Q), filled at the player's placing and
// when the stores are reloaded.
struct PlayerDecoys
{
    static constexpr int32_t kFull = 0x20;
    static constexpr uint32_t kInterval = 0x20; // steps between two drops

    void fill(int32_t decoys)
    {
        nextClock = 0;
        count = decoys;
        capacity = decoys;
    }

    int32_t nextClock = 0;
    int32_t count = 0;
    int32_t capacity = 0;
};

} // namespace reborn::sim
