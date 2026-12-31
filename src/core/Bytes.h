// Bytes copied and set (.claude/docs/core.md "Bytes"): the compiler's own memcpy and memset where it has them as
// built-in functions (the portable code includes no <cstring>), which a Symbian phone's system has written for its
// processor; a loop byte by byte there took a third of a picture's drawing. And four bytes at once as a word, for the
// loops that change them on the way.
#pragma once

#include "core/Types.h"

#include <cstddef>
#include <cstdint>

namespace reborn::core
{

// `count` bytes from one place to another; the two must not overlap.
inline void copyBytes(uint8_t* to, const uint8_t* from, size_t count)
{
#if defined(__GNUC__) || defined(__clang__)
    __builtin_memcpy(to, from, count);
#else
    for (size_t i = 0; i < count; ++i)
    {
        to[i] = from[i];
    }
#endif
}

// `count` bytes of one value.
inline void setBytes(uint8_t* to, uint8_t value, size_t count)
{
#if defined(__GNUC__) || defined(__clang__)
    __builtin_memset(to, value, count);
#else
    for (size_t i = 0; i < count; ++i)
    {
        to[i] = value;
    }
#endif
}

// Whether a place lies on 4 bytes, as the two below need it.
inline bool onWord(const uint8_t* at)
{
    return (reinterpret_cast<uintptr_t>(at) & 3) == 0;
}

// The four bytes at a place on 4 bytes as a word (the first the lowest: Types.h), and such a word put there.
inline uint32_t wordAt(const uint8_t* at)
{
#if defined(__GNUC__) || defined(__clang__)
    uint32_t word;

    __builtin_memcpy(&word, __builtin_assume_aligned(at, 4), sizeof(word));

    return word;
#else
    return *reinterpret_cast<const uint32_t*>(at); // MSVC knows no rule against it
#endif
}

inline void putWord(uint8_t* at, uint32_t word)
{
#if defined(__GNUC__) || defined(__clang__)
    __builtin_memcpy(__builtin_assume_aligned(at, 4), &word, sizeof(word));
#else
    *reinterpret_cast<uint32_t*>(at) = word;
#endif
}

// Bytes soon to be read: a processor that can, fetches them meanwhile (nothing is read otherwise, at any address).
inline void readSoon(const uint8_t* at)
{
#if defined(__GNUC__) || defined(__clang__)
    __builtin_prefetch(at);
#else
    static_cast<void>(at);
#endif
}

} // namespace reborn::core
