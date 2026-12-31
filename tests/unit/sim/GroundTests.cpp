// sim's ground on meshes and blocks written here (data's MapSample.h): the height of a mesh's face as the original
// finds it (its slips included), the ground's height and a region's coarse height from the blocks, absent and damaged
// blocks; every platform. The game's own map against the references: GroundGameTests.cpp; against the original's
// own routines: tests/unit/fsimcode/GroundOriginalTests.cpp.
#include "sim/Ground.h"

#include "unit/Test.h"
#include "unit/data/MapSample.h"

#include <array>
#include <cstdint>
#include <new>
#include <span>
#include <string_view>
#include <type_traits>

using namespace reborn::data;
using namespace reborn::sim;
using reborn::core::fixed::Vector3i;
using reborn::core::x86::DivisionFault;
using reborn::test::MapBytes;
using reborn::test::SampleMesh;

namespace
{
// A mesh of two triangles over a square of 100 m: y = 10 + x / 10 + z / 5 (the normal (-2, -1, 10) as (z, x, y)).
SampleMesh squareMesh()
{
    SampleMesh mesh;

    mesh.vertex(0, 0, 10);
    mesh.vertex(0, 100, 20);
    mesh.vertex(100, 0, 30);
    mesh.vertex(100, 100, 40);
    mesh.face({-2, -1, 10}, {0, 2, 1}); // z + x <= 100
    mesh.face({-2, -1, 10}, {1, 2, 3}); // z + x >= 100

    return mesh;
}

MapBytes g_meshBytes;
MapBytes g_whole;

// The mesh written and opened (its item in g_meshBytes).
TerrainMesh written(const SampleMesh& sample)
{
    g_meshBytes.clear();
    g_meshBytes.mesh(sample);

    TerrainMesh mesh;
    const MapError error = mesh.open(g_meshBytes.bytes().subspan(2));

    CHECK(error == MapError::None);

    return mesh;
}

MeshHeight heightOf(const SampleMesh& sample, int16_t z, int16_t x)
{
    return meshHeightAt(written(sample), z, x);
}

bool foundAt(const SampleMesh& sample, int16_t z, int16_t x, int16_t height)
{
    const MeshHeight found = heightOf(sample, z, x);

    return found.found && found.height == height && found.fault == DivisionFault::None;
}

bool noneAt(const SampleMesh& sample, int16_t z, int16_t x)
{
    const MeshHeight found = heightOf(sample, z, x);

    return !found.found && found.fault == DivisionFault::None;
}

// Map files by name, written by the tests; counts the look-ups.
class SampleFiles final : public MapFiles
{
public:
    static constexpr size_t kFiles = 6;

    void reset()
    {
        count_ = 0;
        lookUps = 0;
    }

    MapBytes& add(std::string_view name)
    {
        names_[count_] = name;
        files_[count_].clear();

        return files_[count_++];
    }

    std::span<const uint8_t> mapFile(std::string_view name) override
    {
        ++lookUps;

        for (size_t i = 0; i < count_; ++i)
        {
            if (names_[i] == name)
            {
                return files_[i].bytes();
            }
        }

        return {};
    }

    size_t lookUps = 0;

private:
    std::array<std::string_view, kFiles> names_{};
    std::array<MapBytes, kFiles> files_{};
    size_t count_ = 0;
};

SampleFiles g_files;

// A new ground over g_files, in static storage: its kept blocks are more than a Symbian thread's stack should carry.
Ground& freshGround()
{
    static_assert(std::is_trivially_destructible_v<Ground>);

    alignas(Ground) static unsigned char storage[sizeof(Ground)];

    return *new (storage) Ground(g_files);
}

// A region's cell value at (z, x) of the block coordinates, and a quarter's.
void setCell(MapBytes& region, uint16_t z, uint16_t x, int16_t metres)
{
    region.set16(MapBytes::kHeightsAt + 0x22 + 2 * (((x & 0xF) << 4) | (z & 0xF)), static_cast<uint16_t>(metres));
}

void setQuarter(MapBytes& region, uint16_t z, uint16_t x, int16_t metres)
{
    region.set16(MapBytes::kHeightsAt + 2 + 2 * ((x & 0xC) | ((z & 0xC) >> 2)), static_cast<uint16_t>(metres));
}

// The world coordinate of a point `metres` from the centre of the sub-block of block coordinate `block`.
int32_t world(uint16_t block, int32_t metres)
{
    return mapBlockCentre(block, MapLevel::SubBlock) + metres * 32;
}

// The world coordinate of the middle of the cell of block coordinate `block` (0..0x7FFF).
int32_t cell(int32_t block)
{
    return (block << 17) + 0x10000;
}

// The map of these tests: region 000000 with heights (cell (2, 2) at 300 m, others 0) and its sub-block 0 with the
// square mesh; region 001000 without heights; sub-block 0000002 cut short; region ffffff with heights and its
// sub-block f with a flat mesh at 77 m around the point (-1, -1).
void writeMap()
{
    g_files.reset();

    MapBytes& region = g_files.add("000000.map");

    region.region(1, 0);
    setCell(region, 2, 2, 300);
    setCell(region, 6, 2, 300);
    setCell(region, 9, 2, 300);
    setCell(region, 3, 2, 2001);
    setCell(region, 4, 2, -5);
    setCell(region, 5, 2, 2000);
    setQuarter(region, 2, 2, 1500);

    const std::array<SampleMesh, 1> square{squareMesh()};

    g_files.add("0000000.map").subBlock(square);

    g_files.add("001000.map").region(0);

    MapBytes& damaged = g_files.add("0000002.map");

    damaged.subBlock(square);

    const size_t cut = damaged.size() - 3;

    damaged.clear();
    g_whole.clear();
    g_whole.subBlock(square);

    for (const uint8_t b : g_whole.first(cut))
    {
        damaged.u8(b);
    }

    MapBytes& last = g_files.add("ffffff.map");

    last.region(1, 0);
    setCell(last, 0xFFFF, 0xFFFF, 12);

    SampleMesh flat;

    flat.vertex(8100, 8100, 77);
    flat.vertex(8100, 8400, 77);
    flat.vertex(8400, 8100, 77);
    flat.face({0, 0, 1}, {0, 2, 1});

    const std::array<SampleMesh, 1> flats{flat};

    g_files.add("fffffff.map").subBlock(flats);
}
} // namespace

TEST_CASE("ground: a mesh's height on its faces' planes")
{
    const SampleMesh square = squareMesh();

    CHECK(foundAt(square, 50, 50, 25));
    CHECK(foundAt(square, 10, 80, 20));
    CHECK(foundAt(square, 90, 90, 37));
    CHECK(foundAt(square, 0, 0, 10));     // a corner
    CHECK(foundAt(square, 100, 100, 40)); // the far corner
    CHECK(foundAt(square, 0, 5, 10));     // 10.5: the quotient truncated

    // Outside the box in z or x: nothing, whatever the faces say.
    CHECK(noneAt(square, -1, 50));
    CHECK(noneAt(square, 101, 50));
    CHECK(noneAt(square, 50, -1));
    CHECK(noneAt(square, 50, 101));

    // The quotient truncated toward 0 also below it: 50 / -3 is -16.
    SampleMesh down;

    down.vertex(0, 0, 100);
    down.vertex(0, 100, 100);
    down.vertex(100, 0, 100);
    down.face({0, 1, 3}, {0, 2, 1});
    CHECK(foundAt(down, 10, 50, 100 - 16));

    // The height added in 16 bits: it wraps.
    down.vertices[0].y = 0x7FFF;
    down.face({0, -1, 1}, {0, 2, 1});
    down.faces[0] = down.faces[1];
    down.faceCount = 1;
    down.boxGiven = true;
    down.boxMin = {0, 0, 0};
    down.boxMax = {100, 100, 0x7FFF};
    CHECK(foundAt(down, 10, 50, static_cast<int16_t>(0x7FFF + 50 - 0x10000)));
}

TEST_CASE("ground: a point on the line of a face's edge is held at once (the original's way)")
{
    SampleMesh square = squareMesh();

    square.vertex(300, 300, 0); // in no face: only the box grows

    // (0, 200) lies on the line of face 0's first edge (z = 0), beyond the face: it is held, at the plane's height.
    CHECK(foundAt(square, 0, 200, 30));

    // A point of the box in neither face.
    CHECK(noneAt(square, 150, 150));
    CHECK(noneAt(square, 250, 10));
}

TEST_CASE("ground: only the near faces, by their groups' distance")
{
    SampleMesh square = squareMesh();

    square.faceEndFar = 1; // face 0 is a far face: never asked
    CHECK(noneAt(square, 50, 20));
    CHECK(foundAt(square, 90, 90, 37));

    square = squareMesh();
    square.faceRadius = 10;
    CHECK(noneAt(square, 50, 50));     // both faces' first vertices farther than 10 m
    CHECK(noneAt(square, 2, 97));      // in face 0, whose vertex 0 is far; near vertex 1, but not in face 1
    CHECK(foundAt(square, 3, 98, 20)); // in face 1, near its vertex 1
    square.faceRadius = 0;
    CHECK(foundAt(square, 0, 0, 10)); // only at a group's own vertex
    CHECK(noneAt(square, 0, 1));
    square.faceRadius = -1;
    CHECK(noneAt(square, 0, 0));

    // A group of two faces starting at the same vertex: passed over together.
    SampleMesh pair = squareMesh();

    pair.faces[0].corners = {0, 3, 1}; // the x >= z half of the square
    pair.faces[1].corners = {0, 2, 3}; // the z >= x half, starting at vertex 0 too
    pair.faceRadius = 50;
    CHECK(noneAt(pair, 60, 60)); // vertex 0 farther than 50 m: neither face asked
    CHECK(foundAt(pair, 20, 20, 16));
}

TEST_CASE("ground: the distance to a group's vertex wraps in 16 bits, the sides in 32")
{
    // A face 60 km long: from its vertex at z = 30000 a point at z = -29000 is 59000 m away, but the difference
    // wraps to -6536 in 16 bits.
    SampleMesh tall;

    tall.vertex(30000, 0, 500);
    tall.vertex(-30000, 0, 500);
    tall.vertex(0, 10000, 500);
    tall.face({0, 0, 1}, {0, 2, 1});
    tall.faceRadius = 7000;
    CHECK(foundAt(tall, -29000, 100, 500));
    tall.faceRadius = 6000; // the wrapped distance is 6536 + 100 / 3
    CHECK(noneAt(tall, -29000, 100));
    CHECK(foundAt(tall, 25000, 100, 500));
}

TEST_CASE("ground: a vertical face holding the point is the original's division fault")
{
    SampleMesh wall = squareMesh();

    wall.faces[0].normal = {1, 1, 0};

    const MeshHeight found = heightOf(wall, 50, 20);

    CHECK_FALSE(found.found);
    CHECK(found.fault == DivisionFault::DivideByZero);

    // Not reached: no fault.
    CHECK(foundAt(wall, 90, 90, 37));
}

TEST_CASE("ground: the height under a world point from the map's blocks")
{
    writeMap();

    Ground& ground = freshGround();

    // In cell (2, 2) of region 000000, at the square mesh's (50, 50): 25 m.
    GroundHeight h = ground.height(world(2, 50), world(2, 50));

    CHECK(h.height == 25 * 32);
    CHECK(h.fault == DivisionFault::None);

    // The point >> 5: the rest of a metre does not count.
    CHECK(ground.height(world(2, 50) + 31, world(2, 50) + 31).height == 25 * 32);
    CHECK(ground.height(world(2, 90), world(2, 90)).height == 37 * 32);

    // In the cell but off the mesh: 0.
    CHECK(ground.height(world(2, 500), world(2, 500)).height == 0);
    CHECK(ground.height(world(2, -1), world(2, 50)).height == 0);

    // A cell of coarse height 0 (the sea): 0 without asking the sub-block.
    CHECK(ground.height(cell(1), cell(2)).height == 0);

    // A sub-block the map does not have: 0.
    CHECK(ground.height(cell(6), cell(2)).height == 0);

    // A region without heights, a region the map does not have: 0.
    CHECK(ground.height(0x10 << 17, 0).height == 0);
    CHECK(ground.height(0, 0x30 << 17).height == 0);
    CHECK(ground.error() == MapError::None);

    // Negative coordinates: region ffffff, sub-block fffffff, the point (-1, -1) is (8191, 8191) from its centre.
    CHECK(ground.height(-1, -1).height == 77 * 32);
    CHECK(ground.height(-32, -32).height == 77 * 32);
    CHECK(ground.height(-1, -0x20001).height == 0); // cell (0xFFFF, 0xFFFE): coarse 0

    // A damaged sub-block: taken as absent, its error and name kept.
    CHECK(ground.height(cell(9), cell(2)).height == 0);
    CHECK(ground.error() == MapError::CutShort);
    CHECK(ground.badFile() == "0000002.map");

    // The first damaged block stays named.
    CHECK(ground.height(world(2, 50), world(2, 50)).height == 25 * 32);
    CHECK(ground.badFile() == "0000002.map");
}

TEST_CASE("ground: a vertical face under a world point gives its fault")
{
    g_files.reset();

    MapBytes& region = g_files.add("000000.map");

    region.region(1, 0);
    setCell(region, 2, 2, 300);

    SampleMesh wall = squareMesh();

    wall.faces[0].normal = {1, 1, 0};

    const std::array<SampleMesh, 1> walls{wall};

    g_files.add("0000000.map").subBlock(walls);

    Ground& ground = freshGround();
    const GroundHeight h = ground.height(world(2, 50), world(2, 20));

    CHECK(h.height == 0);
    CHECK(h.fault == DivisionFault::DivideByZero);
    CHECK(ground.height(world(2, 90), world(2, 90)).height == 37 * 32);
}

TEST_CASE("ground: a region's coarse heights, clamped to 0..2000 m")
{
    writeMap();

    Ground& ground = freshGround();
    RegionHeight r = ground.regionHeight(cell(2), cell(2), RegionDetail::Cell);

    CHECK(r.height == 300 * 32);
    CHECK_FALSE(r.outOfRange);
    r = ground.regionHeight(cell(2), cell(2), RegionDetail::Quarter);
    CHECK(r.height == 1500 * 32);
    CHECK_FALSE(r.outOfRange);
    r = ground.regionHeight(cell(3), cell(2), RegionDetail::Cell);
    CHECK(r.height == 2000 * 32);
    CHECK(r.outOfRange);
    r = ground.regionHeight(cell(4), cell(2), RegionDetail::Cell);
    CHECK(r.height == 0);
    CHECK(r.outOfRange);
    r = ground.regionHeight(cell(5), cell(2), RegionDetail::Cell);
    CHECK(r.height == 2000 * 32);
    CHECK_FALSE(r.outOfRange);

    // Quarter (2, 2) holds cells z 0..3, x 0..3 of the region: the value also at (0, 1).
    CHECK(ground.regionHeight(0, 0x20000, RegionDetail::Quarter).height == 1500 * 32);
    CHECK(ground.regionHeight(0x80000, 0, RegionDetail::Quarter).height == 0);

    // No heights, no region: 0.
    CHECK(ground.regionHeight(0x10 << 17, 0, RegionDetail::Cell).height == 0);
    CHECK(ground.regionHeight(0, 0x30 << 17, RegionDetail::Quarter).height == 0);
    CHECK(ground.regionHeight(-1, -1, RegionDetail::Cell).height == 12 * 32);
}

TEST_CASE("ground: the blocks kept never change a result")
{
    writeMap();

    Ground& ground = freshGround();

    CHECK(ground.height(world(2, 50), world(2, 50)).height == 25 * 32);

    const size_t afterFirst = g_files.lookUps;

    CHECK(ground.height(world(2, 60), world(2, 30)).height == ground.height(world(2, 60), world(2, 30)).height);
    CHECK(g_files.lookUps == afterFirst); // kept: not looked up again

    // Many other blocks, then the same point again.
    for (int32_t i = 0; i < 100; ++i)
    {
        const int32_t z = (i % 10) << 19;
        const int32_t x = (i / 10) << 19;

        ground.height(z, x);
        ground.regionHeight(z, x << 4, RegionDetail::Cell);
    }

    CHECK(g_files.lookUps > afterFirst);
    CHECK(ground.height(world(2, 50), world(2, 50)).height == 25 * 32);
    CHECK(ground.height(-1, -1).height == 77 * 32);
}

namespace
{
// A flat plateau at `metres` over the whole sub-block (its normal up, 1.14), as two triangles.
SampleMesh plateau(int16_t metres)
{
    SampleMesh mesh;

    mesh.vertex(-8000, -8000, metres);
    mesh.vertex(-8000, 8000, metres);
    mesh.vertex(8000, -8000, metres);
    mesh.vertex(8000, 8000, metres);
    mesh.face({0, 0, 0x4000}, {0, 2, 1});
    mesh.face({0, 0, 0x4000}, {1, 2, 3});

    return mesh;
}

// The map of the line of sight: region 000000 with heights (its quarter 0 at `highest` m), its sub-block 0 (blocks
// z 0..3, x 0..3) empty of meshes and sub-block 1 (z 4..7) a plateau at 100 m; region 001000 without heights.
void writeSightMap(int16_t highest)
{
    g_files.reset();

    MapBytes& region = g_files.add("000000.map");

    region.region(1, 0);
    setQuarter(region, 0, 0, highest);
    setQuarter(region, 4, 0, highest);
    g_files.add("0000000.map").subBlock({});

    const std::array<SampleMesh, 1> high{plateau(100)};

    g_files.add("0000001.map").subBlock(high);
    g_files.add("001000.map").region(0);
}

constexpr int32_t kMetre = 32;
} // namespace

TEST_CASE("ground: a segment against a box, as the original's outcodes")
{
    const TerrainPoint min{0, 0, 0};
    const TerrainPoint max{100, 100, 100};

    // From inside: 0. Both ends beyond one side: a miss.
    CHECK(segmentHitsBox(min, max, {50, 50, 50}, {500, 500, 500}) == 0);
    CHECK(segmentHitsBox(min, max, {-10, 50, 50}, {-5, 50, 50}) == -1);
    CHECK(segmentHitsBox(min, max, {50, 50, 200}, {50, 50, 150}) == -1);

    // Entering through the first axis's low side halfway: 0x2000.
    CHECK(segmentHitsBox(min, max, {-100, 50, 50}, {100, 50, 50}) == 0x2000);

    // Through the third's high side a quarter of the way.
    CHECK(segmentHitsBox(min, max, {50, 50, 200}, {50, 50, -200}) == 0x1000);

    // The later entry of two axes; past the box on the other: a miss.
    CHECK(segmentHitsBox(min, max, {-100, -300, 50}, {100, 100, 50}) == 0x3000);
    CHECK(segmentHitsBox(min, max, {-100, 50, 50}, {100, 250, 50}) == -1);
}

TEST_CASE("ground: a segment's first meeting with a mesh's near faces")
{
    const TerrainMesh mesh = written(plateau(10));

    // Straight down onto it from 110 m to -90 m: halfway.
    CHECK(meshHitSegment(mesh, {50, 50, 110}, {50, 50, -90}, 0x7FFF) == 0x2000);

    // Not beyond the limit given; going up from below (its back) or level above: the limit.
    CHECK(meshHitSegment(mesh, {50, 50, 110}, {50, 50, -90}, 0x1000) == 0x1000);
    CHECK(meshHitSegment(mesh, {50, 50, -90}, {50, 50, 110}, 0x7FFF) == 0x7FFF);
    CHECK(meshHitSegment(mesh, {0, 0, 50}, {100, 100, 50}, 0x7FFF) == 0x7FFF);

    // Off its outline (its box): the limit.
    CHECK(meshHitSegment(mesh, {9000, 50, 110}, {9000, 50, -90}, 0x7FFF) == 0x7FFF);

    // A group whose vertex is farther from the line than the face radius is passed over.
    SampleMesh far = plateau(10);

    far.faceRadius = 100;
    CHECK(meshHitSegment(written(far), {50, 50, 110}, {50, 50, -90}, 0x7FFF) == 0x7FFF);
}

TEST_CASE("ground: the line of sight over the sub-blocks it crosses")
{
    writeSightMap(1500);

    Ground& ground = freshGround();

    // Within sub-block 1, above its plateau: free; down through it: met.
    const int32_t x = world(0, 0);
    const int32_t z1 = world(4, -5000);
    const int32_t z2 = world(4, 5000);

    CHECK(ground.lineOfSight(x, 200 * kMetre, z1, x, 200 * kMetre, z2));
    CHECK_FALSE(ground.lineOfSight(x, 200 * kMetre, z1, x, 50 * kMetre, z2));

    // From below its faces' fronts: free.
    CHECK(ground.lineOfSight(x, 50 * kMetre, z1, x, 200 * kMetre, z2));

    // From sub-block 0 (no meshes) into sub-block 1 and down through its plateau: the second piece meets it.
    CHECK_FALSE(ground.lineOfSight(x, 300 * kMetre, world(0, 0), x, 50 * kMetre, world(4, 6000)));
    CHECK(ground.lineOfSight(x, 300 * kMetre, world(0, 0), x, 200 * kMetre, world(4, 6000)));

    // The other way round: the first piece meets it; with a step in x too (out to blocks the map has not: free).
    CHECK_FALSE(ground.lineOfSight(x, 150 * kMetre, world(4, 6000), x, 50 * kMetre, world(0, 0)));
    CHECK(ground.lineOfSight(x, 200 * kMetre, world(4, 6000), 0x10 << 17, 150 * kMetre, 0x10 << 17));

    // Both ends above the quarter's highest point: free without its meshes.
    writeSightMap(40);

    Ground& low = freshGround();

    CHECK(low.lineOfSight(x, 200 * kMetre, z1, x, 50 * kMetre, z2));
    CHECK_FALSE(low.lineOfSight(x, 200 * kMetre, z1, x, 30 * kMetre, z2));

    // No region: free.
    CHECK(low.lineOfSight(0x30 << 17, 0, 0, 0x30 << 17, -1000, 0x40000));
}

TEST_CASE("ground: a segment's hit on the relief or the sea level, and its point")
{
    writeSightMap(1500);

    Ground& ground = freshGround();
    const int32_t x = world(0, 0);
    const int32_t z = world(4, 0);
    Vector3i hit{};

    // Straight down onto the plateau at 100 m from 200 m to 0 m: halfway, its point on the plateau.
    CHECK(ground.segmentHit({x, 200 * kMetre, z}, {x, 0, z}, hit) == 0x2000);
    CHECK(hit.x == x);
    CHECK(hit.y == 100 * kMetre);
    CHECK(hit.z == z);

    // The line of sight's own point the same.
    Vector3i seen{};

    CHECK_FALSE(ground.lineOfSight(x, 200 * kMetre, z, x, 0, z, &seen));
    CHECK(seen.y == 100 * kMetre);

    // Free of the relief and staying above 0: none, the point left.
    hit = {1, 2, 3};
    CHECK(ground.segmentHit({x, 200 * kMetre, z}, {x, 150 * kMetre, z}, hit) == -1);
    CHECK(hit.x == 1);

    // Over the sea (no region): down through 0 a quarter of the way.
    const int32_t sea = 0x30 << 17;

    CHECK(ground.segmentHit({sea, 1000, sea}, {sea + 4000, -3000, sea}, hit) == 0x1000);
    CHECK(hit.x == sea + 1000);
    CHECK(hit.y == 0);
    CHECK(hit.z == sea);

    // From at or below 0: met at once, where it is.
    CHECK(ground.segmentHit({sea, 0, sea + 5}, {sea, 100, sea}, hit) == 0);
    CHECK(hit.x == sea);
    CHECK(hit.y == 0);
    CHECK(hit.z == sea + 5);
}
