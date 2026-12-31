// What the transport needs of the computer's network: datagrams sent and taken (.claude/docs/network.md "The parts").
// The program gives the platform's UDP socket, a test a network of its own.
#pragma once

#include "core/Types.h"

#include <array>
#include <span>

namespace reborn::net
{

// The port of every computer of the original (0x2855).
inline constexpr uint16_t kPort = 10325;

// An IPv4 address with its port; all zeros: none.
struct Address
{
    std::array<uint8_t, 4> ip{};
    uint16_t port = 0;

    bool any() const
    {
        return ip == std::array<uint8_t, 4>{};
    }

    friend bool operator==(const Address&, const Address&) = default;
};

class Datagrams
{
public:
    // Sends one datagram; one that cannot be sent is lost, as any on its way.
    virtual void send(const Address& to, std::span<const uint8_t> bytes) = 0;
    // The next datagram that came, its bytes into `into`: how many (one longer than the room: cut), 0 when none waits.
    // Never waits itself.
    virtual size_t receive(Address& from, std::span<uint8_t> into) = 0;
    // Whether a datagram to this address comes here: an address of this computer with the port taken here (only the
    // one address when the socket was bound to one).
    virtual bool isOwn(const Address& address) const = 0;

protected:
    ~Datagrams() = default;
};

} // namespace reborn::net
