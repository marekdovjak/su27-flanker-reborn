// SHA-256 (FIPS 180-4): the check of the game's files (.claude/docs/data.md "The game folder").
#pragma once

#include "core/Types.h"

#include <array>
#include <optional>
#include <span>
#include <string_view>

namespace reborn::data
{

using Sha256Digest = std::array<uint8_t, 32>;

// The hash of a stream of bytes given in parts of any size.
class Sha256
{
public:
    Sha256();

    void update(std::span<const uint8_t> bytes);

    // The digest of everything given; the object starts again afterwards.
    Sha256Digest finish();

    static Sha256Digest of(std::span<const uint8_t> bytes);

private:
    void compress(const uint8_t* block);
    void reset();

    std::array<uint32_t, 8> state_;
    std::array<uint8_t, 64> block_;
    size_t blockUsed_;
    uint64_t length_; // bytes given so far
};

// A digest from its 64 hexadecimal digits (either case); nothing when the text is not one.
constexpr std::optional<Sha256Digest> sha256FromHex(std::string_view hex)
{
    if (hex.size() != 64)
    {
        return std::nullopt;
    }

    auto digit = [](char c) -> int
    {
        if (c >= '0' && c <= '9')
        {
            return c - '0';
        }

        if (c >= 'a' && c <= 'f')
        {
            return c - 'a' + 10;
        }

        if (c >= 'A' && c <= 'F')
        {
            return c - 'A' + 10;
        }

        return -1;
    };

    Sha256Digest digest{};

    for (size_t i = 0; i < digest.size(); ++i)
    {
        const int high = digit(hex[2 * i]);
        const int low = digit(hex[2 * i + 1]);

        if (high < 0 || low < 0)
        {
            return std::nullopt;
        }

        digest[i] = static_cast<uint8_t>(high * 16 + low);
    }

    return digest;
}

// The 64 lowercase hexadecimal digits of a digest, written into text (65 bytes with the terminating zero).
void sha256ToHex(const Sha256Digest& digest, std::span<char, 65> text);

} // namespace reborn::data
