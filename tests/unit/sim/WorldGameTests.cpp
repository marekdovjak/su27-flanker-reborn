// sim's world with the game's own data (the desktop, with REBORN_GAME_DIR; without it the cases say so and pass):
// FSIM.LBB's tables and SHPLIB.LBB's kinds, AIR1.TRK loaded and its player placed on the runway as the original places
// it, AIR1.TRK played with its records to its own quit, every mission and track of the game folder loaded and run a few
// steps, every track played to its end (.claude/docs/sim.md "Tests").
#define _CRT_SECURE_NO_WARNINGS // std::fopen, as the other platforms have it
#include "data/TrackSteps.h"
#include "sim/World.h"

#include <doctest/doctest.h>

#include <algorithm>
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

// The game folder as a path, empty without it (a path of a null pointer is undefined: GCC warns, -Wnonnull, where it
// sees the null).
std::filesystem::path gameDir()
{
    return kGameDir == nullptr ? std::filesystem::path() : std::filesystem::path(kGameDir);
}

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
            std::optional<std::vector<uint8_t>> bytes = readFile(gameDir() / std::string(name));

            found = files_.emplace(std::string(name), bytes ? std::move(*bytes) : std::vector<uint8_t>()).first;
        }

        return found->second;
    }

private:
    std::map<std::string, std::vector<uint8_t>> files_;
};

// A map library's blocks, each read once and kept while it lives.
class LibraryBlocks final : public MapFiles
{
public:
    explicit LibraryBlocks(const data::Library& library) : library_(library) {}

    std::span<const uint8_t> mapFile(std::string_view name) override
    {
        auto kept = files_.find(std::string(name));

        if (kept == files_.end())
        {
            std::vector<uint8_t> file;

            if (const std::optional<data::LibraryEntry> entry = library_.find(name))
            {
                file.resize(entry->size);

                if (library_.read(*entry, file) != data::LibraryRead::Ok)
                {
                    file.clear();
                }
            }

            kept = files_.emplace(std::string(name), std::move(file)).first;
        }

        return kept->second;
    }

private:
    const data::Library& library_;
    std::map<std::string, std::vector<uint8_t>> files_;
};

// The game's data, loaded once.
struct Game
{
    Folder folder;
    GameData data;
    GameDataResult result;
    std::unique_ptr<GroundStore> store = std::make_unique<GroundStore>();    // every world's in turn
    std::unique_ptr<AiStore> aiStore = std::make_unique<AiStore>();          // the same
    std::unique_ptr<TrailStore> trailStore = std::make_unique<TrailStore>(); // the same
};

Game& game()
{
    static std::unique_ptr<Game> loaded;

    if (!loaded)
    {
        loaded = std::make_unique<Game>();

        std::vector<uint8_t> scratch(2 * 0x10000);

        loaded->result = loadGameData(loaded->folder, loaded->data, scratch);
    }

    return *loaded;
}

std::string upper(std::string text)
{
    for (char& c : text)
    {
        if (c >= 'a' && c <= 'z')
        {
            c = static_cast<char>(c - 'a' + 'A');
        }
    }

    return text;
}

std::vector<std::filesystem::path> gameFiles(std::string_view extension)
{
    std::vector<std::filesystem::path> files;

    for (const auto& entry : std::filesystem::recursive_directory_iterator(gameDir()))
    {
        if (entry.is_regular_file() && upper(entry.path().extension().string()) == extension)
        {
            files.push_back(entry.path());
        }
    }

    return files;
}
} // namespace

TEST_CASE("world (game): FSIM.LBB's tables and SHPLIB.LBB's kinds")
{
    if (kGameDir == nullptr)
    {
        MESSAGE("REBORN_GAME_DIR not given: the game's data are not read");
        return;
    }

    Game& g = game();

    REQUIRE(g.result.error == GameDataError::None);

    const data::SimTables& tables = g.data.tables;

    CHECK(tables.aircraftTypes[0].kind == 0x44); // the Su-27
    CHECK(tables.aircraftTypes[0].groundHeight == 162);
    CHECK((tables.aircraftTypes[0].flags & data::kAircraftTypeFlightTogether) != 0);
    CHECK(tables.airfields[4].position.x == 368000);
    CHECK(tables.airfields[4].position.z == -1062400);
    CHECK(tables.airfields[4].length == 36800);
    CHECK(tables.airfields[4].heading == 2958);
    CHECK(tables.olderAirfield.position.x == tables.airfields[5].position.x);
    CHECK(tables.olderAirfield.heading == 15473);
    CHECK(tables.airfields[5].heading == 7281);
    CHECK(tables.gearContact.contactHeight == 162);
    CHECK(tables.gearContact.poseHeight == 32);
    CHECK(tables.gearContact.point.x == 32);
    CHECK(tables.gearContact.point.y == -129);
    CHECK(tables.cloudGenerator == 0x456789u);

    // The T key's smoke trails: behind the nose and beside it, one each way.
    CHECK(tables.smokeOffsets[0].x == -185);
    CHECK(tables.smokeOffsets[0].y == 0);
    CHECK(tables.smokeOffsets[0].z == -464);
    CHECK(tables.smokeOffsets[1].x == -185);
    CHECK(tables.smokeOffsets[1].y == 0);
    CHECK(tables.smokeOffsets[1].z == 464);
    CHECK(tables.engineNozzles[0].x == -371);
    CHECK(tables.engineNozzles[0].y == -32);
    CHECK(tables.engineNozzles[0].z == -74);
    CHECK(tables.engineNozzles[1].x == -371);
    CHECK(tables.engineNozzles[1].y == -32);
    CHECK(tables.engineNozzles[1].z == 74);

    // The words before an AI's largest speeds, which a height below 0 reads: the Su-27's table is the first of the
    // run (zeros before it), the fifth type's lies after the sixth's.
    CHECK(tables.aircraftTypes[0].ai.belowMaxSpeeds[7] == 0);
    CHECK(tables.aircraftTypes[4].ai.belowMaxSpeeds == tables.aircraftTypes[5].ai.maxSpeeds);
    CHECK_FALSE(tables.weaponTypes[0].present);
    CHECK(tables.weaponTypes[1].present); // the gun
    CHECK(tables.weaponTypes[1].kind == 0x100u);

    // The Su-27's kind, kept: its model is in the libraries.
    CHECK(g.data.kinds[0x44].hasShape);
    CHECK((g.data.kinds[0x44].flags & 0x7FF) == 0x41F);
    MESSAGE(g.result.kindsKept, " object kinds kept");
}

TEST_CASE("world (game): the player's aircraft before a flight group places it, as the original's")
{
    if (kGameDir == nullptr)
    {
        MESSAGE("REBORN_GAME_DIR not given: the game's data are not read");
        return;
    }

    Game& g = game();

    REQUIRE(g.result.error == GameDataError::None);

    // What the original's trace holds at every step of a track that places no player (M6g's survey, verified
    // 2026-12-24 with the 16 such tracks).
    auto world = std::make_unique<World>(g.data);
    const PlayerAircraft& player = world->player;

    CHECK_FALSE(world->playerPlaced);
    CHECK(player.engines.state[0] == EngineState::None);
    CHECK(player.engines.state[1] == EngineState::None);
    CHECK(player.engines.spinning[0] == 1);
    CHECK(player.engines.spinning[1] == 1);

    for (const core::fixed::Vector3i& axis : player.pathFine.axis)
    {
        CHECK(axis.x == 0);
        CHECK(axis.y == 0x20000);
        CHECK(axis.z == 0);
    }

    CHECK(player.decoys.count == 0x20);
    CHECK(player.decoys.nextClock == 0);
    CHECK(player.navigation.landingPhase == 0);
}

TEST_CASE("world (game): AIR1.TRK's player on the runway, as the original places it")
{
    if (kGameDir == nullptr)
    {
        MESSAGE("REBORN_GAME_DIR not given: AIR1.TRK is not loaded");
        return;
    }

    Game& g = game();

    REQUIRE(g.result.error == GameDataError::None);

    const std::optional<std::vector<uint8_t>> bytes = readFile(gameDir() / "MISSION/AIR1.TRK");

    REQUIRE(bytes.has_value());

    data::Mission mission;

    REQUIRE(mission.open(*bytes, data::MissionStart::Play) == data::MissionError::None);

    auto world = std::make_unique<World>(g.data);
    LoadOptions options;

    options.groundStore = g.store.get();
    options.aiStore = g.aiStore.get();
    options.trailStore = g.trailStore.get();

    const LoadResult result = world->load(mission, options);

    REQUIRE(result.error == LoadError::None);
    CHECK(result.flightGroups == 1);
    CHECK(world->version == data::MissionVersion::FM10);
    CHECK(world->demoMap);
    CHECK(world->clock == 739200u);
    CHECK(world->random.state() == 5728u);
    CHECK(world->clouds.state() == 0x456789u);
    CHECK(world->playerPlaced);

    // The values every step of the reference holds until the flight model moves them (verified 2026-12-19).
    const PlayerAircraft& player = world->player;

    REQUIRE(world->objects.first() == &player);
    CHECK(player.next() == nullptr);
    CHECK(player.id == 1);
    CHECK(player.kind == 68u);
    CHECK(player.side == 1);
    CHECK(player.flags == 0x1F41Fu);
    CHECK(player.health == 640);
    CHECK(player.pose.position.x == 352433);
    CHECK(player.pose.position.y == 161);
    CHECK(player.pose.position.z == -1095779);
    CHECK(player.regime == PlayerAircraft::kRegimeGround);
    CHECK(player.switches.on == 1);
    CHECK(player.switches.clock == 739200);
    CHECK(player.switches.travel[0] == 64);
    CHECK(player.oldPosition.x == 1409784);
    CHECK(player.oldPosition.y == 648);
    CHECK(player.oldPosition.z == -4383000);
    CHECK(player.fmPosition.x == 11278272);
    CHECK(player.pathFine.axis[0].x == 55400);
    CHECK(player.pathFine.axis[0].z == -118784);

    world->beginFrame();
    world->step();
    CHECK(world->clock == 739201u);
    CHECK(world->objects.count() == 1);
}

namespace
{
// A track played as the program plays it headless: a frame a step, to its end or `limit` steps. The steps run.
uint32_t playTrack(World& world, uint32_t limit)
{
    uint32_t done = 0;

    for (; done < limit; ++done)
    {
        world.beginFrame();

        if (!world.step())
        {
            break;
        }

        if (world.endFrame())
        {
            ++done;
            break;
        }
    }

    return done;
}
} // namespace

TEST_CASE("world (game): AIR1.TRK played: its controls each step, the flaps' key, its own quit")
{
    if (kGameDir == nullptr)
    {
        MESSAGE("REBORN_GAME_DIR not given: AIR1.TRK is not played");
        return;
    }

    Game& g = game();

    REQUIRE(g.result.error == GameDataError::None);

    const std::optional<std::vector<uint8_t>> bytes = readFile(gameDir() / "MISSION/AIR1.TRK");

    REQUIRE(bytes.has_value());

    data::Mission mission;

    REQUIRE(mission.open(*bytes, data::MissionStart::Play) == data::MissionError::None);

    data::TrackSteps steps;

    REQUIRE(steps.open(*bytes, mission.stepsOffset()) == data::TrackError::None);

    auto world = std::make_unique<World>(g.data);
    LoadOptions options;

    options.track = &steps;
    options.groundStore = g.store.get();
    options.aiStore = g.aiStore.get();
    options.trailStore = g.trailStore.get();
    REQUIRE(world->load(mission, options).error == LoadError::None);
    REQUIRE(world->track.playing());

    // As the reference has them (verified 2026-12-19): the first record's controls in step 0, the next one's in step 1.
    world->beginFrame();
    REQUIRE(world->step());
    CHECK(world->input.pitch == 3);
    CHECK(world->input.roll == 7);
    CHECK(world->input.rudder == 0);
    CHECK(world->input.throttle == 83);
    CHECK(world->input.pitchStep == 4);
    CHECK_FALSE(world->endFrame());
    REQUIRE(world->step());
    CHECK(world->input.pitch == 0);
    CHECK(world->input.roll == 1);
    CHECK(world->input.throttle == 9);

    // The flaps' key in step 234.
    CHECK(playTrack(*world, 232) == 232);
    CHECK(world->player.switches.on == Switches::kGear);
    CHECK(playTrack(*world, 1) == 1);
    CHECK(world->player.switches.on == (Switches::kGear | Switches::kFlaps));
    CHECK(world->player.switches.moving == (Switches::kFlaps | Switches::kChanged));
    CHECK(world->player.switches.clock == 739434);

    // Escape in step 1,499: that step runs, and the flight ends after it (the reference's 1,500 steps).
    CHECK(playTrack(*world, 2000) == 1500 - 235);
    CHECK(world->flightEnd == kFlightQuit);
    CHECK(world->clock == 739200u + 1500u);
}

TEST_CASE("world (game): the instruments' lamps and the g-meter's marks by the state")
{
    if (kGameDir == nullptr)
    {
        MESSAGE("REBORN_GAME_DIR not given: the lamps are not looked at");
        return;
    }

    Game& g = game();

    REQUIRE(g.result.error == GameDataError::None);

    const std::optional<std::vector<uint8_t>> bytes = readFile(gameDir() / "MISSION/AIR1.TRK");

    REQUIRE(bytes.has_value());

    data::Mission mission;

    REQUIRE(mission.open(*bytes, data::MissionStart::Play) == data::MissionError::None);

    auto world = std::make_unique<World>(g.data);
    LoadOptions options;

    options.groundStore = g.store.get();
    options.aiStore = g.aiStore.get();
    options.trailStore = g.trailStore.get();
    REQUIRE(world->load(mission, options).error == LoadError::None);

    PlayerAircraft& player = world->player;

    CHECK(player.leastLoad == 0x80);
    CHECK(player.mostLoad == 0x80);

    // The failures' lamps and the flight control's; the round lamp blinks on the clock's 8, the launch's on its 4.
    player.failures = uint32_t{kFailRadar} | kFailFlightControl;
    player.warnings.set(Warnings::kCaution, 1000);
    player.warnings.set(Warnings::kLaunch, 1000);
    player.switches.on |= Switches::kChute;

    int32_t round = 0;
    int32_t launch = 0;

    for (int32_t i = 0; i < 16; ++i)
    {
        world->beginFrame();
        REQUIRE(world->step());

        const uint32_t lamps = player.warningLamps;

        CHECK((lamps & kWarningLampFailures) == (uint32_t{kFailRadar} | kWarningLampFlightControl));
        round += (lamps & kWarningLampRound) != 0 ? 1 : 0;
        launch += (lamps & kWarningLampLaunch) != 0 ? 1 : 0;
        CHECK((player.switchLamps & Switches::kGear) != 0);
        CHECK((player.switchLamps & Switches::kChute) == 0); // out while the caution lasts
        world->endFrame();
    }

    CHECK(round == 8);
    CHECK(launch == 8);
    CHECK(player.leastLoad <= 0x80);
    CHECK(player.mostLoad >= 0x80);
}

namespace
{
// Every track of the game folder played to its end with its records, a quarter of them: the largest first, dealt out in
// turn, so that the quarters take about the same time. A ctest each (tests/CMakeLists.txt, unit-tracks-<n>), together
// every track.
constexpr size_t kTrackParts = 4;

void playTracksOfPart(size_t part)
{
    if (kGameDir == nullptr)
    {
        MESSAGE("REBORN_GAME_DIR not given: the game's tracks are not played");
        return;
    }

    Game& g = game();

    REQUIRE(g.result.error == GameDataError::None);

    std::vector<std::filesystem::path> files = gameFiles(".TRK");

    std::sort(files.begin(), files.end(),
              [](const std::filesystem::path& a, const std::filesystem::path& b)
              {
                  const auto sizeA = std::filesystem::file_size(a);
                  const auto sizeB = std::filesystem::file_size(b);
                  return sizeA != sizeB ? sizeA > sizeB : a < b;
              });

    size_t played = 0;
    size_t quit = 0;
    size_t passedBy = 0;

    for (size_t i = part; i < files.size(); i += kTrackParts)
    {
        const std::filesystem::path& path = files[i];

        INFO(path.string());

        const std::optional<std::vector<uint8_t>> bytes = readFile(path);

        REQUIRE(bytes.has_value());

        data::Mission mission;

        REQUIRE(mission.open(*bytes, data::MissionStart::Play) == data::MissionError::None);

        if (!mission.isTrack())
        {
            continue;
        }

        data::TrackSteps steps;

        REQUIRE(steps.open(*bytes, mission.stepsOffset()) == data::TrackError::None);

        auto world = std::make_unique<World>(g.data);
        LoadOptions options;

        options.track = &steps;
        options.groundStore = g.store.get();
        options.aiStore = g.aiStore.get();
        options.trailStore = g.trailStore.get();

        const LoadResult loaded = world->load(mission, options);

        if (loaded.error != LoadError::None)
        {
            continue;
        }

        const uint32_t done = playTrack(*world, steps.lastStep() + 1);

        if (world->flightEnd != kFlightTrackEnded && world->flightEnd != kFlightQuit)
        {
            // The world was left empty: AI aircraft past the world's pool not made, so the clock jumped to the next
            // flight group past the track's records, which are never read again (none since the AI aircraft and the
            // ground objects are made: they stay in the world until their flight's or the track's end).
            CHECK(world->aiAircraftNotMade > 0);
            ++passedBy;

            continue;
        }

        // It ends at its last record, or before it by its own quit.
        CHECK(done <= steps.lastStep());

        if (world->flightEnd == kFlightTrackEnded)
        {
            CHECK(done == steps.lastStep());
            CHECK(world->track.recordsRead() == steps.recordCount());
        }

        quit += world->flightEnd == kFlightQuit ? 1 : 0;
        ++played;
    }

    MESSAGE(played, " tracks played to their end, ", quit, " of them by their own quit; ", passedBy,
            " passed by the clock in a world left empty (AI aircraft past its pool)");

    // The game's own 22 tracks at least, this part's share of them.
    CHECK(played >= (22 + kTrackParts - 1 - part) / kTrackParts);
}
} // namespace

TEST_CASE("world (game): tracks played to their end with their records, part 1 of 4")
{
    playTracksOfPart(0);
}

TEST_CASE("world (game): tracks played to their end with their records, part 2 of 4")
{
    playTracksOfPart(1);
}

TEST_CASE("world (game): tracks played to their end with their records, part 3 of 4")
{
    playTracksOfPart(2);
}

TEST_CASE("world (game): tracks played to their end with their records, part 4 of 4")
{
    playTracksOfPart(3);
}

TEST_CASE("world (game): every mission flown and every track played loads and steps")
{
    if (kGameDir == nullptr)
    {
        MESSAGE("REBORN_GAME_DIR not given: the game's missions are not loaded");
        return;
    }

    Game& g = game();

    REQUIRE(g.result.error == GameDataError::None);

    size_t loaded = 0;
    size_t placed = 0;

    // The map's cells as the load fills them: the most sub-blocks and entries of one file against this code's pools.
    LibraryBlocks map(g.data.mapLibrary);
    LibraryBlocks demoMap(g.data.demoMapLibrary);
    size_t mostSubBlocks = 0;
    size_t mostEntries = 0;
    size_t mostGroundObjects = 0;
    size_t mostChannels = 0;
    size_t mostMounts = 0;

    for (const char* extension : {".MIS", ".TRK"})
    {
        for (const std::filesystem::path& path : gameFiles(extension))
        {
            INFO(path.string());

            const std::optional<std::vector<uint8_t>> bytes = readFile(path);

            REQUIRE(bytes.has_value());

            const data::MissionStart start =
                std::string(extension) == ".MIS" ? data::MissionStart::Fly : data::MissionStart::Play;
            data::Mission mission;

            REQUIRE(mission.open(*bytes, start) == data::MissionError::None);

            auto world = std::make_unique<World>(g.data);
            LoadOptions options;

            options.start = start;
            options.seed = 1234;
            options.mapFiles = usesDemoMap(mission, start) ? &demoMap : &map;
            options.groundStore = g.store.get();
            options.aiStore = g.aiStore.get();
            options.trailStore = g.trailStore.get();

            const LoadResult result = world->load(mission, options);

            CHECK_MESSAGE(result.error == LoadError::None, loadErrorText(result.error));

            if (result.error != LoadError::None)
            {
                continue;
            }

            ++loaded;
            placed += world->playerPlaced ? 1 : 0;

            for (int step = 0; step < 32 && world->flightEnd == kFlightOn; ++step)
            {
                world->beginFrame();

                if (world->flightEnd == kFlightOn)
                {
                    world->step();
                }
            }

            CHECK(g.store->cells.lost() == 0);
            mostSubBlocks = std::max(mostSubBlocks, g.store->cells.subBlocks());
            mostEntries = std::max(mostEntries, g.store->cells.entriesUsed());
            mostGroundObjects = std::max(mostGroundObjects, world->groundObjectCount());

            size_t channels = 0;
            size_t mounts = 0;

            for (size_t i = 0; i < world->groundObjectCount(); ++i)
            {
                channels += world->groundObject(i).channelCount;
                mounts += world->groundObject(i).mountCount;
            }

            mostChannels = std::max(mostChannels, channels);
            mostMounts = std::max(mostMounts, mounts);
        }
    }

    MESSAGE(loaded, " missions and tracks loaded, the player placed in ", placed, "; the most map sub-blocks read ",
            mostSubBlocks, " (of ", MapCells::kMaxSubBlocks, "), entries ", mostEntries, " (of ", MapCells::kMaxEntries,
            "), ground objects ", mostGroundObjects, " (of ", GroundStore::kMaxObjects, "), fire channels ",
            mostChannels, " (of ", GroundStore::kMaxChannels, "), weapon mounts ", mostMounts, " (of ",
            GroundStore::kMaxMounts, ")");
    CHECK(loaded >= 74);
}
