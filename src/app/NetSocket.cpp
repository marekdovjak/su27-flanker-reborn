#include "app/NetSocket.h"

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

} // namespace reborn::app
