// A packet of the network game: its head and its bytes (.claude/docs/network.md "Packets").
#pragma once

#include "core/Types.h"
#include "net/Bytes.h"

#include <array>
#include <cstddef>
#include <optional>
#include <span>

namespace reborn::net
{

inline constexpr size_t kPacketBytes = 0x200; // the longest packet
inline constexpr uint8_t kPlayers = 16;       // the player 0 is the host
inline constexpr uint8_t kEveryone = 0xFF;    // a receiver: all the other players

enum class PacketKind : uint8_t
{
    Data = 0,  // the session's
    Ack = 1,   // a reliable packet came
    Join = 2,  // a player asks the host in
    Table = 3, // the host's table of the players
    Left = 4,  // a player is gone
    // This program's own (GameSearch.h), which the original does not take from a computer it does not know.
    WhoHosts = 5, // is a game hosted there?
    Hosted = 6,   // the host's answer
    Share = 7,    // missions and recordings shared (SharingPackets.h), on a port of their own
};

#pragma pack(push, 1)
struct REBORN_PACKED PacketHead
{
    static constexpr uint8_t kMagic = 0xAB;

    uint8_t magic = kMagic;
    uint8_t reliable = 0;
    PacketKind kind = PacketKind::Data;
    uint16_t number = 0;    // a reliable packet's, 1..0x3FF
    uint8_t receivers = 0;  // the original's own count, read by nothing
    uint16_t checksum = 0;  // the CRC-16 of the bytes after the head, 0 without any
    uint16_t size = 0;      // of the whole packet
    uint16_t sizeCheck = 0; // its complement
};
#pragma pack(pop)
static_assert(sizeof(PacketHead) == 12);
static_assert(offsetof(PacketHead, number) == 3 && offsetof(PacketHead, checksum) == 6);
static_assert(offsetof(PacketHead, size) == 8 && offsetof(PacketHead, sizeCheck) == 10);

// A packet's bytes, the head's room first.
struct Packet
{
    static constexpr size_t kDataRoom = kPacketBytes - sizeof(PacketHead);

    std::array<uint8_t, kPacketBytes> bytes{};
    uint16_t size = sizeof(PacketHead);

    std::span<uint8_t> dataRoom()
    {
        return std::span(bytes).subspan(sizeof(PacketHead));
    }

    std::span<const uint8_t> data() const
    {
        return std::span(bytes).first(size).subspan(sizeof(PacketHead));
    }

    std::span<const uint8_t> whole() const
    {
        return std::span(bytes).first(size);
    }

    // The head written for the packet's size and data as they are.
    void close(PacketKind kind, bool reliable, uint16_t number);
};

// The head of a datagram that is a whole packet (its magic, its size, its sum); nothing for any other.
std::optional<PacketHead> openPacket(std::span<const uint8_t> datagram);

} // namespace reborn::net
