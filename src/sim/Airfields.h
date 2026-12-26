// The map's airfields and a flight group placed on a runway (.claude/docs/sim.md "The airfields").
#pragma once

#include "core/FixedMath.h"
#include "core/Pose.h"
#include "data/SimTables.h"

#include <array>

namespace reborn::sim
{

class World;

// An airfield's approach as the AI lands on it (sim.md "AI aircraft") and the player's navigation flies it
// (avionics.md "The navigation"): its points along the runway's heading from the reference point, the runway's axis
// and the direction across it, the glide path's direction.
struct Approach
{
    core::fixed::Vector3i entry{};     // 640,000 out along the heading: the approach's first point (20 km)
    core::fixed::Vector3i threshold{}; // the length less 0x2580 out: the runway's threshold
    core::fixed::Vector3i touchdown{}; // the length out: where its aircraft touch down and take off
    core::fixed::Vector3i beyond{};    // the length and 64,000 the other way: past the runway's far end
    core::fixed::Vector3s along{};     // (cos, 0, sin) of the heading
    core::fixed::Vector3s across{};    // (-sin, 0, cos)
    core::fixed::Vector3s glide{};     // (-cos, 0x359, -sin) normalised: up the glide path from the runway
    int16_t heading = 0;               // the runway's heading as the airfield has it
};

class Airfields
{
public:
    static constexpr int32_t kNearEnough = 48000;        // an airfield nearer than this is taken at once
    static constexpr int32_t kRunwayClaim = 0x1E0;       // the steps a group's take-off keeps the runway busy
    static constexpr int32_t kRunwayClear = 32000;       // no moving object this near the touchdown ...
    static constexpr int32_t kRunwayClearHeight = 0x3C0; // ... and below this height

    // The six slots as the start-up sets them.
    void reset(const data::SimTables& tables);
    // The sixth slot's airfield of the files below FM15.
    void useOlderAirfield(const data::SimTables& tables);

    const data::AirfieldData& slot(size_t index) const
    {
        return slots_[index];
    }

    // The slot of the airfield nearest to the point: the first nearer than kNearEnough, else the nearest; -1 with
    // none.
    int32_t nearest(const core::fixed::Vector3i& point) const;
    // Where its runway's aircraft touch down and take off from: the reference point less the length along the
    // runway's heading (x and z; the reference point's height).
    core::fixed::Vector3i touchdown(size_t slot, const core::fixed::TrigTables& trig) const;

    // The approach of the slot's airfield.
    Approach approach(size_t slot, const core::fixed::TrigTables& trig) const;
    // The slot's runway claimed for `steps` steps when its time has come and no moving object is within kRunwayClear
    // of its touchdown below kRunwayClearHeight; false while it is busy.
    bool claimRunway(World& world, size_t slot, int32_t steps);
    // The slot's runway hit: busy for `steps` steps from `clock`, whatever it was before.
    void holdRunway(size_t slot, uint32_t clock, int32_t steps);
    // The slot of the airfield nearest to the point when the point is nearer to it than kNearEnough, else -1.
    int32_t nearestWithin(const core::fixed::Vector3i& point) const;

    // A group of `count` aircraft placed on the runway of the airfield nearest to `position` when the runway is free
    // (its time come, no moving object near its touchdown): the runway then busy for kRunwayClaim steps, `position`
    // the touchdown moved back for the aircraft after the first, `heading` the runway's reversed, `step` from one
    // aircraft to the next. False when there is no airfield or the runway is busy.
    bool place(World& world, core::fixed::Vector3i& position, int16_t& heading, int32_t count,
               core::fixed::Vector3s& step);
    // This program's own: a group placed on the runway with the heading `heading` moved beside the one that starts
    // from the same runway on another computer (network.md "On one runway"): the player `player`, 1 to 15, to the right
    // for the odd, to the left for the even, kBeside further out every second one. The host (0) stays where it is.
    static void moveBeside(core::fixed::Vector3i& position, int16_t heading, uint8_t player,
                           const core::fixed::TrigTables& trig);
    // More than the collision's box test needs of the two: the player's wing (464) and the other's half width (416).
    static constexpr int32_t kBeside = 0x500;

private:
    std::array<data::AirfieldData, data::kAirfieldSlots> slots_{};
};

// The original's rough distance between two points: approxLength3 of the difference.
int32_t roughDistance(const core::fixed::Vector3i& a, const core::fixed::Vector3i& b);

} // namespace reborn::sim
