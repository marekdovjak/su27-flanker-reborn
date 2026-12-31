#include "app/FlightVideo.h"

#include "app/Files.h"
#include "audio/SoundRecording.h"

#include <cstring>

namespace reborn::app
{

namespace
{
// A moment of the flight given in ms, as the display clock's refresh.
uint64_t refreshAt(int64_t ms, uint32_t clock)
{
    return (static_cast<uint64_t>(ms) * clock + 500) / 1000;
}
} // namespace

bool FlightVideo::fail(const std::string& path)
{
    if (!failed_)
    {
        platform::log(("Cannot write " + path + ": " + platform::lastError()).c_str());
    }

    failed_ = true;

    return false;
}

bool FlightVideo::open(const Options& options)
{
    if (options.video.empty())
    {
        return true;
    }

    path_ = options.video;
    soundPath_ = options.videoSound;
    clock_ = options.displayClock;
    every_ = options.videoEvery;
    first_ = refreshAt(options.videoFromMs, clock_);
    end_ = refreshAt(options.videoToMs, clock_);

    if (!file_.open(path_.c_str()))
    {
        return fail(path_);
    }

    open_ = true;

    return true;
}

bool FlightVideo::sound(uint64_t refresh, FlightAudio& audio)
{
    if (!open_ || soundPath_.empty())
    {
        return true;
    }

    rate_ = audio.recordingRate();

    const uint64_t until = refresh * rate_ / clock_;
    const uint64_t from = first_ * rate_ / clock_;
    const uint64_t end = end_ * rate_ / clock_;
    std::vector<int16_t> part(static_cast<size_t>(until - played_));

    audio.takeRecorded(part);

    for (const int16_t sample : part)
    {
        if (played_ >= from && played_ < end)
        {
            samples_.push_back(sample);
        }

        ++played_;
    }

    return true;
}

bool FlightVideo::picture(std::span<const uint8_t> rgba, int32_t width, int32_t height)
{
    const size_t row = static_cast<size_t>(width) * 4;

    if (pictures_ == 0)
    {
        width_ = width;
        height_ = height;

        const std::string head = "reborn-video 1 " + std::to_string(width) + " " + std::to_string(height) + " " +
                                 std::to_string(clock_) + "/" + std::to_string(every_) + "\n";

        if (!file_.write(head.data(), head.size()))
        {
            return fail(path_);
        }
    }

    if (width != width_ || height != height_)
    {
        platform::log("The video: the picture's size changed");
        failed_ = true;

        return false;
    }

    rows_.resize(rgba.size());

    for (size_t y = 0; y < static_cast<size_t>(height); ++y)
    {
        std::memcpy(rows_.data() + y * row, rgba.data() + (static_cast<size_t>(height) - 1 - y) * row, row);
    }

    if (!file_.write(rows_.data(), rows_.size()))
    {
        return fail(path_);
    }

    ++pictures_;

    return true;
}

bool FlightVideo::close()
{
    if (!open_)
    {
        return !failed_;
    }

    open_ = false;

    if (!file_.close())
    {
        fail(path_);
    }

    if (!soundPath_.empty())
    {
        // The samples' low byte first, whatever the machine's order.
        const auto head = audio::waveHead(rate_, static_cast<uint32_t>(samples_.size()));
        std::vector<uint8_t> bytes(head.begin(), head.end());

        bytes.reserve(bytes.size() + 2 * samples_.size());

        for (const int16_t sample : samples_)
        {
            bytes.push_back(static_cast<uint8_t>(static_cast<uint16_t>(sample)));
            bytes.push_back(static_cast<uint8_t>(static_cast<uint16_t>(sample) >> 8));
        }

        std::string error;

        if (!writeWholeFile(soundPath_, bytes, error))
        {
            platform::log(error.c_str());
            failed_ = true;
        }
    }

    platform::log(("The video: " + std::to_string(pictures_) + " pictures of " + std::to_string(width_) + " x " +
                   std::to_string(height_) + " into " + path_ +
                   (soundPath_.empty() ? ""
                                       : "; " + std::to_string(samples_.size()) + " samples of sound, " +
                                             std::to_string(rate_) + " a second, into " + soundPath_))
                      .c_str());

    return !failed_;
}

} // namespace reborn::app
