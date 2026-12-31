// A flight drawn into a file, picture by picture, with its sound (.claude/docs/app.md "The flight's video"): the
// refreshes of the display clock from a time to a time of the flight, each picture as shown, and the samples played
// in the same time.
#pragma once

#include "app/CommandLine.h"
#include "app/FlightAudio.h"
#include "platform/Platform.h"

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace reborn::app
{

class FlightVideo
{
public:
    // The files made (--video, --video-sound); false with the reason logged. Not open without the options.
    bool open(const Options& options);

    bool isOpen() const
    {
        return open_;
    }

    // Whether the refresh's picture is written; the last one is past.
    bool wanted(uint64_t refresh) const
    {
        return open_ && refresh >= first_ && refresh < end_ && (refresh - first_) % every_ == 0;
    }

    bool past(uint64_t refresh) const
    {
        return open_ && refresh >= end_;
    }

    // The sound played until the refresh (before its own frame is heard); false when it cannot be written (logged).
    bool sound(uint64_t refresh, FlightAudio& audio);
    // A picture: R, G, B, A, the bottom row first, as GL gives it.
    bool picture(std::span<const uint8_t> rgba, int32_t width, int32_t height);
    // The files' ends (the sound's length into its head); false when something could not be written (logged).
    bool close();

private:
    bool fail(const std::string& path);

    std::string path_;
    std::string soundPath_;
    platform::OutputFile file_;
    std::vector<uint8_t> rows_;
    std::vector<int16_t> samples_;
    uint64_t first_ = 0;
    uint64_t end_ = 0;
    uint64_t every_ = 1;
    uint32_t clock_ = 0;
    uint32_t rate_ = 0;
    uint64_t played_ = 0; // samples since the flight's start
    int32_t width_ = 0;
    int32_t height_ = 0;
    uint64_t pictures_ = 0;
    bool open_ = false;
    bool failed_ = false;
};

} // namespace reborn::app
