// The 16-bit register arithmetic the original's rasteriser computes in, through core's x86 layer: the operands cut
// to their low 16 bits, the results wrapping. A comparison of the original (cmp, or the flags of a sub or add) is
// the exact comparison of the 16-bit values, written as such where it is used.
#pragma once

#include "core/Types.h"
#include "core/X86.h"

namespace reborn::render::classic
{

inline int16_t add16(int32_t a, int32_t b)
{
    return core::x86::add(static_cast<int16_t>(a), static_cast<int16_t>(b));
}

inline int16_t sub16(int32_t a, int32_t b)
{
    return core::x86::sub(static_cast<int16_t>(a), static_cast<int16_t>(b));
}

inline int16_t neg16(int32_t a)
{
    return core::x86::neg(static_cast<int16_t>(a));
}

inline int16_t mul16(int32_t a, int32_t b)
{
    return core::x86::mul(static_cast<int16_t>(a), static_cast<int16_t>(b));
}

// cdq; xor eax, edx; sub eax, edx: the magnitude, -2^31 staying itself.
inline int32_t abs32(int32_t value)
{
    return value < 0 ? core::x86::neg(value) : value;
}

} // namespace reborn::render::classic
