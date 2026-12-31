// The ground of the game's map against the references (the desktop, with the game folder as REBORN_GAME_DIR and the
// reference traces as REBORN_TRACES_DIR; without them the cases say so and pass): wherever the original looked at the
// ground under the player (player.ground.check_in refreshed), the height there from MAP.LBB is the recorded
// player.ground.height (.claude/docs/map.md "Tests").
#define _CRT_SECURE_NO_WARNINGS // std::fopen, as the other platforms have it
#include "data/FileLookup.h"
#include "data/Library.h"
#include "data/Trace.h"
#include "sim/Ground.h"

#include <doctest/doctest.h>

#include <cstdio>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

using namespace reborn::data;
using namespace reborn::sim;

namespace
{
#if defined(REBORN_GAME_DIR_STRING)
const char* const kGameDir = REBORN_GAME_DIR_STRING;
#else
const char* kGameDir = nullptr; // not const: MSVC 14.44 (VS 2022) warns C4127 on a constant test
#endif

#if defined(REBORN_TRACES_DIR_STRING)
const char* const kTracesDir = REBORN_TRACES_DIR_STRING;
#else
const char* kTracesDir = nullptr; // not const: MSVC 14.44 (VS 2022) warns C4127 on a constant test
#endif

std::optional<std::vector<uint8_t>> readFile(const std::string& path)
{
    std::FILE* file = std::fopen(path.c_str(), "rb");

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

    const bool failed = std::ferror(file) != 0;

    std::fclose(file);

    if (failed)
    {
        return std::nullopt;
    }

    return bytes;
}

// The map's blocks read from a library, each once, kept while the files live.
class LibraryMapFiles final : public MapFiles
{
public:
    bool open(const std::string& path)
    {
        std::optional<std::vector<uint8_t>> bytes = readFile(path);

        if (!bytes)
        {
            return false;
        }

        bytes_ = std::move(*bytes);

        return library_.open(bytes_) == LibraryError::None;
    }

    std::span<const uint8_t> mapFile(std::string_view name) override
    {
        const std::string key(name);
        auto kept = files_.find(key);

        if (kept == files_.end())
        {
            std::vector<uint8_t> file;

            if (const std::optional<LibraryEntry> entry = library_.find(name))
            {
                file.resize(entry->size);
                REQUIRE(library_.read(*entry, file) == LibraryRead::Ok);
            }

            kept = files_.emplace(key, std::move(file)).first;
        }

        return kept->second;
    }

private:
    std::vector<uint8_t> bytes_;
    Library library_;
    std::map<std::string, std::vector<uint8_t>> files_;
};

struct Agreement
{
    size_t refreshes = 0;
    size_t same = 0;
    size_t aboveGround = 0;
};

// Each step where the original refreshed player.ground.height (check_in set again: 2 over the ground, 16 at 0), the
// ground's height at the player's position plus the flight path's direction >> 5 (16 m ahead), as the original
// looks, clamped below at 0.
Agreement compare(const std::string& flight, Ground& ground)
{
    Agreement agreement;
    const std::optional<std::vector<uint8_t>> bytes =
        readFile(std::string(kTracesDir == nullptr ? "" : kTracesDir) + "/" + flight + ".trace");

    REQUIRE_MESSAGE(bytes.has_value(), flight << ": cannot be read");

    TraceReader reader;

    REQUIRE(reader.open(*bytes) == TraceError::None);

    const TraceFieldTable& steps = reader.stepFields();
    const TraceFieldTable& objects = reader.objectFields();

    const auto field = [](const TraceFieldTable& table, std::string_view name)
    {
        const std::optional<size_t> index = table.find(name);

        REQUIRE_MESSAGE(index.has_value(), std::string(name));

        return table.field(*index);
    };

    const TraceField height = field(steps, "player.ground.height");
    const TraceField checkIn = field(steps, "player.ground.check_in");
    const TraceField pathX = field(steps, "player.path.axis0.x"); // the path's direction is the first column
    const TraceField pathZ = field(steps, "player.path.axis2.x");
    const TraceField id = field(objects, "id");
    const TraceField positionX = field(objects, "position.x");
    const TraceField positionZ = field(objects, "position.z");

    TraceCursor cursor = reader.steps();
    TraceStep step;
    int64_t before = 0;
    bool first = true;

    while (cursor.next(step))
    {
        const int64_t check = traceValue(checkIn, step.values).asInt();
        const bool refreshed = (check == 2 || check == 16) && (first || before == 0);

        before = check;
        first = false;

        if (!refreshed)
        {
            continue;
        }

        std::optional<uint32_t> player;

        for (uint32_t i = 0; i < step.objectCount; ++i)
        {
            if (traceValue(id, step.object(i)).asInt() == 1) // the player in the four references
            {
                player = i;
            }
        }

        REQUIRE(player.has_value());

        const int32_t z = static_cast<int32_t>(traceValue(positionZ, step.object(*player)).asInt()) +
                          (static_cast<int16_t>(traceValue(pathZ, step.values).asInt()) >> 5);
        const int32_t x = static_cast<int32_t>(traceValue(positionX, step.object(*player)).asInt()) +
                          (static_cast<int16_t>(traceValue(pathX, step.values).asInt()) >> 5);
        const GroundHeight found = ground.height(z, x);

        REQUIRE(found.fault == reborn::core::x86::DivisionFault::None);

        int32_t metres = found.height >> 5;

        metres = metres < 0 ? 0 : metres;

        const int64_t recorded = traceValue(height, step.values).asInt();

        ++agreement.refreshes;
        agreement.aboveGround += recorded != 0 ? 1 : 0;

        if (metres == recorded && check == (metres > 0 ? 2 : 16))
        {
            ++agreement.same;
        }
        else
        {
            CHECK_MESSAGE(metres == recorded,
                          flight << " step " << step.number << ": " << metres << " m, recorded " << recorded);
        }
    }

    return agreement;
}
} // namespace

TEST_CASE("ground game: the height under the player where the original looked, in the four references")
{
    if (kGameDir == nullptr || kTracesDir == nullptr)
    {
        MESSAGE("skipped: no game folder (REBORN_GAME_DIR) or reference traces (REBORN_TRACES_DIR)");
        return;
    }

    // MAP.LBB for all four: AIR1 and SWEEP1 (FM10 tracks, which the original plays over MAP0.LBB) see 0 there in
    // both maps; the live flights (FM10 missions flown as FM15) fly over MAP.LBB.
    auto files = std::make_unique<LibraryMapFiles>();

    REQUIRE(files->open(std::string(kGameDir) + "/" + std::string(kMapLibraryName)));

    auto demo = std::make_unique<LibraryMapFiles>();

    REQUIRE(demo->open(std::string(kGameDir) + "/" + std::string(kDemoMapLibraryName)));

    size_t refreshes = 0;
    size_t aboveGround = 0;

    for (const std::string flight : {"AIR1", "SWEEP1", "T_FREEF_TURNS", "T_FTOFF_CLIMB"})
    {
        for (const char* run : {"-a", "-b"})
        {
            for (MapFiles* map : {static_cast<MapFiles*>(files.get()), static_cast<MapFiles*>(demo.get())})
            {
                const bool demoMap = map == demo.get();

                if (demoMap && flight.rfind("T_", 0) == 0)
                {
                    continue; // the live flights are not over MAP0.LBB
                }

                auto ground = std::make_unique<Ground>(*map);
                const Agreement agreement = compare(flight + run, *ground);

                CHECK(agreement.same == agreement.refreshes);
                CHECK(ground->error() == MapError::None);

                if (!demoMap)
                {
                    refreshes += agreement.refreshes;
                    aboveGround += agreement.aboveGround;
                }
            }
        }
    }

    // Recorded 2026-12-19: 89, 63, 189 and 227 looks a run, 47 of them above 0 (T_FTOFF_CLIMB's take-off and climb).
    CHECK(refreshes == 2 * (89 + 63 + 189 + 227));
    CHECK(aboveGround == 2 * 47);
    MESSAGE(refreshes, " looks at the ground in the four references' eight runs, ", aboveGround,
            " above 0 m: every one the same");
}
