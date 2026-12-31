// Another computer's aircraft in a network game (.claude/docs/network.md "The other player's aircraft"): the player's
// or the computer's there, here it follows the states that come of it. Between two states it is flown on: pulled toward
// where the last one says it is by now, its axes turned toward the state's.
#pragma once

#include "core/Pose.h"
#include "sim/Aircraft.h"

#include <array>
#include <cstddef>

namespace reborn::sim
{

class World;

class RemoteAircraft final : public Aircraft
{
public:
    // Without a state for more steps than this it leaves the world.
    static constexpr int32_t kStepsWithoutState = 0xA0;

    // An empty one, to read a state into.
    void begin();

    // The step (1/16 s): the velocity changed toward the state's place carried on by its velocity to now, by at most a
    // little; the turn rates from that change; the Mach number every 16 steps. Finished without a state for too long,
    // or no longer alive.
    StepResult step(World& world) override;

    // The velocity on the position and the axes a quarter of the way to the state's, once a step (below FM15) or in the
    // fine pose each 128 Hz step (FM15).
    void oldStep(World& world) override;
    void flightModelStep(World& world) override;

    void receive(World& world, const Message& message) override;

    const RemoteAircraft* remoteAircraft() const override
    {
        return this;
    }

    // A state has been read into `state` (and the aircraft's own fields): it is `lag` steps old.
    void stateRead(int32_t lag);

    // The last state.
    struct State
    {
        core::fixed::Vector3i position{};
        core::fixed::Vector3s velocity{};
        std::array<core::fixed::Vector3s, 2> axis{}; // the nose and the up axis
        std::array<core::fixed::Vector3i, 2> axisFine{};
    };

    State state;
    int32_t lagSteps = 0;   // the steps from its sending to its reading
    int32_t stepsSince = 0; // the steps since
    int32_t airIn = 0;      // the steps to the next look at the air's Mach number
};

// The other computers' aircraft of a flight, beside the world: a slot is used again once its aircraft has left the
// world and nothing holds it.
struct RemoteStore
{
    // This code's limit (the original's: its memory): the host's own and the computer's, the other players'.
    static constexpr size_t kMaxAircraft = 272;

    // A new flight: every slot free.
    void reset()
    {
        made = {};
    }

    std::array<RemoteAircraft, kMaxAircraft> aircraft{};
    std::array<bool, kMaxAircraft> made{};
};

} // namespace reborn::sim
