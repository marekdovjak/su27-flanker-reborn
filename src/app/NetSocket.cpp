#include "app/NetSocket.h"

#include <algorithm>

namespace reborn::app
{

void NetSocket::send(const net::Address& to, std::span<const uint8_t> bytes)
{
    socket.send({to.ip, to.port}, bytes);
}

size_t NetSocket::receive(net::Address& from, std::span<uint8_t> into)
{
    platform::NetAddress address;
    const size_t size = socket.receive(address, into);

    from = {address.ip, address.port};

    return size;
}

bool NetSocket::isOwn(const net::Address& address) const
{
    if (address.port != socket.address().port)
    {
        return false;
    }

    if (socket.address().ip != std::array<uint8_t, 4>{})
    {
        return address.ip == socket.address().ip;
    }

    for (size_t i = 0; i < ownCount; ++i)
    {
        if (address.ip == own[i])
        {
            return true;
        }
    }

    return false;
}

size_t addressesNow(const Options& options, platform::NetAddress& at, std::span<std::array<uint8_t, 4>> own)
{
    if (!options.netAddress.empty() && platform::lookUpAddress(options.netAddress.c_str(), at.ip))
    {
        own[0] = at.ip;
        return 1;
    }

    return platform::ownAddresses(own);
}

bool addressesMoved(const Options& options, const NetSocket& socket)
{
    platform::NetAddress at;
    std::array<std::array<uint8_t, 4>, 16> own{};
    const size_t count = addressesNow(options, at, own);

    return !std::ranges::equal(std::span(own).first(count), std::span(socket.own).first(socket.ownCount));
}

} // namespace reborn::app
