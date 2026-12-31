// The computers near this one: every address that shares the first three numbers with one of its own
// (.claude/docs/network.md "Finding a game"). No broadcast: an iPhone and an iPad may not send one. Asked one after
// another by who looks for games or for devices to share with.
#pragma once

#include "core/Types.h"

#include <array>
#include <cstddef>
#include <span>

namespace reborn::net
{

class NearAddresses
{
public:
    using Ip = std::array<uint8_t, 4>;
    static constexpr size_t kNetworks = 4;         // of this computer, the first ones given
    static constexpr size_t kHostsOfNetwork = 254; // 1 to 254: 0 and 255 are no computer's

    // This computer's own addresses; 127.x.x.x counts only when there is no other.
    void set(std::span<const Ip> own);

    size_t size() const
    {
        return count_ * kHostsOfNetwork;
    }

    Ip at(size_t index) const
    {
        const std::array<uint8_t, 3>& network = networks_[index / kHostsOfNetwork];

        return {network[0], network[1], network[2], static_cast<uint8_t>(index % kHostsOfNetwork + 1)};
    }

    // Whether it is on one of these networks.
    bool has(const Ip& ip) const;

private:
    std::array<std::array<uint8_t, 3>, kNetworks> networks_{};
    size_t count_ = 0;
};

} // namespace reborn::net
