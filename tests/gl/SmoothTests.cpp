// Classic smooth's picture drawn through the GL layer (render/classic's SmoothRenderer, .claude/docs/render-classic.md
// "Classic smooth: the picture drawn"; the vertices without a context: tests/unit/render/SmoothPictureTests.cpp), on
// the hidden window's context and read back from its 640 x 480 target: a flat polygon on the pixels OpenGL's rule of
// the pixels' centres gives, the target kept from one picture to the next; the stipple by the shader anchored at the
// window's bottom left, every pixel; a patterned fill blended over the picture (within 1); a shaded polygon and the
// smoke's fan between their colours; a glyph's and a point's pixels exact; a line on its row.
#include <doctest/doctest.h>

#include "gl/GlTestContext.h"
#include "render/classic/SmoothPicture.h"
#include "render/classic/SmoothRenderer.h"

#include <array>
#include <memory>
#include <vector>

namespace classic = reborn::render::classic;
namespace data = reborn::data;
using classic::Corner;
using classic::Primitive;
using classic::PrimitiveKind;

namespace
{

struct Rgb
{
    int r = 0;
    int g = 0;
    int b = 0;
};

struct Drawn
{
    std::vector<classic::SmoothVertex> vertices = std::vector<classic::SmoothVertex>(65536);
    std::vector<classic::SmoothCommand> commands = std::vector<classic::SmoothCommand>(1024);
    std::vector<classic::SmoothDriver::PicturePoint> points = std::vector<classic::SmoothDriver::PicturePoint>(1024);
    std::vector<uint8_t> scratch = std::vector<uint8_t>(1024);
    std::vector<uint8_t> rgba = std::vector<uint8_t>(640 * 480 * 4);
    data::FramePalette palette{};
    classic::SmoothDriver driver;
    classic::SmoothPicture picture;
    classic::SmoothRenderer renderer;
    reborn::render::gl::Functions* f = nullptr;

    bool make()
    {
        f = glTestContext();

        if (f == nullptr)
        {
            return false;
        }

        for (size_t i = 0; i < palette.size(); ++i)
        {
            palette[i] =
                data::Rgb{static_cast<uint8_t>(i), static_cast<uint8_t>(255 - i), static_cast<uint8_t>((i * 7) & 0xFF)};
        }

        picture.setStorage(vertices, commands);
        driver.setStorage(points, scratch);
        picture.begin(palette, 0, driver);

        char log[1024] = {};
        const bool made = renderer.create(*f, log, sizeof log);

        INFO(log);

        return made;
    }

    ~Drawn()
    {
        renderer.destroy();
    }

    // The picture drawn over the target and read back.
    void draw()
    {
        renderer.draw(picture);
        REQUIRE(renderer.capture(rgba));
        picture.begin(palette, 0, driver);
    }

    // The pixel at x, y from the bottom left.
    Rgb at(int x, int y) const
    {
        const size_t i = (static_cast<size_t>(y) * 640 + static_cast<size_t>(x)) * 4;

        return Rgb{rgba[i], rgba[i + 1], rgba[i + 2]};
    }

    Rgb colour(int index) const
    {
        return Rgb{palette[static_cast<size_t>(index)].r, palette[static_cast<size_t>(index)].g,
                   palette[static_cast<size_t>(index)].b};
    }
};

bool same(const Rgb& a, const Rgb& b, int within = 0)
{
    auto close = [within](int p, int q) { return p - q <= within && q - p <= within; };

    return close(a.r, b.r) && close(a.g, b.g) && close(a.b, b.b);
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

// (-100, -50) .. (100, 50) of the object space: the pixels' centres inside are columns 220..420, rows 189..289 from
// the bottom (x 220.34 .. 420.66, y 189.39 .. 289.60 in the window).
constexpr std::array<Corner, 4> kSquare{Corner{-100, -50}, Corner{100, -50}, Corner{100, 50}, Corner{-100, 50}};

} // namespace

TEST_CASE("classic smooth GL: a flat polygon on OpenGL's pixels, the target kept from picture to picture")
{
    Drawn d;

    REQUIRE(d.make());
    d.picture.add(polygonOf(kSquare, 40));
    d.draw();

    const Rgb inside = d.colour(40);

    CHECK(same(d.at(220, 189), inside));
    CHECK(same(d.at(420, 289), inside));
    CHECK(same(d.at(320, 240), inside));
    CHECK(same(d.at(219, 240), Rgb{}));
    CHECK(same(d.at(421, 240), Rgb{}));
    CHECK(same(d.at(320, 188), Rgb{}));
    CHECK(same(d.at(320, 290), Rgb{}));

    size_t count = 0;

    for (int y = 0; y < 480; ++y)
    {
        for (int x = 0; x < 640; ++x)
        {
            count += same(d.at(x, y), inside) ? 1 : 0;
        }
    }

    CHECK(count == 201 * 101);

    // Nothing drawn: the target as it was (the original never clears its window).
    d.draw();
    CHECK(same(d.at(320, 240), inside));
}

TEST_CASE("classic smooth GL: the stipple of fill 6 anchored at the window's bottom left, every pixel")
{
    Drawn d;

    REQUIRE(d.make());

    const uint64_t pattern = 0x8040201008040201ull; // a diagonal, row r's bit r from the right

    d.picture.add(polygonOf(kSquare, 50, 6, pattern));
    d.draw();

    size_t wrong = 0;

    for (int y = 189; y <= 289; ++y)
    {
        for (int x = 220; x <= 420; ++x)
        {
            const uint8_t row = static_cast<uint8_t>(pattern >> (8 * (y % 8)));
            const bool set = ((row >> (7 - x % 8)) & 1u) != 0;

            wrong += same(d.at(x, y), set ? d.colour(50) : Rgb{}) ? 0 : 1;
        }
    }

    CHECK(wrong == 0);
}

TEST_CASE("classic smooth GL: a patterned fill blended by its pattern's share over the picture")
{
    Drawn d;

    REQUIRE(d.make());
    d.picture.add(polygonOf(kSquare, 200));
    d.picture.add(polygonOf(kSquare, 20, 1, 0x00FF)); // 8 bits: alpha 136
    d.draw();

    const Rgb under = d.colour(200);
    const Rgb over = d.colour(20);
    const auto mix = [](int a, int b) { return (a * 136 + b * (255 - 136) + 127) / 255; };

    CHECK(same(d.at(320, 240), Rgb{mix(over.r, under.r), mix(over.g, under.g), mix(over.b, under.b)}, 1));
}

TEST_CASE("classic smooth GL: a shaded polygon between its corners' colours, the smoke's fan opaque at its middle")
{
    Drawn d;

    REQUIRE(d.make());

    const std::array<Corner, 4> wide{Corner{-200, -100}, Corner{200, -100}, Corner{200, 100}, Corner{-200, 100}};
    const std::array<uint8_t, 4> colours{0, 0, 200, 200}; // entries 10 and 210: the top and the bottom
    Primitive shaded = polygonOf(wide, 40);

    shaded.kind = PrimitiveKind::SmoothPolygon;
    shaded.colours = colours;
    d.picture.add(shaded);
    d.draw();

    const Rgb top = d.colour(10);
    const Rgb bottom = d.colour(210);

    CHECK(same(d.at(320, 339), top, 3));    // the top row of the polygon (y -100: 339.71 in the window)
    CHECK(same(d.at(320, 139), bottom, 3)); // its bottom row (y 100: 139.29)

    const Rgb middle = d.at(320, 239);

    CHECK(same(middle, Rgb{(top.r + bottom.r) / 2, (top.g + bottom.g) / 2, (top.b + bottom.b) / 2}, 3));

    // The fan: its colour at the middle, black (the target's) at the outline.
    Drawn s;

    REQUIRE(s.make());

    Primitive smoke = polygonOf(kSquare, 90);

    smoke.kind = PrimitiveKind::SmokePolygon;
    s.picture.add(smoke);
    s.draw();
    CHECK(same(s.at(320, 239), s.colour(90), 4));
    CHECK(same(s.at(221, 190), Rgb{}, 8));

    const Rgb half = s.at(270, 239); // halfway to the side: about half the colour

    CHECK(half.r * 2 <= s.colour(90).r + 8);
    CHECK(half.g * 2 >= s.colour(90).g - 8);
}

TEST_CASE("classic smooth GL: a glyph's and a point's pixels exact, a line on its row")
{
    Drawn d;

    REQUIRE(d.make());

    std::array<uint8_t, 12> symbol{3, 0, 2, 0, 0, 0, 0, 0, 1, 0, 0xA0, 0x40};
    Primitive glyph;

    glyph.kind = PrimitiveKind::Symbol;
    glyph.centreX = 320;
    glyph.centreY = 240;
    glyph.colour = 60;
    glyph.width = 3;
    glyph.height = 2;
    glyph.rowBytes = 1;
    glyph.bytes = symbol;
    d.picture.add(glyph);

    Primitive point;

    point.kind = PrimitiveKind::Point;
    point.centreX = 320;
    point.centreY = 240;
    point.colour = 70;
    point.x = 100;
    point.y = 100;
    d.picture.add(point);

    Primitive line;

    line.kind = PrimitiveKind::Line;
    line.centreX = 320;
    line.centreY = 240;
    line.colour = 80;
    line.x = -100;
    line.y = -100;
    line.x2 = 100;
    line.y2 = -100;
    d.picture.add(line);
    d.draw();

    // The glyph from (320, 239) down: the top row's pixels 320 and 322, the next row's 321.
    CHECK(same(d.at(320, 239), d.colour(60)));
    CHECK(same(d.at(321, 239), Rgb{}));
    CHECK(same(d.at(322, 239), d.colour(60)));
    CHECK(same(d.at(321, 238), d.colour(60)));
    CHECK(same(d.at(320, 238), Rgb{}));

    // The point (100, 100): (420.66, 139.28) in the window, its 2 x 2 pixels around (421, 139).
    for (const auto& [x, y] : std::array<std::array<int, 2>, 4>{{{420, 138}, {421, 138}, {420, 139}, {421, 139}}})
    {
        CHECK(same(d.at(x, y), d.colour(70)));
    }

    CHECK(same(d.at(419, 139), Rgb{}));
    CHECK(same(d.at(422, 139), Rgb{}));
    CHECK(same(d.at(420, 140), Rgb{}));

    // The line at y -100: 339.71 in the window, on row 339.
    CHECK(same(d.at(320, 339), d.colour(80)));
    CHECK(same(d.at(320, 338), Rgb{}));
    CHECK(same(d.at(320, 340), Rgb{}));
}
