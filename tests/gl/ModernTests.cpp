// The modern renderer drawn on the hidden window's context (render-modern.md "Tests"; its parts without a context are
// tests/unit/render/ModernCameraTests.cpp): the backdrop (flat: each pixel its slice's colours and pattern; smooth: the
// gradients and the sharp horizon), the sun's picture and its patterns mixed, the night's stars and a lamp, every part
// from the smooth motion's camera, a shadow, a flat part partly under its model's face, the faces' shades, a far hill's
// colours and the radar screen's camera picture where the pan has the screen drawn and read back.
#include <doctest/doctest.h>

#include "core/Pose.h"
#include "data/FsimTables.h"
#include "data/Map.h"
#include "data/Model.h"
#include "data/TimeOfDay.h"
#include "gl/GlTestContext.h"
#include "render/modern/ModernCamera.h"
#include "render/modern/ModernRenderer.h"
#include "render/modern/SkyBackdrop.h"
#include "render/modern/SmokeLook.h"
#include "render/modern/SmokePainter.h"
#include "scene/FrameSnapshot.h"
#include "scene/Instruments.h"
#include "scene/ObjectModels.h"
#include "scene/Overlay.h"
#include "scene/OverlayData.h"
#include "scene/PictureLooks.h"
#include "scene/Views.h"
#include "sim/FireControl.h"
#include "sim/Ground.h"
#include "sim/Keys.h"
#include "unit/data/MapSample.h"
#include "unit/render/FlameSample.h"

#include <algorithm>
#include <array>
#include <cstdlib>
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

TEST_CASE("modern sky: the sun's checkerboard as it is by default and in the flat look, mixed when asked for")
{
    reborn::render::gl::Functions* context = glTestContext();

    REQUIRE(context != nullptr);

    Drawn drawn;

    REQUIRE(drawn.make(*context));

    // 16 x 16 of the colours 50 and 60 in turn, a gap at the top left corner; its hot spot (8, 8).
    std::array<uint8_t, 256> indices{};
    std::array<uint8_t, 256> shown{};

    for (size_t i = 0; i < indices.size(); ++i)
    {
        indices[i] = (i % 16 + i / 16) % 2 == 0 ? 50 : 60;
        shown[i] = i == 0 ? 0 : 1;
    }

    data::FramePalette& palette = drawn.snapshot->palette;

    palette[50] = data::Rgb{250, 250, 80};
    palette[60] = data::Rgb{250, 250, 250};
    drawn.renderer->setSunPicture(modern::SunPicture{indices, shown, 16, 16, 8, 8});
    drawn.snapshot->timeOfDay.sunDirection = {0, 0, 0x4000}; // straight ahead

    const auto capture = [&](int width, int height, std::vector<uint8_t>& rgba)
    {
        rgba.assign(static_cast<size_t>(width) * static_cast<size_t>(height) * 4, 0);
        return drawn.renderer->capture(*drawn.snapshot, 0, width, height, rgba);
    };

    // Three times the original's size, as in a window of 1,440 rows: the picture from (936, 696) to (983, 743).
    drawn.snapshot->timeOfDay.cameraFlags = 0;

    std::vector<uint8_t> without;

    REQUIRE(capture(1920, 1440, without));
    drawn.snapshot->timeOfDay.cameraFlags = modern::kCameraFlagSun;

    std::vector<uint8_t> with;

    // How many of the target's pixels are not the picture's own ones, three of the target's each.
    const auto notItsOwn = [&]
    {
        int count = 0;

        for (int y = 696; y < 744; ++y)
        {
            for (int x = 936; x < 984; ++x)
            {
                const size_t i = static_cast<size_t>((y - 696) / 3 * 16 + (x - 936) / 3);
                const Pixel p = at(with, 1920, 1440, x, y);
                const Pixel sky = at(without, 1920, 1440, x, y);
                const bool own =
                    shown[i] != 0 ? same(p, palette[indices[i]]) : p.r == sky.r && p.g == sky.g && p.b == sky.b;

                count += own ? 0 : 1;
            }
        }

        return count;
    };

    // The smooth look by default: the original's pixels.
    drawn.renderer->setLook(modern::Look::Smooth);
    REQUIRE(capture(1920, 1440, with));
    CHECK(drawn.renderer->report().sunDrawn);
    CHECK(notItsOwn() == 0);

    // Mixed.
    drawn.renderer->setSunMixed(true);
    REQUIRE(capture(1920, 1440, with));
    CHECK(drawn.renderer->report().sunDrawn);

    int uneven = 0;

    for (int y = 696 + 6; y < 744 - 6; ++y)
    {
        for (int x = 936 + 6; x < 984 - 6; ++x)
        {
            uneven += same(at(with, 1920, 1440, x, y), data::Rgb{250, 250, 165}, 2) ? 0 : 1;
        }
    }

    CHECK(uneven == 0);

    // Nothing two of its pixels away from it, and its edge between it and the sky.
    int outside = 0;

    for (int y = 660; y < 780; ++y)
    {
        for (int x = 900; x < 1020; ++x)
        {
            const bool about = x >= 936 - 6 && x < 984 + 6 && y >= 696 - 6 && y < 744 + 6;
            const Pixel p = at(with, 1920, 1440, x, y);
            const Pixel q = at(without, 1920, 1440, x, y);

            outside += !about && (p.r != q.r || p.g != q.g || p.b != q.b) ? 1 : 0;
        }
    }

    CHECK(outside == 0);

    // Another time of day's colours: mixed again.
    palette[60] = data::Rgb{150, 250, 80};
    REQUIRE(capture(1920, 1440, with));
    CHECK(same(at(with, 1920, 1440, 960, 720), data::Rgb{200, 250, 80}, 2));

    // The flat look: the original's pixels whatever is asked for.
    drawn.renderer->setLook(modern::Look::Flat);
    drawn.snapshot->timeOfDay.cameraFlags = 0;
    REQUIRE(capture(1920, 1440, without));
    drawn.snapshot->timeOfDay.cameraFlags = modern::kCameraFlagSun;
    REQUIRE(capture(1920, 1440, with));
    CHECK(notItsOwn() == 0);
}

TEST_CASE("modern sky: the night's stars, over the sky alone, in the smooth look with the setting only")
{
    reborn::render::gl::Functions* context = glTestContext();

    REQUIRE(context != nullptr);

    Drawn drawn;

    REQUIRE(drawn.make(*context));

    // The highest band in a colour of the day's, dark as at night.
    data::PictureTables tables = bandTables();

    tables.skyBands[0].colour = static_cast<uint8_t>(data::kDayColoursFirst);
    drawn.renderer->setTables(tables);
    drawn.renderer->setLook(modern::Look::Smooth);
    drawn.snapshot->palette.fill(data::Rgb{10, 20, 30});
    REQUIRE(drawn.capture());

    const std::vector<uint8_t> without = drawn.rgba;

    drawn.renderer->setNightLights(true);
    REQUIRE(drawn.capture());

    size_t lit = 0;
    size_t darker = 0;
    size_t below = 0;

    for (int y = 0; y < 480; ++y)
    {
        for (int x = 0; x < 640; ++x)
        {
            const Pixel before = at(without, 640, 480, x, y);
            const Pixel after = drawn.pixel(x, y);

            darker += after.r < before.r || after.g < before.g || after.b < before.b ? 1 : 0;

            if (after.g > before.g + 8)
            {
                ++lit;
                below += y > 245 ? 1 : 0; // the horizon in the view's middle
            }
        }
    }

    MESSAGE("the stars' pixels: ", lit);
    CHECK(lit > 50);
    CHECK(lit < 640 * 240 / 50);
    CHECK(darker == 0);
    CHECK(below == 0);

    // By day none; in the flat look none.
    drawn.snapshot->timeOfDay.dayColours[2] = 160;
    REQUIRE(drawn.capture());
    CHECK(drawn.rgba == without);
    drawn.snapshot->timeOfDay.dayColours[2] = 0;
    drawn.renderer->setLook(modern::Look::Flat);
    drawn.renderer->setNightLights(false);
    REQUIRE(drawn.capture());

    const std::vector<uint8_t> flat = drawn.rgba;

    drawn.renderer->setNightLights(true);
    REQUIRE(drawn.capture());
    CHECK(drawn.rgba == flat);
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

TEST_CASE("modern renderer: the world at a share of the pixels, in its place; at all of them the picture as it is")
{
    reborn::render::gl::Functions* context = glTestContext();

    REQUIRE(context != nullptr);

    Drawn drawn;

    REQUIRE(drawn.make(*context));
    drawn.renderer->setLook(modern::Look::Smooth);
    REQUIRE(drawn.capture());

    const std::vector<uint8_t> whole = drawn.rgba;

    drawn.renderer->setRenderScale(100);
    REQUIRE(drawn.capture());
    CHECK(drawn.rgba == whole);

    // Half and a quarter of the width and height: the bands' gradients and the horizon where they were, but for a row
    // or two of the smaller picture at an edge.
    for (const uint32_t percent : {50u, 25u, 1u})
    {
        CAPTURE(percent);
        drawn.renderer->setRenderScale(percent);
        REQUIRE(drawn.capture());
        CHECK(drawn.renderer->report().placed);
        CHECK(drawn.renderer->report().depthPasses > 0);

        size_t off = 0;

        for (size_t i = 0; i < whole.size(); ++i)
        {
            const int difference = static_cast<int>(whole[i]) - static_cast<int>(drawn.rgba[i]);

            off += difference > 12 || difference < -12 ? 1 : 0;
        }

        MESSAGE("colours apart by more than 12: " << off << " of " << whole.size());
        CHECK(off < whole.size() / 50);
        CHECK(drawn.rgba != whole);
    }

    // And back.
    drawn.renderer->setRenderScale(100);
    REQUIRE(drawn.capture());
    CHECK(drawn.rgba == whole);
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

    // A marking on a sloping face, seen from above: the face (its height falling by a fifth of x from `lift` in the
    // middle), then a part of a square in the plane y = 0 (the marking, partly under the face), then a plate over the
    // marking's corner, each facing up in a brightness of its own.
    void writeMarking(int16_t lift)
    {
        size = 0;

        const auto high = static_cast<int16_t>(lift + 40);
        const auto low = static_cast<int16_t>(lift - 40);
        const std::array<std::array<int16_t, 3>, 8> rootVertices = {{
            {-200, high, -200},
            {200, low, -200},
            {200, low, 200},
            {-200, high, 200}, // the sloping face
            {-60, 30, 0},
            {-30, 30, 0},
            {-30, 30, 60},
            {-60, 30, 60}, // the plate
        }};
        constexpr std::array<std::array<int16_t, 3>, 4> partVertices = {{
            {-60, 0, -60},
            {60, 0, -60},
            {60, 0, 60},
            {-60, 0, 60},
        }};
        const size_t root = head();
        std::array<uint16_t, 2> squaresAt{};

        squares(root, rootVertices, squaresAt, 0x0F03, 0x4000);

        const size_t slope = squaresAt[0] - data::kModelOffsetBase;

        set16(slope + 9, 0x0C8D); // its normal: 0.196, 0.981, 0
        set16(slope + 11, 0x3EC3);
        set16(squaresAt[1] - data::kModelOffsetBase + 5, 0x0803);

        const uint16_t part = here();
        const size_t partAt = size;

        u8(0x10);

        for (int i = 0; i < 6; ++i)
        {
            u16(0); // the nested model (below), always drawn, no pivot, no commands
        }

        set16(root + 0x13, here());
        u16(3);
        u16(squaresAt[0]);
        u16(part);
        u16(squaresAt[1]);
        set16(partAt + 1, here());

        const size_t nested = head();
        std::array<uint16_t, 1> partFaces{};

        squares(nested, partVertices, partFaces, 0x0203, 0x4000);
        set16(nested + 0x13, here());
        u16(1);
        u16(partFaces[0]);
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

    // A smaller square over writeFace's, of the colour given in pattern 8, its clear bits clear.
    void writeSheer(uint16_t colour)
    {
        size = 0;

        constexpr std::array<std::array<int16_t, 3>, 4> vertices = {{
            {-100, 50, -100},
            {100, 50, -100},
            {100, 50, 100},
            {-100, 50, 100},
        }};
        const size_t root = head();
        std::array<uint16_t, 1> faces{};

        squares(root, vertices, faces);

        const size_t face = faces[0] - data::kModelOffsetBase;

        bytes[face] = 3;
        set16(face + 5, colour);
        set16(face + 7, 0xFFFF); // no second colour
        set16(face + 9, 0xFFFF); // no outline
        set16(face + 11, 8);
        set16(root + 0x13, here());
        u16(1);
        u16(faces[0]);
    }

    // A square facing up of the colour given; within a level's distance of 60 a smaller one of the second colour over
    // it.
    void writeLevels(uint16_t colour, uint16_t second)
    {
        size = 0;

        constexpr std::array<std::array<int16_t, 3>, 8> vertices = {{
            {-200, 0, -200},
            {200, 0, -200},
            {200, 0, 200},
            {-200, 0, 200},
            {-100, 50, -100},
            {100, 50, -100},
            {100, 50, 100},
            {-100, 50, 100},
        }};
        const size_t root = head();
        std::array<uint16_t, 2> faces{};

        squares(root, vertices, faces, colour, 0x4000);
        set16(faces[1] - data::kModelOffsetBase + 5, second);
        set16(root + 0x13, here());
        u16(2);
        u16(faces[0]);
        u16(faces[1]);
        set16(root + 0x0F, here());
        u16(2);

        for (const std::array<uint16_t, 2> level : {std::array<uint16_t, 2>{0x7FFF, 1}, {60, 2}})
        {
            u16(level[0]);
            u8(0);
            u16(level[1]);
            u16(static_cast<uint32_t>(vertices.size()));
        }
    }

    // A light point alone, in the colour given.
    void writeLamp(uint16_t colour)
    {
        size = 0;

        const size_t root = head();

        set16(root + 0x11, here());
        u16(1);
        s16(0);
        s16(0);
        s16(0);

        const uint16_t corner = here();

        u16(0);

        const uint16_t face = here();

        u8(6);
        u16(1);
        u16(corner);
        u16(colour);
        set16(root + 0x13, here());
        u16(1);
        u16(face);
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

    // As on a phone: two passes in a depth of 24 bits give the picture of the same target taken for one of 16 bits,
    // with its four. Behind the object a row of others, far off.
    kind.drawDistance = 30000;

    for (int i = 1; i <= 8; ++i)
    {
        snap.objects[i] = o;
        snap.objects[i].id = static_cast<uint16_t>(1 + i);
        snap.objects[i].drawn.position = {500 * i, -15000, 400};
    }

    snap.objectCount = 9;

    namespace gl = reborn::render::gl;
    const bool apart = context->features.stencilApart;

    context->features.stencilApart = false;

    gl::Target window;
    const bool haveWindow = gl::makeTarget(*context, window, 640, 480, 0, true);

    context->features.stencilApart = apart;
    REQUIRE(haveWindow);

    if (window.depthBits >= 24)
    {
        std::array<std::vector<uint8_t>, 2> pictures;

        for (const bool two : {true, false})
        {
            context->bindFramebuffer(gl::kFramebuffer, window.framebuffer);
            drawn.renderer->setDepthBits(two ? 24 : 16);
            drawn.renderer->setStencilBits(window.stencilBits);
            drawn.renderer->draw(snap, 0, 640, 480);
            CHECK(drawn.renderer->report().depthPasses == (two ? 2 : 4));
            CHECK(drawn.renderer->report().objects.listObjects == 9);

            std::vector<uint8_t>& rgba = pictures[two ? 0 : 1];

            rgba.resize(size_t{640} * 480 * 4);
            context->pixelStorei(gl::kPackAlignment, 4);
            context->readPixels(0, 0, 640, 480, gl::kRgba, gl::kUnsignedByte, rgba.data());
        }

        size_t apartPixels = 0;
        size_t drawnPixels = 0;

        for (size_t i = 0; i < pictures[0].size(); i += 4)
        {
            const bool alike = pictures[0][i] == pictures[1][i] && pictures[0][i + 1] == pictures[1][i + 1] &&
                               pictures[0][i + 2] == pictures[1][i + 2];

            apartPixels += alike ? 0 : 1;
            drawnPixels += pictures[0][i] != lit[i] ? 1 : 0;
        }

        MESSAGE("two passes and four: " << apartPixels << " pixels apart, " << drawnPixels << " drawn");
        CHECK(apartPixels == 0);
        CHECK(drawnPixels > 2000);
    }

    gl::deleteTarget(*context, window);
    context->bindFramebuffer(gl::kFramebuffer, context->windowFramebuffer);
    drawn.renderer->setObjectModels(nullptr, nullptr);
}

TEST_CASE("modern objects: a light point at night glows round, its colour in the middle, a dark one not at all")
{
    reborn::render::gl::Functions* context = glTestContext();

    REQUIRE(context != nullptr);

    Drawn drawn;

    REQUIRE(drawn.make(*context));
    drawn.renderer->setLook(modern::Look::Smooth);

    const auto made = std::make_unique<ShadowScene>();
    ShadowScene& s = *made;

    s.model.writeLamp(0x0003);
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
    snap.palette.fill(data::Rgb{10, 20, 30});
    snap.timeOfDay.cameraFlags = 0; // the night
    snap.objectCount = 1;

    scene::DrawnObject& o = snap.objects[0];

    o.id = 1;
    o.kind = ShadowScene::kKind;
    o.flags = 0;
    o.drawn.axes = snap.camera.pose.axes;
    o.drawn.position = snap.camera.pose.position;
    o.drawn.position.z += 3000;
    REQUIRE(drawn.capture());
    CHECK(drawn.renderer->report().objects.lamps == 0);

    // Its colour: the table of ramps is all 0 here, the game's colour 0.
    drawn.renderer->setNightLights(true);
    snap.palette[data::kGameColourBase] = data::Rgb{240, 200, 40};
    REQUIRE(drawn.capture());
    CHECK(drawn.renderer->report().objects.lamps == 1);

    int left = 640;
    int right = -1;
    int top = 480;
    int bottom = -1;
    Pixel most;

    for (int y = 0; y < 480; ++y)
    {
        for (int x = 0; x < 640; ++x)
        {
            const Pixel p = drawn.pixel(x, y);

            if (p.r > 40)
            {
                left = x < left ? x : left;
                right = x > right ? x : right;
                top = y < top ? y : top;
                bottom = y > bottom ? y : bottom;
                most = p.r > most.r ? p : most;
            }
        }
    }

    CAPTURE(left);
    CAPTURE(right);
    CAPTURE(top);
    CAPTURE(bottom);

    // Round: as wide as high (within a pixel, by where its middle falls), its square's corners empty; the middle in its
    // colour, a little whiter.
    REQUIRE(right > left);
    CHECK(right - left <= bottom - top + 1);
    CHECK(bottom - top <= right - left + 1);
    CHECK(right - left < 8);
    CHECK(most.r > 180);
    CHECK(most.g > most.b);
    CHECK(most.b > 60);
    CHECK(drawn.pixel(left, top).r <= 40);
    CHECK(drawn.pixel(right, bottom).r <= 40);

    // A blinking lamp's dark moment: nothing.
    snap.palette[data::kGameColourBase] = data::Rgb{12, 12, 12};
    REQUIRE(drawn.capture());
    CHECK(drawn.renderer->report().objects.lamps == 1);
    CHECK(same(drawn.pixel((left + right) / 2, (top + bottom) / 2), data::Rgb{10, 20, 30}, 1));
    drawn.renderer->setObjectModels(nullptr, nullptr);
}

TEST_CASE("modern objects: a face seen through hides nothing that is drawn after its object")
{
    reborn::render::gl::Functions* context = glTestContext();

    REQUIRE(context != nullptr);

    Drawn drawn;

    REQUIRE(drawn.make(*context));
    drawn.renderer->setLook(modern::Look::Smooth);

    data::PictureTables tables = bandTables();

    tables.fillPatterns[8] = {0x05, 0x0A, 0x05, 0x0A, 0x05, 0x0A, 0x05, 0x0A}; // half its pixels
    drawn.renderer->setTables(tables);

    const auto made = std::make_unique<ShadowScene>();
    ShadowScene& s = *made;
    const auto under = std::make_unique<ShadowModel>();

    s.model.writeSheer(0x0803);
    under->writeFace(0x0F03);

    for (uint32_t k = 0; k < 2; ++k)
    {
        const ShadowModel& model = k == 0 ? s.model : *under;

        REQUIRE(s.models.models[ShadowScene::kKind + k].open(
                    std::span<const uint8_t>(model.bytes.data(), model.size)) == data::ModelError::None);
        s.models.present[ShadowScene::kKind + k] = true;

        data::ObjectKind& kind = s.models.kinds[ShadowScene::kKind + k];

        kind.hasShape = true;
        kind.radius = 20;
        kind.drawDistance = 3000;
    }

    s.models.trig = &s.trig;
    drawn.renderer->setObjectModels(&s.models, nullptr);

    // From above: the vapour over a wing, the wing the later object.
    scene::FrameSnapshot& snap = *drawn.snapshot;

    snap.view = scene::ViewKind::Outside;
    snap.camera.pose.axes.axis[0] = {0x4000, 0, 0};
    snap.camera.pose.axes.axis[1] = {0, 0, -0x4000};
    snap.camera.pose.axes.axis[2] = {0, -0x4000, 0};
    snap.camera.pose.position = {0, 40 * 32, 0};
    snap.palette.fill(data::Rgb{0, 0, 90});
    snap.palette[40] = snap.palette[41] = data::Rgb{200, 200, 200};
    snap.palette[33] = snap.palette[34] = data::Rgb{240, 0, 0};
    snap.timeOfDay.cameraFlags = 0;
    snap.timeOfDay.ambient = 0x2000;
    snap.objectCount = 2;

    for (uint16_t i = 0; i < 2; ++i)
    {
        scene::DrawnObject& o = snap.objects[i];

        o.id = static_cast<uint16_t>(1 + i);
        o.kind = static_cast<uint16_t>(ShadowScene::kKind + i);
        o.flags = 0;
        o.drawn.axes = reborn::core::fixed::identityAxes();
        o.drawn.position = {0, 0, 0};
    }

    for (const bool gathered : {false, true})
    {
        CAPTURE(gathered);
        drawn.renderer->setGathering(gathered, 64);
        REQUIRE(drawn.capture());

        size_t both = 0;
        size_t alone = 0;
        size_t through = 0;

        for (int y = 0; y < 480; ++y)
        {
            for (int x = 0; x < 640; ++x)
            {
                const Pixel p = drawn.pixel(x, y);

                both += same(p, data::Rgb{220, 100, 100}, 3) ? 1 : 0;
                alone += same(p, data::Rgb{200, 200, 200}, 3) ? 1 : 0;
                through += same(p, data::Rgb{120, 0, 45}, 3) ? 1 : 0;
            }
        }

        CHECK(both > 1000);
        CHECK(alone > 2000);
        CHECK(through == 0);
    }

    drawn.renderer->setGathering(false);
    drawn.renderer->setObjectModels(nullptr, nullptr);
}

TEST_CASE("modern objects: a level of detail that comes in shows in its share of the pixels, no pixel left empty")
{
    reborn::render::gl::Functions* context = glTestContext();

    REQUIRE(context != nullptr);

    Drawn drawn;

    REQUIRE(drawn.make(*context));
    drawn.renderer->setLook(modern::Look::Smooth);

    const auto made = std::make_unique<ShadowScene>();
    ShadowScene& s = *made;

    s.model.writeLevels(0x0F03, 0x0803);
    REQUIRE(s.models.models[ShadowScene::kKind].open(std::span<const uint8_t>(s.model.bytes.data(), s.model.size)) ==
            data::ModelError::None);
    s.models.present[ShadowScene::kKind] = true;
    s.models.trig = &s.trig;

    data::ObjectKind& kind = s.models.kinds[ShadowScene::kKind];

    kind.hasShape = true;
    kind.radius = 20;
    kind.drawDistance = 3000;
    drawn.renderer->setObjectModels(&s.models, nullptr);

    // Looked at from above; the light 120 and 64: between the grey ramp's shades 14 and 15, 7 and 8.
    scene::FrameSnapshot& snap = *drawn.snapshot;

    snap.view = scene::ViewKind::Outside;
    snap.camera.pose.axes.axis[0] = {0x4000, 0, 0};
    snap.camera.pose.axes.axis[1] = {0, 0, -0x4000};
    snap.camera.pose.axes.axis[2] = {0, -0x4000, 0};

    const data::Rgb far{200, 200, 200};
    const data::Rgb near{250, 0, 0};
    const data::Rgb none{0, 0, 90};

    snap.palette.fill(none);
    snap.palette[40] = snap.palette[41] = far;
    snap.palette[33] = snap.palette[34] = near;
    snap.timeOfDay.cameraFlags = 0;
    snap.timeOfDay.ambient = 0x2000;
    snap.objectCount = 1;

    scene::DrawnObject& o = snap.objects[0];

    o.id = 1;
    o.kind = ShadowScene::kKind;
    o.flags = 0;
    o.drawn.axes = reborn::core::fixed::identityAxes();
    o.drawn.position = {0, 0, 0};

    struct Counts
    {
        size_t far = 0;
        size_t near = 0;
    };

    const auto count = [&]()
    {
        Counts c;

        for (int y = 0; y < 480; ++y)
        {
            for (int x = 0; x < 640; ++x)
            {
                const Pixel p = drawn.pixel(x, y);

                c.far += same(p, far, 2) ? 1 : 0;
                c.near += same(p, near, 2) ? 1 : 0;
            }
        }

        return c;
    };

    // 84 m away the far level (its distance three quarters: 63), 76 m the near one (57).
    snap.camera.pose.position = {0, 84 * 32, 0};
    REQUIRE(drawn.capture());
    CHECK(count().near == 0);
    snap.camera.pose.position = {0, 76 * 32, 0};
    REQUIRE(drawn.capture());

    const Counts whole = count();

    CHECK(whole.near > 1500);
    CHECK(whole.far > 4000);

    // The same way in a quarter of a second: half of it past the level's distance.
    drawn.renderer->setFade(true);
    snap.camera.pose.position = {0, 84 * 32, 0};
    drawn.renderer->setPictureTime(1000000);
    REQUIRE(drawn.capture());
    CHECK(count().near == 0);
    snap.camera.pose.position = {0, 76 * 32, 0};
    drawn.renderer->setPictureTime(1250000);
    REQUIRE(drawn.capture());

    const Counts half = count();

    MESSAGE("the near level's pixels: " << whole.near << ", half way " << half.near);
    CHECK(half.near > whole.near * 45 / 100);
    CHECK(half.near < whole.near * 55 / 100);
    CHECK(half.far + half.near == whole.far + whole.near);

    // A quarter of a second later the near one whole.
    drawn.renderer->setPictureTime(1500000);
    REQUIRE(drawn.capture());
    CHECK(count().near == whole.near);

    // A picture that is given no time does not fade.
    snap.camera.pose.position = {0, 84 * 32, 0};
    REQUIRE(drawn.capture());
    CHECK(count().near == 0);
    drawn.renderer->setObjectModels(nullptr, nullptr);
}

TEST_CASE("modern objects: the parts of an object gathered all together or each by itself")
{
    reborn::render::gl::Functions* context = glTestContext();

    REQUIRE(context != nullptr);

    Drawn drawn;

    REQUIRE(drawn.make(*context));
    drawn.renderer->setLook(modern::Look::Smooth);

    scene::FrameSnapshot& snap = *drawn.snapshot;

    snap.view = scene::ViewKind::Outside;
    snap.camera.pose.axes.axis[0] = {0x4000, 0, 0};
    snap.camera.pose.axes.axis[1] = {0, 0, -0x4000};
    snap.camera.pose.axes.axis[2] = {0, -0x4000, 0};
    snap.camera.pose.position = {0, 1000, 0};
    snap.timeOfDay.cameraFlags = 0;
    snap.timeOfDay.ambient = 0x2000;
    snap.objectCount = 1;

    scene::DrawnObject& o = snap.objects[0];

    o.id = 1;
    o.kind = ShadowScene::kKind;
    o.flags = 0;
    o.drawn.axes = reborn::core::fixed::identityAxes();
    o.drawn.position = {0, 0, 0};

    // A model of 12 corners with a part of 6.
    const auto made = std::make_unique<ShadowScene>();
    ShadowScene& s = *made;

    s.model.writeMarking(-100);
    REQUIRE(s.models.models[ShadowScene::kKind].open(std::span<const uint8_t>(s.model.bytes.data(), s.model.size)) ==
            data::ModelError::None);
    s.models.present[ShadowScene::kKind] = true;
    s.models.trig = &s.trig;

    data::ObjectKind& kind = s.models.kinds[ShadowScene::kKind];

    kind.hasShape = true;
    kind.radius = 20;
    kind.drawDistance = 3000;

    const auto draws = [&](uint32_t corners)
    {
        drawn.renderer->setObjectModels(nullptr, nullptr);
        drawn.renderer->setGathering(corners != 0, corners);
        drawn.renderer->setObjectModels(&s.models, nullptr);
        REQUIRE(drawn.capture());

        return drawn.renderer->report().objectDraws;
    };

    const size_t each = draws(0);
    const std::vector<uint8_t> alone = drawn.rgba;

    CHECK(each == 2);

    // 18 corners in two draws: too many for 8 a draw, though the part alone is not; for 9 both of them are in the list,
    // which is drawn once in each of the depth's passes.
    CHECK(draws(8) == each);
    CHECK(drawn.rgba == alone);
    CHECK(draws(9) == drawn.renderer->report().depthPasses);
    drawn.renderer->setGathering(false);
    drawn.renderer->setObjectModels(nullptr, nullptr);
}

TEST_CASE("modern objects: a marking partly under the face it lies on is drawn whole, under a later face not")
{
    reborn::render::gl::Functions* context = glTestContext();

    REQUIRE(context != nullptr);

    Drawn drawn;

    REQUIRE(drawn.make(*context));
    drawn.renderer->setLook(modern::Look::Flat);

    scene::FrameSnapshot& snap = *drawn.snapshot;

    snap.view = scene::ViewKind::Outside;
    snap.camera.pose.axes.axis[0] = {0x4000, 0, 0};
    snap.camera.pose.axes.axis[1] = {0, 0, -0x4000};
    snap.camera.pose.axes.axis[2] = {0, -0x4000, 0};
    snap.camera.pose.position = {0, 1000, 0};

    // Light 120, 16 and 64: classic's shades 15, 2 and 8 of the grey ramp (from index 26).
    const data::Rgb face{200, 200, 200};
    const data::Rgb marking{250, 0, 0};
    const data::Rgb plate{0, 250, 0};

    snap.palette[41] = face;
    snap.palette[28] = marking;
    snap.palette[34] = plate;
    snap.timeOfDay.cameraFlags = 0;
    snap.timeOfDay.ambient = 0x2000;
    snap.objectCount = 1;

    scene::DrawnObject& o = snap.objects[0];

    o.id = 1;
    o.kind = ShadowScene::kKind;
    o.flags = 0;
    o.drawn.axes = reborn::core::fixed::identityAxes();
    o.drawn.position = {0, 0, 0};

    // With the face wholly under the marking (nothing for the depth to hide) and through its middle: the same marking
    // and the same plate over it, pixel for pixel.
    std::array<std::vector<uint8_t>, 2> pictures;

    for (size_t i = 0; i < 2; ++i)
    {
        const auto made = std::make_unique<ShadowScene>();
        ShadowScene& s = *made;

        s.model.writeMarking(i == 0 ? int16_t{-100} : int16_t{0});
        REQUIRE(s.models.models[ShadowScene::kKind].open(
                    std::span<const uint8_t>(s.model.bytes.data(), s.model.size)) == data::ModelError::None);
        s.models.present[ShadowScene::kKind] = true;
        s.models.trig = &s.trig;

        data::ObjectKind& kind = s.models.kinds[ShadowScene::kKind];

        kind.hasShape = true;
        kind.radius = 20;
        kind.drawDistance = 3000;
        drawn.renderer->setObjectModels(&s.models, nullptr);
        REQUIRE(drawn.capture());
        pictures[i] = drawn.rgba;
        CHECK(drawn.renderer->objects().covers().size() == i);
        drawn.renderer->setObjectModels(nullptr, nullptr);
    }

    size_t markings = 0;
    size_t plates = 0;
    size_t different = 0;

    for (int y = 0; y < 480; ++y)
    {
        for (int x = 0; x < 640; ++x)
        {
            const Pixel whole = at(pictures[0], 640, 480, x, y);
            const Pixel under = at(pictures[1], 640, 480, x, y);
            const bool isMarking = same(whole, marking);
            const bool isPlate = same(whole, plate);

            markings += isMarking ? 1 : 0;
            plates += isPlate ? 1 : 0;
            different += isMarking != same(under, marking) || isPlate != same(under, plate) ? 1 : 0;
        }
    }

    MESSAGE("the marking's pixels: " << markings << ", the plate's " << plates << ", different " << different);
    CHECK(markings > 2000);
    CHECK(plates > 200);

    // The faces that would hide the marking are marked in the stencil. Without the optional features a driver may give
    // the capture's target none (render-gl.md "Traps"): then the marking has its layers alone.
    reborn::render::gl::Target target;

    REQUIRE(reborn::render::gl::makeTarget(*context, target, 640, 480, 0, true));

    const bool stencil = target.stencilBits > 0;

    reborn::render::gl::deleteTarget(*context, target);

    if (!stencil)
    {
        MESSAGE("no stencil here: the marking's hidden part is not asked for");
        return;
    }

    CHECK(different == 0);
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

namespace
{

// A map of one region written here: three walls that face a camera at its near edge, `kWalls` metres from it, a mesh
// of one near face each.
struct WallMap final : reborn::sim::MapFiles
{
    static constexpr std::array<int32_t, 3> kWalls = {3000, 9000, 22000};
    static constexpr std::array<int32_t, 3> kLeft = {-1200, -300, 4400}; // each wall's left edge from the camera, its
    static constexpr std::array<int32_t, 3> kWide = {600, 1200, 3600};   // width
    static constexpr int32_t kAhead = 1000;                              // the camera from the region's edge
    static constexpr int32_t kAcross = 8192;                             // the sub-blocks' centre
    static constexpr int32_t kTop = 1200;
    static constexpr int32_t kSubBlock = 16384;

    std::unique_ptr<reborn::test::MapBytes> region = std::make_unique<reborn::test::MapBytes>();
    std::array<std::unique_ptr<reborn::test::MapBytes>, 2> subBlocks;

    WallMap()
    {
        region->u16(0);
        region->endTile(region->beginTile(0));

        for (int32_t block = 0; block < 2; ++block)
        {
            std::vector<reborn::test::SampleMesh> meshes;

            for (size_t i = 0; i < kWalls.size(); ++i)
            {
                const int32_t z = kAhead + kWalls[i] - block * kSubBlock - kSubBlock / 2;

                if (z < -kSubBlock / 2 || z >= kSubBlock / 2)
                {
                    continue;
                }

                reborn::test::SampleMesh& mesh = meshes.emplace_back();
                const auto corner = [&](int32_t x, int32_t y)
                { mesh.vertex(static_cast<int16_t>(z), static_cast<int16_t>(x), static_cast<int16_t>(y)); };

                corner(kLeft[i], 0);
                corner(kLeft[i] + kWide[i], 0);
                corner(kLeft[i] + kWide[i], kTop);
                corner(kLeft[i], kTop);
                mesh.face({-0x4000, 0, 0}, {0, 1, 2, 3});
            }

            auto& bytes = *(subBlocks[static_cast<size_t>(block)] = std::make_unique<reborn::test::MapBytes>());

            bytes.u16(0);

            const reborn::test::MapBytes::TileMark tile = bytes.beginTile(static_cast<uint16_t>(meshes.size()));

            for (const reborn::test::SampleMesh& mesh : meshes)
            {
                bytes.mesh(mesh);
            }

            bytes.endTile(tile);

            for (int item = 0; item < 32; ++item)
            {
                bytes.absent();
            }
        }
    }

    std::span<const uint8_t> mapFile(std::string_view name) override
    {
        if (name == data::mapFileName(0, 0, data::MapLevel::Region).view())
        {
            return region->bytes();
        }

        for (uint16_t block = 0; block < 2; ++block)
        {
            if (name == data::mapFileName(static_cast<uint16_t>(4 * block), 0, data::MapLevel::SubBlock).view())
            {
                return subBlocks[block]->bytes();
            }
        }

        return {};
    }
};

} // namespace

TEST_CASE("modern ground: a far hill's colour goes over the original's far styles by its metres, in the smooth look")
{
    reborn::render::gl::Functions* context = glTestContext();

    REQUIRE(context != nullptr);

    WallMap map;
    Drawn drawn;

    REQUIRE(drawn.make(*context));

    // The meshes' styles in the colours 0x40 + s, the far style 3 a half of 0x40 + 3 and a half of 0x60.
    data::PictureTables tables = bandTables();

    tables.fillPatterns[16] = {0x0F, 0x0F, 0x0F, 0x0F, 0x0F, 0x0F, 0x0F, 0x0F};

    for (size_t s = 0; s < data::kMeshStyles; ++s)
    {
        tables.meshStyles[s] = {static_cast<uint8_t>(0x40 + s), 0x60, 16};
    }

    tables.meshStyles[3].pattern = 1;
    drawn.renderer->setTables(tables);

    data::FramePalette& palette = drawn.snapshot->palette;

    for (size_t s = 0; s < data::kMeshStyles; ++s)
    {
        palette[data::kGameColourBase + 0x40 + s] =
            data::Rgb{static_cast<uint8_t>(20 + 12 * s), static_cast<uint8_t>(240 - 11 * s),
                      static_cast<uint8_t>(s < 9 ? 60 + 20 * s : 10)};
    }

    palette[data::kGameColourBase + 0x60] = data::Rgb{250, 10, 130};
    drawn.renderer->setMapFiles(&map);

    scene::FrameSnapshot& snapshot = *drawn.snapshot;

    snapshot.camera = levelCamera(200 * 32);
    snapshot.camera.pose.position.x = WallMap::kAcross * 32;
    snapshot.camera.pose.position.z = WallMap::kAhead * 32;
    snapshot.timeOfDay.cameraFlags = 0x3000; // the meshes, their far set
    snapshot.timeOfDay.sunDirection = {0, 0x4000, 0};
    snapshot.timeOfDay.sunLight = 0; // no light over the colours
    snapshot.timeOfDay.ambient = 0x4000;

    modern::ModernCamera camera;

    REQUIRE(camera.place(snapshot.camera, modern::CameraTarget{640, 480, 0}));

    // A style's colour as it is seen: its two by the pattern's share.
    const auto seen = [&](size_t style)
    {
        const data::Rgb& a = palette[data::kGameColourBase + 0x40 + style];
        const data::Rgb& b = palette[data::kGameColourBase + 0x60];
        const float share = style == 3 ? 0.5f : 1.0f;

        return std::array<float, 3>{a.r * share + b.r * (1.0f - share), a.g * share + b.g * (1.0f - share),
                                    a.b * share + b.b * (1.0f - share)};
    };

    // The original's metres whatever the ground's distance: 5 km near, then a style each 1,750 m, the last 8.
    for (const uint32_t distance : {64u, 24u})
    {
        CAPTURE(distance);
        drawn.renderer->setGroundDistance(distance);
        REQUIRE(drawn.capture());
        REQUIRE(drawn.renderer->report().ground.reach * 0.15f > (distance == 64 ? 25000.0f : 10000.0f)); // the haze

        for (size_t i = 0; i < WallMap::kWalls.size(); ++i)
        {
            if (distance != 64 && WallMap::kWalls[i] > 10000)
            {
                continue;
            }

            CAPTURE(WallMap::kWalls[i]);

            // The wall's middle: its corners' distances are the middle's within a few metres' share of a style.
            const reborn::core::fixed::Vector3i middle = {
                (WallMap::kAcross + WallMap::kLeft[i] + WallMap::kWide[i] / 2) * 32, WallMap::kTop / 2 * 32,
                (WallMap::kAhead + WallMap::kWalls[i]) * 32};
            const modern::Vec3 away = camera.relative(middle);
            float x = 0.0f;
            float y = 0.0f;

            REQUIRE(camera.project(camera.toCamera(away), x, y));

            float steps = (modern::squareRoot(modern::dot(away, away)) / 32.0f - 5000.0f) / 1750.0f;

            steps = steps < 0.0f ? 0.0f : (steps > 8.0f ? 8.0f : steps);

            const size_t from = static_cast<size_t>(steps);
            const float part = steps - static_cast<float>(from);
            const std::array<float, 3> a = seen(from == 0 ? 9 : from);
            const std::array<float, 3> b = seen(from < 8 ? from + 1 : 8);
            const auto mixed = [&](size_t k) { return static_cast<uint8_t>(a[k] + (b[k] - a[k]) * part + 0.5f); };
            const Pixel p = drawn.pixel(static_cast<int>(x), static_cast<int>(y));

            CHECK_MESSAGE(same(p, data::Rgb{mixed(0), mixed(1), mixed(2)}, 4), p.r, " ", p.g, " ", p.b, ", not ",
                          int{mixed(0)}, " ", int{mixed(1)}, " ", int{mixed(2)});
        }
    }

    // At night the ground at the horizon is dark: the farthest wall no more than a third lighter than it.
    const data::FramePalette kept = palette;
    const data::Rgb ground = modern::groundHorizonColour(snapshot.camera, tables, palette);

    for (data::Rgb& entry : palette)
    {
        const bool grounds = entry.r == ground.r && entry.g == ground.g && entry.b == ground.b;

        entry = grounds ? data::Rgb{10, 24, 12} : entry;
    }

    const data::Rgb dark = modern::groundHorizonColour(snapshot.camera, tables, palette);

    drawn.renderer->setGroundDistance(64);
    REQUIRE(drawn.capture());

    {
        const reborn::core::fixed::Vector3i middle = {
            (WallMap::kAcross + WallMap::kLeft[2] + WallMap::kWide[2] / 2) * 32, WallMap::kTop / 2 * 32,
            (WallMap::kAhead + WallMap::kWalls[2]) * 32};
        float x = 0.0f;
        float y = 0.0f;

        REQUIRE(camera.project(camera.toCamera(camera.relative(middle)), x, y));

        const Pixel p = drawn.pixel(static_cast<int>(x), static_cast<int>(y));
        const std::array<float, 3> own = seen(8);
        const std::array<float, 3> held =
            modern::farHillColour({own[0] / 255.0f, own[1] / 255.0f, own[2] / 255.0f}, dark);
        const auto byte = [](float v) { return static_cast<uint8_t>(v * 255.0f + 0.5f); };

        CHECK_MESSAGE(same(p, data::Rgb{byte(held[0]), byte(held[1]), byte(held[2])}, 3), p.r, " ", p.g, " ", p.b);
        CHECK(held[1] * 255.0f < own[1]);
    }

    palette = kept;

    // The flat look: near to 64 times as far, each in its near face's own colour.
    drawn.renderer->setGroundDistance(64);
    drawn.renderer->setLook(modern::Look::Flat);
    REQUIRE(drawn.capture());

    for (size_t i = 0; i < WallMap::kWalls.size(); ++i)
    {
        const reborn::core::fixed::Vector3i middle = {
            (WallMap::kAcross + WallMap::kLeft[i] + WallMap::kWide[i] / 2) * 32, WallMap::kTop / 2 * 32,
            (WallMap::kAhead + WallMap::kWalls[i]) * 32};
        float x = 0.0f;
        float y = 0.0f;

        REQUIRE(camera.project(camera.toCamera(camera.relative(middle)), x, y));

        const Pixel p = drawn.pixel(static_cast<int>(x), static_cast<int>(y));

        CHECK_MESSAGE(same(p, palette[data::kGameColourBase + 0x40 + 9]), p.r, " ", p.g, " ", p.b);
    }

    drawn.renderer->setMapFiles(nullptr);
}

TEST_CASE("modern ground: the radar screen's camera picture inside the screen wherever the pan has it, never beside it")
{
    reborn::render::gl::Functions* context = glTestContext();

    REQUIRE(context != nullptr);

    static constexpr std::array<uint16_t, reborn::core::fixed::TrigTables::kSineEntries> kSine{};
    static constexpr std::array<uint16_t, reborn::core::fixed::TrigTables::kArctangentEntries> kArctangent{};
    const reborn::core::fixed::TrigTables trig{kSine, kArctangent};
    WallMap map;
    Drawn drawn;

    REQUIRE(drawn.make(*context));
    drawn.renderer->setMapFiles(&map);
    drawn.renderer->setGroundDistance(64);

    scene::FrameSnapshot& snapshot = *drawn.snapshot;

    snapshot.camera = levelCamera(200 * 32);
    snapshot.camera.pose.position.x = WallMap::kAcross * 32;
    snapshot.camera.pose.position.z = WallMap::kAhead * 32;

    // The screen's background the same with a camera's picture and without.
    snapshot.palette[data::kGameColourBase + 0x45] = snapshot.palette[data::kGameColourBase + 0x44];

    // The panel in one colour over the whole frame.
    std::vector<uint8_t> panel = {0x49, 0x01, 0x80, 0x02, 0xE0, 0x01, 0, 0, 0, 0, 0, 0};

    panel.resize(panel.size() + 640 * 480, 40);

    const auto list = std::make_unique<scene::OverlayList>();
    const auto overlayData = std::make_unique<scene::OverlayData>();

    overlayData->loaded = true;
    drawn.renderer->setOverlay(list.get(), overlayData.get());

    // The cockpit with its instruments at the pan's offset, the guided weapon's camera `aside` metres from the near
    // wall's right edge at its top's height, its picture on or off.
    std::vector<uint8_t> rgba;

    const auto capture = [&](int32_t width, int32_t height, int16_t pan, int32_t aside, bool on)
    {
        list->begin(scene::OverlayState{});
        list->setCentre(pan, 0);
        list->setPart(scene::OverlayPart::Cockpit);

        scene::CockpitRecord& record = list->cockpit();

        record.drawn = true;
        record.start = 0;
        record.state = list->state();
        record.pictures = {};
        record.pictures[0] = panel;
        list->picture(panel, 0, 0);
        list->setPart(scene::OverlayPart::None);
        record.instrumentsStart = static_cast<uint16_t>(list->count());
        record.instrumentsState = list->state();
        record.inputs = {};

        scene::RadarScreenInputs& in = record.inputs.screen;

        in.masterMode = reborn::sim::kMasterGround;
        in.aimMode = reborn::sim::FireControl::kAimGuidedBomb;
        in.tvPicture = on;
        in.position = {(WallMap::kAcross + WallMap::kLeft[0] + WallMap::kWide[0] + aside) * 32, WallMap::kTop * 32,
                       WallMap::kAhead * 32};
        in.direction = {0, 0, 0x4000};
        in.aimPoint = in.position;
        in.aimPoint.z += WallMap::kWalls[0] * 32;
        record.trig.emplace(trig);

        scene::InstrumentState state;

        scene::chooseInstruments(list->state(), false, state);
        scene::drawInstruments(*list, *overlayData, {}, record.inputs, false, trig, scene::SlipBalls::Stay, state);
        record.instruments = state;
        record.instrumentsEnd = static_cast<uint16_t>(list->count());
        list->setCentre(0, 0);
        rgba.assign(static_cast<size_t>(width) * static_cast<size_t>(height) * 4, 0);

        return drawn.renderer->capture(snapshot, 0, width, height, rgba);
    };

    // How many pixels of two pictures differ within a box and outside it.
    struct Differing
    {
        int inside = 0;
        int outside = 0;
    };

    const auto differing = [](const std::vector<uint8_t>& a, const std::vector<uint8_t>& b, int width, int height,
                              const modern::TargetBox& box)
    {
        Differing d;

        for (int y = 0; y < height; ++y)
        {
            for (int x = 0; x < width; ++x)
            {
                const Pixel p = at(a, width, height, x, y);
                const Pixel q = at(b, width, height, x, y);
                const bool within =
                    x >= box.left && x < box.left + box.width && y >= box.top && y < box.top + box.height;

                (within ? d.inside : d.outside) += p.r != q.r || p.g != q.g || p.b != q.b ? 1 : 0;
            }
        }

        return d;
    };

    // Straight ahead, and looked to the right: the wall in the screen, the same there, and nowhere else.
    const modern::TargetBox ahead{481, 339, 133, 129};

    REQUIRE(capture(640, 480, 0, 0, false));

    const std::vector<uint8_t> aheadOff = rgba;

    REQUIRE(capture(640, 480, 0, 0, true));

    const std::vector<uint8_t> aheadOn = rgba;
    const Differing straight = differing(aheadOff, aheadOn, 640, 480, ahead);

    CHECK(straight.inside > 2000);
    CHECK(straight.outside == 0);

    const modern::TargetBox moved{161, 339, 133, 129};

    REQUIRE(capture(640, 480, -320, 0, false));

    const std::vector<uint8_t> asideOff = rgba;

    REQUIRE(capture(640, 480, -320, 0, true));

    const Differing aside = differing(asideOff, rgba, 640, 480, moved);

    CHECK(aside.inside == straight.inside);
    CHECK(aside.outside == 0);

    int unlike = 0;

    for (int y = 0; y < ahead.height; ++y)
    {
        for (int x = 0; x < ahead.width; ++x)
        {
            const Pixel p = at(aheadOn, 640, 480, ahead.left + x, ahead.top + y);
            const Pixel q = at(rgba, 640, 480, moved.left + x, moved.top + y);

            unlike += p.r != q.r || p.g != q.g || p.b != q.b ? 1 : 0;
        }
    }

    CHECK(unlike == 0);

    // 21:9, looked to the left: the screen beside the 4:3 frame, cut by the window's edge. The original's choice leaves
    // it out there, so its picture is the one of the instruments drawn beside: as the camera is now, not as it was.
    const modern::TargetBox beside{1181, 381, 99, 146};

    REQUIRE(capture(1280, 540, 320, 0, false));

    const std::vector<uint8_t> besideOff = rgba;

    REQUIRE(capture(1280, 540, 320, 0, true));

    const std::vector<uint8_t> besideOn = rgba;

    CHECK(drawn.renderer->overlayReport().sides);

    const Differing wide = differing(besideOff, besideOn, 1280, 540, beside);

    CHECK(wide.inside > 1000);
    CHECK(wide.outside == 0);
    REQUIRE(capture(1280, 540, 320, 40, true));

    const Differing later = differing(besideOn, rgba, 1280, 540, beside);

    CHECK(later.inside > 200);
    CHECK(later.outside == 0);
    drawn.renderer->setMapFiles(nullptr);
    drawn.renderer->setOverlay(nullptr, nullptr);
}

namespace
{

// A map of one region written here: a valley that rises away from the camera, its two slopes a mesh each.
struct ValleyMap final : reborn::sim::MapFiles
{
    static constexpr int32_t kNear = 3000; // metres from the camera
    std::unique_ptr<reborn::test::MapBytes> region = std::make_unique<reborn::test::MapBytes>();
    std::unique_ptr<reborn::test::MapBytes> subBlock = std::make_unique<reborn::test::MapBytes>();

    ValleyMap()
    {
        region->u16(0);
        region->endTile(region->beginTile(0));
        subBlock->u16(0);

        const reborn::test::MapBytes::TileMark tile = subBlock->beginTile(2);

        for (const int32_t side : {-1, 1})
        {
            reborn::test::SampleMesh mesh;

            const auto corner = [&](int32_t across, int32_t ahead)
            {
                mesh.vertex(static_cast<int16_t>(WallMap::kAhead + kNear + ahead - WallMap::kSubBlock / 2),
                            static_cast<int16_t>(side * across), static_cast<int16_t>((6 * ahead + 4 * across) / 10));
            };

            corner(0, 0);
            corner(1000, 0);
            corner(1000, 1000);
            corner(0, 1000);
            mesh.face({-7973, static_cast<int16_t>(-5315 * side), 13288}, {0, 1, 2, 3});
            subBlock->mesh(mesh);
        }

        subBlock->endTile(tile);

        for (int item = 0; item < 32; ++item)
        {
            subBlock->absent();
        }
    }

    std::span<const uint8_t> mapFile(std::string_view name) override
    {
        return name == data::mapFileName(0, 0, data::MapLevel::Region).view()     ? region->bytes()
               : name == data::mapFileName(0, 0, data::MapLevel::SubBlock).view() ? subBlock->bytes()
                                                                                  : std::span<const uint8_t>{};
    }
};

} // namespace

TEST_CASE("modern ground: the hills' relief joins two pieces' light, finer looks draw gullies, off is the picture as "
          "it was")
{
    reborn::render::gl::Functions* context = glTestContext();

    REQUIRE(context != nullptr);

    ValleyMap map;
    Drawn drawn;

    REQUIRE(drawn.make(*context));
    drawn.renderer->setTables(bandTables());

    for (data::Rgb& entry : drawn.snapshot->palette)
    {
        entry = data::Rgb{120, 140, 100}; // the light alone makes the difference
    }

    drawn.renderer->setMapFiles(&map);
    drawn.renderer->setGroundDistance(64);

    scene::FrameSnapshot& snapshot = *drawn.snapshot;

    snapshot.camera = levelCamera(300 * 32);
    snapshot.camera.pose.position.x = WallMap::kAcross * 32;
    snapshot.camera.pose.position.z = WallMap::kAhead * 32;
    snapshot.timeOfDay.cameraFlags = 0x1000;
    snapshot.timeOfDay.sunDirection = {0x2D41, 0x2D41, 0}; // from the right
    snapshot.timeOfDay.sunLight = 0x3000;
    snapshot.timeOfDay.ambient = 0x1000;

    modern::ModernCamera camera;

    REQUIRE(camera.place(snapshot.camera, modern::CameraTarget{640, 480, 0}));

    // On a slope, so many metres across from the valley's bottom.
    const auto greenAt = [&](int32_t across)
    {
        const int32_t high = 300 + 4 * (across < 0 ? -across : across) / 10;
        float x = 0.0f;
        float y = 0.0f;

        REQUIRE(camera.project(camera.toCamera(camera.relative({(WallMap::kAcross + across) * 32, high * 32,
                                                                (WallMap::kAhead + ValleyMap::kNear + 500) * 32})),
                               x, y));

        return static_cast<int>(drawn.pixel(static_cast<int>(x), static_cast<int>(y)).g);
    };

    const auto step = [&] { return std::abs(greenAt(-20) - greenAt(20)); };

    // How uneven a slope is: the most two places 25 m apart differ.
    const auto rough = [&]
    {
        int most = 0;

        for (int32_t across = 150; across < 850; across += 25)
        {
            most = std::max(most, std::abs(greenAt(across) - greenAt(across + 25)));
        }

        return most;
    };

    REQUIRE(drawn.capture());

    const auto before = drawn.rgba;
    const int apart = step();

    CHECK(apart > 30);
    CHECK(rough() <= 1);

    char log[512] = {};

    REQUIRE_MESSAGE(drawn.renderer->setRelief(modern::Relief::Smooth, log, sizeof log), std::string(log));
    REQUIRE(drawn.capture());
    CHECK_MESSAGE(step() * 8 < apart, step(), " of ", apart);
    CHECK(rough() <= 6); // the light goes over the whole piece: it has corners at its ends only

    REQUIRE_MESSAGE(drawn.renderer->setRelief(modern::Relief::Fine, log, sizeof log), std::string(log));
    REQUIRE(drawn.capture());

    const int fine = rough();

    CHECK(fine > 8);
    REQUIRE(drawn.renderer->setRelief(modern::Relief::Strong));
    REQUIRE(drawn.capture());
    CHECK(rough() > fine);

    // The flat look has none of it, and off again is every pixel as before.
    drawn.renderer->setLook(modern::Look::Flat);
    REQUIRE(drawn.capture());

    const auto flat = drawn.rgba;

    REQUIRE(drawn.renderer->setRelief(modern::Relief::Off));
    REQUIRE(drawn.capture());
    CHECK(drawn.rgba == flat);
    drawn.renderer->setLook(modern::Look::Smooth);
    REQUIRE(drawn.capture());
    CHECK(drawn.rgba == before);
    drawn.renderer->setMapFiles(nullptr);
}

TEST_CASE("modern ground: another relief of the hills in a flight: each piece drawn as it was until it is made anew")
{
    reborn::render::gl::Functions* context = glTestContext();

    REQUIRE(context != nullptr);

    const reborn::render::gl::Functions& f = *context;
    ValleyMap map;
    Drawn drawn;

    REQUIRE(drawn.make(*context));
    drawn.renderer->setMapFiles(&map);
    drawn.renderer->setGroundDistance(64);

    scene::FrameSnapshot& snapshot = *drawn.snapshot;

    snapshot.camera = levelCamera(300 * 32);
    snapshot.camera.pose.position.x = WallMap::kAcross * 32;
    snapshot.camera.pose.position.z = WallMap::kAhead * 32;
    REQUIRE(drawn.capture()); // everything made
    REQUIRE(drawn.renderer->report().ground.chunksPending == 0);

    const auto made = drawn.renderer->report().ground;

    reborn::render::gl::Target target;

    REQUIRE(reborn::render::gl::makeTarget(f, target, 320, 240, 0, true));
    f.bindFramebuffer(reborn::render::gl::kFramebuffer, target.framebuffer);

    uint32_t pictures = 0;

    for (const modern::Relief relief : {modern::Relief::Smooth, modern::Relief::Off})
    {
        CAPTURE(static_cast<int>(relief));
        REQUIRE(drawn.renderer->setRelief(relief));
        drawn.renderer->draw(snapshot, 0, 320, 240);
        CHECK(drawn.renderer->report().ground.chunksPending > 0);
        CHECK(drawn.renderer->report().ground.chunksDrawn == made.chunksDrawn);

        for (pictures = 1; drawn.renderer->report().ground.chunksPending > 0 && pictures < 2000; ++pictures)
        {
            drawn.renderer->draw(snapshot, 0, 320, 240);
            CHECK(drawn.renderer->report().ground.chunksDrawn == made.chunksDrawn);
        }

        CHECK(pictures > 1); // a part at each picture
        CHECK(pictures < 2000);

        // Then nothing more is made; with a larger budget all of it takes fewer pictures.
        const uint64_t all = drawn.renderer->report().ground.chunksMade;

        drawn.renderer->draw(snapshot, 0, 320, 240);
        CHECK(drawn.renderer->report().ground.chunksMade == all);
    }

    drawn.renderer->setGroundBudget(1000000, 1000);
    REQUIRE(drawn.renderer->setRelief(modern::Relief::Smooth));

    uint32_t fewer = 1;

    drawn.renderer->draw(snapshot, 0, 320, 240);

    for (; drawn.renderer->report().ground.chunksPending > 0 && fewer < 2000; ++fewer)
    {
        drawn.renderer->draw(snapshot, 0, 320, 240);
    }

    CHECK(fewer <= pictures);
    f.bindFramebuffer(reborn::render::gl::kFramebuffer, f.windowFramebuffer);
    reborn::render::gl::deleteTarget(f, target);
    drawn.renderer->setMapFiles(nullptr);
}

TEST_CASE(
    "modern: the world with samples of its own in a window that has none, the window's own when they are the same")
{
    namespace gl = reborn::render::gl;
    reborn::render::gl::Functions* context = glTestContext();

    REQUIRE(context != nullptr);

    const gl::Functions& f = *context;
    ValleyMap map;
    Drawn drawn;

    REQUIRE(drawn.make(*context));
    drawn.renderer->setMapFiles(&map);
    drawn.renderer->setGroundDistance(64);

    scene::FrameSnapshot& snapshot = *drawn.snapshot;

    snapshot.camera = levelCamera(300 * 32);
    snapshot.camera.pose.position.x = WallMap::kAcross * 32;
    snapshot.camera.pose.position.z = WallMap::kAhead * 32;
    REQUIRE(drawn.capture());

    const auto draw = [&](int32_t windowSamples)
    {
        gl::Target target;

        REQUIRE(gl::makeTarget(f, target, 320, 240, windowSamples, true));
        f.bindFramebuffer(gl::kFramebuffer, target.framebuffer);
        drawn.renderer->setDepthBits(target.depthBits);
        drawn.renderer->setStencilBits(target.stencilBits);
        drawn.renderer->draw(snapshot, 0, 320, 240);
        gl::resolveTarget(f, target);

        std::vector<uint8_t> rgba(320 * 240 * 4);

        f.pixelStorei(gl::kPackAlignment, 4);
        f.readPixels(0, 0, 320, 240, gl::kRgba, gl::kUnsignedByte, rgba.data());
        f.bindFramebuffer(gl::kFramebuffer, f.windowFramebuffer);
        gl::deleteTarget(f, target);

        return rgba;
    };

    const std::vector<uint8_t> plain = draw(0);

    drawn.renderer->setWorldSamples(0);
    CHECK(draw(0) == plain);
    drawn.renderer->setWorldSamples(4);

    if (!f.features.multisample || f.features.maxSamples < 4)
    {
        CHECK(draw(0) == plain);
        MESSAGE("no multisampled framebuffers here: the world as the window");

        return;
    }

    const std::vector<uint8_t> smooth = draw(0);

    CHECK(smooth != plain);

    // As close to a window of four samples as its own picture is, none of it lost.
    drawn.renderer->setWorldSamples(modern::ModernRenderer::kWindowSamples);

    const std::vector<uint8_t> window = draw(4);

    const auto apart = [&window](const std::vector<uint8_t>& other)
    {
        size_t bytes = 0;

        for (size_t i = 0; i < window.size(); ++i)
        {
            bytes += std::abs(int{window[i]} - int{other[i]}) > 2 ? 1 : 0;
        }

        return bytes;
    };

    CHECK(apart(smooth) * 10 < apart(plain));

    // And a window of four samples with a world of none.
    drawn.renderer->setWorldSamples(0);

    const std::vector<uint8_t> rough = draw(4);

    CHECK(rough != window);
    drawn.renderer->setMapFiles(nullptr);
}

namespace
{
// One region of the map: water where x is below the middle, land (style 1) on the other side, its middle at
// (WallMap::kAcross, 0). All around it is no region: sea.
struct CoastMap final : reborn::sim::MapFiles
{
    std::unique_ptr<reborn::test::MapBytes> region = std::make_unique<reborn::test::MapBytes>();

    CoastMap()
    {
        region->u16(0);

        const reborn::test::MapBytes::TileMark tile = region->beginTile(2);
        const std::array<std::array<int16_t, 2>, 4> west{{{-8192, -8192}, {8192, -8192}, {8192, 0}, {-8192, 0}}};
        const std::array<std::array<int16_t, 2>, 4> east{{{-8192, 0}, {8192, 0}, {8192, 8192}, {-8192, 8192}}};

        region->polygonAt(0, 0x4000, west);
        region->polygonAt(1, 0x4000, east);
        region->endTile(tile);
    }

    std::span<const uint8_t> mapFile(std::string_view name) override
    {
        return name == data::mapFileName(0, 0, data::MapLevel::Region).view() ? region->bytes()
                                                                              : std::span<const uint8_t>{};
    }
};
} // namespace

TEST_CASE("modern ground: the sea's look changes the water alone, as far as the horizon; off is the picture as it was")
{
    reborn::render::gl::Functions* context = glTestContext();

    REQUIRE(context != nullptr);

    CoastMap map;
    Drawn drawn;

    REQUIRE(drawn.make(*context));

    data::PictureTables tables = bandTables();

    for (size_t style = 0; style < data::kGroundStyles; ++style)
    {
        tables.groundStyles[style].colour = static_cast<uint8_t>(0x30 + style);
    }

    drawn.renderer->setTables(tables);

    scene::FrameSnapshot& snapshot = *drawn.snapshot;

    snapshot.palette[data::kGameColourBase + 0x30] = data::Rgb{10, 60, 110};
    snapshot.palette[data::kGameColourBase + 0x31] = data::Rgb{90, 120, 50};
    drawn.renderer->setMapFiles(&map);
    drawn.renderer->setGroundDistance(4);

    constexpr int32_t kHigh = 3000;

    snapshot.camera = levelCamera(kHigh * 32);
    snapshot.camera.pose.position.x = 0x100000; // over the coast
    snapshot.camera.pose.position.z = 0x20000;
    snapshot.timeOfDay.cameraFlags = 0x2;
    snapshot.timeOfDay.sunDirection = {0, 0x1090, 0x3DD1}; // 15 degrees high ahead
    snapshot.timeOfDay.sunLight = 0x4000;

    modern::ModernCamera camera;

    REQUIRE(camera.place(snapshot.camera, modern::CameraTarget{640, 480, 0}));

    // The picture's place of a point of the sea, so many metres to the right and ahead.
    const auto pixelAt = [&](int32_t across, int32_t ahead)
    {
        float x = 0.0f;
        float y = 0.0f;

        REQUIRE(camera.project(camera.toCamera(camera.relative({snapshot.camera.pose.position.x + across * 32, 0,
                                                                snapshot.camera.pose.position.z + ahead * 32})),
                               x, y));

        return drawn.pixel(static_cast<int>(x), static_cast<int>(y));
    };

    const auto light = [](const Pixel& p) { return static_cast<int>(p.r) + p.g + p.b; };
    constexpr int32_t kGlint = 11196; // ahead: where the sea turns the sun to the eye

    REQUIRE(drawn.capture());

    const auto before = drawn.rgba;
    const Pixel land = pixelAt(1000, kGlint);
    const Pixel plain = pixelAt(-1000, kGlint);
    const Pixel far = pixelAt(-150000, 300000);

    CHECK_FALSE(drawn.renderer->report().ground.farSea);

    char log[512] = {};

    for (const modern::Sea sea : {modern::Sea::Soft, modern::Sea::Waves, modern::Sea::Strong})
    {
        CAPTURE(static_cast<int>(sea));
        REQUIRE_MESSAGE(drawn.renderer->setSea(sea, log, sizeof log), std::string(log));

        // Without the points of the ground and with them: a program each.
        for (const uint16_t flags : {uint16_t{0x2}, uint16_t{0xA}})
        {
            snapshot.timeOfDay.cameraFlags = flags;
            REQUIRE(drawn.capture());
            CHECK(drawn.renderer->report().ground.farSea);
            CHECK(light(pixelAt(-1000, kGlint)) > light(plain) + 60); // the sun's glint

            const Pixel still = pixelAt(1000, kGlint);

            CHECK(still.r == land.r); // the land as it was
            CHECK(still.g == land.g);
            CHECK(still.b == land.b);
        }

        snapshot.timeOfDay.cameraFlags = 0x2;

        // Past the ground's reach, where the original's ground was seen: the sea's haze, on both sides of the coast's
        // line, for past the region there is no other.
        const Pixel strip = pixelAt(-150000, 300000);

        CHECK(std::abs(int{strip.r} - far.r) + std::abs(int{strip.g} - far.g) + std::abs(int{strip.b} - far.b) > 40);

        const Pixel other = pixelAt(150000, 300000);

        CHECK(std::abs(int{strip.r} - other.r) <= 2);
        CHECK(std::abs(int{strip.g} - other.g) <= 2);
        CHECK(std::abs(int{strip.b} - other.b) <= 2);
    }

    // The flat look has none of it, and off again is every pixel as before.
    drawn.renderer->setLook(modern::Look::Flat);
    REQUIRE(drawn.capture());

    const auto flat = drawn.rgba;

    REQUIRE(drawn.renderer->setSea(modern::Sea::Off));
    REQUIRE(drawn.capture());
    CHECK(drawn.rgba == flat);
    drawn.renderer->setLook(modern::Look::Smooth);
    REQUIRE(drawn.capture());
    CHECK(drawn.rgba == before);
    drawn.renderer->setMapFiles(nullptr);
}

namespace
{
// The context's functions with what a look makes counted, and a driver that refuses every program when told to.
const reborn::render::gl::Functions* realGl = nullptr;
uint32_t programsLinked = 0;
uint32_t texturesFilled = 0;
bool programsRefused = false;

void REBORN_GL_API countedLinkProgram(reborn::render::gl::GLuint program)
{
    ++programsLinked;
    realGl->linkProgram(program);
}

void REBORN_GL_API countedTexImage2D(reborn::render::gl::GLenum target, reborn::render::gl::GLint level,
                                     reborn::render::gl::GLint internalFormat, reborn::render::gl::GLsizei width,
                                     reborn::render::gl::GLsizei height, reborn::render::gl::GLint border,
                                     reborn::render::gl::GLenum format, reborn::render::gl::GLenum type,
                                     const void* pixels)
{
    ++texturesFilled;
    realGl->texImage2D(target, level, internalFormat, width, height, border, format, type, pixels);
}

void REBORN_GL_API refusingGetProgramiv(reborn::render::gl::GLuint program, reborn::render::gl::GLenum name,
                                        reborn::render::gl::GLint* value)
{
    realGl->getProgramiv(program, name, value);

    if (programsRefused && name == reborn::render::gl::kLinkStatus)
    {
        *value = 0;
    }
}
} // namespace

TEST_CASE("modern ground: another look of the sea in a flight: from the next picture on, whole after any other, "
          "nothing made for the same again")
{
    namespace gl = reborn::render::gl;
    gl::Functions* context = glTestContext();

    REQUIRE(context != nullptr);
    realGl = context;
    programsRefused = false;

    gl::Functions f = *context;

    f.linkProgram = countedLinkProgram;
    f.texImage2D = countedTexImage2D;
    f.getProgramiv = refusingGetProgramiv;

    while (f.getError() != gl::kNoError)
    {
    }

    CoastMap map;
    Drawn drawn;

    REQUIRE(drawn.make(f));

    data::PictureTables tables = bandTables();

    for (size_t style = 0; style < data::kGroundStyles; ++style)
    {
        tables.groundStyles[style].colour = static_cast<uint8_t>(0x30 + style);
    }

    drawn.renderer->setTables(tables);

    scene::FrameSnapshot& snapshot = *drawn.snapshot;

    snapshot.palette[data::kGameColourBase + 0x30] = data::Rgb{10, 60, 110};
    snapshot.palette[data::kGameColourBase + 0x31] = data::Rgb{90, 120, 50};
    drawn.renderer->setMapFiles(&map);
    drawn.renderer->setGroundDistance(4);
    snapshot.camera = levelCamera(300 * 32);
    snapshot.camera.pose.position.x = 0x100000; // over the coast
    snapshot.camera.pose.position.z = 0x20000;
    snapshot.timeOfDay.cameraFlags = 0x2;
    snapshot.timeOfDay.sunDirection = {0, 0x1090, 0x3DD1};
    snapshot.timeOfDay.sunLight = 0x4000;

    constexpr std::array<modern::Sea, 4> kSeas{modern::Sea::Off, modern::Sea::Soft, modern::Sea::Waves,
                                               modern::Sea::Strong};
    std::array<std::vector<uint8_t>, kSeas.size()> whole;

    for (size_t i = 0; i < kSeas.size(); ++i)
    {
        REQUIRE(drawn.renderer->setSea(kSeas[i]));
        REQUIRE(drawn.capture());
        whole[i] = drawn.rgba;

        for (size_t k = 0; k < i; ++k)
        {
            CHECK(whole[i] != whole[k]);
        }
    }

    // A flight's pictures, into a target as a capture's: its depth passes too, so that every edge falls alike.
    gl::Target target;

    REQUIRE(gl::makeTarget(f, target, 640, 480, 0, true));

    const auto draw = [&]
    {
        f.bindFramebuffer(gl::kFramebuffer, target.framebuffer);
        drawn.renderer->setDepthBits(16);
        drawn.renderer->setStencilBits(target.stencilBits);
        drawn.renderer->draw(snapshot, 0, 640, 480);

        std::vector<uint8_t> rgba(640 * 480 * 4);

        f.pixelStorei(gl::kPackAlignment, 4);
        f.readPixels(0, 0, 640, 480, gl::kRgba, gl::kUnsignedByte, rgba.data());
        f.bindFramebuffer(gl::kFramebuffer, f.windowFramebuffer);

        return rgba;
    };

    // The bottom rows (the first of them): the water and the land before the eye.
    const auto near = [](const std::vector<uint8_t>& rgba)
    { return std::vector<uint8_t>(rgba.begin(), rgba.begin() + 640 * 100 * 4); };
    const uint32_t chunks = drawn.renderer->report().ground.chunksMade;

    for (size_t from = 0; from < kSeas.size(); ++from)
    {
        for (size_t to = 0; to < kSeas.size(); ++to)
        {
            CAPTURE(from);
            CAPTURE(to);
            REQUIRE(drawn.renderer->setSea(kSeas[from]));
            draw();
            REQUIRE(drawn.renderer->setSea(kSeas[to]));
            CHECK(near(draw()) == near(whole[to])); // the very next picture
            draw(); // from off: the rest of the map looked at and its water given to the chip, once

            const uint32_t programs = programsLinked;
            const uint32_t textures = texturesFilled;

            REQUIRE(drawn.renderer->setSea(kSeas[to]));
            CHECK(near(draw()) == near(whole[to]));
            CHECK(programsLinked == programs);
            CHECK(texturesFilled == textures);
            REQUIRE(drawn.capture());
            CHECK(drawn.rgba == whole[to]); // whatever was before
        }
    }

    CHECK(drawn.renderer->report().ground.chunksMade == chunks); // the land stays as it is

    // From off the far sea comes in when the map's regions have been looked at, one a picture.
    REQUIRE(drawn.renderer->setSea(modern::Sea::Off));
    draw();
    REQUIRE(drawn.renderer->setSea(modern::Sea::Soft));
    draw();
    CHECK_FALSE(drawn.renderer->report().ground.farSea);

    uint32_t pictures = 1;

    for (; !drawn.renderer->report().ground.farSea && pictures < 600; ++pictures)
    {
        draw();
    }

    CHECK(pictures < 600);

    // A driver that refuses it: said, and the flight goes on with the sea off; then as if nothing had been.
    programsRefused = true;

    char log[512] = {};

    CHECK_FALSE(drawn.renderer->setSea(modern::Sea::Strong, log, sizeof log));
    CHECK(std::string(log).find("program") != std::string::npos);
    CHECK(near(draw()) == near(whole[0]));
    REQUIRE(drawn.capture());
    CHECK(drawn.rgba == whole[0]);
    programsRefused = false;
    REQUIRE(drawn.renderer->setSea(modern::Sea::Strong));
    REQUIRE(drawn.capture());
    CHECK(drawn.rgba == whole[3]);
    CHECK(f.getError() == gl::kNoError);
    gl::deleteTarget(f, target);
    drawn.renderer->setMapFiles(nullptr);
}

TEST_CASE("modern objects: soft smoke over the picture, its fire the brighter side, off is the picture as it was")
{
    reborn::render::gl::Functions* context = glTestContext();

    REQUIRE(context != nullptr);

    Drawn drawn;

    REQUIRE(drawn.make(*context));

    data::PictureTables tables = bandTables();

    for (auto& pattern : tables.fillPatterns)
    {
        pattern.fill(0xF);
    }

    drawn.renderer->setTables(tables);

    const auto made = std::make_unique<ShadowScene>();

    made->models.trig = &made->trig;
    drawn.renderer->setObjectModels(&made->models, nullptr);

    scene::FrameSnapshot& snap = *drawn.snapshot;

    snap.view = scene::ViewKind::Outside;
    snap.palette.fill(data::Rgb{0, 90, 0});
    snap.palette[data::kGameColourBase + 0x8] = data::Rgb{84, 84, 84};
    snap.palette[modern::kEngineColourBase + 0x8] = data::Rgb{84, 84, 84};
    snap.palette[modern::kEngineColourBase + 0xC] = data::Rgb{252, 84, 84};
    snap.palette[modern::kEngineColourBase + 0xE] = data::Rgb{252, 252, 84};
    snap.timeOfDay.cameraFlags = 0x2;
    snap.timeOfDay.ambient = 0x2000;
    snap.timeOfDay.sunDirection = {0, 0x4000, 0};
    snap.objectCount = 0;
    snap.plumeCount = 1;
    snap.plumes[0] = scene::DrawnPlume{};
    snap.plumes[0].size = 40;
    snap.plumes[0].age = 100;
    snap.plumes[0].position = snap.camera.pose.position;
    snap.plumes[0].position.x += (int32_t{snap.camera.pose.axes.axis[2].x} * 2000) >> 14;
    snap.plumes[0].position.y += (int32_t{snap.camera.pose.axes.axis[2].y} * 2000) >> 14;
    snap.plumes[0].position.z += (int32_t{snap.camera.pose.axes.axis[2].z} * 2000) >> 14;
    REQUIRE(drawn.capture());

    const auto before = drawn.rgba;
    char log[512] = {};
    std::vector<uint8_t> soft;

    for (const modern::Smoke smoke : {modern::Smoke::Soft, modern::Smoke::Strong})
    {
        CAPTURE(static_cast<int>(smoke));
        REQUIRE_MESSAGE(drawn.renderer->setSmoke(smoke, log, sizeof log), log);
        REQUIRE(drawn.capture());
        CHECK(drawn.rgba != before);
        CHECK(drawn.rgba != soft);
        soft = drawn.rgba;

        // The fire at its source: red and yellow; the corner of the picture as it was.
        const Pixel fire = drawn.pixel(320, 240);

        CHECK(fire.r > 150);
        CHECK(fire.r > fire.b + 60);

        const Pixel corner = drawn.pixel(5, 5);
        const Pixel was = at(before, 640, 480, 5, 5);

        CHECK(same(corner,
                   data::Rgb{static_cast<uint8_t>(was.r), static_cast<uint8_t>(was.g), static_cast<uint8_t>(was.b)}));
    }

    // The flat look has none of it, and off again is every pixel as before.
    drawn.renderer->setLook(modern::Look::Flat);
    REQUIRE(drawn.capture());

    const auto flat = drawn.rgba;

    REQUIRE(drawn.renderer->setSmoke(modern::Smoke::Off));
    REQUIRE(drawn.capture());
    CHECK(drawn.rgba == flat);
    drawn.renderer->setLook(modern::Look::Smooth);
    REQUIRE(drawn.capture());
    CHECK(drawn.rgba == before);
    drawn.renderer->setObjectModels(nullptr, nullptr);
}

TEST_CASE("modern objects: a soft cloud's piece: dark on its flat side, light above, nothing under it, soft at its rim")
{
    namespace gl = reborn::render::gl;
    reborn::render::gl::Functions* context = glTestContext();

    REQUIRE(context != nullptr);

    const reborn::render::gl::Functions& f = *context;
    gl::Target target;

    REQUIRE(gl::makeTarget(f, target, 640, 480));

    // Looking along the world's z.
    scene::ViewCamera from;

    from.pose.axes.axis[0] = {0x4000, 0, 0};
    from.pose.axes.axis[1] = {0, -0x4000, 0};
    from.pose.axes.axis[2] = {0, 0, 0x4000};
    from.rect.set(0, 0, 640, 480);
    from.corners = scene::cockpitCorners(from.rect, 100, 100);

    modern::ModernCamera camera;

    REQUIRE(camera.place(from, modern::CameraTarget{640, 480, modern::kFieldOfViewOriginal}));

    std::array<float, 16> projection{};

    camera.matrix(100.0f, 100000.0f, projection);

    const auto smoke = std::make_unique<modern::SoftSmoke>();
    const auto painter = std::make_unique<modern::SmokePainter>();

    for (const modern::Smoke look : {modern::Smoke::Soft, modern::Smoke::Strong})
    {
        CAPTURE(static_cast<int>(look));

        char log[512] = {};

        REQUIRE_MESSAGE(painter->create(f, look, log, sizeof log), log);
        smoke->begin(camera, look);

        modern::CloudPuff puff;

        puff.at = {0.0f, 0.0f, 10000.0f};
        puff.wide = puff.high = 1500.0f;
        puff.share = 1.0f;
        puff.top = {0.8f, 0.8f, 0.8f, 0.0f};
        puff.under = {0.4f, 0.4f, 0.4f, 0.0f};
        puff.strong = look == modern::Smoke::Strong;
        smoke->cloud(puff);
        smoke->sort();
        REQUIRE(smoke->count() == 1);
        f.bindFramebuffer(gl::kFramebuffer, target.framebuffer);
        f.viewport(0, 0, 640, 480);
        f.disable(gl::kDepthTest);
        f.clearColor(0.0f, 0.0f, 1.0f, 1.0f);
        f.clear(gl::kColorBufferBit);
        f.enable(gl::kBlend);
        painter->draw(*smoke, modern::smokeLight(camera, {0.0f, 1.0f, 0.0f}, true, look), projection);
        f.disable(gl::kBlend);

        std::vector<uint8_t> rgba(640 * 480 * 4);

        f.readPixels(0, 0, 640, 480, gl::kRgba, gl::kUnsignedByte, rgba.data());
        painter->destroy();

        const int high = static_cast<int>(1500.0f / 10000.0f * camera.pixelsY);
        const Pixel low = at(rgba, 640, 480, 320, 240 - high / 10);
        const Pixel top = at(rgba, 640, 480, 320, 240 - high / 2);

        CHECK(top.r > low.r + 30);
        CHECK(low.r > 60);
        CHECK(top.b < 250);
        CHECK(same(at(rgba, 640, 480, 320, 240 + high), data::Rgb{0, 0, 255}));
        CHECK(same(at(rgba, 640, 480, 320, 240 - 2 * high), data::Rgb{0, 0, 255}));

        // Upwards it thins out in no step larger than a few shades.
        int last = at(rgba, 640, 480, 320, 240 - high / 2).r;

        for (int y = 240 - high / 2; y > 240 - 2 * high; --y)
        {
            CAPTURE(y);

            const int here = at(rgba, 640, 480, 320, y).r;

            CHECK(here >= last - 40);
            last = here;
        }
    }

    gl::deleteTarget(f, target);
    CHECK(f.getError() == gl::kNoError);
}

TEST_CASE("modern objects: a soft flame is brighter than what is behind it, the most at its middle, soft at its rim")
{
    reborn::render::gl::Functions* context = glTestContext();

    REQUIRE(context != nullptr);

    Drawn drawn;

    REQUIRE(drawn.make(*context));

    data::PictureTables tables = bandTables();

    for (auto& pattern : tables.fillPatterns)
    {
        pattern.fill(0x5);
    }

    for (size_t i = 0; i < tables.colourRamps.size(); ++i)
    {
        tables.colourRamps[i] = static_cast<uint8_t>(i & 0xF);
    }

    drawn.renderer->setTables(tables);

    const auto made = std::make_unique<ShadowScene>();

    made->models.trig = &made->trig;

    const reborn::test::FlameBytes bytes = reborn::test::FlameSample{}.bytes();
    data::Model model;

    REQUIRE(model.open(bytes) == data::ModelError::None);

    constexpr uint32_t kFlame = 3;

    made->models.models[kFlame] = model;
    made->models.present[kFlame] = true;
    made->models.kinds[kFlame].hasShape = true;
    made->models.kinds[kFlame].radius = 60;
    made->models.kinds[kFlame].drawDistance = 3000;
    drawn.renderer->setObjectModels(&made->models, nullptr);

    scene::FrameSnapshot& snap = *drawn.snapshot;

    snap.view = scene::ViewKind::Outside;
    snap.palette.fill(data::Rgb{0, 40, 80});
    snap.palette[modern::kEngineColourBase + 0xE] = data::Rgb{252, 252, 84};
    snap.palette[modern::kEngineColourBase + 0xF] = data::Rgb{252, 252, 252};
    snap.timeOfDay.cameraFlags = 0x2;
    snap.timeOfDay.ambient = 0x2000;
    snap.objectCount = 0;
    REQUIRE(drawn.capture());

    const auto empty = drawn.rgba;

    // Across the view, 4000 units before the eye: its tail to the view's left.
    const auto& axes = snap.camera.pose.axes;

    snap.objectCount = 1;

    scene::DrawnObject& o = snap.objects[0];

    o = scene::DrawnObject{};
    o.id = 9;
    o.kind = kFlame;
    o.drawn.axes = axes;
    o.drawn.position = snap.camera.pose.position;
    o.drawn.position.x += (int32_t{axes.axis[2].x} * 4000) >> 14;
    o.drawn.position.y += (int32_t{axes.axis[2].y} * 4000) >> 14;
    o.drawn.position.z += (int32_t{axes.axis[2].z} * 4000) >> 14;
    REQUIRE(drawn.capture());

    const auto faces = drawn.rgba;
    const bool facesSeen = faces != empty; // not in the check: its text would be both pictures

    CHECK(facesSeen);
    REQUIRE(drawn.renderer->setSmoke(modern::Smoke::Soft));
    REQUIRE(drawn.capture());

    const bool softSeen = drawn.rgba != faces;

    CHECK(softSeen);

    const int x = 300;
    const Pixel middle = drawn.pixel(x, 240);
    const Pixel was = at(empty, 640, 480, x, 240);

    CHECK(middle.r > was.r + 60);
    CHECK(middle.g > was.g + 60);

    // Down from its middle it only fades, in no step larger than a few shades.
    int last = middle.r;

    for (int y = 241; y < 300; ++y)
    {
        CAPTURE(y);

        const int here = drawn.pixel(x, y).r;

        CHECK(here <= last + 8);
        CHECK(here >= last - 40);
        last = here;
    }

    CHECK(last == at(empty, 640, 480, x, 299).r);
    REQUIRE(drawn.renderer->setSmoke(modern::Smoke::Off));
    REQUIRE(drawn.capture());

    const bool asBefore = drawn.rgba == faces;

    CHECK(asBefore);
    drawn.renderer->setObjectModels(nullptr, nullptr);
}

namespace
{

// A map of one region written here: a ridge along z, 40 m to each side and 20 m high, its two slopes a mesh.
struct RidgeMap final : reborn::sim::MapFiles
{
    std::unique_ptr<reborn::test::MapBytes> region = std::make_unique<reborn::test::MapBytes>();
    std::unique_ptr<reborn::test::MapBytes> subBlock = std::make_unique<reborn::test::MapBytes>();

    RidgeMap()
    {
        region->region(1, 20);

        reborn::test::SampleMesh mesh;

        for (const int16_t z : {int16_t{-400}, int16_t{400}})
        {
            mesh.vertex(z, -40, 0);
            mesh.vertex(z, 0, 20);
            mesh.vertex(z, 40, 0);
        }

        mesh.face({0, -7327, 14654}, {0, 3, 4, 1});
        mesh.face({0, 7327, 14654}, {1, 4, 5, 2});
        subBlock->u16(0);

        const reborn::test::MapBytes::TileMark tile = subBlock->beginTile(1);

        subBlock->mesh(mesh);
        subBlock->endTile(tile);

        for (int item = 0; item < 32; ++item)
        {
            subBlock->absent();
        }
    }

    std::span<const uint8_t> mapFile(std::string_view name) override
    {
        return name == data::mapFileName(0, 0, data::MapLevel::Region).view()     ? region->bytes()
               : name == data::mapFileName(0, 0, data::MapLevel::SubBlock).view() ? subBlock->bytes()
                                                                                  : std::span<const uint8_t>{};
    }
};

} // namespace

TEST_CASE("modern objects: a shadow lies on both slopes of a ridge, each pixel darkened once, off is the picture as "
          "it was")
{
    reborn::render::gl::Functions* context = glTestContext();

    REQUIRE(context != nullptr);

    RidgeMap map;
    Drawn drawn;

    REQUIRE(drawn.make(*context));
    drawn.renderer->setLook(modern::Look::Smooth);

    data::PictureTables tables = bandTables();

    tables.fillPatterns[8] = {0x05, 0x0A, 0x05, 0x0A, 0x05, 0x0A, 0x05, 0x0A}; // the shadow's: half its pixels

    for (data::MeshStyleRecord& style : tables.meshStyles)
    {
        style = {0x40, 0x40, 16}; // not the shadow's colour
    }

    tables.fillPatterns[16] = {0x0F, 0x0F, 0x0F, 0x0F, 0x0F, 0x0F, 0x0F, 0x0F};
    drawn.renderer->setTables(tables);
    drawn.renderer->setMapFiles(&map);

    const auto made = std::make_unique<ShadowScene>();
    ShadowScene& s = *made;

    s.model.write();
    REQUIRE(s.models.models[ShadowScene::kKind].open(std::span<const uint8_t>(s.model.bytes.data(), s.model.size)) ==
            data::ModelError::None);
    s.models.present[ShadowScene::kKind] = true;
    s.models.trig = &s.trig;

    data::ObjectKind& kind = s.models.kinds[ShadowScene::kKind];

    kind.hasShape = true;
    kind.radius = 20;
    kind.drawDistance = 3000;
    drawn.renderer->setObjectModels(&s.models, &map);

    // Over the crest, the sun a little to one side; looking straight down from beside the object.
    constexpr int32_t kCrest = 0x40000;
    scene::FrameSnapshot& snap = *drawn.snapshot;

    snap.view = scene::ViewKind::Outside;
    snap.camera.pose.axes.axis[0] = {0x4000, 0, 0};
    snap.camera.pose.axes.axis[1] = {0, 0, -0x4000};
    snap.camera.pose.axes.axis[2] = {0, -0x4000, 0};
    snap.camera.pose.position = {kCrest - 100, 2600, kCrest - 100};

    for (data::Rgb& entry : snap.palette)
    {
        entry = data::Rgb{120, 160, 100};
    }

    snap.palette[10] = data::Rgb{0, 0, 0}; // the shadow's colour
    snap.timeOfDay.ambient = 0x2000;
    snap.timeOfDay.sunLight = 0x2000;
    snap.timeOfDay.sunDirection = {0x0A00, 0x3D00, 0x0A00};
    snap.objectCount = 1;

    scene::DrawnObject& o = snap.objects[0];

    o.id = 1;
    o.kind = ShadowScene::kKind;
    o.flags = 0;
    o.drawn.axes.axis[0] = {0x4000, 0, 0};
    o.drawn.axes.axis[1] = {0, 0x4000, 0};
    o.drawn.axes.axis[2] = {0, 0, 0x4000};
    o.drawn.position = {kCrest, 640 + 900, kCrest};

    snap.timeOfDay.cameraFlags = 0x3000;
    REQUIRE(drawn.capture());

    const std::vector<uint8_t> lit = drawn.rgba;

    snap.timeOfDay.cameraFlags = 0x3001;
    REQUIRE(drawn.capture());

    const std::vector<uint8_t> flat = drawn.rgba;

    CHECK(drawn.renderer->report().objects.shadowPieces == 0);

    reborn::render::gl::Target target;

    REQUIRE(reborn::render::gl::makeTarget(*context, target, 640, 480, 0, true));

    const bool stencil = target.stencilBits > 0;

    reborn::render::gl::deleteTarget(*context, target);

    // How many pixels are darkened once (their colour times `left`), and otherwise.
    const auto count = [&](float left, size_t& once, size_t& other)
    {
        once = other = 0;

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

                const auto part = [&](int v) { return static_cast<uint8_t>(static_cast<float>(v) * left + 0.5f); };

                (same(after, data::Rgb{part(before.r), part(before.g), part(before.b)}, 1) ? once : other) += 1;
            }
        }
    };

    size_t once = 0;
    size_t other = 0;

    count(0.5f, once, other);

    const size_t flatOnes = once;
    char log[512] = {};
    size_t softOnes = 0;

    for (const modern::GroundShadows shadows : {modern::GroundShadows::Soft, modern::GroundShadows::Strong})
    {
        CAPTURE(static_cast<int>(shadows));

        const bool strong = shadows == modern::GroundShadows::Strong;

        REQUIRE_MESSAGE(drawn.renderer->setGroundShadows(shadows, log, sizeof log), log);
        REQUIRE(drawn.capture());
        CHECK(drawn.renderer->report().objects.shadowPieces >= 2);
        count(strong ? 1.0f - modern::kStrongShadowShare : 0.5f, once, other);
        MESSAGE("shadowed pixels: flat " << flatOnes << ", on the ground " << once << " once, " << other
                                         << " otherwise");
        CHECK(once > 2000);
        CHECK(drawn.rgba != flat); // that one hangs at the height of the crest

        // Without a stencil the depth keeps them to once, but for some along the crest, where two pieces meet.
        CHECK(other <= (stencil ? 0 : once / 100));
        CHECK((softOnes == 0 || softOnes == once)); // the same place, darker
        softOnes = once;

        // On both sides of the crest.
        modern::ModernCamera camera;

        REQUIRE(camera.place(snap.camera, modern::CameraTarget{640, 480, 0}));

        for (const int32_t aside : {-90, 0, 90})
        {
            float x = 0.0f;
            float y = 0.0f;
            const int32_t under = 640 - (aside < 0 ? -aside : aside) / 2;
            const reborn::core::fixed::Vector3i place{kCrest - 150 + aside, under, kCrest - 150};

            REQUIRE(camera.project(camera.toCamera(camera.relative(place)), x, y));

            const Pixel before = at(lit, 640, 480, static_cast<int>(x), static_cast<int>(y));
            const Pixel after = drawn.pixel(static_cast<int>(x), static_cast<int>(y));

            CAPTURE(aside);
            CHECK(after.g < before.g);
        }
    }

    // The flat look keeps the original's, and off again is every pixel as before.
    drawn.renderer->setLook(modern::Look::Flat);
    REQUIRE(drawn.capture());
    CHECK(drawn.renderer->report().objects.shadowPieces == 0);
    drawn.renderer->setLook(modern::Look::Smooth);
    REQUIRE(drawn.renderer->setGroundShadows(modern::GroundShadows::Off));
    REQUIRE(drawn.capture());
    CHECK(drawn.rgba == flat);
    drawn.renderer->setObjectModels(nullptr, nullptr);
    drawn.renderer->setMapFiles(nullptr);
}
