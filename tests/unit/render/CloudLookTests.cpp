// The soft clouds without GL (src/render/modern/CloudLook.cpp, SoftSmoke::cloud; render-modern.md "The soft clouds"):
// an outline filled with pieces, none outside it; the pieces upright, dark on the cloud's flat side and light above,
// light for an eye over it and dark for one under it; fewer and wider ones far away; the eye in one: a haze.
#include "render/modern/CloudLook.h"

#include "scene/FrameSnapshot.h"
#include "unit/Test.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>

namespace modern = reborn::render::modern;
namespace scene = reborn::scene;

namespace
{
constexpr int16_t kOne = 0x4000;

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

// Four bulges of 1000 on the corners of an outline of 8000 x 4000.
constexpr std::array<modern::Vec3, 4> kOutline{
    {{-4000.0f, 0.0f, -2000.0f}, {4000.0f, 0.0f, -2000.0f}, {4000.0f, 0.0f, 2000.0f}, {-4000.0f, 0.0f, 2000.0f}}};

modern::CloudShape bulges()
{
    modern::CloudShape shape;

    for (const modern::Vec3& v : kOutline)
    {
        shape.pieces[shape.count++] = {v.x, 0.0f, v.z, 1000.0f, 1000.0f};
    }

    return shape;
}

modern::CloudPlace placeAt(float x, float y, float z)
{
    modern::CloudPlace place;

    place.at = {x, y, z};
    place.top = {0.67f, 0.67f, 0.67f, 0.0f}; // about the game's by day
    place.under = {0.55f, 0.55f, 0.55f, 0.0f};
    place.sun = {0.0f, 1.0f, 0.0f};

    return place;
}

bool closeTo(float a, float b, float within)
{
    return a - b <= within && b - a <= within;
}

// The mean red of a piece's lower or upper two corners.
int redOf(std::span<const modern::SmokeVertex, 4> piece, bool upper)
{
    int sum = 0;

    for (const modern::SmokeVertex& v : piece)
    {
        sum += (v.roundY < 0.0f) == upper ? v.colour[0] : 0;
    }

    return sum / 2;
}
} // namespace

TEST_CASE("soft clouds: an outline is filled between its bulges, nothing outside it, within the room")
{
    modern::CloudShape shape = bulges();

    modern::fillCloud(shape, kOutline);
    CHECK(shape.middle == 1000.0f);
    CHECK(shape.count > 20);
    CHECK(shape.count < modern::CloudShape::kMostPieces);

    for (size_t i = 4; i < shape.count; ++i)
    {
        const modern::CloudPiece& p = shape.pieces[i];

        CHECK(p.x > -4000.0f);
        CHECK(p.x < 4000.0f);
        CHECK(p.z > -2000.0f);
        CHECK(p.z < 2000.0f);
        CHECK(p.high < 1000.0f); // under the bulges
    }

    // Every place of the outline near a piece.
    for (float z = -1900.0f; z < 2000.0f; z += 200.0f)
    {
        for (float x = -3900.0f; x < 4000.0f; x += 200.0f)
        {
            float least = 1.0e12f;

            for (size_t i = 0; i < shape.count; ++i)
            {
                const float dx = shape.pieces[i].x - x;
                const float dz = shape.pieces[i].z - z;

                least = dx * dx + dz * dz < least ? dx * dx + dz * dz : least;
            }

            CHECK(least < 1000.0f * 1000.0f);
        }
    }

    // Tiny bulges in a wide outline: as many as there is room for, and an end. None, or of no size: as it was.
    modern::CloudShape tiny;

    tiny.pieces[0] = {0.0f, 0.0f, 0.0f, 0.001f};
    tiny.count = 1;
    modern::fillCloud(tiny, kOutline);
    CHECK(tiny.count == modern::CloudShape::kMostPieces);

    modern::CloudShape flat;

    flat.count = 1;
    modern::fillCloud(flat, kOutline);
    CHECK(flat.count == 1);

    modern::CloudShape none;

    modern::fillCloud(none, kOutline);
    CHECK(none.count == 0);

    modern::CloudShape alone = bulges();

    modern::fillCloud(alone, {});
    CHECK(alone.count == 4);
}

TEST_CASE("soft clouds: a piece is upright, dark on the flat side, light above; its light side by the eye's height")
{
    const modern::ModernCamera camera = forward();
    const auto smoke = std::make_unique<modern::SoftSmoke>();
    modern::CloudShape one;

    one.pieces[0] = {0.0f, 0.0f, 0.0f, 1000.0f, 1000.0f};
    one.count = 1;
    one.middle = 1000.0f;

    for (const modern::Smoke look : {modern::Smoke::Soft, modern::Smoke::Strong})
    {
        CAPTURE(static_cast<int>(look));

        // Level with the eye.
        smoke->begin(camera, look);
        addCloud(*smoke, camera, one, placeAt(3000.0f, 0.0f, 20000.0f), look);
        smoke->sort();
        REQUIRE(smoke->count() == 1);

        const auto piece = smoke->piece(0);

        CHECK(redOf(piece, true) > redOf(piece, false) + 50);

        for (const modern::SmokeVertex& v : piece)
        {
            CHECK(v.share > 0.3f); // seen through
            CHECK(v.share < 0.7f);

            // Its own mark; whole above the flat side, gone below it.
            const float mark = look == modern::Smoke::Strong ? modern::kDeepCloudAbove : modern::kCloudAbove;

            CHECK((v.above - mark > 1.0f) == (v.roundY < 0.0f));
            CHECK((v.above - mark < 0.0f) == (v.roundY > 0.0f));
        }

        // High over the eye its dark side is seen; far under it its light one.
        const auto middleOf = [&](float y)
        {
            smoke->begin(camera, look);
            addCloud(*smoke, camera, one, placeAt(0.0f, y, 30000.0f), look);
            smoke->sort();
            REQUIRE(smoke->count() == 1);

            return (redOf(smoke->piece(0), true) + redOf(smoke->piece(0), false)) / 2;
        };

        CHECK(middleOf(-12000.0f) > middleOf(12000.0f) + 8);
    }

    // Out of the view, and past the eye: nothing.
    smoke->begin(camera, modern::Smoke::Soft);
    addCloud(*smoke, camera, one, placeAt(60000.0f, 0.0f, 20000.0f), modern::Smoke::Soft);
    addCloud(*smoke, camera, one, placeAt(0.0f, 0.0f, -20000.0f), modern::Smoke::Soft);
    CHECK(smoke->count() == 0);

    // The eye in it: the haze over the view alone.
    addCloud(*smoke, camera, one, placeAt(0.0f, -10.0f, 20.0f), modern::Smoke::Soft);
    REQUIRE(smoke->count() == 1);
    CHECK(smoke->piece(0)[0].roundX == 0.0f);
    CHECK(smoke->piece(0)[0].roundY == 0.0f);
    CHECK(smoke->piece(0)[0].above > modern::kDeepCloudAbove);
}

TEST_CASE("soft clouds: far away a cloud is fewer, wider and denser pieces, none of them going at once")
{
    const modern::ModernCamera camera = forward();
    const auto smoke = std::make_unique<modern::SoftSmoke>();
    modern::CloudShape shape = bulges();

    modern::fillCloud(shape, kOutline);

    const auto piecesAt = [&](float z)
    {
        smoke->begin(camera, modern::Smoke::Soft);
        addCloud(*smoke, camera, shape, placeAt(0.0f, 0.0f, z), modern::Smoke::Soft);

        return smoke->count();
    };

    CHECK(piecesAt(20000.0f) == shape.count);

    const size_t half = (shape.count + 1) / 2;
    const size_t fourth = (shape.count + 3) / 4;

    CHECK(piecesAt(70000.0f) == half);
    CHECK(piecesAt(200000.0f) == fourth);

    // From near to far the cloud's shares together change by little in every step.
    const auto together = [&]
    {
        float sum = 0.0f;

        for (size_t i = 0; i < smoke->count(); ++i)
        {
            sum += smoke->piece(i)[0].share;
        }

        return sum;
    };

    (void)piecesAt(20000.0f);

    float last = together();

    for (float z = 20500.0f; z < 200000.0f; z += 500.0f)
    {
        CAPTURE(z);
        (void)piecesAt(z);

        const float now = together();

        CHECK(closeTo(now, last, 0.06f * last));
        last = now;
    }
}
