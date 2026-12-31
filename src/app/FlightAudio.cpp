#include "app/FlightAudio.h"

#include "sim/World.h"

#include <string>
#include <vector>

namespace reborn::app
{

namespace
{
constexpr std::string_view kFsimName = "FSIM.LBB";
// A hidden window's flight (the tests) plays to no speaker.
constexpr const char* kSilentDriver = "dummy";
} // namespace

uint32_t FlightAudio::Output::deviceRate() const
{
    return platform::audioDeviceRate();
}

bool FlightAudio::Output::start(audio::SampleFormat format, uint32_t rate)
{
    return stream.open(format == audio::SampleFormat::Unsigned8 ? platform::AudioFormat::Unsigned8
                                                                : platform::AudioFormat::Float32,
                       rate);
}

void FlightAudio::Output::put(std::span<const uint8_t> bytes)
{
    stream.put(bytes);
}

uint32_t FlightAudio::Output::queuedBytes() const
{
    return stream.queuedBytes();
}

void FlightAudio::Output::clear()
{
    stream.clear();
}

uint32_t FlightAudio::Output::gaps() const
{
    return stream.gaps();
}

uint32_t FlightAudio::Output::now() const
{
    return static_cast<uint32_t>(platform::milliseconds());
}

FlightAudio::~FlightAudio()
{
    stop();
}

void FlightAudio::start(const Options& options, const data::ProgramSettings& settings, FolderFiles& files,
                        const sim::World& world)
{
    if (settings.sound == data::SoundSetting::Off)
    {
        platform::log("The sound: off");
        return;
    }

    const std::string driver = !options.audioDriver.empty() ? options.audioDriver
                               : options.hiddenWindow       ? kSilentDriver
                                                            : "";

    if (!options.video.empty())
    {
        recording_ = std::make_unique<audio::SoundRecording>();
    }
    else if (!platform::startAudio(driver.c_str()))
    {
        platform::log((std::string("The sound cannot be had: ") + platform::lastError()).c_str());
        return;
    }

    started_ = recording_ == nullptr;

    const std::optional<data::SoundTables> tables = data::readSoundTables(files.file(kFsimName));

    if (!tables)
    {
        platform::log("The sound: FSIM.LBB holds not the engine's tables; the flight is silent");
        return;
    }

    tables_ = *tables;

    // The sounds as the original finds a data file: FS.LBB, else the game folder.
    std::string missing;
    size_t had = 0;

    for (size_t number = 0; number < data::kSoundCount; ++number)
    {
        const std::string_view name = data::soundFileName(number);
        std::vector<uint8_t> bytes;

        if (const std::optional<data::LibraryEntry> entry = world.game.fsLibrary.find(name))
        {
            bytes.resize(entry->size);

            if (world.game.fsLibrary.read(*entry, bytes) != data::LibraryRead::Ok)
            {
                bytes.clear();
            }
        }
        else
        {
            const std::span<const uint8_t> file = files.file(name);

            bytes.assign(file.begin(), file.end());
        }

        const data::SoundError error = bank_.load(number, bytes);

        if (error == data::SoundError::None)
        {
            ++had;
        }
        else
        {
            missing += (missing.empty() ? "" : ", ") + std::string(name) +
                       (bytes.empty() ? "" : " (" + std::string(data::soundErrorText(error)) + ")");
        }
    }

    audio::SoundSettings sound;

    sound.style =
        settings.sound == data::SoundSetting::Original ? audio::SoundStyle::Original : audio::SoundStyle::Modern;
    sound.modern.latencyMs = settings.soundLatency;

    if (recording_ != nullptr)
    {
        // Enough ahead for the display clock's refresh.
        const uint32_t least = 1000 / options.displayClock + 2;

        sound.modern.latencyMs = sound.modern.latencyMs < least ? least : sound.modern.latencyMs;
    }

    sound.modern.interpolation =
        settings.soundInterpolation == data::SoundInterpolation::Nearest  ? audio::Interpolation::Nearest
        : settings.soundInterpolation == data::SoundInterpolation::Linear ? audio::Interpolation::Linear
                                                                          : audio::Interpolation::Cubic;

    audio::SoundOutput& output = recording_ != nullptr ? static_cast<audio::SoundOutput&>(*recording_)
                                                       : static_cast<audio::SoundOutput&>(output_);

    if (!sound_.start(sound, bank_, tables_, output, world))
    {
        platform::log(
            (std::string("The sound's output cannot be opened: ") + platform::lastError() + "; the flight is silent")
                .c_str());

        return;
    }

    const float gain = static_cast<float>(settings.soundVolume) / 100.0f;

    if (recording_ != nullptr)
    {
        recording_->setGain(gain);
    }
    else
    {
        output_.stream.setGain(gain);
    }

    playing_ = true;

    const bool original = sound.style == audio::SoundStyle::Original;

    platform::log(
        ("The sound: " + std::string(data::soundSettingName(settings.sound)) + " (" +
         (original ? std::string("11025 Hz, 8 bits, the original's mixer")
                   : std::to_string(recording_ != nullptr              ? recording_->rate()
                                    : platform::audioDeviceRate() != 0 ? platform::audioDeviceRate()
                                                                       : audio::ModernSound::kDefaultRate) +
                         " Hz, " + std::string(data::soundInterpolationName(settings.soundInterpolation)) + ", " +
                         std::to_string(sound.modern.latencyMs) + " ms ahead") +
         ") " + (recording_ != nullptr ? "into the video's file" : std::string("through ") + platform::audioDriver()) +
         ", volume " + std::to_string(settings.soundVolume) + " %; " + std::to_string(had) + " of " +
         std::to_string(data::kSoundCount) + " sounds" +
         (missing.empty() ? std::string() : " (missing: " + missing + ")"))
            .c_str());
}

void FlightAudio::change(const Options& options, const data::ProgramSettings& before,
                         const data::ProgramSettings& settings, FolderFiles& files, const sim::World& world,
                         bool paused)
{
    if (settings.sound != before.sound)
    {
        stop();
        start(options, settings, files, world);

        if (paused)
        {
            pause();
        }
    }
    else if (settings.soundVolume != before.soundVolume && playing_)
    {
        output_.stream.setGain(static_cast<float>(settings.soundVolume) / 100.0f);
    }
}

void FlightAudio::frame(const sim::World& world)
{
    if (playing_)
    {
        sound_.frame(world);
    }
}

void FlightAudio::refresh()
{
    if (playing_)
    {
        sound_.refresh();
    }
}

void FlightAudio::pause()
{
    if (playing_)
    {
        sound_.pause();
    }
}

void FlightAudio::resume()
{
    if (playing_)
    {
        sound_.resume();
    }
}

void FlightAudio::takeRecorded(std::span<int16_t> out)
{
    if (recording_ != nullptr)
    {
        recording_->take(out);
        return;
    }

    for (int16_t& sample : out)
    {
        sample = 0;
    }
}

uint32_t FlightAudio::recordingRate() const
{
    return recording_ != nullptr ? recording_->rate() : audio::SoundRecording::kRate;
}

void FlightAudio::stop()
{
    if (playing_ && output_.stream.isOpen())
    {
        platform::log(("The sound's gaps: " + std::to_string(output_.stream.gaps())).c_str());
    }

    playing_ = false;
    output_.stream.close();

    if (started_)
    {
        platform::stopAudio();
        started_ = false;
    }
}

} // namespace reborn::app
