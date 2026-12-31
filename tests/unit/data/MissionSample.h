// A mission or a track put together by a test: the head, flight groups, the weather (.claude/docs/mission.md).
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace reborn::test
{

struct MissionSample
{
    std::array<uint8_t, 2048> bytes{};
    size_t size = 0;

    std::span<const uint8_t> whole() const
    {
        return {bytes.data(), size};
    }

    void add(uint32_t value, int count)
    {
        for (int i = 0; i < count; ++i)
        {
            bytes[size++] = static_cast<uint8_t>(value >> (8 * i));
        }
    }

    void text(std::string_view text)
    {
        for (const char c : text)
        {
            add(static_cast<uint8_t>(c), 1);
        }
    }

    void head(std::string_view title, std::string_view briefing, uint32_t clock)
    {
        text("FM15");
        add(0x27, 2);
        add(0, 2);
        add(clock, 4);
        add(1, 4);
        add(2, 1); // the head's side

        for (int i = 0; i < 28; ++i)
        {
            add(0, 1);
        }

        add(static_cast<uint32_t>(title.size()), 2);
        text(title);
        add(static_cast<uint32_t>(briefing.size()), 2);
        text(briefing);
    }

    // A flight group without a route, its first pilot given.
    void group(uint8_t side, uint8_t type, uint8_t aircraft, uint8_t pilot)
    {
        add(2 + 20 + 2, 2);
        add(1, 2);

        for (const uint8_t byte : {uint8_t{0}, uint8_t{0}, side, type, static_cast<uint8_t>(aircraft - 1), uint8_t{0},
                                   uint8_t{0}, uint8_t{0}, pilot})
        {
            add(byte, 1);
        }

        for (int i = 0; i < 7 + 4; ++i)
        {
            add(0, 1);
        }

        add(1, 2);
    }

    // The weather: the wind near the ground in 1/2 m/s, the clouds; the rest 0.
    void weather(int16_t windX, int16_t windZ, bool clouds)
    {
        add(2 + 52, 2);
        add(10, 2);

        for (int i = 0; i < 26; ++i)
        {
            add(i == 11   ? static_cast<uint16_t>(windX)
                : i == 13 ? static_cast<uint16_t>(windZ)
                : i == 24 ? (clouds ? 1U : 0U)
                          : 0U,
                2);
        }
    }
};

} // namespace reborn::test
