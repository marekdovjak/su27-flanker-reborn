// The network game with the game's own missions (the desktop, with REBORN_GAME_DIR; without it the cases say so and
// pass): two flights in one program over a network made here, each with its own world (.claude/docs/network.md
// "Tests").
#define _CRT_SECURE_NO_WARNINGS // std::fopen, as the other platforms have it
#include "net/PlayersNews.h"
#include "sim/GuidedBody.h"
#include "sim/Keys.h"
#include "unit/net/TwoFlights.h"

using namespace reborn;
using namespace reborn::net;
using namespace reborn::test::flights;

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

TEST_CASE("net (game): a guided object another player's aircraft lets go is told to the views that may follow it")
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

    // The guest's views: what F5 or F7 watching the host's aircraft would be told.
    struct Told final : sim::ViewKeys
    {
        void viewKey(World&, uint8_t) override {}
        void viewCommand(World&, uint8_t) override {}
        void weaponReleased(World&, const SimObject& from, SimObject& released) override
        {
            ++count;
            shooter = &from;
            weapon = &released;
        }

        int count = 0;
        const SimObject* shooter = nullptr;
        const SimObject* weapon = nullptr;
    } told;

    sim::ViewKeys* const before = guestWorld.viewKeys;

    guestWorld.viewKeys = &told;

    size_t slot = 0;
    const auto& types = hostWorld.game.weapons.types;

    while (slot < types.size() && (!types[slot].present || (types[slot].kind & 0xFFFFFF00u) != 0x400))
    {
        ++slot;
    }

    REQUIRE(slot < types.size());

    SimObject* const target = hostWorld.objects.find(guestWorld.player.id);

    REQUIRE(target != nullptr);

    sim::GuidedBody* const body = hostWorld.newGuidedBody();

    REQUIRE(body != nullptr);
    body->make(hostWorld, hostWorld.player, {0, 0, 0}, hostWorld.player.pose.axes.axis[0], *target,
               static_cast<uint8_t>(slot), nullptr);
    hostWorld.objects.add(*body);
    f.run(1000);
    CHECK(told.count == 1);
    CHECK(told.shooter == guestWorld.objects.find(hostWorld.player.id));
    REQUIRE(told.weapon != nullptr);
    CHECK(told.weapon->id == body->id);
    guestWorld.viewKeys = before;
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

TEST_CASE("net (game): the host is told that a player is waited for, who joined and who left")
{
    if (noGame())
    {
        return;
    }

    // Both players' aircraft have the callsign of the game's settings.
    struct Callsign
    {
        std::array<uint8_t, data::kCallsignSize> before = game().data.callsign;

        ~Callsign()
        {
            game().data.callsign = before;
        }
    } restored;

    game().data.callsign = {'B', 'r', 'a', 'v', 'o', ' ', '2'};

    const std::string name = "Bravo 2";

    // The same flights with nobody looking are the same after every step: the news only read.
    std::vector<std::pair<uint32_t, uint64_t>> alone;

    for (const bool looked : {false, true})
    {
        CAPTURE(looked);

        const auto flights = std::make_unique<TwoFlights>("MISSION/NC_A2A1.MIS");
        TwoFlights& f = *flights;
        PlayersNews news;
        PlayersNews guests;
        std::vector<std::string> told; // each once, as it came

        const auto run = [&](uint32_t ms)
        {
            for (uint32_t passed = 0; passed < ms; passed += TwoFlights::kFrame)
            {
                f.run(TwoFlights::kFrame);

                if (!looked)
                {
                    continue;
                }

                if (news.look(*f.host.session, *f.host.world, f.network.now))
                {
                    CHECK(news.isNews());
                    told.emplace_back(news.words());
                }

                CHECK_FALSE(guests.look(*f.guest.session, *f.guest.world, f.network.now));
                CHECK(guests.words().empty());
            }
        };

        const auto says = [&](std::string_view words) { return !looked || news.words() == words; };

        REQUIRE(f.startHost());
        run(1000);
        CHECK(says("Waiting for a player"));
        CHECK_FALSE(news.isNews());

        f.join();
        run(5000);
        REQUIRE(f.guest.session->stage() == Session::Stage::Flying);
        CHECK(says(name + " joined"));
        run(PlayersNews::kTold);
        CHECK(says(""));

        f.guest.session->leave();
        run(1000);
        CHECK(says(name + " left"));
        run(PlayersNews::kTold);
        CHECK(says("Waiting for a player"));

        // Comes again and leaves at once: each is still told, one after the other.
        f.guest.world = std::make_unique<World>(game().data);
        f.join();
        run(1500);
        REQUIRE(f.guest.session->stage() == Session::Stage::Flying);
        f.guest.session->leave();
        run(3000);
        CHECK(says(name + " left"));
        run(PlayersNews::kTold);
        CHECK(says("Waiting for a player"));
        CHECK(f.hostEnd == sim::FrameEnd::Going);

        if (looked)
        {
            CHECK(told == std::vector<std::string>{name + " joined", name + " left", name + " joined", name + " left"});
            CHECK(f.host.states.of == alone);
        }
        else
        {
            alone = f.host.states.of;
        }
    }

    // Without a callsign: told all the same, a little later.
    game().data.callsign = {' ', ' '};

    const auto flights = std::make_unique<TwoFlights>("MISSION/NC_A2A1.MIS");
    TwoFlights& f = *flights;
    PlayersNews news;

    REQUIRE(f.startHost());
    f.join();

    bool told = false;

    for (int i = 0; i < 400 && !told; ++i)
    {
        f.run(TwoFlights::kFrame);
        told = news.look(*f.host.session, *f.host.world, f.network.now);
        CHECK((told || news.words() == "Waiting for a player"));
    }

    CHECK(told);
    CHECK(news.words() == "A player joined");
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

TEST_CASE("net (game): both start from one runway, beside each other, also in the flight recorded")
{
    if (noGame())
    {
        return;
    }

    // Both groups take off from the same airfield at the mission's start: at one place they would hit each other.
    const auto flights = std::make_unique<TwoFlights>("MISSION/NC_A2A4.MIS");
    TwoFlights& f = *flights;

    f.recorded = true;
    REQUIRE(f.startHost());

    const SimObject& hostPlayer = f.host.world->player;
    const SimObject& guestPlayer = f.guest.world->player;
    const int32_t hostHealth = hostPlayer.health;

    f.run(1000);
    f.join();
    f.run(10000);
    REQUIRE(f.guest.session->stage() == Session::Stage::Flying);
    CHECK(f.hostEnd == sim::FrameEnd::Going);
    CHECK(f.guestEnd == sim::FrameEnd::Going);
    CHECK(hostPlayer.health == hostHealth);
    CHECK(guestPlayer.health == hostHealth);

    const int32_t between = core::fixed::approxLength3(guestPlayer.pose.position.x - hostPlayer.pose.position.x, 0,
                                                       guestPlayer.pose.position.z - hostPlayer.pose.position.z);

    CHECK(between > sim::Airfields::kBeside * 7 / 8);
    CHECK(between < sim::Airfields::kBeside * 9 / 8);
    CHECK(std::abs(guestPlayer.pose.position.y - hostPlayer.pose.position.y) <= 1);
    checkPlayed(f.host, 0);
    checkPlayed(f.guest, 1);
}

TEST_CASE("sim: the players of a network game beside each other on a runway")
{
    if (noGame())
    {
        return;
    }

    const core::fixed::TrigTables trig = game().data.trigTables();

    for (const int16_t heading : {int16_t{0}, int16_t{0x1234}, int16_t{-0x2A00}})
    {
        CAPTURE(heading);

        core::fixed::Vector3i host{1000, 160, -2000};

        sim::Airfields::moveBeside(host, heading, 0, trig);
        CHECK(host.x == 1000);
        CHECK(host.z == -2000);

        core::fixed::Vector3i right = host;
        core::fixed::Vector3i left = host;
        core::fixed::Vector3i third = host;

        sim::Airfields::moveBeside(right, heading, 1, trig);
        sim::Airfields::moveBeside(left, heading, 2, trig);
        sim::Airfields::moveBeside(third, heading, 3, trig);
        CHECK(std::abs(right.x + left.x - 2 * host.x) <= 1);
        CHECK(std::abs(right.z + left.z - 2 * host.z) <= 1);
        CHECK(std::abs(third.x - host.x - 2 * (right.x - host.x)) <= 1);
        CHECK(std::abs(third.z - host.z - 2 * (right.z - host.z)) <= 1);
        CHECK(right.y == host.y);
    }
}
