#include "app/FrameTimesFile.h"

#include <array>

namespace reborn::app
{

using namespace render::gl;

void GpuTimer::create(const Functions& functions)
{
    destroy();

    if (!functions.features.timerQueries)
    {
        return;
    }

    gl_ = &functions;
    gl_->genQueries(static_cast<GLsizei>(kQueries), queries_.data());
    first_ = 0;
    count_ = 0;
}

void GpuTimer::destroy()
{
    if (gl_ != nullptr)
    {
        gl_->deleteQueries(static_cast<GLsizei>(kQueries), queries_.data());
        gl_ = nullptr;
    }

    count_ = 0;
}

bool GpuTimer::begin()
{
    if (gl_ == nullptr || count_ == kQueries)
    {
        return false;
    }

    gl_->beginQuery(kTimeElapsed, queries_[(first_ + count_) % kQueries]);
    ++count_;

    return true;
}

void GpuTimer::end()
{
    gl_->endQuery(kTimeElapsed);
}

bool GpuTimer::oldest(int64_t& us, bool wait)
{
    if (gl_ == nullptr || count_ == 0)
    {
        return false;
    }

    const GLuint query = queries_[first_];
    GLuint available = 0;

    gl_->getQueryObjectuiv(query, kQueryResultAvailable, &available);

    if (available == 0 && !wait)
    {
        return false;
    }

    GLuint64 ns = 0;

    gl_->getQueryObjectui64v(query, kQueryResult, &ns);
    us = static_cast<int64_t>(ns / 1000);

    if (gl_->features.timerDisjoint)
    {
        GLint disjoint = 0;

        gl_->getIntegerv(kGpuDisjoint, &disjoint);

        if (disjoint != 0)
        {
            us = -1;
        }
    }

    first_ = (first_ + 1) % kQueries;
    --count_;

    return true;
}

bool FrameTimesFile::open(const std::string& path, const data::FrameTimesHead& head)
{
    path_ = path;

    if (!file_.open(path.c_str()))
    {
        platform::log((path + ": the frame times cannot be written (" + platform::lastError() + ")").c_str());
        return false;
    }

    std::array<char, 1024> text{};
    const size_t length = data::formatFrameTimesHead(head, text);

    if (length == 0 || !file_.write(text.data(), length))
    {
        platform::log((path + ": the frame times cannot be written (" + platform::lastError() + ")").c_str());
        file_.close();

        return false;
    }

    open_ = true;

    return true;
}

void FrameTimesFile::add(const data::FrameTimeRecord& record, bool gpuPending)
{
    if (open_)
    {
        pending_.push_back({record, gpuPending});
    }
}

void FrameTimesFile::flush(GpuTimer& timer, bool wait)
{
    while (!pending_.empty())
    {
        Pending& front = pending_.front();

        if (front.gpuPending)
        {
            int64_t us = -1;

            if (!timer.oldest(us, wait))
            {
                if (!timer.on() || wait)
                {
                    front.gpuPending = false; // no result will come
                }
                else
                {
                    return;
                }
            }
            else
            {
                front.record.gpuUs = us;
                front.gpuPending = false;
            }
        }

        write(front.record);
        pending_.pop_front();
    }
}

bool FrameTimesFile::write(const data::FrameTimeRecord& record)
{
    std::array<char, data::kMaxFrameTimeLine> line{};
    const size_t length = data::formatFrameTimeRecord(record, line);

    if (!failed_ && (length == 0 || !file_.write(line.data(), length)))
    {
        platform::log((path_ + ": a refresh's times cannot be written (" + platform::lastError() + ")").c_str());
        failed_ = true;
    }

    return !failed_;
}

bool FrameTimesFile::close(GpuTimer& timer)
{
    if (!open_)
    {
        return true;
    }

    flush(timer, true);
    open_ = false;

    if (!file_.close() && !failed_)
    {
        platform::log((path_ + ": the frame times cannot be written (" + platform::lastError() + ")").c_str());
        failed_ = true;
    }

    return !failed_;
}

} // namespace reborn::app
