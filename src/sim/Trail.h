// A trail (.claude/docs/sim.md "Trails"): an object that follows another and keeps its last places, a new one every
// 4th step, in a ring relative to itself; let go (its object gone, or the T key's smoke cut), it ages and is finished.
// The T key's two smoke trails on the player's aircraft are made here; a guided body's (Stations.cpp, GuidedBody.cpp),
// a burning engine's (PlayerMessages.cpp) and an aircraft's destruction's (Hits.cpp) are the same object, made by
// those.
#pragma once

#include "core/Pose.h"
#include "sim/SimObject.h"

#include <array>
#include <cstddef>

namespace reborn::sim
{

class World;

// A trail's kind (Trail::kind).
enum TrailFlag : uint8_t
{
    kTrailMissile = 0x1, // follows a guided body (sim/GuidedBody.h; kept only when its object is one)
    kTrailShort = 0x2,   // drawn short (the picture's)
    kTrailOffset = 0x4,  // at an offset in its object's axes, cut by its object's speed
};

class Trail final : public SimObject
{
public:
    // The ring's places in use (the original's object has room for 80; its steps and its drawing use 40).
    static constexpr int16_t kPoints = 40;
    static constexpr int16_t kLastPoint = kPoints - 1;
    // Its steps before its first (the first place is written at once, the next one 2 steps later, then every 4th).
    static constexpr uint32_t kFirstSteps = 0xFFFE;
    // The steps a trail let go lasts.
    static constexpr uint32_t kAgeEnd = 0xF0;
    // Its object's speed outside [kLeastSpeed, kMostSpeed] cuts a trail at an offset.
    static constexpr int32_t kLeastSpeed = 10;
    static constexpr int32_t kMostSpeed = 0x294;

    Trail() = default;

    // A trail of `object` (the object's memory must stay while the trail follows it: the stores keep their slots for
    // the flight), its colour, its width's shift and its width, its kind (kTrailOffset cleared); an object of kind 0 as
    // the original's object construction makes one (the kind's health, side 0, still), then begun (begin()). makeAt:
    // at `atOffset` in the object's axes (world units; kept >> 3), kTrailOffset set.
    void make(const World& world, SimObject* object, uint8_t trailColour, uint8_t trailWidthShift, int32_t trailWidth,
              uint8_t trailFlags);
    void makeAt(const World& world, SimObject* object, const core::fixed::Vector3s& atOffset, uint8_t trailColour,
                uint8_t trailWidthShift, int32_t trailWidth, uint8_t trailFlags);

    // The step (1/16 s): its object gone, it ages (finished at kAgeEnd); else every 4th step a new place, the newest
    // place written where the object is (with an offset, its velocity's eighth and the offset turned by its axes on;
    // its speed out of bounds lets it go).
    StepResult step(World& world) override;

    const Trail* trail() const override
    {
        return this;
    }

    // Its first state (as the original's init): the ring empty at its last place, the step flags alone, the steps at
    // kFirstSteps, the age 0, the kind's missile flag kept only for a guided body, the pose the identity at
    // 0, then its origin moved to its object.
    void begin();
    // Its origin moved to 8 units ahead of its object's nose (the object's axis 0 << 3): the places from the newest to
    // the oldest (when the ring has not wrapped) shifted by the move; the fine position and the drawn pose from it.
    void moveOrigin();

    // Lets its object go (the original's reference set to none).
    void letGo()
    {
        followed = nullptr;
    }

    // The object it follows (null once let go). Its id (trace's trail.object) is the object's own: 0 once removed.
    SimObject* followed = nullptr;
    uint8_t kindFlags = 0; // TrailFlag
    uint8_t widthShift = 0;
    uint8_t colour = 0;
    core::fixed::Vector3s offset{}; // with kTrailOffset: its place in its object's axes >> 3
    uint32_t steps = 0;
    uint32_t age = 0;
    int32_t width = 0;
    int16_t head = 0; // the newest place in the ring (from kLastPoint down)
    int16_t tail = 0; // the ring's end past its oldest place: the step's and the drawing's (where the trail faded)
    std::array<core::fixed::Vector3s, kPoints> points{}; // relative to the trail's position, >> 3
};

// The trails of a flight, beside the world (as the ground objects' and the AI aircraft's stores: the phones' tests have
// little room in one block): a slot is used again once its trail has left the world and nothing holds it.
struct TrailStore
{
    // This code's limit (the original's: its memory).
    static constexpr size_t kMaxTrails = 256;

    // A new flight: every slot free.
    void reset();

    std::array<Trail, kMaxTrails> trails{};
    std::array<bool, kMaxTrails> made{};
};

// The player's two smoke trails turned on or off (the T key): made at the two offsets of FSIM.LBB with their colours
// and added, the second last, while the player has none; else both let go.
void toggleSmoke(World& world);

} // namespace reborn::sim
