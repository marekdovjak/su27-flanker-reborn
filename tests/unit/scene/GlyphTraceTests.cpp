// The overlay's glyphs traced into outlines (scene's GlyphTrace, .claude/docs/pictures.md "The glyphs traced") on
// glyphs the tests draw: an area's outline, a line's pixels, a closed line, a lone pixel, each outline within a pixel
// of its bitmap; the straight strokes taken out of a glyph, curves, stairs and areas left; a glyph's bitmap from a
// converted font, from a symbol and from a picture's pixels of one colour. Every platform. The game's own glyphs:
// GlyphTraceGameTests.cpp.
#include "scene/GlyphTrace.h"

#include "unit/Test.h"
#include "unit/scene/GlyphFit.h"

#include <array>
#include <cstdint>

using namespace reborn;
using namespace reborn::scene;

namespace
{
// The tracer and a glyph on the heap (their buffers are large).
struct Traced
{
    GlyphTracer* tracer = new GlyphTracer();
    GlyphBitmap* glyph = new GlyphBitmap();

    Traced(const Traced&) = delete;
    Traced& operator=(const Traced&) = delete;
    Traced() = default;

    ~Traced()
    {
        delete tracer;
        delete glyph;
    }

    void size(int32_t width, int32_t height)
    {
        glyph->width = width;
        glyph->height = height;

        for (uint8_t& p : glyph->pixels)
        {
            p = 0;
        }
    }

    void set(int32_t x, int32_t y)
    {
        glyph->pixels[static_cast<size_t>(y * glyph->width + x)] = 1;
    }

    tests::GlyphFit fit() const
    {
        return tests::glyphFit(*glyph, tracer->triangles());
    }
};
} // namespace

TEST_CASE("glyph trace: nothing set gives no triangles")
{
    Traced t;

    t.size(8, 8);
    CHECK(t.tracer->trace(*t.glyph));
    CHECK(t.tracer->triangleCount() == 0);
    t.size(0, 0);
    CHECK(t.tracer->trace(*t.glyph));
    CHECK(t.tracer->triangleCount() == 0);
}

TEST_CASE("glyph trace: a glyph larger than the tracer holds is refused")
{
    Traced t;

    t.glyph->width = GlyphBitmap::kMaxSide + 1;
    t.glyph->height = 1;
    CHECK(!t.tracer->trace(*t.glyph));
    CHECK(t.tracer->triangleCount() == 0);
}

TEST_CASE("glyph trace: a lone pixel is its square")
{
    Traced t;

    t.size(5, 5);
    t.set(2, 3);
    REQUIRE(t.tracer->trace(*t.glyph));
    CHECK(t.tracer->triangleCount() == 2);

    const tests::GlyphFit fit = t.fit();

    CHECK(fit.shapeToBitmap < 0.001f);
    CHECK(fit.bitmapToShape < 0.001f);
}

TEST_CASE("glyph trace: an area's outline is its pixels' edges")
{
    Traced t;

    t.size(10, 8);

    for (int32_t y = 2; y < 6; ++y)
    {
        for (int32_t x = 1; x < 8; ++x)
        {
            t.set(x, y);
        }
    }

    REQUIRE(t.tracer->trace(*t.glyph));
    CHECK(t.tracer->triangleCount() > 0);

    const tests::GlyphFit fit = t.fit();

    // A rectangle has no stairs: its outline is its pixels' edges exactly.
    CHECK(fit.shapeToBitmap < 0.001f);
    CHECK(fit.bitmapToShape < 0.001f);

    // Its area covered: the triangles' areas add up to its 28 pixels.
    float area = 0.0f;
    const std::span<const float> tri = t.tracer->triangles();

    for (size_t i = 0; i + 5 < tri.size(); i += 6)
    {
        const float a =
            ((tri[i + 2] - tri[i]) * (tri[i + 5] - tri[i + 1]) - (tri[i + 4] - tri[i]) * (tri[i + 3] - tri[i + 1])) *
            0.5f;

        area += a < 0.0f ? -a : a;
    }

    CHECK(area > 27.99f);
    CHECK(area < 28.01f);
}

TEST_CASE("glyph trace: a staired area's slopes stay within a pixel")
{
    // A thick diagonal stroke (a letter's slash): stairs of one pixel.
    Traced t;

    t.size(16, 16);

    for (int32_t i = 0; i < 12; ++i)
    {
        t.set(i + 1, 13 - i);
        t.set(i + 2, 13 - i);
        t.set(i + 3, 13 - i);
    }

    REQUIRE(t.tracer->trace(*t.glyph));

    const tests::GlyphFit fit = t.fit();

    CHECK(fit.shapeToBitmap <= 1.0f);
    CHECK(fit.bitmapToShape <= 1.0f);
}

TEST_CASE("glyph trace: a line of pixels is drawn a pixel wide")
{
    // A slanted line, one pixel a row, and a level one.
    Traced t;

    t.size(24, 12);

    for (int32_t i = 0; i < 10; ++i)
    {
        t.set(i * 2, i);
        t.set(i * 2 + 1, i);
    }

    for (int32_t x = 2; x < 22; ++x)
    {
        t.set(x, 11);
    }

    REQUIRE(t.tracer->trace(*t.glyph));
    CHECK(t.tracer->triangleCount() > 0);

    const tests::GlyphFit fit = t.fit();

    CHECK(fit.shapeToBitmap <= 1.0f);
    CHECK(fit.bitmapToShape <= 1.0f);
}

TEST_CASE("glyph trace: a closed line (a circle) is followed round")
{
    // A circle of radius 7 a pixel wide: the pixels whose centre lies within half a pixel of it.
    Traced t;

    t.size(17, 17);

    for (int32_t y = 0; y < 17; ++y)
    {
        for (int32_t x = 0; x < 17; ++x)
        {
            const float dx = static_cast<float>(x - 8);
            const float dy = static_cast<float>(y - 8);
            const float r = tests::fitSquareRoot(dx * dx + dy * dy);

            if (r > 6.5f && r < 7.5f)
            {
                t.set(x, y);
            }
        }
    }

    REQUIRE(t.tracer->trace(*t.glyph));
    CHECK(t.tracer->triangleCount() > 0);

    const tests::GlyphFit fit = t.fit();

    CHECK(fit.shapeToBitmap <= 1.0f);
    CHECK(fit.bitmapToShape <= 1.0f);
}

TEST_CASE("glyph trace: a scale is strokes that meet without lying over each other's edge")
{
    // A stem of 20 rows with a tick at its top (a corner), one in its middle and one at its foot, to the left, and a
    // short one between.
    Traced t;

    t.size(6, 20);

    for (int32_t y = 0; y < 20; ++y)
    {
        t.set(5, y);
    }

    for (const int32_t y : {0, 10, 19})
    {
        for (int32_t x = 1; x < 5; ++x)
        {
            t.set(x, y);
        }
    }

    t.set(3, 5);
    t.set(4, 5);
    t.tracer->takeStrokes(*t.glyph);

    const std::span<const GlyphTracer::Edge> strokes = t.tracer->strokes();

    REQUIRE(strokes.size() == 5);

    const auto is = [&](size_t i, float ax, float ay, float bx, float by)
    { return strokes[i].a.x == ax && strokes[i].a.y == ay && strokes[i].b.x == bx && strokes[i].b.y == by; };

    CHECK(is(0, 1.0f, 0.0f, 5.0f, 0.0f));  // round the corner
    CHECK(is(1, 5.0f, 0.5f, 5.0f, 18.5f)); // within the two at its ends
    CHECK(is(2, 3.0f, 5.0f, 4.5f, 5.0f));
    CHECK(is(3, 1.0f, 10.0f, 4.5f, 10.0f));
    CHECK(is(4, 1.0f, 19.0f, 5.0f, 19.0f));

    // Nothing of it left to trace.
    REQUIRE(t.tracer->trace(*t.glyph));
    CHECK(t.tracer->triangleCount() == 0);
}

TEST_CASE("glyph trace: a slanted line is one stroke; a curve, stairs, an area, a short line and a lone pixel stay")
{
    Traced t;

    t.size(40, 40);

    for (int32_t i = 0; i < 6; ++i)
    {
        t.set(i * 2, i);
        t.set(i * 2 + 1, i);
    }

    t.tracer->takeStrokes(*t.glyph);
    REQUIRE(t.tracer->strokes().size() == 1);

    const GlyphTracer::Edge line = t.tracer->strokes()[0];

    CHECK(line.a.x + line.b.x == 11.0f);
    CHECK(line.a.y + line.b.y == 5.0f);

    // A ring with cut corners, stairs joined by their sides, a block, three pixels, one.
    t.size(40, 40);

    const auto ring = [&](int32_t x, int32_t y)
    {
        for (int32_t i = 1; i < 6; ++i)
        {
            t.set(x + i, y);
            t.set(x + i, y + 6);
            t.set(x, y + i);
            t.set(x + 6, y + i);
        }
    };

    ring(1, 1);

    for (int32_t i = 0; i < 6; ++i)
    {
        t.set(12 + i, 1 + i);
        t.set(13 + i, 1 + i);
    }

    for (int32_t i = 0; i < 16; ++i)
    {
        t.set(2 + i % 4, 20 + i / 4);
    }

    for (const int32_t x : {10, 11, 12, 20})
    {
        t.set(x, 30);
    }

    int32_t before = 0;

    for (const uint8_t p : t.glyph->pixels)
    {
        before += p;
    }

    // And one stroke beside them: it alone is taken.
    for (int32_t y = 10; y < 30; ++y)
    {
        t.set(35, y);
    }

    t.tracer->takeStrokes(*t.glyph);
    REQUIRE(t.tracer->strokes().size() == 1);
    CHECK(t.tracer->strokes()[0].a.x == 35.0f);
    CHECK(t.tracer->strokes()[0].b.y == 29.0f);

    int32_t after = 0;

    for (const uint8_t p : t.glyph->pixels)
    {
        after += p;
    }

    CHECK(after == before);
}

TEST_CASE("glyph trace: a glyph's bitmap from a converted font and from a symbol")
{
    // A converted font of the drawing form, 8 x 2: glyph 'A' row 0 pixel 0 and row 1 pixel 7 (bit x of the row's byte).
    std::array<uint8_t, 6 + 256 * 2> font{};

    font[0] = 1;
    font[2] = 8;
    font[4] = 2;
    font[6 + 'A' * 2] = 0x01;
    font[6 + 'A' * 2 + 1] = 0x80;

    GlyphBitmap* glyph = new GlyphBitmap();

    REQUIRE(fontGlyph(font, 'A', *glyph));
    CHECK(glyph->width == 8);
    CHECK(glyph->height == 2);
    CHECK(glyph->at(0, 0));
    CHECK(glyph->at(7, 1));
    CHECK(!glyph->at(1, 0));
    CHECK(!fontGlyph(std::span<const uint8_t>(font.data(), 4), 'A', *glyph));

    // A symbol in the file's order (the high bit the leftmost pixel): 3 x 2, its hot spot (1, 1).
    const std::array<uint8_t, 12> symbol = {3, 0, 2, 0, 1, 0, 1, 0, 1, 0, 0xA0, 0x40};
    int32_t hotX = 0;
    int32_t hotY = 0;

    REQUIRE(symbolGlyph(symbol, *glyph, hotX, hotY));
    CHECK(glyph->width == 3);
    CHECK(glyph->height == 2);
    CHECK(hotX == 1);
    CHECK(hotY == 1);
    CHECK(glyph->at(0, 0));
    CHECK(!glyph->at(1, 0));
    CHECK(glyph->at(2, 0));
    CHECK(glyph->at(1, 1));
    delete glyph;
}

TEST_CASE("glyph trace: a glyph's bitmap from a picture's pixels of one colour")
{
    Traced t;

    // 4 x 3, the colour 7 at (1, 0), (2, 1) and, transparent, (3, 1).
    const std::array<uint8_t, 12> pixels = {1, 7, 1, 1, 1, 1, 7, 7, 1, 1, 1, 1};
    std::array<uint8_t, 12> drawn{};

    drawn.fill(1);
    drawn[7] = 0;
    REQUIRE(colourGlyph(pixels, drawn, 4, 3, 1, -1, 5, 2, 7, *t.glyph));
    CHECK(t.glyph->width == 4);
    CHECK(t.glyph->height == 3);

    int32_t set = 0;

    for (int32_t y = 0; y < 3; ++y)
    {
        for (int32_t x = 0; x < 4; ++x)
        {
            set += t.glyph->at(x, y) ? 1 : 0;
        }
    }

    CHECK(set == 2);
    CHECK(t.glyph->at(0, 1)); // the picture's (1, 0)
    CHECK(t.glyph->at(1, 2)); // (2, 1)

    // An empty box; a box too large; fewer pixels than the picture's size.
    CHECK(colourGlyph(pixels, drawn, 4, 3, 2, 2, 2, 2, 7, *t.glyph));
    CHECK(t.glyph->width == 0);
    CHECK_FALSE(colourGlyph(pixels, drawn, 4, 3, 0, 0, GlyphBitmap::kMaxSide + 1, 1, 7, *t.glyph));
    CHECK_FALSE(colourGlyph(pixels, drawn, 4, 4, 0, 0, 1, 1, 7, *t.glyph));
}
