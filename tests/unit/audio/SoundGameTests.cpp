// The game's sounds and the engine's tables (the desktop, with the game folder given to CMake as REBORN_GAME_DIR;
// without it the cases say so and pass): every sound of SCE 1.5 found as the original finds a data file, read and
// brought to its loudness, snd08.snd missing as in the game; the engine's tables of FSIM.LBB, their x rising; the
// original style's first buffers of a flight at the engine's idle and at full power (.claude/docs/audio.md "Tests").
#define _CRT_SECURE_NO_WARNINGS // std::fopen, as the other platforms have it
#include "audio/ModernSound.h"
#include "audio/OriginalSound.h"
#include "audio/SampleRoutines.h"
#include "audio/SoundBank.h"
#include "data/Library.h"
#include "data/Sound.h"

#include <doctest/doctest.h>

#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <string>
#include <vector>

using namespace reborn;

namespace
{
#if defined(REBORN_GAME_DIR_STRING)
const char* const kGameDir = REBORN_GAME_DIR_STRING;
#else
const char* kGameDir = nullptr; // not const: MSVC 14.44 (VS 2022) warns C4127 on a constant test
#endif

std::optional<std::vector<uint8_t>> readGameFile(const std::string& name)
{
    if (kGameDir == nullptr)
    {
        return std::nullopt;
    }

    const std::string path = std::string(kGameDir) + "/" + name;
    std::FILE* file = std::fopen(path.c_str(), "rb");

    if (file == nullptr)
    {
        return std::nullopt;
    }

    std::vector<uint8_t> bytes;
    uint8_t buffer[65536];
    size_t got = 0;

    while ((got = std::fread(buffer, 1, sizeof buffer, file)) > 0)
    {
        bytes.insert(bytes.end(), buffer, buffer + got);
    }

    std::fclose(file);

    return bytes;
}

struct GameSounds
{
    std::vector<uint8_t> fs;
    data::Library library;
    audio::SoundBank bank;
    data::SoundTables tables;
    size_t had = 0;
    std::string missing;
};

bool loadGameSounds(GameSounds& sounds)
{
    std::optional<std::vector<uint8_t>> fs = readGameFile("FS.LBB");
    std::optional<std::vector<uint8_t>> fsim = readGameFile("FSIM.LBB");

    if (!fs || !fsim)
    {
        return false;
    }

    sounds.fs = std::move(*fs);
    REQUIRE(sounds.library.open(sounds.fs) == data::LibraryError::None);

    const std::optional<data::SoundTables> tables = data::readSoundTables(*fsim);

    REQUIRE(tables.has_value());
    sounds.tables = *tables;

    for (size_t number = 0; number < data::kSoundCount; ++number)
    {
        const std::string name(data::soundFileName(number));
        std::vector<uint8_t> bytes;

        if (const std::optional<data::LibraryEntry> entry = sounds.library.find(name))
        {
            bytes.resize(entry->size);
            REQUIRE(sounds.library.read(*entry, bytes) == data::LibraryRead::Ok);
        }
        else if (std::optional<std::vector<uint8_t>> file = readGameFile(name))
        {
            bytes = std::move(*file);
        }

        if (sounds.bank.load(number, bytes) == data::SoundError::None)
        {
            ++sounds.had;
        }
        else
        {
            sounds.missing += sounds.missing.empty() ? name : ", " + name;
        }
    }

    return true;
}

// A recording of what the original style puts out, everything played at once.
class Recorder final : public audio::SoundOutput
{
public:
    uint32_t deviceRate() const override
    {
        return 48000;
    }

    bool start(audio::SampleFormat, uint32_t) override
    {
        return true;
    }

    void put(std::span<const uint8_t> bytes) override
    {
        last.assign(bytes.begin(), bytes.end());
    }

    uint32_t queuedBytes() const override
    {
        return 0;
    }

    void clear() override {}

    std::vector<uint8_t> last;
};
} // namespace

TEST_CASE("sound game: the 16 sounds of SCE 1.5 read and brought to their loudness, snd08.snd missing")
{
    GameSounds sounds;

    if (!loadGameSounds(sounds))
    {
        MESSAGE("REBORN_GAME_DIR not set or its files not found: the game's sounds are not checked");
        return;
    }

    CHECK(sounds.had == 16);
    CHECK(sounds.missing == "snd08.snd");

    for (size_t number = 0; number < data::kSoundCount; ++number)
    {
        if (!sounds.bank.has(number))
        {
            continue;
        }

        int32_t peak = 0;

        for (const uint8_t sample : sounds.bank.sound(number))
        {
            const int32_t value = static_cast<int8_t>(sample);

            if (value != -128 && (value < 0 ? -value : value) > peak)
            {
                peak = value < 0 ? -value : value;
            }
        }

        CAPTURE(number);
        CHECK(peak >= 51);
        CHECK(peak <= 61);
    }

    // The engine's tables: their x rising, the values within twice the recording's pitch and at most full volume.
    for (size_t i = 1; i < data::kEnginePitchPairs; ++i)
    {
        CHECK(sounds.tables.enginePitch[2 * i] > sounds.tables.enginePitch[2 * i - 2]);
        CHECK(sounds.tables.enginePitch[2 * i + 1] >= audio::kUnitGain / 2);
    }

    for (size_t i = 1; i < data::kEngineVolumePairs; ++i)
    {
        CHECK(sounds.tables.engineVolume[2 * i] > sounds.tables.engineVolume[2 * i - 2]);
        CHECK(sounds.tables.engineVolume[2 * i + 1] <= audio::kUnitGain);
    }
}

TEST_CASE("sound game: the original style's buffers of the game's engine, idle and at full power")
{
    GameSounds sounds;

    if (!loadGameSounds(sounds))
    {
        MESSAGE("REBORN_GAME_DIR not set or its files not found: the game's sounds are not checked");
        return;
    }

    Recorder output;
    audio::OriginalSound sound;

    REQUIRE(sound.start(sounds.bank, sounds.tables, output));
    sound.startFlight();

    audio::FlightState state;

    state.playerPlaced = true;
    state.running = true;

    for (int i = 0; i < audio::OriginalSound::kSilentBuffers; ++i)
    {
        CHECK(sound.frame(state));
    }

    // Idle and full power: the buffer is the engine's recording resampled and scaled as the tables say.
    for (const int32_t rpm : {0xA8C, 0x1000, 0x1200})
    {
        state.rpm = {rpm, rpm};
        REQUIRE(sound.frame(state));

        const int16_t pitch =
            audio::tableValue(sounds.tables.enginePitch.data(), data::kEnginePitchPairs, static_cast<int16_t>(rpm));
        const int16_t volume =
            audio::tableValue(sounds.tables.engineVolume.data(), data::kEngineVolumePairs, static_cast<int16_t>(rpm));
        const std::span<const uint8_t> source = sounds.bank.sound(0);
        const int32_t size = static_cast<int32_t>(source.size()) * audio::kUnitGain / pitch;
        std::vector<uint8_t> engine(static_cast<size_t>(size));

        audio::resampleNearest(engine.data(), size, source.data(), static_cast<int32_t>(source.size()));
        audio::scaleSamples(engine.data(), size, volume);
        CAPTURE(rpm);
        REQUIRE(output.last.size() == audio::OriginalSound::kBufferSamples);

        // The buffer is the engine from some place, looped.
        bool found = false;

        for (int32_t from = 0; from < size && !found; ++from)
        {
            bool same = true;

            for (uint32_t i = 0; i < audio::OriginalSound::kBufferSamples && same; ++i)
            {
                same = output.last[i] ==
                       static_cast<uint8_t>(0x80 + engine[(static_cast<size_t>(from) + i) % static_cast<size_t>(size)]);
            }

            found = same;
        }

        CHECK(found);
    }
}

TEST_CASE("sound game: the weapons', the decoy's and the hits' sounds (10..16) in both styles, a shift quieter")
{
    GameSounds sounds;

    if (!loadGameSounds(sounds))
    {
        MESSAGE("REBORN_GAME_DIR not set or its files not found: the game's sounds are not checked");
        return;
    }

    audio::FlightState state;

    state.playerPlaced = true;
    state.running = true;
    state.rpm = {0x1000, 0x1000};

    for (uint8_t number = 10; number <= 16; ++number)
    {
        CAPTURE(number);

        const std::span<const uint8_t> samples = sounds.bank.sound(number);

        REQUIRE(samples.size() > 1);

        for (const uint8_t shift : {uint8_t{0}, uint8_t{1}, uint8_t{3}})
        {
            CAPTURE(shift);

            // The original style: the buffers with the sound asked for less those without are its samples, shifted.
            std::array<Recorder, 2> outputs;
            std::array<audio::OriginalSound, 2> original;
            std::vector<int8_t> heard;

            for (size_t i = 0; i < 2; ++i)
            {
                REQUIRE(original[i].start(sounds.bank, sounds.tables, outputs[i]));
                original[i].startFlight();

                for (int k = 0; k < audio::OriginalSound::kSilentBuffers; ++k)
                {
                    CHECK(original[i].frame(state));
                }
            }

            original[1].request(sim::SoundRequest{number, shift});

            const size_t buffers = samples.size() / audio::OriginalSound::kBufferSamples + 8;

            for (size_t k = 0; k < buffers; ++k)
            {
                REQUIRE(original[0].frame(state));
                REQUIRE(original[1].frame(state));

                for (size_t i = 0; i < audio::OriginalSound::kBufferSamples; ++i)
                {
                    heard.push_back(static_cast<int8_t>(outputs[1].last[i] - outputs[0].last[i]));
                }
            }

            CHECK(original[1].queued() == 0);

            size_t from = 0;

            while (from < heard.size() && heard[from] == 0)
            {
                ++from;
            }

            size_t first = 0; // the sound's own silence at its start

            while (first < samples.size() && (static_cast<int8_t>(samples[first]) >> shift) == 0)
            {
                ++first;
            }

            REQUIRE(from >= first);

            size_t same = 0;

            for (size_t i = first; i < samples.size() && from - first + i < heard.size(); ++i)
            {
                same += heard[from - first + i] == static_cast<int8_t>(static_cast<int8_t>(samples[i]) >> shift);
            }

            // (Mixed with a shift the original takes at least a sample more or less at the sound's end.)
            CHECK(same + 1 >= samples.size() - first);

            // The modern style: the same sound heard, each shift half as loud.
            std::array<audio::ModernSound, 2> modern;
            std::array<std::vector<float>, 2> made;

            for (size_t i = 0; i < 2; ++i)
            {
                modern[i].startWithoutOutput(sounds.bank, sounds.tables, audio::ModernSound::kDefaultRate, {});
                modern[i].startFlight();
                modern[i].frame(state);

                if (i == 1)
                {
                    modern[i].request(sim::SoundRequest{number, shift});
                }

                made[i].resize(audio::ModernSound::kDefaultRate * 6);
                modern[i].render(made[i]);
            }

            double loudest = 0.0;

            for (size_t i = 0; i < made[0].size(); ++i)
            {
                const double apart = std::fabs(double{made[1][i]} - double{made[0][i]});

                loudest = apart > loudest ? apart : loudest;
            }

            int32_t peak = 0;

            for (const uint8_t sample : samples)
            {
                const int32_t level = std::abs(int32_t{static_cast<int8_t>(sample)});

                peak = level > peak ? level : peak;
            }

            const double wanted = static_cast<double>(peak) / 128.0 / static_cast<double>(1 << shift);

            CAPTURE(loudest);
            CAPTURE(wanted);
            CHECK(loudest > wanted * 0.75);
            CHECK(loudest < wanted * 1.35);
        }
    }
}
