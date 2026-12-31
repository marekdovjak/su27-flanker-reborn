// The cockpit's sides in a wide window (scene's CockpitSides, .claude/docs/scene.md "The cockpit's sides") on
// pictures the test writes, laid out as the cockpit's five (the front, left and right of it, two below at the far
// ends): the clip widened only at the frame's edges; at the frame's own clip only the pictures the original chooses;
// with the clip widened every picture that meets it composed in its place, the canvas continuing each picture into
// its neighbour pixel for pixel (no seam, no gap), the gaps of a picture of runs left undrawn, the composition moving
// with the pan. Every platform.
#include "scene/CockpitSides.h"

#include "unit/Test.h"

#include <array>
#include <cstdint>
#include <initializer_list>

using namespace reborn;
using namespace reborn::scene;

namespace
{
// A picture's file written by the test.
struct ImgBytes
{
    std::array<uint8_t, 1024> bytes{};
    size_t size = 0;

    void put8(uint32_t v)
    {
        bytes[size++] = static_cast<uint8_t>(v);
    }

    void put16(int32_t v)
    {
        put8(static_cast<uint32_t>(v) & 0xFF);
        put8((static_cast<uint32_t>(v) >> 8) & 0xFF);
    }

    void set32(size_t at, uint32_t v)
    {
        for (int i = 0; i < 4; ++i)
        {
            bytes[at + static_cast<size_t>(i)] = static_cast<uint8_t>(v >> (8 * i));
        }
    }

    std::span<const uint8_t> span() const
    {
        return std::span<const uint8_t>(bytes.data(), size);
    }
};

// The value of a picture's pixel: its own number and its place.
uint8_t value(int32_t picture, int32_t x, int32_t y)
{
    return static_cast<uint8_t>(picture * 50 + y * 8 + x + 1);
}

// Form 1: every pixel drawn.
ImgBytes whole(int32_t picture, int32_t width, int32_t height, int32_t hotX, int32_t hotY)
{
    ImgBytes file;

    file.put16(0x0149);
    file.put16(width);
    file.put16(height);
    file.put16(hotX);
    file.put16(hotY);
    file.put16(0); // no colours

    for (int32_t y = 0; y < height; ++y)
    {
        for (int32_t x = 0; x < width; ++x)
        {
            file.put8(value(picture, x, y));
        }
    }

    return file;
}

// Form 2: each row one run, its first `gap` pixels transparent.
ImgBytes runs(int32_t picture, int32_t width, int32_t height, int32_t hotX, int32_t hotY, int32_t gap)
{
    ImgBytes file;

    file.put16(0x0249);
    file.put16(width);
    file.put16(height);
    file.put16(hotX);
    file.put16(hotY);
    file.put16(0);

    const size_t table = file.size;

    for (int32_t i = 0; i <= height; ++i)
    {
        file.put16(0);
        file.put16(0);
    }

    for (int32_t y = 0; y < height; ++y)
    {
        file.set32(table + static_cast<size_t>(y) * 4, static_cast<uint32_t>(file.size));
        file.put16(1);
        file.put16(gap);
        file.put16(width - gap);

        for (int32_t x = gap; x < width; ++x)
        {
            file.put8(value(picture, x, y));
        }
    }

    file.set32(table + static_cast<size_t>(height) * 4, static_cast<uint32_t>(file.size));

    return file;
}

// The five as the cockpit's (smaller): the front 8 x 6 from (0, -1); left of it 4 x 5 from (-4, 1); right of it
// 4 x 5 from (8, 1), its first column a gap; below at the far left 8 x 2 from (-12, 4), at the far right from (12, 4).
struct Cockpit
{
    std::array<ImgBytes, kCockpitPictureCount> files{whole(0, 8, 6, 0, 1), whole(1, 4, 5, 4, -1),
                                                     runs(2, 4, 5, -8, -1, 1), whole(3, 8, 2, 12, -4),
                                                     whole(4, 8, 2, -12, -4)};
    // Each picture's top left at the pan (0, 0).
    std::array<std::array<int32_t, 2>, kCockpitPictureCount> places{{{0, -1}, {-4, 1}, {8, 1}, {-12, 4}, {12, 4}}};
    std::array<std::array<int32_t, 2>, kCockpitPictureCount> sizes{{{8, 6}, {4, 5}, {4, 5}, {8, 2}, {8, 2}}};

    CockpitRecord record(int16_t panX, int16_t panY) const
    {
        CockpitRecord r;

        r.drawn = true;
        r.state.centreX = panX;
        r.state.centreY = panY;

        for (size_t i = 0; i < kCockpitPictureCount; ++i)
        {
            r.pictures[i] = files[i].span();
        }

        return r;
    }

    // The pixel the cockpit has at the frame's (x, y) with the pan: its value, 0 and false where none is drawn.
    bool at(int32_t x, int32_t y, int32_t panX, int32_t panY, uint8_t& v) const
    {
        for (size_t i = 0; i < kCockpitPictureCount; ++i)
        {
            const int32_t px = x - places[i][0] - panX;
            const int32_t py = y - places[i][1] - panY;

            if (px >= 0 && py >= 0 && px < sizes[i][0] && py < sizes[i][1] && !(i == 2 && px == 0))
            {
                v = value(static_cast<int32_t>(i), px, py);
                return true;
            }
        }

        v = 0;

        return false;
    }
};

struct Scratch
{
    std::array<uint8_t, 1024> bytes{};
    std::array<uint8_t, 256> pixels{};
    std::array<uint8_t, 256> mask{};
    std::array<uint8_t, 1024> indices{};
    std::array<uint8_t, 1024> drawn{};

    CockpitScratch spans()
    {
        return CockpitScratch{bytes, pixels, mask, indices, drawn};
    }
};

// Every pixel of the canvas is the cockpit's at its place.
bool canvasIsCockpit(const Cockpit& cockpit, const CockpitCanvas& canvas, const Scratch& scratch, int32_t panX,
                     int32_t panY)
{
    for (int32_t y = 0; y < canvas.height; ++y)
    {
        for (int32_t x = 0; x < canvas.width; ++x)
        {
            uint8_t v = 0;
            const bool drawn = cockpit.at(canvas.left + x, canvas.top + y, panX, panY, v);
            const size_t i = static_cast<size_t>(y * canvas.width + x);

            if ((scratch.drawn[i] != 0) != drawn || (drawn && scratch.indices[i] != v))
            {
                return false;
            }
        }
    }

    return true;
}
} // namespace

TEST_CASE("cockpit sides: the clip widened at the frame's edges only")
{
    const OverlayClip frame{};
    const OverlayClip wide = widenedClip(frame, 107);

    CHECK(wide.x1 == -107);
    CHECK(wide.x2 == 639 + 107);
    CHECK(wide.y1 == 0);
    CHECK(wide.y2 == 479);

    const OverlayClip inside{10, 20, 600, 400};
    const OverlayClip same = widenedClip(inside, 107);

    CHECK(same.x1 == 10);
    CHECK(same.x2 == 600);

    const OverlayClip none = widenedClip(frame, 0);

    CHECK(none.x1 == 0);
    CHECK(none.x2 == 639);
}

TEST_CASE("cockpit sides: at the frame's clip only the pictures the original chooses")
{
    const Cockpit cockpit;
    Scratch scratch;
    CockpitCanvas canvas;

    // The frame here: columns 0 .. 7 (the front's), all rows.
    const OverlayClip frame{0, 0, 7, 479};

    REQUIRE(composeCockpit(cockpit.record(0, 0), frame, scratch.spans(), canvas));
    CHECK(canvas.pictures == 1);
    CHECK(canvas.left == 0);
    CHECK(canvas.top == 0); // the front's first row above the clip
    CHECK(canvas.width == 8);
    CHECK(canvas.height == 5);
    CHECK(canvasIsCockpit(cockpit, canvas, scratch, 0, 0));
}

TEST_CASE("cockpit sides: widened, the neighbours composed in their places without a seam")
{
    const Cockpit cockpit;
    Scratch scratch;
    CockpitCanvas canvas;

    // Six columns beside the frame on each side: the left and right ones whole, the far ones in part.
    const OverlayClip wide{-6, 0, 13, 479};

    REQUIRE(composeCockpit(cockpit.record(0, 0), wide, scratch.spans(), canvas));
    CHECK(canvas.pictures == 5);
    CHECK(canvas.left == -6);
    CHECK(canvas.top == 0);
    CHECK(canvas.width == 20);
    CHECK(canvas.height == 6);
    CHECK(canvasIsCockpit(cockpit, canvas, scratch, 0, 0));

    // Across the front's edges: its last column and the right one's first (a gap), its first and the left one's last.
    const auto drawnAt = [&](int32_t x, int32_t y)
    { return scratch.drawn[static_cast<size_t>((y - canvas.top) * canvas.width + (x - canvas.left))] != 0; };
    const auto indexAt = [&](int32_t x, int32_t y)
    { return scratch.indices[static_cast<size_t>((y - canvas.top) * canvas.width + (x - canvas.left))]; };

    CHECK(indexAt(-1, 2) == value(1, 3, 1));
    CHECK(indexAt(0, 2) == value(0, 0, 3));
    CHECK(indexAt(7, 2) == value(0, 7, 3));
    CHECK_FALSE(drawnAt(8, 2));
    CHECK(indexAt(9, 2) == value(2, 1, 1));

    // Above the side pictures, beside the front: nothing (the world).
    CHECK_FALSE(drawnAt(-1, 0));
    CHECK_FALSE(drawnAt(-6, 2));
    CHECK(indexAt(-6, 4) == value(3, 6, 0));
}

TEST_CASE("cockpit sides: the composition moves with the pan")
{
    const Cockpit cockpit;
    Scratch scratch;
    CockpitCanvas canvas;
    const OverlayClip wide{-6, 0, 13, 479};

    // Looked left one picture: the left one in the frame's first columns, the far left one below it, beside.
    REQUIRE(composeCockpit(cockpit.record(4, 1), wide, scratch.spans(), canvas));
    CHECK(canvas.pictures == 4); // the far right one out of the clip
    CHECK(canvas.left == -6);
    CHECK(canvas.top == 0);
    CHECK(canvasIsCockpit(cockpit, canvas, scratch, 4, 1));
}

TEST_CASE("cockpit sides: nothing without a cockpit, a picture that does not open or too little room")
{
    const Cockpit cockpit;
    Scratch scratch;
    CockpitCanvas canvas;
    const OverlayClip wide{-6, 0, 13, 479};

    CHECK_FALSE(composeCockpit(CockpitRecord{}, wide, scratch.spans(), canvas));
    CHECK(canvas.width == 0);

    // Out of every picture's reach.
    CHECK_FALSE(composeCockpit(cockpit.record(100, 0), wide, scratch.spans(), canvas));

    CockpitRecord damaged = cockpit.record(0, 0);

    damaged.pictures[1] = damaged.pictures[1].first(5);
    CHECK_FALSE(composeCockpit(damaged, wide, scratch.spans(), canvas));

    CockpitScratch small = scratch.spans();

    small.indices = small.indices.first(100);
    CHECK_FALSE(composeCockpit(cockpit.record(0, 0), wide, small, canvas));
    CHECK(canvas.width == 0);
}
