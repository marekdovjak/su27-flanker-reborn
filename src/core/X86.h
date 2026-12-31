// The x86 integer layer: the original's integer arithmetic as its 32-bit x86 code computes it, with no undefined
// behaviour of C++ (.claude/docs/core.md "The x86 integer layer"). Every function is constexpr.
//
// - add, sub, neg, mul: wrap around at the register's width (add, sub, neg, the low half of imul and mul). The type
//   is the first operand's; the second converts to it, so add(x, 1) works where int32_t is long (GCC for Symbian).
// - mulWide, mulWideUnsigned: imul and mul of two 32-bit registers, the whole 64-bit product (edx:eax).
// - shl, shr, sar, rol, ror: the count masked to its low 5 bits as the CPU does, for 8, 16 and 32-bit registers.
// - shld, shrd: the double shifts of 32-bit registers.
// - idiv, div: division of a double-width dividend (ah:al, dx:ax, edx:eax) with the CPU's two faults.
#pragma once

#include "core/Types.h"

#include <concepts>
#include <limits>
#include <type_traits>

namespace reborn::core::x86
{

// The registers and halves of registers the arithmetic works on.
template <typename T>
concept Register = std::same_as<T, int8_t> || std::same_as<T, uint8_t> || std::same_as<T, int16_t> ||
                   std::same_as<T, uint16_t> || std::same_as<T, int32_t> || std::same_as<T, uint32_t>;

// Wrapping adds and products also on 64-bit values: the compiled code's pairs of registers (add/adc, ...).
template <typename T>
concept WrappingValue = Register<T> || std::same_as<T, int64_t> || std::same_as<T, uint64_t>;

namespace detail
{
// The unsigned type in which T's arithmetic wraps without promotion to int: never narrower than 32 bits.
template <typename T>
using Wide = std::conditional_t<sizeof(T) == 8, uint64_t, uint32_t>;

template <typename T>
inline constexpr uint32_t kBits = sizeof(T) * 8;

// The shift count as the CPU takes it: the low 5 bits of CL (also for 8 and 16-bit registers).
constexpr uint32_t maskedCount(int32_t count)
{
    return static_cast<uint32_t>(count) & 31u;
}
} // namespace detail

template <WrappingValue T>
constexpr T add(T a, std::type_identity_t<T> b)
{
    using W = detail::Wide<T>;

    return static_cast<T>(static_cast<W>(static_cast<W>(static_cast<std::make_unsigned_t<T>>(a)) +
                                         static_cast<W>(static_cast<std::make_unsigned_t<T>>(b))));
}

template <WrappingValue T>
constexpr T sub(T a, std::type_identity_t<T> b)
{
    using W = detail::Wide<T>;

    return static_cast<T>(static_cast<W>(static_cast<W>(static_cast<std::make_unsigned_t<T>>(a)) -
                                         static_cast<W>(static_cast<std::make_unsigned_t<T>>(b))));
}

// neg: the most negative value stays itself.
template <WrappingValue T>
constexpr T neg(T a)
{
    return sub(T{0}, a);
}

// The low half of the product: imul with two or three operands, the low half of mul.
template <WrappingValue T>
constexpr T mul(T a, std::type_identity_t<T> b)
{
    using W = detail::Wide<T>;

    return static_cast<T>(static_cast<W>(static_cast<W>(static_cast<std::make_unsigned_t<T>>(a)) *
                                         static_cast<W>(static_cast<std::make_unsigned_t<T>>(b))));
}

// imul r/m32: edx:eax = eax * r/m32, signed; never overflows.
constexpr int64_t mulWide(int32_t a, int32_t b)
{
    return static_cast<int64_t>(a) * static_cast<int64_t>(b);
}

// mul r/m32: edx:eax = eax * r/m32, unsigned; never overflows.
constexpr uint64_t mulWideUnsigned(uint32_t a, uint32_t b)
{
    return static_cast<uint64_t>(a) * static_cast<uint64_t>(b);
}

// The halves of edx:eax.
constexpr uint32_t low32(int64_t value)
{
    return static_cast<uint32_t>(static_cast<uint64_t>(value));
}

constexpr uint32_t high32(int64_t value)
{
    return static_cast<uint32_t>(static_cast<uint64_t>(value) >> 32);
}

// edx:eax made of its halves.
constexpr int64_t join64(uint32_t high, uint32_t low)
{
    return static_cast<int64_t>((static_cast<uint64_t>(high) << 32) | low);
}

// shl (sal): bits shifted out at the top; a masked count at or over the width leaves 0 (8 and 16-bit registers).
template <Register T>
constexpr T shl(T value, int32_t count)
{
    const uint32_t n = detail::maskedCount(count);

    if (n >= detail::kBits<T>)
    {
        return T{0};
    }

    const uint32_t bits = static_cast<std::make_unsigned_t<T>>(value);

    return static_cast<T>(static_cast<std::make_unsigned_t<T>>(bits << n));
}

// shr: the register's bits as unsigned, zeros shifted in at the top.
template <Register T>
constexpr T shr(T value, int32_t count)
{
    const uint32_t n = detail::maskedCount(count);

    if (n >= detail::kBits<T>)
    {
        return T{0};
    }

    const uint32_t bits = static_cast<std::make_unsigned_t<T>>(value);

    return static_cast<T>(static_cast<std::make_unsigned_t<T>>(bits >> n));
}

// sar: the register's bits as signed, the sign shifted in at the top.
template <Register T>
constexpr T sar(T value, int32_t count)
{
    using S = std::make_signed_t<T>;
    const uint32_t n = detail::maskedCount(count);
    const int32_t signedValue = static_cast<S>(value); // sign-extended to 32 bits

    if (n >= detail::kBits<T>)
    {
        return static_cast<T>(static_cast<S>(signedValue < 0 ? -1 : 0));
    }

    return static_cast<T>(static_cast<S>(signedValue >> n)); // arithmetic in C++20
}

// rol: the masked count taken modulo the width (8 and 16-bit registers).
template <Register T>
constexpr T rol(T value, int32_t count)
{
    const uint32_t n = detail::maskedCount(count) % detail::kBits<T>;
    const uint32_t bits = static_cast<std::make_unsigned_t<T>>(value);

    if (n == 0)
    {
        return value;
    }

    return static_cast<T>(static_cast<std::make_unsigned_t<T>>((bits << n) | (bits >> (detail::kBits<T> - n))));
}

template <Register T>
constexpr T ror(T value, int32_t count)
{
    const uint32_t n = detail::maskedCount(count) % detail::kBits<T>;
    const uint32_t bits = static_cast<std::make_unsigned_t<T>>(value);

    if (n == 0)
    {
        return value;
    }

    return static_cast<T>(static_cast<std::make_unsigned_t<T>>((bits >> n) | (bits << (detail::kBits<T> - n))));
}

// shld dest, source, count: dest shifted left, its low bits filled from the top of source.
constexpr uint32_t shld(uint32_t dest, uint32_t source, int32_t count)
{
    const uint32_t n = detail::maskedCount(count);

    if (n == 0)
    {
        return dest;
    }

    return (dest << n) | (source >> (32 - n));
}

// shrd dest, source, count: dest shifted right, its high bits filled from the bottom of source. With source the
// high half of a product, the low 32 bits of the product shifted right: shrd eax, edx, n after imul.
constexpr uint32_t shrd(uint32_t dest, uint32_t source, int32_t count)
{
    const uint32_t n = detail::maskedCount(count);

    if (n == 0)
    {
        return dest;
    }

    return (dest >> n) | (source << (32 - n));
}

// The CPU's two division faults (#DE): the original's code does not catch them; what it does after one is not known
// yet. The layer only reports them.
enum class DivisionFault : uint8_t
{
    None,
    DivideByZero,     // the divisor is 0
    QuotientTooLarge, // the quotient does not fit the register (INT_MIN / -1 among others)
};

// The result of idiv or div: quotient and remainder, both 0 after a fault. The quotient is truncated toward zero,
// the remainder has the dividend's sign.
template <Register T>
struct Division
{
    T quotient;
    T remainder;
    DivisionFault fault;

    constexpr bool faulted() const
    {
        return fault != DivisionFault::None;
    }
};

namespace detail
{
template <typename T>
using DoubleWidth =
    std::conditional_t<sizeof(T) == 1, std::conditional_t<std::is_signed_v<T>, int16_t, uint16_t>,
                       std::conditional_t<sizeof(T) == 2, std::conditional_t<std::is_signed_v<T>, int32_t, uint32_t>,
                                          std::conditional_t<std::is_signed_v<T>, int64_t, uint64_t>>>;
}

template <Register T>
using Dividend = detail::DoubleWidth<T>;

// idiv r/m8, r/m16, r/m32: ax, dx:ax or edx:eax divided by a signed register.
template <Register T>
    requires std::is_signed_v<T>
constexpr Division<T> idiv(Dividend<T> dividend, T divisor)
{
    if (divisor == 0)
    {
        return {T{0}, T{0}, DivisionFault::DivideByZero};
    }

    const int64_t wideDividend = dividend;

    if (divisor == -1)
    {
        // -dividend, computed apart: INT64_MIN / -1 would leave int64_t (it faults like any quotient too large).
        if (wideDividend == std::numeric_limits<int64_t>::min())
        {
            return {T{0}, T{0}, DivisionFault::QuotientTooLarge};
        }

        const int64_t quotient = -wideDividend;

        if (quotient < std::numeric_limits<T>::min() || quotient > std::numeric_limits<T>::max())
        {
            return {T{0}, T{0}, DivisionFault::QuotientTooLarge};
        }

        return {static_cast<T>(quotient), T{0}, DivisionFault::None};
    }

    const int64_t quotient = wideDividend / divisor;

    if (quotient < std::numeric_limits<T>::min() || quotient > std::numeric_limits<T>::max())
    {
        return {T{0}, T{0}, DivisionFault::QuotientTooLarge};
    }

    return {static_cast<T>(quotient), static_cast<T>(wideDividend % divisor), DivisionFault::None};
}

// div r/m8, r/m16, r/m32: ax, dx:ax or edx:eax divided by an unsigned register.
template <Register T>
    requires std::is_unsigned_v<T>
constexpr Division<T> div(Dividend<T> dividend, T divisor)
{
    if (divisor == 0)
    {
        return {T{0}, T{0}, DivisionFault::DivideByZero};
    }

    const uint64_t wideDividend = dividend;
    const uint64_t quotient = wideDividend / divisor;

    if (quotient > std::numeric_limits<T>::max())
    {
        return {T{0}, T{0}, DivisionFault::QuotientTooLarge};
    }

    return {static_cast<T>(quotient), static_cast<T>(wideDividend % divisor), DivisionFault::None};
}

} // namespace reborn::core::x86
