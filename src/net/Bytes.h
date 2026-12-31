// Numbers put into and taken out of a packet's bytes, little-endian, never past the end (.claude/docs/network.md).
#pragma once

#include "core/Types.h"

#include <array>
#include <bit>
#include <span>
#include <type_traits>

namespace reborn::net
{

// Writes values one after another into a room; what does not fit is not written and `failed` says so.
class ByteWriter
{
public:
    explicit ByteWriter(std::span<uint8_t> room) : room_(room) {}

    template <typename T>
    void put(std::type_identity_t<T> value)
    {
        static_assert(std::is_integral_v<T>);

        bytes(std::bit_cast<std::array<uint8_t, sizeof(T)>>(value));
    }

    void bytes(std::span<const uint8_t> values)
    {
        if (failed_ || values.size() > left())
        {
            failed_ = true;
            return;
        }

        for (const uint8_t value : values)
        {
            room_[size_++] = value;
        }
    }

    size_t size() const
    {
        return size_;
    }

    size_t left() const
    {
        return room_.size() - size_;
    }

    bool failed() const
    {
        return failed_;
    }

    // Back to an earlier size (an item that did not fit whole).
    void backTo(size_t size)
    {
        size_ = size < size_ ? size : size_;
        failed_ = false;
    }

private:
    std::span<uint8_t> room_;
    size_t size_ = 0;
    bool failed_ = false;
};

// Reads values one after another; past the end every value is 0 and `failed` says so.
class ByteReader
{
public:
    explicit ByteReader(std::span<const uint8_t> bytes) : bytes_(bytes) {}

    template <typename T>
    T get()
    {
        static_assert(std::is_integral_v<T>);
        std::array<uint8_t, sizeof(T)> value{};
        const std::span<const uint8_t> from = take(sizeof(T));

        for (size_t i = 0; i < from.size(); ++i)
        {
            value[i] = from[i];
        }

        return std::bit_cast<T>(value);
    }

    // The next `count` bytes; none when fewer are left.
    std::span<const uint8_t> take(size_t count)
    {
        if (failed_ || count > left())
        {
            failed_ = true;
            return {};
        }

        const std::span<const uint8_t> from = bytes_.subspan(at_, count);

        at_ += count;

        return from;
    }

    size_t at() const
    {
        return at_;
    }

    size_t left() const
    {
        return bytes_.size() - at_;
    }

    bool failed() const
    {
        return failed_;
    }

    void skip(size_t count)
    {
        take(count);
    }

private:
    std::span<const uint8_t> bytes_;
    size_t at_ = 0;
    bool failed_ = false;
};

} // namespace reborn::net
