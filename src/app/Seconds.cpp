#include "app/Seconds.h"

#include <cstddef>

namespace reborn::app
{

std::optional<int64_t> secondsToMs(std::string_view text)
{
    constexpr int64_t kDay = 86'400'000;
    int64_t ms = 0;
    int64_t unit = 0; // of the next digit after the point, in ms; 0 before the point
    bool digits = false;
    bool point = false;
    bool rounded = false;

    for (const char c : text)
    {
        if (c == '.' && !point)
        {
            point = true;
            unit = 100;

            continue;
        }

        if (c < '0' || c > '9')
        {
            return std::nullopt;
        }

        digits = true;

        const int64_t digit = c - '0';

        if (!point)
        {
            ms = ms * 10 + digit * 1000;

            if (ms > kDay)
            {
                return std::nullopt;
            }
        }
        else if (unit > 0)
        {
            ms += digit * unit;
            unit /= 10;
        }
        else if (!rounded)
        {
            ms += digit >= 5 ? 1 : 0;
            rounded = true;
        }
    }

    if (!digits || ms > kDay)
    {
        return std::nullopt;
    }

    return ms;
}

} // namespace reborn::app
