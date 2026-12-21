// The modern renderer drawn on the hidden window's context (render-modern.md "Tests"; its parts without a context are
// tests/unit/render/ModernCameraTests.cpp): the backdrop (flat: each pixel its slice's colours and pattern; smooth: the
// gradients and the sharp horizon) and the sun's picture drawn and read back.
#include <doctest/doctest.h>

#include "gl/GlTestContext.h"
#include "render/modern/ModernCamera.h"
#include "render/modern/ModernRenderer.h"
#include "render/modern/SkyBackdrop.h"
#include "scene/FrameSnapshot.h"
#include "scene/PictureLooks.h"
#include "scene/Views.h"

#include <array>
#include <memory>
#include <vector>

namespace modern = reborn::render::modern;
namespace scene = reborn::scene;
namespace data = reborn::data;

namespace
{

// A level camera looking along the world's z, at the height given, its view the rectangle's with the cockpit's corners.
scene::ViewCamera levelCamera(int32_t y, int16_t width = 640, int16_t height = 480)
{
    scene::ViewCamera camera;
    camera.pose.axes.axis[0] = {0x4000, 0, 0};  // right
    camera.pose.axes.axis[1] = {0, -0x4000, 0}; // down
    camera.pose.axes.axis[2] = {0, 0, 0x4000};  // ahead
    camera.pose.position = {1000, y, 2000};
    camera.rect.set(0, 0, width, height);
    camera.corners = scene::cockpitCorners(camera.rect, 100, 100);
    return camera;
}

// Tables of 3 sky bands (levels 0x3000, 0x1000, 0) and 3 ground bands, their colours 1.. (frame indices 11..), the
// horizon's band in a checker pattern (1), the others solid (0).
data::PictureTables bandTables()
{
    data::PictureTables tables;
    tables.skyBandsHead = {3, 3};
    const std::array<int16_t, 3> sky = {0x3000, 0x1000, 0};
    for (size_t i = 0; i < 6; ++i)
    {
        tables.skyBands[i] = {i < 3 ? sky[i] : int16_t{0}, static_cast<uint8_t>(1 + 2 * i),
                              static_cast<uint8_t>(2 + 2 * i), 0};
    }
    tables.skyBands[2].pattern = 1;
    tables.fillPatterns[0] = {0x0F, 0x0F, 0x0F, 0x0F, 0x0F, 0x0F, 0x0F, 0x0F};
    tables.fillPatterns[1] = {0x05, 0x0A, 0x05, 0x0A, 0, 0, 0, 0};
    return tables;
}

data::FramePalette bandPalette()
{
    data::FramePalette palette{};
    for (size_t i = 0; i < palette.size(); ++i)
    {
        palette[i] = data::Rgb{static_cast<uint8_t>(i), static_cast<uint8_t>(255 - i), static_cast<uint8_t>(i * 7)};
    }
    // The bands' colours far apart (frame indices 10 + the band's colour).
    palette[11] = data::Rgb{250, 250, 250};
    palette[13] = data::Rgb{200, 0, 0};
    palette[15] = data::Rgb{0, 0, 200};
    palette[16] = data::Rgb{0, 200, 0};
    palette[17] = data::Rgb{240, 160, 0};
    palette[19] = data::Rgb{0, 240, 240};
    palette[21] = data::Rgb{90, 40, 140};
    palette[50] = data::Rgb{255, 255, 0}; // the sun's
    return palette;
}

struct Pixel
{
    int r = 0;
    int g = 0;
    int b = 0;
};

// The pixel (x, y from the top) of a capture (the bottom row first).
Pixel at(const std::vector<uint8_t>& rgba, int width, int height, int x, int y)
{
    const size_t i = (static_cast<size_t>(height - 1 - y) * static_cast<size_t>(width) + static_cast<size_t>(x)) * 4;
    return {rgba[i], rgba[i + 1], rgba[i + 2]};
}

bool same(const Pixel& p, const data::Rgb& c, int within = 0)
{
    const auto close = [within](int a, int b) { return a - b <= within && b - a <= within; };
    return close(p.r, c.r) && close(p.g, c.g) && close(p.b, c.b);
}

} // namespace

namespace
{

// The modern renderer made on the hidden window's context with the bands' tables.
struct Drawn
{
    std::unique_ptr<modern::ModernRenderer> renderer = std::make_unique<modern::ModernRenderer>();
    std::unique_ptr<scene::FrameSnapshot> snapshot = std::make_unique<scene::FrameSnapshot>();
    std::vector<uint8_t> rgba;

    bool make(reborn::render::gl::Functions& f)
    {
        std::array<char, 1024> log{};
        if (!renderer->create(f, log.data(), log.size()))
        {
            MESSAGE(log.data());
            return false;
        }
        renderer->setTables(bandTables());
        snapshot->viewDrawn = true;
        snapshot->view = scene::ViewKind::Cockpit;
        snapshot->camera = levelCamera(0x2000);
        snapshot->palette = bandPalette();
        return true;
    }

    bool capture()
    {
        rgba.assign(640 * 480 * 4, 0);
        return renderer->capture(*snapshot, 0, 640, 480, rgba);
    }

    Pixel pixel(int x, int y) const
    {
        return at(rgba, 640, 480, x, y);
    }

    ~Drawn()
    {
        renderer->destroy();
    }
};

// The target's row whose pixels' centres lie nearest the elevation at the column's.
int rowOf(const modern::SkyElevation& e, int32_t elevation, int x = 320)
{
    int best = 0;
    float bestOff = 1e30f;
    for (int y = 0; y < 480; ++y)
    {
        const float off = e(static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f) - static_cast<float>(elevation);
        const float size = off < 0.0f ? -off : off;
        if (size < bestOff)
        {
            bestOff = size;
            best = y;
        }
    }
    return best;
}

} // namespace

TEST_CASE("modern sky: flat bands, each pixel its slice's colours and pattern")
{
    reborn::render::gl::Functions* context = glTestContext();
    REQUIRE(context != nullptr);
    Drawn drawn;
    REQUIRE(drawn.make(*context));
    drawn.renderer->setLook(modern::Look::Flat);
    REQUIRE(drawn.capture());
    CHECK(drawn.renderer->report().placed);
    CHECK(drawn.renderer->report().backdropVertices > 0);
    CHECK_FALSE(drawn.renderer->report().sunDrawn);

    modern::ModernCamera camera;
    REQUIRE(camera.place(drawn.snapshot->camera, modern::CameraTarget{640, 480, 0}));
    const modern::SkyElevation e = modern::skyElevation(camera, drawn.snapshot->camera);
    REQUIRE(e.ok);
    const int band1 = rowOf(e, 0x1000);
    const int horizon = rowOf(e, 0);
    const int ground1 = rowOf(e, -0xC00);
    REQUIRE(band1 > 10);
    REQUIRE(horizon > band1 + 20);
    REQUIRE(ground1 > horizon + 20);
    const data::FramePalette palette = bandPalette();
    for (int x = 0; x < 640; x += 37)
    {
        // Band 1 above its level, band 2 below it in its checker (row 0: columns 0 and 2 its colour), band 3 under the
        // horizon.
        CHECK(same(drawn.pixel(x, band1 - 5), palette[13]));
        for (int y = band1 + 4; y < band1 + 8; ++y)
        {
            const uint8_t row = bandTables().fillPatterns[1][static_cast<size_t>(y & 3)];
            CHECK(same(drawn.pixel(x, y), palette[(row >> (x & 3) & 1) != 0 ? 15 : 16]));
        }
        CHECK(same(drawn.pixel(x, horizon + 4), palette[17]));
        CHECK(same(drawn.pixel(x, ground1 + 4), palette[19]));
    }
}

TEST_CASE("modern sky: smooth bands, gradients between the levels, the horizon sharp")
{
    reborn::render::gl::Functions* context = glTestContext();
    REQUIRE(context != nullptr);
    Drawn drawn;
    REQUIRE(drawn.make(*context));
    drawn.renderer->setLook(modern::Look::Smooth);
    REQUIRE(drawn.capture());

    // The smooth look's horizon without the dip (at the eye's level).
    modern::ModernCamera camera;
    REQUIRE(camera.place(drawn.snapshot->camera, modern::CameraTarget{640, 480, 0}));
    const modern::SkyElevation e = modern::skyElevation(camera, drawn.snapshot->camera, false);
    const int band1 = rowOf(e, 0x1000);
    const int horizon = rowOf(e, 0);
    const int ground1 = rowOf(e, -0xC00);
    const data::FramePalette palette = bandPalette();
    // The checker's band mixed half and half.
    const data::Rgb mixed{0, 100, 100};
    // Each band's colour at its level, between them a gradient; the ground's band at its top.
    CHECK(same(drawn.pixel(100, band1), palette[13], 6));
    CHECK(same(drawn.pixel(100, horizon - 1), mixed, 6));
    const Pixel middle = drawn.pixel(100, (band1 + horizon) / 2);
    CHECK(same(middle, data::Rgb{100, 50, 50}, 8));
    CHECK(same(drawn.pixel(100, horizon + 1), palette[17], 8));
    CHECK(same(drawn.pixel(100, ground1), palette[19], 8));
    // No pattern: two neighbours in a row alike.
    const Pixel a = drawn.pixel(200, (band1 + horizon) / 2);
    const Pixel b = drawn.pixel(201, (band1 + horizon) / 2);
    CHECK(a.r == b.r);
    CHECK(a.g == b.g);
    CHECK(a.b == b.b);
}

TEST_CASE("modern sky: the sun's picture at its place, its gaps, shown by the camera's flags")
{
    reborn::render::gl::Functions* context = glTestContext();
    REQUIRE(context != nullptr);
    Drawn drawn;
    REQUIRE(drawn.make(*context));
    drawn.renderer->setLook(modern::Look::Flat);
    // 4 x 4 of colour 50, the top left a gap; its hot spot (2, 2).
    std::array<uint8_t, 16> indices{};
    indices.fill(50);
    std::array<uint8_t, 16> shown{};
    shown.fill(1);
    shown[0] = 0;
    drawn.renderer->setSunPicture(modern::SunPicture{indices, shown, 4, 4, 2, 2});
    drawn.snapshot->timeOfDay.sunDirection = {0, 0, 0x4000}; // straight ahead
    drawn.snapshot->timeOfDay.cameraFlags = 0;
    REQUIRE(drawn.capture());
    CHECK_FALSE(drawn.renderer->report().sunDrawn);
    const Pixel sky = drawn.pixel(320, 240);

    drawn.snapshot->timeOfDay.cameraFlags = modern::kCameraFlagSun;
    REQUIRE(drawn.capture());
    CHECK(drawn.renderer->report().sunDrawn);
    const data::FramePalette palette = bandPalette();
    // The hot spot's pixel at the view's centre (320, 240): the picture from (318, 238) to (321, 241).
    CHECK(same(drawn.pixel(320, 240), palette[50]));
    CHECK(same(drawn.pixel(321, 241), palette[50]));
    CHECK(same(drawn.pixel(319, 238), palette[50]));
    const Pixel gap = drawn.pixel(318, 238);
    CHECK_FALSE(same(gap, palette[50]));
    CHECK_FALSE(same(drawn.pixel(322, 240), palette[50]));
    CHECK_FALSE(same(drawn.pixel(320, 242), palette[50]));
    CHECK(sky.r != 255);

    // Below the clouds' top: not shown.
    drawn.snapshot->cloudLayer = true;
    drawn.snapshot->cloudHeight = 0x1000;
    REQUIRE(drawn.capture());
    CHECK_FALSE(drawn.renderer->report().sunDrawn);
    // Behind the camera: not shown.
    drawn.snapshot->cloudLayer = false;
    drawn.snapshot->timeOfDay.sunDirection = {0, 0, -0x4000};
    REQUIRE(drawn.capture());
    CHECK_FALSE(drawn.renderer->report().sunDrawn);
}

TEST_CASE("modern renderer: the depth's passes reported, none without a view")
{
    reborn::render::gl::Functions* context = glTestContext();
    REQUIRE(context != nullptr);
    Drawn drawn;
    REQUIRE(drawn.make(*context));
    REQUIRE(drawn.capture());
    // The capture's target has a depth of 16 bits.
    CHECK(drawn.renderer->report().depthPasses == 4);
    CHECK(drawn.renderer->report().passes[0].farPlane == modern::ModernRenderer::kFar);
    CHECK(drawn.renderer->report().passes[3].nearPlane == modern::ModernRenderer::kNear);
    drawn.snapshot->viewDrawn = false;
    REQUIRE(drawn.capture());
    CHECK_FALSE(drawn.renderer->report().placed);
    CHECK(drawn.renderer->report().depthPasses == 0);
}
