// The platform's UDP socket on this computer alone (.claude/docs/platform.md "The network"): two sockets at 127.0.0.1,
// the transport over them. No datagram leaves the computer.
#include "net/Transport.h"
#include "platform/UdpSocket.h"

#include <doctest/doctest.h>

#include <array>
#include <chrono>
#include <memory>
#include <thread>

using namespace reborn;

namespace
{
constexpr std::array<uint8_t, 4> kHere{127, 0, 0, 1};

struct SocketDatagrams final : net::Datagrams
{
    platform::UdpSocket socket;

    void send(const net::Address& to, std::span<const uint8_t> bytes) override
    {
        socket.send({to.ip, to.port}, bytes);
    }

    size_t receive(net::Address& from, std::span<uint8_t> into) override
    {
        platform::NetAddress address;
        const size_t size = socket.receive(address, into);

        from = {address.ip, address.port};

        return size;
    }

    bool isOwn(const net::Address& address) const override
    {
        return address.ip == socket.address().ip && address.port == socket.address().port;
    }
};

// Up to two seconds for a datagram on its way.
size_t receiveSoon(platform::UdpSocket& socket, platform::NetAddress& from, std::span<uint8_t> into)
{
    for (int i = 0; i < 400; ++i)
    {
        if (const size_t size = socket.receive(from, into))
        {
            return size;
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }

    return 0;
}
} // namespace

TEST_CASE("the socket: a datagram there and back, nothing waited for")
{
    platform::UdpSocket a;
    platform::UdpSocket b;

    REQUIRE_MESSAGE(a.open({kHere, 0}), a.error());
    REQUIRE_MESSAGE(b.open({kHere, 0}), b.error());
    CHECK(a.address().port != 0);
    CHECK(a.address().port != b.address().port);
    CHECK(a.address().ip == kHere);

    std::array<uint8_t, 512> room{};
    platform::NetAddress from;

    CHECK(b.receive(from, room) == 0);

    const std::array<uint8_t, 5> bytes{1, 2, 3, 4, 5};

    CHECK(a.send(b.address(), bytes));
    REQUIRE(receiveSoon(b, from, room) == bytes.size());
    CHECK(from.ip == a.address().ip);
    CHECK(from.port == a.address().port);
    CHECK(room[4] == 5);
    CHECK(b.send(from, bytes));
    CHECK(receiveSoon(a, from, room) == bytes.size());

    // A port taken: a reason, no socket.
    platform::UdpSocket c;

    CHECK_FALSE(c.open(a.address()));
    CHECK(c.error()[0] != '\0');
    CHECK_FALSE(c.isOpen());

    // The other one gone: what is sent to it is lost and disturbs nothing.
    const platform::NetAddress gone = b.address();

    b.close();
    a.send(gone, bytes);
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    CHECK(a.receive(from, room) == 0);
    REQUIRE(b.open({kHere, 0}));
    CHECK(b.send(a.address(), bytes));
    CHECK(receiveSoon(a, from, room) == bytes.size());
}

TEST_CASE("the socket: this computer's addresses and names")
{
    std::array<std::array<uint8_t, 4>, 16> own{};
    const size_t count = platform::ownAddresses(own);

    REQUIRE(count >= 1);
    CHECK(own[count - 1] == kHere);

    std::array<uint8_t, 4> ip{};

    CHECK(platform::lookUpAddress("127.0.0.1", ip));
    CHECK(ip == kHere);
    CHECK_FALSE(platform::lookUpAddress("", ip));
}

TEST_CASE("the socket: the transport over it")
{
    SocketDatagrams hostSocket;
    SocketDatagrams joinerSocket;

    REQUIRE(hostSocket.socket.open({kHere, 0}));
    REQUIRE(joinerSocket.socket.open({kHere, 0}));

    const auto host = std::make_unique<net::Transport>();
    const auto joiner = std::make_unique<net::Transport>();

    host->host(hostSocket, 0);
    joiner->join(joinerSocket, {hostSocket.socket.address().ip, hostSocket.socket.address().port}, 0);

    uint32_t came = 0;

    for (uint32_t now = 0; now < 2000 && came < 50; now += 5)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(2));

        while (host->receive(now))
        {
            ++came;
        }

        while (joiner->receive(now))
        {
        }

        if (joiner->state() == net::Transport::State::Open && joiner->waiting(0) == 0)
        {
            net::Packet packet;

            packet.size = net::kPacketBytes;
            joiner->send(packet, 0, true, now);
        }
    }

    CHECK(came >= 50);
    CHECK(joiner->ownPlayer() == 1);
}
