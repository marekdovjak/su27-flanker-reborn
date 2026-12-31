// The shadows on the ground's shape (src/render/modern/ShadowGround.h): the faces a shadow falls on, over a made map
// of a ridge with two slopes.
#include "render/modern/ShadowGround.h"

#include "../data/MapSample.h"

#include <doctest/doctest.h>

#include <array>
#include <cmath>
#include <memory>
#include <string_view>

using namespace reborn;
using render::modern::ShadowCut;
using render::modern::ShadowGround;
using render::modern::ShadowPiece;
using render::modern::Vec3;

namespace
{
constexpr float kMetre = 32.0f;
constexpr int32_t kCentre = 0x40000; // of the sub-block 0, 0 (world units)

// A ridge along z in the sub-block 0, 0: from the sea level at x = -400 m up to 200 m at x = 0 and down again at 400 m.
struct RidgeMap final : sim::MapFiles
{
    std::unique_ptr<test::MapBytes> region = std::make_unique<test::MapBytes>();
    std::unique_ptr<test::MapBytes> block = std::make_unique<test::MapBytes>();

    explicit RidgeMap(bool ridge = true)
    {
        region->region(1, 200);

        test::SampleMesh mesh;

        for (const int16_t z : {int16_t{-1000}, int16_t{1000}})
        {
            mesh.vertex(z, -400, 0);
            mesh.vertex(z, 0, 200);
            mesh.vertex(z, 400, 0);
        }

        // (z, x, y) normals; the corners as the original's faces go round.
        mesh.face({0, -7327, 14654}, {0, 3, 4, 1});
        mesh.face({0, 7327, 14654}, {1, 4, 5, 2});
        block->u16(0);

        const test::MapBytes::TileMark tile = block->beginTile(ridge ? 1 : 0);

        if (ridge)
        {
            block->mesh(mesh);
        }

        block->endTile(tile);

        for (int item = 0; item < 32; ++item)
        {
            block->absent();
        }
    }

    std::span<const uint8_t> mapFile(std::string_view name) override
    {
        return name == data::mapFileName(0, 0, data::MapLevel::Region).view()     ? region->bytes()
               : name == data::mapFileName(0, 0, data::MapLevel::SubBlock).view() ? block->bytes()
                                                                                  : std::span<const uint8_t>();
    }
};

struct Shadow
{
    RidgeMap map;
    sim::Ground ground;
    std::unique_ptr<ShadowGround> shape = std::make_unique<ShadowGround>();
    std::array<ShadowPiece, ShadowGround::kMaxPieces> pieces;
    size_t count = 0;
    core::fixed::Vector3i camera{};

    explicit Shadow(bool ridge = true) : map(ridge), ground(map)
    {
        shape->setMap(&map);
    }

    // Metres from the sub-block's centre; the camera a little aside.
    void cast(float x, float y, float z, float radius, const Vec3& sun)
    {
        camera = {kCentre + 3000, 9000, kCentre - 5000};
        at = {(x * kMetre) - 3000.0f, y * kMetre - 9000.0f, z * kMetre + 5000.0f};
        count = shape->under(ground, camera, at, radius * kMetre, sun, pieces);
    }

    // Where the ray along the sun through a place (metres from what throws) meets the piece; false: cut away.
    bool meets(const ShadowPiece& piece, const Vec3& off, const Vec3& sun, Vec3& metres) const
    {
        const Vec3 from{at.x + off.x * kMetre, at.y + off.y * kMetre, at.z + off.z * kMetre};
        const float by = (dot(piece.normal, from) - piece.level) / dot(piece.normal, sun);
        const Vec3 p{from.x - sun.x * by, from.y - sun.y * by, from.z - sun.z * by};

        for (size_t i = 0; i < piece.cutCount; ++i)
        {
            if (dot(piece.cuts[i].inward, p) < piece.cuts[i].from)
            {
                return false;
            }
        }

        metres = {(p.x + 3000.0f) / kMetre, (p.y + 9000.0f) / kMetre, (p.z - 5000.0f) / kMetre};

        return true;
    }

    Vec3 at{};
};

float ridgeHeight(float x)
{
    const float away = std::fabs(x);

    return away > 400.0f ? 0.0f : 200.0f - away * 0.5f;
}
} // namespace

TEST_CASE("shadow ground: without a mesh one piece at sea level, uncut")
{
    Shadow s(false);

    s.cast(50.0f, 90.0f, 20.0f, 12.0f, {0.3f, 0.8f, 0.1f});
    REQUIRE(s.count == 1);
    CHECK(s.pieces[0].cutCount == 0);
    CHECK(s.pieces[0].normal.y == 1.0f);
    CHECK(s.pieces[0].level == -9000.0f);
}

TEST_CASE("shadow ground: over one slope one uncut piece in the slope's plane")
{
    Shadow s;

    s.cast(-200.0f, 160.0f, 0.0f, 12.0f, {-0.1f, 0.9f, 0.05f});
    REQUIRE(s.count == 1);
    CHECK(s.pieces[0].cutCount == 0);
    CHECK(s.pieces[0].normal.x == doctest::Approx(-0.44721f).epsilon(0.001));
    CHECK(s.pieces[0].normal.y == doctest::Approx(0.89443f).epsilon(0.001));
}

TEST_CASE("shadow ground: every ray along the sun falls on the ground, over the crest and the foot too")
{
    Shadow s;
    size_t crossings = 0;

    for (const Vec3 sun : {Vec3{0.0f, 1.0f, 0.0f}, Vec3{0.35f, 0.9f, 0.2f}, Vec3{-0.3f, 0.8f, -0.4f}})
    {
        for (float x = -520.0f; x <= 520.0f; x += 13.0f)
        {
            s.cast(x, ridgeHeight(x) + 40.0f, 5.0f, 12.0f, sun);
            REQUIRE(s.count >= 1);
            crossings += s.count > 1 ? 1 : 0;

            for (int i = 0; i < 49; ++i)
            {
                const Vec3 off{static_cast<float>(i % 7 - 3) * 3.7f, 0.0f, static_cast<float>(i / 7 - 3) * 3.7f};

                // The highest place the ray meets: what lies under it nobody sees.
                float highest = -1.0e9f;
                float where = 0.0f;

                for (size_t p = 0; p < s.count; ++p)
                {
                    Vec3 hit;

                    if (s.meets(s.pieces[p], off, sun, hit) && hit.y > highest)
                    {
                        highest = hit.y;
                        where = hit.x;
                    }
                }

                CAPTURE(x);
                CAPTURE(sun.x);
                CAPTURE(i);
                CHECK(std::fabs(highest - ridgeHeight(where)) < 0.2f);
            }
        }
    }

    CHECK(crossings > 10);
}

TEST_CASE("shadow ground: a slope turned away from the sun takes none, nor one above what throws it")
{
    Shadow s;

    // The sun low in the west (-x): the east slope lies in the ridge's own shade.
    s.cast(300.0f, 90.0f, 0.0f, 10.0f, {-0.95f, 0.3f, 0.0f});

    for (size_t i = 0; i < s.count; ++i)
    {
        CHECK(s.pieces[i].normal.x <= 0.0f);
    }

    // Under the ground, a cellar as it were: the slopes are over it.
    s.cast(0.0f, -100.0f, 0.0f, 10.0f, {0.0f, 1.0f, 0.0f});
    CHECK(s.count == 0);
}
