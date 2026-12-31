// A few words in UTF-8 in a packet of this program's own (.claude/docs/network.md "Finding a game").
#pragma once

#include "core/Types.h"

#include <array>
#include <cstddef>
#include <string_view>

namespace reborn::net
{

// A few words in UTF-8, kept in place; what does not fit is cut at a letter's end.
template <size_t N>
class ShortText
{
public:
    static_assert(N <= 0xFF);

    void set(std::string_view text)
    {
        size_t length = text.size() < N ? text.size() : N;

        while (length < text.size() && length > 0 && (static_cast<uint8_t>(text[length]) & 0xC0) == 0x80)
        {
            --length;
        }

        for (size_t i = 0; i < length; ++i)
        {
            // Never a line's end or another sign without a shape: it comes from another computer.
            bytes_[i] = static_cast<uint8_t>(text[i]) < 0x20 || text[i] == 0x7F ? ' ' : text[i];
        }

        length_ = static_cast<uint8_t>(length);
    }

    std::string_view view() const
    {
        return {bytes_.data(), length_};
    }

    friend bool operator==(const ShortText& a, const ShortText& b)
    {
        return a.view() == b.view();
    }

private:
    std::array<char, N> bytes_{};
    uint8_t length_ = 0;
};

} // namespace reborn::net
