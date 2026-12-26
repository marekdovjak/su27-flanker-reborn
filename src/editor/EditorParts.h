// The numbers and words the editor's page and its panels write alike.
#pragma once

#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>

namespace reborn::editor
{

inline constexpr double kUnits = 32.0; // of the world in a metre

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

inline std::string kilometres(double metres)
{
    std::array<char, 32> text{};
    std::snprintf(text.data(), text.size(), metres < 10000.0 ? "%.1f km" : "%.0f km", metres / 1000.0);
    return text.data();
}

} // namespace reborn::editor
