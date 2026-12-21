// The modern renderer's own parts (render-modern.md "Tests"): without a context its camera (the original's projection
// at 640 x 480, the vertical field of view kept on wider targets, the field of view's setting, positions relative in
// 64 bits, the matrix), the depth's passes and the bands' slices on tables the tests write; with the hidden window's
// context the backdrop (flat: each pixel its slice's colours and pattern; smooth: the gradients and the sharp
// horizon), the sun's picture and a shadow drawn and read back.
#include <doctest/doctest.h>

#include "core/Pose.h"
#include "data/FsimTables.h"
#include "data/Model.h"
#include "gl/GlTestContext.h"
#include "render/modern/ModernCamera.h"
#include "render/modern/ModernRenderer.h"
#include "render/modern/SkyBackdrop.h"
#include "scene/FrameSnapshot.h"
#include "scene/ObjectModels.h"
#include "scene/PictureLooks.h"
#include "scene/Views.h"

#include <array>
#include <memory>
#include <span>
#include <string>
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

bool closeTo(float a, float b, float within)
{
    return a - b <= within && b - a <= within;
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

TEST_CASE("modern camera: the original's projection at 640 x 480, the vertical field of view kept wider")
{
    const scene::ViewCamera view = levelCamera(0x10000);
    modern::ModernCamera camera;
    REQUIRE(camera.place(view, modern::CameraTarget{640, 480, modern::kFieldOfViewOriginal}));
    // The classic camera's: the view's centre (320, 240) from the corners, half sizes 321 and 241.
    CHECK(camera.originX == 320);
    CHECK(camera.originY == 240);
    CHECK(camera.halfWidth == 321);
    CHECK(camera.halfHeight == 241);
    CHECK(camera.centreX == 320.5f);
    CHECK(camera.centreY == 240.5f);
    CHECK(closeTo(camera.pixelsX, 321.0f * 0x43A8 / 10000.0f, 0.01f));
    CHECK(closeTo(camera.pixelsY, 241.0f * 0x43A8 / 7500.0f, 0.01f));
    // A direction at the corner's tangent lands on the original's half size from the centre's pixel.
    float x = 0.0f;
    float y = 0.0f;
    REQUIRE(camera.project(modern::Vec3{10000.0f, 7500.0f, 0x43A8}, x, y));
    CHECK(closeTo(x, 320.5f + 321.0f, 0.01f));
    CHECK(closeTo(y, 240.5f + 241.0f, 0.01f));
    CHECK_FALSE(camera.project(modern::Vec3{0.0f, 0.0f, -1.0f}, x, y));

    // 16:9: the original's vertical angle over the height, more across.
    modern::ModernCamera wide;
    REQUIRE(wide.place(view, modern::CameraTarget{1280, 720, modern::kFieldOfViewOriginal}));
    CHECK(wide.scale == 1.5f);
    CHECK(closeTo(wide.tangentY(0.0f), camera.tangentY(0.0f), 1e-6f));
    CHECK(closeTo(wide.tangentY(720.0f), camera.tangentY(480.0f), 1e-6f));
    CHECK(closeTo(wide.tangentX(0.0f) / camera.tangentX(0.0f), (640.75f / 1.5f) / 320.5f, 1e-4f));

    // The field of view's setting: 90 degrees, its tangent 1 at the target's top and bottom.
    modern::ModernCamera ninety;
    REQUIRE(ninety.place(view, modern::CameraTarget{800, 600, 90}));
    CHECK(closeTo(ninety.pixelsY, 300.0f, 1e-3f));
    CHECK(closeTo(ninety.tangentY(600.0f) - ninety.tangentY(0.0f), 2.0f, 1e-5f));
    CHECK(closeTo(ninety.pixelsX / ninety.pixelsY, camera.pixelsX / camera.pixelsY, 1e-5f)); // the pixels' shape
    CHECK(closeTo(modern::tangentOfDegrees(30.0f), 0.57735027f, 1e-6f));
    CHECK(closeTo(modern::squareRoot(2.0f), 1.41421356f, 1e-6f));

    // No projection: a corners' distance of 0, a side of 0.
    scene::ViewCamera flat = view;
    flat.corners.distance = 0;
    CHECK_FALSE(camera.place(flat, modern::CameraTarget{}));
    CHECK_FALSE(camera.place(view, modern::CameraTarget{0, 480, 0}));
}

TEST_CASE("modern camera: positions relative in 64 bits, the matrix as the projection")
{
    scene::ViewCamera view = levelCamera(0x10000);
    view.pose.position = {0x7FFFFFF0, -0x7FFFFFF0, 5};
    modern::ModernCamera camera;
    REQUIRE(camera.place(view, modern::CameraTarget{640, 480, 0}));
    const modern::Vec3 across = camera.relative({-0x7FFFFFF0, 0x7FFFFFF0, 6});
    CHECK(across.x == static_cast<float>(int64_t{-0x7FFFFFF0} - 0x7FFFFFF0));
    CHECK(across.y == static_cast<float>(int64_t{0x7FFFFFF0} + 0x7FFFFFF0));
    CHECK(across.z == 1.0f);

    // The matrix takes a relative position where project() puts it, the near plane to -1 and the far one to 1.
    view = levelCamera(0x10000);
    view.pose.axes.axis[0] = {0x2D41, 0, -0x2D41}; // turned 45 degrees
    view.pose.axes.axis[2] = {0x2D41, 0, 0x2D41};
    REQUIRE(camera.place(view, modern::CameraTarget{1280, 720, 0}));
    std::array<float, 16> m{};
    camera.matrix(8.0f, 4096.0f, m);
    const auto clip = [&](const modern::Vec3& p)
    {
        std::array<float, 4> c{};
        for (size_t r = 0; r < 4; ++r)
        {
            c[r] = m[0 * 4 + r] * p.x + m[1 * 4 + r] * p.y + m[2 * 4 + r] * p.z + m[12 + r];
        }
        return c;
    };
    const modern::Vec3 point{300.0f, -40.0f, 500.0f};
    const std::array<float, 4> c = clip(point);
    float x = 0.0f;
    float y = 0.0f;
    REQUIRE(camera.project(camera.toCamera(point), x, y));
    CHECK(closeTo((c[0] / c[3] + 1.0f) * 0.5f * 1280.0f, x, 0.01f));
    CHECK(closeTo((1.0f - c[1] / c[3]) * 0.5f * 720.0f, y, 0.01f));
    const modern::Vec3 ahead{0.70710678f, 0.0f, 0.70710678f};
    const std::array<float, 4> atNear = clip(modern::Vec3{ahead.x * 8.0f, 0.0f, ahead.z * 8.0f});
    const std::array<float, 4> atFar = clip(modern::Vec3{ahead.x * 4096.0f, 0.0f, ahead.z * 4096.0f});
    CHECK(closeTo(atNear[2] / atNear[3], -1.0f, 1e-3f));
    CHECK(closeTo(atFar[2] / atFar[3], 1.0f, 1e-3f));
}

TEST_CASE("modern camera: the depth's range in passes, the farthest first")
{
    std::array<modern::DepthPass, 8> passes{};
    CHECK(modern::depthRatio(24) == 16384.0f);
    CHECK(modern::depthRatio(16) == 64.0f);
    // 24 bits: 8 .. 131,072 .. 12,800,000.
    REQUIRE(modern::depthPasses(8.0f, 12800000.0f, 24, passes) == 2);
    CHECK(passes[0].nearPlane == 131072.0f);
    CHECK(passes[0].farPlane == 12800000.0f);
    CHECK(passes[1].nearPlane == 8.0f);
    CHECK(passes[1].farPlane == 131072.0f);
    // 16 bits: four, each a ratio of 64 but the farthest.
    REQUIRE(modern::depthPasses(8.0f, 12800000.0f, 16, passes) == 4);
    CHECK(passes[0].nearPlane == 2097152.0f);
    CHECK(passes[3].nearPlane == 8.0f);
    CHECK(passes[3].farPlane == 512.0f);
    for (size_t i = 0; i + 1 < 4; ++i)
    {
        CHECK(passes[i].nearPlane == passes[i + 1].farPlane);
    }
    // One pass when it fits; fewer places than passes: the farthest spans the rest.
    CHECK(modern::depthPasses(8.0f, 100.0f, 24, passes) == 1);
    CHECK(passes[0].nearPlane == 8.0f);
    CHECK(passes[0].farPlane == 100.0f);
    REQUIRE(modern::depthPasses(8.0f, 12800000.0f, 16, std::span<modern::DepthPass>(passes).first(2)) == 2);
    CHECK(passes[0].nearPlane == 512.0f);
    CHECK(passes[0].farPlane == 12800000.0f);
    CHECK(modern::depthPasses(0.0f, 100.0f, 24, passes) == 0);
    CHECK(modern::depthPasses(8.0f, 8.0f, 24, passes) == 0);
}

TEST_CASE("modern sky: the bands sliced as the original's sky slices them")
{
    data::PictureTables tables = bandTables();
    scene::SkyBands bands(tables);
    std::array<modern::BandSlice, 16> slices{};

    // At 0x2000 (y) the ground's levels -0xC00, -0x1000 and below everything.
    bands.setGroundLevels(0x2000);
    REQUIRE(modern::sliceBands(bands, 0x2000, -0x2000, slices) == 5);
    CHECK(slices[0].band == 1);
    CHECK(slices[0].top == 0x2001);
    CHECK(slices[0].bottom == 0x1000);
    CHECK(slices[1].band == 2);
    CHECK(slices[1].bottom == 0);
    CHECK(slices[2].band == 3);
    CHECK(slices[2].bottom == -0xC00);
    CHECK(slices[3].band == 4);
    CHECK(slices[3].bottom == -0x1000);
    CHECK(slices[4].band == 5);
    CHECK(slices[4].bottom == -0x2000); // the lowest

    // Low: the ground's band 4 (-0x300) lies less than 0x200 below the cut at -0x240: skipped, band 5 down to the
    // lowest.
    bands.setGroundLevels(0x600);
    REQUIRE(modern::sliceBands(bands, 0x500, -0x1000, slices) == 3);
    CHECK(slices[0].band == 2);
    CHECK(slices[0].top == 0x501);
    CHECK(slices[1].band == 3);
    CHECK(slices[1].bottom == -0x240);
    CHECK(slices[2].band == 5);
    CHECK(slices[2].top == -0x240);
    CHECK(slices[2].bottom == -0x1000);

    // A level view (every corner at one elevation): one slice of the band there; above every band: none.
    REQUIRE(modern::sliceBands(bands, 0x500, 0x500, slices) == 1);
    CHECK(slices[0].band == 2);
    CHECK(modern::sliceBands(bands, 0x500, 0x500, std::span<modern::BandSlice>()) == 0);
}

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

TEST_CASE("modern renderer: every part from the smooth motion's camera (the backdrop's horizon is the ground's)")
{
    reborn::render::gl::Functions* context = glTestContext();
    REQUIRE(context != nullptr);
    for (const modern::Look look : {modern::Look::Flat, modern::Look::Smooth})
    {
        Drawn drawn;
        REQUIRE(drawn.make(*context));
        drawn.renderer->setLook(look);
        drawn.renderer->setSmooth(modern::SmoothWay::Predict);
        // Two steps of a subject climbing 0x4000 units a step, the outside view 100 units behind it: prediction
        // draws the camera half a step higher than the latest snapshot's.
        auto atStep = [&](uint32_t clock)
        {
            scene::FrameSnapshot& s = *drawn.snapshot;
            const scene::ViewCamera view = levelCamera(0);
            s.stepClock = clock;
            s.stepsPerSecond = 16;
            s.speed = 1;
            s.step = clock;
            s.picture = clock;
            s.timeMs = (int64_t{clock} * 1000 + 15) / 16;
            s.timeSteps = static_cast<int32_t>(clock);
            s.view = scene::ViewKind::Outside;
            s.objectCount = 1;
            scene::DrawnObject& o = s.objects[0];
            o.id = 7;
            o.pose.axes = reborn::core::fixed::identityAxes();
            o.pose.position = {1000, 0x2000 + static_cast<int32_t>(clock - 100) * 0x4000, 2100};
            o.velocity = {0, 0x4000, 0};
            o.drawn = o.pose;
            s.camera = view;
            s.camera.pose.position = {1000, o.pose.position.y, 2000};
            s.camera.subject = scene::CameraSubject{7, false, {0, 0, -100}, view.pose.axes};
            drawn.renderer->takeFrame(s);
        };
        atStep(100);
        atStep(101);
        drawn.rgba.assign(640 * 480 * 4, 0);
        REQUIRE(drawn.renderer->capture(*drawn.snapshot, 31250, 640, 480, drawn.rgba));
        const modern::SmoothMotion& motion = drawn.renderer->motion();
        REQUIRE(motion.report().smoothed);
        const scene::ViewCamera& view = motion.camera();
        REQUIRE(view.pose.position.y > drawn.snapshot->camera.pose.position.y + 0x100);

        // The ground's horizon (its cut and haze) is the backdrop's: taken from the smooth motion's camera.
        modern::ModernCamera camera;
        REQUIRE(camera.place(view, modern::CameraTarget{640, 480, 0}));
        camera.refine(motion.cameraPose());
        const bool dipped = look == modern::Look::Flat;
        const modern::SkyElevation expected = modern::skyElevation(camera, view, dipped);
        const modern::GroundReport& ground = drawn.renderer->report().ground;
        CHECK(ground.viewAltitude == view.pose.position.y);
        CHECK(ground.horizon.ok == expected.ok);
        CHECK(ground.horizon.at == expected.at);
        CHECK(ground.horizon.perX == expected.perX);
        CHECK(ground.horizon.perY == expected.perY);
        if (dipped)
        {
            // The snapshot's camera (the latest step's altitude) would have cut it elsewhere.
            const modern::SkyElevation stale = modern::skyElevation(camera, drawn.snapshot->camera, dipped);
            CHECK(stale.at != expected.at);
        }
    }
}

namespace
{

// A model whose shadow overlaps itself, its faces facing down (seen from above: their backs, not drawn): two squares
// in its shadow's list, one above the other, and a part (a nested model without a shadow of its own, so flattened
// whole) of a square and a decal on it, overlapping both. Its bytes as the game's (offsets counted from 4 bytes before
// the file).
struct ShadowModel
{
    std::array<uint8_t, 512> bytes{};
    size_t size = 0;

    void u8(uint32_t v)
    {
        bytes[size++] = static_cast<uint8_t>(v);
    }
    void u16(uint32_t v)
    {
        u8(v);
        u8(v >> 8);
    }
    void s16(int32_t v)
    {
        u16(static_cast<uint32_t>(v));
    }
    void set16(size_t at, uint32_t v)
    {
        bytes[at] = static_cast<uint8_t>(v);
        bytes[at + 1] = static_cast<uint8_t>(v >> 8);
    }
    uint16_t here() const
    {
        return static_cast<uint16_t>(size + data::kModelOffsetBase);
    }
    // A model's head (its kind, its size, the shift); the tables' places set later.
    size_t head()
    {
        const size_t at = size;
        u8(0x2E);
        u8(0);
        u8(0);
        u16(800);
        u16(0);
        u8(0);
        u8(0);
        u16(0);
        for (int i = 0; i < 16; ++i)
        {
            u8(0);
        }
        return at;
    }
    // The squares' vertices and faces (4 corners each, facing down or up, their front's colour, no back); the faces'
    // offsets into `faces`.
    void squares(size_t model, std::span<const std::array<int16_t, 3>> vertices, std::span<uint16_t> faces,
                 uint16_t colour = 0x0F03, int32_t normalY = -0x4000)
    {
        set16(model + 0x11, here());
        u16(static_cast<uint32_t>(vertices.size()));
        for (const std::array<int16_t, 3>& v : vertices)
        {
            s16(v[0]);
            s16(v[1]);
            s16(v[2]);
        }
        std::array<uint16_t, 4> corners{};
        for (size_t f = 0; f < faces.size(); ++f)
        {
            corners[f] = here();
            for (uint32_t c = 0; c < 4; ++c)
            {
                u16(static_cast<uint32_t>(4 * f) + c);
            }
        }
        for (size_t f = 0; f < faces.size(); ++f)
        {
            faces[f] = here();
            u8(2);
            u16(4);
            u16(corners[f]);
            u16(colour);
            u16(0xFFFF);
            s16(0);
            s16(normalY);
            s16(0);
        }
    }

    void write()
    {
        constexpr std::array<std::array<int16_t, 3>, 8> rootVertices = {{
            {-200, 0, -200},
            {200, 0, -200},
            {200, 0, 200},
            {-200, 0, 200}, // A
            {-100, 100, 0},
            {300, 100, 0},
            {300, 100, 400},
            {-100, 100, 400}, // B, above A
        }};
        constexpr std::array<std::array<int16_t, 3>, 8> partVertices = {{
            {0, 0, -300},
            {350, 0, -300},
            {350, 0, 100},
            {0, 0, 100}, // C
            {50, 0, -250},
            {250, 0, -250},
            {250, 0, 0},
            {50, 0, 0}, // D, a decal on C
        }};
        const size_t root = head();
        std::array<uint16_t, 3> faces{};
        squares(root, rootVertices, std::span<uint16_t>(faces.data(), 2));
        faces[2] = here();
        const size_t partAt = size;
        u8(0x10);
        u16(0); // the nested model, below
        u16(0);
        s16(0);
        s16(0);
        s16(0);
        u16(0); // no commands
        set16(root + 0x13, here());
        u16(static_cast<uint32_t>(faces.size()));
        for (const uint16_t f : faces)
        {
            u16(f);
        }
        set16(root + 0x17, here());
        u16(0x7FFF);
        u16(static_cast<uint32_t>(faces.size()));
        u16(static_cast<uint32_t>(rootVertices.size()));
        for (uint32_t f = 0; f < faces.size(); ++f)
        {
            u16(f);
        }
        const uint16_t nestedAt = here();
        const size_t nested = head();
        std::array<uint16_t, 2> partFaces{};
        squares(nested, partVertices, partFaces);
        set16(nested + 0x13, here());
        u16(static_cast<uint32_t>(partFaces.size()));
        for (const uint16_t f : partFaces)
        {
            u16(f);
        }
        set16(partAt + 1, nestedAt);
    }

    // A square facing up in the colour given (no shadow).
    void writeFace(uint16_t colour)
    {
        size = 0;
        constexpr std::array<std::array<int16_t, 3>, 4> vertices = {{
            {-200, 0, -200},
            {200, 0, -200},
            {200, 0, 200},
            {-200, 0, 200},
        }};
        const size_t root = head();
        std::array<uint16_t, 1> faces{};
        squares(root, vertices, faces, colour, 0x4000);
        set16(root + 0x13, here());
        u16(1);
        u16(faces[0]);
    }
};

struct ShadowScene
{
    static constexpr uint32_t kKind = 7;
    ShadowModel model;
    scene::ObjectModels models;
    data::TrigTableData trig{};
};

} // namespace

TEST_CASE("modern objects: a shadow darkens each pixel it covers once, where its triangles overlap")
{
    reborn::render::gl::Functions* context = glTestContext();
    REQUIRE(context != nullptr);
    Drawn drawn;
    REQUIRE(drawn.make(*context));
    drawn.renderer->setLook(modern::Look::Smooth);
    data::PictureTables tables = bandTables();
    tables.fillPatterns[8] = {0x05, 0x0A, 0x05, 0x0A, 0x05, 0x0A, 0x05, 0x0A}; // the shadow's: half its pixels
    drawn.renderer->setTables(tables);

    const auto made = std::make_unique<ShadowScene>();
    ShadowScene& s = *made;
    s.model.write();
    REQUIRE(s.model.size < s.model.bytes.size());
    REQUIRE(s.models.models[ShadowScene::kKind].open(std::span<const uint8_t>(s.model.bytes.data(), s.model.size)) ==
            data::ModelError::None);
    s.models.present[ShadowScene::kKind] = true;
    s.models.trig = &s.trig;
    data::ObjectKind& kind = s.models.kinds[ShadowScene::kKind];
    kind.hasShape = true;
    kind.radius = 20;
    kind.drawDistance = 3000;
    drawn.renderer->setObjectModels(&s.models, nullptr);

    // The object 1000 units up, turned about every axis; the sun high to one side; looking straight down from 3000
    // units over the shadow.
    scene::FrameSnapshot& snap = *drawn.snapshot;
    snap.view = scene::ViewKind::Outside;
    snap.camera.pose.axes.axis[0] = {0x4000, 0, 0};  // right
    snap.camera.pose.axes.axis[1] = {0, 0, -0x4000}; // down
    snap.camera.pose.axes.axis[2] = {0, -0x4000, 0}; // ahead
    snap.camera.pose.position = {-250, 3000, -50};
    snap.palette[10] = data::Rgb{0, 0, 0}; // the shadow's colour
    snap.timeOfDay.ambient = 0x2000;
    snap.timeOfDay.sunLight = 0x2000;
    snap.timeOfDay.sunDirection = {0x1400, 0x3A00, 0x0A00};
    snap.objectCount = 1;
    scene::DrawnObject& o = snap.objects[0];
    o.id = 1;
    o.kind = ShadowScene::kKind;
    o.flags = 0;
    // Turned by 37 degrees about y, 15 about z and 20 about x (the rows of the product, 1.14).
    {
        const double c1 = 0.79863551, s1 = 0.60181502; // 37
        const double c2 = 0.96592583, s2 = 0.25881905; // 15
        const double c3 = 0.93969262, s3 = 0.34202014; // 20
        const double m[3][3] = {{c1 * c2, s2, -s1 * c2},
                                {-c1 * s2 * c3 + s1 * s3, c2 * c3, s1 * s2 * c3 + c1 * s3},
                                {c1 * s2 * s3 + s1 * c3, -c2 * s3, -s1 * s2 * s3 + c1 * c3}};
        const auto fixed = [](double v) { return static_cast<int16_t>(v * 16384.0 + (v < 0.0 ? -0.5 : 0.5)); };
        for (size_t i = 0; i < 3; ++i)
        {
            o.drawn.axes.axis[i] = {fixed(m[i][0]), fixed(m[i][1]), fixed(m[i][2])};
        }
    }
    o.drawn.position = {0, 1000, 0};

    // Without the day's flag no shadow; with it the same picture but where the shadow lies.
    snap.timeOfDay.cameraFlags = 0;
    REQUIRE(drawn.capture());
    const std::vector<uint8_t> lit = drawn.rgba;
    CHECK(drawn.renderer->report().objects.shadows == 0);
    snap.timeOfDay.cameraFlags = 1;
    REQUIRE(drawn.capture());
    CHECK(drawn.renderer->report().objects.shadows >= 1);

    // Every pixel either as it was or darkened by the pattern's share once (half), never twice (a quarter).
    size_t once = 0;
    size_t other = 0;
    for (int y = 0; y < 480; ++y)
    {
        for (int x = 0; x < 640; ++x)
        {
            const Pixel before = at(lit, 640, 480, x, y);
            const Pixel after = drawn.pixel(x, y);
            if (before.r == after.r && before.g == after.g && before.b == after.b)
            {
                continue;
            }
            if (same(after,
                     data::Rgb{static_cast<uint8_t>(before.r / 2), static_cast<uint8_t>(before.g / 2),
                               static_cast<uint8_t>(before.b / 2)},
                     1))
            {
                ++once;
            }
            else
            {
                ++other;
            }
        }
    }
    MESSAGE("shadowed pixels: " << once << " once, " << other << " otherwise");
    CHECK(once > 2000);
    CHECK(other == 0);
    drawn.renderer->setObjectModels(nullptr, nullptr);
}

TEST_CASE("modern objects: a face's shades are classic's ramp's, the brightest at its top, in both looks")
{
    reborn::render::gl::Functions* context = glTestContext();
    REQUIRE(context != nullptr);
    Drawn drawn;
    REQUIRE(drawn.make(*context));

    // A square facing up, flat by the ambient (brightness 0xF, the ramp of colour 3: the tables' ramp 0, grey, 32
    // shades from frame index 26 to 57), looked at from above.
    const auto made = std::make_unique<ShadowScene>();
    ShadowScene& s = *made;
    s.model.writeFace(0x0F03);
    REQUIRE(s.models.models[ShadowScene::kKind].open(std::span<const uint8_t>(s.model.bytes.data(), s.model.size)) ==
            data::ModelError::None);
    s.models.present[ShadowScene::kKind] = true;
    s.models.trig = &s.trig;
    data::ObjectKind& kind = s.models.kinds[ShadowScene::kKind];
    kind.hasShape = true;
    kind.radius = 20;
    kind.drawDistance = 3000;
    drawn.renderer->setObjectModels(&s.models, nullptr);
    scene::FrameSnapshot& snap = *drawn.snapshot;
    snap.view = scene::ViewKind::Outside;
    snap.camera.pose.axes.axis[0] = {0x4000, 0, 0};
    snap.camera.pose.axes.axis[1] = {0, 0, -0x4000};
    snap.camera.pose.axes.axis[2] = {0, -0x4000, 0};
    snap.camera.pose.position = {0, 2000, 0};
    for (int i = 26; i <= 58; ++i)
    {
        const auto v = static_cast<uint8_t>(40 + 6 * (i - 26));
        snap.palette[static_cast<size_t>(i)] = data::Rgb{v, v, static_cast<uint8_t>(v / 2)};
    }
    snap.timeOfDay.cameraFlags = 0;
    snap.timeOfDay.sunLight = 0x2000;
    snap.timeOfDay.sunDirection = {0, 0x4000, 0};
    snap.objectCount = 1;
    scene::DrawnObject& o = snap.objects[0];
    o.id = 1;
    o.kind = ShadowScene::kKind;
    o.flags = 0;
    o.drawn.axes = reborn::core::fixed::identityAxes();
    o.drawn.position = {0, 0, 0};

    const auto mixed = [&](int i, float share)
    {
        const data::Rgb a = snap.palette[static_cast<size_t>(i)];
        const data::Rgb b = snap.palette[static_cast<size_t>(i + 1)];
        const auto m = [share](uint8_t x, uint8_t y)
        {
            return static_cast<uint8_t>(static_cast<float>(x) +
                                        (static_cast<float>(y) - static_cast<float>(x)) * share + 0.5f);
        };
        return data::Rgb{m(a.r, b.r), m(a.g, b.g), m(a.b, b.b)};
    };
    for (const modern::Look look : {modern::Look::Flat, modern::Look::Smooth})
    {
        const bool flatLook = look == modern::Look::Flat;
        INFO(std::string(flatLook ? "flat" : "smooth"));
        drawn.renderer->setLook(look);
        // The brightest light (0x7FFF * 0xF0 >> 14, past 255): the ramp's top, 57, in both looks (classic's).
        snap.timeOfDay.ambient = 0x7FFF;
        REQUIRE(drawn.capture());
        CHECK(drawn.renderer->report().objects.listObjects == 1);
        const Pixel top = drawn.pixel(320, 240);
        CHECK_MESSAGE(same(top, snap.palette[57], 1), top.r, " ", top.g, " ", top.b);
        CHECK(same(top, mixed(57, 0.0f), 1));
        // Light 120 (0x2000 * 0xF0 >> 14): classic's shade 120 >> 3 = 15, index 41; the smooth look's 120 / 8 - 0.5,
        // half way from 40 to 41.
        snap.timeOfDay.ambient = 0x2000;
        REQUIRE(drawn.capture());
        const Pixel middle = drawn.pixel(320, 240);
        CHECK_MESSAGE(same(middle, flatLook ? snap.palette[41] : mixed(40, 0.5f), 1), middle.r, " ", middle.g, " ",
                      middle.b);
    }
    drawn.renderer->setObjectModels(nullptr, nullptr);
}
