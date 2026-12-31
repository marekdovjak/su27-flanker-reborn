// The game's sounds as both styles play them (.claude/docs/audio.md "The sounds' files"): each of data's 17 sounds as
// the original loads it, made signed and brought to its loudness (normaliseSamples); a sound the game has not
// (snd08.snd in SCE 1.5) or that is damaged stays missing and is never played, as in the original.
#pragma once

#include "core/Types.h"
#include "data/Sound.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace reborn::audio
{

// Bytes owned (freed with their owner).
class OwnedBytes
{
public:
    OwnedBytes() = default;
    OwnedBytes(const OwnedBytes&) = delete;
    OwnedBytes& operator=(const OwnedBytes&) = delete;
    ~OwnedBytes();

    // `size` bytes, zero; false when the memory cannot be had (then empty).
    bool make(uint32_t size);
    void free();

    uint8_t* data() const
    {
        return bytes_;
    }

    uint32_t size() const
    {
        return size_;
    }

    bool empty() const
    {
        return size_ == 0;
    }

private:
    uint8_t* bytes_ = nullptr;
    uint32_t size_ = 0;
};

class SoundBank
{
public:
    // A sound from its file's bytes (data's checkSound, then normalised); data::SoundError::None when it is had. A
    // sound that is refused stays missing. A number past data::kSoundCount is refused as Empty.
    data::SoundError load(size_t number, std::span<const uint8_t> bytes);

    bool has(size_t number) const
    {
        return number < data::kSoundCount && !sounds_[number].empty();
    }

    // The sound's signed samples (empty when missing).
    std::span<const uint8_t> sound(size_t number) const
    {
        return has(number) ? std::span<const uint8_t>(sounds_[number].data(), sounds_[number].size())
                           : std::span<const uint8_t>();
    }

private:
    std::array<OwnedBytes, data::kSoundCount> sounds_{};
};

} // namespace reborn::audio
