// render/classic's SmoothPicture (src/render/classic/SmoothPicture.h, .claude/docs/render-classic.md "Classic smooth:
// the picture drawn"): the original's projection, the colours past the palette, the stipple's texels; each call of the
// smooth driver made into vertices and draws (a polygon flat, blended, stippled, shaded, the smoke's fan, lines, a
// polyline, points of both sizes, a span, a glyph and a prepared one, a text and its band, a picture of runs as its
// points latched at its first drawing), the draws merged, the calls counted, a full storage; every platform. The
// storage lives on the heap of the case (Symbian's unit program keeps its statics small: build.md "Traps").
#include "render/classic/SmoothPicture.h"

#include "render/classic/Rasteriser.h"
#include "unit/Test.h"

#include <array>
#include <cstdint>
#include <span>

using namespace reborn::render::classic;
using reborn::data::FramePalette;
using reborn::data::Rgb;

namespace
{
struct Storage
{
    std::array<SmoothVertex, 8192> vertices{};
    std::array<SmoothCommand, 256> commands{};
    std::array<SmoothDriver::PicturePoint, 1024> points{};
    std::array<uint8_t, 1024> scratch{};
    FramePalette palette{};
    SmoothDriver driver;
    SmoothPicture picture;

    Storage()
    {
        for (size_t i = 0; i < palette.size(); ++i)
        {
            palette[i] = Rgb{static_cast<uint8_t>(i), static_cast<uint8_t>(255 - i), static_cast<uint8_t>(i / 2)};
        }

        picture.setStorage(vertices, commands);
        driver.setStorage(points, scratch);
        picture.begin(palette, 0, driver);
    }
};

reborn::test::Owned<Storage> storage()
{
    return reborn::test::Owned<Storage>();
}

bool about(float a, float b)
{
    return a - b < 0.001f && b - a < 0.001f;
}

Primitive polygonOf(std::span<const Corner> corners, uint8_t colour, uint8_t fill = 0, uint64_t pattern = 0)
{
    Primitive p;

    p.kind = PrimitiveKind::Polygon;
    p.centreX = 320;
    p.centreY = 240;
    p.colour = colour;
    p.fill = fill;
    p.pattern = pattern;
    p.points = corners;

    return p;
}

// The pixels the triangles of a picture cover, counted by their rectangles (the bitmaps' and points' quads only).
struct Covered
{
    int32_t left = 0;
    int32_t bottom = 0;
    int32_t right = 0; // past the last
    int32_t top = 0;
};

Covered rectangleAt(std::span<const SmoothVertex> v, size_t first)
{
    Covered c;

    c.left = static_cast<int32_t>(v[first].x);
    c.bottom = static_cast<int32_t>(v[first].y);
    c.right = static_cast<int32_t>(v[first + 2].x);
    c.top = static_cast<int32_t>(v[first + 2].y);

    return c;
}
} // namespace

TEST_CASE("classic smooth: the original's projection of its 640 x 480 window")
{
    CHECK(about(smoothWindowX(-320.0f), 0.0f));
    CHECK(about(smoothWindowX(319.0f), 640.0f));
    CHECK(about(smoothWindowX(0.0f), 320.0f * 640.0f / 639.0f));
    CHECK(about(smoothWindowY(-240.0f), 480.0f)); // the top row's top edge
    CHECK(about(smoothWindowY(239.0f), 0.0f));
    CHECK(about(smoothWindowY(0.0f), 239.0f * 480.0f / 479.0f));
}

TEST_CASE("classic smooth: the entries past the palette and the stipple's texels")
{
    FramePalette palette{};

    palette[255] = Rgb{1, 2, 3};
    CHECK(smoothEntry(palette, 255) == Rgb{1, 2, 3});
    CHECK(smoothEntry(palette, 256) == Rgb{0, 0, 0});
    CHECK(smoothEntry(palette, 257) == Rgb{0, 3, 0}); // the clear palette's head
    CHECK(smoothEntry(palette, 265) == Rgb{0, 0, 0});

    // The pattern's first byte the cell's bottom row, its bit 7 the left pixel.
    const std::array<uint8_t, 64> texels = smoothStippleTexels(0x0100000000000080ull);

    CHECK(texels[0] == 255);
    CHECK(texels[1] == 0);
    CHECK(texels[7 * 8 + 7] == 255);
    CHECK(texels[7 * 8 + 6] == 0);

    size_t set = 0;

    for (const uint8_t texel : texels)
    {
        set += texel != 0 ? 1 : 0;
    }

    CHECK(set == 2);
}

TEST_CASE("classic smooth: a polygon flat, blended and stippled as a fan, its draws merged")
{
    reborn::test::Owned<Storage> s = storage();
    const std::array<Corner, 4> square{Corner{-100, -50}, Corner{100, -50}, Corner{100, 50}, Corner{-100, 50}};

    s->picture.add(polygonOf(square, 40));
    s->picture.add(polygonOf(square, 41));
    REQUIRE(s->picture.commands().size() == 1); // one state: merged

    const SmoothCommand first = s->picture.commands()[0];

    CHECK(first.draw == SmoothDraw::Triangles);
    CHECK_FALSE(first.blend);
    CHECK_FALSE(first.stipple);
    CHECK(first.count == 12);

    const std::span<const SmoothVertex> v = s->picture.vertices();

    CHECK(about(v[0].x, smoothWindowX(-100.0f)));
    CHECK(about(v[0].y, smoothWindowY(-50.0f)));
    CHECK(about(v[1].x, smoothWindowX(100.0f)));
    CHECK(about(v[5].y, smoothWindowY(50.0f)));

    // GetColour's entry: the frame index itself for a colour at or above the base.
    CHECK(v[0].r == 40);
    CHECK(v[0].a == 255);
    CHECK(v[6].r == 41);

    // A patterned fill blended: the alpha 17 a set bit of the pattern's first two bytes.
    s->picture.add(polygonOf(square, 42, 1, 0xFFFF'FFFF'FFFF'0F01ull));
    REQUIRE(s->picture.commands().size() == 2);
    CHECK(s->picture.commands()[1].blend);
    CHECK(s->picture.vertices()[12].a == 5 * 17);

    // Fill 6 stippled by its pattern. A new pattern does not move the place remembered as current: the first again
    // is found at that place and drawn with the second's stipple (the original's slip), merged with it.
    s->picture.add(polygonOf(square, 43, 6, 0x1111));
    s->picture.add(polygonOf(square, 43, 6, 0x2222));
    s->picture.add(polygonOf(square, 43, 6, 0x1111));
    REQUIRE(s->picture.commands().size() == 4);
    CHECK(s->picture.commands()[2].stipple);
    CHECK(s->picture.commands()[2].pattern == 0x1111);
    CHECK(s->picture.commands()[3].pattern == 0x2222);
    CHECK(s->picture.commands()[3].count == 12);
    CHECK(s->picture.drawn() == 6);

    // A colour below the base reads past the palette (the clear palette's black).
    s->picture.add(polygonOf(square, 7));
    CHECK(s->picture.vertices().back().r == 0);
    CHECK(s->picture.vertices().back().g == 0);
}

TEST_CASE("classic smooth: the first corner on its neighbours' line left out, a polygon beyond one side skipped")
{
    reborn::test::Owned<Storage> s = storage();

    // The first corner between the last and the second on one column: three corners drawn, one triangle.
    const std::array<Corner, 4> column{Corner{0, 0}, Corner{0, -20}, Corner{30, 0}, Corner{0, 20}};

    s->picture.add(polygonOf(column, 40));
    CHECK(s->picture.vertices().size() == 3);
    CHECK(about(s->picture.vertices()[0].y, smoothWindowY(-20.0f)));

    // Every corner below the window's middle by more than 240: nothing, not counted.
    const std::array<Corner, 3> below{Corner{0, 241}, Corner{10, 300}, Corner{-10, 250}};

    s->picture.add(polygonOf(below, 40));
    CHECK(s->picture.vertices().size() == 3);
    CHECK(s->picture.drawn() == 1);

    // A view centre moved down only: the polygon not moved (the original's slip), its line moved.
    Primitive moved = polygonOf(column, 40);

    moved.centreY = 231;
    s->picture.add(moved);
    CHECK(about(s->picture.vertices()[3].y, smoothWindowY(-20.0f)));

    Primitive line;

    line.kind = PrimitiveKind::Line;
    line.centreX = 320;
    line.centreY = 231;
    line.colour = 50;
    line.x = -10;
    line.y = 5;
    line.x2 = 10;
    line.y2 = 5;
    s->picture.add(line);
    REQUIRE(s->picture.commands().back().draw == SmoothDraw::Lines);
    CHECK(about(s->picture.vertices().back().y, smoothWindowY(-4.0f)));
    CHECK(about(s->picture.vertices().back().x, smoothWindowX(10.0f)));
}

TEST_CASE("classic smooth: a shaded polygon's corners in their colours, the smoke's fan from its box's centre")
{
    reborn::test::Owned<Storage> s = storage();
    const std::array<Corner, 3> triangle{Corner{-10, -10}, Corner{10, -10}, Corner{0, 10}};
    const std::array<uint8_t, 3> colours{30, 31, 32};
    Primitive shaded = polygonOf(triangle, 40);

    shaded.kind = PrimitiveKind::SmoothPolygon;
    shaded.colours = colours;
    s->picture.add(shaded);
    REQUIRE(s->picture.vertices().size() == 3);
    CHECK(s->picture.vertices()[0].r == 40); // 30 + the base
    CHECK(s->picture.vertices()[1].r == 41);
    CHECK(s->picture.vertices()[2].r == 42);
    CHECK_FALSE(s->picture.commands()[0].blend);

    const std::array<Corner, 4> puff{Corner{-11, -4}, Corner{9, -4}, Corner{9, 6}, Corner{-11, 6}};
    Primitive smoke = polygonOf(puff, 60);

    smoke.kind = PrimitiveKind::SmokePolygon;
    s->picture.add(smoke);
    REQUIRE(s->picture.commands().size() == 2);
    CHECK(s->picture.commands()[1].blend);
    CHECK(s->picture.commands()[1].count == 12); // a triangle a corner, back to the first

    const std::span<const SmoothVertex> v = s->picture.vertices().subspan(3);

    CHECK(about(v[0].x, smoothWindowX(-1.0f))); // (-11 + 9) / 2
    CHECK(about(v[0].y, smoothWindowY(1.0f)));  // (-4 + 6) / 2
    CHECK(v[0].a == 255);
    CHECK(v[1].a == 0);
    CHECK(v[2].a == 0);
    CHECK(about(v[11].x, smoothWindowX(-11.0f))); // the last triangle ends at the first corner
    CHECK(s->picture.drawn() == 2);
}

TEST_CASE("classic smooth: a polyline open, points of 2 pixels, markers and a span of 1, in whole pixels")
{
    reborn::test::Owned<Storage> s = storage();
    const std::array<Corner, 3> path{Corner{0, 0}, Corner{20, 0}, Corner{20, 20}};
    Primitive polyline;

    polyline.kind = PrimitiveKind::Polyline;
    polyline.centreX = 320;
    polyline.centreY = 240;
    polyline.colour = 45;
    polyline.points = path;
    polyline.closed = 1;
    s->picture.add(polyline);
    REQUIRE(s->picture.commands().size() == 1);
    CHECK(s->picture.commands()[0].draw == SmoothDraw::Lines);
    CHECK(s->picture.commands()[0].count == 4); // open: two lines

    Primitive point;

    point.kind = PrimitiveKind::Point;
    point.centreX = 320;
    point.centreY = 240;
    point.colour = 45;
    point.x = 0;
    point.y = 0;
    s->picture.add(point);

    // (0, 0) projects to (320.5008, 239.499): a 2-pixel point around the nearest corner (321, 239), columns 320 and
    // 321, rows 238 and 239 from the bottom.
    const Covered two = rectangleAt(s->picture.vertices(), 4);

    CHECK(two.left == 320);
    CHECK(two.right == 322);
    CHECK(two.bottom == 238);
    CHECK(two.top == 240);

    Primitive marker = point;

    marker.kind = PrimitiveKind::Marker;
    marker.colour = 5; // taken as an engine colour: entry 15
    s->picture.add(marker);

    const Covered one = rectangleAt(s->picture.vertices(), 10);

    CHECK(one.left == 320);
    CHECK(one.right == 321);
    CHECK(one.bottom == 239);
    CHECK(one.top == 240);
    CHECK(s->picture.vertices()[10].r == 15);

    Primitive span = marker;

    span.kind = PrimitiveKind::Pixel;
    span.centreX = 100; // a span is placed as given
    s->picture.add(span);
    CHECK(rectangleAt(s->picture.vertices(), 16).left == 320);

    // Outside the volume: nothing.
    span.x = 400;
    s->picture.add(span);
    CHECK(s->picture.vertices().size() == 22);
    CHECK(s->picture.drawn() == 5);
}

TEST_CASE("classic smooth: a glyph's bitmap from the symbol's own bits, prepared or not; lost outside the volume")
{
    reborn::test::Owned<Storage> s = storage();

    // A symbol 3 wide, 2 high, its hot spot (1, 0): rows 0b101 and 0b010 (the file's bits, the most significant left).
    std::array<uint8_t, 12> symbol{3, 0, 2, 0, 1, 0, 0, 0, 1, 0, 0xA0, 0x40};
    Primitive glyph;

    glyph.kind = PrimitiveKind::Symbol;
    glyph.centreX = 320;
    glyph.centreY = 240;
    glyph.colour = 50;
    glyph.x = 1;
    glyph.y = 0;
    glyph.width = 3;
    glyph.height = 2;
    glyph.hotX = 1;
    glyph.rowBytes = 1;
    glyph.bytes = symbol;
    s->picture.add(glyph);

    // The raster position (0, 0): (320.5, 239.5); the top row on row 239 from the bottom: pixels 320 and 322, then
    // 321 on row 238.
    REQUIRE(s->picture.vertices().size() == 18);

    const Covered a = rectangleAt(s->picture.vertices(), 0);
    const Covered b = rectangleAt(s->picture.vertices(), 6);
    const Covered c = rectangleAt(s->picture.vertices(), 12);

    CHECK((a.left == 320 && a.right == 321 && a.bottom == 239));
    CHECK((b.left == 322 && b.right == 323 && b.bottom == 239));
    CHECK((c.left == 321 && c.right == 322 && c.bottom == 238));
    CHECK(s->picture.vertices()[0].r == 50);

    // Prepared by the software routine (bits reversed, height's bit 15): the same pixels.
    std::array<uint8_t, 12> prepared = symbol;

    prepared[3] = 0x80;
    prepared[10] = 0x05;
    prepared[11] = 0x02;
    glyph.bytes = prepared;
    s->picture.add(glyph);
    REQUIRE(s->picture.vertices().size() == 36);

    for (size_t i = 0; i < 18; ++i)
    {
        CHECK(s->picture.vertices()[18 + i].x == s->picture.vertices()[i].x);
        CHECK(s->picture.vertices()[18 + i].y == s->picture.vertices()[i].y);
    }

    // The raster position past the window's right: lost, still counted.
    glyph.x = 330;
    s->picture.add(glyph);
    CHECK(s->picture.vertices().size() == 36);
    CHECK(s->picture.drawn() == 3);
}

TEST_CASE("classic smooth: a text's glyphs from its font, the grey band under a long one, none in the map's camera")
{
    reborn::test::Owned<Storage> s = storage();

    // A font of the drawing form, 8 x 2: glyph 'A' rows 0x01 (its left pixel, the least significant bit first) and
    // 0x80 (its right pixel).
    std::array<uint8_t, 6 + 256 * 2> font{};

    font[0] = 1;
    font[2] = 8;
    font[4] = 2;
    font[6 + 'A' * 2] = 0x01;
    font[6 + 'A' * 2 + 1] = 0x80;

    reborn::scene::OverlayItem item;

    item.kind = reborn::scene::OverlayKind::Text;
    item.state.centreX = 320;
    item.state.centreY = 240;
    item.state.colour = 60;
    item.state.fontBytes = font;
    item.x1 = 0;
    item.y1 = 0;
    item.text[0] = 'A';
    item.text[1] = 'A';
    item.count = 1; // the count is not read: its length to its end
    s->picture.overlayItem(item);
    REQUIRE(s->picture.vertices().size() == 24);

    const Covered first = rectangleAt(s->picture.vertices(), 0);

    CHECK((first.left == 320 && first.bottom == 239));
    CHECK(rectangleAt(s->picture.vertices(), 6).left == 327);
    CHECK(rectangleAt(s->picture.vertices(), 6).bottom == 238);
    CHECK(rectangleAt(s->picture.vertices(), 12).left == 328); // the second glyph 8 pixels on
    CHECK(s->picture.drawn() == 0);                            // a text is not counted

    // Eleven characters: the band first, blended.
    for (size_t i = 0; i < 11; ++i)
    {
        item.text[i] = 'B';
    }

    s->picture.overlayItem(item);
    REQUIRE(s->picture.commands().size() == 2); // the glyphs of 'B' are empty
    CHECK(s->picture.commands()[1].blend);
    CHECK(s->picture.commands()[1].count == 6);
    CHECK(s->picture.vertices()[24].r == 204);
    CHECK(s->picture.vertices()[24].a == 77);
    CHECK(about(s->picture.vertices()[24].y, smoothWindowY(239.0f)));
    CHECK(about(s->picture.vertices()[26].y, smoothWindowY(221.0f)));
    s->picture.begin(s->palette, 0x8000, s->driver);
    s->picture.overlayItem(item);
    CHECK(s->picture.vertices().empty());
}

TEST_CASE("classic smooth: a picture of runs as points of the palette at its first drawing, kept so")
{
    reborn::test::Owned<Storage> s = storage();

    // A form 2 picture 3 x 1, its hot spot (1, 0), one colour (index 0 -> 70), a run of two pixels after a gap of one.
    std::array<uint8_t, 34> picture{0x49, 0x02, 3, 0, 1, 0, 1, 0, 0, 0, 1, 0, 0, 0, 0, 0};

    // The colours: none mapped (the picture's own indices are frame indices here); the rows' offsets and the size.
    picture[10] = 0;

    // Offsets from the picture's start: row 0 at 20, the size 34.
    picture[12] = 20;
    picture[16] = 28;

    // Row 0: one run, a gap of 1, a length of 2, the pixels 70 and 0x0D (left out).
    picture[20] = 1;
    picture[22] = 1;
    picture[24] = 2;
    picture[26] = 70;
    picture[27] = 0x0D;

    Primitive p;

    p.kind = PrimitiveKind::Picture;
    p.centreX = 320;
    p.centreY = 240;
    p.head = 0x0249;
    p.bytes = std::span<const uint8_t>(picture.data(), 28);
    s->picture.add(p);
    s->palette[70] = Rgb{9, 8, 7};
    s->picture.begin(s->palette, 0, s->driver);
    s->picture.add(p);

    // The pixel at the picture's column 1 (its hot spot's): (0, 0) -> the pixel (320, 239), the colour as the first
    // drawing read it (index 70 then: 70, 185, 35).
    REQUIRE(s->picture.vertices().size() == 6);

    const Covered at = rectangleAt(s->picture.vertices(), 0);

    CHECK((at.left == 320 && at.bottom == 239));
    CHECK(s->picture.vertices()[0].r == 70);
    CHECK(s->picture.vertices()[0].g == 185);
    CHECK(s->picture.drawn() == 0);
}

TEST_CASE("classic smooth: a picture's room full leaves the rest out")
{
    reborn::test::Owned<Storage> s = storage();
    std::array<SmoothVertex, 4> few{};
    std::array<SmoothCommand, 4> commands{};

    s->picture.setStorage(few, commands);
    s->picture.begin(s->palette, 0, s->driver);

    const std::array<Corner, 3> triangle{Corner{-10, -10}, Corner{10, -10}, Corner{0, 10}};

    s->picture.add(polygonOf(triangle, 40));
    CHECK_FALSE(s->picture.full());
    s->picture.add(polygonOf(triangle, 40));
    CHECK(s->picture.full());
    CHECK(s->picture.vertices().size() == 3);
}
