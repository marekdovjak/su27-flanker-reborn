// render/classic's rasteriser on small frames made by the test, every platform: the pixels of each kind of
// primitive where the original's rules decide them, and what it drops. Against the original's own routines:
// tests/unit/fsimcode/RasteriserOriginalTests.cpp (Windows x86, with the game).
#include "render/classic/Rasteriser.h"

#include "unit/Test.h"

#include <array>
#include <cstdint>

using namespace reborn::render::classic;

namespace
{
constexpr uint16_t kWidth = 16;
constexpr uint16_t kHeight = 12;

struct Canvas
{
    alignas(4) std::array<uint8_t, kWidth * kHeight> frame{};
    Rasteriser r;

    Canvas()
    {
        r.setTarget({frame.data(), static_cast<uint32_t>(frame.size()), kWidth});
        r.setClipRect({0, 0, kWidth - 1, kHeight - 1});
        r.setColour(9);
        r.setColour2(5);
    }

    uint8_t at(int x, int y) const
    {
        return frame[static_cast<size_t>(y * kWidth + x)];
    }

    int count(uint8_t value) const
    {
        int n = 0;

        for (const uint8_t pixel : frame)
        {
            n += pixel == value ? 1 : 0;
        }

        return n;
    }
};

void countLog(void* context, std::string_view)
{
    ++*static_cast<int*>(context);
}
} // namespace

TEST_CASE("rasteriser: pixels inside the clip rectangle, moved by the view centre")
{
    Canvas c;

    c.r.setViewCentre(2, 1);
    c.r.setClipRect({0, 0, 10, 10});
    c.r.pixel(3, 2, 7);
    c.r.pixel(9, 0, 7); // x 11: right of the clip rectangle
    CHECK(c.at(5, 3) == 7);
    CHECK(c.count(7) == 1);
    CHECK(c.r.readPixel(3, 2) == 7);

    // Outside the clip rectangle the register as it is: x's high half and the target's x.
    CHECK(c.r.readPixel(0x10009, 0) == 0x1000Bu);
}

TEST_CASE("rasteriser: lines with both ends, flat, steep and clipped")
{
    Canvas c;

    c.r.line(5, 1, 2, 1); // a row, either way round
    CHECK(c.at(2, 1) == 9);
    CHECK(c.at(5, 1) == 9);
    CHECK(c.count(9) == 4);

    Canvas flat;

    flat.r.line(0, 0, 4, 2);

    const int expected[5][2] = {{0, 0}, {1, 0}, {2, 1}, {3, 1}, {4, 2}};

    for (const auto& p : expected)
    {
        CHECK(flat.at(p[0], p[1]) == 9);
    }

    CHECK(flat.count(9) == 5);

    Canvas steep;

    steep.r.line(4, 2, 3, 6); // drawn from the upper end down
    CHECK(steep.at(4, 2) == 9);
    CHECK(steep.at(3, 6) == 9);
    CHECK(steep.count(9) == 5);

    Canvas clipped;

    clipped.r.setClipRect({0, 0, 5, 11});
    clipped.r.lineClipped(-10, 2, 10, 2);
    CHECK(clipped.at(0, 2) == 9);
    CHECK(clipped.at(5, 2) == 9);
    CHECK(clipped.count(9) == 6);
}

TEST_CASE("rasteriser: thick lines and polylines")
{
    Canvas c;

    c.r.thickLine(1, 1, 6, 1, 3); // flat: the lines beside it a row down and up
    CHECK(c.count(9) == 18);
    CHECK(c.at(1, 0) == 9);
    CHECK(c.at(6, 2) == 9);

    Canvas p;
    const std::array<Corner, 3> points = {Corner{1, 1}, Corner{5, 1}, Corner{5, 4}};

    p.r.polyline(3, points, 1); // closed: back to the first
    CHECK(p.at(1, 1) == 9);
    CHECK(p.at(5, 4) == 9);
    CHECK(p.at(3, 2) == 9);
}

TEST_CASE("rasteriser: a solid polygon covers its corners' rows and columns")
{
    Canvas c;

    c.r.rectangle(1, 1, 4, 3);
    CHECK(c.count(9) == 12);
    CHECK(c.at(1, 1) == 9);
    CHECK(c.at(4, 3) == 9);
    CHECK(c.at(5, 3) == 0);

    Canvas flat;

    flat.r.rectangle(1, 1, 4, 1); // no edge but rows: nothing
    CHECK(flat.count(9) == 0);
    CHECK(flat.r.fillModeWord() == 0x200);

    Canvas clipped;

    clipped.r.setClipRect({2, 2, 3, 3});

    const std::array<Corner, 3> triangle = {Corner{-20, -20}, Corner{30, 0}, Corner{0, 30}};

    clipped.r.polygon(3, triangle);
    CHECK(clipped.count(9) == 4);
}

TEST_CASE("rasteriser: the fill modes")
{
    const uint8_t pattern[8] = {0x05, 0x0A, 0x0F, 0x00, 0x01, 0x02, 0x04, 0x08};

    Canvas four;

    four.r.setFillMode(static_cast<uint8_t>(FillMode::Pattern4));
    four.r.setPattern(pattern);
    four.r.rectangle(0, 0, 7, 1);
    CHECK(four.at(0, 0) == 9);
    CHECK(four.at(1, 0) == 5);
    CHECK(four.at(2, 0) == 9);
    CHECK(four.at(4, 0) == 9); // the columns follow the address
    CHECK(four.at(0, 1) == 5);
    CHECK(four.at(1, 1) == 9);

    Canvas clear;

    clear.frame.fill(3);
    clear.r.setFillMode(static_cast<uint8_t>(FillMode::Pattern4Clear));
    clear.r.setPattern(pattern);
    clear.r.rectangle(0, 0, 7, 1);
    CHECK(clear.at(0, 0) == 9);
    CHECK(clear.at(1, 0) == 3);

    Canvas recolour;

    for (int x = 0; x < 8; ++x)
    {
        recolour.frame[static_cast<size_t>(x)] = (x & 1) != 0 ? uint8_t{5} : uint8_t{6};
    }

    recolour.r.setFillMode(static_cast<uint8_t>(FillMode::Recolour));
    recolour.r.rectangle(0, 0, 7, 1);
    CHECK(recolour.at(0, 0) == 6);
    CHECK(recolour.at(1, 0) == 9);
    CHECK(recolour.at(0, 1) == 0);

    Canvas eight;

    eight.r.setFillMode(static_cast<uint8_t>(FillMode::Pattern8));
    eight.r.setPattern(pattern);
    eight.r.rectangle(0, 4, 7, 5);
    CHECK(eight.at(0, 4) == 9); // row 4: bit 0
    CHECK(eight.at(1, 4) == 5);
    CHECK(eight.at(1, 5) == 9); // row 5: bit 1

    Canvas eightClear;

    eightClear.frame.fill(3);
    eightClear.r.setFillMode(static_cast<uint8_t>(FillMode::Pattern8Clear));
    eightClear.r.setPattern(pattern);
    eightClear.r.rectangle(0, 4, 7, 5);
    CHECK(eightClear.at(0, 4) == 9);
    CHECK(eightClear.at(1, 4) == 3);

    Canvas solid;

    solid.r.setFillMode(6); // OpenGL's stipple: the software driver fills it solid
    solid.r.rectangle(0, 0, 1, 1);
    CHECK(solid.count(9) == 4);
    CHECK(solid.r.fillModeWord() == 0x206);
}

TEST_CASE("rasteriser: a symbol prepared on its first drawing, points and markers")
{
    // 8 x 2, hot spot (1, 0), a byte a row; unprepared, the leftmost pixel is the high bit.
    std::array<uint8_t, 12> symbol = {8, 0, 2, 0, 1, 0, 0, 0, 1, 0, 0x80, 0x01};
    Canvas c;

    c.r.symbol(symbol, 3, 2);
    CHECK(c.at(2, 2) == 9);
    CHECK(c.at(9, 3) == 9);
    CHECK(c.count(9) == 2);
    CHECK(symbol[3] == 0x80); // prepared
    CHECK(symbol[10] == 0x01);

    Canvas again;

    again.r.symbol(symbol, 3, 2); // the same pixels from the prepared bits
    CHECK(again.at(2, 2) == 9);
    CHECK(again.at(9, 3) == 9);

    Canvas xored;

    xored.frame.fill(0x0F);
    xored.r.setBitmapMode(static_cast<uint16_t>(BitmapMode::Xor));
    xored.r.symbol(symbol, 3, 2);
    CHECK(xored.at(2, 2) == (0x0F ^ 9));

    Canvas points;
    const std::array<Corner, 2> at = {Corner{1, 0}, Corner{1, 5}};

    points.r.points(2, at, symbol);
    CHECK(points.count(9) == 4);
    points.r.markers(2, at, 4);
    CHECK(points.at(1, 5) == 4);
}

TEST_CASE("rasteriser: text in a font, clipped")
{
    // A converted font 8 x 2: glyph 'A' with a row of its outer pixels and one of its middle ones.
    std::array<uint8_t, 6 + 256 * 2> font{};

    font[0] = 1;
    font[2] = 8;
    font[4] = 2;
    font[6 + 'A' * 2] = 0x81;
    font[6 + 'A' * 2 + 1] = 0x18;

    const std::array<uint8_t, 3> text = {'A', 'A', 0};
    Canvas c;

    c.r.setFont(font);
    c.r.text(0, 1, text, 2);
    CHECK(c.at(0, 1) == 9);
    CHECK(c.at(7, 1) == 9);
    CHECK(c.at(3, 2) == 9);
    CHECK(c.at(8, 1) == 9);
    CHECK(c.count(9) == 8);

    Canvas box;

    box.r.setFont(font);
    box.r.setClipRect({0, 0, 9, 11});
    box.r.textBox(0, 0, text, 0); // up to the 0; the second glyph cut at the clip rectangle
    CHECK(box.at(8, 0) == 9);
    CHECK(box.at(15, 0) == 0);
    CHECK(box.count(9) == 5);
}

TEST_CASE("rasteriser: pictures of forms 1 and 2")
{
    // Form 1, 2 x 2, hot spot (0, 0), no colours.
    const std::array<uint8_t, 16> whole = {0x49, 1, 2, 0, 2, 0, 0, 0, 0, 0, 0, 0, 1, 2, 3, 4};
    Canvas c;

    c.r.picture(whole, 3, 4);
    CHECK(c.at(3, 4) == 1);
    CHECK(c.at(4, 4) == 2);
    CHECK(c.at(3, 5) == 3);
    CHECK(c.at(4, 5) == 4);

    // Form 2, 4 x 1: a gap of 1, then 2 pixels.
    const std::array<uint8_t, 30> runs = {0x49, 2,  4, 0, 1, 0, 0, 0, 0, 0, 0, 0, 20, 0, 0,
                                          0,    30, 0, 0, 0, 1, 0, 1, 0, 2, 0, 7, 8,  0, 0};
    Canvas r;

    r.frame.fill(1);
    r.r.picture(runs, 2, 2);
    CHECK(r.at(2, 2) == 1); // the gap: transparent
    CHECK(r.at(3, 2) == 7);
    CHECK(r.at(4, 2) == 8);
    CHECK(r.at(5, 2) == 1);
}

TEST_CASE("rasteriser: the clip rectangle narrowed")
{
    Canvas c;

    c.r.setViewCentre(1, 1);
    CHECK(c.r.narrowClipRect(1, 1, 20, 5));
    CHECK(c.r.clipRect().x1 == 2);
    CHECK(c.r.clipRect().y1 == 2);
    CHECK(c.r.clipRect().x2 == kWidth - 1);
    CHECK(c.r.clipRect().y2 == 6);
    CHECK_FALSE(c.r.narrowClipRect(10, 0, 5, 10)); // empty
}

TEST_CASE("rasteriser: what the original cannot draw is dropped and logged once")
{
    Canvas c;
    int logged = 0;

    c.r.setLog(countLog, &logged);

    std::array<Corner, Rasteriser::kMaxCorners + 1> many{};

    for (size_t i = 0; i < many.size(); ++i)
    {
        many[i] = Corner{static_cast<int16_t>(i % 7), static_cast<int16_t>(i % 5)};
    }

    c.r.polygon(static_cast<int32_t>(many.size()), many);

    const std::array<Corner, 3> few = {Corner{0, 0}, Corner{4, 0}, Corner{0, 4}};

    c.r.polygon(4, few); // more counted than given
    CHECK(c.r.anomalies(Anomaly::PolygonCorners) == 2);
    CHECK(logged == 1);
    CHECK(c.count(9) == 0);

    // An edge whose division by its rows faults in the original (the rows wrap 16 bits): dropped.
    const std::array<Corner, 2> wrapped = {Corner{0, -32768}, Corner{32767, 32767}};

    c.r.polygon(2, wrapped);
    CHECK(c.r.anomalies(Anomaly::DivisionFault) == 1);
    CHECK(c.count(9) == 0);

    // Without a pattern the pattern modes draw nothing.
    c.r.setFillMode(static_cast<uint8_t>(FillMode::Pattern8));
    c.r.rectangle(0, 0, 3, 3);
    CHECK(c.r.anomalies(Anomaly::ReadPastData) == 1);
    CHECK(c.count(9) == 0);
    CHECK(logged == 3);
}
