#include "audio/SampleRoutines.h"

#include "core/X86.h"

namespace reborn::audio
{

namespace
{
constexpr int32_t kMostLevel = 127;
// A sound's peak taken as at least this; one within the band is left as it is.
constexpr int32_t kLeastPeak = 40;
constexpr int32_t kBandLow = 51;
constexpr int32_t kBandHigh = 61;

int8_t asSigned(uint8_t sample)
{
    return static_cast<int8_t>(sample);
}
} // namespace

void scaleMap(int32_t gain, uint8_t (&map)[256])
{
    // The levels of 1..127 by a running sum of the gain: it starts half a unit low (so it rounds), and each unit it
    // passes is a level more. Once the levels reach 127 the gain stops adding; the units of that step still count.
    map[0] = 0;
    map[128] = 0x80;
    int32_t sum = -kUnitGain / 2;
    int32_t level = 0;
    int32_t adding = gain;
    for (int32_t sample = 1; sample <= kMostLevel; ++sample)
    {
        sum = core::x86::add(sum, adding);
        if (sum > 0)
        {
            const uint32_t units = (static_cast<uint32_t>(sum) + (kUnitGain - 1)) >> 14;
            sum = core::x86::sub(sum, static_cast<int32_t>(units * static_cast<uint32_t>(kUnitGain)));
            if (level < kMostLevel && static_cast<int64_t>(level) + units >= kMostLevel)
            {
                adding = 0;
            }
            level = core::x86::add(level, static_cast<int32_t>(units));
        }
        map[sample] = static_cast<uint8_t>(level);
        map[256 - sample] = static_cast<uint8_t>(-level);
    }
}

void scaleSamples(uint8_t* samples, int32_t count, int32_t gain)
{
    uint8_t map[256];
    scaleMap(gain, map);
    for (int32_t i = 0; i < count; ++i)
    {
        samples[i] = map[samples[i]];
    }
}

void normaliseSamples(uint8_t* samples, uint32_t count)
{
    int32_t peak = 0;
    for (uint32_t i = 0; i < count; ++i)
    {
        samples[i] = static_cast<uint8_t>(samples[i] ^ 0x80);
        const int32_t value = asSigned(samples[i]);
        // -128 has no magnitude in 8 bits: it is not counted.
        const int32_t magnitude = value == -128 ? -128 : (value < 0 ? -value : value);
        if (magnitude > peak)
        {
            peak = magnitude;
        }
    }
    if (peak < kLeastPeak)
    {
        peak = kLeastPeak;
    }
    if (peak > kBandHigh || peak < kBandLow)
    {
        scaleSamples(samples, static_cast<int32_t>(count), kNormalPeak * kUnitGain / peak);
    }
}

void resampleNearest(uint8_t* out, int32_t count, const uint8_t* source, int32_t sourceCount)
{
    if (count <= 0 || sourceCount <= 0)
    {
        return;
    }
    // A position in the source by whole samples and a remainder in 1/count, moved on by sourceCount / count each
    // sample out.
    int32_t remainder = -count;
    for (int32_t i = 0; i < count; ++i)
    {
        remainder += sourceCount;
        out[i] = *source;
        while (remainder >= 0)
        {
            ++source;
            remainder -= count;
        }
    }
}

void mixSamples(uint8_t* buffer, const uint8_t* samples, int32_t count, int32_t shift)
{
    if (shift < 1)
    {
        for (int32_t i = 0; i < count; ++i)
        {
            buffer[i] = static_cast<uint8_t>(buffer[i] + samples[i]);
        }
        return;
    }
    const int32_t mixed = count < 1 ? 1 : count;
    for (int32_t i = 0; i < mixed; ++i)
    {
        const int32_t sample = core::x86::sar(int32_t{asSigned(samples[i])}, shift);
        buffer[i] = static_cast<uint8_t>(buffer[i] + sample);
    }
}

int16_t tableValue(const int16_t* pairs, int32_t count, int16_t x)
{
    if (x <= pairs[0])
    {
        return pairs[1];
    }
    if (pairs[2 * count - 2] <= x)
    {
        return pairs[2 * count - 1];
    }
    // The first pair whose x is not below x, by halves; the line runs from the pair before it.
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
    const int32_t rise = core::x86::mul(int32_t{pair[3]} - pair[1], int32_t{static_cast<int16_t>(x - pair[0])});
    const core::x86::Division<int32_t> step = core::x86::idiv<int32_t>(rise, int32_t{pair[2]} - pair[0]);
    if (step.faulted())
    {
        return pair[1];
    }
    return static_cast<int16_t>(step.quotient + pair[1]);
}

} // namespace reborn::audio
