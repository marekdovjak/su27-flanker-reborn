// audio's sample routines against the original's own, run from the player's FSIM.LBB (Windows x86, with the game folder
// given to CMake as REBORN_GAME_DIR; without it the cases say so and pass): the samples mixed into a buffer, resampled
// by the nearest sample, scaled by a gain, a sound brought to its loudness, and the lookup in a table of pairs, over
// random arguments and their limits (.claude/docs/audio.md "Tests").
#include "audio/SampleRoutines.h"
#include "unit/fsimcode/OriginalImage.h"

#include <doctest/doctest.h>

#include <array>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

using namespace reborn;
using reborn::test::OriginalImage;

namespace
{
// The routines of SCE 1.5's FSIM.LBB, each cdecl.
constexpr uint32_t kMixSamples = 0x41D2CB;      // (buffer, samples, count, shift)
constexpr uint32_t kResampleSamples = 0x415740; // (out, count, source, sourceCount)
constexpr uint32_t kScaleSamples = 0x415780;    // (samples, count, gain)
constexpr uint32_t kNormaliseSound = 0x417B90;  // (samples, count)
constexpr uint32_t kTableLookup = 0x430B60;     // (pairs, count, x): the value in ax

class Random
{
public:
    uint32_t next()
    {
        state_ ^= state_ << 13;
        state_ ^= state_ >> 17;
        state_ ^= state_ << 5;

        return state_;
    }

    int32_t range(int32_t from, int32_t to) // inclusive
    {
        return from + static_cast<int32_t>(next() % static_cast<uint32_t>(to - from + 1));
    }

private:
    uint32_t state_ = 0x2B11A5C3u;
};

uint32_t addressOf(const void* p)
{
    return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p));
}

const OriginalImage* original()
{
    static OriginalImage image;
    static bool tried = false;
    static bool loaded = false;

    if (!tried)
    {
        tried = true;

        const std::string folder = reborn::test::gameFolder();

        loaded = !folder.empty() && image.load(folder + "/FSIM.LBB");
    }

    return loaded ? &image : nullptr;
}

void fillRandom(Random& random, std::vector<uint8_t>& bytes)
{
    const uint32_t kind = random.next() % 3;

    for (uint8_t& byte : bytes)
    {
        byte = kind == 0   ? static_cast<uint8_t>(random.next())
               : kind == 1 ? static_cast<uint8_t>(0x80 + random.range(-20, 20))
                           : static_cast<uint8_t>(random.range(0, 1) == 0 ? 0 : 0xFF);
    }
}
} // namespace

TEST_CASE("sound original: the samples mixed as MixSamples mixes them, random")
{
    const OriginalImage* image = original();

    if (image == nullptr)
    {
        MESSAGE("skipped: no game folder (REBORN_GAME_DIR)");
        return;
    }

    Random random;
    size_t differences = 0;

    for (int i = 0; i < 20000; ++i)
    {
        const int32_t count = random.range(1, 600);
        int32_t shift = random.range(0, 3) == 0 ? 0 : random.range(-3, 40);
        std::vector<uint8_t> samples(static_cast<size_t>(count) + 16);
        std::vector<uint8_t> theirs(samples.size());

        fillRandom(random, samples);
        fillRandom(random, theirs);

        std::vector<uint8_t> ours = theirs;

        // With a shift, a count of 0 or less mixes one sample.
        const int32_t given = shift > 0 && random.range(0, 9) == 0 ? random.range(-5, 0) : count;
        const uint32_t args[] = {addressOf(theirs.data()), addressOf(samples.data()), static_cast<uint32_t>(given),
                                 static_cast<uint32_t>(shift)};

        REQUIRE(image->callStack(kMixSamples, args, 4).exception == 0);
        audio::mixSamples(ours.data(), samples.data(), given, shift);

        if (ours != theirs && ++differences <= 3)
        {
            CHECK(ours == theirs);
        }
    }

    CHECK(differences == 0);
}

TEST_CASE("sound original: resampled as ResampleSamples resamples, random")
{
    const OriginalImage* image = original();

    if (image == nullptr)
    {
        MESSAGE("skipped: no game folder (REBORN_GAME_DIR)");
        return;
    }

    Random random;
    size_t differences = 0;

    for (int i = 0; i < 20000; ++i)
    {
        const int32_t sourceCount = random.range(1, 3000);
        const int32_t count = random.range(0, 6) == 0 ? random.range(-3, 3) : random.range(1, 3 * sourceCount);
        std::vector<uint8_t> source(static_cast<size_t>(sourceCount) + 4);

        fillRandom(random, source);

        std::vector<uint8_t> theirs(static_cast<size_t>(count > 0 ? count : 0) + 8, 0x55);
        std::vector<uint8_t> ours = theirs;
        const uint32_t args[] = {addressOf(theirs.data()), static_cast<uint32_t>(count), addressOf(source.data()),
                                 static_cast<uint32_t>(sourceCount)};

        REQUIRE(image->callStack(kResampleSamples, args, 4).exception == 0);
        audio::resampleNearest(ours.data(), count, source.data(), sourceCount);

        if (ours != theirs && ++differences <= 3)
        {
            CHECK(ours == theirs);
        }
    }

    CHECK(differences == 0);
}

TEST_CASE("sound original: scaled as ScaleSamples scales, every byte, random gains and their limits")
{
    const OriginalImage* image = original();

    if (image == nullptr)
    {
        MESSAGE("skipped: no game folder (REBORN_GAME_DIR)");
        return;
    }

    Random random;
    size_t differences = 0;

    for (int i = 0; i < 30000; ++i)
    {
        int32_t gain = 0;

        switch (random.next() % 5)
        {
        case 0:
            gain = random.range(0, 0x4000);
            break;
        case 1:
            gain = random.range(0x4000, 0x40000);
            break;
        case 2: // large: the routine counts each level it passes (a gain of 2^31 is 2^17 a sample)
            gain = static_cast<int32_t>(random.next() % 0x200000);
            break;
        case 3:
            gain = random.range(-0x8000, 0);
            break;
        default:
            gain = i < 20 ? std::array<int32_t,
                                       20>{0,      1,       0x1FFF,    0x2000, 0x2001,  0x3FFF,  0x4000,
                                           0x4001, 0x6000,  0x7FFF,    0x8000, 0x10000, 0x10001, 0x7FFFFFFF,
                                           -1,     -0x4000, INT32_MIN, 0x203F, 0x2041,  0x20000}[static_cast<size_t>(i)]
                          : random.range(0x1000, 0x20000);
            break;
        }

        std::vector<uint8_t> theirs(256);

        for (int b = 0; b < 256; ++b)
        {
            theirs[static_cast<size_t>(b)] = static_cast<uint8_t>(b);
        }

        std::vector<uint8_t> ours = theirs;
        const int32_t count = random.range(0, 9) == 0 ? random.range(-2, 255) : 256;
        const uint32_t args[] = {addressOf(theirs.data()), static_cast<uint32_t>(count), static_cast<uint32_t>(gain)};

        REQUIRE(image->callStack(kScaleSamples, args, 3).exception == 0);
        audio::scaleSamples(ours.data(), count, gain);

        if (ours != theirs && ++differences <= 3)
        {
            CAPTURE(gain);
            CHECK(ours == theirs);
        }
    }

    CHECK(differences == 0);
}

TEST_CASE("sound original: a sound brought to its loudness as NormalizeSound brings it, random")
{
    const OriginalImage* image = original();

    if (image == nullptr)
    {
        MESSAGE("skipped: no game folder (REBORN_GAME_DIR)");
        return;
    }

    Random random;
    size_t differences = 0;

    for (int i = 0; i < 20000; ++i)
    {
        const int32_t count = random.range(0, 2000);
        const int32_t spread = random.range(0, 128);
        std::vector<uint8_t> theirs(static_cast<size_t>(count) + 4);

        for (uint8_t& byte : theirs)
        {
            byte = static_cast<uint8_t>(0x80 + random.range(-spread, spread > 127 ? 127 : spread));
        }

        std::vector<uint8_t> ours = theirs;
        const uint32_t args[] = {addressOf(theirs.data()), static_cast<uint32_t>(count)};

        REQUIRE(image->callStack(kNormaliseSound, args, 2).exception == 0);
        audio::normaliseSamples(ours.data(), static_cast<uint32_t>(count));

        if (ours != theirs && ++differences <= 3)
        {
            CAPTURE(spread);
            CHECK(ours == theirs);
        }
    }

    CHECK(differences == 0);
}

TEST_CASE("sound original: a table of pairs read as TableLookup reads it, random tables and values")
{
    const OriginalImage* image = original();

    if (image == nullptr)
    {
        MESSAGE("skipped: no game folder (REBORN_GAME_DIR)");
        return;
    }

    Random random;
    size_t differences = 0;

    for (int i = 0; i < 200000; ++i)
    {
        const int32_t count = random.range(2, 12);
        std::array<int16_t, 24> pairs{};
        int32_t x = random.range(-32768, 30000);

        for (int32_t p = 0; p < count; ++p)
        {
            pairs[static_cast<size_t>(2 * p)] = static_cast<int16_t>(x);
            pairs[static_cast<size_t>(2 * p + 1)] = static_cast<int16_t>(random.next());
            x += random.range(1, random.range(0, 1) == 0 ? 40 : 6000);

            if (x > 32767)
            {
                x = 32767;
                break;
            }
        }

        // Rising x only (two pairs with the same x would fault): the last pairs kept below 32767.
        int32_t used = count;

        for (int32_t p = 1; p < count; ++p)
        {
            if (pairs[static_cast<size_t>(2 * p)] <= pairs[static_cast<size_t>(2 * p - 2)])
            {
                used = p;
                break;
            }
        }

        if (used < 2)
        {
            continue;
        }

        const int16_t value = static_cast<int16_t>(
            random.range(0, 3) == 0 ? static_cast<int32_t>(random.next())
                                    : random.range(pairs[0] - 50, pairs[static_cast<size_t>(2 * used - 2)] + 50));
        const uint32_t args[] = {addressOf(pairs.data()), static_cast<uint32_t>(used),
                                 static_cast<uint32_t>(static_cast<int32_t>(value))};
        const test::OriginalResult theirs = image->callStack(kTableLookup, args, 3);

        REQUIRE(theirs.exception == 0);

        const int16_t ours = audio::tableValue(pairs.data(), used, value);

        if (ours != static_cast<int16_t>(theirs.eax) && ++differences <= 3)
        {
            CAPTURE(used);
            CAPTURE(value);
            CHECK(ours == static_cast<int16_t>(theirs.eax));
        }
    }

    CHECK(differences == 0);
}
