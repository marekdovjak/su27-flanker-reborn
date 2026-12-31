#include "data/Sound.h"

#include "data/PeImage.h"

namespace reborn::data
{

namespace
{
constexpr std::array<std::string_view, kSoundCount> kSoundNames = {
    "snd00.snd", "snd01.snd", "snd02.snd", "snd03.snd", "snd04.snd", "snd05.snd", "snd06.snd", "snd07.snd", "snd08.snd",
    "snd09.snd", "snd10.snd", "snd11.snd", "snd12.snd", "snd13.snd", "snd14.snd", "snd15.snd", "snd16.snd",
};

template <size_t Count>
bool shortsAt(const PeImage& image, uint32_t address, std::array<int16_t, Count>& out)
{
    const std::optional<std::span<const uint8_t>> bytes = image.bytesAt(address, static_cast<uint32_t>(2 * Count));

    if (!bytes)
    {
        return false;
    }

    for (size_t i = 0; i < Count; ++i)
    {
        out[i] = static_cast<int16_t>(static_cast<uint16_t>((*bytes)[2 * i] | (*bytes)[2 * i + 1] << 8));
    }

    return true;
}
} // namespace

std::string_view soundErrorText(SoundError error)
{
    switch (error)
    {
    case SoundError::None:
        return "no error";
    case SoundError::Empty:
        return "no samples";
    case SoundError::TooLong:
        return "longer than 65,535 samples";
    }

    return "unknown";
}

std::string_view soundFileName(size_t number)
{
    return number < kSoundCount ? kSoundNames[number] : std::string_view();
}

SoundError checkSound(std::span<const uint8_t> bytes)
{
    if (bytes.empty())
    {
        return SoundError::Empty;
    }

    if (bytes.size() > kMaxSoundBytes)
    {
        return SoundError::TooLong;
    }

    return SoundError::None;
}

std::optional<SoundTables> readSoundTables(std::span<const uint8_t> fsim)
{
    const std::optional<PeImage> image = PeImage::parse(fsim);

    if (!image)
    {
        return std::nullopt;
    }

    SoundTables tables;

    if (!shortsAt(*image, kEnginePitchTableAddress, tables.enginePitch) ||
        !shortsAt(*image, kEngineVolumeTableAddress, tables.engineVolume))
    {
        return std::nullopt;
    }

    return tables;
}

} // namespace reborn::data
