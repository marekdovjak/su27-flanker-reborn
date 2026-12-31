// scene's ground meshes (src/scene/GroundMeshes.h) on blocks and tables written here; every platform. On the game's
// map: GroundMeshesGameTests.cpp (the desktop).
#include "scene/GroundMeshes.h"

#include "data/Palette.h"
#include "unit/Test.h"
#include "unit/data/MapSample.h"

#include <array>
#include <cstdint>
#include <span>

using namespace reborn::scene;
using reborn::test::MapBytes;
using reborn::test::SampleMesh;
namespace data = reborn::data;

namespace
{

// The tables: style s of the ground in colour 0x10 + s, its depth falling with s but for style 3 (the farthest);
// the meshes' styles in colour 0x40 + s; patterns solid; the dot symbols 1 to 3 pixels wide.
void sampleTables(data::PictureTables& t)
{
    t = data::PictureTables{};

    for (size_t s = 0; s < data::kGroundStyles; ++s)
    {
        t.groundStyles[s] = {0,
                             static_cast<uint8_t>(0x10 + s),
                             static_cast<uint8_t>(0x20 + s),
                             0xFF,
                             0,
                             static_cast<int16_t>(0x7FF0 - static_cast<int16_t>(s))};
    }

    t.groundStyles[3].depth = 0x7FFF;
    t.groundStyles[4].fillMode = 1;
    t.groundStyles[4].pattern = 8;

    for (size_t s = 0; s < data::kMeshStyles; ++s)
    {
        t.meshStyles[s] = {static_cast<uint8_t>(0x40 + s), 0, 16};
    }

    for (size_t i = 0; i < data::kColourRamps; ++i)
    {
        t.colourRamps[i] = static_cast<uint8_t>(i & 0xF);
    }

    for (size_t i = 0; i < data::kDotSymbols; ++i)
    {
        // A symbol's head (width, height, origin x and y, bytes per row) and its rows.
        auto& b = t.dotSymbols[i].bytes;
        const uint8_t side = static_cast<uint8_t>(1 + i % 3);

        b[0] = side;
        b[2] = side;
        b[8] = 1;
    }
}

// The builder and its output, large: on the heap.
struct Built
{
    Built()
        : builder(new GroundChunkBuilder), vertices(new std::array<GroundVertex, 4096>),
          indices(new std::array<uint32_t, 8192>), scratch(new std::array<uint32_t, 8192>)
    {
    }

    ~Built()
    {
        delete builder;
        delete vertices;
        delete indices;
        delete scratch;
    }

    Built(const Built&) = delete;
    Built& operator=(const Built&) = delete;
    GroundChunkBuilder* builder;
    std::array<GroundVertex, 4096>* vertices;
    std::array<uint32_t, 8192>* indices;
    std::array<uint32_t, 8192>* scratch;

    const GroundVertex& at(size_t index) const
    {
        return (*vertices)[(*indices)[index]];
    }
};

// A sub-block of one mesh in its own tile, its cells empty.
void subBlockOf(MapBytes& sub, const SampleMesh& mesh)
{
    sub.u16(0);

    const MapBytes::TileMark tile = sub.beginTile(1);

    sub.mesh(mesh);
    sub.endTile(tile);

    for (int item = 0; item < 32; ++item)
    {
        sub.absent();
    }
}

constexpr float kind(GroundKind k)
{
    return static_cast<float>(k);
}

bool near(float a, float b, float within = 0.001f)
{
    return a - b <= within && b - a <= within;
}

} // namespace

TEST_CASE("ground meshes: the original's reach and rings by the altitude")
{
    // Above 300 m every level its full reach; 1,000 m and below one ring, two above.
    const GroundReach high = groundReach(0x8000);

    CHECK(high.rings == 2);
    CHECK(near(high.metres[0], (0x57E4 + 0x16B8) * 8.0f));
    CHECK(near(high.metres[2], (3000 + 0x5AE) * 8.0f));
    CHECK(near(high.metres[4], (1500 + 0x16B) * 8.0f));
    CHECK(near(high.metres[6], (0xFA + 0x5A) * 8.0f));

    // On the ground a third of the reach of levels 1 to 4.
    const GroundReach low = groundReach(0);

    CHECK(low.rings == 1);
    CHECK(near(low.metres[2], (((0x154F * 3000) >> 14) + 0x5AE) * 8.0f));
    CHECK(near(low.metres[0], high.metres[0]));
    CHECK(groundReach(0x60000).rings == 4);
}

TEST_CASE("ground meshes: the styles' layers in the original's painter's order")
{
    data::PictureTables tables;

    sampleTables(tables);
    tables.groundStyles[7].depth = tables.groundStyles[6].depth; // equal: the lower number first

    const GroundLayers layers = groundLayers(tables);

    CHECK(layers.rank[3] == 0); // the farthest: painted first
    CHECK(layers.rank[0] == 1);
    CHECK(layers.rank[6] == 6);
    CHECK(layers.rank[7] == 7);
    CHECK(layers.rank[9] == 9);
    CHECK(layers.layer(9) == 18);
    CHECK(GroundLayers::kPoints == 20);
}

TEST_CASE("ground meshes: the near faces' colour by height as the original's OpenGL driver")
{
    data::PictureTables tables;

    sampleTables(tables);

    // Nine near faces (styles 9 to 16 and 9 again: colours 0x49 to 0x50): triangles from a line of vertices rising
    // 14 m each to a vertex at 0.
    SampleMesh mesh;

    for (int16_t i = 0; i < 10; ++i)
    {
        mesh.vertex(static_cast<int16_t>(i * 10), 0, static_cast<int16_t>(i * 14));
    }

    mesh.vertex(0, 10, 0);

    for (int16_t f = 0; f < 9; ++f)
    {
        mesh.face({0, 0, 0x4000}, {f, static_cast<int16_t>(f + 1), 10});
    }

    MapBytes bytes;

    bytes.mesh(mesh);

    data::TerrainMesh item;

    REQUIRE(item.open(bytes.bytes().subspan(2)) == data::MapError::None);

    const MeshShading shading = meshShading(item, tables);

    CHECK(shading.lowColour == 0x49);
    CHECK(shading.highColour == 0x50);
    CHECK(shading.lowY == 0);
    CHECK(shading.highY == 126);

    // At 0 the face's own colour; else the lowest plus the height's share of 7 colours, truncated.
    CHECK(shading.colour(0x4C, 0) == 0x4C);
    CHECK(shading.colour(0x4C, 126) == 0x50);
    CHECK(shading.colour(0x4C, 17) == 0x49); // 17 * 7 / 126 = 0.94
    CHECK(shading.colour(0x4C, 18) == 0x4A); // 1.0
    CHECK(shading.colour(0x4C, 100) == 0x49 + 5);

    // One colour only: every corner its face's.
    MeshShading one = shading;

    one.highColour = one.lowColour;
    CHECK(one.colour(0x4C, 70) == 0x4C);
}

TEST_CASE("ground meshes: a chunk's polygons, points, dots and meshes, the layers sorted")
{
    data::PictureTables tables;

    sampleTables(tables);

    Built built;

    built.builder->setTables(tables);

    // The region (0, 0): a square of style 0 (4 m units), one of style 3 below every other, a polygon of style 5
    // (never drawn) and one too fine (its outline only).
    MapBytes region;

    region.u16(0);

    {
        const MapBytes::TileMark tile = region.beginTile(4);
        const std::array<std::array<int16_t, 2>, 4> square{{{-100, -100}, {100, -100}, {100, 100}, {-100, 100}}};

        region.polygonAt(0, 8, square);
        region.polygonAt(3, 8, square);
        region.polygonAt(5, 8, square);
        region.polygonAt(2, 1, square);
        region.endTile(tile);
    }

    data::MapRegion regionBlock;

    REQUIRE(regionBlock.open(region.bytes()) == data::MapError::None);

    // The sub-block (4, 8) of it: a mesh of two faces (one far, one near), an L of style 4 in cell 5 (1/4 m units), a
    // style 1 triangle with its dots, a points item.
    SampleMesh mesh;

    mesh.vertex(0, 0, 0);
    mesh.vertex(0, 100, 0);
    mesh.vertex(100, 100, 50);
    mesh.vertex(100, 0, 50);
    mesh.face({0, -0x2000, 0x3000}, {0, 1, 2, 3});
    mesh.face({0, -0x2000, 0x3000}, {0, 1, 2});
    mesh.faceEndLow = 1;
    mesh.faceEndFar = 1;

    MapBytes sub;

    sub.u16(0);

    {
        const MapBytes::TileMark tile = sub.beginTile(2);
        const std::array<std::array<int16_t, 2>, 3> triangle{{{0, 0}, {40, 0}, {0, 40}}};

        sub.polygonAt(1, 4, triangle);
        sub.mesh(mesh);
        sub.endTile(tile);
    }

    for (int cell = 0; cell < 16; ++cell)
    {
        if (cell == 5)
        {
            const MapBytes::TileMark tile = sub.beginTile(2);
            const std::array<std::array<int16_t, 2>, 6> l{
                {{0, 0}, {400, 0}, {400, 100}, {100, 100}, {100, 400}, {0, 400}}};

            sub.polygonAt(4, 4, l);
            sub.points(7, 2);
            sub.endTile(tile);
            sub.absent();
        }
        else
        {
            sub.absent();
            sub.absent();
        }
    }

    data::MapSubBlock subBlock;

    REQUIRE(subBlock.open(sub.bytes()) == data::MapError::None);

    GroundChunkBuilder& b = *built.builder;

    b.begin(0, 0, *built.vertices, *built.indices);
    b.addRegion(regionBlock);
    b.addSubBlock(4, 8, subBlock);
    b.finish(*built.scratch);

    const GroundCounts& counts = b.counts();

    CHECK(counts.polygons == 4); // the two squares, the style 1 triangle, the L
    CHECK(counts.polygonsLeftOut == 2);
    CHECK(counts.polygonsForced == 0);
    CHECK(counts.points == 2);
    CHECK(counts.styleOneDots == 1);
    CHECK(counts.meshes == 1);
    CHECK(counts.meshFaces == 2);
    CHECK(counts.meshSkirts == 2); // the near face's edges 1-2 and 2-0 (edge 0-1 lies at sea level)
    CHECK(counts.subBlocks == 1);
    CHECK(counts.cells == 1);
    CHECK_FALSE(counts.full);

    // Triangles: the polygons' 2 + 2 + 1 + 4, 2 a dot (3 dots); the meshes' 2 + 1 and 2 a skirt.
    CHECK(b.flatIndexCount() == 3 * (9 + 6));
    CHECK(b.meshIndexCount() == 3 * (3 + 4));

    // The sea level's layers: style 3 first (the farthest), then 0, 1 and its dot, 4; the points last; the meshes.
    CHECK(built.at(0).style == 3.0f);
    CHECK(built.at(6).style == 0.0f);
    CHECK(built.at(12).style == 1.0f);
    CHECK(built.at(12).kind == kind(GroundKind::Polygon));
    CHECK(built.at(15).kind == kind(GroundKind::StyleOneDot));
    CHECK(built.at(21).style == 4.0f);
    CHECK(built.at(33).kind == kind(GroundKind::Point));
    CHECK(built.at(45 - 1).kind == kind(GroundKind::Point));
    CHECK(built.at(45).kind == kind(GroundKind::MeshNear));
    CHECK(built.at(48).kind == kind(GroundKind::MeshSkirt));
    CHECK(built.at(60).kind == kind(GroundKind::MeshLow));

    // The region's square in 4 m units from its centre; colours as frame indices; one colour: the solid pattern.
    const GroundVertex& corner = built.at(6);

    CHECK((near(corner.x, 400.0f) || near(corner.x, -400.0f)));
    CHECK(corner.y == 0.0f);
    CHECK(corner.colour == 0x10 + 10.0f);
    CHECK(corner.shade == 0x10 + 10.0f);
    CHECK(corner.pattern == 17.0f);
    CHECK(corner.levelOrRadius == 0.0f);

    // The L in cell 5 of sub-block (4, 8): cell (z 5, x 9); its centre 1.5 cells and 3.5 cells... from the region's.
    const float cellZ = (5 * 4096.0f + 2048.0f) - 32768.0f;
    const float cellX = (9 * 4096.0f + 2048.0f) - 32768.0f;
    const GroundVertex& l = built.at(21);

    CHECK(near(l.centreZ, cellZ));
    CHECK(near(l.centreX, cellX));
    CHECK(l.levelOrRadius == 4.0f);
    CHECK(l.x >= cellX - 0.001f);
    CHECK(l.x <= cellX + 100.001f);
    CHECK(l.pattern == 8.0f); // fill mode 1: its pattern
    CHECK(l.colour2 == 0x24 + 10.0f);

    // The L's four triangles cover its area: 400 x 100 + 100 x 300 quarter metres.
    float area = 0.0f;

    for (size_t t = 21; t < 33; t += 3)
    {
        const GroundVertex& a = built.at(t);
        const GroundVertex& p = built.at(t + 1);
        const GroundVertex& q = built.at(t + 2);
        const float twice = (p.x - a.x) * (q.z - a.z) - (q.x - a.x) * (p.z - a.z);

        area += twice < 0.0f ? -twice / 2.0f : twice / 2.0f;
    }

    CHECK(near(area, (400.0f * 100.0f + 100.0f * 300.0f) / 16.0f, 0.01f));

    // The style 1 triangle's dot: its first corner, the fourth dot symbol's side (1), its corners -1 and 1.
    const GroundVertex& dot = built.at(15);

    CHECK(dot.size == 1.0f);
    CHECK(dot.colour == 0xE + 10.0f);
    CHECK((dot.cornerX == -1.0f || dot.cornerX == 1.0f));

    // A point: its ramp's colour, the third symbol (3 wide).
    CHECK(built.at(33).colour == 7 + 10.0f);
    CHECK(built.at(33).size == 3.0f);

    // The mesh: the sub-block's centre from the region's, metres; its near face shaded by height (0x49 at 0, 0x49
    // above too: one near style only, face 1's), its normal tilted to the slope's side.
    const float subZ = (4 * 4096.0f + 8192.0f) - 32768.0f;
    const float subX = (8 * 4096.0f + 8192.0f) - 32768.0f;
    const GroundVertex& m = built.at(45);

    CHECK(near(m.centreZ, subZ + 50.0f));
    CHECK(near(m.centreX, subX + 50.0f));
    CHECK(m.levelOrRadius == 100.0f);
    CHECK(m.colour == 0x40 + 10 + 10.0f);
    CHECK(m.shade == 0x40 + 10 + 10.0f);
    CHECK(m.ny > 0.8f);
    CHECK(m.nz < -0.3f); // the ground rises with z: the normal leans back
    CHECK(near(b.highest(), 50.0f));

    // The drawn surface under the near face: its plane (the height 0.5 m per metre of z).
    float height = 0.0f;

    REQUIRE(drawnMeshHeight(std::span<const GroundVertex>(built.vertices->data(), b.vertexCount()),
                            std::span<const uint32_t>(built.indices->data() + b.flatIndexCount(), b.meshIndexCount()),
                            subX + 60.0f, subZ + 20.0f, height));
    CHECK(near(height, 10.0f));
    CHECK_FALSE(
        drawnMeshHeight(std::span<const GroundVertex>(built.vertices->data(), b.vertexCount()),
                        std::span<const uint32_t>(built.indices->data() + b.flatIndexCount(), b.meshIndexCount()),
                        subX + 20.0f, subZ + 60.0f, height));

    // The skirts: each outer edge above sea level carried straight down to it, the corners' normals and shades kept
    // at the top, the face's colour at the bottom; the upper corners the near face's.
    float skirtArea = 0.0f;

    for (size_t t = 48; t < 60; t += 3)
    {
        for (size_t k = 0; k < 3; ++k)
        {
            const GroundVertex& v = built.at(t + k);

            CHECK(v.kind == kind(GroundKind::MeshSkirt));
            CHECK((v.y == 0.0f || v.y == 50.0f));
            CHECK(v.shade == 0x40 + 10 + 10.0f);
            CHECK(v.levelOrRadius == 100.0f);
            CHECK(near(v.centreZ, subZ + 50.0f));
        }

        // Their vertical area seen across x (the walls along z) and along z (along x).
        const GroundVertex& a = built.at(t);
        const GroundVertex& p = built.at(t + 1);
        const GroundVertex& q = built.at(t + 2);
        const float across = (p.z - a.z) * (q.y - a.y) - (q.z - a.z) * (p.y - a.y);

        skirtArea += across < 0.0f ? -across / 2.0f : across / 2.0f;
    }

    // Edge 1-2 runs along z at x 100 from 0 to 50 m high; edge 2-0 diagonal, its wall seen across x the same
    // triangle's height over z: 100 x 50 / 2 each.
    CHECK(near(skirtArea, 2.0f * 100.0f * 50.0f / 2.0f, 0.01f));

    // Not the drawn surface (sim's ground is the near faces').
    CHECK_FALSE(
        drawnMeshHeight(std::span<const GroundVertex>(built.vertices->data(), b.vertexCount()),
                        std::span<const uint32_t>(built.indices->data() + b.flatIndexCount(), b.meshIndexCount()),
                        subX + 101.0f, subZ + 50.0f, height));
}

TEST_CASE("ground meshes: a face whose outline turns back covers its own area only")
{
    data::PictureTables tables;

    sampleTables(tables);

    Built built;

    built.builder->setTables(tables);

    // An arrowhead: a fan from its first corner would also cover the notch (7,000 m2 of triangles in place of 3,000).
    SampleMesh mesh;

    mesh.vertex(0, 0, 0);
    mesh.vertex(100, 50, 0);
    mesh.vertex(0, 100, 0);
    mesh.vertex(40, 50, 0);
    mesh.face({0, 0, 0x4000}, {0, 1, 2, 3});

    MapBytes sub;

    subBlockOf(sub, mesh);

    data::MapSubBlock subBlock;

    REQUIRE(subBlock.open(sub.bytes()) == data::MapError::None);

    GroundChunkBuilder& b = *built.builder;

    b.begin(0, 0, *built.vertices, *built.indices);
    b.addSubBlock(4, 8, subBlock);
    b.finish(*built.scratch);
    CHECK(b.counts().meshFacesTurning == 1);
    CHECK(b.counts().meshFacesForced == 0);
    REQUIRE(b.meshIndexCount() == 6);

    float area = 0.0f;

    for (size_t t = 0; t < 6; t += 3)
    {
        const GroundVertex& a = built.at(t);
        const GroundVertex& p = built.at(t + 1);
        const GroundVertex& q = built.at(t + 2);
        const float twice = (p.x - a.x) * (q.z - a.z) - (q.x - a.x) * (p.z - a.z);

        area += twice < 0.0f ? -twice / 2.0f : twice / 2.0f;
    }

    CHECK(near(area, 3000.0f, 0.01f));
}

TEST_CASE("ground meshes: faces lying in one plane over a part of them are rivals, their triangles last")
{
    data::PictureTables tables;

    sampleTables(tables);

    Built built;

    built.builder->setTables(tables);

    // Squares at sea level: 0 and 1 overlap by 20 m, 2 shares an edge with 1, 3 lies over them all 5 m higher.
    SampleMesh mesh;

    const auto square = [&mesh](int16_t z, int16_t x, int16_t y)
    {
        const int16_t first = static_cast<int16_t>(mesh.vertexCount);

        mesh.vertex(z, x, y);
        mesh.vertex(z, static_cast<int16_t>(x + 100), y);
        mesh.vertex(static_cast<int16_t>(z + 100), static_cast<int16_t>(x + 100), y);
        mesh.vertex(static_cast<int16_t>(z + 100), x, y);
        mesh.face({0, 0, 0x4000}, {first, static_cast<int16_t>(first + 1), static_cast<int16_t>(first + 2),
                                   static_cast<int16_t>(first + 3)});
    };

    square(0, 80, 0);
    square(0, 0, 0);
    square(100, 0, 0);
    square(0, 0, 5);

    MapBytes sub;

    subBlockOf(sub, mesh);

    data::MapSubBlock subBlock;

    REQUIRE(subBlock.open(sub.bytes()) == data::MapError::None);

    GroundChunkBuilder& b = *built.builder;

    b.begin(0, 0, *built.vertices, *built.indices);
    b.addSubBlock(4, 8, subBlock);
    CHECK(b.facesWaiting() == 4);
    b.findRivals();
    CHECK(b.facesWaiting() == 0);
    b.finish(*built.scratch); // finds none again
    REQUIRE(b.contested().size() == 2);
    REQUIRE(b.rivals().size() == 1);
    CHECK(b.rivals()[0].a == 0);
    CHECK(b.rivals()[0].b == 1);
    CHECK(b.contestedIndexCount() == 12);

    const size_t start = b.flatIndexCount() + b.meshIndexCount() - 12;
    float lowX = 0.0f;

    for (size_t f = 0; f < 2; ++f)
    {
        const ContestedFace& face = b.contested()[f];

        CHECK(face.near);
        CHECK(face.more == 0);
        CHECK(face.firstIndex == 6 * f);
        REQUIRE(face.indexCount == 6);

        // Its own triangles: from its first corner on, 100 m along x.
        for (size_t i = 0; i < 6; ++i)
        {
            const GroundVertex& v = built.at(start + face.firstIndex + i);

            CHECK(v.kind == kind(GroundKind::MeshNear));
            CHECK(v.x >= static_cast<float>(face.x) - 0.001f);
            CHECK(v.x <= static_cast<float>(face.x) + 100.001f);
        }

        CHECK((f == 0 || near(lowX - static_cast<float>(face.x), 80.0f)));
        lowX = static_cast<float>(face.x);
    }
}

TEST_CASE("ground meshes: the rivals' layers, the original's order from an eye and the file's without")
{
    std::array<ContestedFace, 4> faces{};

    faces[0].x = 1000;
    faces[1].x = 2000;
    faces[2].x = 3000;
    faces[3].x = 1000; // no rival of any

    const std::array<FaceRivals, 2> rivals{{{0, 1}, {1, 2}}};
    std::array<int32_t, 4> keys{};
    std::array<uint8_t, 4> layers{};
    const auto are = [&layers](int a, int b, int c, int d)
    { return layers[0] == a && layers[1] == b && layers[2] == c && layers[3] == d; };

    // The nearer over the farther, in a chain; from the other side the other way.
    GroundEye eye;

    CHECK(contestedLayers(faces, rivals, &eye, keys, layers) == 3);
    CHECK(are(0, 1, 2, 0));
    eye.x = 4000;
    CHECK(contestedLayers(faces, rivals, &eye, keys, layers) == 3);
    CHECK(are(2, 1, 0, 0));

    // Without an eye the file's order; equal distances (0 and 1 from between them) too.
    CHECK(contestedLayers(faces, rivals, nullptr, keys, layers) == 3);
    CHECK(are(0, 1, 2, 0));
    eye.x = 1500;
    CHECK(contestedLayers(faces, rivals, &eye, keys, layers) == 3);
    CHECK(are(0, 1, 2, 0));

    // Far faces of one mesh: one place, each later one farther.
    faces[0].more = 3;
    faces[1] = faces[0];
    faces[1].more = 2;
    CHECK(contestedLayers(faces, std::span<const FaceRivals>(rivals.data(), 1), &eye, keys, layers) == 2);
    CHECK(are(1, 0, 0, 0));

    // Nothing contested; no room.
    CHECK(contestedLayers({}, {}, &eye, keys, layers) == 0);
    CHECK(contestedLayers(faces, rivals, &eye, std::span<int32_t>(keys.data(), 3), layers) == 0);
}

TEST_CASE("ground meshes: polygons of no area, repeated and straight corners, no room")
{
    data::PictureTables tables;

    sampleTables(tables);

    Built built;

    built.builder->setTables(tables);

    MapBytes region;

    region.u16(0);

    {
        const MapBytes::TileMark tile = region.beginTile(3);

        // A bow tie of no area (its edges cross): nothing.
        const std::array<std::array<int16_t, 2>, 4> bow{{{0, 0}, {10, 10}, {10, 0}, {0, 10}}};

        region.polygonAt(0, 4, bow);

        // A square with a repeated corner, a straight one and the first again at the end: two triangles.
        const std::array<std::array<int16_t, 2>, 7> square{
            {{0, 0}, {0, 0}, {5, 0}, {10, 0}, {10, 10}, {0, 10}, {0, 0}}};

        region.polygonAt(0, 4, square);

        // All on a line: nothing.
        const std::array<std::array<int16_t, 2>, 3> line{{{0, 0}, {5, 5}, {10, 10}}};

        region.polygonAt(0, 4, line);
        region.endTile(tile);
    }

    data::MapRegion block;

    REQUIRE(block.open(region.bytes()) == data::MapError::None);

    GroundChunkBuilder& b = *built.builder;

    b.begin(0, 0, *built.vertices, *built.indices);
    b.addRegion(block);
    b.finish(*built.scratch);
    CHECK(b.counts().polygons == 3);
    CHECK(b.counts().polygonsForced == 0);
    CHECK(b.flatIndexCount() == 3 * 3); // the straight corner's triangle of no area, the square's two
    CHECK(b.vertexCount() == 7);

    // Too little room: the part left out, the chunk marked.
    std::array<GroundVertex, 6> few{};

    b.begin(0, 0, few, *built.indices);
    b.addRegion(block);
    CHECK(b.counts().full);
}

TEST_CASE("ground meshes: the sea past the map's edge covers exactly the squares with no region within the reach")
{
    data::PictureTables tables;

    sampleTables(tables);

    // The camera off any square's middle, 2 km up; 3 rings; the reach cuts through the outer ring.
    const reborn::core::fixed::Vector3i eye{0x123456, 0x10000, -0x345678};
    const GroundSquares squares = groundSquares(eye, 3);

    REQUIRE(squares.count() == 49);
    CHECK(squares.nearestMetres(0, 0) == 0.0f);
    CHECK(squares.regionZ(-1) == static_cast<uint16_t>(squares.centreZ - 16));

    constexpr float kReach = 150000.0f;
    constexpr float kSide = 65536.0f; // a region's side (metres)

    // Present, absent and not yet known by a pattern; the camera's own square absent.
    std::array<RegionState, GroundSquares::kMaxSquares> states{};

    for (int32_t i = -3; i <= 3; ++i)
    {
        for (int32_t k = -3; k <= 3; ++k)
        {
            const int32_t n = ((i + 3) * 7 + (k + 3)) % 5;

            states[squares.index(i, k)] =
                n == 0 ? RegionState::Unknown : (n < 3 ? RegionState::Present : RegionState::Absent);
        }
    }

    states[squares.index(0, 0)] = RegionState::Absent;

    std::array<GroundVertex, 4 * GroundSquares::kMaxSquares> sea{};
    const size_t made = seaBeyondMap(squares, kReach, states, tables, sea);

    REQUIRE(made % 4 == 0);

    // Each quad: a square's corners (counter-clockwise from its lowest x and z), a region's tile's polygon of the sea's
    // style at sea level, the tile's centre the square's.
    size_t expected = 0;

    for (int32_t i = -3; i <= 3; ++i)
    {
        for (int32_t k = -3; k <= 3; ++k)
        {
            expected += states[squares.index(i, k)] == RegionState::Absent && squares.nearestMetres(i, k) <= kReach;
        }
    }

    CHECK(made == 4 * expected);
    CHECK(expected > 3);

    for (size_t q = 0; q < made; q += 4)
    {
        const GroundVertex& c = sea[q];

        for (size_t v = 0; v < 4; ++v)
        {
            const GroundVertex& p = sea[q + v];

            CHECK(p.kind == kind(GroundKind::Polygon));
            CHECK(p.style == static_cast<float>(kStyleSea));
            CHECK(p.y == 0.0f);
            CHECK(p.colour == static_cast<float>(0x10 + data::kGameColourBase));
            CHECK(p.colour2 == static_cast<float>(0x20 + data::kGameColourBase));
            CHECK(p.pattern == 17.0f);
            CHECK(p.levelOrRadius == 0.0f);
            CHECK(p.centreX == c.centreX);
            CHECK(p.centreZ == c.centreZ);
            CHECK(near(p.x, c.centreX + (v == 1 || v == 2 ? 0.5f : -0.5f) * kSide, 0.01f));
            CHECK(near(p.z, c.centreZ + (v >= 2 ? 0.5f : -0.5f) * kSide, 0.01f));
        }
    }

    // Points across the rings (metres from the camera, off the squares' edges): under exactly one quad where the square
    // is absent and within the reach, under none elsewhere (a region drawn, not yet known, or beyond the reach).
    size_t covered = 0;

    for (float z = -230000.0f; z <= 230000.0f; z += 3001.0f)
    {
        for (float x = -230000.0f; x <= 230000.0f; x += 3001.0f)
        {
            int32_t under = 0;

            for (size_t q = 0; q < made; q += 4)
            {
                under += x > sea[q].x && x < sea[q + 1].x && z > sea[q].z && z < sea[q + 2].z;
            }

            // The point's square by the world's position.
            const int64_t wz = eye.z + static_cast<int64_t>(static_cast<double>(z) * 32.0);
            const int64_t wx = eye.x + static_cast<int64_t>(static_cast<double>(x) * 32.0);

            const auto squareOf = [](int64_t world, int64_t centre)
            {
                const int64_t d = world - (centre - 0x100000);

                return static_cast<int32_t>((d >= 0 ? d : d - 0x1FFFFF) / 0x200000);
            };

            const int32_t i = squareOf(wz, squares.centreUnitsZ(0));
            const int32_t k = squareOf(wx, squares.centreUnitsX(0));
            const bool inRings = i >= -3 && i <= 3 && k >= -3 && k <= 3;
            const bool sea0 =
                inRings && states[squares.index(i, k)] == RegionState::Absent && squares.nearestMetres(i, k) <= kReach;

            CHECK(under == (sea0 ? 1 : 0));
            covered += sea0 ? 1 : 0;
        }
    }

    CHECK(covered > 0);

    // Too little room: whole squares only; too few states: none.
    std::array<GroundVertex, 7> few{};

    CHECK(seaBeyondMap(squares, kReach, states, tables, few) == 4);
    CHECK(seaBeyondMap(squares, kReach, std::span<const RegionState>(states.data(), 10), tables, sea) == 0);
}
