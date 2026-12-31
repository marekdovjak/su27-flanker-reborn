// The x86 integer layer of core (src/core/X86.h) at its limits; every platform.
#include "core/X86.h"

#include "unit/Test.h"

#include <cstdint>
#include <limits>

using namespace reborn::core;
using namespace reborn::core::x86;

namespace
{
constexpr int32_t kMin32 = std::numeric_limits<int32_t>::min();
constexpr int32_t kMax32 = std::numeric_limits<int32_t>::max();
constexpr int64_t kMin64 = std::numeric_limits<int64_t>::min();
constexpr int64_t kMax64 = std::numeric_limits<int64_t>::max();
} // namespace

// The layer is constexpr: the same results at compile time.
static_assert(add(kMax32, 1) == kMin32);
static_assert(shl<int8_t>(1, 8) == 0);
static_assert(idiv<int32_t>(kMin32, -1).fault == DivisionFault::QuotientTooLarge);

TEST_CASE("x86: add, sub and neg wrap at the register's width")
{
    CHECK(add(kMax32, 1) == kMin32);
    CHECK(sub(kMin32, 1) == kMax32);
    CHECK(add(kMin32, kMin32) == 0);
    CHECK(neg(kMin32) == kMin32);
    CHECK(neg(int32_t{1}) == -1);
    CHECK(add(uint32_t{0xFFFFFFFFu}, uint32_t{1}) == 0u);
    CHECK(sub(uint32_t{0}, uint32_t{1}) == 0xFFFFFFFFu);

    CHECK(add(int16_t{32767}, int16_t{1}) == -32768);
    CHECK(sub(int16_t{-32768}, int16_t{1}) == 32767);
    CHECK(neg(int16_t{-32768}) == -32768);
    CHECK(add(int8_t{127}, int8_t{1}) == -128);
    CHECK(neg(int8_t{-128}) == -128);
    CHECK(add(uint8_t{255}, uint8_t{1}) == 0);
    CHECK(add(uint16_t{65535}, uint16_t{2}) == 1);

    CHECK(add(kMax64, int64_t{1}) == kMin64);
    CHECK(sub(kMin64, int64_t{1}) == kMax64);
    CHECK(neg(kMin64) == kMin64);
    CHECK(add(~uint64_t{0}, uint64_t{1}) == 0u);
}

TEST_CASE("x86: mul keeps the low half of the product")
{
    CHECK(mul(int32_t{0x10000}, int32_t{0x10000}) == 0);
    CHECK(mul(kMax32, kMax32) == 1);
    CHECK(mul(kMin32, -1) == kMin32);
    CHECK(mul(kMin32, kMin32) == 0);
    CHECK(mul(int32_t{-3}, int32_t{7}) == -21);
    CHECK(mul(uint32_t{0xFFFFFFFFu}, uint32_t{0xFFFFFFFFu}) == 1u);

    // 16-bit operands are promoted to int by C++: 65535 * 65535 would overflow int without the layer.
    CHECK(mul(uint16_t{65535}, uint16_t{65535}) == 1);
    CHECK(mul(int16_t{-32768}, int16_t{-1}) == -32768);
    CHECK(mul(int16_t{181}, int16_t{181}) == static_cast<int16_t>(32761));
    CHECK(mul(int16_t{256}, int16_t{256}) == 0);
    CHECK(mul(uint8_t{255}, uint8_t{255}) == 1);
    CHECK(mul(int8_t{-128}, int8_t{-1}) == -128);
    CHECK(mul(kMin64, int64_t{-1}) == kMin64);
    CHECK(mul(kMax64, kMax64) == 1);
}

TEST_CASE("x86: imul and mul give the whole 64-bit product")
{
    CHECK(mulWide(kMin32, kMin32) == (int64_t{1} << 62));
    CHECK(mulWide(kMin32, kMax32) == -(int64_t{1} << 62) + (int64_t{1} << 31));
    CHECK(mulWide(-1, -1) == 1);
    CHECK(mulWide(kMin32, -1) == (int64_t{1} << 31));
    CHECK(mulWideUnsigned(0xFFFFFFFFu, 0xFFFFFFFFu) == 0xFFFFFFFE00000001ull);

    const int64_t product = mulWide(-2, 3);

    CHECK(low32(product) == 0xFFFFFFFAu);
    CHECK(high32(product) == 0xFFFFFFFFu);
    CHECK(join64(high32(product), low32(product)) == -6);
    CHECK(join64(0x80000000u, 0u) == kMin64);
    CHECK(join64(0x7FFFFFFFu, 0xFFFFFFFFu) == kMax64);
}

TEST_CASE("x86: 32-bit shifts take the count's low 5 bits")
{
    CHECK(shl(int32_t{1}, 0) == 1);
    CHECK(shl(int32_t{1}, 31) == kMin32);
    CHECK(shl(int32_t{1}, 32) == 1); // the count masked to 0
    CHECK(shl(int32_t{1}, 33) == 2);
    CHECK(shl(int32_t{1}, -1) == kMin32); // -1 masked to 31
    CHECK(shl(int32_t{1}, 255) == kMin32);
    CHECK(shl(int32_t{-1}, 4) == -16);

    CHECK(shr(kMin32, 31) == 1);
    CHECK(shr(int32_t{-1}, 1) == kMax32);
    CHECK(shr(uint32_t{0x80000000u}, 32) == 0x80000000u);
    CHECK(shr(uint32_t{0x80000000u}, 63) == 1u);

    CHECK(sar(kMin32, 31) == -1);
    CHECK(sar(kMin32, 1) == -(int32_t{1} << 30));
    CHECK(sar(int32_t{-1}, 32) == -1);
    CHECK(sar(int32_t{-7}, 1) == -4); // rounds toward minus infinity, unlike division
    CHECK(sar(uint32_t{0x80000000u}, 4) == 0xF8000000u);
    CHECK(sar(kMax32, 30) == 1);

    CHECK(rol(uint32_t{0x80000001u}, 1) == 3u);
    CHECK(rol(uint32_t{0x80000001u}, 33) == 3u);
    CHECK(rol(uint32_t{0x12345678u}, 32) == 0x12345678u);
    CHECK(ror(uint32_t{1u}, 1) == 0x80000000u);
    CHECK(ror(int32_t{1}, 31) == 2);
}

TEST_CASE("x86: 8 and 16-bit shifts mask the count to 5 bits, not to the width")
{
    // shl al, 8..31 empties the register; 32 is a count of 0.
    CHECK(shl(uint8_t{1}, 7) == 0x80);
    CHECK(shl(uint8_t{1}, 8) == 0);
    CHECK(shl(uint8_t{0xFF}, 31) == 0);
    CHECK(shl(uint8_t{1}, 32) == 1);
    CHECK(shl(int8_t{1}, 7) == -128);
    CHECK(shr(int8_t{-128}, 7) == 1);
    CHECK(shr(uint8_t{0x80}, 9) == 0);
    CHECK(sar(int8_t{-128}, 7) == -1);
    CHECK(sar(int8_t{-128}, 8) == -1);
    CHECK(sar(int8_t{-128}, 31) == -1);
    CHECK(sar(int8_t{64}, 8) == 0);
    CHECK(sar(uint8_t{0x80}, 9) == 0xFF);
    CHECK(sar(int8_t{-128}, 32) == -128);

    CHECK(shl(int16_t{1}, 15) == -32768);
    CHECK(shl(int16_t{1}, 16) == 0);
    CHECK(shl(uint16_t{0xFFFF}, 20) == 0);
    CHECK(shr(uint16_t{0x8000}, 15) == 1);
    CHECK(shr(int16_t{-1}, 16) == 0);
    CHECK(sar(int16_t{-32768}, 16) == -1);
    CHECK(sar(int16_t{0x4000}, 20) == 0);
    CHECK(sar(uint16_t{0x8000}, 15) == 0xFFFF);

    // Rotates: the masked count taken modulo the width.
    CHECK(rol(uint8_t{0x81}, 1) == 0x03);
    CHECK(rol(uint8_t{0x81}, 9) == 0x03);
    CHECK(rol(uint8_t{0x81}, 8) == 0x81);
    CHECK(ror(uint8_t{0x01}, 1) == 0x80);
    CHECK(ror(int8_t{1}, 1) == -128);
    CHECK(rol(uint16_t{0x8001}, 17) == 0x0003);
    CHECK(ror(uint16_t{0x0001}, 31) == 0x0002);
}

TEST_CASE("x86: shld and shrd")
{
    CHECK(shrd(0x00000000u, 0x00000001u, 1) == 0x80000000u);
    CHECK(shrd(0x12345678u, 0x9ABCDEF0u, 0) == 0x12345678u);
    CHECK(shrd(0x12345678u, 0x9ABCDEF0u, 32) == 0x12345678u); // the count masked to 0
    CHECK(shrd(0x12345678u, 0x9ABCDEF0u, 8) == 0xF0123456u);
    CHECK(shrd(0x12345678u, 0x9ABCDEF0u, 31) == 0x3579BDE0u);
    CHECK(shld(0x80000000u, 0x80000000u, 1) == 1u);
    CHECK(shld(0x12345678u, 0x9ABCDEF0u, 8) == 0x3456789Au);
    CHECK(shld(0x12345678u, 0x9ABCDEF0u, 33) == 0x2468ACF1u);

    // A product in 16.16 fixed point: imul, then shrd eax, edx, 16. 1.5 * -1.0 = -1.5.
    const int64_t product = mulWide(0x00018000, static_cast<int32_t>(0xFFFF0000u));

    CHECK(shrd(low32(product), high32(product), 16) == 0xFFFE8000u);
}

TEST_CASE("x86: idiv truncates toward zero, the remainder has the dividend's sign")
{
    auto check = [](int64_t dividend, int32_t divisor, int32_t quotient, int32_t remainder)
    {
        const Division<int32_t> result = idiv(dividend, divisor);

        CHECK(result.fault == DivisionFault::None);
        CHECK(result.quotient == quotient);
        CHECK(result.remainder == remainder);
    };

    check(7, 2, 3, 1);
    check(-7, 2, -3, -1);
    check(7, -2, -3, 1);
    check(-7, -2, 3, -1);
    check(0, -1, 0, 0);
    check(kMax32, -1, -kMax32, 0);
    check(kMin32, 1, kMin32, 0);
    check(kMax32, 1, kMax32, 0);
    check(-(int64_t{1} << 32), 2, kMin32, 0);
    check(mulWide(kMax32, kMax32) + kMax32 - 1, kMax32, kMax32, kMax32 - 1); // the largest dividend for kMax32
}

TEST_CASE("x86: idiv's faults")
{
    auto fault = [](int64_t dividend, int32_t divisor) { return idiv(dividend, divisor).fault; };

    CHECK(fault(1, 0) == DivisionFault::DivideByZero);
    CHECK(fault(0, 0) == DivisionFault::DivideByZero);
    CHECK(fault(kMin32, -1) == DivisionFault::QuotientTooLarge);
    CHECK(fault(int64_t{1} << 31, 1) == DivisionFault::QuotientTooLarge);
    CHECK(fault(-(int64_t{1} << 31) - 1, 1) == DivisionFault::QuotientTooLarge);
    CHECK(fault(int64_t{1} << 32, 2) == DivisionFault::QuotientTooLarge);
    CHECK(fault(int64_t{1} << 32, -1) == DivisionFault::QuotientTooLarge);
    CHECK(fault(-(int64_t{1} << 32), -1) == DivisionFault::QuotientTooLarge);
    CHECK(fault(kMin64, -1) == DivisionFault::QuotientTooLarge);
    CHECK(fault(kMin64, 1) == DivisionFault::QuotientTooLarge);
    CHECK(fault(kMin64, kMin32) == DivisionFault::QuotientTooLarge); // 2^32
    CHECK(fault(kMax64, kMax32) == DivisionFault::QuotientTooLarge);

    const Division<int32_t> faulted = idiv(int64_t{5}, int32_t{0});

    CHECK(faulted.faulted());
    CHECK(faulted.quotient == 0);
    CHECK(faulted.remainder == 0);
}

TEST_CASE("x86: 8 and 16-bit idiv")
{
    CHECK(idiv(int32_t{-32768}, int16_t{-1}).fault == DivisionFault::QuotientTooLarge);
    CHECK(idiv(int32_t{0x10000}, int16_t{2}).fault == DivisionFault::QuotientTooLarge);
    CHECK(idiv(int32_t{0xFFFF}, int16_t{2}).quotient == 32767);
    CHECK(idiv(int32_t{0xFFFF}, int16_t{2}).remainder == 1);
    CHECK(idiv(int32_t{-65536}, int16_t{2}).quotient == -32768);
    CHECK(idiv(int32_t{-65538}, int16_t{2}).fault == DivisionFault::QuotientTooLarge);
    CHECK(idiv(int32_t{100}, int16_t{0}).fault == DivisionFault::DivideByZero);

    CHECK(idiv(int16_t{-128}, int8_t{-1}).fault == DivisionFault::QuotientTooLarge);
    CHECK(idiv(int16_t{-128}, int8_t{1}).quotient == -128);
    CHECK(idiv(int16_t{-100}, int8_t{7}).quotient == -14);
    CHECK(idiv(int16_t{-100}, int8_t{7}).remainder == -2);
    CHECK(idiv(int16_t{256}, int8_t{2}).fault == DivisionFault::QuotientTooLarge);
}

TEST_CASE("x86: div, unsigned")
{
    CHECK(div(uint64_t{0xFFFFFFFFu}, uint32_t{1}).quotient == 0xFFFFFFFFu);
    CHECK(div(uint64_t{0x100000000ull}, uint32_t{1}).fault == DivisionFault::QuotientTooLarge);
    CHECK(div(~uint64_t{0}, uint32_t{0xFFFFFFFFu}).fault == DivisionFault::QuotientTooLarge);

    const Division<uint32_t> largest = div(uint64_t{0xFFFFFFFEFFFFFFFFull}, uint32_t{0xFFFFFFFFu});

    CHECK(largest.fault == DivisionFault::None);
    CHECK(largest.quotient == 0xFFFFFFFFu);
    CHECK(largest.remainder == 0xFFFFFFFEu);
    CHECK(div(uint64_t{7}, uint32_t{0}).fault == DivisionFault::DivideByZero);

    CHECK(div(uint32_t{0xFFFF0000u}, uint16_t{0xFFFF}).fault == DivisionFault::QuotientTooLarge);
    CHECK(div(uint32_t{0xFFFEFFFFu}, uint16_t{0xFFFF}).quotient == 0xFFFF);
    CHECK(div(uint16_t{0xFFFF}, uint8_t{0xFF}).fault == DivisionFault::QuotientTooLarge);
    CHECK(div(uint16_t{0xFEFF}, uint8_t{0xFF}).quotient == 0xFF);
    CHECK(div(uint16_t{0xFEFF}, uint8_t{0xFF}).remainder == 0xFE);
    CHECK(div(uint16_t{1}, uint8_t{0}).fault == DivisionFault::DivideByZero);
}
