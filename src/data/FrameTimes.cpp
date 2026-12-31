#include "data/FrameTimes.h"

#include <array>
#include <initializer_list>
#include <limits>

namespace reborn::data
{

namespace
{

// Text appended into a buffer; `ok` false once it no longer fits.
struct Text
{
    std::span<char> out;
    size_t length = 0;
    bool ok = true;

    void add(std::string_view text)
    {
        if (!ok || text.size() > out.size() - length)
        {
            ok = false;
            return;
        }

        for (const char c : text)
        {
            out[length++] = c;
        }
    }

    void add(char c)
    {
        add(std::string_view(&c, 1));
    }

    void add(uint64_t value)
    {
        std::array<char, 20> digits{};
        size_t count = 0;

        do
        {
            digits[count++] = static_cast<char>('0' + value % 10);
            value /= 10;
        } while (value != 0);

        while (count > 0)
        {
            add(digits[--count]);
        }
    }

    void addSigned(int64_t value)
    {
        if (value < 0)
        {
            add('-');
            add(static_cast<uint64_t>(0) - static_cast<uint64_t>(value));
        }
        else
        {
            add(static_cast<uint64_t>(value));
        }
    }
};

bool isSpace(char c)
{
    return c == ' ' || c == '\t' || c == '\r';
}

std::string_view nextWord(std::string_view line, size_t& position)
{
    while (position < line.size() && isSpace(line[position]))
    {
        ++position;
    }

    const size_t start = position;

    while (position < line.size() && !isSpace(line[position]))
    {
        ++position;
    }

    return line.substr(start, position - start);
}

std::string_view trimmed(std::string_view text)
{
    while (!text.empty() && isSpace(text.front()))
    {
        text.remove_prefix(1);
    }

    while (!text.empty() && isSpace(text.back()))
    {
        text.remove_suffix(1);
    }

    return text;
}

bool parseUnsigned(std::string_view text, uint64_t& value)
{
    if (text.empty() || text.size() > 19)
    {
        return false;
    }

    value = 0;

    for (const char c : text)
    {
        if (c < '0' || c > '9')
        {
            return false;
        }

        value = value * 10 + static_cast<uint64_t>(c - '0');
    }

    return true;
}

bool parseSigned(std::string_view text, int64_t& value)
{
    const bool negative = !text.empty() && text.front() == '-';
    uint64_t magnitude = 0;

    if (!parseUnsigned(negative ? text.substr(1) : text, magnitude) ||
        magnitude > static_cast<uint64_t>(std::numeric_limits<int64_t>::max()))
    {
        return false;
    }

    value = negative ? -static_cast<int64_t>(magnitude) : static_cast<int64_t>(magnitude);

    return true;
}

bool parse32(std::string_view text, uint32_t& value)
{
    uint64_t wide = 0;

    if (!parseUnsigned(text, wide) || wide > std::numeric_limits<uint32_t>::max())
    {
        return false;
    }

    value = static_cast<uint32_t>(wide);

    return true;
}

} // namespace

std::string_view frameTimesSwapName(FrameTimesSwap swap)
{
    switch (swap)
    {
    case FrameTimesSwap::Off:
        return "off";
    case FrameTimesSwap::Vsync:
        return "vsync";
    case FrameTimesSwap::Adaptive:
        return "adaptive";
    case FrameTimesSwap::Clock:
        return "clock";
    }

    return "?";
}

std::string_view frameTimesModeName(FrameTimesMode mode)
{
    return mode == FrameTimesMode::Modern ? "modern" : mode == FrameTimesMode::Classic ? "classic" : "classic-smooth";
}

std::string_view frameTimesSmoothName(FrameTimesSmooth smooth)
{
    switch (smooth)
    {
    case FrameTimesSmooth::Off:
        return "off";
    case FrameTimesSmooth::Interpolate:
        return "interpolate";
    case FrameTimesSmooth::Predict:
        return "predict";
    }

    return "?";
}

size_t formatFrameTimesHead(const FrameTimesHead& head, std::span<char> out)
{
    Text text{out};

    text.add(kFrameTimesMagic);
    text.add(' ');
    text.add(uint64_t{kFrameTimesVersion});
    text.add("\nwriter ");
    text.add(head.writer.empty() ? std::string_view("-") : head.writer);
    text.add("\ndisplay_millihz ");
    text.add(uint64_t{head.displayMilliHz});
    text.add("\ndisplay_clock_hz ");
    text.add(uint64_t{head.displayClockHz});
    text.add('\n');
    text.add(kFrameTimesColumns);
    text.add('\n');

    return text.ok ? text.length : 0;
}

size_t formatFrameTimeRecord(const FrameTimeRecord& record, std::span<char> out)
{
    Text text{out};

    text.add(record.refresh);
    text.add(' ');
    text.addSigned(record.timeUs);
    text.add(' ');
    text.addSigned(record.intervalUs);
    text.add(' ');
    text.add(frameTimesSwapName(record.swap));
    text.add(' ');
    text.addSigned(record.cpuUs);
    text.add(' ');
    text.addSigned(record.gpuUs);
    text.add(' ');
    text.addSigned(record.frameUs);
    text.add(' ');
    text.add(uint64_t{record.step});
    text.add(' ');
    text.addSigned(record.sinceUs);
    text.add(' ');
    text.add(uint64_t{record.missed});
    text.add(' ');
    text.add(frameTimesModeName(record.mode));
    text.add(' ');
    text.add(record.switched ? '1' : '0');
    text.add(' ');
    text.add(frameTimesSmoothName(record.smooth));
    text.add(' ');
    text.addSigned(record.behindUs);
    text.add(' ');
    text.addSigned(record.jumpMm);
    text.add(' ');
    text.addSigned(record.jumpMilliDegrees);

    for (const int64_t value :
         {record.groundUs, record.buildUs, record.objectsUs, record.passesUs, record.overlayUs, record.models})
    {
        text.add(' ');
        text.addSigned(value);
    }

    text.add('\n');

    return text.ok ? text.length : 0;
}

std::string_view frameTimesErrorText(FrameTimesError error)
{
    switch (error)
    {
    case FrameTimesError::None:
        return "no error";
    case FrameTimesError::NotFrameTimes:
        return "not a file of frame times";
    case FrameTimesError::NewerVersion:
        return "a newer version of the frame times";
    case FrameTimesError::BadHead:
        return "a head line that does not read";
    case FrameTimesError::NoColumns:
        return "the columns' line missing or other than this version's";
    case FrameTimesError::BadRecord:
        return "a refresh's line that does not read";
    }

    return "unknown error";
}

bool FrameTimesReader::nextLine(std::string_view& line)
{
    while (!rest_.empty())
    {
        ++line_;

        const size_t newline = rest_.find('\n');

        line = trimmed(rest_.substr(0, newline));
        rest_ = newline == std::string_view::npos ? std::string_view() : rest_.substr(newline + 1);

        if (!line.empty())
        {
            return true;
        }
    }

    return false;
}

FrameTimesError FrameTimesReader::open(std::string_view text, FrameTimesHead& head)
{
    rest_ = text;
    line_ = 0;
    head = FrameTimesHead{};

    std::string_view line;
    size_t position = 0;
    uint32_t version = 0;

    if (!nextLine(line) || nextWord(line, position) != kFrameTimesMagic)
    {
        return error_ = FrameTimesError::NotFrameTimes;
    }

    if (!parse32(nextWord(line, position), version) || !nextWord(line, position).empty())
    {
        return error_ = FrameTimesError::NotFrameTimes;
    }

    if (version > kFrameTimesVersion)
    {
        return error_ = FrameTimesError::NewerVersion;
    }

    version_ = version;

    const std::string_view columns = version < 2   ? kFrameTimesColumnsVersion1
                                     : version < 3 ? kFrameTimesColumnsVersion2
                                                   : kFrameTimesColumns;

    while (nextLine(line))
    {
        position = 0;

        const std::string_view word = nextWord(line, position);

        if (word == "columns")
        {
            if (line != columns)
            {
                // The columns' words separated otherwise: compared word by word.
                size_t a = 0;
                size_t b = 0;

                for (;;)
                {
                    const std::string_view x = nextWord(line, a);
                    const std::string_view y = nextWord(columns, b);

                    if (x != y)
                    {
                        return error_ = FrameTimesError::NoColumns;
                    }

                    if (x.empty())
                    {
                        break;
                    }
                }
            }

            return error_ = FrameTimesError::None;
        }

        const std::string_view value = trimmed(line.substr(position));
        bool ok = !value.empty();

        if (word == "writer")
        {
            head.writer = value;
        }
        else if (word == "display_millihz")
        {
            ok = ok && parse32(value, head.displayMilliHz);
        }
        else if (word == "display_clock_hz")
        {
            ok = ok && parse32(value, head.displayClockHz);
        }
        else
        {
            ok = false;
        }

        if (!ok)
        {
            return error_ = FrameTimesError::BadHead;
        }
    }

    return error_ = FrameTimesError::NoColumns;
}

bool FrameTimesReader::next(FrameTimeRecord& record)
{
    if (error_ != FrameTimesError::None)
    {
        return false;
    }

    std::string_view line;

    if (!nextLine(line))
    {
        return false;
    }

    size_t position = 0;
    std::array<std::string_view, 22> words{};
    const size_t count = version_ < 2 ? 12 : version_ < 3 ? 16 : 22;

    for (size_t i = 0; i < count; ++i)
    {
        words[i] = nextWord(line, position);
    }

    record = FrameTimeRecord{};

    bool ok = nextWord(line, position).empty() && parseUnsigned(words[0], record.refresh) &&
              parseSigned(words[1], record.timeUs) && parseSigned(words[2], record.intervalUs) &&
              parseSigned(words[4], record.cpuUs) && parseSigned(words[5], record.gpuUs) &&
              parseSigned(words[6], record.frameUs) && parse32(words[7], record.step) &&
              parseSigned(words[8], record.sinceUs) && parse32(words[9], record.missed);
    bool swapFound = false;

    for (const FrameTimesSwap swap :
         {FrameTimesSwap::Off, FrameTimesSwap::Vsync, FrameTimesSwap::Adaptive, FrameTimesSwap::Clock})
    {
        if (words[3] == frameTimesSwapName(swap))
        {
            record.swap = swap;
            swapFound = true;
        }
    }

    ok = ok && swapFound;

    if (words[10] == "modern")
    {
        record.mode = FrameTimesMode::Modern;
    }
    else if (words[10] == "classic")
    {
        record.mode = FrameTimesMode::Classic;
    }
    else if (words[10] == "classic-smooth")
    {
        record.mode = FrameTimesMode::ClassicSmooth;
    }
    else
    {
        ok = false;
    }

    if (words[11] == "0" || words[11] == "1")
    {
        record.switched = words[11] == "1";
    }
    else
    {
        ok = false;
    }

    if (count >= 16)
    {
        bool smoothFound = false;

        for (const FrameTimesSmooth smooth :
             {FrameTimesSmooth::Off, FrameTimesSmooth::Interpolate, FrameTimesSmooth::Predict})
        {
            if (words[12] == frameTimesSmoothName(smooth))
            {
                record.smooth = smooth;
                smoothFound = true;
            }
        }

        ok = ok && smoothFound && parseSigned(words[13], record.behindUs) && parseSigned(words[14], record.jumpMm) &&
             parseSigned(words[15], record.jumpMilliDegrees);
    }

    if (count == 22)
    {
        ok = ok && parseSigned(words[16], record.groundUs) && parseSigned(words[17], record.buildUs) &&
             parseSigned(words[18], record.objectsUs) && parseSigned(words[19], record.passesUs) &&
             parseSigned(words[20], record.overlayUs) && parseSigned(words[21], record.models);
    }

    if (!ok)
    {
        error_ = FrameTimesError::BadRecord;
        return false;
    }

    return true;
}

} // namespace reborn::data
