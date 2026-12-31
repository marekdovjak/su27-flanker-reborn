#include "audio/OriginalSound.h"

#include "audio/SampleRoutines.h"
#include "core/X86.h"

namespace reborn::audio
{

namespace
{
constexpr uint8_t kSilence = 0x80;
// The engine's sound is made anew when the mean rpm moved by this much.
constexpr int32_t kRpmStep = 5;
// The queued sounds that wait before they start, and how many buffers.
constexpr uint8_t kGearSound = sim::kSoundGear;
constexpr int32_t kGearDelay = 2;
constexpr int32_t kSwitchDelay = 1; // the flaps' and the air brake's
} // namespace

bool OriginalSound::start(const SoundBank& bank, const data::SoundTables& tables, SoundOutput& output)
{
    bank_ = &bank;
    tables_ = &tables;
    output_ = &output;
    switches_ = {};
    open_ = false;
    queuedCount_ = 0;
    queuedSinceBuffer_ = 0;

    // Started again in a flight (the style chosen again): the engine is the bare recording, to be made for the rpm
    // of now, which may stand where it stood.
    lastMeanRpm_ = -1;

    // The engine's sound: its recording copied into room for twice it (the resampling at a lower pitch makes it
    // longer).
    const std::span<const uint8_t> engine = bank.sound(0);

    engineSize_ = 0;

    if (!engine.empty() && engine_.make(static_cast<uint32_t>(engine.size()) * 2))
    {
        for (size_t i = 0; i < engine.size(); ++i)
        {
            engine_.data()[i] = engine[i];
        }

        engineSize_ = static_cast<uint32_t>(engine.size());
    }

    for (size_t i = 0; i < kLoopedVoices; ++i)
    {
        looped_[i] = Voice{0, static_cast<uint8_t>(i), 0, 0};
        loopedThere_[i] = i == 0 ? engineSize_ != 0 : bank.has(i);
    }

    if (!output.start(SampleFormat::Unsigned8, data::kSoundRate))
    {
        return false;
    }

    switches_.available = true;
    openOutput();

    return true;
}

void OriginalSound::startFlight()
{
    if (switches_.available)
    {
        openOutput();
    }

    switches_.startFlight();
}

void OriginalSound::request(const sim::SoundRequest& request)
{
    if (request.sound == sim::SoundRequests::kSoundKey)
    {
        toggle();
    }
    else
    {
        queue(request.sound, request.shift);
    }
}

void OriginalSound::toggle()
{
    switch (switches_.toggle(engineSize_ != 0))
    {
    case SoundSwitches::Output::Open:
        openOutput();
        break;
    case SoundSwitches::Output::Close:
        closeOutput();
        break;
    case SoundSwitches::Output::Keep:
        break;
    }
}

void OriginalSound::queue(uint8_t sound, int32_t shift)
{
    if (!switches_.available || !switches_.on || sound >= data::kSoundCount || !bank_->has(sound) ||
        queuedCount_ >= kMostQueued)
    {
        return;
    }

    const uint32_t bit = 1u << sound;

    if ((queuedSinceBuffer_ & bit) != 0)
    {
        return;
    }

    queuedSinceBuffer_ |= bit;

    Voice& voice = queue_[queuedCount_++];

    voice = Voice{0, sound, shift, 0};

    if (sound == kGearSound)
    {
        voice.delay = kGearDelay;
    }
    else if (sound == sim::kSoundFlaps || sound == sim::kSoundAirbrake)
    {
        voice.delay = kSwitchDelay;
    }
}

void OriginalSound::pause()
{
    if (switches_.available)
    {
        closeOutput();
    }
}

void OriginalSound::resume()
{
    if (switches_.available)
    {
        openOutput();
    }
}

void OriginalSound::openOutput()
{
    if (open_)
    {
        return;
    }

    // The original writes its first two buffers of silence at the opening; the next frame fills the second before it
    // plays: one of silence put now, the next made at the next frame.
    open_ = true;
    buffer_.fill(kSilence);
    output_->put(buffer_);
}

void OriginalSound::closeOutput()
{
    if (!open_)
    {
        return;
    }

    open_ = false;
    output_->clear();
}

std::span<const uint8_t> OriginalSound::samplesOf(const Voice& voice) const
{
    if (voice.sound == 0)
    {
        return std::span<const uint8_t>(engine_.data(), engineSize_);
    }

    return bank_->sound(voice.sound);
}

bool OriginalSound::mixVoice(Voice& voice, bool loop)
{
    const std::span<const uint8_t> samples = samplesOf(voice);

    if (samples.empty())
    {
        return false;
    }

    const int32_t size = static_cast<int32_t>(samples.size());
    uint32_t offset = 0;

    for (;;)
    {
        if (voice.position >= static_cast<uint32_t>(size))
        {
            // Past its sound (the original's engine position in 32 bits could get there; it never does with the
            // game's sounds): from the start.
            voice.position = 0;
        }

        const int32_t count = size - static_cast<int32_t>(voice.position);
        const uint32_t end = static_cast<uint32_t>(count) + offset;

        if (end > kBufferSamples)
        {
            const int32_t rest = static_cast<int32_t>(kBufferSamples - offset);

            mixSamples(buffer_.data() + offset, samples.data() + voice.position, rest, voice.shift);
            voice.position += static_cast<uint32_t>(rest);

            return false;
        }

        mixSamples(buffer_.data() + offset, samples.data() + voice.position, count, voice.shift);

        if (!loop)
        {
            return true;
        }

        voice.position = 0;
        offset = end;

        if (end >= kBufferSamples)
        {
            return false;
        }
    }
}

bool OriginalSound::remakeEngine(const FlightState& state)
{
    using namespace core::x86;
    const int32_t mean = sar(add(state.rpm[1], state.rpm[0]), 1);
    const int32_t change = sub(lastMeanRpm_, mean);
    const int32_t sign = sar(change, 31);

    if (sub(change ^ sign, sign) < kRpmStep)
    {
        return true;
    }

    lastMeanRpm_ = mean;

    if (mean < 1)
    {
        return false;
    }

    const int32_t high = state.rpm[1] <= state.rpm[0] ? state.rpm[0] : state.rpm[1];
    const int16_t pitch = tableValue(tables_->enginePitch.data(), data::kEnginePitchPairs, static_cast<int16_t>(high));
    const int16_t volume =
        tableValue(tables_->engineVolume.data(), data::kEngineVolumePairs, static_cast<int16_t>(mean));
    const Division<int32_t> sized = idiv<int32_t>(shl(static_cast<int32_t>(bank_->sound(0).size()), 14), pitch);
    const int32_t size = sized.quotient;

    // A pitch the game's table never gives (0, below half, negative) would fault or overrun: the sound kept as it is.
    if (sized.faulted() || size < 1 || static_cast<uint32_t>(size) > engine_.size())
    {
        return true;
    }

    Voice& voice = looped_[0];
    const Division<int32_t> position =
        idiv<int32_t>(mul(static_cast<int32_t>(voice.position), size), static_cast<int32_t>(engineSize_));

    voice.position = position.faulted() ? 0 : static_cast<uint32_t>(position.quotient);
    engineSize_ = static_cast<uint32_t>(size);

    const std::span<const uint8_t> source = bank_->sound(0);

    resampleNearest(engine_.data(), size, source.data(), static_cast<int32_t>(source.size()));
    scaleSamples(engine_.data(), size, volume);

    return true;
}

bool OriginalSound::frame(const FlightState& state)
{
    if (!switches_.available || !switches_.on || !open_)
    {
        return false;
    }

    // A buffer is free when the output has played one: at most one waits.
    if (output_->queuedBytes() > kBufferSamples)
    {
        return false;
    }

    queuedSinceBuffer_ = 0;
    buffer_.fill(kSilence);

    if (silentLeft_ > 0)
    {
        --silentLeft_;
        output_->put(buffer_);

        return true;
    }

    if (state.playerPlaced && state.running)
    {
        if (state.playerOut)
        {
            switches_.on = false;
            closeOutput();

            return false;
        }

        if (switches_.engine && loopedThere_[0] && remakeEngine(state))
        {
            mixVoice(looped_[0], true);
        }

        // The highest warning there is, looped: a missile launched, a radar locked on, the caution, the master.
        uint16_t loaded = 0;

        for (size_t i = 0; i < kLoopedVoices; ++i)
        {
            loaded = static_cast<uint16_t>(loaded | (loopedThere_[i] ? 1u << i : 0u));
        }

        const uint16_t warnings = static_cast<uint16_t>(state.warnings & loaded);

        for (size_t warning = kLoopedVoices - 1; warning >= 1; --warning)
        {
            if ((warnings & (1u << warning)) != 0)
            {
                mixVoice(looped_[warning], true);
                break;
            }
        }

        // The queued sounds: each waits its buffers, then plays until it is out.
        size_t kept = 0;

        for (size_t i = 0; i < queuedCount_; ++i)
        {
            Voice& voice = queue_[i];
            bool done = false;

            if (voice.delay > 0)
            {
                --voice.delay;
            }
            else
            {
                done = mixVoice(voice, false);
            }

            if (!done)
            {
                queue_[kept++] = voice;
            }
        }

        queuedCount_ = kept;
    }

    output_->put(buffer_);

    return true;
}

} // namespace reborn::audio
