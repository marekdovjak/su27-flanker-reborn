#include "data/Png.h"

#include <array>

namespace reborn::data
{

namespace
{

constexpr std::array<uint32_t, 256> makeCrcTable()
{
    std::array<uint32_t, 256> table{};

    for (uint32_t n = 0; n < 256; ++n)
    {
        uint32_t c = n;

        for (int k = 0; k < 8; ++k)
        {
            c = (c & 1) != 0 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
        }

        table[n] = c;
    }

    return table;
}

constexpr std::array<uint32_t, 256> kCrcTable = makeCrcTable();

// Deflate's stored block holds at most this many bytes.
constexpr size_t kStoredBlock = 65535;
constexpr std::array<uint8_t, 8> kSignature = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};

class Out
{
public:
    explicit Out(std::span<uint8_t> out) : out_(out) {}

    void byte(uint32_t v)
    {
        out_[at_++] = static_cast<uint8_t>(v);
    }

    void big32(uint32_t v)
    {
        byte(v >> 24);
        byte(v >> 16);
        byte(v >> 8);
        byte(v);
    }

    void little16(uint32_t v)
    {
        byte(v);
        byte(v >> 8);
    }

    size_t at() const
    {
        return at_;
    }

    std::span<const uint8_t> from(size_t start) const
    {
        return std::span<const uint8_t>(out_.data() + start, at_ - start);
    }

private:
    std::span<uint8_t> out_;
    size_t at_ = 0;
};

// The stored stream's raw bytes: each row a filter byte (0, none) and its pixels.
uint64_t rawSize(uint32_t width, uint32_t height)
{
    return (uint64_t{width} * 3 + 1) * height;
}

uint64_t zlibSize(uint64_t raw)
{
    const uint64_t blocks = raw == 0 ? 1 : (raw + kStoredBlock - 1) / kStoredBlock;

    return 2 + blocks * 5 + raw + 4; // the head, each block's head, the bytes, Adler-32
}

} // namespace

uint32_t crc32(std::span<const uint8_t> bytes, uint32_t crc)
{
    uint32_t c = crc ^ 0xFFFFFFFFu;

    for (const uint8_t b : bytes)
    {
        c = kCrcTable[(c ^ b) & 0xFF] ^ (c >> 8);
    }

    return c ^ 0xFFFFFFFFu;
}

size_t pngSize(uint32_t width, uint32_t height)
{
    if (width == 0 || height == 0)
    {
        return 0;
    }

    // The signature; IHDR (13 bytes), IDAT (the stream), IEND (none): each 12 bytes besides its data.
    const uint64_t size = kSignature.size() + (12 + 13) + (12 + zlibSize(rawSize(width, height))) + 12;

    return size > 0x7FFFFFFFu ? 0 : static_cast<size_t>(size);
}

size_t writePng(std::span<const uint8_t> rgb, uint32_t width, uint32_t height, std::span<uint8_t> out)
{
    const size_t size = pngSize(width, height);
    const uint64_t pixels = uint64_t{width} * height * 3;

    if (size == 0 || out.size() < size || rgb.size() < pixels)
    {
        return 0;
    }

    Out o(out);

    for (const uint8_t b : kSignature)
    {
        o.byte(b);
    }

    // IHDR: the sizes, 8 bits, colour type 2 (RGB), deflate, filters of method 0, no interlace.
    o.big32(13);

    size_t chunk = o.at();

    o.byte('I');
    o.byte('H');
    o.byte('D');
    o.byte('R');
    o.big32(width);
    o.big32(height);
    o.byte(8);
    o.byte(2);
    o.byte(0);
    o.byte(0);
    o.byte(0);
    o.big32(crc32(o.from(chunk)));

    // IDAT: the zlib stream of stored blocks.
    const uint64_t raw = rawSize(width, height);

    o.big32(static_cast<uint32_t>(zlibSize(raw)));
    chunk = o.at();
    o.byte('I');
    o.byte('D');
    o.byte('A');
    o.byte('T');
    o.byte(0x78); // deflate, a 32 KB window
    o.byte(0x01); // no dictionary, the fastest level; (0x78 << 8 | 0x01) % 31 == 0

    uint32_t a = 1;
    uint32_t b = 0;
    const size_t rowBytes = size_t{width} * 3;
    uint64_t left = raw;
    size_t row = 0;
    size_t column = 0; // the place in the row's bytes, 0 the filter byte

    while (true)
    {
        const size_t block = left > kStoredBlock ? kStoredBlock : static_cast<size_t>(left);

        left -= block;
        o.byte(left == 0 ? 1 : 0); // BFINAL, BTYPE 00 (stored)
        o.little16(static_cast<uint32_t>(block));
        o.little16(static_cast<uint32_t>(~block & 0xFFFF));

        for (size_t i = 0; i < block; ++i)
        {
            const uint8_t v = column == 0 ? uint8_t{0} : rgb[row * rowBytes + column - 1];

            o.byte(v);
            a = (a + v) % 65521;
            b = (b + a) % 65521;

            if (++column > rowBytes)
            {
                column = 0;
                ++row;
            }
        }

        if (left == 0)
        {
            break;
        }
    }

    o.big32(b << 16 | a);
    o.big32(crc32(o.from(chunk)));

    o.big32(0);
    chunk = o.at();
    o.byte('I');
    o.byte('E');
    o.byte('N');
    o.byte('D');
    o.big32(crc32(o.from(chunk)));

    return o.at();
}

} // namespace reborn::data
