// The computer's network for the network game: a UDP socket of IPv4, the computer's own addresses, a name looked up
// (.claude/docs/platform.md "The network"). Knows nothing of what the datagrams hold.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace reborn::platform
{

struct NetAddress
{
    std::array<uint8_t, 4> ip{}; // all zeros: every address of this computer
    uint16_t port = 0;           // 0: any free one
};

class UdpSocket
{
public:
    UdpSocket() = default;
    ~UdpSocket();
    UdpSocket(const UdpSocket&) = delete;
    UdpSocket& operator=(const UdpSocket&) = delete;

    // The socket at the address, never waiting for a datagram; false with the reason in error().
    bool open(const NetAddress& at);
    void close();

    bool isOpen() const
    {
        return open_;
    }

    // Where it stands: the port the system gave when 0 was asked for.
    const NetAddress& address() const
    {
        return address_;
    }

    // One datagram; false when the system did not take it (it is lost then, as any on its way).
    bool send(const NetAddress& to, std::span<const uint8_t> bytes);
    // The next datagram that came: its size, 0 when none waits. A longer one than the room is cut.
    size_t receive(NetAddress& from, std::span<uint8_t> into);

    // The reason of the last open that failed, for a message.
    const char* error() const
    {
        return error_.data();
    }

private:
    void fail(const char* what);

    uintptr_t socket_ = 0;
    bool open_ = false;
    NetAddress address_;
    std::array<char, 96> error_{};
};

// This computer's IPv4 addresses into `into`, those another computer reaches it by first (of a network with a way out),
// 127.0.0.1 last: how many.
size_t ownAddresses(std::span<std::array<uint8_t, 4>> into);

// The address of a computer by its name or its number ("192.168.1.10"); waits for the answer. False for none.
bool lookUpAddress(const char* name, std::array<uint8_t, 4>& ip);

} // namespace reborn::platform
