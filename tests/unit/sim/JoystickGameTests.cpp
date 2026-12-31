// The window's joystick through a flight run (the desktop, with REBORN_GAME_DIR; without it the case says so and
// passes): T_FREEF.MIS flown frame by frame as reborn's window flies it, a joystick's readings given before each frame
// (FlightRun::windowJoystick, as the window gives its device's: several frames a step, changes within a step), the
// trace's head written at the end; then the same flight headless from that trace's controls: the same trace byte for
// byte (.claude/docs/sim.md "The joystick", "Tests").
#define _CRT_SECURE_NO_WARNINGS // std::fopen, as the other platforms have it
#include "data/Trace.h"
#include "data/TraceKeys.h"
#include "sim/HeadlessFlight.h"
#include "sim/World.h"

#include <doctest/doctest.h>

#include <cstdio>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

using namespace reborn;
using namespace reborn::sim;

namespace
{
#if defined(REBORN_GAME_DIR_STRING)
const char* const kGameDir = REBORN_GAME_DIR_STRING;
#else
const char* kGameDir = nullptr; // not const: MSVC 14.44 (VS 2022) warns C4127 on a constant test
#endif

std::optional<std::vector<uint8_t>> readFile(const std::filesystem::path& path)
{
    std::FILE* file = std::fopen(path.string().c_str(), "rb");

    if (file == nullptr)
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

class Folder final : public GameFiles
{
public:
    std::span<const uint8_t> file(std::string_view name) override
    {
        auto found = files_.find(std::string(name));

        if (found == files_.end())
        {
            std::optional<std::vector<uint8_t>> bytes = readFile(std::filesystem::path(kGameDir) / std::string(name));

            found = files_.emplace(std::string(name), bytes ? std::move(*bytes) : std::vector<uint8_t>()).first;
        }

        return found->second;
    }

private:
    std::map<std::string, std::vector<uint8_t>> files_;
};

class Heap final : public FlightHost
{
public:
    void log(std::string_view line) override
    {
        lines.emplace_back(line);
    }

    std::span<uint8_t> memory(size_t size) override
    {
        blocks_.push_back(std::make_unique<uint8_t[]>(size));
        return {blocks_.back().get(), size};
    }

    std::vector<std::string> lines;

private:
    std::vector<std::unique_ptr<uint8_t[]>> blocks_;
};

class Bytes final : public data::TraceSink
{
public:
    bool write(std::span<const uint8_t> bytes) override
    {
        all.insert(all.end(), bytes.begin(), bytes.end());
        return true;
    }

    std::vector<uint8_t> all;
};
} // namespace

TEST_CASE("joystick game: the window's joystick kept in the trace, replayed headless the same")
{
    if (kGameDir == nullptr || !std::filesystem::is_directory(kGameDir))
    {
        MESSAGE("no game folder (REBORN_GAME_DIR): the flight not run");
        return;
    }

    const std::optional<std::vector<uint8_t>> mission =
        readFile(std::filesystem::path(kGameDir) / "MISSION" / "T_FREEF.MIS");

    REQUIRE(mission.has_value());

    Folder folder;
    Heap heap;
    Bytes head;
    Bytes steps;
    FlightSetup setup;

    setup.path = "T_FREEF.MIS";
    setup.file = *mission;
    setup.seed = 1234;
    setup.split = 0;
    setup.steps = 300;
    setup.writer = "the joystick's test";
    setup.trace = &steps;
    setup.traceHead = &head;
    setup.joystickUse = JoystickUse::On;
    setup.windowJoystick = {true, true, true};
    setup.windowJoystickStart = {8192, 8192, 8192, 4000, 0};

    int32_t rolled = 0;

    {
        FlightRun run(folder, setup, heap);

        REQUIRE(run.open());
        CHECK(run.joystickReads());

        uint32_t now = 0;
        uint32_t frame = 0;
        bool flying = true;

        while (flying && frame < 5000)
        {
            // The stick swung across and along, the rudder and the throttle moved, a button now and then; a reading
            // of every frame, three or so frames a step.
            JoystickReading reading{static_cast<int16_t>(8192 + (frame % 97 < 40 ? 3000 : -2500)),
                                    static_cast<int16_t>(8192 + static_cast<int32_t>(frame % 53) * 40),
                                    static_cast<int16_t>(frame % 31 < 10 ? 2000 : 8192),
                                    static_cast<int16_t>(frame / 3 % 300 * 50), static_cast<uint8_t>(frame / 25 % 16)};

            run.windowJoystick(reading);
            flying = run.windowFrame(now);
            rolled |= run.world().input.roll;
            now += 23;
            ++frame;
        }

        const FlightOutcome outcome = run.finish();

        CHECK(outcome.exitCode == 0);
        CHECK(outcome.steps == 300);
    }

    CHECK(rolled != 0);

    std::vector<uint8_t> window = head.all;

    window.insert(window.end(), steps.all.begin(), steps.all.end());

    data::TraceReader reader;

    REQUIRE(reader.open(window) == data::TraceError::None);
    CHECK(reader.property(data::kTraceJoystick) == std::optional<std::string_view>("x y throttle rudder"));
    REQUIRE(reader.property(data::kTraceJoystickCalibration).has_value());
    CHECK(reader.property(data::kTraceJoystickCalibration)->size() == 172);

    size_t readings = 0;

    for (uint32_t i = 0; i < reader.controlCount(); ++i)
    {
        readings += data::traceJoystickInput(reader.control(i).control).has_value() ? 1 : 0;
    }

    CHECK(readings > 300);

    Bytes replayed;
    FlightSetup replay;

    replay.path = "T_FREEF.MIS";
    replay.file = *mission;
    replay.seed = 1234;
    replay.split = 0;
    replay.controlsPath = "the window's trace";
    replay.controls = window;
    replay.writer = setup.writer;
    replay.trace = &replayed;

    const FlightOutcome outcome = runFlight(folder, replay, heap);

    CHECK(outcome.exitCode == 0);
    CHECK(outcome.steps == 300);
    CHECK(replayed.all == window);
}
