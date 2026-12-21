// The original's routines on 8-bit samples, with its results to the bit (.claude/docs/audio.md "The samples'
// routines"): a sound made signed and brought to its loudness, the samples scaled by a gain through a table of 256,
// a sound resampled by the nearest sample, one mixed into an 8-bit buffer (wrapping, no clipping), and the
// straight-line lookup in a table of pairs the engine's pitch and volume are read from. Each was checked against the
// original's own routine run from the player's FSIM.LBB (tests/unit/fsimcode/SoundOriginalTests.cpp).
#pragma once

#include "core/Types.h"

#include <cstddef>
#include <cstdint>

namespace reborn::audio
{

// A gain of 1 (the scale's and the tables' unit).
inline constexpr int32_t kUnitGain = 0x4000;

// The loudness a sound is brought to: its highest sample (as a magnitude, -128 not counted) about 56.
inline constexpr int32_t kNormalPeak = 56;

// The samples' byte map of a gain: each signed sample s of 1..127 becomes s * gain / 0x4000 rounded (half up), at most
// 127 (a larger product stops there, but the step that reaches 127 still counts its whole crossing: the original's,
// kept); -s its negative; 0 and -128 stay.
void scaleMap(int32_t gain, uint8_t (&map)[256]);

// `count` signed samples scaled in place by the gain (scaleMap); nothing for a count of 0 or less.
void scaleSamples(uint8_t* samples, int32_t count, int32_t gain);

// A sound as the original loads it: its unsigned samples made signed (the top bit flipped) and, when its peak (at
// least 40) lies outside 51..61, scaled by 56 / peak.
void normaliseSamples(uint8_t* samples, uint32_t count);

// `count` samples resampled from `sourceCount` by the nearest sample (each the source's at the position reached,
// moving on by sourceCount / count); nothing when either count is 0 or less.
void resampleNearest(uint8_t* out, int32_t count, const uint8_t* source, int32_t sourceCount);

// `count` signed samples mixed into an 8-bit buffer: each added, wrapping at 8 bits; with a shift above 0 each
// shifted right first (arithmetically, the shift modulo 32). With a shift at least one sample is mixed whatever the
// count; without one a count of 0 or less is refused here (the original's loop would run 2^32 times).
void mixSamples(uint8_t* buffer, const uint8_t* samples, int32_t count, int32_t shift);

// The value at `x` of a table of `count` pairs (x, value), the x rising: the first value at or below the first x, the
// last at or above the last x, else the straight line between the pairs around x (the pair below found by halves),
// the product and the quotient in 32 bits, the sum in 16. Two pairs with the same x around x divide by 0: the
// original faults; here the lower value (no table of the game has them).
int16_t tableValue(const int16_t* pairs, int32_t count, int16_t x);

} // namespace reborn::audio
