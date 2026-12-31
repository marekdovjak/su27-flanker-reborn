// The x86 integer layer against the CPU itself (tests/unit/core/X86Cpu.asm): Windows x64 with MSVC only. Shifts of
// 8 and 16-bit registers over every value and count; 32-bit shifts, shld, shrd and every division on values chosen
// near the limits and at random. The division faults are caught as the CPU raises them (structured exceptions).
#include "core/X86.h"

#include <doctest/doctest.h>

#include <excpt.h>

#include <cstdint>
#include <limits>
#include <string>

using namespace reborn::core;
using namespace reborn::core::x86;

extern "C"
{
    uint32_t cpuShl8(uint32_t value, uint32_t count);
    uint32_t cpuShr8(uint32_t value, uint32_t count);
    uint32_t cpuSar8(uint32_t value, uint32_t count);
    uint32_t cpuRol8(uint32_t value, uint32_t count);
    uint32_t cpuRor8(uint32_t value, uint32_t count);
    uint32_t cpuShl16(uint32_t value, uint32_t count);
    uint32_t cpuShr16(uint32_t value, uint32_t count);
    uint32_t cpuSar16(uint32_t value, uint32_t count);
    uint32_t cpuRol16(uint32_t value, uint32_t count);
    uint32_t cpuRor16(uint32_t value, uint32_t count);
    uint32_t cpuShl32(uint32_t value, uint32_t count);
    uint32_t cpuShr32(uint32_t value, uint32_t count);
    uint32_t cpuSar32(uint32_t value, uint32_t count);
    uint32_t cpuRol32(uint32_t value, uint32_t count);
    uint32_t cpuRor32(uint32_t value, uint32_t count);
    uint32_t cpuShld(uint32_t dest, uint32_t source, uint32_t count);
    uint32_t cpuShrd(uint32_t dest, uint32_t source, uint32_t count);
    int32_t cpuIdiv32(int64_t dividend, int32_t divisor, int32_t* remainder);
    uint32_t cpuDiv32(uint64_t dividend, uint32_t divisor, uint32_t* remainder);
    int32_t cpuIdiv16(int32_t dividend, int32_t divisor, int32_t* remainder);
    uint32_t cpuDiv16(uint32_t dividend, uint32_t divisor, uint32_t* remainder);
    int32_t cpuIdiv8(int32_t dividend, int32_t divisor, int32_t* remainder);
    uint32_t cpuDiv8(uint32_t dividend, uint32_t divisor, uint32_t* remainder);
}

namespace
{
constexpr unsigned long kIntegerDivideByZero = 0xC0000094; // STATUS_INTEGER_DIVIDE_BY_ZERO
constexpr unsigned long kIntegerOverflow = 0xC0000095;     // STATUS_INTEGER_OVERFLOW

// A division by the CPU: the quotient and remainder, or the fault it raised.
struct CpuDivision
{
    int64_t quotient = 0;
    int64_t remainder = 0;
    DivisionFault fault = DivisionFault::None;
};

int divisionFilter(unsigned long code, unsigned long* caught)
{
    *caught = code;
    return code == kIntegerDivideByZero || code == kIntegerOverflow ? EXCEPTION_EXECUTE_HANDLER
                                                                    : EXCEPTION_CONTINUE_SEARCH;
}

enum class Kind
{
    Idiv32,
    Div32,
    Idiv16,
    Div16,
    Idiv8,
    Div8
};

// No C++ objects with destructors in here: __try needs a function without them.
unsigned long runDivision(Kind kind, uint64_t dividend, uint32_t divisor, int64_t* quotient, int64_t* remainder)
{
    unsigned long caught = 0;

    __try
    {
        switch (kind)
        {
        case Kind::Idiv32:
        {
            int32_t r = 0;

            *quotient = cpuIdiv32(static_cast<int64_t>(dividend), static_cast<int32_t>(divisor), &r);
            *remainder = r;

            break;
        }

        case Kind::Div32:
        {
            uint32_t r = 0;

            *quotient = cpuDiv32(dividend, divisor, &r);
            *remainder = r;

            break;
        }

        case Kind::Idiv16:
        {
            int32_t r = 0;

            *quotient = cpuIdiv16(static_cast<int32_t>(dividend), static_cast<int32_t>(divisor), &r);
            *remainder = r;

            break;
        }

        case Kind::Div16:
        {
            uint32_t r = 0;

            *quotient = cpuDiv16(static_cast<uint32_t>(dividend), divisor, &r);
            *remainder = r;

            break;
        }

        case Kind::Idiv8:
        {
            int32_t r = 0;

            *quotient = cpuIdiv8(static_cast<int32_t>(dividend), static_cast<int32_t>(divisor), &r);
            *remainder = r;

            break;
        }

        case Kind::Div8:
        {
            uint32_t r = 0;

            *quotient = cpuDiv8(static_cast<uint32_t>(dividend), divisor, &r);
            *remainder = r;

            break;
        }
        }
    }

    __except (divisionFilter(GetExceptionCode(), &caught))
    {
        return caught;
    }

    return 0;
}

CpuDivision cpuDivision(Kind kind, uint64_t dividend, uint32_t divisor)
{
    CpuDivision result;
    const unsigned long code = runDivision(kind, dividend, divisor, &result.quotient, &result.remainder);

    if (code == kIntegerDivideByZero)
    {
        result = {0, 0, DivisionFault::DivideByZero};
    }
    else if (code == kIntegerOverflow)
    {
        result = {0, 0, DivisionFault::QuotientTooLarge};
    }

    return result;
}

// xorshift64*: the test's own random numbers, the same at every run.
struct Random
{
    uint64_t state = 0x9E3779B97F4A7C15ull;

    uint64_t next()
    {
        state ^= state >> 12;
        state ^= state << 25;
        state ^= state >> 27;

        return state * 0x2545F4914F6CDD1Dull;
    }

    // Values near the limits more often than chance would give them: 0, +-1, powers of two and their neighbours,
    // the extremes, small numbers, numbers of a random width.
    uint64_t interesting()
    {
        const uint64_t r = next();
        const uint32_t shift = static_cast<uint32_t>(r >> 58);

        switch (r % 8)
        {
        case 0:
            return (uint64_t{1} << shift) + ((r >> 8) % 3) - 1;
        case 1:
            return ~((uint64_t{1} << shift) + ((r >> 8) % 3) - 1) + 1;
        case 2:
            return (r >> 8) % 17 - 8;
        case 3:
            return next() >> shift;
        case 4:
            return ~(next() >> shift) + 1;
        default:
            return next();
        }
    }
};

template <typename Layer, typename Cpu>
void checkShiftsExhaustively(const std::string& name, Layer layer, Cpu cpu, uint32_t values)
{
    int differences = 0;

    for (uint32_t value = 0; value < values; ++value)
    {
        for (uint32_t count = 0; count < 64; ++count)
        {
            const uint32_t expected = cpu(value, count);
            const uint32_t actual = layer(value, static_cast<int32_t>(count));

            if (expected != actual && ++differences <= 5)
            {
                FAIL_CHECK(name << "(" << value << ", " << count << "): CPU " << expected << ", layer " << actual);
            }
        }
    }

    CHECK_MESSAGE(differences == 0, name << ": " << differences << " differences");
}
} // namespace

TEST_CASE("x86 against the CPU: 8 and 16-bit shifts and rotates, every value and count 0..63")
{
    // The layer on signed and unsigned registers alike: the same bits.
    auto u8 = [](auto f) { return [f](uint32_t v, int32_t c) { return uint32_t{f(static_cast<uint8_t>(v), c)}; }; };
    auto s8 = [](auto f)
    { return [f](uint32_t v, int32_t c) { return uint32_t{static_cast<uint8_t>(f(static_cast<int8_t>(v), c))}; }; };
    auto u16 = [](auto f) { return [f](uint32_t v, int32_t c) { return uint32_t{f(static_cast<uint16_t>(v), c)}; }; };
    auto s16 = [](auto f)
    { return [f](uint32_t v, int32_t c) { return uint32_t{static_cast<uint16_t>(f(static_cast<int16_t>(v), c))}; }; };

    checkShiftsExhaustively("shl8", u8(shl<uint8_t>), cpuShl8, 256);
    checkShiftsExhaustively("shr8", u8(shr<uint8_t>), cpuShr8, 256);
    checkShiftsExhaustively("sar8", u8(sar<uint8_t>), cpuSar8, 256);
    checkShiftsExhaustively("rol8", u8(rol<uint8_t>), cpuRol8, 256);
    checkShiftsExhaustively("ror8", u8(ror<uint8_t>), cpuRor8, 256);
    checkShiftsExhaustively("shl8 signed", s8(shl<int8_t>), cpuShl8, 256);
    checkShiftsExhaustively("sar8 signed", s8(sar<int8_t>), cpuSar8, 256);
    checkShiftsExhaustively("shr8 signed", s8(shr<int8_t>), cpuShr8, 256);

    checkShiftsExhaustively("shl16", u16(shl<uint16_t>), cpuShl16, 65536);
    checkShiftsExhaustively("shr16", u16(shr<uint16_t>), cpuShr16, 65536);
    checkShiftsExhaustively("sar16", u16(sar<uint16_t>), cpuSar16, 65536);
    checkShiftsExhaustively("rol16", u16(rol<uint16_t>), cpuRol16, 65536);
    checkShiftsExhaustively("ror16", u16(ror<uint16_t>), cpuRor16, 65536);
    checkShiftsExhaustively("sar16 signed", s16(sar<int16_t>), cpuSar16, 65536);
}

TEST_CASE("x86 against the CPU: 32-bit shifts, rotates, shld and shrd")
{
    Random random;
    int differences = 0;

    for (int i = 0; i < 200000; ++i)
    {
        const uint32_t value = static_cast<uint32_t>(random.interesting());
        const uint32_t other = static_cast<uint32_t>(random.next());
        const uint32_t count = static_cast<uint32_t>(random.next() % 96);
        const int32_t signedCount = static_cast<int32_t>(count);
        const int32_t signedValue = static_cast<int32_t>(value);
        const bool same =
            cpuShl32(value, count) == shl(value, signedCount) && cpuShr32(value, count) == shr(value, signedCount) &&
            cpuSar32(value, count) == static_cast<uint32_t>(sar(signedValue, signedCount)) &&
            cpuSar32(value, count) == sar(value, signedCount) && cpuRol32(value, count) == rol(value, signedCount) &&
            cpuRor32(value, count) == ror(value, signedCount) &&
            cpuShld(value, other, count) == shld(value, other, signedCount) &&
            cpuShrd(value, other, count) == shrd(value, other, signedCount);

        if (!same && ++differences <= 5)
        {
            FAIL_CHECK("value " << value << ", other " << other << ", count " << count);
        }
    }

    CHECK(differences == 0);
}

namespace
{
template <typename T>
void checkDivisions(Kind kind, const std::string& name, int cases)
{
    using D = Dividend<T>;
    Random random;
    int differences = 0;
    int faults = 0;

    for (int i = 0; i < cases; ++i)
    {
        const D dividend = static_cast<D>(random.interesting());
        const T divisor = static_cast<T>(random.interesting());
        const CpuDivision cpu = cpuDivision(kind, static_cast<uint64_t>(dividend),
                                            static_cast<uint32_t>(static_cast<std::make_unsigned_t<T>>(divisor)));
        Division<T> layer{};

        if constexpr (std::is_signed_v<T>)
        {
            layer = idiv(dividend, divisor);
        }
        else
        {
            layer = div(dividend, divisor);
        }

        faults += layer.faulted() ? 1 : 0;

        const bool same =
            cpu.fault == layer.fault && cpu.quotient == layer.quotient && cpu.remainder == layer.remainder;

        if (!same && ++differences <= 5)
        {
            FAIL_CHECK(name << "(" << static_cast<int64_t>(dividend) << ", " << static_cast<int64_t>(divisor)
                            << "): CPU " << cpu.quotient << " r " << cpu.remainder << " fault "
                            << static_cast<int>(cpu.fault) << ", layer " << static_cast<int64_t>(layer.quotient)
                            << " r " << static_cast<int64_t>(layer.remainder) << " fault "
                            << static_cast<int>(layer.fault));
        }
    }

    CHECK_MESSAGE(differences == 0, name << ": " << differences << " differences");

    // Both kinds of results were met: the cases reach the faults and the ordinary quotients.
    CHECK_MESSAGE(faults > cases / 100, name << ": " << faults << " faults");
    CHECK_MESSAGE(faults < cases - cases / 100, name << ": " << faults << " faults");
}
} // namespace

TEST_CASE("x86 against the CPU: idiv and div, their faults included")
{
    // The CPU's faults at the edges, named.
    CHECK(cpuDivision(Kind::Idiv32, 1, 0).fault == DivisionFault::DivideByZero);
    CHECK(cpuDivision(Kind::Idiv32, static_cast<uint64_t>(int64_t{std::numeric_limits<int32_t>::min()}), 0xFFFFFFFFu)
              .fault == DivisionFault::QuotientTooLarge);
    CHECK(cpuDivision(Kind::Div32, uint64_t{1} << 32, 1).fault == DivisionFault::QuotientTooLarge);

    checkDivisions<int32_t>(Kind::Idiv32, "idiv32", 100000);
    checkDivisions<uint32_t>(Kind::Div32, "div32", 100000);
    checkDivisions<int16_t>(Kind::Idiv16, "idiv16", 100000);
    checkDivisions<uint16_t>(Kind::Div16, "div16", 100000);
    checkDivisions<int8_t>(Kind::Idiv8, "idiv8", 100000);
    checkDivisions<uint8_t>(Kind::Div8, "div8", 100000);
}
