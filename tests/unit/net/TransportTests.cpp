// The packets of the network game and their delivery, over a network made here (.claude/docs/network.md "Packets").
#include "data/Crc16.h"
#include "net/Bytes.h"
#include "net/Packet.h"
#include "net/Transport.h"
#include "unit/Test.h"
#include "unit/net/MadeNetwork.h"

#include <array>

using namespace reborn;
using namespace reborn::net;
using reborn::test::MadeNetwork;
using reborn::test::Owned;

namespace
{
struct Game
{
    MadeNetwork network;
    std::array<Transport, 4> players;

    // Every player's packets taken, `ms` on in steps of 20.
    template <typename Take>
    void run(uint32_t ms, Take take)
    {
        for (uint32_t passed = 0; passed < ms; passed += 20)
        {
            network.now += 20;

            for (size_t i = 0; i < players.size(); ++i)
            {
                while (const auto received = players[i].receive(network.now))
                {
                    take(i, *received);
                }

                players[i].repeat(network.now);
            }
        }
    }

    void run(uint32_t ms)
    {
        run(ms, [](size_t, const Transport::Received&) {});
    }

    void start(size_t count)
    {
        players[0].host(network.computers[0], network.now);

        for (size_t i = 1; i < count; ++i)
        {
            players[i].join(network.computers[i], network.computers[0].address, network.now);
        }
    }
};

Packet numbered(uint32_t value)
{
    Packet packet;
    ByteWriter out(packet.dataRoom());

    out.put<uint32_t>(value);
    packet.size = static_cast<uint16_t>(sizeof(PacketHead) + out.size());

    return packet;
}

uint32_t valueOf(const Packet& packet)
{
    ByteReader in(packet.data());

    return in.get<uint32_t>();
}
} // namespace

TEST_CASE("net: numbers into bytes and back, never past the end")
{
    std::array<uint8_t, 7> room{};
    ByteWriter out(room);

    out.put<uint32_t>(0x12345678u);
    out.put<int16_t>(int16_t{-2});
    CHECK(room[0] == 0x78);
    CHECK(room[3] == 0x12);
    CHECK(room[4] == 0xFE);
    out.put<uint16_t>(uint16_t{7}); // one byte left
    CHECK(out.failed());
    CHECK(out.size() == 6);
    CHECK(room[6] == 0);

    ByteReader in(std::span<const uint8_t>(room).first(6));

    CHECK(in.get<uint32_t>() == 0x12345678u);
    CHECK(in.get<int16_t>() == -2);
    CHECK_FALSE(in.failed());
    CHECK(in.get<uint8_t>() == 0);
    CHECK(in.failed());
}

TEST_CASE("net: a packet's head, byte by byte")
{
    Packet packet = numbered(0x04030201);

    packet.close(PacketKind::Data, true, 0x2A5);

    const std::span<const uint8_t> bytes = packet.whole();

    REQUIRE(bytes.size() == 16);
    CHECK(bytes[0] == 0xAB);
    CHECK(bytes[1] == 1);
    CHECK(bytes[2] == 0);
    CHECK(bytes[3] == 0xA5);
    CHECK(bytes[4] == 0x02);
    CHECK(bytes[5] == 0);
    CHECK((bytes[6] | bytes[7] << 8) == data::crc16(packet.data()));
    CHECK(bytes[8] == 16);
    CHECK(bytes[9] == 0);
    CHECK(bytes[10] == 0xEF);
    CHECK(bytes[11] == 0xFF);
    CHECK(bytes[12] == 1);

    // An acknowledgement: 12 bytes, no sum.
    Packet ack;

    ack.close(PacketKind::Ack, false, 3);

    const std::array<uint8_t, 12> expected{0xAB, 0, 1, 3, 0, 0, 0, 0, 12, 0, 0xF3, 0xFF};

    REQUIRE(ack.whole().size() == expected.size());

    for (size_t i = 0; i < expected.size(); ++i)
    {
        CHECK(ack.whole()[i] == expected[i]);
    }
}

TEST_CASE("net: a damaged packet is no packet")
{
    Packet packet = numbered(77);

    packet.close(PacketKind::Data, false, 0);
    CHECK(openPacket(packet.whole()).has_value());

    for (size_t i = 0; i < packet.size; ++i)
    {
        if (i >= 1 && i <= 5)
        {
            continue; // reliable, the kind, the number, the count: the sum does not hold them
        }

        Packet damaged = packet;

        damaged.bytes[i] ^= 0x10;
        CHECK_FALSE(openPacket(damaged.whole()).has_value());
    }

    CHECK_FALSE(openPacket(packet.whole().first(15)).has_value());
    CHECK_FALSE(openPacket(packet.whole().first(11)).has_value());
    CHECK_FALSE(openPacket({}).has_value());
}

TEST_CASE("net: a join and the table's bytes")
{
    Owned<Game> game;
    MadeNetwork& network = game->network;

    game->players[1].join(network.computers[1], network.computers[0].address, 0);

    Address from;
    std::array<uint8_t, kPacketBytes> bytes{};

    REQUIRE(network.computers[0].receive(from, bytes) == 0x1C);
    CHECK(from == network.computers[1].address);

    const auto head = openPacket(std::span<const uint8_t>(bytes).first(0x1C));

    REQUIRE(head.has_value());
    CHECK(head->kind == PacketKind::Join);
    CHECK(head->reliable == 0);

    const std::array<uint8_t, 16> address{2, 0, 0x28, 0x55, 192, 168, 1, 10};

    for (size_t i = 0; i < address.size(); ++i)
    {
        CHECK(bytes[sizeof(PacketHead) + i] == address[i]);
    }

    // The host's answer.
    network.computers[1].send(network.computers[0].address, std::span<const uint8_t>(bytes).first(0x1C));
    game->players[0].host(network.computers[0], 0);
    CHECK_FALSE(game->players[0].receive(0).has_value());
    CHECK(game->players[0].active(1));
    REQUIRE(network.computers[1].receive(from, bytes) == 0x14C);
    CHECK(bytes[1] == 1);
    CHECK(bytes[2] == 3);

    ByteReader in(std::span<const uint8_t>(bytes).first(0x14C).subspan(12));

    for (uint8_t player = 0; player < kPlayers; ++player)
    {
        CHECK(in.get<uint32_t>() == (player < 2 ? 1u : 0u));

        const std::span<const uint8_t> entry = in.take(16);

        CHECK(entry[0] == 2);

        if (player < 2)
        {
            CHECK(entry[2] == 0x28);
            CHECK(entry[3] == 0x55);
            CHECK(entry[7] == 10 + player);
        }
    }

    CHECK(in.left() == 0);
}

TEST_CASE("net: players join, learn of each other and get their numbers")
{
    Owned<Game> game;

    game->network.delay = 30;
    game->start(4);
    CHECK(game->players[0].state() == Transport::State::Open);
    CHECK(game->players[1].state() == Transport::State::Joining);
    game->run(400);

    uint32_t numbers = 0;

    for (size_t i = 0; i < 4; ++i)
    {
        CHECK(game->players[i].state() == Transport::State::Open);
        numbers |= 1u << game->players[i].ownPlayer();

        for (uint8_t player = 0; player < kPlayers; ++player)
        {
            CHECK(game->players[i].active(player) == (player < 4));
        }

        CHECK(game->players[i].waiting(0) == 0);
    }

    CHECK(numbers == 0xF);
    CHECK(game->network.noRoom == 0);
}

TEST_CASE("net: sixteen players, no place for one more")
{
    Owned<MadeNetwork> network;
    Owned<std::array<Transport, 17>> players;

    (*players)[0].host(network->computers[0], 0);

    for (size_t i = 1; i < players->size(); ++i)
    {
        (*players)[i].join(network->computers[i], network->computers[0].address, 0);
    }

    for (int i = 0; i < 20; ++i)
    {
        network->now += 20;

        for (Transport& player : *players)
        {
            while (player.receive(network->now))
            {
            }

            player.repeat(network->now);
        }
    }

    size_t open = 0;

    for (const Transport& player : *players)
    {
        open += player.state() == Transport::State::Open ? 1u : 0u;
    }

    CHECK(open == 16);
    CHECK((*players)[16].state() == Transport::State::Joining);
    CHECK(network->noRoom == 0);
}

TEST_CASE("net: reliable packets all come once over a bad network")
{
    for (uint32_t seed = 1; seed <= 5; ++seed)
    {
        Owned<Game> game;
        MadeNetwork& network = game->network;

        network.seed(seed);
        network.delay = 40;
        network.delaySpread = 120;
        network.lostOf256 = 50; // a fifth
        network.doubledOf256 = 25;
        game->start(2);
        game->run(20000);
        REQUIRE(game->players[1].state() == Transport::State::Open);

        constexpr uint32_t kCount = 1500; // the numbers come round
        Owned<std::array<uint8_t, kCount>> host;
        Owned<std::array<uint8_t, kCount>> joined;

        const auto take = [&](size_t to, const Transport::Received& received)
        {
            const uint32_t value = valueOf(received.packet);

            if (value < kCount)
            {
                ++(to == 0 ? *host : *joined)[value];
            }
        };

        for (uint32_t i = 0; i < kCount; ++i)
        {
            Packet a = numbered(i);

            game->players[0].send(a, kEveryone, true, network.now);

            Packet b = numbered(i);

            game->players[1].send(b, 0, true, network.now);
            game->run(40, take);
        }

        game->run(15000, take);

        uint32_t wrong = 0;

        for (uint32_t i = 0; i < kCount; ++i)
        {
            wrong += (*host)[i] != 1 ? 1u : 0u;
            wrong += (*joined)[i] != 1 ? 1u : 0u;
        }

        CHECK(wrong == 0);
        CHECK(game->players[0].waiting(1) == 0);
        CHECK(game->players[1].waiting(0) == 0);
        CHECK(network.lost > 0);
        CHECK(network.noRoom == 0);
    }
}

TEST_CASE("net: a packet sent once is not repeated")
{
    Owned<Game> game;

    game->start(3);
    game->run(100);

    size_t came = 0;
    const auto count = [&](size_t, const Transport::Received&) { ++came; };
    Packet packet = numbered(5);

    game->players[2].send(packet, kEveryone, false, game->network.now);
    game->run(3000, count);
    CHECK(came == 2);
    CHECK(game->players[2].waiting(0) == 0);
}

TEST_CASE("net: a silent player is dropped, the others go on")
{
    Owned<Game> game;
    MadeNetwork& network = game->network;

    game->start(3);

    const auto talk = [&](uint32_t ms)
    {
        for (uint32_t passed = 0; passed < ms; passed += 200)
        {
            for (Transport& player : game->players)
            {
                Packet packet = numbered(1);

                player.send(packet, kEveryone, false, network.now);
            }

            game->run(200);
        }
    };

    talk(1000);

    const uint8_t gone = game->players[2].ownPlayer();

    network.computers[2].connected = false;
    talk(19000);
    CHECK(game->players[0].active(gone));
    talk(2500);
    CHECK_FALSE(game->players[0].active(gone));
    CHECK_FALSE(game->players[1].active(gone));
    CHECK(game->players[0].takeGone() == 1u << gone);
    CHECK(game->players[0].takeGone() == 0);
    CHECK(game->players[1].takeGone() == 1u << gone);
    CHECK(game->players[1].state() == Transport::State::Open);
    CHECK(game->players[2].state() == Transport::State::Lost);
}

TEST_CASE("net: a player leaves, the host leaves")
{
    Owned<Game> game;

    game->start(3);
    game->run(200);

    const uint8_t gone = game->players[1].ownPlayer();

    game->players[1].leave();
    CHECK(game->players[1].state() == Transport::State::Closed);
    game->run(200);
    CHECK_FALSE(game->players[0].active(gone));
    CHECK_FALSE(game->players[2].active(gone));
    CHECK(game->players[2].state() == Transport::State::Open);
    game->players[0].leave();
    game->run(200);
    CHECK(game->players[2].state() == Transport::State::Lost);
}

TEST_CASE("net: a player that starts again takes its place anew")
{
    Owned<Game> game;
    MadeNetwork& network = game->network;

    game->start(2);
    game->run(200);

    Packet packet = numbered(9);

    game->players[1].send(packet, 0, true, network.now);

    size_t came = 0;
    const auto count = [&](size_t, const Transport::Received&) { ++came; };

    game->run(3000, count);
    CHECK(came == 1);
    game->players[1].join(network.computers[1], network.computers[0].address, network.now);
    game->run(3000, count);
    CHECK(game->players[0].takeGone() == 2);
    REQUIRE(game->players[1].state() == Transport::State::Open);

    // Its numbers begin again and are new to the host.
    packet = numbered(10);
    game->players[1].send(packet, 0, true, network.now);
    game->run(100, count);
    CHECK(came == 2);
}

TEST_CASE("net: a stranger's packets are not heard")
{
    Owned<Game> game;
    MadeNetwork& network = game->network;

    game->start(2);
    game->run(200);

    size_t came = 0;
    const auto count = [&](size_t, const Transport::Received&) { ++came; };
    Packet packet = numbered(1);

    packet.close(PacketKind::Data, true, 5);
    network.computers[7].send(network.computers[0].address, packet.whole());

    ByteWriter out(packet.dataRoom());

    out.put<uint32_t>(1u);
    packet.close(PacketKind::Left, false, 0);
    network.computers[7].send(network.computers[0].address, packet.whole());
    game->run(200, count);
    CHECK(came == 0);
    CHECK(game->players[0].active(1));

    // Bytes of no meaning at all, from a player too.
    for (uint32_t i = 0; i < 2000; ++i)
    {
        std::array<uint8_t, 64> noise{};

        for (uint8_t& byte : noise)
        {
            byte = static_cast<uint8_t>(network.random());
        }

        network.computers[1 + (i & 1) * 6].send(network.computers[0].address,
                                                std::span<const uint8_t>(noise).first(1 + network.random() % 63));

        if (i % 100 == 0)
        {
            game->run(20, count);
        }
    }

    game->run(100, count);
    CHECK(came == 0);
    CHECK(game->players[0].active(1));
}
