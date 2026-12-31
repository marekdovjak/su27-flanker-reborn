// The sound of a flight written instead of played (.claude/docs/audio.md "The sound recorded"): an output whose device
// is the caller's clock. What a style puts waits as in a sound card's stream; the caller takes the samples played
// since it asked last, 16 bits each, silence where nothing waited. The head of a WAV file for them.
#pragma once

#include "audio/SoundOutput.h"
#include "core/Types.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace reborn::audio
{

class SoundRecording final : public SoundOutput
{
public:
    // The rate given to a style that takes its device's.
    static constexpr uint32_t kRate = 48000;
    // The samples that may wait (the longest latency is half a second); more are dropped.
    static constexpr size_t kRoom = kRate;

    uint32_t deviceRate() const override
    {
        return kRate;
    }

    bool start(SampleFormat format, uint32_t rate) override;
    void put(std::span<const uint8_t> bytes) override;
    uint32_t queuedBytes() const override;
    void clear() override;

    // The volume, 1 as it is.
    void setGain(float gain)
    {
        gain_ = gain;
    }

    // The samples a second as the style started it.
    uint32_t rate() const
    {
        return rate_;
    }

    // The next `out.size()` samples played.
    void take(std::span<int16_t> out);

private:
    void add(float sample);

    std::array<int16_t, kRoom> waiting_{}; // a circle
    size_t first_ = 0;
    size_t count_ = 0;
    SampleFormat format_ = SampleFormat::Float32;
    uint32_t rate_ = kRate;
    float gain_ = 1.0f;
};

// The head of a WAV file of `samples` samples: one channel, 16 bits.
inline constexpr size_t kWaveHeadSize = 44;
std::array<uint8_t, kWaveHeadSize> waveHead(uint32_t rate, uint32_t samples);

} // namespace reborn::audio
