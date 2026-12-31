// The original's fixed-point math with the original's results, bit for bit (.claude/docs/core.md "The fixed-point
// math"). Every operation is the x86 layer's, so a result is the same on every platform.
//
// - Angles are binary: 0x1000 is a quarter turn, 0x4000 a whole one; only the low 14 bits count.
// - Fractions are 1.14 (0x4000 is 1) unless a name says 12.
// - A division that would fault on the CPU returns its fault (x86::DivisionFault) and a quotient of 0.
// - sine and atan2 interpolate in the original's tables, which data reads from the player's FSIM.LBB.
#pragma once

#include "core/Types.h"
#include "core/X86.h"

#include <span>

namespace reborn::core::fixed
{

// The original's two tables: a quarter of the sine in 256 steps (and two more entries), the arctangent of 0 to 1 in
// 256 steps (and one more). The entries are unsigned.
struct TrigTables
{
    static constexpr int32_t kSineEntries = 258;
    static constexpr int32_t kArctangentEntries = 257;

    std::span<const uint16_t, kSineEntries> sine;
    std::span<const uint16_t, kArctangentEntries> arctangent;
};

inline constexpr int32_t kQuarterTurn = 0x1000;
inline constexpr int32_t kHalfTurn = 0x2000;
inline constexpr int32_t kOne14 = 0x4000;

// A 32-bit result with the fault of the division that made it.
struct Quotient
{
    int32_t value;
    x86::DivisionFault fault;

    constexpr bool faulted() const
    {
        return fault != x86::DivisionFault::None;
    }
};

// The sine of an angle, 1.14: a table entry and the next one interpolated by the angle's low 4 bits.
constexpr int32_t sine(const TrigTables& tables, int32_t angle)
{
    const int32_t a = static_cast<int16_t>(angle); // the original takes the angle's low 16 bits, sign-extended

    // The second and fourth quarters mirror the first: 0x2000 - a.
    const int32_t inQuarter = (a & kQuarterTurn) != 0 ? x86::sub(int32_t{kHalfTurn}, a) : a;
    const int32_t index = (inQuarter & 0x1FF0) >> 4;
    const uint32_t first = tables.sine[static_cast<size_t>(index)];
    const uint32_t next = tables.sine[static_cast<size_t>(index) + 1];
    const uint32_t step = x86::shr(x86::mul(x86::sub(next, first), static_cast<uint32_t>(inQuarter & 0xF)), 4);
    const int32_t value = static_cast<int32_t>(x86::add(first, step));

    // The second half of the turn: the value negated.
    return (angle & kHalfTurn) != 0 ? x86::neg(value) : value;
}

// The cosine: the sine of the angle plus a quarter turn, the sum in 16 bits.
constexpr int32_t cosine(const TrigTables& tables, int32_t angle)
{
    const uint32_t low = x86::add(static_cast<uint16_t>(angle), uint16_t{kQuarterTurn});

    return sine(tables, static_cast<int32_t>((static_cast<uint32_t>(angle) & 0xFFFF0000u) | low));
}

// The angle of the point (x, y) from the x axis: atan2(y, x) as a 16-bit angle, sign-extended; 0 for (0, 0). Only the
// low 16 bits of each coordinate count; -32768 is taken as -32767.
constexpr int32_t arctangent(const TrigTables& tables, int32_t y, int32_t x)
{
    int16_t along = static_cast<int16_t>(y);
    int16_t across = static_cast<int16_t>(x);
    uint32_t octant = 0;

    if (along < 0)
    {
        along = static_cast<int16_t>(-(along == -32768 ? -32767 : along));
        octant |= 0x10;
    }

    if (across < 0)
    {
        across = static_cast<int16_t>(-(across == -32768 ? -32767 : across));
        octant |= 0x08;
    }

    int16_t angle = 0;

    if (along == across)
    {
        if (along == 0)
        {
            return 0;
        }

        angle = 0x800; // 45 degrees, no table
    }
    else
    {
        if (along > across)
        {
            const int16_t smaller = across;

            across = along;
            along = smaller;
            octant |= 0x04;
        }

        // The ratio as a 16-bit fraction (never 1: along < across); its high byte picks the entry, its low byte
        // interpolates with only the low byte of the entries' difference.
        const x86::Division<uint16_t> ratio =
            x86::div(static_cast<uint32_t>(static_cast<uint16_t>(along)) << 16, static_cast<uint16_t>(across));
        const uint32_t entry = ratio.quotient >> 8;
        const uint32_t fraction = ratio.quotient & 0xFFu;
        const uint16_t first = tables.arctangent[entry];
        const uint16_t next = tables.arctangent[entry + 1];
        const uint32_t difference = x86::sub(next, first) & 0xFFu;

        angle = static_cast<int16_t>(x86::add(static_cast<uint16_t>((difference * fraction) >> 8), first));
    }

    switch (octant)
    {
    case 0x04:
        angle = x86::sub(int16_t{kQuarterTurn}, angle);
        break;
    case 0x08:
        angle = x86::sub(int16_t{kHalfTurn}, angle);
        break;
    case 0x0C:
        angle = x86::add(angle, int16_t{kQuarterTurn});
        break;
    case 0x10:
        angle = x86::neg(angle);
        break;
    case 0x14:
        angle = x86::sub(angle, int16_t{kQuarterTurn});
        break;
    case 0x18:
        angle = x86::sub(angle, int16_t{kHalfTurn});
        break;
    case 0x1C:
        angle = x86::neg(x86::add(angle, int16_t{kQuarterTurn}));
        break;
    default:
        break;
    }

    return angle;
}

// (a * b) >> 14 and >> 12: the low 32 bits of the product, shifted arithmetically.
constexpr int32_t mulShift14(int32_t a, int32_t b)
{
    return x86::sar(x86::mul(a, b), 14);
}

constexpr int32_t mulShift12(int32_t a, int32_t b)
{
    return x86::sar(x86::mul(a, b), 12);
}

// (a * b) >> 14 of the whole 64-bit product, its low 32 bits.
constexpr int32_t mulShift14Wide(int32_t a, int32_t b)
{
    const int64_t product = x86::mulWide(a, b);

    return static_cast<int32_t>(x86::shrd(x86::low32(product), x86::high32(product), 14));
}

// (a << 14) / b and (a << 12) / b into 16 bits: the low 32 bits of the shifted a divided by b's low 16 bits, the
// 16-bit quotient sign-extended.
constexpr Quotient divShift14Short(int32_t a, int32_t b)
{
    const x86::Division<int16_t> q = x86::idiv(x86::shl(a, 14), static_cast<int16_t>(b));

    return {q.quotient, q.fault};
}

constexpr Quotient divShift12Short(int32_t a, int32_t b)
{
    const x86::Division<int16_t> q = x86::idiv(x86::shl(a, 12), static_cast<int16_t>(b));

    return {q.quotient, q.fault};
}

// (a << 14) / b with the whole 64-bit dividend: b a 16-bit value (sign-extended) or a 32-bit one.
constexpr Quotient divShift14Wide(int32_t a, int32_t b)
{
    const x86::Division<int32_t> q = x86::idiv(static_cast<int64_t>(a) * kOne14, b);

    return {q.quotient, q.fault};
}

constexpr Quotient divShift14WideShortDivisor(int32_t a, int32_t b)
{
    return divShift14Wide(a, static_cast<int16_t>(b));
}

// a * b / c in 16 bits: the low 16 bits of each, a 32-bit product, a 16-bit quotient sign-extended.
constexpr Quotient mulDivShort(int32_t a, int32_t b, int32_t c)
{
    const int32_t product = static_cast<int32_t>(static_cast<int16_t>(a)) * static_cast<int16_t>(b);
    const x86::Division<int16_t> q = x86::idiv(product, static_cast<int16_t>(c));

    return {q.quotient, q.fault};
}

// a * b / c with the whole 64-bit product.
constexpr Quotient mulDiv(int32_t a, int32_t b, int32_t c)
{
    const x86::Division<int32_t> q = x86::idiv(x86::mulWide(a, b), c);

    return {q.quotient, q.fault};
}

namespace detail
{
// The magnitude as the original takes it: neg, so the most negative value stays itself.
constexpr int32_t magnitude(int32_t value)
{
    return value < 0 ? x86::neg(value) : value;
}

// value / 3 with edx cleared first: the value's bits as an unsigned dividend, divided signed.
constexpr int32_t third(int32_t value)
{
    return x86::idiv(static_cast<int64_t>(static_cast<uint32_t>(value)), int32_t{3}).quotient;
}
} // namespace detail

// The length of (a, b) without a root: the longer + the shorter / 3.
constexpr int32_t approxLength2(int32_t a, int32_t b)
{
    int32_t shorter = detail::magnitude(a);
    int32_t longer = detail::magnitude(b);

    if (longer < shorter)
    {
        const int32_t t = longer;

        longer = shorter;
        shorter = t;
    }

    return x86::add(detail::third(shorter), longer);
}

// The length of (a, b, c) without a root: the longest + the middle / 3 + the shortest / 4.
constexpr int32_t approxLength3(int32_t a, int32_t b, int32_t c)
{
    int32_t middle = detail::magnitude(a);
    int32_t longest = detail::magnitude(b);
    int32_t shortest = detail::magnitude(c);

    if (longest < middle)
    {
        const int32_t t = longest;

        longest = middle;
        middle = t;
    }

    if (middle < shortest)
    {
        const int32_t t = shortest;

        shortest = middle;
        middle = t;

        if (longest < middle)
        {
            const int32_t u = longest;

            longest = middle;
            middle = u;
        }
    }

    const int32_t rest = x86::add(static_cast<int32_t>(x86::shr(shortest, 2)), longest);

    return x86::add(detail::third(middle), rest);
}

// The integer square root by Newton's steps from 2^(bsr/2), the original's way to stop included: when a step
// changes the guess by 0, or by 1 in the low 16 bits. The result is the guess's low 16 bits.
constexpr uint32_t squareRoot(uint32_t value)
{
    if (value == 0)
    {
        return 0;
    }

    int32_t top = 31;

    while ((value >> top) == 0)
    {
        --top;
    }

    uint32_t guess = 1u << (top >> 1);

    for (;;)
    {
        const uint32_t quotient = value / guess;

        guess = x86::add(guess, quotient) >> 1;

        const uint32_t change = x86::sub(quotient, guess);

        if (change == 0 || (change & 0xFFFFu) == 1)
        {
            break;
        }
    }

    return guess & 0xFFFFu;
}

// The length of (a, b): the root of a * a + b * b (32 bits, wrapping).
constexpr uint32_t length2(int32_t a, int32_t b)
{
    return squareRoot(static_cast<uint32_t>(x86::add(x86::mul(a, a), x86::mul(b, b))));
}

// A vector of three 16-bit components, as the original keeps positions and directions.
struct Vector3s
{
    int16_t x;
    int16_t y;
    int16_t z;
};

// The length: the root of the sum of squares (32 bits, wrapping).
constexpr uint32_t length(const Vector3s& v)
{
    const int32_t sum = x86::add(x86::add(x86::mul(int32_t{v.x}, int32_t{v.x}), x86::mul(int32_t{v.y}, int32_t{v.y})),
                                 x86::mul(int32_t{v.z}, int32_t{v.z}));

    return squareRoot(static_cast<uint32_t>(sum));
}

// (a . b) >> 14: the dot product of two 1.14 vectors.
constexpr int32_t dot14(const Vector3s& a, const Vector3s& b)
{
    const int32_t sum = x86::add(x86::add(x86::mul(int32_t{a.x}, int32_t{b.x}), x86::mul(int32_t{a.y}, int32_t{b.y})),
                                 x86::mul(int32_t{a.z}, int32_t{b.z}));

    return x86::sar(sum, 14);
}

// Scales v to the length 0x4000 and returns its length before. The largest magnitude is first brought into
// 0x2000..0x3FFF by a shift (the components shifted with it, in 16 bits), then each component is divided by the
// length of the shifted vector. The magnitudes are compared as signed 16-bit values, so -32768's reads as negative.
// When the largest is not positive the vector becomes (0x4000, y, z) and the result is that largest magnitude's 16
// bits (0, or 0x8000 when every component is -32768).
constexpr uint32_t normalize(Vector3s& v)
{
    int16_t largest = v.x < 0 ? x86::neg(v.x) : v.x;
    const int16_t my = v.y < 0 ? x86::neg(v.y) : v.y;

    if (largest < my)
    {
        largest = my;
    }

    const int16_t mz = v.z < 0 ? x86::neg(v.z) : v.z;

    if (largest < mz)
    {
        largest = mz;
    }

    if (largest <= 0)
    {
        v.x = static_cast<int16_t>(kOne14);
        return static_cast<uint16_t>(largest);
    }

    int32_t shift = 0;

    if (largest >= 0x4000)
    {
        v.x = x86::sar(v.x, 1);
        v.y = x86::sar(v.y, 1);
        v.z = x86::sar(v.z, 1);
        shift = -1;
    }
    else if (largest < 0x2000)
    {
        do
        {
            ++shift;
            largest = x86::shl(largest, 1);
        } while (largest < 0x2000);

        v.x = x86::shl(v.x, shift);
        v.y = x86::shl(v.y, shift);
        v.z = x86::shl(v.z, shift);
    }

    const uint32_t scaled = length(v);
    const int16_t divisor = static_cast<int16_t>(scaled);

    v.x = x86::idiv(x86::mul(int32_t{v.x}, int32_t{kOne14}), divisor).quotient;
    v.y = x86::idiv(x86::mul(int32_t{v.y}, int32_t{kOne14}), divisor).quotient;
    v.z = x86::idiv(x86::mul(int32_t{v.z}, int32_t{kOne14}), divisor).quotient;

    if (shift < 0)
    {
        return scaled << 1;
    }

    return scaled >> shift;
}

// The index of the lowest and of the highest set bit; -1 for 0 (bsf, bsr).
constexpr int32_t lowestSetBit(uint32_t value)
{
    if (value == 0)
    {
        return -1;
    }

    int32_t index = 0;

    while ((value & 1u) == 0)
    {
        value >>= 1;
        ++index;
    }

    return index;
}

constexpr int32_t highestSetBit(uint32_t value)
{
    if (value == 0)
    {
        return -1;
    }

    int32_t index = 31;

    while ((value >> index) == 0)
    {
        --index;
    }

    return index;
}

// The value at `x` of a table of `count` pairs (x, value), the x rising (the original's table lookup: the engine's
// sound, the needles, the joystick's throttle): the first value at or below the first x, the last at or above the last
// x, else the straight line between the pairs around x (the pair below found by halves), the product and the quotient
// in 32 bits, the sum in 16. Two pairs with the same x around x divide by 0: the original faults; here the lower value.
constexpr int16_t tableValue(const int16_t* pairs, int32_t count, int16_t x)
{
    if (x <= pairs[0])
    {
        return pairs[1];
    }

    if (pairs[2 * count - 2] <= x)
    {
        return pairs[2 * count - 1];
    }

    int32_t below = 0;

    if (count > 2)
    {
        int32_t low = 0;
        int32_t high = count - 1;

        while (low < high)
        {
            const int32_t middle = (low + high) >> 1;

            if (pairs[2 * middle] < x)
            {
                low = middle + 1;
            }
            else
            {
                high = middle;
            }
        }

        below = low - 1;
    }

    const int16_t* pair = pairs + 2 * below;
    const int32_t rise = x86::mul(int32_t{pair[3]} - pair[1], int32_t{static_cast<int16_t>(x - pair[0])});
    const x86::Division<int32_t> step = x86::idiv<int32_t>(rise, int32_t{pair[2]} - pair[0]);

    if (step.faulted())
    {
        return pair[1];
    }

    return static_cast<int16_t>(step.quotient + pair[1]);
}

} // namespace reborn::core::fixed
