#include "PlayerSound.h"

#include "FlightIo.h"

#include "sim/World.h"

#include <bit>
#include <optional>
#include <string_view>

namespace reborn::player
{

namespace
{
constexpr uint32_t bytesOf(audio::SampleFormat format)
{
    return format == audio::SampleFormat::Unsigned8 ? 1 : 4;
}

constexpr std::array<uint32_t, 9> kVolumes = {0, 4, 6, 10, 16, 25, 40, 63, 100}; // %
} // namespace

uint32_t volumeAfter(uint32_t percent, int steps)
{
    for (; steps > 0; --steps)
    {
        for (const uint32_t volume : kVolumes)
        {
            if (volume > percent)
            {
                percent = volume;
                break;
            }
        }
    }

    for (; steps < 0; ++steps)
    {
        for (size_t i = kVolumes.size(); i-- > 0;)
        {
            if (kVolumes[i] < percent)
            {
                percent = kVolumes[i];
                break;
            }
        }
    }

    return percent;
}

void PlayerSound::read(bridge::FolderFiles& files, const sim::World& world)
{
    // The sounds as the original finds a data file: FS.LBB, else the game's folder.
    for (size_t number = 0; number < data::kSoundCount; ++number)
    {
        const std::string_view name = data::soundFileName(number);
        audio::OwnedBytes held;
        std::span<const uint8_t> bytes;

        if (const std::optional<data::LibraryEntry> entry = world.game.fsLibrary.find(name))
        {
            if (held.make(entry->size) &&
                world.game.fsLibrary.read(*entry, {held.data(), held.size()}) == data::LibraryRead::Ok)
            {
                bytes = {held.data(), held.size()};
            }
        }
        else
        {
            bytes = files.file(name);
        }

        if (bank_.load(number, bytes) == data::SoundError::None)
        {
            ++had_;
            bytes_ += bytes.size();
        }
    }
}

void PlayerSound::start(const data::ProgramSettings& settings, bridge::FolderFiles& files, const sim::World& world)
{
    if (settings.sound == data::SoundSetting::Off || screen_.soundOpen == nullptr)
    {
        bridge::log(io_, "player.sound=off");
        return;
    }

    const std::optional<data::SoundTables> tables = data::readSoundTables(files.file("FSIM.LBB"));

    if (!tables)
    {
        bridge::log(io_, "player.sound=none: FSIM.LBB holds not the engine's tables");
        return;
    }

    tables_ = *tables;
    read(files, world);
    volume_ = settings.soundVolume;

    audio::SoundSettings sound;

    sound.style =
        settings.sound == data::SoundSetting::Original ? audio::SoundStyle::Original : audio::SoundStyle::Modern;
    sound.modern.latencyMs = settings.soundLatency;
    sound.modern.interpolation =
        settings.soundInterpolation == data::SoundInterpolation::Nearest  ? audio::Interpolation::Nearest
        : settings.soundInterpolation == data::SoundInterpolation::Linear ? audio::Interpolation::Linear
                                                                          : audio::Interpolation::Cubic;
    playing_ = sound_.start(sound, bank_, tables_, *this, world);

    bridge::Path line;

    line.add("player.sound=").add(playing_ ? data::soundSettingName(settings.sound) : "none: no stream");
    line.add(", ").number(sound.style == audio::SoundStyle::Original ? 11025u : kRate).add(" a second, volume ");
    line.number(volume_).add(" %, ").number(static_cast<uint32_t>(had_)).add(" of ");
    line.number(static_cast<uint32_t>(data::kSoundCount)).add(" sounds, ");
    line.number(static_cast<uint32_t>(bytes_ / 1024)).add(" KB");
    bridge::log(io_, line.view());
}

void PlayerSound::frame(const sim::World& world)
{
    if (!playing_)
    {
        return;
    }

    if (const int steps = screen_.soundSteps(screen_.context); steps != 0)
    {
        volume_ = volumeAfter(volume_, steps);
        volumeSet_ = true;
    }

    sound_.frame(world);
}

void PlayerSound::pause()
{
    if (open_)
    {
        sound_.pause();
        open_ = false;
        screen_.soundClose(screen_.context);
    }
}

void PlayerSound::resume()
{
    if (playing_ && !open_)
    {
        playing_ = start(format_, rate_);

        if (playing_)
        {
            sound_.resume();
        }
    }
}

void PlayerSound::end()
{
    if (open_)
    {
        open_ = false;
        screen_.soundClose(screen_.context);
    }

    if (playing_ && volumeSet_)
    {
        bridge::Path line;

        bridge::log(io_, line.add("player.volume=").number(volume_).add(" %, by the phone's keys").view());
    }

    playing_ = false;
}

bool PlayerSound::start(audio::SampleFormat format, uint32_t rate)
{
    format_ = format;
    rate_ = rate;
    open_ = screen_.soundOpen(screen_.context, rate);

    return open_;
}

void PlayerSound::put(std::span<const uint8_t> bytes)
{
    std::array<int16_t, 256> samples{};
    size_t count = 0;

    const auto add = [&](int32_t sample)
    {
        samples[count++] = static_cast<int16_t>(sample);

        if (count == samples.size())
        {
            screen_.soundPut(screen_.context, samples.data(), static_cast<unsigned>(count));
            count = 0;
        }
    };

    const int32_t volume = static_cast<int32_t>(volume_);

    if (format_ == audio::SampleFormat::Unsigned8)
    {
        for (const uint8_t byte : bytes)
        {
            add((static_cast<int32_t>(byte) - 0x80) * 256 * volume / 100);
        }
    }
    else
    {
        // The style's own floats, in this machine's order, within -1 and 1.
        const float gain = static_cast<float>(volume) * 327.67f;

        for (size_t i = 0; i + 4 <= bytes.size(); i += 4)
        {
            const std::array<uint8_t, 4> raw = {bytes[i], bytes[i + 1], bytes[i + 2], bytes[i + 3]};
            const int32_t sample = static_cast<int32_t>(std::bit_cast<float>(raw) * gain);

            add(sample > 32767 ? 32767 : sample < -32767 ? -32767 : sample);
        }
    }

    if (count > 0)
    {
        screen_.soundPut(screen_.context, samples.data(), static_cast<unsigned>(count));
    }
}

uint32_t PlayerSound::queuedBytes() const
{
    return screen_.soundQueued(screen_.context) * bytesOf(format_);
}

void PlayerSound::clear()
{
    screen_.soundClear(screen_.context);
}

uint32_t PlayerSound::gaps() const
{
    return screen_.soundGaps(screen_.context);
}

uint32_t PlayerSound::now() const
{
    return screen_.milliseconds(screen_.context);
}

} // namespace reborn::player
