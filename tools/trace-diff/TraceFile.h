// A state trace read from its file, or from the standard input ("-"), a block at a time: of a flight's gigabyte only
// the step at hand is held (.claude/docs/trace.md "Writing and reading"). For the desktop's programs, trace-diff and
// reborn-headless: the standard library's files, data's reader.
#pragma once

#include "data/Trace.h"
#include "data/TraceCompare.h"

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <deque>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

namespace reborn::tools
{

// The standard input or output as bytes, in large pieces: a trace through it (Windows makes line ends of them
// otherwise, and hands a pipe over 4 KB at a time).
inline void useForBytes(std::FILE* stream)
{
#ifdef _WIN32
    _setmode(_fileno(stream), _O_BINARY);
#endif

    std::setvbuf(stream, nullptr, _IOFBF, size_t{1} << 20);
}

class TraceFile final : public data::TraceSteps
{
public:
    // What is taken of each step: all of it, or its own values alone, its objects passed by unread (a file only).
    enum class Take : uint8_t
    {
        All,
        StepValues,
    };

    explicit TraceFile(Take take = Take::All) : take_(take) {}
    TraceFile(const TraceFile&) = delete;
    TraceFile& operator=(const TraceFile&) = delete;

    ~TraceFile()
    {
        if (file_ != nullptr && file_ != stdin)
        {
            std::fclose(file_);
        }
    }

    // Read up to its first step: the reader has the heads then. False: problem() says why.
    bool open(const std::string& path)
    {
        path_ = path;

        if (path == "-")
        {
            file_ = stdin;
            useForBytes(stdin);
        }
        else
        {
            file_ = std::fopen(path.c_str(), "rb");

            if (file_ == nullptr)
            {
                return failed("cannot be read");
            }

            if (take_ == Take::StepValues)
            {
                if (std::fseek(file_, 0, SEEK_END) != 0)
                {
                    return failed("cannot be read");
                }

                size_ = static_cast<uint64_t>(std::ftell(file_));
                std::rewind(file_);
            }
            else
            {
                std::setvbuf(file_, nullptr, _IOFBF, size_t{1} << 20);
            }
        }

        std::array<uint8_t, sizeof(data::TraceFileHeadRecord)> head{};
        const size_t got = read(head);

        if (std::ferror(file_) != 0)
        {
            return failed("cannot be read");
        }

        if (!check(reader_.begin(std::span<const uint8_t>(head.data(), got))))
        {
            return false;
        }

        waiting_ = readStep(first_);

        return problem_.empty();
    }

    bool next(data::TraceStep& step) override
    {
        if (waiting_)
        {
            waiting_ = false;
            step = first_;

            return true;
        }

        return readStep(step);
    }

    void toEnd() override
    {
        data::TraceStep step;

        while (next(step))
        {
        }
    }

    const data::TraceReader& reader() const
    {
        return reader_;
    }

    // Why it cannot be read or is no valid trace, the path before it; empty: nothing wrong so far.
    const std::string& problem() const
    {
        return problem_;
    }

private:
    bool failed(const std::string& why)
    {
        problem_ = path_ + ": " + why;
        ended_ = true;

        return false;
    }

    bool check(data::TraceError error)
    {
        if (error == data::TraceError::None)
        {
            return true;
        }

        if (error == data::TraceError::UnknownVersion)
        {
            return failed("a trace of version " + std::to_string(reader_.version()) + "; this program reads version " +
                          std::to_string(data::kTraceVersion));
        }

        return failed(std::string(data::traceErrorText(error)) + " (at byte " + std::to_string(reader_.errorOffset()) +
                      ")");
    }

    size_t read(std::span<uint8_t> into)
    {
        const size_t got = into.empty() ? 0 : std::fread(into.data(), 1, into.size(), file_);

        position_ += got;

        return got;
    }

    // `size` more bytes into the block, in pieces: a damaged size asks for no more memory than the file has bytes.
    size_t readMore(size_t size)
    {
        constexpr size_t kPiece = size_t{1} << 24;
        size_t got = 0;

        while (got < size)
        {
            const size_t piece = size - got < kPiece ? size - got : kPiece;
            const size_t at = block_.size();

            block_.resize(at + piece);

            const size_t part = read(std::span<uint8_t>(block_).subspan(at, piece));

            got += part;

            if (part < piece)
            {
                block_.resize(at + part);
                break;
            }
        }

        return got;
    }

    // The blocks up to the next step's, which it gives; false at the trace's end or when something is wrong.
    bool readStep(data::TraceStep& step)
    {
        while (!ended_)
        {
            std::array<uint8_t, sizeof(data::TraceBlockHeadRecord)> bytes{};
            const size_t got = read(bytes);

            if (got < bytes.size())
            {
                return ended(got);
            }

            data::TraceBlockHeadRecord head = std::bit_cast<data::TraceBlockHeadRecord>(bytes);

            block_.clear();

            const size_t fixed = size_t{8} + reader_.stepFields().recordSize();
            const bool isStep = std::string_view(head.tag.data(), head.tag.size()) == "STEP";

            if (take_ == Take::StepValues && isStep && head.size > fixed)
            {
                // A step without its objects: their count made 0, their bytes passed by.
                const size_t part = readMore(fixed);
                const uint64_t objects = head.size - fixed;

                if (part < fixed || size_ - position_ < objects)
                {
                    return ended(bytes.size() + part);
                }

                if (std::fseek(file_, static_cast<long>(objects), SEEK_CUR) != 0)
                {
                    return failed("cannot be read");
                }

                position_ += objects;
                head.size = static_cast<uint32_t>(fixed);

                for (size_t i = fixed - 4; i < fixed; ++i)
                {
                    block_[i] = 0;
                }
            }
            else if (const size_t part = readMore(head.size); part < head.size)
            {
                return ended(bytes.size() + part);
            }

            if (!check(reader_.add(head, block_)))
            {
                return false;
            }

            if (reader_.step(head, block_, step))
            {
                return true;
            }

            // The reader keeps to these bytes (a vector moved keeps them where they are).
            kept_.push_back(std::move(block_));
            block_ = {};
        }

        return false;
    }

    // The end of the file, `left` bytes after the last whole block.
    bool ended(size_t left)
    {
        ended_ = true;

        if (std::ferror(file_) != 0)
        {
            return failed("cannot be read");
        }

        check(reader_.finish(left));

        return false;
    }

    Take take_;
    std::string path_;
    std::string problem_;
    std::FILE* file_ = nullptr;
    uint64_t size_ = 0; // of the file, for Take::StepValues
    uint64_t position_ = 0;
    data::TraceReader reader_;
    std::vector<uint8_t> block_;
    std::deque<std::vector<uint8_t>> kept_; // the blocks that are no steps
    data::TraceStep first_;                 // the first step, read by open
    bool waiting_ = false;
    bool ended_ = false;
};

} // namespace reborn::tools
