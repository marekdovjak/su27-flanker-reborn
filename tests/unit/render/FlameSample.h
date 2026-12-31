// A flame's model written here for the tests, as the game's are: a shell of four long see-through faces in yellow
// about the model's x, from its middle backwards to a tip, and in it a shorter white one.
#pragma once

#include "data/Model.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace reborn::test
{

// The model's bytes in an array of its own (no std::vector: Symbian's compiler A has only the freestanding headers).
class FlameBytes
{
public:
    void push_back(uint8_t v)
    {
        bytes_[size_++] = v;
    }

    uint8_t& operator[](size_t at)
    {
        return bytes_[at];
    }

    const uint8_t* data() const
    {
        return bytes_.data();
    }

    size_t size() const
    {
        return size_;
    }

    const uint8_t* begin() const
    {
        return data();
    }

    const uint8_t* end() const
    {
        return data() + size_;
    }

private:
    std::array<uint8_t, 256> bytes_{}; // a flame takes 244
    size_t size_ = 0;
};

struct FlameSample
{
    static constexpr int16_t kLong = 1600; // the yellow shell's length and its half width at its beginning
    static constexpr int16_t kShort = 800;
    static constexpr int16_t kWide = 100;
    static constexpr uint16_t kYellow = 0x1E;
    static constexpr uint16_t kWhite = 0x1F;
    static constexpr uint16_t kPattern = 8;

    uint16_t inner = kWhite;                  // the short shell's colour
    uint16_t second = data::kModelColourNone; // the faces' second colour: none, they are seen through
    int16_t forward = 0;                      // how far before its middle the flame begins

    FlameBytes bytes() const
    {
        FlameBytes b;
        const auto u8 = [&](uint32_t v) { b.push_back(static_cast<uint8_t>(v)); };

        const auto u16 = [&](uint32_t v)
        {
            u8(v);
            u8(v >> 8);
        };

        const auto here = [&] { return static_cast<uint32_t>(b.size() + data::kModelOffsetBase); };

        const auto set16 = [&](size_t at, uint32_t v)
        {
            b[at] = static_cast<uint8_t>(v);
            b[at + 1] = static_cast<uint8_t>(v >> 8);
        };

        u8(0x2E);
        u16(0);
        u16(kLong);

        for (int i = 0; i < 22; ++i)
        {
            u8(0);
        }

        // 0..3 the shells' beginning, 4 and 5 their tips.
        const std::array<std::array<int16_t, 3>, 6> places{{{forward, kWide, 0},
                                                            {forward, 0, kWide},
                                                            {forward, static_cast<int16_t>(-kWide), 0},
                                                            {forward, 0, static_cast<int16_t>(-kWide)},
                                                            {static_cast<int16_t>(-kLong), 0, 0},
                                                            {static_cast<int16_t>(-kShort), 0, 0}}};

        set16(0x11, here());
        u16(static_cast<uint32_t>(places.size()));

        for (const std::array<int16_t, 3>& place : places)
        {
            for (const int16_t v : place)
            {
                u16(static_cast<uint16_t>(v));
            }
        }

        std::array<uint32_t, 8> faces{};

        for (uint32_t i = 0; i < faces.size(); ++i)
        {
            const uint32_t corners = here();

            u16(i & 3);
            u16((i + 1) & 3);
            u16(i < 4 ? 4 : 5);
            faces[i] = here();
            u8(3);
            u16(3);
            u16(corners);
            u16(i < 4 ? kYellow : inner);
            u16(second);
            u16(data::kModelColourNone);
            u16(kPattern);
        }

        set16(0x13, here());
        u16(static_cast<uint32_t>(faces.size()));

        for (const uint32_t face : faces)
        {
            u16(face);
        }

        set16(0x0F, here());
        u16(1);
        u16(0x7FFF);
        u8(1);
        u16(static_cast<uint32_t>(faces.size()));
        u16(static_cast<uint32_t>(places.size()));

        return b;
    }
};

} // namespace reborn::test
