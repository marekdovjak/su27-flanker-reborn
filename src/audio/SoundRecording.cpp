#include "audio/SoundRecording.h"

#include <bit>

namespace reborn::audio
{

namespace
{
constexpr uint32_t kSampleBytes = 2;

uint32_t bytesOf(SampleFormat format)
{
    return format == SampleFormat::Unsigned8 ? 1 : 4;
}
} // namespace

bool SoundRecording::start(SampleFormat format, uint32_t rate)
{
    format_ = format;
    rate_ = rate;
    clear();

    return rate != 0;
}

void SoundRecording::add(float sample)
{
    if (count_ == kRoom)
    {
        return;
    }

    float value = sample * gain_ * 32767.0f;

    value = value > 32767.0f ? 32767.0f : value < -32767.0f ? -32767.0f : value;
    waiting_[(first_ + count_) % kRoom] = static_cast<int16_t>(value < 0.0f ? value - 0.5f : value + 0.5f);
    ++count_;
}

void SoundRecording::put(std::span<const uint8_t> bytes)
{
    if (format_ == SampleFormat::Unsigned8)
    {
        for (const uint8_t byte : bytes)
        {
            add(static_cast<float>(static_cast<int32_t>(byte) - 0x80) / 128.0f);
        }

        return;
    }

    // The style's own floats, in this machine's order.
    for (size_t i = 0; i + 4 <= bytes.size(); i += 4)
    {
        const std::array<uint8_t, 4> raw = {bytes[i], bytes[i + 1], bytes[i + 2], bytes[i + 3]};

        add(std::bit_cast<float>(raw));
    }
}

uint32_t SoundRecording::queuedBytes() const
{
    return static_cast<uint32_t>(count_) * bytesOf(format_);
}

void SoundRecording::clear()
{
    first_ = 0;
    count_ = 0;
}

void SoundRecording::take(std::span<int16_t> out)
{
    for (int16_t& sample : out)
    {
        if (count_ == 0)
        {
            sample = 0;
            continue;
        }

        sample = waiting_[first_];
        first_ = (first_ + 1) % kRoom;
        --count_;
    }
}

std::array<uint8_t, kWaveHeadSize> waveHead(uint32_t rate, uint32_t samples)
{
    std::array<uint8_t, kWaveHeadSize> head{};
    size_t at = 0;

    const auto text = [&](const char (&word)[5])
    {
        for (size_t i = 0; i < 4; ++i)
        {
            head[at++] = static_cast<uint8_t>(word[i]);
        }
    };

    const auto number = [&](uint32_t value, size_t bytes)
    {
        for (size_t i = 0; i < bytes; ++i)
        {
            head[at++] = static_cast<uint8_t>(value >> (8 * i));
        }
    };

    const uint32_t data = samples * kSampleBytes;

    text("RIFF");
    number(static_cast<uint32_t>(kWaveHeadSize) - 8 + data, 4);
    text("WAVE");
    text("fmt ");
    number(16, 4);
    number(1, 2); // PCM
    number(1, 2); // one channel
    number(rate, 4);
    number(rate * kSampleBytes, 4);
    number(kSampleBytes, 2);
    number(8 * kSampleBytes, 2);
    text("data");
    number(data, 4);

    return head;
}

} // namespace reborn::audio
