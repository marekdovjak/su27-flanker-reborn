// The numbers and words the editor's page and its panels write alike.
#pragma once

#include "ui/Ui.h"

#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>

namespace reborn::editor
{

inline constexpr double kUnits = 32.0; // of the world in a metre

inline constexpr float kInfoWide = 58.0f; // the panel's button into the encyclopedia

inline constexpr const char* kDot = "  \u00B7  ";
inline constexpr std::array<const char*, 6> kSkills{"Average", "Good", "High", "Excellent", "You", "Another player"};

inline std::string number(int64_t value)
{
    std::string digits = std::to_string(value < 0 ? -value : value);

    for (size_t at = digits.size(); at > 3;)
    {
        at -= 3;
        digits.insert(at, ",");
    }

    return value < 0 ? "-" + digits : digits;
}

// A number turned by − or + to the next whole `small` that way, by `large` while it is in hand; or as it was written.
inline int32_t turned(int32_t value, const ui::Ui::NumberResult& put, int32_t small, int32_t large)
{
    if (put.typed)
    {
        return put.value;
    }

    const int32_t step = put.large ? large : small;
    const int32_t below = value - (value % step + step) % step;

    return put.by > 0 ? below + step : below == value ? below - step : below;
}

inline std::string clockText(int64_t steps, bool seconds)
{
    const int64_t s = (steps / 16) % (24 * 60 * 60);
    std::array<char, 16> text{};

    if (seconds)
    {
        std::snprintf(text.data(), text.size(), "%02d:%02d:%02d", static_cast<int>(s / 3600),
                      static_cast<int>(s / 60 % 60), static_cast<int>(s % 60));
    }
    else
    {
        std::snprintf(text.data(), text.size(), "%02d:%02d", static_cast<int>(s / 3600), static_cast<int>(s / 60 % 60));
    }

    return text.data();
}

inline constexpr int64_t kDaySteps = int64_t{24} * 60 * 60 * 16;

// A clock's time of day in seconds, as ui::Ui::clock takes it.
inline int32_t secondsOfDay(int64_t steps)
{
    return static_cast<int32_t>((steps % kDaySteps + kDaySteps) % kDaySteps / 16);
}

// The clock put sooner or later by `by` seconds, or at the time `typed` (-1: none): a time of day in steps.
inline uint32_t clockPut(int64_t steps, int32_t by, int32_t typed)
{
    const int64_t to = typed >= 0 ? int64_t{16} * typed : steps + int64_t{16} * by;

    return static_cast<uint32_t>((to % kDaySteps + kDaySteps) % kDaySteps);
}

// How long after `begins` a flight comes that is to be there at the time of day `typed` (seconds). Past midnight too,
// but a time further than half a day behind the beginning is meant before it: at once.
inline int32_t waitUntil(int64_t begins, int32_t typed)
{
    const int64_t wait = clockPut(int64_t{16} * typed - begins, 0, -1);

    return wait > kDaySteps / 2 && typed < secondsOfDay(begins) ? 0 : static_cast<int32_t>(wait);
}

inline std::string kilometres(double metres)
{
    std::array<char, 32> text{};

    std::snprintf(text.data(), text.size(), metres < 10000.0 ? "%.1f km" : "%.0f km", metres / 1000.0);

    return text.data();
}

} // namespace reborn::editor
