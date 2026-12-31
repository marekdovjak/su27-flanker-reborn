// The games of the network found and kept in a list, over a network made here (.claude/docs/network.md "Finding a
// game").
#include "net/Bytes.h"
#include "net/GameSearch.h"
#include "net/Transport.h"
#include "unit/Test.h"
#include "unit/net/MadeNetwork.h"

#include <array>
#include <set>

using namespace reborn;
using namespace reborn::net;
using reborn::test::MadeNetwork;
using reborn::test::Owned;

namespace
{
using Ip = std::array<uint8_t, 4>;

// The one who looks, at the network's last computer: what is sent to an address where nobody is is only counted.
struct Seeker final : Datagrams
{
    MadeNetwork* network = nullptr;
    size_t at = MadeNetwork::kComputers - 1;
    std::multiset<Ip> asked;

    void send(const Address& to, std::span<const uint8_t> bytes) override
    {
        asked.insert(to.ip);
        CHECK(to.port == kPort);

        for (const MadeNetwork::Computer& computer : network->computers)
        {
            if (computer.address == to)
            {
                network->computers[at].send(to, bytes);
            }
        }
    }

    size_t receive(Address& from, std::span<uint8_t> into) override
    {
        return network->computers[at].receive(from, into);
    }

    bool isOwn(const Address& address) const override
    {
        return network->computers[at].isOwn(address);
    }
};

HostedGame gameOf(uint32_t id, std::string_view callsign, std::string_view title, bool against = false)
{
    HostedGame game;

    game.id = id;
    game.against = against;
    game.version.set("0.5.0");
    game.callsign.set(callsign);
    game.title.set(title);

    return game;
}

struct Home
{
    MadeNetwork network;
    Seeker seeker;
    GameSearch search;
    std::array<Transport, 3> players; // the computers 0 to 2
    size_t changes = 0;

    Home()
    {
        seeker.network = &network;
    }

    void look(std::span<const Ip> own, const Address& also = {})
    {
        search.begin(seeker, own, also, 77, network.now);
    }

    void run(uint32_t ms)
    {
        for (uint32_t passed = 0; passed < ms; passed += 20)
        {
            network.now += 20;

            for (Transport& player : players)
            {
                while (player.receive(network.now))
                {
                }

                player.repeat(network.now);
            }

            changes += search.look(network.now) ? 1u : 0u;
        }
    }
};
} // namespace

TEST_CASE("net: a hosted game is found, its players counted, and forgotten when it is over")
{
    Owned<Home> home;

    home->network.delay = 30;
    home->players[0].host(home->network.computers[0], home->network.now);
    home->players[0].tell(gameOf(5, "ALPHA", "Defend the Fleet", true));

    const std::array<Ip, 2> own{Ip{192, 168, 1, 27}, Ip{127, 0, 0, 1}};

    home->look(own);
    home->run(500);
    REQUIRE(home->search.games().size() == 1);

    const GameSearch::Found& found = home->search.games()[0];

    CHECK(found.at == home->network.computers[0].address);
    CHECK(found.game.callsign.view() == "ALPHA");
    CHECK(found.game.title.view() == "Defend the Fleet");
    CHECK(found.game.version.view() == "0.5.0");
    CHECK(found.game.against);
    CHECK(found.game.players == 1);
    CHECK(found.game.places == kPlayers);
    CHECK(home->changes == 1);

    // Who only looks is no player.
    CHECK_FALSE(home->players[0].active(1));

    home->players[1].join(home->network.computers[1], home->network.computers[0].address, home->network.now);
    home->run(GameSearch::kRoundEvery + 500);
    CHECK(home->search.games()[0].game.players == 2);

    const size_t changes = home->changes;

    CHECK(changes >= 2);

    home->run(15000); // answered again and again: it stays (a player silent for 20 s would be dropped)
    CHECK(home->search.games().size() == 1);
    CHECK(home->changes == changes); // the same answers change nothing

    home->players[0].leave();
    home->run(GameSearch::kForgotten + 500);
    CHECK(home->search.games().empty());
    CHECK(home->changes == changes + 1);
    CHECK(home->network.noRoom == 0);
}

TEST_CASE("net: two hosts are two games; one with another mission is told anew")
{
    Owned<Home> home;

    home->players[0].host(home->network.computers[0], home->network.now);
    home->players[0].tell(gameOf(5, "ALPHA", "One"));
    home->players[1].host(home->network.computers[1], home->network.now);
    home->players[1].tell(gameOf(6, "BRAVO", "Two"));

    const std::array<Ip, 1> own{Ip{192, 168, 1, 27}};

    home->look(own);
    home->run(500);
    REQUIRE(home->search.games().size() == 2);

    home->players[0].tell(gameOf(9, "ALPHA", "Three"));
    home->run(GameSearch::kRoundEvery + 500);
    REQUIRE(home->search.games().size() == 2);

    bool one = false;
    bool three = false;

    for (const GameSearch::Found& found : home->search.games())
    {
        one = one || found.game.title.view() == "One";
        three = three || found.game.title.view() == "Three";
    }

    CHECK_FALSE(one);
    CHECK(three);
}

TEST_CASE("net: a host at two addresses is one game")
{
    Owned<Home> home;
    const std::array<Ip, 1> own{Ip{192, 168, 1, 27}};

    home->look(own);

    Packet packet;

    writeAnswer(packet, 77, gameOf(5, "ALPHA", "One"));
    home->network.computers[3].send(home->network.computers[17].address, packet.whole());
    home->run(40);
    home->network.computers[4].send(home->network.computers[17].address, packet.whole());
    home->run(40);
    REQUIRE(home->search.games().size() == 1);
    CHECK(home->search.games()[0].at == home->network.computers[3].address);
}

TEST_CASE("net: nobody answers who does not host, and an answer nobody asked for is none")
{
    Owned<Home> home;

    // A host that tells nothing (its mission has no place for another player), and one who has joined it.
    home->players[0].host(home->network.computers[0], home->network.now);
    home->players[1].join(home->network.computers[1], home->network.computers[0].address, home->network.now);
    home->players[1].tell(gameOf(8, "BRAVO", "Not mine"));

    const std::array<Ip, 1> own{Ip{192, 168, 1, 27}};

    home->look(own);
    home->run(1000);
    CHECK(home->search.games().empty());

    const Address& to = home->network.computers[17].address;
    Packet packet;

    writeAnswer(packet, 78, gameOf(5, "ALPHA", "Another's question"));
    home->network.computers[3].send(to, packet.whole());
    writeAnswer(packet, 77, gameOf(0, "ALPHA", "No game"));
    home->network.computers[3].send(to, packet.whole());
    home->run(100);
    CHECK(home->search.games().empty());

    // Every length cut short, each byte of the data another: never past the end, no matter what it says.
    writeAnswer(packet, 77, gameOf(5, "ALPHA", "One"));

    const std::span<const uint8_t> whole = packet.data();

    for (size_t size = 0; size < whole.size(); ++size)
    {
        CHECK_FALSE(readAnswer(whole.first(size), 77).has_value());
    }

    for (size_t i = 0; i < whole.size(); ++i)
    {
        std::array<uint8_t, Packet::kDataRoom> bytes{};

        for (size_t b = 0; b < whole.size(); ++b)
        {
            bytes[b] = b == i ? uint8_t{0xFF} : whole[b];
        }

        const std::optional<HostedGame> read = readAnswer(std::span(bytes).first(whole.size()), 77);

        CHECK((!read || read->title.view().size() <= 120));
    }

    CHECK_FALSE(readQuestion({}).has_value());
}

TEST_CASE("net: the question goes once a round to every address of each network of this computer")
{
    Owned<Home> home;

    // Two addresses of one network, another network, and the computer itself.
    const std::array<Ip, 4> own{Ip{192, 168, 1, 27}, Ip{192, 168, 1, 28}, Ip{10, 0, 7, 3}, Ip{127, 0, 0, 1}};
    const Address last{{172, 16, 0, 9}, kPort};

    home->look(own, last);
    home->run(1000);
    CHECK(home->seeker.asked.size() == 1 + 2 * 254);
    CHECK(home->seeker.asked.count({172, 16, 0, 9}) == 1);
    CHECK(home->seeker.asked.count({192, 168, 1, 1}) == 1);
    CHECK(home->seeker.asked.count({192, 168, 1, 254}) == 1);
    CHECK(home->seeker.asked.count({10, 0, 7, 200}) == 1);
    CHECK(home->seeker.asked.count({192, 168, 1, 0}) == 0);
    CHECK(home->seeker.asked.count({192, 168, 1, 255}) == 0);
    CHECK(home->seeker.asked.count({127, 0, 0, 1}) == 0);
    home->run(GameSearch::kRoundEvery);
    CHECK(home->seeker.asked.size() == 2 * (1 + 2 * 254));

    // A computer without a network: only itself.
    home->seeker.asked.clear();
    home->look(std::span(own).last(1));
    home->run(1000);
    CHECK(home->seeker.asked.size() == 254);
    CHECK(home->seeker.asked.count({127, 0, 0, 2}) == 1);
}

TEST_CASE("net: a short text is cut at a letter's end and has no signs without a shape")
{
    ShortText<5> text;

    text.set("ab\ncd");
    CHECK(text.view() == "ab cd");
    text.set("abc\xC4\x8D"); // "abcč"
    CHECK(text.view() == "abc\xC4\x8D");
    text.set("abcd\xC4\x8D");
    CHECK(text.view() == "abcd");
    text.set("\xC4\x8D\xC4\x8D\xC4\x8D");
    CHECK(text.view() == "\xC4\x8D\xC4\x8D");
}
