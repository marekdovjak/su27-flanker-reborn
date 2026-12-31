// The modern renderer's parts without a context (render-modern.md "Tests"): its camera (the original's projection at
// 640 x 480, the vertical field of view kept on wider targets, the field of view's setting, positions relative in 64
// bits, the matrix), the depth's passes and the bands' slices on tables the tests write. Portable: every platform,
// Symbian included.
#include "data/PictureTables.h"
#include "render/modern/ModernCamera.h"
#include "render/modern/SkyBackdrop.h"
#include "scene/PictureLooks.h"
#include "scene/Views.h"
#include "unit/Test.h"

#include <array>
#include <cstdint>
#include <span>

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

    // The axis slid (the menu's scene): each point of the picture so many pixels to the right, nothing else.
    modern::ModernCamera slid;

    REQUIRE(slid.place(view, modern::CameraTarget{1280, 720, modern::kFieldOfViewOriginal, 200.0f}));
    CHECK(slid.centreX == wide.centreX + 200.0f);
    CHECK(slid.centreY == wide.centreY);
    CHECK(closeTo(slid.tangentX(700.0f), wide.tangentX(500.0f), 1e-6f));
    CHECK(closeTo(slid.tangentY(100.0f), wide.tangentY(100.0f), 1e-6f));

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

TEST_CASE("modern ground: a far hill at most a third lighter than the ground at the horizon, its hue kept")
{
    // The day's and the dusk's colours are under the most by themselves: untouched to the bit.
    const std::array<float, 3> day = {1 / 255.0f, 122 / 255.0f, 108 / 255.0f};

    CHECK(modern::farHillColour(day, data::Rgb{40, 98, 47}) == day);

    const std::array<float, 3> dusk = {33 / 255.0f, 101 / 255.0f, 91 / 255.0f};

    CHECK(modern::farHillColour(dusk, data::Rgb{30, 79, 36}) == dusk);

    // At night one nearly four times as light as the ground: held, each channel by the same share.
    const std::array<float, 3> night = {15 / 255.0f, 42 / 255.0f, 40 / 255.0f};
    const std::array<float, 3> held = modern::farHillColour(night, data::Rgb{5, 12, 6});
    const auto light = [](const std::array<float, 3>& c) { return 0.299f * c[0] + 0.587f * c[1] + 0.114f * c[2]; };

    CHECK(closeTo(light(held), 1.35f * light({5 / 255.0f, 12 / 255.0f, 6 / 255.0f}), 1.0e-4f));
    CHECK(closeTo(held[0] * night[1], held[1] * night[0], 1.0e-5f));
    CHECK(closeTo(held[2] * night[1], held[1] * night[2], 1.0e-5f));

    // From high up the ground at the horizon is lighter: the same hill stays as it is.
    CHECK(modern::farHillColour(night, data::Rgb{20, 52, 56}) == night);

    // Over black ground, and a black hill.
    CHECK(modern::farHillColour(night, data::Rgb{}) == std::array<float, 3>{});
    CHECK(modern::farHillColour({}, data::Rgb{}) == std::array<float, 3>{});
}
