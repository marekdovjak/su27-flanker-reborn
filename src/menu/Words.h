// Short texts of the menu put together without the heap.
#pragma once

#include "core/Types.h"

#include <array>
#include <cstddef>
#include <string_view>

namespace reborn::menu
{

// A text of at most `Size` bytes; what does not fit is left out whole.
template <size_t Size>
class Words
{
public:
    Words& add(std::string_view text)
    {
        if (text.size() <= Size - size_)
        {
            for (const char c : text)
            {
                bytes_[size_++] = c;
            }
        }

        return *this;
    }

    // A number of at least `digits` digits (zeros before it).
    Words& number(uint32_t value, int digits = 1)
    {
        std::array<char, 10> reversed{};
        int count = 0;

        do
        {
            reversed[static_cast<size_t>(count++)] = static_cast<char>('0' + value % 10);
            value /= 10;
        } while (value != 0);

        for (; digits > count; --digits)
        {
            add("0");
        }

        while (count > 0)
        {
            add({&reversed[static_cast<size_t>(--count)], 1});
        }

        return *this;
    }

    std::string_view text() const
    {
        return {bytes_.data(), size_};
    }

    bool empty() const
    {
        return size_ == 0;
    }

    void clear()
    {
        size_ = 0;
    }

private:
    std::array<char, Size> bytes_{};
    size_t size_ = 0;
};

// "06:40"
Words<8> timeOfDay(uint32_t minute);
// "24 min 10 s", "1 h 02 min"
Words<24> duration(uint32_t seconds);

} // namespace reborn::menu
