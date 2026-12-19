// The types of the portable code and what it assumes of every platform it builds for (.claude/docs/core.md).
// Anything of the original is held in the fixed-width types of <cstdint> (int32_t, uint16_t, ...), never in long.
#pragma once

#include <bit>
#include <climits>
#include <cstddef>
#include <cstdint>
#include <limits>

// Every target is little-endian, as the original's files are: they are read without byte swapping.
static_assert(std::endian::native == std::endian::little, "the original's files are read as little-endian");
static_assert(CHAR_BIT == 8, "bytes of 8 bits");
static_assert(sizeof(int) == 4, "int of 32 bits: the integer promotions of the x86 layer assume it");
// float and double are IEEE 754 single and double, as the original's x87 values once stored.
static_assert(std::numeric_limits<float>::is_iec559 && sizeof(float) == 4, "IEEE 754 single precision");
static_assert(std::numeric_limits<double>::is_iec559 && sizeof(double) == 8, "IEEE 754 double precision");

// A file record is packed twice: `#pragma pack(push, 1)` around it (MSVC's way, and GCC's and Clang's) and
// REBORN_PACKED in its head (`struct REBORN_PACKED Name`). GCC and Clang check the address of a packed member only
// for the attribute: with it, `&record.field` is an error (-Werror=address-of-packed-member, the build's settings),
// since code for ARMv5 reads an unaligned word through such a pointer wrong.
#if defined(__GNUC__) || defined(__clang__)
#define REBORN_PACKED __attribute__((packed))
#else
#define REBORN_PACKED
#endif

namespace reborn::core
{

using std::int16_t;
using std::int32_t;
using std::int64_t;
using std::int8_t;
using std::size_t;
using std::uint16_t;
using std::uint32_t;
using std::uint64_t;
using std::uint8_t;

} // namespace reborn::core
