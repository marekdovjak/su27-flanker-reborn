// Two flights of a network game in one program: a computer of the game with its world, its stores and its session, and
// the host with one who joins it over a network made here (.claude/docs/network.md "Tests"). They fly the game's own
// missions, from REBORN_GAME_DIR.
#pragma once

#include "data/Mission.h"
#include "data/TrackSteps.h"
#include "data/TrackWriter.h"
#include "net/Session.h"
#include "sim/AiAircraft.h"
#include "sim/Effect.h"
#include "sim/GroundObjects.h"
#include "sim/Hits.h"
#include "sim/RemoteAircraft.h"
#include "sim/Shell.h"
#include "sim/Trail.h"
#include "sim/Weapon.h"
#include "sim/World.h"
#include "unit/net/MadeNetwork.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace reborn::test::flights
{

using net::Session;
using sim::RemoteAircraft;
using sim::SimObject;
using sim::World;

#if defined(REBORN_GAME_DIR_STRING)
inline const char* const kGameDir = REBORN_GAME_DIR_STRING;
#else
inline const char* kGameDir = nullptr; // not const: MSVC 14.44 (VS 2022) warns C4127 on a constant test
#endif

inline std::vector<uint8_t> readFile(const std::string& name)
{
    std::vector<uint8_t> bytes;
    std::FILE* file = std::fopen((std::filesystem::path(kGameDir) / name).string().c_str(), "rb");

    if (file == nullptr)
    {
        return bytes;
    }

    uint8_t buffer[65536];
    size_t got = 0;

    while ((got = std::fread(buffer, 1, sizeof buffer, file)) > 0)
    {
        bytes.insert(bytes.end(), buffer, buffer + got);
    }

    std::fclose(file);

    return bytes;
}

class Folder final : public sim::GameFiles
{
public:
    std::span<const uint8_t> file(std::string_view name) override
    {
        auto found = files_.find(std::string(name));

        if (found == files_.end())
        {
            found = files_.emplace(std::string(name), readFile(std::string(name))).first;
        }

        return found->second;
    }

private:
    std::map<std::string, std::vector<uint8_t>> files_;
};

class LibraryBlocks final : public sim::MapFiles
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

struct GameFolder
{
    Folder folder;
    sim::GameData data;
    sim::GameDataResult result;
};

inline GameFolder& game()
{
    static std::unique_ptr<GameFolder> loaded;

    if (!loaded)
    {
        loaded = std::make_unique<GameFolder>();

        std::vector<uint8_t> scratch(2 * 0x10000);

        loaded->result = sim::loadGameData(loaded->folder, loaded->data, scratch);
    }

    return *loaded;
}

// A computer of the game: its world with its stores, and its session.
struct Computer
{
    explicit Computer(GameFolder& g) : blocks(g.data.mapLibrary), ground(blocks), world(std::make_unique<World>(g.data))
    {
    }

    sim::LoadOptions options()
    {
        sim::LoadOptions with;

        with.seed = 4321;
        with.split = sim::LoadOptions::kSplitFromClock;
        with.mapFiles = &blocks;
        with.ground = &ground;
        with.groundStore = groundStore.get();
        with.aiStore = aiStore.get();
        with.trailStore = trailStore.get();
        with.effectStore = effectStore.get();
        with.weaponStore = weaponStore.get();
        with.hitStore = hitStore.get();
        with.network = session.get();
        with.remoteStore = remoteStore.get();

        return with;
    }

    // A frame of the flight, `ms` after the last.
    sim::FrameEnd frame(uint32_t nowMs, int64_t ms)
    {
        session->frameStarts(nowMs);
        world->beginFrame();
        frameTimes.push_back(world->frameClock.timeMs + ms);

        return world->runSteps(ms, &states);
    }

    // The flight written as a track from here on (after the load, before the session is told of it).
    void record(const data::Mission* mission)
    {
        track = std::make_unique<Track>();

        const std::span<const uint8_t, sizeof(data::CallsignRecord)> callsign = game().data.callsign;

        REQUIRE(data::writeNetworkGameMark(track->bytes, session->ownPlayer()));

        const sim::JoinedMission& joined = session->mission();

        REQUIRE((mission != nullptr ? data::writeTrackHead(track->bytes, *mission, world->head, callsign)
                                    : data::writeJoinedTrackHead(track->bytes, world->head, joined.title, callsign,
                                                                 joined.weather, joined.group)));
        track->steps.begin(track->bytes);
        world->recorder = &track->steps;
    }

    // The aircraft of the other computers here, the first and how many.
    const RemoteAircraft* remote(size_t* count = nullptr) const
    {
        const RemoteAircraft* first = nullptr;
        size_t found = 0;

        for (SimObject* object = world->objects.first(); object != nullptr; object = object->next())
        {
            if (const RemoteAircraft* const aircraft = object->remoteAircraft())
            {
                first = first == nullptr ? aircraft : first;
                ++found;
            }
        }

        if (count != nullptr)
        {
            *count = found;
        }

        return first;
    }

    // The player's own and its wingmen flown here.
    size_t ownAircraft() const
    {
        size_t found = 0;

        for (const SimObject* object = world->objects.first(); object != nullptr; object = object->next())
        {
            found += (object->flags & sim::kObjectAircraft) != 0 && world->objects.isOwn(object->id) ? 1u : 0u;
        }

        return found;
    }

    size_t remoteObjects() const
    {
        size_t found = 0;

        for (const SimObject* object = world->objects.first(); object != nullptr; object = object->next())
        {
            found += (object->flags & sim::kObjectRemote) != 0 ? 1u : 0u;
        }

        return found;
    }

    LibraryBlocks blocks;
    sim::Ground ground;
    std::unique_ptr<sim::GroundStore> groundStore = std::make_unique<sim::GroundStore>();
    std::unique_ptr<sim::AiStore> aiStore = std::make_unique<sim::AiStore>();
    std::unique_ptr<sim::TrailStore> trailStore = std::make_unique<sim::TrailStore>();
    std::unique_ptr<sim::EffectStore> effectStore = std::make_unique<sim::EffectStore>();
    std::unique_ptr<sim::WeaponStore> weaponStore = std::make_unique<sim::WeaponStore>();
    std::unique_ptr<sim::HitStore> hitStore = std::make_unique<sim::HitStore>();
    std::unique_ptr<sim::RemoteStore> remoteStore = std::make_unique<sim::RemoteStore>();
    std::unique_ptr<Session> session = std::make_unique<Session>();
    std::unique_ptr<World> world;

    // The state of the world after each step, by its clock.
    struct States final : sim::FrameListener
    {
        bool afterStep(World& w) override
        {
            uint64_t sum = 0xCBF29CE484222325u;
            const auto add = [&sum](int64_t value)
            { sum = (sum ^ static_cast<uint64_t>(value)) * 0x100000001B3u + (sum >> 29); };

            for (const SimObject* object = w.objects.first(); object != nullptr; object = object->next())
            {
                add(object->id);
                add(object->kind);
                add(object->side);
                add(object->health);
                add(object->flags & (sim::kObjectAlive | sim::kObjectRemote | sim::kObjectSteps));
                add(object->pose.position.x);
                add(object->pose.position.y);
                add(object->pose.position.z);

                for (const core::fixed::Vector3s& axis : object->pose.axes.axis)
                {
                    add(axis.x);
                    add(axis.y);
                    add(axis.z);
                }
            }

            of.emplace_back(w.clock, sum);

            return true;
        }

        std::vector<std::pair<uint32_t, uint64_t>> of;
    };

    struct Bytes final : data::TraceSink
    {
        bool write(std::span<const uint8_t> more) override
        {
            of.insert(of.end(), more.begin(), more.end());
            return true;
        }

        std::vector<uint8_t> of;
    };

    struct Track
    {
        Bytes bytes;
        data::TrackStepWriter steps;
    };

    States states;
    std::vector<int64_t> frameTimes; // the clock each frame ran to
    std::unique_ptr<Track> track;
};

// The host and one who joins it.
struct TwoFlights
{
    static constexpr uint32_t kFrame = 20; // ms

    explicit TwoFlights(const std::string& missionFile) : host(game()), guest(game()), file(readFile(missionFile)) {}

    MadeNetwork network;
    Computer host;
    Computer guest;
    std::vector<uint8_t> file;
    data::Mission mission;
    bool guestLoaded = false;
    bool recorded = false; // both flights written as tracks
    sim::FrameEnd hostEnd = sim::FrameEnd::Going;
    sim::FrameEnd guestEnd = sim::FrameEnd::Going;

    bool startHost()
    {
        if (mission.open(file, data::MissionStart::Fly) != data::MissionError::None)
        {
            return false;
        }

        host.session->host(network.computers[0], network.now);
        host.session->begin(*host.world);

        if (host.world->load(mission, host.options()).error != sim::LoadError::None)
        {
            return false;
        }

        if (recorded)
        {
            host.record(&mission);
        }

        host.session->loaded(&mission);

        return true;
    }

    void join(const data::Mission* own = nullptr)
    {
        guest.session->join(network.computers[1], network.computers[0].address, own, network.now);
    }

    void run(uint32_t ms)
    {
        for (uint32_t passed = 0; passed < ms; passed += kFrame)
        {
            network.now += kFrame;

            if (hostEnd == sim::FrameEnd::Going)
            {
                hostEnd = host.frame(network.now, kFrame);
            }

            if (guest.session->stage() == Session::Stage::Flying && guestEnd == sim::FrameEnd::Going)
            {
                guestEnd = guest.frame(network.now, kFrame);
            }
            else if (guest.session->stage() != Session::Stage::Flying)
            {
                guest.session->poll(network.now);

                if (guest.session->stage() == Session::Stage::MissionReady)
                {
                    guest.session->begin(*guest.world);
                    guestLoaded = guest.world->loadJoined(guest.session->mission(), guest.options()).error ==
                                  sim::LoadError::None;

                    if (recorded)
                    {
                        guest.record(nullptr);
                    }

                    guest.session->loaded(nullptr);
                }
            }
        }
    }
};

inline int32_t apart(const SimObject& a, const SimObject& b)
{
    const int32_t x = std::abs(a.pose.position.x - b.pose.position.x);
    const int32_t y = std::abs(a.pose.position.y - b.pose.position.y);
    const int32_t z = std::abs(a.pose.position.z - b.pose.position.z);

    return x > y ? (x > z ? x : z) : (y > z ? y : z);
}

inline bool noGame()
{
    if (kGameDir == nullptr)
    {
        MESSAGE("REBORN_GAME_DIR not given: no mission to fly");
        return true;
    }

    return false;
}

inline constexpr int32_t kMetre = 32; // about: the world's units of a metre

// The track of a flight played, its frames at the flight's times: the same world after every step up to the track's
// last record, at most `after` steps before the flight's end.
inline void checkPlayed(const Computer& flown, int32_t player, size_t after = 20)
{
    const std::vector<uint8_t>& bytes = flown.track->bytes.of;

    REQUIRE(!flown.track->steps.failed());

    data::Mission mission;

    REQUIRE(mission.open(bytes, data::MissionStart::Play) == data::MissionError::None);
    CHECK(mission.isNetworkGame());
    CHECK(mission.networkPlayer() == player);
    REQUIRE(mission.isTrack());

    data::TrackSteps steps;

    REQUIRE(steps.open(bytes, mission.stepsOffset()) == data::TrackError::None);

    const auto computer = std::make_unique<Computer>(game());
    Computer& played = *computer;

    played.session->play(mission.networkPlayer());
    played.session->begin(*played.world);

    sim::LoadOptions options = played.options();

    options.start = data::MissionStart::Play;
    options.track = &steps;
    REQUIRE(played.world->load(mission, options).error == sim::LoadError::None);
    played.session->loaded(&mission);
    played.world->track.readJoining(*played.world);
    CHECK(played.session->stage() == Session::Stage::Flying);
    CHECK(played.world->playerPlaced);

    sim::FrameEnd end = sim::FrameEnd::Going;

    for (size_t i = 0; i < flown.frameTimes.size() && end == sim::FrameEnd::Going; ++i)
    {
        end = played.frame(static_cast<uint32_t>(i), flown.frameTimes[i] - played.world->frameClock.timeMs);
    }

    size_t same = 0;

    while (same < played.states.of.size() && same < flown.states.of.size() &&
           played.states.of[same] == flown.states.of[same])
    {
        ++same;
    }

    MESSAGE("player ", player, ": ", bytes.size(), " bytes, ", steps.recordCount(), " records, ", same, " of ",
            flown.states.of.size(), " steps the same");
    CHECK(same == played.states.of.size());
    CHECK(same + after >= flown.states.of.size());
}

} // namespace reborn::test::flights
