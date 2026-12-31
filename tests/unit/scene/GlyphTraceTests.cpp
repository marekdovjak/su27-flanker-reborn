// The overlay's glyphs traced into outlines (scene's GlyphTrace, .claude/docs/pictures.md "The glyphs traced") on
// glyphs the tests draw: an area's outline, a line's pixels, a closed line, a lone pixel, each outline within a pixel
// of its bitmap; a glyph's bitmap from a converted font, from a symbol and from
// a picture's pixels of one colour. Every platform. The game's own glyphs:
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
