// A smoke plume (.claude/docs/weapons.md "The smoke plume"): the smoke that rises from a destroyed ground object, at
// its place for five minutes, or from a burning aircraft as long as it is in the world (M6d makes that one).
#pragma once

#include "core/Pose.h"
#include "sim/SimObject.h"

#include <array>
#include <cstddef>

namespace reborn::sim
{

class World;

class SmokePlume final : public SimObject
{
public:
    // The age a plume without an object is finished at.
    static constexpr int32_t kAgeEnd = 0x12C0;

    SmokePlume() = default;

    // At `at`, its size `ofSize >> 2` (by its low 16 bits), its age `firstAge` (below 0 a delay: the picture draws it
    // from 0 on). An object of kind 0 as the original's object construction makes one, that only steps.
    void makeAt(const World& world, const core::fixed::Vector3i& at, int32_t ofSize, int32_t firstAge);
    // Rising from `object` (its memory must stay while the plume follows it), its own place the origin, its age 0.
    void makeFollowing(const World& world, SimObject* object, int32_t ofSize);

    // The step (1/16 s): the age + 1; finished with its object out of the world, or without one at kAgeEnd.
    StepResult step(World& world) override;

    const SmokePlume* plume() const override
    {
        return this;
    }

    // The object it rises from (null for one at a point). Its id (the trace's plume.object) is the object's own.
    SimObject* followed = nullptr;
    int16_t size = 0; // the column's width (the picture's)
    int32_t age = 0;

private:
    void construct(const World& world, SimObject* object, int32_t ofSize);
};

// The smoke plumes of a flight, beside the world (as the effects' store): a slot is used again once its plume has left
// the world.
struct PlumeStore
{
    // This code's limit (the original's: its memory).
    static constexpr size_t kMaxPlumes = 1024;

    // A new flight: every slot free.
    void reset()
    {
        made = {};
    }

    std::array<SmokePlume, kMaxPlumes> plumes{};
    std::array<bool, kMaxPlumes> made{};
};

} // namespace reborn::sim
