// The network game with the game's own missions (the desktop, with REBORN_GAME_DIR; without it the cases say so and
// pass): two flights in one program over a network made here, each with its own world (.claude/docs/network.md
// "Tests").
#define _CRT_SECURE_NO_WARNINGS // std::fopen, as the other platforms have it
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

using namespace reborn;
using namespace reborn::net;
using reborn::test::MadeNetwork;
using sim::RemoteAircraft;
using sim::SimObject;
using sim::World;

namespace
{
#if defined(REBORN_GAME_DIR_STRING)
const char* const kGameDir = REBORN_GAME_DIR_STRING;
#else
const char* kGameDir = nullptr; // not const: MSVC 14.44 (VS 2022) warns C4127 on a constant test
#endif

std::vector<uint8_t> readFile(const std::string& name)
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

GameFolder& game()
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

int32_t apart(const SimObject& a, const SimObject& b)
{
    const int32_t x = std::abs(a.pose.position.x - b.pose.position.x);
    const int32_t y = std::abs(a.pose.position.y - b.pose.position.y);
    const int32_t z = std::abs(a.pose.position.z - b.pose.position.z);
    return x > y ? (x > z ? x : z) : (y > z ? y : z);
}

bool noGame()
{
    if (kGameDir == nullptr)
    {
        MESSAGE("REBORN_GAME_DIR not given: no mission to fly");
        return true;
    }
    return false;
}

constexpr int32_t kMetre = 32; // about: the world's units of a metre
} // namespace

TEST_CASE("net (game): a player joins the host, each sees the other where it is")
{
    if (noGame())
    {
        return;
    }
    REQUIRE(game().result.error == sim::GameDataError::None);
    for (const char* const name : {"MISSION/NC_A2A1.MIS", "MISSION/NO_A2A1.MIS", "MISSION/NC_A2G1.MIS"})
    {
        CAPTURE(name);
        const auto flights = std::make_unique<TwoFlights>(name);
        TwoFlights& f = *flights;
        REQUIRE(f.startHost());
        CHECK(f.host.session->running());
        f.run(1000);
        CHECK(f.host.remote() == nullptr);

        f.join();
        f.run(5000);
        REQUIRE(f.guest.session->stage() == Session::Stage::Flying);
        CHECK(f.guestLoaded);
        CHECK(f.guest.session->ownPlayer() == 1);
        CHECK(f.guest.world->playerPlaced);
        CHECK(uint32_t{f.guest.world->head.stamp} == uint32_t{f.host.world->head.stamp}); // (packed)

        f.run(10000);
        CHECK(f.hostEnd == sim::FrameEnd::Going);
        CHECK(f.guestEnd == sim::FrameEnd::Going);
        // One clock, or nearly.
        const int64_t difference = f.host.world->frameClock.timeMs - f.guest.world->frameClock.timeMs;
        CHECK(std::abs(difference) <= 300);

        // The guest's aircraft at the host's, the host's and its computer's at the guest's.
        const sim::PlayerAircraft& hostPlayer = f.host.world->player;
        const sim::PlayerAircraft& guestPlayer = f.guest.world->player;
        CHECK((guestPlayer.id >> 12) == 1);
        size_t atHost = 0;
        REQUIRE(f.host.remote(&atHost) != nullptr);
        CHECK(atHost == f.guest.ownAircraft());
        const SimObject* const guestThere = f.host.world->objects.find(guestPlayer.id);
        REQUIRE(guestThere != nullptr);
        CHECK(guestThere->remoteAircraft() != nullptr);
        CHECK(guestThere->side == guestPlayer.side);
        CHECK(guestThere->kind == guestPlayer.kind);
        const SimObject* const hostThere = f.guest.world->objects.find(hostPlayer.id);
        REQUIRE(hostThere != nullptr);
        CHECK(hostThere->side == hostPlayer.side);
        const int32_t guestError = apart(*guestThere, guestPlayer);
        const int32_t hostError = apart(*hostThere, hostPlayer);
        MESSAGE(name, ": the guest ", guestError / kMetre, " m off at the host's, the host ", hostError / kMetre,
                " m at the guest's, ", f.guest.remoteObjects(), " remote objects at the guest's, ",
                f.network.bytesSent / 16, " bytes a second");
        CHECK(guestError < 60 * kMetre);
        CHECK(hostError < 60 * kMetre);
        CHECK(f.network.noRoom == 0);
    }
}

TEST_CASE("net (game): the others where they are over a network that loses, delays and doubles")
{
    if (noGame())
    {
        return;
    }
    const auto flights = std::make_unique<TwoFlights>("MISSION/NO_A2A1.MIS"); // no other shoots here
    TwoFlights& f = *flights;
    f.network.seed(77);
    f.network.delay = 40;
    f.network.delaySpread = 60;
    f.network.lostOf256 = 26; // a tenth
    f.network.doubledOf256 = 8;
    REQUIRE(f.startHost());
    f.join();
    f.run(10000);
    REQUIRE(f.guest.session->stage() == Session::Stage::Flying);
    REQUIRE(f.guestLoaded);
    int32_t worst = 0;
    for (int second = 0; second < 12; ++second) // nobody flies them: later they are on the ground
    {
        f.run(1000);
        const RemoteAircraft* const guestThere = f.host.remote();
        const SimObject* const hostThere = f.guest.world->objects.find(f.host.world->player.id);
        REQUIRE(guestThere != nullptr);
        REQUIRE(hostThere != nullptr);
        worst = std::max(worst, apart(*guestThere, f.guest.world->player));
        worst = std::max(worst, apart(*hostThere, f.host.world->player));
    }
    MESSAGE("at most ", worst / kMetre, " m off, ", f.network.lost, " of ", f.network.sent, " datagrams lost");
    CHECK(worst < 100 * kMetre);
    CHECK(f.hostEnd == sim::FrameEnd::Going);
    CHECK(f.guestEnd == sim::FrameEnd::Going);
}

namespace
{
constexpr uint8_t kGun = 1;

// A shell of `from`'s player four steps before the copy of the other's aircraft, where that one will be by then.
bool shootAt(Computer& from, uint16_t id)
{
    SimObject* const target = from.world->objects.find(id);
    sim::Shell* const shell = target != nullptr ? from.world->newShell() : nullptr;
    if (shell == nullptr)
    {
        return false;
    }
    constexpr int32_t kSteps = 4;
    core::fixed::Vector3i at = target->pose.position;
    at.x += kSteps * (target->velocity.x - from.world->game.weapons.types[kGun].muzzleSpeed());
    at.y += kSteps * target->velocity.y;
    at.z += kSteps * target->velocity.z;
    shell->makeAimed(*from.world, {0x4000, 0, 0}, at, kGun, &from.world->player, 64);
    from.world->objects.add(*shell);
    return true;
}
} // namespace

TEST_CASE("net (game): a hit counts at both players, each way, and the last one brings the aircraft down")
{
    if (noGame())
    {
        return;
    }
    const auto flights = std::make_unique<TwoFlights>("MISSION/NC_A2A1.MIS");
    TwoFlights& f = *flights;
    REQUIRE(f.startHost());
    f.join();
    f.run(8000);
    REQUIRE(f.guest.session->stage() == Session::Stage::Flying);
    World& hostWorld = *f.host.world;
    World& guestWorld = *f.guest.world;
    const uint16_t hostId = hostWorld.player.id;
    const uint16_t guestId = guestWorld.player.id;
    const int32_t damage = game().data.weapons.types[kGun].warhead.damage;
    REQUIRE(damage > 0);

    const int32_t guestBefore = guestWorld.player.health;
    REQUIRE(shootAt(f.host, guestId));
    f.run(1500);
    REQUIRE(hostWorld.objects.find(guestId) != nullptr);
    CHECK(guestWorld.player.health == guestBefore - damage);
    CHECK(hostWorld.objects.find(guestId)->health == guestBefore - damage);

    const int32_t hostBefore = hostWorld.player.health;
    REQUIRE(shootAt(f.guest, hostId));
    f.run(1500);
    REQUIRE(guestWorld.objects.find(hostId) != nullptr);
    CHECK(hostWorld.player.health == hostBefore - damage);
    CHECK(guestWorld.objects.find(hostId)->health == hostBefore - damage);

    // No shell left of the other's.
    for (Computer* const computer : {&f.host, &f.guest})
    {
        for (const SimObject* object = computer->world->objects.first(); object != nullptr; object = object->next())
        {
            CHECK((object->weapon() == nullptr || object->weapon()->weaponType != kGun));
        }
    }

    for (int shot = 0; shot < 200 && guestWorld.player.health > 0; ++shot)
    {
        REQUIRE(shootAt(f.host, guestId));
        f.run(400);
    }
    CHECK(guestWorld.player.health <= 0);
    f.run(3000);
    // It falls at both: flown by its own computer, no target any more.
    const SimObject* const fallen = hostWorld.objects.find(guestId);
    REQUIRE(fallen != nullptr);
    CHECK(fallen->health <= 0);
    CHECK((fallen->flags & sim::kDestroyedClears) == 0);
    CHECK(apart(*fallen, guestWorld.player) < 100 * kMetre);
    for (int second = 0; second < 60 && (guestWorld.player.flags & sim::kObjectAlive) != 0; ++second)
    {
        f.run(1000);
    }
    CHECK((guestWorld.player.flags & sim::kObjectAlive) == 0);
    f.run(4000);
    // Its wreck stays at the others' as long as its player does (the original's).
    const SimObject* const wreck = hostWorld.objects.find(guestId);
    REQUIRE(wreck != nullptr);
    CHECK(wreck->health <= 0);
    f.guest.session->leave();
    f.run(1000);
    CHECK(hostWorld.objects.find(guestId) == nullptr);
}

TEST_CASE("net (game): a player who leaves takes its aircraft along; the host's leaving ends the flight")
{
    if (noGame())
    {
        return;
    }
    {
        const auto flights = std::make_unique<TwoFlights>("MISSION/NC_A2A1.MIS");
        TwoFlights& f = *flights;
        REQUIRE(f.startHost());
        f.join();
        f.run(8000);
        REQUIRE(f.guest.session->stage() == Session::Stage::Flying);
        REQUIRE(f.host.remote() != nullptr);
        CHECK(f.host.session->others() == 1);
        f.guest.session->leave();
        f.run(1000);
        CHECK(f.host.remote() == nullptr);
        CHECK(f.host.remoteObjects() == 0);
        CHECK(f.host.session->others() == 0);
        CHECK(f.hostEnd == sim::FrameEnd::Going);

        // And comes again, into the flight as it is by now.
        f.guest.world = std::make_unique<World>(game().data);
        f.join();
        f.run(8000);
        REQUIRE(f.guest.session->stage() == Session::Stage::Flying);
        REQUIRE(f.host.remote() != nullptr);
        CHECK(apart(*f.host.remote(), f.guest.world->player) < 60 * kMetre);
    }
    {
        const auto flights = std::make_unique<TwoFlights>("MISSION/NC_A2A1.MIS");
        TwoFlights& f = *flights;
        REQUIRE(f.startHost());
        f.join();
        f.run(8000);
        REQUIRE(f.guest.session->stage() == Session::Stage::Flying);
        f.host.session->leave();
        f.hostEnd = sim::FrameEnd::Stopped;
        f.run(1000);
        CHECK(f.guestEnd == sim::FrameEnd::FlightEnded);
        CHECK(f.guest.world->flightEnd == sim::kFlightOtherQuit);
        CHECK(f.guest.session->end() == Session::End::HostLeft);
    }
}

TEST_CASE("net (game): a mission without a place for another player, and a host that is not there")
{
    if (noGame())
    {
        return;
    }
    const auto flights = std::make_unique<TwoFlights>("MISSION/AIR1.MIS");
    TwoFlights& f = *flights;
    REQUIRE(f.startHost());
    f.join();
    f.run(8000);
    CHECK(f.guest.session->stage() == Session::Stage::Ended);
    CHECK(f.guest.session->end() == Session::End::NoPlace);

    f.host.session->leave();
    f.hostEnd = sim::FrameEnd::Stopped;
    f.join();
    f.run(8000);
    CHECK(f.guest.session->stage() == Session::Stage::Joining);
}

namespace
{
// The track of a flight played, its frames at the flight's times: the same world after every step.
void checkPlayed(const Computer& flown, int32_t player)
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
    CHECK(same + 20 >= flown.states.of.size()); // the track ends at its last record
}
} // namespace

TEST_CASE("net (game): the flights of both players recorded, each played is the same after every step")
{
    if (noGame())
    {
        return;
    }
    // The computer's opponents fire at the host after 16 s and hit it after 22 s.
    const auto flights = std::make_unique<TwoFlights>("MISSION/NO_A2A6.MIS");
    TwoFlights& f = *flights;
    f.network.seed(5);
    f.network.delay = 30;
    f.network.delaySpread = 30;
    f.recorded = true;
    REQUIRE(f.startHost());
    const int32_t health = f.host.world->player.health;
    f.run(1000);
    f.join();
    f.run(30000);
    CHECK(f.host.world->player.health < health); // hit
    REQUIRE(f.guest.session->stage() == Session::Stage::Flying);
    f.guest.session->leave();
    f.guestEnd = sim::FrameEnd::FlightEnded;
    f.run(1000);
    CHECK(f.host.remote() == nullptr);
    checkPlayed(f.host, 0);
    checkPlayed(f.guest, 1);
}
