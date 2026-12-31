// data's map blocks on blocks written here (MapSample.h): the names and coordinates, a region and a sub-block read
// whole, every damaged case refused with its reason; every platform. The game's own maps: MapGameTests.cpp (the
// desktop, with the game).
#include "data/Map.h"

#include "unit/Test.h"
#include "unit/data/MapSample.h"

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

using namespace reborn::data;
using reborn::test::MapBytes;
using reborn::test::SampleMesh;

namespace
{
// Static: a Symbian thread's stack should not carry the blocks.
MapBytes g_bytes;
MapBytes g_copy;

// A mesh of two triangles over a square of 100 m (y rising with z and x), and a vertex outside it.
SampleMesh squareMesh()
{
    SampleMesh mesh;

    mesh.vertex(0, 0, 10);
    mesh.vertex(0, 100, 20);
    mesh.vertex(100, 0, 30);
    mesh.vertex(100, 100, 40);
    mesh.face({-2, -1, 10}, {0, 2, 1});
    mesh.face({-2, -1, 10}, {1, 2, 3});

    return mesh;
}

void copyBytes()
{
    g_copy.clear();

    for (const uint8_t b : g_bytes.bytes())
    {
        g_copy.u8(b);
    }
}

// The sub-block of one square mesh in g_bytes; returns where the mesh's record starts.
size_t writeSubBlock()
{
    g_bytes.clear();

    const std::array<SampleMesh, 1> meshes{squareMesh()};

    g_bytes.subBlock(meshes);

    // The block's word, the tile's record head and head, the polygon's record of 3 points: then the mesh's record.
    return 2 + 4 + 4 + (2 + 10 + 3 * 4);
}

MapError openSubBlock(std::span<const uint8_t> bytes, size_t* bad = nullptr)
{
    MapSubBlock block;
    const MapError error = block.open(bytes);

    if (bad != nullptr)
    {
        *bad = block.badOffset();
    }

    return error;
}
} // namespace

TEST_CASE("map: block coordinates, corners, centres and file names")
{
    CHECK(mapBlockOf(0) == 0);
    CHECK(mapBlockOf(0x1FFFF) == 0);
    CHECK(mapBlockOf(0x20000) == 1);
    CHECK(mapBlockOf(-1) == 0xFFFF);
    CHECK(mapBlockOf(-0x20001) == 0xFFFE);
    CHECK(mapBlockOf(-1095779) == 0xFFF7);
    CHECK(mapBlockOf(0x7FFFFFFF) == 0x3FFF);
    CHECK(mapBlockOf(static_cast<int32_t>(0x80000000u)) == 0xC000);

    CHECK(mapBlockCorner(0x1237, MapLevel::Region) == 0x1230);
    CHECK(mapBlockCorner(0x1237, MapLevel::SubBlock) == 0x1234);
    CHECK(mapBlockCorner(0x1237, MapLevel::Cell) == 0x1237);
    CHECK(mapBlockCorner(0xFFF7, MapLevel::Region) == 0xFFF0);

    CHECK(mapBlockCentre(0, MapLevel::SubBlock) == 0x40000);
    CHECK(mapBlockCentre(3, MapLevel::SubBlock) == 0x40000);
    CHECK(mapBlockCentre(5, MapLevel::Cell) == (5 << 17) + 0x10000);
    CHECK(mapBlockCentre(0x17, MapLevel::Region) == (0x10 << 17) + 0x100000);
    CHECK(mapBlockCentre(0xFFF7, MapLevel::Region) == -0x100000);
    CHECK(mapBlockCentre(0xFFFF, MapLevel::SubBlock) == -0x40000);

    // The corner's << 17 wraps in 32 bits, as the original's shl.
    CHECK(mapBlockCentre(0x4000, MapLevel::Cell) == static_cast<int32_t>(0x80010000u));

    CHECK(mapFileName(0, 0, MapLevel::Region).view() == "000000.map");
    CHECK(mapFileName(0xFFF7, 0x0002, MapLevel::Region).view() == "fff000.map");
    CHECK(mapFileName(0xFFF7, 0x0002, MapLevel::SubBlock).view() == "fff0001.map");
    CHECK(mapFileName(0xFFF7, 0x0002, MapLevel::Cell).view() == "fff0001.map");
    CHECK(mapFileName(0x0004, 0x0008, MapLevel::SubBlock).view() == "0000009.map");
    CHECK(mapFileName(0x000C, 0x000C, MapLevel::SubBlock).view() == "000000f.map");
    CHECK(mapFileName(0xABCD, 0x1234, MapLevel::SubBlock).view() == "abc1237.map");
    CHECK(mapFileName(0xFFFF, 0xFFFF, MapLevel::Region).view() == "ffffff.map");
}

TEST_CASE("map: a region with its heights and tile reads whole")
{
    g_bytes.clear();
    g_bytes.region(1, 0);

    // Quarter 3 and cell 0x22 with their own values.
    g_bytes.set16(MapBytes::kHeightsAt + 2 + 3 * 2, 250);
    g_bytes.set16(MapBytes::kHeightsAt + 0x22 + 0x22 * 2, static_cast<uint16_t>(-7));

    MapRegion region;

    REQUIRE(region.open(g_bytes.bytes()) == MapError::None);
    CHECK(region.flags() == 1);
    CHECK(region.hasHeights());
    CHECK(region.heights().quarters[3] == 250);
    CHECK(region.heights().quarters[2] == 0);
    CHECK(region.heights().cells[0x22] == -7);
    REQUIRE(region.tile().present());
    CHECK(region.tile().count() == 1);

    TerrainItemCursor items = region.tile().items();
    TerrainItem item;

    REQUIRE(items.next(item));
    CHECK(item.classId == MapClass::Polygon);
    CHECK(item.bytes.size() == 10 + 4 * 4);
    CHECK_FALSE(items.next(item));

    g_bytes.clear();
    g_bytes.region(0);
    REQUIRE(region.open(g_bytes.bytes()) == MapError::None);
    CHECK_FALSE(region.hasHeights());
    CHECK(region.tile().count() == 1);

    // No tile: a record of length 0.
    g_bytes.clear();
    g_bytes.u16(2);
    g_bytes.absent();
    REQUIRE(region.open(g_bytes.bytes()) == MapError::None);
    CHECK(region.flags() == 2);
    CHECK_FALSE(region.tile().present());
    CHECK(region.tile().count() == 0);

    TerrainItemCursor none = region.tile().items();

    CHECK_FALSE(none.next(item));
}

TEST_CASE("map: a sub-block with its mesh, cells and objects reads whole")
{
    writeSubBlock();

    MapSubBlock block;

    REQUIRE(block.open(g_bytes.bytes()) == MapError::None);
    CHECK(block.word() == 0);
    REQUIRE(block.tile().present());
    CHECK(block.tile().count() == 2);

    TerrainItemCursor items = block.tile().items();
    TerrainItem item;

    REQUIRE(items.next(item));
    CHECK(item.classId == MapClass::Polygon);
    REQUIRE(items.next(item));
    REQUIRE(item.classId == MapClass::Mesh);
    CHECK_FALSE(items.next(item));

    const TerrainMesh mesh = item.mesh();
    const TerrainMeshRecord& head = mesh.head();

    CHECK(head.classId == 0x2006);
    CHECK(size_t{head.bytes} + 2 == item.bytes.size());
    CHECK(head.boxMin[0] == 0);
    CHECK(head.boxMin[1] == 0);
    CHECK(head.boxMin[2] == 10);
    CHECK(head.boxMax[0] == 100);
    CHECK(head.boxMax[1] == 100);
    CHECK(head.boxMax[2] == 40);
    CHECK(head.vertexCount == 4);
    CHECK(head.faceEnd == 2);
    CHECK(head.faceEndFar == 0);
    CHECK(mesh.vertex(3).z == 100);
    CHECK(mesh.vertex(3).x == 100);
    CHECK(mesh.vertex(3).y == 40);

    const MeshFace face = mesh.face(1);

    CHECK(face.normal[0] == -2);
    CHECK(face.normal[1] == -1);
    CHECK(face.normal[2] == 10);
    CHECK(face.count == 3);
    CHECK(face.corner(0) == 1);
    CHECK(face.corner(2) == 3);
    CHECK(mesh.faceOffset(0) < mesh.faceOffset(1));

    for (size_t cell = 0; cell < MapSubBlock::kCells; ++cell)
    {
        CHECK(block.cell(cell).tile.present() == (cell == 5));
        CHECK(block.cell(cell).hasObjects == (cell == 5));
    }

    CHECK(block.cell(5).tile.count() == 2);

    TerrainItemCursor cellItems = block.cell(5).tile.items();

    REQUIRE(cellItems.next(item));
    CHECK(item.classId == MapClass::Polygon);
    REQUIRE(cellItems.next(item));
    CHECK(item.classId == MapClass::Points);
    CHECK(item.bytes.size() == 5 + 2 * 4);
    REQUIRE(block.cell(5).objects.size() == 22);

    const CellObjectList objects = block.cell(5).objectList();

    REQUIRE(objects.count() == 2);
    CHECK(objects.entry(0).z == 100);
    CHECK(objects.entry(0).x == -200);
    CHECK(objects.entry(0).y == 30);
    CHECK(objects.entry(0).kind == 0x203);
    CHECK(objects.entry(0).heading == 0x1000);
    CHECK(objects.entry(1).z == -0x2000);
    CHECK(objects.entry(1).x == 0x2000);
    CHECK(objects.entry(1).kind == 5);
    CHECK(objects.entry(1).heading == -1);

    // A mesh opened on its own gives the same.
    TerrainMesh alone;

    CHECK(alone.open(item.bytes) == MapError::MeshCutShort); // a points item is no mesh

    TerrainItemCursor again = block.tile().items();

    REQUIRE(again.next(item));
    REQUIRE(again.next(item));
    REQUIRE(alone.open(item.bytes) == MapError::None);
    CHECK(alone.head().faceEnd == 2);
}

TEST_CASE("map: a damaged block is refused with its reason")
{
    // Cut at every length: refused (only the whole sub-block opens).
    writeSubBlock();

    for (size_t length = 0; length < g_bytes.size(); ++length)
    {
        const MapError error = openSubBlock(g_bytes.first(length));

        CHECK(error != MapError::None);
        CHECK((error == MapError::CutShort || error == MapError::RecordLength));
    }

    // A byte after the end.
    g_bytes.u8(0);

    size_t bad = 0;

    CHECK(openSubBlock(g_bytes.bytes(), &bad) == MapError::AfterEnd);
    CHECK(bad == g_bytes.size() - 1);

    // A region cut inside its heights, and with a byte after its tile.
    g_bytes.clear();
    g_bytes.region(1, 5);

    MapRegion region;

    CHECK(region.open(g_bytes.first(100)) == MapError::CutShort);
    CHECK(region.badOffset() == 2);
    g_bytes.u8(9);
    CHECK(region.open(g_bytes.bytes()) == MapError::AfterEnd);
    CHECK_FALSE(region.tile().present());

    const size_t meshAt = writeSubBlock();
    const size_t tileAt = 2;
    const size_t meshItem = meshAt + 2;

    copyBytes();

    auto reset = []
    {
        g_bytes.clear();

        for (const uint8_t b : g_copy.bytes())
        {
            g_bytes.u8(b);
        }
    };

    REQUIRE(openSubBlock(g_bytes.bytes()) == MapError::None);

    // The tile's record of another class.
    g_bytes.set16(tileAt + 2, 0x2004);
    CHECK(openSubBlock(g_bytes.bytes(), &bad) == MapError::WrongClass);
    CHECK(bad == tileAt);
    reset();

    // A record of length 1 (shorter than its class number).
    g_bytes.set16(tileAt, 1);
    CHECK(openSubBlock(g_bytes.bytes()) == MapError::RecordLength);
    reset();

    // A negative count of items.
    g_bytes.set16(tileAt + 4, 0xFFFF);
    CHECK(openSubBlock(g_bytes.bytes(), &bad) == MapError::TileCount);
    CHECK(bad == tileAt + 4);
    reset();

    // One item fewer than the records hold: the tile's length is longer than its items.
    g_bytes.set16(tileAt + 4, 1);
    CHECK(openSubBlock(g_bytes.bytes()) == MapError::RecordLength);
    reset();

    // One item more: the next record runs past the tile.
    g_bytes.set16(tileAt + 4, 3);
    CHECK(openSubBlock(g_bytes.bytes()) == MapError::RecordLength);
    reset();

    // The items' bytes figure off by one.
    g_bytes.set16(tileAt + 6, g_bytes.get16(tileAt + 6) + 1u);
    CHECK(openSubBlock(g_bytes.bytes(), &bad) == MapError::TileBytes);
    CHECK(bad == tileAt + 4);
    reset();

    // An item of a class a tile does not hold.
    g_bytes.set16(meshItem, 0x2007);
    CHECK(openSubBlock(g_bytes.bytes(), &bad) == MapError::UnknownItem);
    CHECK(bad == meshAt);
    reset();

    // A polygon whose count is not its length's.
    g_bytes.set16(tileAt + 8 + 2 + 8, 4);
    CHECK(openSubBlock(g_bytes.bytes()) == MapError::ItemLength);
    g_bytes.set16(tileAt + 8 + 2 + 8, 0xFFFF);
    CHECK(openSubBlock(g_bytes.bytes()) == MapError::ItemLength);
    reset();

    // The mesh's parts, by their offsets in the item.
    auto meshError = [&](size_t offset, uint32_t value)
    {
        reset();
        g_bytes.set16(meshItem + offset, value);

        return openSubBlock(g_bytes.bytes());
    };

    CHECK(meshError(0x2, g_bytes.get16(meshItem + 2) - 1u) == MapError::MeshSize);
    CHECK(meshError(0x1A, 5) == MapError::MeshCounts);        // vertexCountLow above vertexCountFar
    CHECK(meshError(0x1A, 0xFFFF) == MapError::MeshCounts);   // below 0
    CHECK(meshError(0x1C, 5) == MapError::MeshCounts);        // vertexCountFar above vertexCount
    CHECK(meshError(0x20, 3) == MapError::MeshCounts);        // faceEndLow above faceEnd
    CHECK(meshError(0x22, 3) == MapError::MeshCounts);        // faceEndFar above faceEnd
    CHECK(meshError(0x22, 0xFFFF) == MapError::MeshCounts);   // below 0
    CHECK(meshError(0x24, 2000) == MapError::MeshCutShort);   // faceEnd: its offsets past the item
    CHECK(meshError(0x1E, 0x7000) == MapError::MeshCutShort); // vertexCount: vertices past the item
    CHECK(meshError(0x26, 0x7000) == MapError::MeshCutShort); // verticesOffset past the item
    CHECK(meshError(0x28, 0x7000) == MapError::MeshFace);     // a face's offset past the item

    const size_t face1 = g_copy.get16(meshItem + 0x2A);

    CHECK(meshError(face1 + 6, 2) == MapError::MeshFace);        // 2 corners
    CHECK(meshError(face1 + 6, 0x100) == MapError::MeshFace);    // corners past the item
    CHECK(meshError(face1 + 8, 4) == MapError::MeshCorner);      // a vertex past the last
    CHECK(meshError(face1 + 8, 0xFFFF) == MapError::MeshCorner); // a negative vertex

    // A mesh item shorter than its head.
    TerrainMesh mesh;

    CHECK(mesh.open(g_copy.bytes().subspan(meshItem, 0x20)) == MapError::MeshCutShort);

    // The cell objects' record of another class.
    reset();

    size_t objectsAt = 0;

    for (size_t at = 0; at + 4 <= g_bytes.size(); ++at)
    {
        if (g_bytes.get16(at + 2) == 0x2004 && g_bytes.get16(at) == 24)
        {
            objectsAt = at;
        }
    }

    REQUIRE(objectsAt != 0);
    g_bytes.set16(objectsAt + 2, 0x2003);
    CHECK(openSubBlock(g_bytes.bytes(), &bad) == MapError::WrongClass);
    CHECK(bad == objectsAt);

    // The cell objects' count: below 0, above the length; a kind beyond the kinds (its low 9 bits).
    auto objectsError = [&](size_t offset, uint32_t value)
    {
        reset();
        g_bytes.set16(objectsAt + 4 + offset, value);

        return openSubBlock(g_bytes.bytes(), &bad);
    };

    CHECK(objectsError(0, 0xFFFF) == MapError::CellObjects);
    CHECK(bad == objectsAt);
    CHECK(objectsError(0, 3) == MapError::CellObjects);
    CHECK(objectsError(0, 1) == MapError::CellObjects); // shorter than its length
    CHECK(objectsError(2 + 6, 363) == MapError::CellObjects);
    CHECK(objectsError(2 + 6, 0x3FF) == MapError::CellObjects);
    CHECK(objectsError(2 + 6, 0xFE01) == MapError::None); // kind 1 with high bits
    CHECK(objectsError(2 + 6, 362) == MapError::None);

    // Every error has its words.
    for (uint8_t e = 0; e <= static_cast<uint8_t>(MapError::CellObjects); ++e)
    {
        CHECK(mapErrorText(static_cast<MapError>(e)) != "an unknown error");
    }
}

TEST_CASE("map: every byte of a sub-block changed: refused or read, never past its bytes")
{
    writeSubBlock();
    copyBytes();

    size_t opened = 0;

    for (size_t at = 0; at < g_copy.size(); ++at)
    {
        for (const uint8_t flip : {uint8_t{0x01}, uint8_t{0x80}, uint8_t{0xFF}})
        {
            g_bytes.at(at) = static_cast<uint8_t>(g_copy.bytes()[at] ^ flip);

            MapSubBlock block;

            if (block.open(g_bytes.bytes()) == MapError::None)
            {
                ++opened;

                // Walk every item and every mesh's faces and vertices.
                TerrainItemCursor items = block.tile().items();
                TerrainItem item;

                while (items.next(item))
                {
                    if (item.classId == MapClass::Mesh)
                    {
                        const TerrainMesh mesh = item.mesh();

                        for (int32_t f = 0; f < mesh.head().faceEnd; ++f)
                        {
                            const MeshFace face = mesh.face(f);

                            for (int32_t k = 0; k < face.count; ++k)
                            {
                                CHECK(mesh.vertex(face.corner(k)).z >= -0x8000);
                            }
                        }
                    }
                }
            }

            g_bytes.at(at) = g_copy.bytes()[at];
        }
    }

    CHECK(opened > 0); // a changed height or normal still reads
}

TEST_CASE("map: a cell's objects, their limits and which the original keeps")
{
    // A list of `count` objects of kind 7 (its 2 + 10 * count bytes, at most the limit's).
    static std::array<uint8_t, 2 + 10 * 520> list{};

    auto make = [&](int32_t count)
    {
        list.fill(0);
        list[0] = static_cast<uint8_t>(count);
        list[1] = static_cast<uint8_t>(count >> 8);

        for (int32_t i = 0; i < (count > 0 ? count : 0); ++i)
        {
            list[2 + 10 * static_cast<size_t>(i) + 6] = 7;
        }

        return std::span<const uint8_t>(list.data(), 2 + 10 * static_cast<size_t>(count > 0 ? count : 0));
    };

    CellObjectList objects;

    CHECK(objects.open(make(0)) == MapError::None);
    CHECK(objects.count() == 0);
    CHECK(objects.open(make(kCellObjectsMax)) == MapError::None);
    CHECK(objects.count() == kCellObjectsMax);
    CHECK(objects.entry(kCellObjectsMax - 1).kind == 7);
    CHECK(objects.open(make(kCellObjectsMax + 1)) == MapError::CellObjects);
    CHECK(objects.count() == 0);
    CHECK(objects.open(std::span<const uint8_t>(list.data(), 1)) == MapError::CellObjects);
    CHECK(objects.open(make(3).first(31)) == MapError::CellObjects);

    // Kept: a kind with a model, its detail level (flags bits 12..13) not above the detail (& 3).
    static ObjectKindTable kinds{};

    kinds[1].hasShape = true;
    kinds[2].hasShape = true;
    kinds[2].flags = 0x2800; // detail 2
    kinds[3].hasShape = true;
    kinds[3].flags = 0xB000; // detail 3, a high bit beside it

    CellObjectRecord entry{};

    entry.kind = 0x201; // kind 1
    CHECK(cellObjectKept(entry, kinds, 0));
    entry.kind = 4; // no model
    CHECK_FALSE(cellObjectKept(entry, kinds, 3));
    entry.kind = 2;
    CHECK_FALSE(cellObjectKept(entry, kinds, 1));
    CHECK(cellObjectKept(entry, kinds, 2));
    CHECK(cellObjectKept(entry, kinds, 6)); // 6 & 3
    CHECK_FALSE(cellObjectKept(entry, kinds, 5));
    entry.kind = 3;
    CHECK_FALSE(cellObjectKept(entry, kinds, 2));
    CHECK(cellObjectKept(entry, kinds, 3));
}

TEST_CASE("map: a tile's polygon and points read")
{
    writeSubBlock();

    MapSubBlock block;

    REQUIRE(block.open(g_bytes.bytes()) == MapError::None);

    TerrainItemCursor items = block.cell(5).tile.items();
    TerrainItem item;

    REQUIRE(items.next(item));
    REQUIRE(item.classId == MapClass::Polygon);

    const TerrainPolygon polygon = item.polygon();

    CHECK(polygon.head().style == 2);
    CHECK(polygon.head().count == 5);
    CHECK(polygon.point(4).z == 40);
    CHECK(polygon.point(4).x == 28);
    REQUIRE(items.next(item));
    REQUIRE(item.classId == MapClass::Points);

    const TerrainPoints points = item.points();

    CHECK(points.head().colour == 7);
    CHECK(points.head().count == 2);
    CHECK(points.point(1).z == 1);
    CHECK(points.point(1).x == 3);
}
