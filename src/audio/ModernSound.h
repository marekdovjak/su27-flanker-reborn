// The modern style of the sound (.claude/docs/audio.md "The modern style"): the same sounds, the same engine's tables,
// warnings, queue and sound key as the original style, mixed in floating point at the device's rate a little ahead
// of the output (its latency, not the original's buffers): each sound read between its samples (nearest, linear or
// cubic), the engine's pitch and volume following the rpm smoothly at every sample, the warnings' change and the
// sound's start and stop faded over a few ms, the sum held under full scale by a soft limit instead of wrapping.
#pragma once

#include "audio/SoundBank.h"
#include "audio/SoundOutput.h"
#include "core/Types.h"
#include "data/Sound.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace reborn::audio
{

// How a sound is read between its samples.
enum class Interpolation : uint8_t
{
    Nearest, // the sample at or before the position (the original's resampling)
    Linear,
    Cubic, // Catmull-Rom over four samples
};

class ModernSound
{
public:
    // The rate when the device names none.
    static constexpr uint32_t kDefaultRate = 48000;
    // At most so many sounds queued at once (the original's).
    static constexpr size_t kMostQueued = 6;
    static constexpr size_t kLoopedVoices = 5;

    struct Settings
    {
        uint32_t latencyMs = 40; // the samples made ahead of the output, more after a gap (aheadMs)
        Interpolation interpolation = Interpolation::Cubic;
    };

    // The sounds and the engine's tables (kept by the caller while this plays) and the output, started in floating
    // point at its device's rate; false without it.
    bool start(const SoundBank& bank, const data::SoundTables& tables, SoundOutput& output, const Settings& settings);
    // The same start with a given rate and no output (the tests read render()).
    void startWithoutOutput(const SoundBank& bank, const data::SoundTables& tables, uint32_t rate,
                            const Settings& settings);
    void startFlight();

    void request(const sim::SoundRequest& request);
    void toggle();
    // As the original queues a sound (on, there, fewer than 6, not twice in a simulation frame); the gear's waits
    // as long as two of the original's buffers, the flaps' and the air brake's one.
    void queue(uint8_t sound, int32_t shift);

    // The window left (the output's samples dropped, nothing made) and back.
    void pause();
    void resume();

    // After a simulation frame: what the sound follows (the engine's pitch and volume, the warning, whether it
    // sounds), then the output topped up.
    void frame(const FlightState& state);
    // At a refresh of the display: the output topped up to its latency.
    void refresh();

    // `out.size()` samples made (the tests; refresh puts them into the output).
    void render(std::span<float> out);

    uint32_t rate() const
    {
        return rate_;
    }

    const SoundSwitches& switches() const
    {
        return switches_;
    }

    size_t queued() const
    {
        return queuedCount_;
    }

private:
    struct Voice
    {
        double position = 0.0; // in the sound's samples
        uint8_t sound = 0;
        float gain = 1.0f; // the queued sound's shift as a gain; a looped voice's fade
        int64_t delay = 0; // output samples before it starts
    };

    float sampleAt(std::span<const uint8_t> sound, double position, bool looped) const;
    void top();

    const SoundBank* bank_ = nullptr;
    const data::SoundTables* tables_ = nullptr;
    SoundOutput* output_ = nullptr;
    Settings settings_;
    uint32_t rate_ = kDefaultRate;
    double step_ = 1.0; // the sounds' samples an output sample at their own pitch
    SoundSwitches switches_;
    bool paused_ = false;
    uint32_t aheadMs_ = 0;
    uint32_t gaps_ = 0; // the output's when last topped up
    uint32_t toppedAt_ = 0;
    bool follows_ = false; // topped up since the start or the pause

    // What the latest frame asks.
    bool sounding_ = false; // on, the player placed and flying, the clock running
    float enginePitchTarget_ = 1.0f;
    float engineVolumeTarget_ = 0.0f;
    size_t warningVoice_ = 0; // 1..4, 0 none

    // The smooth state.
    float gate_ = 0.0f; // the whole sound's fade
    float enginePitch_ = 1.0f;
    float engineVolume_ = 0.0f;
    float smoothing_ = 0.0f; // the engine's step towards its targets an output sample
    float fade_ = 0.0f;      // a fade's step an output sample

    std::array<Voice, kLoopedVoices> looped_{};
    std::array<Voice, kMostQueued> queue_{};
    size_t queuedCount_ = 0;
    uint32_t queuedThisFrame_ = 0;
};

} // namespace reborn::audio
