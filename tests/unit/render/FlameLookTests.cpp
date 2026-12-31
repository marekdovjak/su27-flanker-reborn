// The soft flames without GL (src/render/modern/FlameLook.cpp; render-modern.md "The soft flames"): which models are a
// flame and their layers' ends, widths and densities; the pieces of one along its axis, as dense from the side as from
// behind, never finer than the pixels.
#include "render/modern/FlameLook.h"

#include "scene/FrameSnapshot.h"
#include "unit/Test.h"
#include "unit/render/FlameSample.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>

namespace data = reborn::data;
namespace modern = reborn::render::modern;
namespace scene = reborn::scene;
using reborn::test::FlameSample;

namespace
{
constexpr int16_t kOne = 0x4000;

bool closeTo(float a, float b, float within)
{
    return a - b <= within && b - a <= within;
}

std::array<float, data::kFillPatterns> shares()
{
    std::array<float, data::kFillPatterns> out{};

    out[FlameSample::kPattern] = 0.25f;

    return out;
}

modern::FlameShape flameOf(const FlameSample& sample, bool part = false)
{
    const reborn::test::FlameBytes bytes = sample.bytes();
    data::Model model;

    REQUIRE(model.open(bytes) == data::ModelError::None);

    return modern::flameShape(model.root(), model.root().faceCount(), shares(), part);
}

// At the world's origin, looking along z.
modern::ModernCamera forward()
{
    scene::ViewCamera from;

    from.pose.axes.axis[0] = {kOne, 0, 0};
    from.pose.axes.axis[1] = {0, -kOne, 0};
    from.pose.axes.axis[2] = {0, 0, kOne};
    from.rect.set(0, 0, 640, 480);
    from.corners = scene::cockpitCorners(from.rect, 100, 100);

    modern::ModernCamera camera;

    REQUIRE(camera.place(from, modern::CameraTarget{640, 480, modern::kFieldOfViewOriginal}));

    return camera;
}

// How much of what is behind it a picture of the pieces covers at a place of the view's plane there (the shader's own
// sum, without the flicker), and how many there are.
struct Covered
{
    float share = 0.0f;
    size_t pieces = 0;
};

Covered covered(const modern::FlamePlace& place, float x, float y, modern::Smoke look = modern::Smoke::Soft)
{
    const modern::ModernCamera camera = forward();
    const auto smoke = std::make_unique<modern::SoftSmoke>();

    smoke->begin(camera, look);
    modern::addFlame(*smoke, camera, flameOf(FlameSample{}), place, look);
    smoke->sort();

    float left = 1.0f;
    Covered out;

    for (size_t i = 0; i < smoke->count(); ++i)
    {
        const std::span<const modern::SmokeVertex, 4> piece = smoke->piece(i);

        if (piece[0].above != modern::kFlameAbove)
        {
            continue;
        }

        ++out.pieces;

        const float side = 0.5f * (piece[1].at.x - piece[0].at.x);
        const float dx = (x - 0.5f * (piece[1].at.x + piece[0].at.x)) / side;
        const float dy = (y - 0.5f * (piece[2].at.y + piece[1].at.y)) / side;
        const float inside = 1.0f - dx * dx - dy * dy;

        left *= inside > 0.0f ? 1.0f - piece[0].share * inside * inside : 1.0f;
    }

    out.share = 1.0f - left;

    return out;
}

// A flame before the eye: seen from the side (its tail to the right) or from behind.
modern::FlamePlace placed(bool fromBehind, float away)
{
    modern::FlamePlace place;

    if (fromBehind)
    {
        place.axes = {modern::Vec3{0.0f, 0.0f, 1.0f}, modern::Vec3{0.0f, 1.0f, 0.0f}, modern::Vec3{-1.0f, 0.0f, 0.0f}};
    }
    else
    {
        place.axes = {modern::Vec3{-1.0f, 0.0f, 0.0f}, modern::Vec3{0.0f, 1.0f, 0.0f}, modern::Vec3{0.0f, 0.0f, -1.0f}};
    }

    place.origin = {0.0f, 0.0f, away};
    place.colours.fill({1.0f, 1.0f, 0.5f, 1.0f});

    return place;
}
} // namespace

TEST_CASE("soft flames: a flame is all see-through in fire's colours and long backwards; its layers by the colours")
{
    const modern::FlameShape flame = flameOf(FlameSample{});

    REQUIRE(flame.count == 2);
    CHECK(flame.layers[0].colour == FlameSample::kYellow);
    CHECK(flame.layers[1].colour == FlameSample::kWhite);
    CHECK(closeTo(flame.layers[0].from, 0.0f, 0.01f));
    CHECK(closeTo(flame.layers[0].to, -1600.0f, 0.01f));
    CHECK(closeTo(flame.layers[1].to, -800.0f, 0.01f));
    CHECK(closeTo(flame.layers[0].dense, 0.25f, 0.001f));

    for (const modern::FlameLayer& layer : {flame.layers[0], flame.layers[1]})
    {
        CHECK(closeTo(layer.widest, 100.0f, 0.1f));
        CHECK(closeTo(layer.radius.front(), 100.0f, 0.1f));
        CHECK(closeTo(layer.radius[modern::FlameLayer::kPlaces / 2], 50.0f, 0.1f));
        CHECK(closeTo(layer.radius.back(), 0.0f, 0.1f));
    }

    FlameSample smoke; // a grey layer

    smoke.inner = 0x90F;
    CHECK(flameOf(smoke).count == 0);

    FlameSample solid; // faces that are not seen through

    solid.second = 0x0F04;
    CHECK(flameOf(solid).count == 0);

    FlameSample red;

    red.inner = 0x14;
    CHECK(flameOf(red).count == 2);

    FlameSample ahead; // a lamp's beam: as much before its middle as behind it

    ahead.forward = 1600;
    CHECK(flameOf(ahead).count == 0);

    // A face or two are a flame only within one.
    const reborn::test::FlameBytes bytes = FlameSample{}.bytes();
    data::Model model;

    REQUIRE(model.open(bytes) == data::ModelError::None);
    CHECK(modern::flameShape(model.root(), 2, shares(), false).count == 0);
    CHECK(modern::flameShape(model.root(), 2, shares(), true).count == 1);
}

TEST_CASE("soft flames: as dense from the side as from behind, about the faces' own density, gone past its rim")
{
    // Where both layers are seen through twice: 1 - 0.75^4 of what is behind is covered.
    const Covered side = covered(placed(false, 8000.0f), 160.0f, 0.0f);
    const Covered behind = covered(placed(true, 8000.0f), 0.0f, 0.0f);

    CHECK(side.pieces > 20);
    CHECK(side.share > 0.6f);
    CHECK(side.share < 0.9f);
    CHECK(closeTo(side.share, behind.share, 0.12f));
    CHECK(covered(placed(false, 8000.0f), 160.0f, 150.0f).share == 0.0f);
    CHECK(covered(placed(false, 8000.0f), 1800.0f, 0.0f).share == 0.0f);

    // Thinner towards its end, where the white one is over.
    CHECK(covered(placed(false, 8000.0f), 1200.0f, 0.0f).share < side.share);

    // Evenly along it: no piece stands out.
    const float here = covered(placed(false, 8000.0f), 300.0f, 0.0f).share;

    for (float x = 304.0f; x < 360.0f; x += 4.0f)
    {
        CAPTURE(x);
        CHECK(closeTo(covered(placed(false, 8000.0f), x, 0.0f).share, here, 0.04f));
    }
}

TEST_CASE("soft flames: farther off fewer pieces, as they thin out; a share of it, and none of nothing")
{
    const Covered near = covered(placed(false, 8000.0f), 160.0f, 0.0f);
    const Covered far = covered(placed(false, 400000.0f), 160.0f, 0.0f);

    CHECK(far.pieces > 0);
    CHECK(far.pieces < near.pieces / 2);
    CHECK(far.share < near.share);

    modern::FlamePlace half = placed(false, 8000.0f);

    half.share = 0.5f;
    CHECK(covered(half, 160.0f, 0.0f).share < near.share);
    half.share = 0.0f;
    CHECK(covered(half, 160.0f, 0.0f).pieces == 0);

    // Shrunk to nothing (an afterburner that is off).
    modern::FlamePlace off = placed(false, 8000.0f);

    off.axes = {};
    CHECK(covered(off, 160.0f, 0.0f).pieces == 0);
}
