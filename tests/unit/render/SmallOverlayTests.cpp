// Classic flat's small picture (src/render/classic/SmallOverlay.h): the places, the cockpit's pictures, the glyphs and
// the mirrors' spans at three quarters; every platform. Larger arrays live on the heap of the case (build.md "Traps").
#include "render/classic/SmallOverlay.h"

#include "data/Picture.h"
#include "data/Symbol.h"

#include "unit/Test.h"

#include <array>
#include <cstdint>
#include <span>

using namespace reborn;
using namespace reborn::render::classic;

namespace
{
constexpr size_t kPictureHead = data::Picture::kHeadSize;

// An 'I' picture of the test's (form 1: a byte a pixel), its small copy and the places of its colours.
struct Copies
{
    data::GamePalette palette{};
    std::array<int16_t, kShrinkWork> work{};
    std::array<uint8_t, 8192> from{};
    std::array<uint8_t, 8192> small{};
    size_t size = 0;

    void put(size_t at, int32_t value)
    {
        from[at] = static_cast<uint8_t>(value);
        from[at + 1] = static_cast<uint8_t>(value >> 8);
    }

    // The records: index 1 grey 40, index 2 grey 80, index 3 grey 120, index 4 the first kept colour, 5 the second.
    template <typename Index>
    void make(int32_t width, int32_t height, int32_t hotX, int32_t hotY, const Index& index)
    {
        put(0, data::Picture::kTag | static_cast<int32_t>(data::PictureForm::Colours) << 8);
        put(2, width);
        put(4, height);
        put(6, hotX);
        put(8, hotY);
        put(10, 5);

        const uint8_t records[] = {1, 40, 40, 40, 2, 80, 80, 80, 3, 120, 120, 120, 4, 100, 100, 100, 5, 252, 84, 252};

        for (size_t i = 0; i < sizeof(records); ++i)
        {
            from[kPictureHead + i] = records[i];
        }

        for (int32_t y = 0; y < height; ++y)
        {
            for (int32_t x = 0; x < width; ++x)
            {
                from[kPictureHead + sizeof(records) + static_cast<size_t>(y * width + x)] =
                    static_cast<uint8_t>(index(x, y));
            }
        }

        palette.kept[0] = {100, 100, 100, 217};
        palette.kept[1] = {252, 84, 252, 218};
        length_ = kPictureHead + sizeof(records) + static_cast<size_t>(width * height);
    }

    size_t shrink(size_t kept, size_t room = 8192)
    {
        size = shrinkPicture(std::span<const uint8_t>(from).first(length_), palette, kept, work,
                             std::span<uint8_t>(small).first(room));

        return size;
    }

    int32_t word(size_t at) const
    {
        return static_cast<int16_t>(small[at] | small[at + 1] << 8);
    }

    // The small copy's index at a place, 0 a gap; read by its runs.
    int32_t at(int32_t x, int32_t y) const
    {
        const size_t table = kPictureHead + 5 * data::Picture::kColourSize + static_cast<size_t>(y) * 4;
        size_t place = static_cast<size_t>(word(table) & 0xFFFF);
        int32_t column = 0;
        int32_t runs = word(place);

        for (place += 2; runs > 0; --runs)
        {
            column += word(place);

            const int32_t length = word(place + 2);

            if (x >= column && x < column + length)
            {
                return small[place + 4 + static_cast<size_t>(x - column)];
            }

            column += length;
            place += 4 + static_cast<size_t>(length);
        }

        return 0;
    }

private:
    size_t length_ = 0;
};

class Made
{
public:
    Made() : copies_(new Copies) {}
    ~Made()
    {
        delete copies_;
    }

    Made(const Made&) = delete;
    Made& operator=(const Made&) = delete;

    Copies& operator*()
    {
        return *copies_;
    }

private:
    Copies* copies_;
};

// A symbol of up to 32 x 32 bits in the file's order (the first pixel the highest bit).
struct Bits
{
    std::array<uint8_t, 10 + 4 * 32> bytes{};
    std::array<uint8_t, 10 + 4 * 32> small{};

    Bits(int32_t width, int32_t height, int32_t hotX, int32_t hotY)
    {
        const int32_t head[] = {width, height, hotX, hotY, 4};

        for (size_t i = 0; i < 5; ++i)
        {
            bytes[i * 2] = static_cast<uint8_t>(head[i]);
            bytes[i * 2 + 1] = static_cast<uint8_t>(head[i] >> 8);
        }
    }

    void set(int32_t x, int32_t y)
    {
        uint8_t& byte = bytes[static_cast<size_t>(10 + y * 4 + x / 8)];

        byte = static_cast<uint8_t>(byte | 0x80 >> x % 8);
    }

    int32_t word(size_t which) const
    {
        return static_cast<int16_t>(small[which * 2] | small[which * 2 + 1] << 8);
    }

    // Whether the small symbol draws at a place relative to its hot spot.
    bool at(int32_t x, int32_t y) const
    {
        const int32_t column = x + word(2);
        const int32_t row = y + word(3);
        const int32_t height = word(1) & ~data::kSymbolDrawingOrder & 0x7FFF;

        if (column < 0 || column >= word(0) || row < 0 || row >= height)
        {
            return false;
        }

        return (small[static_cast<size_t>(10 + row * word(4) + column / 8)] >> column % 8 & 1) != 0;
    }

    int32_t drawn() const
    {
        int32_t count = 0;

        for (int32_t y = -40; y < 40; ++y)
        {
            for (int32_t x = -40; x < 40; ++x)
            {
                count += at(x, y) ? 1 : 0;
            }
        }

        return count;
    }
};
} // namespace

TEST_CASE("small picture: the places, three for each four, the frame's edges its own")
{
    CHECK(smallPlace(0) == 0);
    CHECK(smallPlace(639) == kSmallWidth - 1);
    CHECK(smallPlace(479) == kSmallHeight - 1);
    CHECK(smallPlace(640) == kSmallWidth);

    int32_t wrong = 0;

    for (int32_t x = -1000; x < 1000; ++x)
    {
        const int32_t step = smallPlace(x + 1) - smallPlace(x);

        wrong += smallPlace(x + 4) == smallPlace(x) + 3 && (step == 0 || step == 1) ? 0 : 1;
    }

    CHECK(wrong == 0);

    scene::ViewRect whole;

    whole.set(0, 0, 640, 480);

    const scene::ViewRect small = smallRect(whole);

    CHECK(small.left == 0);
    CHECK(small.top == 0);
    CHECK(small.width == kSmallWidth);
    CHECK(small.height == kSmallHeight);
    CHECK(small.right == smallRect(whole).left + kSmallWidth - (whole.width - whole.right));

    const ClipRect clip = smallClip(ClipRect{0, 0, 639, 479});

    CHECK(clip.x1 == 0);
    CHECK(clip.y1 == 0);
    CHECK(clip.x2 == kSmallWidth - 1);
    CHECK(clip.y2 == kSmallHeight - 1);
}

TEST_CASE("small picture: a cockpit's picture, its colours mixed and its gaps")
{
    Made made;
    Copies& c = *made;

    // Dark left of column 8, light right of it, a gap from column 16 on; stripes of one pixel below row 8.
    c.make(24, 16, 12, -20, [](int32_t x, int32_t y) { return x >= 16 ? 0 : y >= 8 ? 1 + x % 2 * 2 : x < 8 ? 1 : 3; });
    REQUIRE(c.shrink(0) > 0);
    CHECK(c.word(2) == 18);
    CHECK(c.word(4) == 12);
    CHECK(c.word(6) == 9);
    CHECK(c.word(8) == -15);

    int32_t wrong = 0;

    for (int32_t y = 0; y < 6; ++y)
    {
        for (int32_t x = 0; x < 18; ++x)
        {
            wrong += c.at(x, y) == (x < 6 ? 1 : x < 12 ? 3 : 0) ? 0 : 1;
        }
    }

    CHECK(wrong == 0);

    // The stripes of 40 and 120: where both are half of a pixel the record of 80, their mean.
    CHECK(c.at(1, 8) == 2);
    CHECK(c.at(12, 8) == 0);
}

TEST_CASE("small picture: a kept colour is taken whole or not at all")
{
    Made made;
    Copies& c = *made;

    // On the dials' ground (kept 1) a figure's stroke (kept 0) of one pixel at each place of a block of four.
    for (int32_t stroke = 4; stroke < 8; ++stroke)
    {
        c.make(12, 12, 0, 0, [&](int32_t x, int32_t) { return x == stroke ? 4 : 5; });
        REQUIRE(c.shrink(2) > 0);

        int32_t wrong = 0;

        for (int32_t y = 0; y < 9; ++y)
        {
            int32_t strokes = 0;

            for (int32_t x = 0; x < 9; ++x)
            {
                strokes += c.at(x, y) == 4 ? 1 : 0;
                wrong += c.at(x, y) == 4 || c.at(x, y) == 5 ? 0 : 1; // never a colour between
            }

            wrong += strokes == 1 ? 0 : 1;
        }

        CHECK(wrong == 0);
    }

    // The same colours not kept are mixed as any.
    c.make(12, 12, 0, 0, [](int32_t x, int32_t) { return x % 2 == 0 ? 1 : 3; });
    REQUIRE(c.shrink(2) > 0);
    CHECK(c.at(1, 1) == 2);
}

TEST_CASE("small picture: a picture refused, or without room")
{
    Made made;
    Copies& c = *made;

    c.make(24, 16, 0, 0, [](int32_t, int32_t) { return 1; });

    const size_t whole = c.shrink(0);

    REQUIRE(whole > 0);
    CHECK(c.shrink(0, whole) == whole);
    CHECK(c.shrink(0, whole - 1) == 0);
    CHECK(c.shrink(0, 40) == 0);
    c.put(10, 0); // no colours named
    CHECK(c.shrink(0) == 0);
    c.put(10, 5);
    c.put(4, 400); // more rows than there are bytes
    CHECK(c.shrink(0) == 0);
    c.put(4, 16);
    CHECK(c.shrink(0) == whole);
    c.from[0] = 0;
    CHECK(c.shrink(0) == 0);
}

TEST_CASE("small picture: no point and no stroke of a glyph is lost")
{
    // A point at each place of a block, round a hot spot that is not on a block's edge.
    for (int32_t place = 0; place < 16; ++place)
    {
        Bits bits(13, 11, 6, 5);
        const int32_t x = 4 + place % 4;
        const int32_t y = 3 + place / 4;

        bits.set(x, y);
        REQUIRE(shrinkSymbol(bits.bytes, bits.small) > 0);
        CHECK(bits.drawn() == 1);
        CHECK(bits.at(smallPlace(x - 6), smallPlace(y - 5)));
    }

    // A stroke down and a stroke across: whole, one pixel wide.
    for (int32_t place = 0; place < 4; ++place)
    {
        Bits down(16, 16, 8, 8);
        Bits across(16, 16, 8, 8);

        for (int32_t i = 0; i < 16; ++i)
        {
            down.set(4 + place, i);
            across.set(i, 4 + place);
        }

        REQUIRE(shrinkSymbol(down.bytes, down.small) > 0);
        REQUIRE(shrinkSymbol(across.bytes, across.small) > 0);
        CHECK(down.drawn() == 12);
        CHECK(across.drawn() == 12);

        for (int32_t i = -6; i < 6; ++i)
        {
            CHECK(down.at(smallPlace(4 + place - 8), i));
            CHECK(across.at(i, smallPlace(4 + place - 8)));
        }
    }

    // A full square stays full.
    Bits full(16, 16, 0, 0);

    for (int32_t i = 0; i < 256; ++i)
    {
        full.set(i % 16, i / 16);
    }

    REQUIRE(shrinkSymbol(full.bytes, full.small) > 0);
    CHECK(full.word(0) == 12);
    CHECK(full.drawn() == 144);

    // Without room, or rows missing.
    CHECK(shrinkSymbol(full.bytes, std::span<uint8_t>(full.small).first(20)) == 0);
    CHECK(shrinkSymbol(std::span<const uint8_t>(full.bytes).first(60), full.small) == 0);
}

TEST_CASE("small picture: a mirror's spans, each small row once")
{
    std::array<data::MirrorSpan, 40> spans{};

    for (size_t i = 0; i < spans.size(); ++i)
    {
        spans[i].y = static_cast<int16_t>(i);
        spans[i].x1 = -20;
        spans[i].x2 = static_cast<int16_t>(20 + i);
    }

    for (int32_t place = 100; place < 104; ++place)
    {
        std::array<data::MirrorSpan, 40> out{};
        const std::span<const data::MirrorSpan> small = smallSpans(spans, 320, place, out);

        CHECK(small.size() == 30);

        int32_t wrong = 0;

        for (size_t i = 0; i < small.size(); ++i)
        {
            wrong +=
                small[i].y == small[0].y + static_cast<int32_t>(i) && small[i].x1 == -15 && small[i].x2 >= 15 ? 0 : 1;
        }

        CHECK(wrong == 0);
        CHECK(small[0].y <= 1);
        CHECK(smallSpans(spans, 320, place, std::span<data::MirrorSpan>(out).first(7)).size() == 7);
    }
}
