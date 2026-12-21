// A picture written as a PNG file (this program's report pictures, app.md "The report key"): 8-bit RGB, no
// interlace, its rows unfiltered in deflate's stored blocks (no compression: a small writer of its own, no library).
// Portable.
#pragma once

#include "core/Types.h"

#include <cstddef>
#include <cstdint>
#include <span>

namespace reborn::data
{

// The PNG's bytes for a picture of that size; 0 when a side is 0 or the file would pass 2 GB.
size_t pngSize(uint32_t width, uint32_t height);

// The picture (its rows from the top, 3 bytes a pixel: red, green, blue) as a PNG into `out`: its length, 0 when the
// sizes do not fit (rgb shorter than the picture, out shorter than pngSize).
size_t writePng(std::span<const uint8_t> rgb, uint32_t width, uint32_t height, std::span<uint8_t> out);

// CRC-32 (PNG's and zlib's: the reflected polynomial 0xEDB88320) of the bytes, going on from `crc` (0 to start).
uint32_t crc32(std::span<const uint8_t> bytes, uint32_t crc = 0);

} // namespace reborn::data
