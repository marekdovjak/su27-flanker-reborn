#include "net/NearAddresses.h"

namespace reborn::net
{

void NearAddresses::set(std::span<const Ip> own)
{
    count_ = 0;

    for (const bool loopback : {false, true})
    {
        for (const Ip& ip : own)
        {
            if ((ip[0] == 127) == loopback && count_ != kNetworks && !(loopback && count_ != 0) && !has(ip))
            {
                networks_[count_++] = {ip[0], ip[1], ip[2]};
            }
        }
    }
}

bool NearAddresses::has(const Ip& ip) const
{
    for (size_t i = 0; i < count_; ++i)
    {
        if (networks_[i] == std::array<uint8_t, 3>{ip[0], ip[1], ip[2]})
        {
            return true;
        }
    }

    return false;
}

} // namespace reborn::net
