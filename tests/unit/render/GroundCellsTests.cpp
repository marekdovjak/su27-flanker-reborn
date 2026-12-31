// A region's ground in cells (src/render/modern/GroundCells.cpp; render-modern.md "The ground in cells"): what a view
// may show is all sent, the styles in the order they lie over one another, most of the rest left out.
#include "render/modern/GroundCells.h"

#include "unit/Test.h"

#include <array>
#include <cstdint>
#include <vector>

namespace modern = reborn::render::modern;
namespace scene = reborn::scene;

namespace
{
struct Region
{
    std::vector<scene::GroundVertex> vertices;
    std::vector<uint16_t> indices;
};

uint32_t next(uint32_t& state)
{
    state = state * 1664525u + 1013904223u;
    return state >> 8;
}

float within(uint32_t& state, float least, float most)
{
    return least + (most - least) * static_cast<float>(next(state) % 10000u) / 10000.0f;
}

// Triangles of a few hundred metres all over the region, a style's together, each of a tile of 4 km; the vertices'
// `spare` counts the triangles.
Region regionOf(size_t styles, size_t each, bool meshes)
{
    Region region;
    uint32_t state = 7;

    for (size_t style = 0; style < styles; ++style)
    {
        for (size_t t = 0; t < each; ++t)
        {
            const float x = within(state, -32000.0f, 32000.0f);
            const float z = within(state, -32000.0f, 32000.0f);

            for (int k = 0; k < 3; ++k)
            {
                scene::GroundVertex v;

                v.x = x + within(state, -400.0f, 400.0f);
                v.y = meshes ? within(state, 0.0f, 900.0f) : 0.0f;
                v.z = z + within(state, -400.0f, 400.0f);
                v.kind = meshes ? (t % 3 == 0 ? 4.0f : 3.0f) : (style == 1 ? 1.0f : (style == 2 ? 2.0f : 0.0f));
                v.style = meshes ? -1.0f : static_cast<float>(style);
                v.centreX = static_cast<float>(static_cast<int32_t>((x + 32768.0f) / 4096.0f)) * 4096.0f - 30720.0f;
                v.centreZ = static_cast<float>(static_cast<int32_t>((z + 32768.0f) / 4096.0f)) * 4096.0f - 30720.0f;
                v.levelOrRadius = meshes ? 2000.0f : 4.0f;
                v.spare = static_cast<float>(region.indices.size() / 3);
                region.indices.push_back(static_cast<uint16_t>(region.vertices.size()));
                region.vertices.push_back(v);
            }
        }
    }

    return region;
}

// From 1200 m over the region's middle to the north, 20 degrees down.
modern::ModernCamera cameraOver()
{
    modern::ModernCamera camera;

    camera.axes = {modern::Vec3{1.0f, 0.0f, 0.0f}, modern::Vec3{0.0f, -0.9397f, -0.3420f},
                   modern::Vec3{0.0f, -0.3420f, 0.9397f}};
    camera.width = 640;
    camera.height = 360;
    camera.centreX = 320.0f;
    camera.centreY = 180.0f;
    camera.pixelsX = camera.pixelsY = 400.0f;

    return camera;
}

bool shows(const modern::ModernCamera& camera, const modern::DepthPass& pass, const modern::Vec3& offset,
           const scene::GroundVertex& v)
{
    float x = 0.0f;
    float y = 0.0f;
    const modern::Vec3 at = camera.toCamera({offset.x + v.x * 32.0f, offset.y + v.y * 32.0f, offset.z + v.z * 32.0f});

    return at.z >= pass.nearPlane && at.z <= pass.farPlane && camera.project(at, x, y) && x >= 0.0f && x <= 640.0f &&
           y >= 0.0f && y <= 360.0f;
}
} // namespace

TEST_CASE("modern ground in cells: a view gets all it may show, the styles in their order, little of the rest")
{
    const modern::ModernCamera camera = cameraOver();
    const modern::Vec3 offset{0.0f, -1200.0f * 32.0f, 0.0f};

    for (const bool meshes : {false, true})
    {
        CAPTURE(meshes);

        const Region region = regionOf(6, 1500, meshes);
        modern::GroundCells cells;

        REQUIRE(cells.make(region.vertices, region.indices, meshes));
        CHECK(cells.indexCount() == region.indices.size());

        for (const modern::DepthPass& pass :
             {modern::DepthPass{8.0f, 4096.0f * 32.0f}, modern::DepthPass{4096.0f * 32.0f, 400000.0f * 32.0f}})
        {
            CAPTURE(pass.farPlane);

            modern::GroundView view = modern::groundView(camera, pass, offset, 2.0f);

            view.reach = {90000.0f, 40000.0f, 20000.0f};
            view.meshReach = 20000.0f;
            view.points = false;
            view.farSets = false;

            std::vector<uint16_t> out(cells.indexCount());
            const size_t count = cells.choose(view, out);

            REQUIRE(count % 3 == 0);
            CHECK(count < cells.indexCount() / 2);

            std::vector<bool> sent(region.indices.size() / 3);
            float style = -1.0f;

            for (size_t i = 0; i < count; i += 3)
            {
                const scene::GroundVertex& v = region.vertices[out[i]];
                const auto triangle = static_cast<size_t>(v.spare);

                CHECK_FALSE(sent[triangle]);
                sent[triangle] = true;
                CHECK(out[i] == region.indices[3 * triangle]); // its corners in their order
                CHECK(out[i + 2] == region.indices[3 * triangle + 2]);
                CHECK(v.style >= style);
                style = v.style;
                CHECK(v.kind != 2.0f); // the points
                CHECK(v.kind != 4.0f); // the far sets
            }

            size_t seen = 0;

            for (size_t t = 0; t < sent.size(); ++t)
            {
                const scene::GroundVertex& a = region.vertices[region.indices[3 * t]];
                const float x = a.centreX;
                const float z = a.centreZ;
                const bool drawn = a.kind != 2.0f && a.kind != 4.0f && x * x + z * z + 1200.0f * 1200.0f <= 4.0e8f;
                const bool ahead = shows(camera, pass, offset, a) ||
                                   shows(camera, pass, offset, region.vertices[region.indices[3 * t + 1]]) ||
                                   shows(camera, pass, offset, region.vertices[region.indices[3 * t + 2]]);

                if (drawn && ahead)
                {
                    ++seen;
                    CHECK(sent[t]);
                }
            }

            CHECK(seen > 10);
        }
    }
}

TEST_CASE("modern ground in cells: the meshes that neither come nor go first, the others after them, none twice")
{
    const modern::ModernCamera camera = cameraOver();
    const modern::Vec3 offset{0.0f, -1200.0f * 32.0f, 0.0f};
    const Region region = regionOf(6, 1500, true);
    modern::GroundCells cells;

    REQUIRE(cells.make(region.vertices, region.indices, true));

    modern::GroundView view = modern::groundView(camera, {8.0f, 400000.0f * 32.0f}, offset, 2.0f);

    view.reach = {90000.0f, 40000.0f, 20000.0f};
    view.meshReach = 20000.0f;
    view.farSets = false;

    std::vector<uint16_t> plain(cells.indexCount());
    const size_t all = cells.choose(view, plain);

    // 13 km from the eye: two of the cells ahead lie within it whole, their farthest middles 12,002 m away (10,240 and
    // 6,144 m across the ground, 1,200 m down); the next ends at 14.5 km.
    for (const float whole : {0.0f, 13000.0f, 1.0e6f})
    {
        CAPTURE(whole);
        view.meshWhole = whole;

        std::vector<uint16_t> out(cells.indexCount());
        size_t first = 0;
        const size_t count = cells.chooseMeshes(view, out, first);

        CHECK(count == all); // the same ones
        CHECK((first == 0) == (whole == 0.0f));
        CHECK((first == count) == (whole == 1.0e6f));

        std::vector<bool> sent(region.indices.size() / 3);

        for (size_t i = 0; i < count; i += 3)
        {
            const scene::GroundVertex& v = region.vertices[out[i]];

            CHECK_FALSE(sent[static_cast<size_t>(v.spare)]);
            sent[static_cast<size_t>(v.spare)] = true;

            if (i < first)
            {
                const float x = v.centreX;
                const float z = v.centreZ;

                CHECK(x * x + z * z <= whole * whole);
            }
        }

        for (size_t i = 0; i < all; i += 3)
        {
            CHECK(sent[static_cast<size_t>(region.vertices[plain[i]].spare)]);
        }
    }
}

TEST_CASE("modern ground in cells: a list without room for a range is left without it, no part none")
{
    const Region region = regionOf(2, 200, false);
    modern::GroundCells cells;

    REQUIRE(cells.make(region.vertices, region.indices, false));

    modern::GroundView all;

    all.reach = {1.0e6f, 1.0e6f, 1.0e6f};

    std::vector<uint16_t> out(cells.indexCount());

    CHECK(cells.choose(all, out) == region.indices.size()); // no side cuts
    CHECK(cells.choose(all, {out.data(), 30}) <= 30);
    REQUIRE(cells.make(region.vertices, {}, false));
    CHECK(cells.rangeCount() == 0);
    CHECK(cells.choose(all, out) == 0);
}
