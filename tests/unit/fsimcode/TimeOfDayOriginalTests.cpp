// data's time windows against the original's own routine, run from the player's FSIM.LBB (Windows x86, with the game
// folder given to CMake as REBORN_GAME_DIR; without it the case says so and passes): the camera's flags of every time
// of the day and around it with the game's windows, and of random times with random windows written into both
// (.claude/docs/models.md "Tests").
#include "data/TimeOfDay.h"
#include "unit/fsimcode/OriginalImage.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <string>
#include <vector>

using namespace reborn::data;
using reborn::test::OriginalImage;

namespace
{
// The routine's place in SCE 1.5's FSIM.LBB: cdecl (the time), the flags in ax; it also sets the flags' countdown.
constexpr uint32_t kTimeFlags = 0x4246E0;
constexpr uint32_t kFlagsCountdownAddress = 0x463D28;

std::optional<std::vector<uint8_t>> readFile(const std::string& path)
{
    std::FILE* file = nullptr;

    if (fopen_s(&file, path.c_str(), "rb") != 0 || file == nullptr)
    {
        return std::nullopt;
    }

    std::vector<uint8_t> bytes;
    uint8_t buffer[65536];
    size_t got = 0;

    while ((got = std::fread(buffer, 1, sizeof buffer, file)) > 0)
    {
        bytes.insert(bytes.end(), buffer, buffer + got);
    }

    std::fclose(file);

    return bytes;
}

class Random
{
public:
    uint32_t next()
    {
        state_ ^= state_ << 13;
        state_ ^= state_ >> 17;
        state_ ^= state_ << 5;

        return state_;
    }

private:
    uint32_t state_ = 0x6C8E9CF5u;
};

uint16_t originalFlags(const OriginalImage& image, int32_t time)
{
    const uint32_t args[1] = {static_cast<uint32_t>(time)};

    return static_cast<uint16_t>(image.callStack(kTimeFlags, args, 1).eax);
}

void put32(uint8_t* at, uint32_t value)
{
    for (int i = 0; i < 4; ++i)
    {
        at[i] = static_cast<uint8_t>(value >> (8 * i));
    }
}
} // namespace

TEST_CASE("time of day original: the camera's flags of every time, the game's windows and random ones")
{
    const std::string folder = reborn::test::gameFolder();

    if (folder.empty())
    {
        MESSAGE("skipped: no game folder (REBORN_GAME_DIR)");
        return;
    }

    static OriginalImage image;

    REQUIRE(image.load(folder + "/FSIM.LBB"));

    const std::optional<std::vector<uint8_t>> fsim = readFile(folder + "/FSIM.LBB");

    REQUIRE(fsim.has_value());

    std::optional<TimeOfDayTables> tables = readTimeOfDayTables(*fsim);

    REQUIRE(tables.has_value());

    // Every time of the day and a minute on each side, with the game's windows.
    size_t differences = 0;
    size_t calls = 0;

    for (int32_t time = -16 * 60; time < kTimeStepsPerDay + 16 * 60; ++time)
    {
        differences += originalFlags(image, time) != timeFlags(*tables, time) ? 1 : 0;
        ++calls;
    }

    CHECK(differences == 0);
    put32(image.bytesAt(kFlagsCountdownAddress), 5);
    originalFlags(image, 0);
    CHECK(*reinterpret_cast<const int32_t*>(image.bytesAt(kFlagsCountdownAddress)) == -1);

    // Random windows (up to the room before the original's next table) written into the image and into the tables,
    // random times near their edges and anywhere.
    Random random;
    const size_t room = (0x463F00 - kTimeWindowsAddress) / sizeof(TimeWindowRecord) - 1;
    std::vector<uint8_t> saved(image.bytesAt(kTimeWindowsAddress), image.bytesAt(kTimeWindowsAddress) + 10 * room + 10);

    for (int round = 0; round < 2000; ++round)
    {
        TimeOfDayTables changed = *tables;

        changed.windowCount = random.next() % (room + 1);

        uint8_t* place = image.bytesAt(kTimeWindowsAddress);

        for (size_t i = 0; i < changed.windowCount; ++i)
        {
            TimeWindowRecord& window = changed.windows[i];

            window.from = static_cast<int32_t>(random.next() % 4000) - 2000;
            window.to = static_cast<int32_t>(random.next() % 4000) - 2000;

            if (random.next() % 8 == 0)
            {
                window.from = static_cast<int32_t>(random.next());
            }

            window.flags = static_cast<uint16_t>(random.next() | 1);
            put32(place + 10 * i, static_cast<uint32_t>(window.from));
            put32(place + 10 * i + 4, static_cast<uint32_t>(window.to));
            place[10 * i + 8] = static_cast<uint8_t>(window.flags);
            place[10 * i + 9] = static_cast<uint8_t>(window.flags >> 8);
        }

        place[10 * changed.windowCount + 8] = 0;
        place[10 * changed.windowCount + 9] = 0;

        for (int k = 0; k < 500; ++k)
        {
            const int32_t time =
                (k & 1) != 0 ? static_cast<int32_t>(random.next()) : static_cast<int32_t>(random.next() % 4400) - 2200;

            differences += originalFlags(image, time) != timeFlags(changed, time) ? 1 : 0;
            ++calls;
        }
    }

    std::copy(saved.begin(), saved.end(), image.bytesAt(kTimeWindowsAddress));
    CHECK(differences == 0);
    MESSAGE(calls, " calls of the original's time flags, ", differences, " differences");
}
