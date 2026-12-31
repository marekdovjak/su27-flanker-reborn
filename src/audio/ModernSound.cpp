#include "audio/ModernSound.h"

#include "audio/SampleRoutines.h"
#include "core/X86.h"

namespace reborn::audio
{

namespace
{
// The engine's pitch and volume follow their targets within about this long (s).
constexpr float kEngineSmoothing = 0.03f;
// A warning's change and the sound's start and stop fade over this long (s).
constexpr float kFade = 0.008f;
// The sum stays as it is up to this level; above it it bends towards full scale.
constexpr float kLimitKnee = 0.8f;
// The longest a refresh makes at once (s): a late refresh does not make a long burst.
constexpr uint32_t kMostAheadDivisor = 4;
// Each gap heard has this much more made ahead (ms), up to what a refresh makes at once.
constexpr uint32_t kMoreAhead = 20;
constexpr uint32_t kMostAhead = 1000 / kMostAheadDivisor;
// The original's buffer (the queued sounds' waits are counted in them).
constexpr uint32_t kOriginalBuffer = 0x1000;
constexpr int64_t kGearWaitBuffers = 2;
constexpr int64_t kSwitchWaitBuffers = 1;

float signedSample(uint8_t sample)
{
    return static_cast<float>(static_cast<int8_t>(sample)) / 128.0f;
}

// The soft limit: the level kept up to the knee, then bent smoothly towards 1 (a rational tanh, flat from 3 on).
float limited(float value)
{
    const float magnitude = value < 0.0f ? -value : value;

    if (magnitude <= kLimitKnee)
    {
        return value;
    }

    float over = (magnitude - kLimitKnee) / (1.0f - kLimitKnee);

    if (over > 3.0f)
    {
        over = 3.0f;
    }

    const float bent = over * (27.0f + over * over) / (27.0f + 9.0f * over * over);
    const float result = kLimitKnee + (1.0f - kLimitKnee) * bent;

    return value < 0.0f ? -result : result;
}

float towards(float value, float target, float step)
{
    if (value < target)
    {
        return value + step >= target ? target : value + step;
    }

    return value - step <= target ? target : value - step;
}
} // namespace

void ModernSound::startWithoutOutput(const SoundBank& bank, const data::SoundTables& tables, uint32_t rate,
                                     const Settings& settings)
{
    bank_ = &bank;
    tables_ = &tables;
    settings_ = settings;
    aheadMs_ = settings.latencyMs;
    gaps_ = 0;
    follows_ = false;
    rate_ = rate != 0 ? rate : kDefaultRate;
    step_ = static_cast<double>(data::kSoundRate) / static_cast<double>(rate_);
    smoothing_ = 1.0f / (kEngineSmoothing * static_cast<float>(rate_));
    fade_ = 1.0f / (kFade * static_cast<float>(rate_));
    switches_ = {};
    switches_.available = true;
    paused_ = false;
    sounding_ = false;
    gate_ = 0.0f;
    enginePitch_ = 1.0f;
    engineVolume_ = 0.0f;
    enginePitchTarget_ = 1.0f;
    engineVolumeTarget_ = 0.0f;
    warningVoice_ = 0;

    for (size_t i = 0; i < kLoopedVoices; ++i)
    {
        looped_[i] = Voice{0.0, static_cast<uint8_t>(i), 0.0f, 0};
    }

    queuedCount_ = 0;
    queuedThisFrame_ = 0;
}

bool ModernSound::start(const SoundBank& bank, const data::SoundTables& tables, SoundOutput& output,
                        const Settings& settings)
{
    startWithoutOutput(bank, tables, output.deviceRate(), settings);

    if (!output.start(SampleFormat::Float32, rate_))
    {
        switches_.available = false;
        return false;
    }

    output_ = &output;

    return true;
}

void ModernSound::startFlight()
{
    switches_.startFlight();
}

void ModernSound::request(const sim::SoundRequest& request)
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

void ModernSound::toggle()
{
    switches_.toggle(bank_->has(0));
}

void ModernSound::queue(uint8_t sound, int32_t shift)
{
    if (!switches_.available || !switches_.on || sound >= data::kSoundCount || !bank_->has(sound) ||
        queuedCount_ >= kMostQueued)
    {
        return;
    }

    const uint32_t bit = 1u << sound;

    if ((queuedThisFrame_ & bit) != 0)
    {
        return;
    }

    queuedThisFrame_ |= bit;

    Voice& voice = queue_[queuedCount_++];

    voice = Voice{0.0, sound, 1.0f, 0};

    for (int32_t i = 0; i < shift && i < 8; ++i)
    {
        voice.gain *= 0.5f;
    }

    const int64_t buffers = sound == sim::kSoundGear                                    ? kGearWaitBuffers
                            : sound == sim::kSoundFlaps || sound == sim::kSoundAirbrake ? kSwitchWaitBuffers
                                                                                        : 0;

    voice.delay = buffers * kOriginalBuffer * rate_ / data::kSoundRate;
}

void ModernSound::pause()
{
    paused_ = true;
    follows_ = false;

    if (output_ != nullptr)
    {
        output_->clear();
    }
}

void ModernSound::resume()
{
    paused_ = false;
    top();
}

void ModernSound::frame(const FlightState& state)
{
    if (state.playerPlaced && state.running && state.playerOut)
    {
        switches_.on = false;
    }

    sounding_ = switches_.available && switches_.on && state.playerPlaced && state.running;

    // The engine: the pitch by the higher rpm, the volume by the mean, from the original's tables.
    const int32_t mean = core::x86::sar(core::x86::add(state.rpm[1], state.rpm[0]), 1);
    const int32_t high = state.rpm[1] <= state.rpm[0] ? state.rpm[0] : state.rpm[1];

    if (switches_.engine && bank_->has(0) && mean >= 1)
    {
        const int16_t pitch =
            tableValue(tables_->enginePitch.data(), data::kEnginePitchPairs, static_cast<int16_t>(high));
        const int16_t volume =
            tableValue(tables_->engineVolume.data(), data::kEngineVolumePairs, static_cast<int16_t>(mean));

        enginePitchTarget_ = pitch > 0 ? static_cast<float>(pitch) / kUnitGain : enginePitchTarget_;
        engineVolumeTarget_ = volume > 0 ? static_cast<float>(volume) / kUnitGain : 0.0f;

        if (engineVolume_ == 0.0f)
        {
            enginePitch_ = enginePitchTarget_; // a start at its pitch, not a slide up to it
        }
    }
    else
    {
        engineVolumeTarget_ = 0.0f;
    }

    // The highest warning there is.
    warningVoice_ = 0;

    for (size_t warning = kLoopedVoices - 1; warning >= 1; --warning)
    {
        if ((state.warnings & (1u << warning)) != 0 && bank_->has(warning))
        {
            warningVoice_ = warning;
            break;
        }
    }

    queuedThisFrame_ = 0; // this frame's requests were taken before it
    top();
}

void ModernSound::refresh()
{
    top();
}

void ModernSound::top()
{
    if (output_ == nullptr || paused_)
    {
        return;
    }

    // The refreshes come too far apart for what is made ahead (a slow device): more from now on. A gap after a pause or
    // after a longer stop than any amount made ahead would last (a loading, a window dragged) says nothing of that.
    const uint32_t gaps = output_->gaps();
    const uint32_t now = output_->now();

    if (gaps != gaps_ && follows_ && now - toppedAt_ <= kMostAhead && aheadMs_ < kMostAhead)
    {
        aheadMs_ = aheadMs_ + kMoreAhead < kMostAhead ? aheadMs_ + kMoreAhead : kMostAhead;
    }

    gaps_ = gaps;
    toppedAt_ = now;
    follows_ = true;

    const uint32_t wanted = aheadMs_ * rate_ / 1000;
    const uint32_t queued = output_->queuedBytes() / sizeof(float);

    if (queued >= wanted)
    {
        return;
    }

    uint32_t left = wanted - queued;

    if (left > rate_ / kMostAheadDivisor)
    {
        left = rate_ / kMostAheadDivisor;
    }

    std::array<float, 512> chunk{};

    while (left > 0)
    {
        const uint32_t count = left < chunk.size() ? left : static_cast<uint32_t>(chunk.size());
        const std::span<float> part(chunk.data(), count);

        render(part);
        output_->put(std::span<const uint8_t>(reinterpret_cast<const uint8_t*>(chunk.data()), count * sizeof(float)));
        left -= count;
    }
}

float ModernSound::sampleAt(std::span<const uint8_t> sound, double position, bool looped) const
{
    const int64_t size = static_cast<int64_t>(sound.size());
    const int64_t whole = static_cast<int64_t>(position);
    const float fraction = static_cast<float>(position - static_cast<double>(whole));

    const auto at = [&](int64_t index) -> float
    {
        if (looped)
        {
            index %= size;

            if (index < 0)
            {
                index += size;
            }
        }
        else if (index < 0 || index >= size)
        {
            return 0.0f;
        }

        return signedSample(sound[static_cast<size_t>(index)]);
    };

    switch (settings_.interpolation)
    {
    case Interpolation::Nearest:
        return at(whole);

    case Interpolation::Linear:
    {
        const float a = at(whole);

        return a + (at(whole + 1) - a) * fraction;
    }

    case Interpolation::Cubic:
    {
        const float p0 = at(whole - 1);
        const float p1 = at(whole);
        const float p2 = at(whole + 1);
        const float p3 = at(whole + 2);

        return p1 + 0.5f * fraction *
                        (p2 - p0 +
                         fraction * (2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3 + fraction * (3.0f * (p1 - p2) + p3 - p0)));
    }
    }

    return 0.0f;
}

void ModernSound::render(std::span<float> out)
{
    const float gateTarget = sounding_ ? 1.0f : 0.0f;

    for (float& sample : out)
    {
        gate_ = towards(gate_, gateTarget, fade_);

        if (gate_ == 0.0f && gateTarget == 0.0f)
        {
            sample = 0.0f; // silent: every voice stays where it is
            continue;
        }

        float sum = 0.0f;

        // The engine.
        enginePitch_ += (enginePitchTarget_ - enginePitch_) * smoothing_;
        engineVolume_ += (engineVolumeTarget_ - engineVolume_) * smoothing_;

        if (engineVolume_ < 1e-5f && engineVolumeTarget_ == 0.0f)
        {
            engineVolume_ = 0.0f;
        }

        const std::span<const uint8_t> engine = bank_->sound(0);

        if (engineVolume_ > 0.0f && !engine.empty())
        {
            Voice& voice = looped_[0];

            sum += sampleAt(engine, voice.position, true) * engineVolume_;
            voice.position += step_ * enginePitch_;

            const double size = static_cast<double>(engine.size());

            while (voice.position >= size)
            {
                voice.position -= size;
            }
        }

        // The warnings: the highest faded in, the others out, each where it was.
        for (size_t warning = 1; warning < kLoopedVoices; ++warning)
        {
            Voice& voice = looped_[warning];

            voice.gain = towards(voice.gain, warning == warningVoice_ ? 1.0f : 0.0f, fade_);

            const std::span<const uint8_t> sound = bank_->sound(warning);

            if (voice.gain > 0.0f && !sound.empty())
            {
                sum += sampleAt(sound, voice.position, true) * voice.gain;
                voice.position += step_;

                const double size = static_cast<double>(sound.size());

                while (voice.position >= size)
                {
                    voice.position -= size;
                }
            }
        }

        // The queued sounds, once each.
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
                const std::span<const uint8_t> sound = bank_->sound(voice.sound);

                sum += sampleAt(sound, voice.position, false) * voice.gain;
                voice.position += step_;
                done = voice.position >= static_cast<double>(sound.size()) + 2.0;
            }

            if (!done)
            {
                queue_[kept++] = voice;
            }
        }

        queuedCount_ = kept;
        sample = limited(sum * gate_);
    }
}

} // namespace reborn::audio
