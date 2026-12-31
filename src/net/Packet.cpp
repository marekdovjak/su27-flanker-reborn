#include "net/Packet.h"

#include "data/Crc16.h"

#include <bit>

namespace reborn::net
{

void Packet::close(PacketKind kind, bool reliable, uint16_t number)
{
    PacketHead head;

    head.reliable = reliable ? uint8_t{1} : uint8_t{0};
    head.kind = kind;
    head.number = number;
    head.checksum = data::crc16(data());
    head.size = size;
    head.sizeCheck = static_cast<uint16_t>(~size);

    const auto headBytes = std::bit_cast<std::array<uint8_t, sizeof(PacketHead)>>(head);

    for (size_t i = 0; i < headBytes.size(); ++i)
    {
        bytes[i] = headBytes[i];
    }
}

std::optional<PacketHead> openPacket(std::span<const uint8_t> datagram)
{
    if (datagram.size() < sizeof(PacketHead) || datagram.size() > kPacketBytes)
    {
        return std::nullopt;
    }

    std::array<uint8_t, sizeof(PacketHead)> headBytes{};

    for (size_t i = 0; i < headBytes.size(); ++i)
    {
        headBytes[i] = datagram[i];
    }

    const auto head = std::bit_cast<PacketHead>(headBytes);
    const std::span<const uint8_t> data = datagram.subspan(sizeof(PacketHead));

    if (head.magic != PacketHead::kMagic || head.size != datagram.size() ||
        head.sizeCheck != static_cast<uint16_t>(~head.size) || (!data.empty() && data::crc16(data) != head.checksum))
    {
        return std::nullopt;
    }

    return head;
}

} // namespace reborn::net
