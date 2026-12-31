// scene's HUD routines against the original's own, run from the player's FSIM.LBB (Windows x86, with the game folder
// given to CMake as REBORN_GAME_DIR; without it the cases say so and pass): the turn of the aircraft symbol's points
// (RotatePoints) and the heading tape's label (with the C library's sprintf in the original's import), on random
// values; and the overlay's texts (scene's formatText) against the C library's sprintf with the original's own
// formats of the HUD and the status line (.claude/docs/scene.md "Tests").
#define _CRT_SECURE_NO_WARNINGS // sprintf, the original's own
#include "data/FsimTables.h"
#include "data/OverlayTables.h"
#include "scene/Hud.h"
#include "scene/TextFormat.h"
#include "unit/fsimcode/OriginalImage.h"

#include <doctest/doctest.h>

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

using namespace reborn;
using reborn::test::OriginalImage;

namespace
{
// The routines and globals of SCE 1.5's FSIM.LBB.
constexpr uint32_t kRotatePoints = 0x42BFE0; // cdecl (out, in, count, angle)
constexpr uint32_t kHeadingLabel = 0x40C901; // cdecl (out, value)
constexpr uint32_t kSprintfImport = 0x51C498;
constexpr uint32_t kAspectA = 0x47E29A;
constexpr uint32_t kAspectB = 0x47E29C;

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

    int32_t range(int32_t from, int32_t to) // inclusive
    {
        return from + static_cast<int32_t>(next() % static_cast<uint32_t>(to - from + 1));
    }

private:
    uint32_t state_ = 0x51D2A4C7u;
};

template <typename T>
void put(OriginalImage& image, uint32_t address, T value)
{
    std::memcpy(image.bytesAt(address), &value, sizeof value);
}

uint32_t addressOf(const void* p)
{
    return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p));
}

// A number the HUD meets more often near its limits.
int32_t randomNumber(Random& random)
{
    switch (random.next() % 4)
    {
    case 0:
        return random.range(-10, 10);
    case 1:
        return random.range(-100000, 100000);
    case 2:
        return static_cast<int32_t>(random.next());
    default:
        return random.range(-9999, 9999);
    }
}
} // namespace

TEST_CASE("hud original: the aircraft symbol's points turned as RotatePoints turns them, random")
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

    const std::optional<data::TrigTableData> trig = data::readTrigTables(*fsim);

    REQUIRE(trig.has_value());

    Random random;
    size_t differences = 0;
    std::string first;

    for (int i = 0; i < 40000; ++i)
    {
        const int16_t aspectA = static_cast<int16_t>(i < 1000 ? 100 : random.range(1, 400));
        const int16_t aspectB = static_cast<int16_t>(i < 1000 ? 100 : random.range(1, 400));

        put(image, kAspectA, aspectA);
        put(image, kAspectB, aspectB);

        const int32_t count = random.range(0, 8);
        int32_t angle = 0;

        switch (random.next() % 4)
        {
        case 0:
            angle = random.range(-0x40, 0x40);
            break;
        case 1:
            angle = static_cast<int32_t>(random.next());
            break;
        default:
            angle = random.range(-0x4000, 0x4000);
            break;
        }

        std::array<int16_t, 16> in{};

        for (int16_t& v : in)
        {
            v = static_cast<int16_t>(random.next() % 2 == 0 ? random.range(-64, 64)
                                                            : static_cast<int32_t>(random.next()));
        }

        std::array<int16_t, 16> theirs{};
        std::array<int16_t, 16> ours{};

        theirs.fill(0x5A5A);
        ours.fill(0x5A5A);

        const uint32_t args[] = {addressOf(theirs.data()), addressOf(in.data()), static_cast<uint32_t>(count),
                                 static_cast<uint32_t>(angle)};
        const test::OriginalResult result = image.callStack(kRotatePoints, args, 4);

        scene::rotatePoints(ours, in, count, angle, aspectA, aspectB, trig->tables());

        if (result.exception != 0 || theirs != ours)
        {
            if (++differences == 1)
            {
                first = "angle " + std::to_string(angle) + " count " + std::to_string(count) + " aspect " +
                        std::to_string(aspectA) + "/" + std::to_string(aspectB) + ": first point original (" +
                        std::to_string(theirs[0]) + ", " + std::to_string(theirs[1]) + "), ours (" +
                        std::to_string(ours[0]) + ", " + std::to_string(ours[1]) + ")";
            }
        }
    }

    put(image, kAspectA, int16_t{100});
    put(image, kAspectB, int16_t{100});
    CHECK_MESSAGE(differences == 0, first);
}

TEST_CASE("hud original: the heading tape's labels as the original's routine writes them, random")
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

    const std::optional<data::OverlayTables> tables = data::readOverlayTables(*fsim);

    REQUIRE(tables.has_value());

    // The original's import of the C library's sprintf: this program's own.
    using Sprintf = int(__cdecl*)(char*, const char*, ...);
    const Sprintf crt = &std::sprintf;

    put(image, kSprintfImport, addressOf(reinterpret_cast<const void*>(crt)));

    const std::string_view format = tables->hudFormats[data::kHudFormatHeadingLabel].view();

    Random random;
    size_t differences = 0;
    std::string first;

    for (int i = 0; i < 20000; ++i)
    {
        const int32_t value = i < 15000 ? random.range(-7300, 7300) : random.range(-1000000, 1000000);
        std::array<char, 32> theirs{};
        std::array<char, 32> ours{};
        const uint32_t args[] = {addressOf(theirs.data()), static_cast<uint32_t>(value)};
        const test::OriginalResult result = image.callStack(kHeadingLabel, args, 2);
        const size_t length = scene::headingLabel(ours, format, value);

        ours[length < ours.size() ? length : ours.size() - 1] = 0;

        if (result.exception != 0 || std::string_view(theirs.data()) != std::string_view(ours.data()))
        {
            if (++differences == 1)
            {
                first = "value " + std::to_string(value) + ": original \"" + theirs.data() + "\", ours \"" +
                        ours.data() + "\"";
            }
        }
    }

    CHECK_MESSAGE(differences == 0, first);
}

TEST_CASE("hud original: the overlay's texts as the C library's sprintf makes them with the original's formats")
{
    const std::string folder = reborn::test::gameFolder();

    if (folder.empty())
    {
        MESSAGE("skipped: no game folder (REBORN_GAME_DIR)");
        return;
    }

    const std::optional<std::vector<uint8_t>> fsim = readFile(folder + "/FSIM.LBB");

    REQUIRE(fsim.has_value());

    const std::optional<data::OverlayTables> tables = data::readOverlayTables(*fsim);

    REQUIRE(tables.has_value());

    Random random;
    size_t compared = 0;
    size_t differences = 0;
    std::string first;

    const auto compare = [&](std::string_view format, const char* theirs, std::string_view ours)
    {
        ++compared;

        if (std::string_view(theirs) != ours && ++differences == 1)
        {
            first = "\"" + std::string(format) + "\": sprintf \"" + theirs + "\", ours \"" + std::string(ours) + "\"";
        }
    };

    std::array<char, 256> theirs{};
    std::array<char, 256> ours{};

    // The HUD's formats: none, one or two numbers, or a number and a text.
    for (const data::OverlayText& text : tables->hudFormats)
    {
        const std::string format(text.view());
        size_t numbers = 0;
        bool hasText = false;

        for (size_t at = 0; at + 1 < format.size(); ++at)
        {
            if (format[at] == '%')
            {
                if (format[at + 1] == '%')
                {
                    ++at;
                    continue;
                }

                size_t end = at + 1;

                while (end < format.size() &&
                       std::string_view("-0123456789.lh").find(format[end]) != std::string_view::npos)
                {
                    ++end;
                }

                if (end < format.size() && format[end] == 's')
                {
                    hasText = true;
                }
                else
                {
                    ++numbers;
                }
            }
        }

        for (int i = 0; i < 4000; ++i)
        {
            const int32_t a = randomNumber(random);
            const int32_t b = randomNumber(random);
            const std::string_view name = tables->viewNames[static_cast<size_t>(random.range(0, 7))].view();
            const std::string nameText(name);
            size_t length = 0;

            if (hasText)
            {
                std::sprintf(theirs.data(), format.c_str(), a, nameText.c_str());

                const scene::FormatArg args[] = {a, name};

                length = scene::formatText(ours, format, args);
            }
            else if (numbers == 2)
            {
                std::sprintf(theirs.data(), format.c_str(), a, b);

                const scene::FormatArg args[] = {a, b};

                length = scene::formatText(ours, format, args);
            }
            else if (numbers == 1)
            {
                std::sprintf(theirs.data(), format.c_str(), a);

                const scene::FormatArg args[] = {a};

                length = scene::formatText(ours, format, args);
            }
            else
            {
                std::sprintf(theirs.data(), "%s", format.c_str());
                length = scene::formatText(ours, format, {});
            }

            compare(format, theirs.data(), std::string_view(ours.data(), length));
        }
    }

    // The status line's.
    const std::string status(tables->statusLineFormat.view());

    for (int i = 0; i < 20000; ++i)
    {
        const std::string view(tables->viewNames[static_cast<size_t>(random.range(0, 7))].view());
        const std::string side(tables->sideTexts[static_cast<size_t>(random.range(0, 2))].view());
        const std::string callsign = i % 2 == 0 ? std::string() : std::string("Su-27");
        const int32_t speed = randomNumber(random);
        const int32_t heading = randomNumber(random);
        const int32_t altitude = randomNumber(random);
        const int32_t climb = randomNumber(random);
        const int32_t hours = random.range(0, 23);
        const int32_t minutes = random.range(0, 59);
        const int32_t seconds = random.range(0, 59);

        std::sprintf(theirs.data(), status.c_str(), view.c_str(), callsign.c_str(), side.c_str(), speed, heading,
                     static_cast<long>(altitude), climb, hours, minutes, seconds);

        const scene::FormatArg args[] = {std::string_view(view),
                                         std::string_view(callsign),
                                         std::string_view(side),
                                         speed,
                                         heading,
                                         altitude,
                                         climb,
                                         hours,
                                         minutes,
                                         seconds};
        const size_t length = scene::formatText(ours, status, args);

        compare(status, theirs.data(), std::string_view(ours.data(), length));
    }

    MESSAGE(compared, " texts compared");
    CHECK_MESSAGE(differences == 0, first);
}
