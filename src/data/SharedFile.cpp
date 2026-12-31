#include "data/SharedFile.h"

namespace reborn::data
{

namespace
{
constexpr std::string_view kNoName = "SHARED";

char upper(char c)
{
    return c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c;
}

bool isPlain(char c)
{
    return (c >= '0' && c <= '9') || (upper(c) >= 'A' && upper(c) <= 'Z') || c == ' ' || c == '-' || c == '_' ||
           c == '(' || c == ')' || c == '\'';
}

bool same(std::string_view a, std::string_view b)
{
    if (a.size() != b.size())
    {
        return false;
    }

    for (size_t i = 0; i < a.size(); ++i)
    {
        if (upper(a[i]) != upper(b[i]))
        {
            return false;
        }
    }

    return true;
}

// What Windows takes for a device, with any extension and in any case.
bool isDevice(std::string_view stem)
{
    for (const std::string_view name :
         {std::string_view("CON"), std::string_view("PRN"), std::string_view("AUX"), std::string_view("NUL")})
    {
        if (same(stem, name))
        {
            return true;
        }
    }

    return stem.size() == 4 && stem[3] >= '0' && stem[3] <= '9' &&
           (same(stem.substr(0, 3), "COM") || same(stem.substr(0, 3), "LPT"));
}
} // namespace

SafeFileName safeFileName(std::string_view sent, MissionFileKind kind)
{
    const size_t slash = sent.find_last_of("/\\:");
    std::string_view last = slash == std::string_view::npos ? sent : sent.substr(slash + 1);
    const size_t dot = last.rfind('.');

    last = dot == std::string_view::npos ? last : last.substr(0, dot);

    SafeFileName safe;
    bool any = false; // a letter or a digit in it

    for (const char c : last)
    {
        // A letter of several bytes is one sign.
        const bool goesOn = (static_cast<uint8_t>(c) & 0xC0) == 0x80;

        if (safe.size == SafeFileName::kMostStem || goesOn || (c == ' ' && safe.size == 0))
        {
            continue;
        }

        any = any || (isPlain(c) && c != ' ' && c != '-' && c != '_' && c != '(' && c != ')' && c != '\'');
        safe.bytes[safe.size++] = isPlain(c) ? c : '_';
    }

    while (safe.size != 0 && safe.bytes[safe.size - 1] == ' ')
    {
        --safe.size;
    }

    if (!any)
    {
        safe.size = 0;

        for (const char c : kNoName)
        {
            safe.bytes[safe.size++] = c;
        }
    }

    if (isDevice({safe.bytes.data(), safe.size}))
    {
        safe.bytes[safe.size++] = '_';
    }

    for (const char c : kind == MissionFileKind::Track ? std::string_view(".TRK") : std::string_view(".MIS"))
    {
        safe.bytes[safe.size++] = c;
    }

    return safe;
}

} // namespace reborn::data
