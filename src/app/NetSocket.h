// The computer's UDP socket as the network game's code sees it (net/Datagrams.h), with this computer's addresses.
#pragma once

#include "app/CommandLine.h"
#include "net/Datagrams.h"
#include "platform/UdpSocket.h"

#include <array>
#include <cstdint>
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

// How long the menu's searches go by the addresses they have, ms: another Wi-Fi is found out so.
inline constexpr uint64_t kAddressesEvery = 15000;
// This device's addresses into `own`: the one of --net-address alone when it is given, which `at` then is too.
size_t addressesNow(const Options& options, platform::NetAddress& at, std::span<std::array<uint8_t, 4>> own);
// Whether they are others than those the socket has.
bool addressesMoved(const Options& options, const NetSocket& socket);

} // namespace reborn::app
