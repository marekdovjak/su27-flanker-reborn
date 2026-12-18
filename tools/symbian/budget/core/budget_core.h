// The M0 budget's workload: a stand-in for one 1/16 s step of the simulation, in the style the core will have
// (fixed-point integers only, the allow-list headers only). It is not the original's simulation: it does the same
// kinds of work (32x32->64 products with shifts, sine and cosine from a table, a 3x3 rotation, an integer square root,
// an integer atan2, a few neighbour distances per object) so that its time per object tells how many objects a phone
// can afford. Every compiler must give the same checksum.

#pragma once

#include <cstddef>
#include <cstdint>

namespace budget
{
struct Body
{
    int32_t position[3];    // 1/256 m
    int32_t velocity[3];    // 1/256 m per s, in the body's frame
    uint16_t yaw;           // 65536 = a full turn
    uint16_t pitch;
    uint16_t roll;
    uint16_t bearing;       // to the origin, from the last step
    uint32_t range;         // to the origin, 1/256 m, from the last step
};

class World
{
public:
    // Builds the sine table and places the bodies deterministically; false without memory.
    bool create(size_t bodies);
    void destroy();

    // One 1/16 s step over every body; returns a checksum of the new state.
    uint32_t step();

    size_t bodies() const { return count_; }

private:
    Body* body_ = nullptr;
    size_t count_ = 0;
};

// The table is built once, from integers only, so it is the same everywhere.
void buildSineTable();
int32_t sineQ15(uint16_t angle);
uint32_t squareRoot64(uint64_t value);
uint16_t arcTangent2(int32_t y, int32_t x);
} // namespace budget
