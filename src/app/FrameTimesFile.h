// --frame-times: each refresh's times written as data's frame times, and the renderer's GPU time measured by timer
// queries where the context has them; a refresh's line waits for its GPU time (a few refreshes) before it is written
// (.claude/docs/app.md "The frame times").
#pragma once

#include "data/FrameTimes.h"
#include "platform/Platform.h"
#include "render/gl/Gl.h"

#include <array>
#include <deque>
#include <string>

namespace reborn::app
{

// The GPU's time of a stretch of drawing: queries in a ring, their results read when the GPU has them.
class GpuTimer
{
public:
    // Off without timer queries.
    void create(const render::gl::Functions& functions);
    void destroy();

    bool on() const
    {
        return gl_ != nullptr;
    }

    // A stretch begun and ended: true when it is measured (a query was free).
    bool begin();
    void end();
    // The oldest stretch's time in µs when the GPU has it (-1: void, a disjoint result); false while it has not.
    // With `wait` the driver is asked until it has.
    bool oldest(int64_t& us, bool wait);

private:
    static constexpr size_t kQueries = 32;
    const render::gl::Functions* gl_ = nullptr;
    std::array<render::gl::GLuint, kQueries> queries_{};
    size_t first_ = 0; // the oldest pending
    size_t count_ = 0; // pending (begun and ended, or begun)
};

class FrameTimesFile
{
public:
    // The file made and its head written; false with the reason logged.
    bool open(const std::string& path, const data::FrameTimesHead& head);

    bool isOpen() const
    {
        return open_;
    }

    // A refresh's record; `gpuPending`: its GPU time comes from the timer.
    void add(const data::FrameTimeRecord& record, bool gpuPending);
    // The records whose GPU time the timer has now written (all with `wait`).
    void flush(GpuTimer& timer, bool wait);
    // The rest written and the file closed; false when a line could not be written (logged).
    bool close(GpuTimer& timer);

private:
    struct Pending
    {
        data::FrameTimeRecord record;
        bool gpuPending = false;
    };

    bool write(const data::FrameTimeRecord& record);

    platform::OutputFile file_;
    std::string path_;
    std::deque<Pending> pending_;
    bool open_ = false;
    bool failed_ = false;
};

} // namespace reborn::app
