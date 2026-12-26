// The ejection seat and its parachute (.claude/docs/weapons.md "The ejection seat"): an object of the world made by the
// player's ejection and by the destruction of an AI aircraft whose type ejects. The seat goes up on its rocket, over
// the top without drag, then falls with its drag, turning its up axis against its way; once it falls so below 96,000
// units it makes its parachute, a second object of the same class, and both go on down to the ground.
#pragma once

#include "core/Pose.h"
#include "sim/SimObject.h"

#include <array>
#include <cstddef>

namespace reborn::sim
{

class World;

class EjectionSeat final : public SimObject
{
public:
    // The object kinds of the two.
    static constexpr uint32_t kKindSeat = 0xA;
    static constexpr uint32_t kKindParachute = 0x11;
    // The flags the player's own gets and gives on to its parachute: the picture may take it as its subject, and it has
    // no limit of age.
    static constexpr uint32_t kFollowed = 0x30;
    // The bit of them the step looks at.
    static constexpr uint32_t kNoAgeLimit = 0x10;
    // Finished under this height, and past this age without kNoAgeLimit.
    static constexpr int32_t kGroundHeight = 0xC0;
    static constexpr int32_t kAgeEnd = 0x3C0;
    // The seat makes its parachute under this height.
    static constexpr int32_t kParachuteHeight = 96000;
    // The fine velocity's y less this each step (9.81 m/s^2 in velocity << 14).
    static constexpr int32_t kGravity = 0x4E7A;

    enum Phase : uint8_t
    {
        kRocket = 1,  // its rocket's thrust along its up axis
        kOverTop = 2, // gravity alone until its velocity points down (its age stands)
        kDrag = 3,    // its drag, its up axis turned against its way
        kSteady = 4,  // hanging straight: its velocity stays
    };

    EjectionSeat() = default;

    // Of `seatKind` at `offset` in the axes of `from` (an aircraft, or the seat of a parachute), with its side, its
    // speed and its velocity: the seat pitched up from its axes, the parachute down (and `from` loses kFollowed);
    // `ofPlayer`: kFollowed set.
    void make(World& world, SimObject& from, const core::fixed::Vector3i& offset, uint32_t seatKind, bool ofPlayer);

    // An empty one, to read another computer's state into (a network game); its state read: it starts as a seat on its
    // rocket, whatever its kind (the original's; its parachute it makes here).
    void begin(const World& world);
    void stateRead();

    // The step (1/16 s): the age, the end, the phase's forces on the fine velocity, the velocity and the speed from it.
    StepResult step(World& world) override;
    // As every moving object: its velocity on its position once a step (below FM15), or on its fine position each 128
    // Hz step (FM15).
    void oldStep(World& world) override;
    void flightModelStep(World& world) override;

    const EjectionSeat* ejectionSeat() const override
    {
        return this;
    }

    uint32_t created = 0; // the clock it was made at
    int32_t age = 0;
    uint8_t phase = kRocket;
    bool parachuteToCome = false;
    bool playersOwn = false;              // the player's: what the original's picture follows from the ejection on
    core::fixed::Vector3i velocityFine{}; // its velocity << 14

private:
    // The phase kDrag's step; true when the phase is over.
    bool fall(World& world, int32_t drag);
};

// The seats and the parachutes of a flight, beside the world: a slot is used again once its object has left the world.
struct SeatStore
{
    // This code's limit (the original's: its memory): a seat and a parachute of every aircraft.
    static constexpr size_t kMaxSeats = 2 * 257;

    // A new flight: every slot free.
    void reset()
    {
        made = {};
    }

    std::array<EjectionSeat, kMaxSeats> seats{};
    std::array<bool, kMaxSeats> made{};
};

// The pilot of `aircraft` ejects: its seat made at the pilot's eye and added to the world.
void ejectSeat(World& world, SimObject& aircraft);

} // namespace reborn::sim
