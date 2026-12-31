// audio on sounds the tests write (.claude/docs/audio.md "Tests"), every platform: the original's sample routines on
// hand-made cases (their equality with the original's own routines: tests/unit/fsimcode/SoundOriginalTests.cpp); the
// original style's buffers bit for bit (the silence at the start, the engine resampled and scaled by the rpm, the
// highest warning looped, the queued sounds with their waits and limits, the sound key's cycle, the pause, the
// player out); the modern style's samples (the engine's pitch and volume, the reading between samples, the warnings
// faded, the queued sounds' waits, the soft limit); the flight's state and the steps' requests read from a world.
#include "audio/FlightSound.h"
#include "audio/ModernSound.h"
#include "audio/OriginalSound.h"
#include "audio/SampleRoutines.h"
#include "audio/SoundBank.h"
#include "audio/SoundRecording.h"
#include "data/Sound.h"
#include "sim/World.h"

#include "unit/Test.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <new>

using namespace reborn;
using namespace reborn::audio;

namespace
{

float magnitude(float value)
{
    return value < 0.0f ? -value : value;
}

// An output that keeps what is put (up to its room) and plays as the test says.
class Recorder final : public SoundOutput
{
public:
    static constexpr size_t kRoom = 0x8000;

    Recorder() : bytes(new uint8_t[kRoom]()) {}
    Recorder(const Recorder&) = delete;
    Recorder& operator=(const Recorder&) = delete;

    ~Recorder() override
    {
        delete[] bytes;
    }

    uint32_t deviceRate() const override
    {
        return 22050;
    }

    bool start(SampleFormat given, uint32_t at) override
    {
        started = !refuse;
        format = given;
        rate = at;

        return started;
    }

    void put(std::span<const uint8_t> samples) override
    {
        for (const uint8_t byte : samples)
        {
            if (length < kRoom)
            {
                bytes[length] = byte;
            }

            ++length;
        }

        ++puts;
    }

    uint32_t queuedBytes() const override
    {
        return static_cast<uint32_t>(length - played);
    }

    void clear() override
    {
        played = length;
        ++clears;
    }

    uint32_t gaps() const override
    {
        return ranOut;
    }

    uint32_t now() const override
    {
        return clock;
    }

    // Everything put is played.
    void playAll()
    {
        played = length;
    }

    bool refuse = false;
    bool started = false;
    SampleFormat format = SampleFormat::Unsigned8;
    uint32_t rate = 0;
    uint8_t* bytes; // kRoom bytes (on the heap: Symbian's stack is small)
    size_t length = 0;
    size_t played = 0;
    uint32_t puts = 0;
    uint32_t clears = 0;
    uint32_t ranOut = 0;
    uint32_t clock = 0;
};

// A sound of `count` samples: unsigned, value(i) + 0x80, with its peak 56 (the band the original leaves as it is), so
// the bank holds value(i) itself.
template <typename Value>
void loadSound(SoundBank& bank, size_t number, size_t count, Value value)
{
    static std::array<uint8_t, 0x4000> bytes;

    for (size_t i = 0; i < count; ++i)
    {
        bytes[i] = static_cast<uint8_t>(value(i) + 0x80);
    }

    bytes[0] = 0x80 + 56; // the peak
    CHECK(bank.load(number, std::span<const uint8_t>(bytes.data(), count)) == data::SoundError::None);
}

int32_t engineValue(size_t i)
{
    return i == 0 ? 56 : static_cast<int32_t>(i % 41) - 20;
}

int32_t warningValue(size_t number, size_t i)
{
    return i == 0 ? 56 : static_cast<int32_t>((i * (number + 3)) % 31) - 15;
}

// Sounds 0 (the engine, 1000 samples), 1..4 (the warnings, 300 + 100 n), 5 (the gear, 5000), 6 (the flaps, 50).
SoundBank& testBank()
{
    static SoundBank* bank = nullptr;

    if (bank == nullptr)
    {
        bank = new SoundBank;
        loadSound(*bank, 0, 1000, engineValue);

        for (size_t n = 1; n <= 4; ++n)
        {
            loadSound(*bank, n, 300 + 100 * n, [n](size_t i) { return warningValue(n, i); });
        }

        loadSound(*bank, 5, 5000, [](size_t i) { return i == 0 ? 56 : 3; });
        loadSound(*bank, 6, 50, [](size_t i) { return i == 0 ? 56 : -2; });
    }

    return *bank;
}

// The engine's tables: the pitch about 2 (0x7FFF: 1,000 samples become 500) from rpm 0x1000 on, 1 below; the volume 1
// from rpm 0x800 on, a half at 0.
data::SoundTables testTables()
{
    data::SoundTables tables;

    tables.enginePitch = {0, 0x4000, 0xFFF, 0x4000, 0x1000, 0x7FFF, 0x2000, 0x7FFF, 0x3000, 0x7FFF, 0x4000, 0x7FFF};
    tables.engineVolume = {0, 0x2000, 0x800, 0x4000, 0x1000, 0x4000, 0x2000, 0x4000, 0x3000, 0x4000};

    return tables;
}

FlightState flying(int32_t rpm = 0, uint16_t warnings = 0)
{
    FlightState state;

    state.rpm = {rpm, rpm};
    state.warnings = warnings;
    state.playerPlaced = true;
    state.running = true;

    return state;
}

// The original past its four silent buffers at the start.
void pastSilence(OriginalSound& sound, Recorder& output)
{
    for (int i = 0; i < OriginalSound::kSilentBuffers; ++i)
    {
        output.playAll();
        CHECK(sound.frame(flying()));
    }
}

// The bytes of the latest buffer each equal 0x80 plus `expected(i)`, wrapping.
template <typename Expected>
bool bufferIs(const OriginalSound& sound, Expected expected)
{
    for (uint32_t i = 0; i < OriginalSound::kBufferSamples; ++i)
    {
        if (sound.buffer()[i] != static_cast<uint8_t>(0x80 + expected(i)))
        {
            return false;
        }
    }

    return true;
}

} // namespace

TEST_CASE("audio: the scale's byte map rounds to the nearest level (a half down), stops at 127, mirrors the negative")
{
    uint8_t map[256];

    scaleMap(kUnitGain, map);

    for (int i = 0; i < 256; ++i)
    {
        CHECK(map[i] == i); // a gain of 1
    }

    scaleMap(kUnitGain / 2, map);
    CHECK(map[1] == 0);
    CHECK(map[2] == 1);
    CHECK(map[3] == 1);
    CHECK(map[127] == 63);
    CHECK(map[255] == 0);   // -1
    CHECK(map[253] == 255); // -3 -> -1
    CHECK(map[128] == 0x80);
    scaleMap(kUnitGain * 3 / 2, map);
    CHECK(map[1] == 1);
    CHECK(map[2] == 3);
    CHECK(map[3] == 4);

    // Four times: the step that reaches 127 counts all four levels, so 32 and up become 128, which is -128.
    scaleMap(kUnitGain * 4, map);
    CHECK(map[31] == 124);
    CHECK(map[32] == 0x80);
    CHECK(map[100] == 0x80);
    CHECK(map[256 - 32] == 0x80);
    scaleMap(-kUnitGain, map); // a negative gain: all 0
    CHECK(map[50] == 0);

    std::array<uint8_t, 3> samples = {2, 0xFE, 0x80};

    scaleSamples(samples.data(), 3, kUnitGain / 2);
    CHECK(samples[0] == 1);
    CHECK(samples[1] == 0xFF);
    CHECK(samples[2] == 0x80);
    scaleSamples(samples.data(), 0, 0); // none
    CHECK(samples[0] == 1);
}

TEST_CASE("audio: a sound made signed and brought to a peak of 56 unless it lies within 51..61")
{
    std::array<uint8_t, 4> quiet = {0x80 + 30, 0x80 - 20, 0x80, 0};

    normaliseSamples(quiet.data(), 3); // the peak 30, taken as 40: scaled by 56 / 40

    uint8_t map[256];

    scaleMap(kNormalPeak * kUnitGain / 40, map);
    CHECK(quiet[0] == map[30]);
    CHECK(quiet[1] == map[static_cast<uint8_t>(-20)]);
    CHECK(quiet[2] == 0);
    CHECK(quiet[3] == 0); // not counted

    std::array<uint8_t, 3> fine = {0x80 + 55, 0x80 - 51, 0x7F};

    normaliseSamples(fine.data(), 3);
    CHECK(fine[0] == 55);
    CHECK(fine[1] == static_cast<uint8_t>(-51));
    CHECK(fine[2] == 0xFF);

    std::array<uint8_t, 2> loud = {0xFF, 0x00}; // 127 and -128 (-128 not counted)

    normaliseSamples(loud.data(), 2);
    scaleMap(kNormalPeak * kUnitGain / 127, map);
    CHECK(loud[0] == map[127]);
    CHECK(loud[1] == 0x80);
}

TEST_CASE("audio: resampled by the nearest sample, longer or shorter")
{
    std::array<uint8_t, 10> source{};

    for (uint8_t i = 0; i < 10; ++i)
    {
        source[i] = i;
    }

    std::array<uint8_t, 20> out{};

    resampleNearest(out.data(), 5, source.data(), 10);
    CHECK(out[0] == 0);
    CHECK(out[1] == 2);
    CHECK(out[4] == 8);
    resampleNearest(out.data(), 20, source.data(), 10);
    CHECK(out[0] == 0);
    CHECK(out[1] == 0);
    CHECK(out[2] == 1);
    CHECK(out[19] == 9);
    resampleNearest(out.data(), 3, source.data(), 10); // 10 / 3: 0, 3, 6
    CHECK(out[0] == 0);
    CHECK(out[1] == 3);
    CHECK(out[2] == 6);
    out[0] = 77;
    resampleNearest(out.data(), 0, source.data(), 10);
    CHECK(out[0] == 77);
}

TEST_CASE("audio: mixed by wrapping 8-bit sums, shifted arithmetically, at least one sample with a shift")
{
    std::array<uint8_t, 4> buffer = {0xF0, 0x80, 0x10, 0x80};
    const std::array<uint8_t, 4> samples = {0x20, 0xFD, 0xE0, 0x7F};

    mixSamples(buffer.data(), samples.data(), 3, 0);
    CHECK(buffer[0] == 0x10); // wrapped
    CHECK(buffer[1] == 0x7D);
    CHECK(buffer[2] == 0xF0);
    CHECK(buffer[3] == 0x80);
    mixSamples(buffer.data(), samples.data(), 2, 1);
    CHECK(buffer[0] == 0x20);
    CHECK(buffer[1] == 0x7B);                                 // -3 >> 1 = -2
    mixSamples(buffer.data() + 3, samples.data() + 3, 0, 33); // one sample, the shift modulo 32
    CHECK(buffer[3] == 0x80 + 0x3F);
    mixSamples(buffer.data(), samples.data(), 0, 0); // none without a shift
    CHECK(buffer[0] == 0x20);
}

TEST_CASE("audio: a value of a table of pairs by straight lines, the ends held")
{
    const std::array<int16_t, 6> pairs = {0, 100, 10, 200, 20, 0};

    CHECK(tableValue(pairs.data(), 3, -3) == 100);
    CHECK(tableValue(pairs.data(), 3, 0) == 100);
    CHECK(tableValue(pairs.data(), 3, 5) == 150);
    CHECK(tableValue(pairs.data(), 3, 10) == 200);
    CHECK(tableValue(pairs.data(), 3, 15) == 100);
    CHECK(tableValue(pairs.data(), 3, 19) == 20);
    CHECK(tableValue(pairs.data(), 3, 25) == 0);
    CHECK(tableValue(pairs.data(), 2, 7) == 170);

    const std::array<int16_t, 6> same = {0, 10, 5, 20, 5, 30}; // two pairs at 5 around nothing: fine

    CHECK(tableValue(same.data(), 3, 3) == 16);

    const std::array<int16_t, 4> rising = {-100, -32768, 100, 32767};

    CHECK(tableValue(rising.data(), 2, 0) == -1); // 65535 * 100 / 200 truncated: the product in 32 bits
}

TEST_CASE("audio: the sounds read, the damaged refused, the missing never played")
{
    SoundBank bank;
    const std::array<uint8_t, 3> some = {0x80, 0x90, 0x70};

    CHECK(bank.load(3, some) == data::SoundError::None);
    CHECK(bank.has(3));
    CHECK(bank.sound(3).size() == 3);
    CHECK(bank.load(3, std::span<const uint8_t>()) == data::SoundError::Empty);
    CHECK_FALSE(bank.has(3)); // refused: missing
    CHECK(bank.load(data::kSoundCount, some) == data::SoundError::Empty);
    CHECK_FALSE(bank.has(data::kSoundCount));
    CHECK(bank.sound(8).empty());

    static std::array<uint8_t, data::kMaxSoundBytes + 1> tooLong{};

    CHECK(bank.load(4, tooLong) == data::SoundError::TooLong);
    CHECK(bank.load(4, std::span<const uint8_t>(tooLong.data(), data::kMaxSoundBytes)) == data::SoundError::None);
    CHECK(data::soundFileName(0) == "snd00.snd");
    CHECK(data::soundFileName(16) == "snd16.snd");
    CHECK(data::soundFileName(17).empty());
}

TEST_CASE("original style: opened with a buffer of silence, then four silent buffers, a buffer only when one played")
{
    Recorder output;
    const data::SoundTables tables = testTables();
    OriginalSound sound;

    REQUIRE(sound.start(testBank(), tables, output));
    CHECK(output.format == SampleFormat::Unsigned8);
    CHECK(output.rate == 11025);
    CHECK(output.length == OriginalSound::kBufferSamples); // the silence the opening writes
    CHECK(output.bytes[0] == 0x80);
    CHECK_FALSE(sound.frame(flying())); // off until the flight starts
    sound.startFlight();
    CHECK(sound.switches().on);
    CHECK(sound.switches().engine);
    CHECK(sound.frame(flying()));       // one buffer waits: the next is made
    CHECK_FALSE(sound.frame(flying())); // two wait: none
    output.played = OriginalSound::kBufferSamples;
    CHECK(sound.frame(flying()));
    output.playAll();
    CHECK(sound.frame(flying()));
    output.playAll();
    CHECK(sound.frame(flying()));
    CHECK(output.length == 5 * OriginalSound::kBufferSamples);

    for (size_t i = 0; i < output.length; ++i)
    {
        if (output.bytes[i] != 0x80)
        {
            CHECK(output.bytes[i] == 0x80);
            break;
        }
    }

    // The fifth: the engine at its recording (the rpm moved by less than 5 from the start's -1).
    output.playAll();
    CHECK(sound.frame(flying()));
    CHECK(bufferIs(sound, [](uint32_t i) { return engineValue(i % 1000); }));
}

TEST_CASE("original style: the engine resampled by the higher rpm's pitch, scaled by the mean's volume, its place kept")
{
    Recorder output;
    const data::SoundTables tables = testTables();
    OriginalSound sound;

    REQUIRE(sound.start(testBank(), tables, output));
    sound.startFlight();
    pastSilence(sound, output);
    output.playAll();

    // Mean 0x800 (volume 1), the higher 0x1000 (pitch 2): every other sample of the recording, 500 of them.
    FlightState state = flying();

    state.rpm = {0x1000, 0};
    CHECK(sound.frame(state));
    CHECK(bufferIs(sound, [](uint32_t i) { return engineValue((2 * i) % 1000); }));

    // 4096 = 8 * 500 + 96: the next buffer goes on from 96. A change of less than 5 keeps the sound as it is.
    output.playAll();
    state.rpm = {0x1000, 8};
    CHECK(sound.frame(state));
    CHECK(bufferIs(sound, [](uint32_t i) { return engineValue((2 * (i + 96)) % 1000); }));

    // Mean 0 and below: silent once, then the last sound again (the original's: only a change remakes it).
    output.playAll();
    state.rpm = {0, 0};
    CHECK(sound.frame(state));
    CHECK(bufferIs(sound, [](uint32_t) { return 0; }));
    output.playAll();
    CHECK(sound.frame(state));
    CHECK_FALSE(bufferIs(sound, [](uint32_t) { return 0; }));

    // Pitch 1 at the volume of a half (rpm 0 .. 0x800: 0x2000 .. 0x4000; at 0x400 three quarters): the place kept as
    // the same fraction of the longer sound.
    output.playAll();
    state.rpm = {0x400, 0x400};
    CHECK(sound.frame(state));

    uint8_t map[256];

    scaleMap(0x3000, map);

    int matches = 0;

    for (uint32_t offset = 0; offset < 1000; ++offset)
    {
        if (bufferIs(sound, [&](uint32_t i)
                     { return static_cast<int8_t>(map[static_cast<uint8_t>(engineValue((i + offset) % 1000))]); }))
        {
            ++matches;
        }
    }

    CHECK(matches == 1);
}

TEST_CASE("original style: started again in a flight, the engine is made anew though the rpm stands")
{
    Recorder output;
    const data::SoundTables tables = testTables();
    OriginalSound sound;

    REQUIRE(sound.start(testBank(), tables, output));
    sound.startFlight();
    pastSilence(sound, output);
    output.playAll();

    FlightState state = flying();

    state.rpm = {0x1000, 0};
    CHECK(sound.frame(state));
    CHECK(bufferIs(sound, [](uint32_t i) { return engineValue((2 * i) % 1000); }));

    // The style chosen again on the page SOUND over a flight: the same object started again, the rpm as it was. Its
    // engine is the recording again, and must be resampled and scaled for that rpm, not played bare.
    Recorder again;

    REQUIRE(sound.start(testBank(), tables, again));
    sound.startFlight();

    for (int i = 0; i < OriginalSound::kSilentBuffers; ++i)
    {
        again.playAll();
        CHECK(sound.frame(state));
    }

    again.playAll();
    CHECK(sound.frame(state));

    int resampled = 0;

    for (uint32_t offset = 0; offset < 500; ++offset)
    {
        resampled += bufferIs(sound, [&](uint32_t i) { return engineValue((2 * (i + offset)) % 1000); }) ? 1 : 0;
    }

    CHECK(resampled == 1); // every other sample from where the silent buffers left it
}

TEST_CASE("original style: the highest warning looped from its own place; the sound key's cycle without the engine")
{
    Recorder output;
    const data::SoundTables tables = testTables();
    OriginalSound sound;

    REQUIRE(sound.start(testBank(), tables, output));
    sound.startFlight();
    pastSilence(sound, output);
    sound.toggle(); // on, without the engine
    CHECK(sound.switches().on);
    CHECK_FALSE(sound.switches().engine);
    output.playAll();
    CHECK(sound.frame(flying(0, 0x06))); // the master and the caution: the caution's sound
    CHECK(bufferIs(sound, [](uint32_t i) { return warningValue(2, i % 500); }));
    output.playAll();
    CHECK(sound.frame(flying(0, 0x1E))); // all four: the launch's
    CHECK(bufferIs(sound, [](uint32_t i) { return warningValue(4, i % 700); }));
    output.playAll();
    CHECK(sound.frame(flying(0, 0x06))); // the caution again, from where it was
    CHECK(bufferIs(sound, [](uint32_t i) { return warningValue(2, (i + 4096) % 500); }));
    output.playAll();
    CHECK(sound.frame(flying(0, 0x01))); // bit 0 is no warning
    CHECK(bufferIs(sound, [](uint32_t) { return 0; }));

    // Off: the output closed (what waits dropped), nothing made; on again: opened with its silence, the engine back.
    sound.toggle();
    CHECK_FALSE(sound.switches().on);
    CHECK_FALSE(sound.outputOpen());
    CHECK(output.clears == 1);
    output.playAll();
    CHECK_FALSE(sound.frame(flying()));

    const size_t before = output.length;

    sound.toggle();
    CHECK(sound.switches().on);
    CHECK(sound.switches().engine);
    CHECK(output.length == before + OriginalSound::kBufferSamples);
    CHECK(sound.frame(flying()));
}

TEST_CASE("original style: the queued sounds wait, play once, at most 6, once a buffer each; off they are not taken")
{
    Recorder output;
    const data::SoundTables tables = testTables();
    OriginalSound sound;

    REQUIRE(sound.start(testBank(), tables, output));
    sound.startFlight();
    sound.toggle(); // without the engine
    pastSilence(sound, output);
    sound.queue(5, 0); // the gear: two buffers' wait
    sound.queue(5, 0); // not twice before a buffer
    CHECK(sound.queued() == 1);
    sound.queue(6, 1); // the flaps: one buffer's wait, shifted right by 1
    sound.queue(8, 0); // not there
    sound.queue(17, 0);
    CHECK(sound.queued() == 2);
    output.playAll();
    CHECK(sound.frame(flying()));
    CHECK(bufferIs(sound, [](uint32_t) { return 0; }));
    output.playAll();
    CHECK(sound.frame(flying())); // the flaps from the second buffer, shifted
    CHECK(bufferIs(sound, [](uint32_t i) { return i == 0 ? 28 : i < 50 ? -1 : 0; }));
    CHECK(sound.queued() == 1);
    output.playAll();
    CHECK(sound.frame(flying())); // the gear from the third
    CHECK(bufferIs(sound, [](uint32_t i) { return i == 0 ? 56 : 3; }));
    output.playAll();
    CHECK(sound.frame(flying())); // its last 904
    CHECK(bufferIs(sound, [](uint32_t i) { return i < 5000 - 4096 ? 3 : 0; }));
    CHECK(sound.queued() == 0);

    for (uint8_t number = 0; number <= 6; ++number)
    {
        sound.queue(number, 0); // any sound there may be queued: the seventh is one too many
    }

    CHECK(sound.queued() == 6);
    sound.toggle(); // off
    sound.toggle(); // on with the engine
    sound.toggle(); // on without
    sound.toggle(); // off

    const size_t queued = sound.queued();

    sound.queue(6, 0);
    CHECK(sound.queued() == queued);
}

TEST_CASE("original style: silent while the clock stops or before the player is placed; off when the player is out")
{
    Recorder output;
    const data::SoundTables tables = testTables();
    OriginalSound sound;

    REQUIRE(sound.start(testBank(), tables, output));
    sound.startFlight();
    pastSilence(sound, output);

    FlightState state = flying(0, 0x04);

    state.running = false;
    output.playAll();
    CHECK(sound.frame(state));
    CHECK(bufferIs(sound, [](uint32_t) { return 0; }));
    state.running = true;
    state.playerPlaced = false;
    output.playAll();
    CHECK(sound.frame(state));
    CHECK(bufferIs(sound, [](uint32_t) { return 0; }));

    // The window left and back: closed and opened again.
    sound.pause();
    CHECK_FALSE(sound.outputOpen());
    CHECK_FALSE(sound.frame(flying()));
    sound.resume();
    CHECK(sound.outputOpen());
    CHECK(sound.frame(flying()));
    state = flying();
    state.playerOut = true;
    output.playAll();
    CHECK_FALSE(sound.frame(state));
    CHECK_FALSE(sound.switches().on);
    CHECK_FALSE(sound.outputOpen());
}

TEST_CASE("original style: without an output nothing is on, the sound key does nothing")
{
    Recorder output;

    output.refuse = true;

    const data::SoundTables tables = testTables();
    OriginalSound sound;

    CHECK_FALSE(sound.start(testBank(), tables, output));
    sound.startFlight();
    sound.toggle();
    CHECK_FALSE(sound.switches().on);
    CHECK_FALSE(sound.frame(flying()));
}

namespace
{
// The modern style at the recordings' own rate (one output sample a recording's sample at the pitch 1).
ModernSound& modernAt(uint32_t rate, Interpolation interpolation, const data::SoundTables& tables)
{
    static ModernSound* sound = nullptr;

    if (sound == nullptr)
    {
        sound = new ModernSound;
    }

    ModernSound::Settings settings;

    settings.interpolation = interpolation;
    sound->startWithoutOutput(testBank(), tables, rate, settings);
    sound->startFlight();

    return *sound;
}

std::array<float, 0x4000>& samples()
{
    static std::array<float, 0x4000> buffer{};

    return buffer;
}
} // namespace

TEST_CASE("modern style: silent until the flight flies; the engine at its pitch and volume once they settle")
{
    const data::SoundTables tables = testTables();
    ModernSound& sound = modernAt(11025, Interpolation::Nearest, tables);
    std::span<float> out(samples().data(), 4000);

    sound.render(out);
    CHECK(out[3999] == 0.0f); // no frame yet

    FlightState state = flying();

    state.rpm = {0x800, 0x800}; // pitch 1, volume 1
    sound.frame(state);
    sound.render(out); // 4000 samples: the volume and the fade settled

    std::span<float> settled(samples().data(), 2000);

    sound.render(settled);

    // The engine's place: it moves one sample an output sample from the frame on (4000 before the settled part).
    for (size_t i = 0; i < settled.size(); i += 97)
    {
        const float expected = static_cast<float>(engineValue((4000 + i) % 1000)) / 128.0f;

        CHECK(magnitude(settled[i] - expected) < 0.01f);
    }

    // The pitch 2: every other sample once it settles.
    state.rpm = {0x1000, 0x1000};
    sound.frame(state);

    std::span<float> first(samples().data(), 5000);

    sound.render(first);

    float largest = 0.0f;

    for (const float value : first)
    {
        largest = magnitude(value) > largest ? magnitude(value) : largest;
    }

    CHECK(largest < 0.45f); // the peak 56 / 128

    // Off with the clock stopped: faded to silence within a few ms.
    state.running = false;
    sound.frame(state);
    sound.render(first);
    CHECK(first[200] == 0.0f);
    CHECK(first[4999] == 0.0f);
}

TEST_CASE("modern style: read between the samples, nearest, linear and cubic")
{
    const data::SoundTables tables = testTables();

    // At twice the recordings' rate a sample falls half way between two of the recording.
    for (const Interpolation interpolation : {Interpolation::Nearest, Interpolation::Linear, Interpolation::Cubic})
    {
        ModernSound& sound = modernAt(22050, interpolation, tables);
        FlightState state = flying(0, 0x04); // the caution alone: its sound at the pitch 1

        sound.frame(state);

        std::span<float> out(samples().data(), 8000);

        sound.render(out);

        // The sample 8000 is at the recording's place 4000 (mod 500 = 0): out[8001] half way from 0 to 1.
        const float a = static_cast<float>(warningValue(2, 0)) / 128.0f;
        const float b = static_cast<float>(warningValue(2, 1)) / 128.0f;
        std::span<float> next(samples().data(), 2);

        sound.render(next);
        CHECK(magnitude(next[0] - a) < 0.001f);

        if (interpolation == Interpolation::Nearest)
        {
            CHECK(magnitude(next[1] - a) < 0.001f);
        }
        else if (interpolation == Interpolation::Linear)
        {
            CHECK(magnitude(next[1] - (a + b) / 2.0f) < 0.001f);
        }
        else
        {
            CHECK(magnitude(next[1] - (a + b) / 2.0f) > 0.0001f); // the curve through four samples
            CHECK(magnitude(next[1] - (a + b) / 2.0f) < 0.2f);
        }
    }
}

TEST_CASE("modern style: the queued sounds after the original's waits, once; the sum held under full scale")
{
    const data::SoundTables tables = testTables();
    ModernSound& sound = modernAt(11025, Interpolation::Nearest, tables);

    sound.toggle(); // without the engine
    sound.frame(flying());
    sound.queue(6, 0); // the flaps: a wait of 4096 samples at 11025
    sound.queue(6, 0); // not twice in a frame
    CHECK(sound.queued() == 1);

    std::span<float> out(samples().data(), 4096 + 60);

    sound.render(out);
    CHECK(out[4095] == 0.0f);
    CHECK(magnitude(out[4096] - 56.0f / 128.0f) < 0.001f);
    CHECK(magnitude(out[4097] + 2.0f / 128.0f) < 0.001f);
    CHECK(out[4096 + 55] == 0.0f);
    CHECK(sound.queued() == 0);

    // Six loud sounds at once: no wrap, never beyond full scale.
    sound.frame(flying(0, 0x1E));

    for (int i = 0; i < 6; ++i)
    {
        sound.queue(static_cast<uint8_t>(i % 2 == 0 ? 5 : 6), 0);
        sound.frame(flying(0, 0x1E));
    }

    std::span<float> loud(samples().data(), 0x4000);

    sound.render(loud);

    for (const float value : loud)
    {
        CHECK(magnitude(value) <= 1.0f);
    }
}

TEST_CASE("modern style: the sound key's cycle as the original's, the player out turns it off")
{
    const data::SoundTables tables = testTables();
    ModernSound& sound = modernAt(11025, Interpolation::Cubic, tables);

    CHECK(sound.switches().on);
    CHECK(sound.switches().engine);
    sound.toggle();
    CHECK(sound.switches().on);
    CHECK_FALSE(sound.switches().engine);
    sound.toggle();
    CHECK_FALSE(sound.switches().on);
    sound.toggle();
    CHECK(sound.switches().on);
    CHECK(sound.switches().engine);

    FlightState state = flying();

    state.playerOut = true;
    sound.frame(state);
    CHECK_FALSE(sound.switches().on);
}

TEST_CASE("flight sound: the world's state and its requests in order, the style's output started")
{
    static sim::GameData& game = *new sim::GameData(); // (large: on the heap)
    static sim::World* world = nullptr;

    if (world == nullptr)
    {
        world = new sim::World(game);
    }

    world->playerPlaced = true;
    world->player.health = 1;
    world->player.engines.rpm = {0x900, 0x700};
    world->player.warnings.bits = 0x10;
    world->frameClock.speed = 1;

    FlightState state = readFlight(*world);

    CHECK(state.rpm[0] == 0x900);
    CHECK(state.warnings == 0x10);
    CHECK(state.playerPlaced);
    CHECK(state.running);
    CHECK_FALSE(state.playerOut);
    world->player.cockpit = sim::kCockpitEjected;
    CHECK(readFlight(*world).playerOut);
    world->player.cockpit = 0;

    world->sounds.queue(9); // before the start: not read

    Recorder output;
    const data::SoundTables tables = testTables();
    FlightSound sound;
    SoundSettings settings;

    settings.style = SoundStyle::Original;
    REQUIRE(sound.start(settings, testBank(), tables, output, *world));
    CHECK(sound.switches().engine);
    world->sounds.soundKey();
    world->sounds.soundKey();
    sound.frame(*world);
    CHECK_FALSE(sound.switches().on); // two presses: without the engine, then off

    for (int i = 0; i < 70; ++i)
    {
        world->sounds.soundKey();
    }

    sound.frame(*world);
    CHECK(sound.requestsLost() == 6);

    Recorder modernOutput;
    FlightSound modern;

    settings.style = SoundStyle::Modern;
    REQUIRE(modern.start(settings, testBank(), tables, modernOutput, *world));
    CHECK(modernOutput.format == SampleFormat::Float32);
    CHECK(modernOutput.rate == 22050);
    modern.frame(*world);
    CHECK(modernOutput.length == 40 * 22050 / 1000 * 4); // its latency made ahead
    modern.pause();
    modern.refresh();
    CHECK(modernOutput.queuedBytes() == 0);

    // A refresh so many ms after the last one, the device playing on meanwhile (a gap when it runs out): what is made
    // ahead then, in ms.
    const auto refreshAfter = [&](uint32_t ms)
    {
        const size_t wanted = size_t{ms} * 22050 / 1000 * 4;

        if (modernOutput.queuedBytes() < wanted)
        {
            ++modernOutput.ranOut;
            modernOutput.playAll();
        }
        else
        {
            modernOutput.played += wanted;
        }

        modernOutput.clock += ms;
        modern.refresh();

        return modernOutput.queuedBytes() / 4 * 1000 / 22050;
    };

    modern.resume();
    CHECK(refreshAfter(16) == 40);

    // Ten pauses, short and long, and ten stops longer than any amount made ahead: no more than before.
    for (uint32_t i = 0; i < 10; ++i)
    {
        modern.pause();
        ++modernOutput.ranOut;
        modernOutput.clock += i % 2 == 0 ? 50 : 5000;
        modern.resume();
        CHECK(refreshAfter(16) == 40);
        CHECK(refreshAfter(300) == 40);
    }

    // Refreshes 100 ms apart, a slow device: 20 ms more at each gap, until there is none.
    CHECK(refreshAfter(100) == 60);
    CHECK(refreshAfter(100) == 80);
    CHECK(refreshAfter(100) == 100);

    const uint32_t gaps = modernOutput.ranOut;

    for (int i = 0; i < 10; ++i)
    {
        CHECK(refreshAfter(100) == 100);
    }

    CHECK(modernOutput.ranOut == gaps);

    // At most a quarter of a second.
    for (int i = 0; i < 20; ++i)
    {
        ++modernOutput.ranOut;
        refreshAfter(200);
    }

    CHECK(refreshAfter(16) == 249); // 250 ms, 5512 whole samples

    Recorder none;
    FlightSound off;

    settings.style = SoundStyle::Off;
    CHECK(off.start(settings, testBank(), tables, none, *world));
    CHECK_FALSE(none.started);
}

TEST_CASE("the sound recorded: what waits is played by the caller's clock, silence where nothing waits")
{
    SoundRecording* recording = new SoundRecording;

    REQUIRE(recording->start(SampleFormat::Float32, 48000));
    CHECK(recording->rate() == 48000);

    const std::array<float, 4> samples = {0.0f, 0.5f, -1.0f, 2.0f}; // the last over full scale
    const std::span<const uint8_t> bytes(reinterpret_cast<const uint8_t*>(samples.data()), sizeof(samples));

    recording->put(bytes);
    CHECK(recording->queuedBytes() == 16);

    std::array<int16_t, 3> first{};

    recording->take(first);
    CHECK(first[0] == 0);
    CHECK(first[1] == 16384);
    CHECK(first[2] == -32767);
    CHECK(recording->queuedBytes() == 4);
    recording->setGain(0.5f);
    recording->put(bytes.subspan(4, 4));

    std::array<int16_t, 4> rest = {1, 1, 1, 1};

    recording->take(rest);
    CHECK(rest[0] == 32767);
    CHECK(rest[1] == 8192);
    CHECK(rest[2] == 0); // nothing waits
    CHECK(rest[3] == 0);

    // More than its room dropped; the pause drops what waits.
    for (size_t i = 0; i < SoundRecording::kRoom / 4 + 1; ++i)
    {
        recording->put(bytes);
    }

    CHECK(recording->queuedBytes() == 4 * SoundRecording::kRoom);
    recording->clear();
    CHECK(recording->queuedBytes() == 0);

    // The original style's samples: 8 bits, 0x80 the silence.
    recording->setGain(1.0f);
    REQUIRE(recording->start(SampleFormat::Unsigned8, 11025));

    const std::array<uint8_t, 3> old = {0x80, 0x00, 0xC0};

    recording->put(old);
    CHECK(recording->queuedBytes() == 3);
    recording->take(first);
    CHECK(first[0] == 0);
    CHECK(first[1] == -32767);
    CHECK(first[2] == 16384);
    delete recording;
}

TEST_CASE("a WAV file's head")
{
    const std::array<uint8_t, kWaveHeadSize> head = waveHead(48000, 1000);
    const std::array<uint8_t, kWaveHeadSize> expected = {
        'R',  'I',  'F', 'F', 0xF4, 0x07, 0,    0, 'W', 'A', 'V', 'E', //
        'f',  'm',  't', ' ', 16,   0,    0,    0, 1,   0,   1,   0,   // PCM, one channel
        0x80, 0xBB, 0,   0,   0x00, 0x77, 0x01, 0, 2,   0,   16,  0,   // 48,000 samples, 96,000 bytes a second
        'd',  'a',  't', 'a', 0xD0, 0x07, 0,    0};                    //

    CHECK(head == expected);
}
