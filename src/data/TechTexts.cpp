#include "data/TechTexts.h"

namespace reborn::data
{

namespace
{
bool isBlank(char c)
{
    return static_cast<unsigned char>(c) <= ' ';
}

std::string_view trimmed(std::string_view text)
{
    while (!text.empty() && isBlank(text.front()))
    {
        text.remove_prefix(1);
    }

    while (!text.empty() && isBlank(text.back()))
    {
        text.remove_suffix(1);
    }

    return text;
}

// The next line without its end; `text` moves past it.
std::string_view takeLine(std::string_view& text)
{
    size_t length = 0;

    while (length < text.size() && text[length] != '\n' && text[length] != '\r')
    {
        ++length;
    }

    const std::string_view line = text.substr(0, length);

    if (length < text.size())
    {
        length += text[length] == '\r' && length + 1 < text.size() && text[length + 1] == '\n' ? 2 : 1;
    }

    text.remove_prefix(length);

    return line;
}

// An entry's head: "#", its kind's number and its title; false for any other line. `kind` is 0 for a number that is
// no kind's.
bool readHead(std::string_view line, size_t& kind, std::string_view& title)
{
    if (line.empty() || line.front() != '#')
    {
        return false;
    }

    line = trimmed(line.substr(1));

    size_t digits = 0;

    kind = 0;

    while (digits < line.size() && line[digits] >= '0' && line[digits] <= '9')
    {
        kind = kind < kObjectKinds ? kind * 10 + static_cast<size_t>(line[digits] - '0') : kind;
        ++digits;
    }

    if (kind >= kObjectKinds || (digits < line.size() && !isBlank(line[digits])))
    {
        kind = 0;
    }

    title = trimmed(line.substr(digits));

    return true;
}
} // namespace

bool TechTexts::read(std::span<const uint8_t> file)
{
    *this = {};

    std::string_view rest(reinterpret_cast<const char*>(file.data()), file.size());
    TechText* entry = nullptr;
    const char* start = nullptr;

    const auto end = [&](const char* at)
    {
        if (entry == nullptr)
        {
            return;
        }

        std::string_view lines(start, static_cast<size_t>(at - start));

        while (!lines.empty() && isBlank(lines.back()))
        {
            lines.remove_suffix(1);
        }

        entry->lines = lines;
        entry = nullptr;
    };

    while (!rest.empty())
    {
        const char* const at = rest.data();
        size_t kind = 0;
        std::string_view title;

        if (!readHead(takeLine(rest), kind, title))
        {
            continue;
        }

        end(at);

        if (kind == 0 || title.empty() || texts_[kind].isThere())
        {
            ++leftOut_;
            continue;
        }

        entry = &texts_[kind];
        entry->title = title;
        start = rest.data();
        ++count_;
    }

    end(rest.data());

    return count_ > 0;
}

const TechText& TechTexts::of(size_t kind) const
{
    return texts_[kind < texts_.size() ? kind : 0]; // 0 is no kind: never filled
}

bool nextTechLine(std::string_view& lines, TechLine& line)
{
    if (lines.empty())
    {
        return false;
    }

    const std::string_view whole = takeLine(lines);
    size_t tab = 0;

    while (tab < whole.size() && whole[tab] != '\t')
    {
        ++tab;
    }

    line.label = trimmed(whole.substr(0, tab));
    line.value = tab < whole.size() ? trimmed(whole.substr(tab)) : std::string_view();
    line.deeper = !whole.empty() && isBlank(whole.front());

    return true;
}

} // namespace reborn::data
