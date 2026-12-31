#include "data/FrameManifest.h"

#include "data/Trace.h"

namespace reborn::data
{

namespace
{

bool isSpace(char c)
{
    return c == ' ' || c == '\t' || c == '\r';
}

// The next word of a line from `position` on, or an empty one at its end.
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

bool parseStep(std::string_view text, uint32_t& step)
{
    if (text.empty() || text.size() > 10)
    {
        return false;
    }

    uint64_t value = 0;

    for (const char c : text)
    {
        if (c < '0' || c > '9')
        {
            return false;
        }

        value = value * 10 + static_cast<uint64_t>(c - '0');
    }

    if (value > UINT32_MAX)
    {
        return false;
    }

    step = static_cast<uint32_t>(value);

    return true;
}

// Headings (0..65535) with commas between.
bool parseHeadings(std::string_view text, std::span<int16_t> headings, size_t& count)
{
    for (count = 0; count < headings.size(); ++count)
    {
        const size_t comma = text.find(',');
        uint32_t heading = 0;

        if (!parseStep(text.substr(0, comma), heading) || heading > UINT16_MAX)
        {
            return false;
        }

        headings[count] = static_cast<int16_t>(static_cast<uint16_t>(heading));

        if (comma == std::string_view::npos)
        {
            ++count;
            return true;
        }

        text = text.substr(comma + 1);
    }

    return false;
}

// A file's name in the manifest's folder: no folder of its own, at most 255 bytes.
bool isFileName(std::string_view name)
{
    if (name.empty() || name.size() > 255 || name == "." || name == "..")
    {
        return false;
    }

    for (const char c : name)
    {
        if (c == '/' || c == '\\' || c == ':')
        {
            return false;
        }
    }

    return true;
}

} // namespace

std::string_view frameManifestErrorText(FrameManifestError error)
{
    switch (error)
    {
    case FrameManifestError::None:
        return "no error";
    case FrameManifestError::UnknownWord:
        return "a word that is not step, view, file, random, refreshed, pictures or time";
    case FrameManifestError::NoValue:
        return "a word without its value";
    case FrameManifestError::BadStep:
        return "a step, a count or a time that is no number";
    case FrameManifestError::BadName:
        return "a view that is no name, or a file name with a folder";
    case FrameManifestError::BadHeadings:
        return "craters' headings that are no list of numbers";
    case FrameManifestError::Twice:
        return "a word twice in a line";
    case FrameManifestError::NoStep:
        return "a line without its step";
    case FrameManifestError::Duplicate:
        return "the same step and view twice";
    case FrameManifestError::TooMany:
        return "more frames than this program reads";
    }

    return "unknown error";
}

size_t frameFileName(uint32_t step, std::string_view view, std::span<char> name)
{
    std::array<char, 10> digits{};
    size_t count = 0;

    do
    {
        digits[count++] = static_cast<char>('0' + step % 10);
        step /= 10;
    } while (step != 0);

    const size_t numberSize = count < 5 ? 5 : count;
    const size_t size = numberSize + (view.empty() ? 0 : 1 + view.size()) + 4;

    if (size > name.size())
    {
        return 0;
    }

    size_t at = 0;

    for (size_t i = count; i < numberSize; ++i)
    {
        name[at++] = '0';
    }

    while (count > 0)
    {
        name[at++] = digits[--count];
    }

    if (!view.empty())
    {
        name[at++] = '-';

        for (const char c : view)
        {
            name[at++] = c;
        }
    }

    for (const char c : std::string_view(".bmp"))
    {
        name[at++] = c;
    }

    return size;
}

FrameManifestError FrameManifest::parse(std::string_view text)
{
    count_ = 0;
    craterCount_ = 0;
    errorLine_ = 0;

    uint32_t lineNumber = 0;

    while (!text.empty())
    {
        ++lineNumber;

        const size_t newline = text.find('\n');
        std::string_view line = text.substr(0, newline);

        text = newline == std::string_view::npos ? std::string_view() : text.substr(newline + 1);

        const size_t comment = line.find('#');

        if (comment != std::string_view::npos)
        {
            line = line.substr(0, comment);
        }

        FrameManifestEntry entry;

        entry.line = lineNumber;

        bool any = false;
        bool haveStep = false;
        FrameManifestError error = FrameManifestError::None;
        size_t position = 0;

        for (std::string_view word = nextWord(line, position); !word.empty() && error == FrameManifestError::None;
             word = nextWord(line, position))
        {
            any = true;

            const std::string_view value = nextWord(line, position);

            if (word == "craters" && !haveStep)
            {
                error = value.empty()                                   ? FrameManifestError::NoValue
                        : craterCount_ != 0                             ? FrameManifestError::Twice
                        : !parseHeadings(value, craters_, craterCount_) ? FrameManifestError::BadHeadings
                        : !nextWord(line, position).empty()             ? FrameManifestError::UnknownWord
                                                                        : FrameManifestError::None;
                any = false; // no frame's line

                break;
            }

            const bool counted = word == "random" || word == "refreshed" || word == "pictures" || word == "time";

            if (word != "step" && word != "view" && word != "file" && !counted)
            {
                error = FrameManifestError::UnknownWord;
            }
            else if (value.empty())
            {
                error = FrameManifestError::NoValue;
            }
            else if (word == "step")
            {
                error = haveStep                        ? FrameManifestError::Twice
                        : !parseStep(value, entry.step) ? FrameManifestError::BadStep
                                                        : FrameManifestError::None;
                haveStep = true;
            }
            else if (counted)
            {
                std::optional<uint32_t>& into = word == "random"      ? entry.random
                                                : word == "refreshed" ? entry.refreshed
                                                : word == "pictures"  ? entry.pictures
                                                                      : entry.time;
                uint32_t number = 0;

                error = into                        ? FrameManifestError::Twice
                        : !parseStep(value, number) ? FrameManifestError::BadStep
                                                    : FrameManifestError::None;
                into = number;
            }
            else if (word == "view")
            {
                error = !entry.view.empty()   ? FrameManifestError::Twice
                        : !isTraceName(value) ? FrameManifestError::BadName
                                              : FrameManifestError::None;
                entry.view = value;
            }
            else
            {
                error = !entry.file.empty()  ? FrameManifestError::Twice
                        : !isFileName(value) ? FrameManifestError::BadName
                                             : FrameManifestError::None;
                entry.file = value;
            }
        }

        if (error == FrameManifestError::None && any && !haveStep)
        {
            error = FrameManifestError::NoStep;
        }

        if (error == FrameManifestError::None && any && find(entry.step, entry.view))
        {
            error = FrameManifestError::Duplicate;
        }

        if (error == FrameManifestError::None && any && count_ == kMaxEntries)
        {
            error = FrameManifestError::TooMany;
        }

        if (error != FrameManifestError::None)
        {
            count_ = 0;
            craterCount_ = 0;
            errorLine_ = lineNumber;

            return error;
        }

        if (any)
        {
            entries_[count_++] = entry;
        }
    }

    return FrameManifestError::None;
}

std::optional<size_t> FrameManifest::find(uint32_t step, std::string_view view) const
{
    for (size_t i = 0; i < count_; ++i)
    {
        if (entries_[i].step == step && entries_[i].view == view)
        {
            return i;
        }
    }

    return std::nullopt;
}

} // namespace reborn::data
