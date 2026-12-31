// The original's random number generators with the original's results (.claude/docs/core.md "The random
// generators"). Both are the same linear congruential step on a 32-bit state of their own; the simulation's also
// draws a number in a range from it. Every operation is the x86 layer's, so a sequence is the same on every platform.
#pragma once

#include "core/Types.h"
#include "core/X86.h"

namespace reborn::core::random
{

inline constexpr uint32_t kMultiplier = 0x015A4E35u;
inline constexpr uint32_t kIncrement = 1u;

// The step of both generators: state * 0x15A4E35 + 1, wrapping at 32 bits.
constexpr uint32_t nextState(uint32_t state)
{
    return x86::add(x86::mul(state, kMultiplier), kIncrement);
}

// The simulation's generator (the trace's random.sim): seeded with the mission head's stamp; the AI, hits, effects
// and the air defence draw from it.
class SimRandom
{
public:
    constexpr SimRandom() = default;

    constexpr explicit SimRandom(uint32_t state) : state_(state) {}

    constexpr uint32_t state() const
    {
        return state_;
    }

    constexpr void seed(uint32_t state)
    {
        state_ = state;
    }

    // A number in 0..range-1: the state stepped, its bits 16..30 times the range's low 16 bits (unsigned), shifted
    // right by 15. A range of 0 (or of a multiple of 0x10000) gives 0, and still steps the state.
    constexpr int32_t draw(int32_t range)
    {
        state_ = nextState(state_);

        const uint32_t high = (state_ & 0x7FFF0000u) >> 16;
        const uint32_t low16 = static_cast<uint32_t>(range) & 0xFFFFu;

        // At most 0x7FFF * 0xFFFF: the product fits 31 bits, so the original's arithmetic shift is a plain one.
        return static_cast<int32_t>((high * low16) >> 15);
    }

private:
    uint32_t state_ = 0;
};

// The clouds' generator (the trace's random.clouds): seeded with the flight and stepped while the cloud layer is
// made; each step returns the whole new state.
class CloudRandom
{
public:
    constexpr CloudRandom() = default;

    constexpr explicit CloudRandom(uint32_t state) : state_(state) {}

    constexpr uint32_t state() const
    {
        return state_;
    }

    constexpr void seed(uint32_t state)
    {
        state_ = state;
    }

    constexpr uint32_t next()
    {
        state_ = nextState(state_);
        return state_;
    }

private:
    uint32_t state_ = 0;
};

} // namespace reborn::core::random
