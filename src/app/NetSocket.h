// The computer's UDP socket as the network game's code sees it (net/Datagrams.h), with this computer's addresses.
#pragma once

#include "net/Datagrams.h"
#include "platform/UdpSocket.h"

#include <array>
#include <span>

namespace reborn::app
{

struct NetSocket final : net::Datagrams
{
    platform::UdpSocket socket;
    std::array<std::array<uint8_t, 4>, 16> own{}; // this computer's addresses, when it stands at all of them
    size_t ownCount = 0;

    void send(const net::Address& to, std::span<const uint8_t> bytes) override;
    size_t receive(net::Address& from, std::span<uint8_t> into) override;
    bool isOwn(const net::Address& address) const override;
};

} // namespace reborn::app
