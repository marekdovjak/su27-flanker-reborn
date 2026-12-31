#include "sim/TerrainAhead.h"

#include "core/X86.h"
#include "sim/World.h"

#include <array>

namespace reborn::sim
{

using namespace core;
using namespace core::fixed;
using x86::add;
using x86::mul;
using x86::sar;
using x86::shl;
using x86::sub;

namespace
{
int32_t quotient(int32_t a, int32_t b)
{
    return x86::idiv(x86::Dividend<int32_t>{a}, b).quotient;
}
} // namespace

int32_t terrainAhead(World& world, const SimObject& object, int32_t steepest, int32_t& height, int32_t floor,
                     int32_t ground)
{
    const Vector3i& from = object.pose.position;
    const int32_t aheadX = mul(int32_t{object.pose.axes.axis[0].x}, 0x20);
    const int32_t aheadZ = mul(int32_t{object.pose.axes.axis[0].z}, 0x20);
    const auto maxAlong = [&world, &from](const Vector3i& to)
    { return world.ground != nullptr ? world.ground->maxHeightAlong(from, to) : 0; };
    const auto regionAt = [&world](const Vector3i& at)
    { return world.ground != nullptr ? world.ground->regionHeight(at.z, at.x, RegionDetail::Cell).height : 0; };

    int32_t result = 0;
    int32_t line = maxAlong({add(from.x, aheadX), 0, add(from.z, aheadZ)});

    if (line <= ground)
    {
        line = ground;
    }

    height = line;

    if (line < floor)
    {
        if (floor < from.y)
        {
            result = 0;
            height = floor;
        }
        else
        {
            result = 0xA0;
        }
    }
    else
    {
        // Four samples a quarter of the way apart, each a climb rate over 4, 12, 20, 28.
        int16_t steepestRate = 0;
        int16_t steepestIndex = 0;
        Vector3i at = from;
        const int32_t stepX = sar(aheadX, 2);
        const int32_t stepZ = sar(aheadZ, 2);
        std::array<int32_t, 4> samples{};
        std::array<int16_t, 4> climbRates{};
        int32_t over = 4;

        for (int16_t i = 0; i < 4; ++i, over += 8)
        {
            at.x = add(at.x, stepX);
            at.z = add(at.z, stepZ);

            int32_t sample = regionAt(at);

            if (sample < ground)
            {
                sample = ground;
            }

            if (sample < floor)
            {
                sample = floor;
            }

            samples[static_cast<size_t>(i)] = sample;
            climbRates[static_cast<size_t>(i)] = static_cast<int16_t>(quotient(sub(sample, from.y), over));

            if (steepestRate < climbRates[static_cast<size_t>(i)])
            {
                steepestRate = climbRates[static_cast<size_t>(i)];
                steepestIndex = i;
            }
        }

        if (climbRates[0] < -0x11D)
        {
            // Falling away steeply: the line's first quarter again.
            int32_t again = maxAlong({add(from.x, stepX), 0, add(from.z, stepZ)});

            if (again <= ground)
            {
                again = ground;
            }

            if (again < floor)
            {
                height = from.y;
                return 0x50;
            }

            result = 0;
            height = again;
        }
        else if (steepestRate < steepest && steepestIndex != 0)
        {
            result = sar(mul(quotient(shl(int32_t{static_cast<int16_t>(steepestIndex * 4 + 2)}, 14), object.speed),
                             sub(int32_t{0x4000}, quotient(shl(int32_t{steepestRate}, 14), steepest))),
                         14);

            if (result > 0x9F)
            {
                result = 0xA0;
            }

            height = from.y;
        }
        else
        {
            result = 0;
            height = samples[0];
        }
    }

    if (result == 0)
    {
        const int32_t difference = sub(height, from.y);

        if (difference < -0x1DF || difference > 0x1DF)
        {
            return 0;
        }

        result = 0x50;
    }

    return result;
}

} // namespace reborn::sim
