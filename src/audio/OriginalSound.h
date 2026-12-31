// The original style of the sound (.claude/docs/audio.md "The original style"): the original's own stream, 11,025
// samples a second, 8 bits, one channel, made a buffer of 4,096 samples at a time after a simulation frame when the
// output has played one: silence (0x80), the engine's sound resampled to its pitch and scaled to its volume by the
// engines' rpm, the highest warning's sound looped, the queued sounds once each, mixed by wrapping 8-bit sums, as the
// original's mixer makes them, bit for bit.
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

class OriginalSound
{
public:
    // A buffer's samples (the original's 4 buffers of 0x1000 bytes in a circle).
    static constexpr uint32_t kBufferSamples = 0x1000;
    // The buffers left silent after the program's start.
    static constexpr int32_t kSilentBuffers = 4;
    // At most so many sounds queued at once.
    static constexpr size_t kMostQueued = 6;
    // The looped voices: the engine (0) and the four warnings (1..4).
    static constexpr size_t kLoopedVoices = 5;

    // The sounds and the engine's tables (kept by the caller while this plays) and the output, started as the
    // original's (8 bits, 11,025 a second) and opened: the switches available when it starts. False without it.
    bool start(const SoundBank& bank, const data::SoundTables& tables, SoundOutput& output);
    // The player's aircraft placed: on with the engine.
    void startFlight();

    // A request of the steps (the sound key, a queued sound).
    void request(const sim::SoundRequest& request);
    // The sound key.
    void toggle();
    // A sound queued to be mixed once from the next buffer on, its samples shifted right by `shift`: when the sound
    // is on, the sound is there, fewer than 6 are queued and it was not queued since the last buffer; the gear's
    // waits two buffers, the flaps' and the air brake's one.
    void queue(uint8_t sound, int32_t shift);

    // The window left and back: the output closed, opened again (when it is had).
    void pause();
    void resume();

    // After a simulation frame (the original's per-picture update): when the sound is on, the output open and a
    // buffer played (at most one buffer waits), the next buffer mixed from the flight's state and put out. True when
    // a buffer was put.
    bool frame(const FlightState& state);

    // The latest buffer made (for the tests).
    const std::array<uint8_t, kBufferSamples>& buffer() const
    {
        return buffer_;
    }

    const SoundSwitches& switches() const
    {
        return switches_;
    }

    bool outputOpen() const
    {
        return open_;
    }

    size_t queued() const
    {
        return queuedCount_;
    }

private:
    struct Voice
    {
        uint32_t position = 0; // the next sample
        uint8_t sound = 0;
        int32_t shift = 0;
        int32_t delay = 0; // buffers to wait before it starts
    };

    void openOutput();
    void closeOutput();
    // The engine's sound made anew when the mean rpm moved by 5 or more; false when it is silent.
    bool remakeEngine(const FlightState& state);
    // The voice mixed into the buffer from its position: to the buffer's end, or to its sound's end (then true when
    // not looped: played out; looped from its start again until the buffer is full).
    bool mixVoice(Voice& voice, bool loop);
    std::span<const uint8_t> samplesOf(const Voice& voice) const;

    const SoundBank* bank_ = nullptr;
    const data::SoundTables* tables_ = nullptr;
    SoundOutput* output_ = nullptr;
    SoundSwitches switches_;
    bool open_ = false;
    int32_t silentLeft_ = kSilentBuffers;
    int32_t lastMeanRpm_ = -1;
    // The engine's sound as the original keeps it: room for twice its recording, resampled to the pitch.
    OwnedBytes engine_;
    uint32_t engineSize_ = 0;
    std::array<Voice, kLoopedVoices> looped_{};
    std::array<bool, kLoopedVoices> loopedThere_{};
    std::array<Voice, kMostQueued> queue_{};
    size_t queuedCount_ = 0;
    uint32_t queuedSinceBuffer_ = 0; // bit n: sound n queued since the last buffer
    std::array<uint8_t, kBufferSamples> buffer_{};
};

} // namespace reborn::audio
