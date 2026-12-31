// The report key's files (.claude/docs/app.md "The report key"): at a refresh of a flight in the window the modern
// picture read back, classic flat's picture of the same moment and the frame's file with its inputs, written into the
// user's folder's Screenshots\ on a thread of their own (the refresh does not wait for the files), the modern picture
// then copied to the clipboard.
#pragma once

#include "data/Palette.h"
#include "platform/Platform.h"

#include <atomic>
#include <cstdint>
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace reborn::app
{

// A report's pictures as the refresh had them.
struct ReportPictures
{
    std::string base;            // the files' path without their endings ("-modern.png", "-classic.png", "-frame.bmp")
    uint32_t step = 0;           // the step the pictures drew
    std::vector<uint8_t> modern; // RGBA, the bottom row first; empty: none
    int32_t width = 0;
    int32_t height = 0;
    std::vector<uint8_t> classic; // classic flat's 8-bit picture (its frame indices); empty: none
    int32_t classicWidth = 0;
    int32_t classicHeight = 0;
    data::FramePalette palette{}; // classic's palette after the picture's end
    std::vector<uint8_t> frame;   // the frame's file (frames.md); empty: none
    std::string missing;          // why something is missing
};

class Reports
{
public:
    Reports() = default;
    ~Reports();
    Reports(const Reports&) = delete;
    Reports& operator=(const Reports&) = delete;

    // The next report's base in the folder (made when missing): <folder>/<flight>-step<step>, -2, -3, ... when its
    // files are there already; empty when the folder cannot be made (logged).
    static std::string nextBase(const std::string& folder, const std::string& flight, uint32_t step);

    // The files written on a thread of their own.
    void start(ReportPictures pictures);
    // The reports done since: logged, and the latest one's modern picture copied to the clipboard through `window`
    // (null: not copied, the window hidden). Called at every refresh; `wait` waits for every report first.
    void poll(platform::Window* window, bool wait = false);

    // How many were written, how many failed.
    uint32_t written() const
    {
        return written_;
    }

    uint32_t failed() const
    {
        return failed_;
    }

private:
    struct Job
    {
        ReportPictures pictures;
        std::vector<uint8_t> modernPng;
        std::string log;
        bool ok = false;
        std::atomic<bool> done{false};
        std::thread thread;
    };

    static void write(Job& job);

    std::vector<std::unique_ptr<Job>> jobs_;
    uint32_t written_ = 0;
    uint32_t failed_ = 0;
};

} // namespace reborn::app
