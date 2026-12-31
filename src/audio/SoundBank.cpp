#include "audio/SoundBank.h"

#include "audio/SampleRoutines.h"

#include <new>

namespace reborn::audio
{

OwnedBytes::~OwnedBytes()
{
    free();
}

bool OwnedBytes::make(uint32_t size)
{
    free();

    if (size == 0)
    {
        return true;
    }

    bytes_ = new (std::nothrow) uint8_t[size]();

    if (bytes_ == nullptr)
    {
        return false;
    }

    size_ = size;

    return true;
}

void OwnedBytes::free()
{
    delete[] bytes_;
    bytes_ = nullptr;
    size_ = 0;
}

data::SoundError SoundBank::load(size_t number, std::span<const uint8_t> bytes)
{
    if (number >= data::kSoundCount)
    {
        return data::SoundError::Empty;
    }

    OwnedBytes& sound = sounds_[number];

    sound.free();

    const data::SoundError error = data::checkSound(bytes);

    if (error != data::SoundError::None)
    {
        return error;
    }

    if (!sound.make(static_cast<uint32_t>(bytes.size())))
    {
        return data::SoundError::Empty;
    }

    for (size_t i = 0; i < bytes.size(); ++i)
    {
        sound.data()[i] = bytes[i];
    }

    normaliseSamples(sound.data(), sound.size());

    return data::SoundError::None;
}

} // namespace reborn::audio
