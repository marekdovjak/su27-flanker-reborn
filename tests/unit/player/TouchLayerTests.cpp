// The touch controls drawn without GL (tools/symbian/player/TouchLayer): against the shader's rule in floating point,
// the tiles drawn again, the layer over a picture in each turn.
#include "TouchLayer.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <memory>
#include <vector>

using namespace reborn;
using namespace reborn::player;

namespace
{
constexpr int kWide = TouchLayer::kWidth;
constexpr int kHigh = TouchLayer::kHeight;

struct Layer
{
    std::unique_ptr<TouchLayer> layer = std::make_unique<TouchLayer>();
    std::vector<uint32_t> pixels = std::vector<uint32_t>(TouchLayer::kPixels, 0xDEADBEEFu);

    Layer()
    {
        layer->start(pixels);
    }
};

// render/touch/TouchPainter.cpp's fragment shader and blending, over the whole layer; alpha, red, green, blue.
std::vector<std::array<double, 4>> shaded(const std::vector<scene::TouchShape>& shapes)
{
    std::vector<std::array<double, 4>> all(TouchLayer::kPixels);

    for (const scene::TouchShape& s : shapes)
    {
        for (int y = 0; y < kHigh; ++y)
        {
            for (int x = 0; x < kWide; ++x)
            {
                const double dx = x + 0.5 - double{s.x};
                const double dy = y + 0.5 - double{s.y};
                const double corner = std::min(double{s.corner}, double{std::min(s.halfLong, s.halfThick)});
                const double bx = std::abs(dx * double{s.alongX} + dy * double{s.alongY}) - double{s.halfLong} + corner;
                const double by =
                    std::abs(dy * double{s.alongX} - dx * double{s.alongY}) - double{s.halfThick} + corner;
                const double outside =
                    std::hypot(std::max(bx, 0.0), std::max(by, 0.0)) + std::min(std::max(bx, by), 0.0) - corner;
                const double whole = std::clamp(0.5 - outside, 0.0, 1.0);
                const double inner = std::clamp(0.5 - outside - double{s.border}, 0.0, 1.0);
                std::array<double, 4>& to = all[static_cast<size_t>(y * kWide + x)];
                const double fillA = double{s.fill[3]};
                const double lineA = double{s.line[3]};
                const double alpha = fillA * inner + lineA * (whole - inner);

                to[0] = alpha + to[0] * (1.0 - alpha);

                for (size_t i = 0; i < 3; ++i)
                {
                    to[i + 1] = double{s.fill[i]} * fillA * inner + double{s.line[i]} * lineA * (whole - inner) +
                                to[i + 1] * (1.0 - alpha);
                }
            }
        }
    }

    return all;
}

// The most any part of any pixel differs from the shader's, of 255.
double farthest(const std::vector<uint32_t>& pixels, const std::vector<scene::TouchShape>& shapes)
{
    const std::vector<std::array<double, 4>> expected = shaded(shapes);
    double most = 0.0;

    for (size_t i = 0; i < pixels.size(); ++i)
    {
        for (size_t part = 0; part < 4; ++part)
        {
            const double got = static_cast<double>(pixels[i] >> (24 - 8 * part) & 0xFFu);

            most = std::max(most, std::abs(got - expected[i][part] * 255.0));
        }
    }

    return most;
}

scene::TouchShape box(float x, float y, float halfLong, float halfThick, float corner, float border)
{
    scene::TouchShape s;

    s.x = x;
    s.y = y;
    s.halfLong = halfLong;
    s.halfThick = halfThick;
    s.corner = corner;
    s.border = border;
    s.fill = {0.1f, 0.4f, 0.9f, 0.5f};
    s.line = {1.0f, 1.0f, 1.0f, 0.75f};

    return s;
}
} // namespace

TEST_CASE("touch layer: boxes, circles and strokes as the shader draws them")
{
    Layer l;
    std::vector<scene::TouchShape> shapes{
        box(100.0f, 80.0f, 60.0f, 30.0f, 9.0f, 1.5f),   // a button
        box(110.5f, 90.25f, 38.0f, 38.0f, 38.0f, 2.0f), // a circle over it
        box(300.0f, 200.0f, 80.0f, 80.0f, 80.0f, 1.0f), // the stick's ring
        box(5.0f, 355.0f, 30.0f, 20.0f, 4.0f, 0.0f),    // past the edge
        box(400.0f, 50.0f, 10.0f, 1.2f, 1.2f, 0.0f),    // a letter's stroke, turned below
        box(420.0f, 60.0f, 6.0f, 0.8f, 0.8f, 0.0f),
    };

    shapes[4].alongX = 0.6f;
    shapes[4].alongY = 0.8f;
    shapes[5].alongX = 0.0f;
    shapes[5].alongY = 1.0f;
    CHECK(l.layer->update(shapes) > 0);
    CHECK(farthest(l.pixels, shapes) <= 6.0);
}

TEST_CASE("touch layer: the flown flight's controls, every list, as the shader draws them")
{
    scene::TouchControls controls;
    scene::TouchArea area;

    area.width = kWide;
    area.height = kHigh;
    area.pocket = true;
    controls.setArea(area);
    controls.setFlight({});

    Layer l;
    std::vector<scene::TouchShape> shapes(scene::TouchControls::kMostShapes);

    for (const scene::TouchControl list :
         {scene::TouchControl::None, scene::TouchControl::Menu, scene::TouchControl::Modes, scene::TouchControl::View})
    {
        if (list != scene::TouchControl::None)
        {
            double x = 0.0;
            double y = 0.0;

            REQUIRE(controls.middle(list, x, y));
            controls.down(1, x, y);
            controls.advance(1e6); // the view's list opens to a finger held
            controls.up(1);
        }

        shapes.resize(scene::TouchControls::kMostShapes);
        shapes.resize(controls.shapes(shapes));
        CAPTURE(shapes.size());
        CHECK(shapes.size() < TouchLayer::kMostShapes);
        l.layer->update(shapes);
        CHECK(farthest(l.pixels, shapes) <= 10.0);
        controls.clear();
    }
}

TEST_CASE("touch layer: only the tiles of what changed are drawn again")
{
    Layer l;
    std::vector<scene::TouchShape> shapes{box(20.0f, 20.0f, 15.0f, 15.0f, 4.0f, 1.0f),
                                          box(300.0f, 200.0f, 10.0f, 10.0f, 10.0f, 1.0f)};

    CHECK(l.layer->update(shapes) == 3); // the second lies over two tiles: down from 160 and from 200

    // After a start every tile is new to who keeps a copy of the layer; then only those drawn since they were asked.
    std::array<uint16_t, TouchLayer::kDown> all{};

    all.fill(0xFFFF);
    CHECK(l.layer->takeDrawn() == all);
    CHECK(l.layer->update(shapes) == 0);
    CHECK(l.layer->takeDrawn() == std::array<uint16_t, TouchLayer::kDown>{});
    CHECK(l.layer->used()[0] == 1);
    shapes[0].fill[3] = 0.9f;
    CHECK(l.layer->update(shapes) == 1);
    shapes[1].fill[3] = 0.9f;
    CHECK(l.layer->update(shapes) == 2);

    const std::array<uint16_t, TouchLayer::kDown> drawn = l.layer->takeDrawn();

    CHECK(drawn == std::array<uint16_t, TouchLayer::kDown>{0x0001, 0, 0, 0, 0x0080, 0x0080, 0, 0, 0});
    CHECK(farthest(l.pixels, shapes) <= 6.0);
    shapes.insert(shapes.begin() + 1, box(620.0f, 340.0f, 10.0f, 10.0f, 2.0f, 1.0f)); // between them
    CHECK(l.layer->update(shapes) == 1);
    CHECK(farthest(l.pixels, shapes) <= 6.0);
    shapes.erase(shapes.begin());
    CHECK(l.layer->update(shapes) == 1);
    CHECK(l.layer->used()[0] == 0);
    CHECK(farthest(l.pixels, shapes) <= 6.0);
    shapes.clear();
    l.layer->update(shapes);
    CHECK(std::count(l.pixels.begin(), l.pixels.end(), 0u) == static_cast<ptrdiff_t>(l.pixels.size()));
}

TEST_CASE("touch layer: over the picture in every turn, only where it is drawn")
{
    Layer l;
    const std::vector<scene::TouchShape> shapes{box(100.0f, 60.0f, 70.0f, 30.0f, 9.0f, 2.0f),
                                                box(630.0f, 350.0f, 20.0f, 20.0f, 20.0f, 2.0f)};

    l.layer->update(shapes);

    constexpr int kStride = 648;
    const auto picture = [](int x, int y) { return static_cast<uint32_t>(x * 77 + y * 1311) & 0xFFFFFFu; };
    std::vector<uint32_t> upright(static_cast<size_t>(kStride) * kHigh, 0x11223344u);

    for (int y = 0; y < kHigh; ++y)
    {
        for (int x = 0; x < kWide; ++x)
        {
            upright[static_cast<size_t>(y * kStride + x)] = picture(x, y);
        }
    }

    CHECK(layOver(l.pixels, l.layer->used(), upright, kWide, kHigh, kStride, LayerTurn::None));

    size_t changed = 0;

    for (int y = 0; y < kHigh; ++y)
    {
        for (int x = 0; x < kWide; ++x)
        {
            const bool drawn = l.pixels[static_cast<size_t>(y * kWide + x)] != 0;
            const bool other = upright[static_cast<size_t>(y * kStride + x)] != picture(x, y);

            changed += other && !drawn ? 1u : 0u;
        }

        changed += upright[static_cast<size_t>(y * kStride + kWide)] != 0x11223344u ? 1u : 0u;
    }

    CHECK(changed == 0);
    CHECK(upright[60 * kStride + 100] != picture(100, 60));

    // Turned, the same pixels at the places render/classic's ScreenPicture gives the picture's.
    for (const LayerTurn turn : {LayerTurn::Clockwise, LayerTurn::Anticlockwise})
    {
        const auto at = [turn](int x, int y)
        {
            const int sx = turn == LayerTurn::Clockwise ? kHigh - 1 - y : y;
            const int sy = turn == LayerTurn::Clockwise ? x : kWide - 1 - x;

            return static_cast<size_t>(sy * kHigh + sx);
        };

        std::vector<uint32_t> screen(static_cast<size_t>(kHigh) * kWide);

        for (int y = 0; y < kHigh; ++y)
        {
            for (int x = 0; x < kWide; ++x)
            {
                screen[at(x, y)] = picture(x, y);
            }
        }

        CHECK(layOver(l.pixels, l.layer->used(), screen, kHigh, kWide, kHigh, turn));

        size_t different = 0;

        for (int y = 0; y < kHigh; ++y)
        {
            for (int x = 0; x < kWide; ++x)
            {
                different += screen[at(x, y)] != upright[static_cast<size_t>(y * kStride + x)] ? 1u : 0u;
            }
        }

        CHECK(different == 0);
    }

    CHECK_FALSE(layOver(l.pixels, l.layer->used(), upright, 320, 240, kStride, LayerTurn::None));
    CHECK_FALSE(layOver(l.pixels, l.layer->used(), upright, kWide, kHigh, kStride, LayerTurn::Clockwise));
}
