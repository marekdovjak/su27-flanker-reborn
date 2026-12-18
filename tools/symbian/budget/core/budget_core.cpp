// The M0 budget's workload (budget_core.h). Fixed point: Q15 for sines and the rotation, 1/256 m for distances.

#include "budget_core.h"

#include <new>

namespace budget
{
namespace
{
const int kTableBits = 10;              // 1024 entries for a full turn
const int kTableSize = 1 << kTableBits;
int32_t g_sine[kTableSize];
bool g_tableBuilt = false;

int64_t multiplyShift(int64_t a, int64_t b, int shift)
{
    return (a * b) >> shift;
}

// sin(2 pi i / 1024) in Q15 by a fixed-point Taylor series on the first quarter, mirrored: integers only.
int32_t taylorSineQ30(int64_t xQ30)
{
    // x in radians, Q30; sin x = x - x^3/6 + x^5/120 - x^7/5040 + x^9/362880
    const int64_t x2 = (xQ30 * xQ30) >> 30;
    int64_t term = xQ30;
    int64_t sum = xQ30;
    const int64_t divisors[] = {6, 20, 42, 72};    // (2k)(2k+1)

    for (int64_t divisor : divisors)
    {
        term = -((term * x2) >> 30) / divisor;
        sum += term;
    }

    return static_cast<int32_t>(sum);
}
} // namespace

void buildSineTable()
{
    if (g_tableBuilt)
    {
        return;
    }

    const int64_t piQ30 = 3373259426ll;    // pi * 2^30
    const int quarter = kTableSize / 4;

    for (int i = 0; i <= quarter; ++i)
    {
        const int64_t xQ30 = piQ30 * i / (2 * quarter);
        const int32_t value = static_cast<int32_t>((taylorSineQ30(xQ30) + (1 << 14)) >> 15);
        g_sine[i] = value;
        g_sine[(kTableSize / 2 - i) % kTableSize] = value;
        g_sine[(kTableSize / 2 + i) % kTableSize] = -value;
        g_sine[(kTableSize - i) % kTableSize] = -value;
    }

    g_tableBuilt = true;
}

int32_t sineQ15(uint16_t angle)
{
    // Linear interpolation between the two nearest entries.
    const uint32_t index = angle >> (16 - kTableBits);
    const int32_t fraction = angle & ((1 << (16 - kTableBits)) - 1);
    const int32_t a = g_sine[index];
    const int32_t b = g_sine[(index + 1) & (kTableSize - 1)];
    return a + (((b - a) * fraction) >> (16 - kTableBits));
}

uint32_t squareRoot64(uint64_t value)
{
    uint64_t root = 0;
    uint64_t bit = 1ull << 62;

    while (bit > value)
    {
        bit >>= 2;
    }

    while (bit != 0)
    {
        if (value >= root + bit)
        {
            value -= root + bit;
            root = (root >> 1) + bit;
        }
        else
        {
            root >>= 1;
        }

        bit >>= 2;
    }

    return static_cast<uint32_t>(root);
}

uint16_t arcTangent2(int32_t y, int32_t x)
{
    if (x == 0 && y == 0)
    {
        return 0;
    }

    // Reduce to the first octant, then atan(t) ~ t (pi/4 + 0.273 (1 - t)) for 0 <= t <= 1, in turn units.
    const uint32_t ax = static_cast<uint32_t>(x < 0 ? -static_cast<int64_t>(x) : x);
    const uint32_t ay = static_cast<uint32_t>(y < 0 ? -static_cast<int64_t>(y) : y);
    const bool swap = ay > ax;
    const uint32_t big = swap ? ay : ax;
    const uint32_t small = swap ? ax : ay;
    const int64_t tQ15 = (static_cast<int64_t>(small) << 15) / big;
    // pi/4 rad = 8192 units; 0.273 rad = 2847 units (65536 / 2 pi * 0.273)
    int64_t angle = multiplyShift(tQ15, 8192 + multiplyShift(2847, 32768 - tQ15, 15), 15);

    if (swap)
    {
        angle = 16384 - angle;
    }

    if (x < 0)
    {
        angle = 32768 - angle;
    }

    if (y < 0)
    {
        angle = 65536 - angle;
    }

    return static_cast<uint16_t>(angle);
}

bool World::create(size_t bodies)
{
    buildSineTable();
    destroy();
    body_ = new (std::nothrow) Body[bodies];

    if (body_ == nullptr)
    {
        return false;
    }

    count_ = bodies;
    uint32_t seed = 0x2545F491u;

    for (size_t i = 0; i < bodies; ++i)
    {
        Body& b = body_[i];

        for (int axis = 0; axis < 3; ++axis)
        {
            seed = seed * 1664525u + 1013904223u;    // a linear congruential generator, fixed
            b.position[axis] = static_cast<int32_t>(seed >> 8) - (1 << 23);
            seed = seed * 1664525u + 1013904223u;
            b.velocity[axis] = static_cast<int32_t>((seed >> 16) & 0x3FFF) - 0x2000;
        }

        b.yaw = static_cast<uint16_t>(seed);
        b.pitch = static_cast<uint16_t>(seed >> 7);
        b.roll = static_cast<uint16_t>(seed >> 13);
        b.bearing = 0;
        b.range = 0;
    }

    return true;
}

void World::destroy()
{
    delete[] body_;
    body_ = nullptr;
    count_ = 0;
}

uint32_t World::step()
{
    uint32_t checksum = 2166136261u;

    for (size_t i = 0; i < count_; ++i)
    {
        Body& b = body_[i];
        const int32_t sy = sineQ15(b.yaw);
        const int32_t cy = sineQ15(static_cast<uint16_t>(b.yaw + 16384));
        const int32_t sp = sineQ15(b.pitch);
        const int32_t cp = sineQ15(static_cast<uint16_t>(b.pitch + 16384));
        const int32_t sr = sineQ15(b.roll);
        const int32_t cr = sineQ15(static_cast<uint16_t>(b.roll + 16384));

        // The body-to-world rotation, yaw * pitch * roll, Q15.
        int32_t m[9];
        m[0] = static_cast<int32_t>(multiplyShift(cy, cp, 15));
        m[1] = static_cast<int32_t>(multiplyShift(multiplyShift(cy, sp, 15), sr, 15) - multiplyShift(sy, cr, 15));
        m[2] = static_cast<int32_t>(multiplyShift(multiplyShift(cy, sp, 15), cr, 15) + multiplyShift(sy, sr, 15));
        m[3] = static_cast<int32_t>(multiplyShift(sy, cp, 15));
        m[4] = static_cast<int32_t>(multiplyShift(multiplyShift(sy, sp, 15), sr, 15) + multiplyShift(cy, cr, 15));
        m[5] = static_cast<int32_t>(multiplyShift(multiplyShift(sy, sp, 15), cr, 15) - multiplyShift(cy, sr, 15));
        m[6] = -sp;
        m[7] = static_cast<int32_t>(multiplyShift(cp, sr, 15));
        m[8] = static_cast<int32_t>(multiplyShift(cp, cr, 15));

        // Velocity to the world frame, then 1/16 s of motion.
        for (int row = 0; row < 3; ++row)
        {
            const int64_t world = multiplyShift(m[row * 3 + 0], b.velocity[0], 15) +
                                  multiplyShift(m[row * 3 + 1], b.velocity[1], 15) +
                                  multiplyShift(m[row * 3 + 2], b.velocity[2], 15);
            b.position[row] += static_cast<int32_t>(world >> 4);
        }

        // Range and bearing to the origin.
        const int64_t x = b.position[0];
        const int64_t y = b.position[1];
        const int64_t z = b.position[2];
        // Each square fits in 64 bits; their sum only unsigned.
        b.range = squareRoot64(static_cast<uint64_t>(x * x) + static_cast<uint64_t>(y * y) + static_cast<uint64_t>(z * z));
        b.bearing = arcTangent2(b.position[1], b.position[0]);

        // A few neighbours: the nearest of the next four, as a stand-in for the objects' checks of each other.
        uint64_t nearest = ~0ull;

        for (size_t k = 1; k <= 4; ++k)
        {
            const Body& o = body_[(i + k) % count_];
            const int64_t dx = o.position[0] - x;
            const int64_t dy = o.position[1] - y;
            const int64_t dz = o.position[2] - z;
            const uint64_t d2 = static_cast<uint64_t>(dx * dx) + static_cast<uint64_t>(dy * dy) +
                                static_cast<uint64_t>(dz * dz);
            nearest = d2 < nearest ? d2 : nearest;
        }

        // Steer: turn toward the origin a little, roll with the turn, pitch by the nearest neighbour's distance.
        const int16_t turn = static_cast<int16_t>(b.bearing - b.yaw);
        b.yaw = static_cast<uint16_t>(b.yaw + turn / 64);
        b.roll = static_cast<uint16_t>(turn / 8);
        b.pitch = static_cast<uint16_t>(b.pitch + static_cast<uint16_t>(squareRoot64(nearest) & 0xFF) - 128);

        checksum = (checksum ^ static_cast<uint32_t>(b.position[0])) * 16777619u;
        checksum = (checksum ^ static_cast<uint32_t>(b.position[1])) * 16777619u;
        checksum = (checksum ^ static_cast<uint32_t>(b.position[2])) * 16777619u;
        checksum = (checksum ^ b.range) * 16777619u;
    }

    return checksum;
}
} // namespace budget
