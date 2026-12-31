// The relief of the modern picture's hills (src/render/modern/HillRelief.cpp; render-modern.md "The hills' relief"):
// the light and the colour of two pieces of the map meet at their border, also over a region's, and nothing else
// changes; the tile of the finer looks repeats.
#include "render/modern/HillRelief.h"

#include "unit/Test.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace modern = reborn::render::modern;
namespace scene = reborn::scene;

namespace
{
struct Ground
{
    std::vector<scene::GroundVertex> corners;
    std::vector<uint32_t> indices;

    // A piece of 1 km from `x` on, leaning to one side: two triangles.
    void add(float x, float nx, float shade, scene::GroundKind kind = scene::GroundKind::MeshNear)
    {
        const uint32_t first = static_cast<uint32_t>(corners.size());

        for (const auto& [px, pz] : {std::array{x, 0.0f}, {x + 1000.0f, 0.0f}, {x + 1000.0f, 1000.0f}, {x, 1000.0f}})
        {
            scene::GroundVertex v;

            v.x = px;
            v.y = 200.0f;
            v.z = pz;
            v.kind = static_cast<float>(kind);
            v.nx = nx;
            v.ny = 0.8f;
            v.shade = shade;
            v.centreX = x + 500.0f;
            v.centreZ = 500.0f;
            corners.push_back(v);
        }

        for (const uint32_t i : {0u, 1u, 2u, 0u, 2u, 3u})
        {
            indices.push_back(first + i);
        }
    }
};

std::vector<scene::GroundVertex> joined(const Ground& ground, const Ground* beside = nullptr)
{
    const auto seams = std::make_unique<modern::HillSeams>();
    std::vector<scene::GroundVertex> corners = ground.corners;
    std::vector<uint32_t> placeOf(corners.size());

    seams->begin();

    if (beside != nullptr)
    {
        seams->addNeighbours(beside->corners, beside->indices);
    }

    seams->findPlaces(corners, placeOf);
    seams->gather(corners, ground.indices);
    seams->apply(corners, placeOf);
    CHECK_FALSE(seams->full());

    return corners;
}

bool same(const scene::GroundVertex& a, const scene::GroundVertex& b)
{
    return a.nx == b.nx && a.ny == b.ny && a.nz == b.nz && a.shade == b.shade;
}
} // namespace

TEST_CASE("hill relief: two pieces meet in one light and one colour, away from the border each has its own")
{
    Ground ground;

    ground.add(0.0f, -0.6f, 90.0f);
    ground.add(1000.0f, 0.6f, 100.0f);

    const std::vector<scene::GroundVertex> made = joined(ground);

    for (const auto& [a, b] : {std::array<size_t, 2>{1, 4}, {2, 7}}) // the corners at the border
    {
        CHECK(made[a].nx == doctest::Approx(0.0f));
        CHECK(made[a].ny == doctest::Approx(1.0f));
        CHECK(made[a].shade == doctest::Approx(95.0f));
        CHECK(made[b].nx == doctest::Approx(0.0f));
        CHECK(made[b].shade == doctest::Approx(95.0f));
    }

    for (const size_t away : {0u, 3u, 5u, 6u})
    {
        CHECK(same(made[away], ground.corners[away]));
    }
}

TEST_CASE("hill relief: a piece of the region beside does the same as one of its own")
{
    Ground both;

    both.add(32000.0f, -0.6f, 90.0f);
    both.add(33000.0f, 0.6f, 100.0f);

    Ground own;

    own.add(32000.0f, -0.6f, 90.0f);

    Ground beside;

    beside.add(33000.0f, 0.6f, 100.0f);
    beside.add(60000.0f, 0.6f, 100.0f); // too far to be kept

    const std::vector<scene::GroundVertex> expected = joined(both);
    const std::vector<scene::GroundVertex> made = joined(own, &beside);

    for (size_t i = 0; i < made.size(); ++i)
    {
        CHECK(same(made[i], expected[i]));
    }

    const auto seams = std::make_unique<modern::HillSeams>();

    seams->begin();
    seams->addNeighbours(beside.corners, beside.indices);
    CHECK(seams->neighbourCount() == 2);
}

TEST_CASE("hill relief: a piece alone, and the far and low faces, stay as they are")
{
    Ground ground;

    ground.add(0.0f, -0.6f, 90.0f);
    ground.add(1000.0f, 0.6f, 100.0f, scene::GroundKind::MeshFar);

    const std::vector<scene::GroundVertex> made = joined(ground);

    for (size_t i = 0; i < made.size(); ++i)
    {
        CHECK(same(made[i], ground.corners[i]));
    }
}

TEST_CASE("hill relief: the tile's slopes go over its edges and add up to none")
{
    constexpr size_t kSide = modern::kReliefTile;
    std::vector<uint8_t> tile(4 * kSide * kSide);
    std::vector<float> work(2 * kSide * kSide);

    modern::makeReliefTile(tile, work);

    double across = 0.0;
    double up = 0.0;
    int least = 255;
    int most = 0;
    int inside = 0; // the most two pixels side by side differ
    int edge = 0;

    for (size_t y = 0; y < kSide; ++y)
    {
        for (size_t x = 0; x < kSide; ++x)
        {
            const auto red = [&](size_t px) { return static_cast<int>(tile[4 * (y * kSide + px % kSide)]); };

            across += red(x);
            up += tile[4 * (y * kSide + x) + 1];
            least = red(x) < least ? red(x) : least;
            most = red(x) > most ? red(x) : most;

            const int step = red(x + 1) > red(x) ? red(x + 1) - red(x) : red(x) - red(x + 1);
            int& kept = x + 1 == kSide ? edge : inside;

            kept = step > kept ? step : kept;
        }
    }

    const double count = static_cast<double>(kSide * kSide);

    CHECK(across / count == doctest::Approx(127.5).epsilon(0.02));
    CHECK(up / count == doctest::Approx(127.5).epsilon(0.02));
    CHECK(least < 90);
    CHECK(most > 165);
    CHECK(edge <= inside);
}
