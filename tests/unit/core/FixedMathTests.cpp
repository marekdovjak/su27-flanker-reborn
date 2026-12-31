// core's fixed-point math (src/core/FixedMath.h) at its limits and on tables made here; every platform. The original's
// own tables and routines: FixedMathOriginalTests.cpp (Windows x86, with the game).
#include "core/FixedMath.h"

#include "unit/Test.h"

#include <array>
#include <cstdint>
#include <limits>

using namespace reborn::core;
using namespace reborn::core::fixed;
using reborn::core::x86::DivisionFault;

namespace
{
constexpr int32_t kMin32 = std::numeric_limits<int32_t>::min();
constexpr int32_t kMax32 = std::numeric_limits<int32_t>::max();

// Straight lines in place of the original's tables: sine 64 per entry (so 4 per angle step), arctangent 8 per
// entry (45 degrees at the end).
constexpr std::array<uint16_t, TrigTables::kSineEntries> linearSine()
{
    std::array<uint16_t, TrigTables::kSineEntries> table{};

    for (size_t i = 0; i < table.size(); ++i)
    {
        table[i] = static_cast<uint16_t>(i < 256 ? i * 64 : 0x4000);
    }

    return table;
}

constexpr std::array<uint16_t, TrigTables::kArctangentEntries> linearArctangent()
{
    std::array<uint16_t, TrigTables::kArctangentEntries> table{};

    for (size_t i = 0; i < table.size(); ++i)
    {
        table[i] = static_cast<uint16_t>(i * 8);
    }

    return table;
}

constexpr std::array<uint16_t, TrigTables::kSineEntries> kSine = linearSine();
constexpr std::array<uint16_t, TrigTables::kArctangentEntries> kArctangent = linearArctangent();
constexpr TrigTables kTables{kSine, kArctangent};

bool same(const Vector3s& a, const Vector3s& b)
{
    return a.x == b.x && a.y == b.y && a.z == b.z;
}
} // namespace

static_assert(sine(kTables, 0x400) == 0x1000);
static_assert(arctangent(kTables, 100, 100) == 0x800);
static_assert(squareRoot(25) == 5);

TEST_CASE("fixed: sine and cosine interpolate the table, by quarters and halves of the turn")
{
    CHECK(sine(kTables, 0) == 0);
    CHECK(sine(kTables, 1) == 4); // between entries: the low 4 bits
    CHECK(sine(kTables, 0x123) == 4 * 0x123);
    CHECK(sine(kTables, 0x1000) == 0x4000);
    CHECK(sine(kTables, 0x1000 + 0x123) == 4 * (0x1000 - 0x123)); // the second quarter mirrors the first
    CHECK(sine(kTables, 0x2000) == 0);
    CHECK(sine(kTables, 0x2000 + 0x123) == -4 * 0x123); // the second half negated
    CHECK(sine(kTables, 0x3000) == -0x4000);
    CHECK(sine(kTables, -0x123) == -4 * 0x123);
    CHECK(sine(kTables, 0x4000 + 0x123) == sine(kTables, 0x123)); // only the low 14 bits
    CHECK(sine(kTables, 0x12340123) == sine(kTables, 0x0123));    // and only the low 16 bits are read

    CHECK(cosine(kTables, 0) == 0x4000);
    CHECK(cosine(kTables, 0x1000) == 0);
    CHECK(cosine(kTables, 0x2000) == -0x4000);
    CHECK(cosine(kTables, 0x123) == sine(kTables, 0x1123));
    CHECK(cosine(kTables, 0xF000) == 0); // the sum wraps in 16 bits
}

TEST_CASE("fixed: arctangent by octants, the table's low byte only between entries")
{
    CHECK(arctangent(kTables, 0, 0) == 0);
    CHECK(arctangent(kTables, 0, 100) == 0);
    CHECK(arctangent(kTables, 100, 100) == 0x800);
    CHECK(arctangent(kTables, 100, 0) == 0x1000);
    CHECK(arctangent(kTables, 100, -100) == 0x1800);
    CHECK(arctangent(kTables, 0, -100) == 0x2000);
    CHECK(arctangent(kTables, -100, -100) == -0x1800);
    CHECK(arctangent(kTables, -100, 0) == -0x1000);
    CHECK(arctangent(kTables, -100, 100) == -0x800);
    CHECK(arctangent(kTables, 1, 2) == 0x400);     // the ratio 0x8000: entry 128
    CHECK(arctangent(kTables, 2, 1) == 0xC00);     // swapped: a quarter minus
    CHECK(arctangent(kTables, -1, -2) == -0x1C00); // both negative, not swapped
    CHECK(arctangent(kTables, -32768, 0) == -0x1000);
    CHECK(arctangent(kTables, 0x10000 + 1, 2) == 0x400); // only the low 16 bits

    // Between two entries only the low byte of their difference counts.
    std::array<uint16_t, TrigTables::kArctangentEntries> steep = kArctangent;

    steep[1] = 0x123;

    const TrigTables tables{kSine, steep};

    CHECK(arctangent(tables, 1, 512) == (0x23 * 0x80) >> 8); // the ratio 0x80: entry 0, halfway
}

TEST_CASE("fixed: products shifted by 14 and 12")
{
    CHECK(mulShift14(0x4000, 0x4000) == 0x4000);
    CHECK(mulShift14(-0x4000, 0x4000) == -0x4000);
    CHECK(mulShift14(-1, 1) == -1);           // arithmetic shift: toward minus infinity
    CHECK(mulShift14(0x10000, 0x10000) == 0); // the low 32 bits of the product only
    CHECK(mulShift12(3, 0x1000) == 3);

    CHECK(mulShift14Wide(0x10000, 0x10000) == 0x40000);
    CHECK(mulShift14Wide(kMax32, kMax32) == -0x40000); // (2^62 - 2^32 + 1) >> 14, its low 32 bits
    CHECK(mulShift14Wide(-1, 1) == -1);
}

TEST_CASE("fixed: quotients shifted by 14 and 12, with the CPU's faults")
{
    CHECK(divShift14Short(1, 2).value == 0x2000);
    CHECK(divShift14Short(1, 0x10002).value == 0x2000);                    // the divisor's low 16 bits
    CHECK(divShift14Short(0x40000, 0x4000).value == 0);                    // the dividend's low 32 bits: 2^32 is 0
    CHECK(divShift14Short(2, 1).fault == DivisionFault::QuotientTooLarge); // 0x8000 is not a 16-bit quotient
    CHECK(divShift14Short(1, 0).fault == DivisionFault::DivideByZero);
    CHECK(divShift14Short(-1, 2).value == -0x2000);
    CHECK(divShift12Short(1, 2).value == 0x800);
    CHECK(divShift12Short(8, 1).fault == DivisionFault::QuotientTooLarge);

    CHECK(divShift14Wide(0x10000, 0x4000).value == 0x10000);
    CHECK(divShift14Wide(0x20000, 1).fault == DivisionFault::QuotientTooLarge);
    CHECK(divShift14Wide(kMin32, -1).fault == DivisionFault::QuotientTooLarge);
    CHECK(divShift14Wide(5, 0).fault == DivisionFault::DivideByZero);
    CHECK(divShift14Wide(-3, 2).value == -0x6000);
    CHECK(divShift14WideShortDivisor(1, 0x10002).value == 0x2000);
    CHECK(divShift14WideShortDivisor(1, 0xFFFF).value == -0x4000); // 0xFFFF is -1
}

TEST_CASE("fixed: a * b / c in 16 and in 32 bits")
{
    CHECK(mulDivShort(100, 200, 50).value == 400);
    CHECK(mulDivShort(0x10064, 200, 50).value == 400); // each operand's low 16 bits
    CHECK(mulDivShort(32767, 32767, 1).fault == DivisionFault::QuotientTooLarge);
    CHECK(mulDivShort(-7, 3, 2).value == -10); // truncated toward zero
    CHECK(mulDivShort(1, 1, 0).fault == DivisionFault::DivideByZero);

    CHECK(mulDiv(kMax32, kMax32, kMax32).value == kMax32);
    CHECK(mulDiv(kMin32, -1, -1).value == kMin32);
    CHECK(mulDiv(kMin32, 1, -1).fault == DivisionFault::QuotientTooLarge);
    CHECK(mulDiv(3, 4, 0).fault == DivisionFault::DivideByZero);
    CHECK(mulDiv(0x10000, 0x10000, 0x10).value == 0x10000000);
}

TEST_CASE("fixed: lengths without a root")
{
    CHECK(approxLength2(3, 4) == 5);
    CHECK(approxLength2(-4, -3) == 5);
    CHECK(approxLength2(0, 0) == 0);
    CHECK(approxLength2(kMin32, 0) == 715827882); // -2^31 stays negative, its third taken as unsigned

    CHECK(approxLength3(30, 40, 120) == 120 + 40 / 3 + 30 / 4);
    CHECK(approxLength3(120, -30, 40) == 140);
    CHECK(approxLength3(1, 2, 3) == 3);
    CHECK(approxLength3(0, 0, 0) == 0);
}

TEST_CASE("fixed: the square root and the length of a vector")
{
    CHECK(squareRoot(0) == 0u);
    CHECK(squareRoot(1) == 1u);
    CHECK(squareRoot(2) == 1u);
    CHECK(squareRoot(3) == 2u); // Newton's last step rounds up here
    CHECK(squareRoot(15) == 3u);
    CHECK(squareRoot(25) == 5u);
    CHECK(squareRoot(1000000) == 1000u);
    CHECK(squareRoot(0xFFFFFFFFu) == 65535u);

    CHECK(length2(3, -4) == 5u);
    CHECK(length2(0x10000, 0) == 0u); // the square's low 32 bits: 2^32 is 0
    CHECK(length({3, 4, 0}) == 5u);
    CHECK(length({0, 0, 0}) == 0u);
    CHECK(length({-0x4000, 0, 0}) == 0x4000u);

    CHECK(dot14({0x4000, 0, 0}, {0x4000, 0, 0}) == 0x4000);
    CHECK(dot14({0x2000, 0x2000, 0x2000}, {0x4000, -0x4000, 0x4000}) == 0x2000);
    CHECK(dot14({-1, 0, 0}, {1, 0, 0}) == -1);
}

TEST_CASE("fixed: normalize scales to 0x4000 and returns the length before")
{
    Vector3s v{3, 4, 0};

    CHECK(normalize(v) == 5u);
    CHECK(same(v, {9830, 13107, 0}));

    v = {0x4000, 0, 0};
    CHECK(normalize(v) == 0x4000u);
    CHECK(same(v, {0x4000, 0, 0}));

    v = {0, 0, 0};
    CHECK(normalize(v) == 0u);
    CHECK(same(v, {0x4000, 0, 0})); // only x is set

    v = {-32768, 0, 0};
    CHECK(normalize(v) == 0u); // -32768's magnitude reads as negative: 0 is larger
    CHECK(same(v, {0x4000, 0, 0}));

    v = {-32768, -32768, -32768};
    CHECK(normalize(v) == 0x8000u);
    CHECK(same(v, {0x4000, -32768, -32768}));
}

TEST_CASE("fixed: the lowest and the highest set bit")
{
    CHECK(lowestSetBit(0) == -1);
    CHECK(lowestSetBit(8) == 3);
    CHECK(lowestSetBit(0x80000000u) == 31);
    CHECK(highestSetBit(0) == -1);
    CHECK(highestSetBit(1) == 0);
    CHECK(highestSetBit(0xFFFFFFFFu) == 31);
}
