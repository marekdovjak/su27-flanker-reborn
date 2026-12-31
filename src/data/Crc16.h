// The original's CRC-16: the polynomial 0x1021 from 0, a byte at a time through a table of 256 entries. It checks
// the files of the libraries, and its table, as 512 bytes, is the key that hides them (.claude/docs/lbb.md).
#pragma once

#include "core/Types.h"

#include <array>
#include <span>

namespace reborn::data
{

// The table: entry n is the CRC of the byte n (the high byte first, the polynomial 0x1021). The same table as the
// original's (the local test compares it with the one in FSIM.LBB).
constexpr std::array<uint16_t, 256> makeCrc16Table()
{
    std::array<uint16_t, 256> table{};

    for (uint32_t n = 0; n < 256; ++n)
    {
        uint32_t crc = n << 8;

        for (int bit = 0; bit < 8; ++bit)
        {
            crc = (crc & 0x8000) != 0 ? (crc << 1) ^ 0x1021 : crc << 1;
        }

        table[n] = static_cast<uint16_t>(crc);
    }

    return table;
}

inline constexpr std::array<uint16_t, 256> kCrc16Table = makeCrc16Table();

// One byte into the CRC.
constexpr uint16_t crc16Byte(uint16_t crc, uint8_t byte)
{
    return static_cast<uint16_t>(kCrc16Table[((crc >> 8) ^ byte) & 0xFF] ^ (crc << 8));
}

// The CRC of the bytes, going on from crc (0 for a CRC of its own).
constexpr uint16_t crc16(std::span<const uint8_t> bytes, uint16_t crc = 0)
{
    for (const uint8_t byte : bytes)
    {
        crc = crc16Byte(crc, byte);
    }

    return crc;
}

// The table as the original keeps it in memory: 512 bytes, each entry little-endian.
constexpr uint8_t crc16TableByte(size_t index)
{
    const uint16_t entry = kCrc16Table[(index >> 1) & 0xFF];

    return static_cast<uint8_t>((index & 1) == 0 ? entry : entry >> 8);
}

} // namespace reborn::data
