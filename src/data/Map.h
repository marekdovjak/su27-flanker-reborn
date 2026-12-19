// The map's blocks (*.map in MAP.LBB and MAP0.LBB): a block's file name from its coordinates, a region (16 x 16 cells
// of 4 km: the coarse heights and its tile) and a sub-block (4 x 4 cells: its tile, then each cell's tile and objects),
// a tile's items (polygons, meshes, points) and a mesh's faces and vertices. Every part is checked when a block is
// opened, so a damaged block is refused with its reason (.claude/docs/map.md). Holds views of the bytes given.
#pragma once

#include "core/Types.h"
#include "core/X86.h"

#include <array>
#include <bit>
#include <cstddef>
#include <span>
#include <string_view>

namespace reborn::data
{

#pragma pack(push, 1)
// A region's coarse heights in metres (0x222 bytes), when its flags' bit 0 is set.
struct REBORN_PACKED RegionHeightsRecord
{
    int16_t unused0;                  // read by nothing
    std::array<int16_t, 16> quarters; // the 16 km quarters, by (x & 0xC) | (z & 0xC) >> 2 of the block coordinates
    std::array<int16_t, 256> cells;   // the 4 km cells, by (x & 0xF) << 4 | (z & 0xF)
};

// A record of an object in a block: its length (the class number and the body), its class number.
struct REBORN_PACKED MapRecordHead
{
    uint16_t length;
    uint16_t classId;
};

// A tile's body after its class number, then its items one after another, each a record (MapRecordHead and the
// body).
struct REBORN_PACKED TerrainTileHead
{
    int16_t count;      // the items
    uint16_t itemBytes; // the items' lengths added up
};

// A mesh item from its class number; the offsets count from the item's first byte. The face offsets (faceEnd of
// them, 16 bits each) follow this head, the vertices (MapVertexRecord) lie at verticesOffset, each face
// (MeshFaceRecord and its corners) at its offset. Coordinates (z, x, y) in metres from the sub-block's centre.
struct REBORN_PACKED TerrainMeshRecord
{
    uint16_t classId;
    uint16_t bytes; // the item's bytes after the class number
    int16_t radius;
    std::array<int16_t, 3> boxMin; // z, x, y
    std::array<int16_t, 3> boxMax;
    std::array<int16_t, 3> centre;
    int16_t faceRadius; // the near faces' groups farther than this from a point are passed over
    int16_t vertexCountLow;
    int16_t vertexCountFar;
    int16_t vertexCount; // all the vertices
    int16_t faceEndLow;
    int16_t faceEndFar; // the near faces are faceEndFar..faceEnd - 1
    int16_t faceEnd;    // all the faces
    uint16_t verticesOffset;
};

// A face of a mesh: its normal (z, x, y), the count of its corners; the corners' vertex numbers (16 bits) follow.
struct REBORN_PACKED MeshFaceRecord
{
    std::array<int16_t, 3> normal;
    int16_t count;
};

struct REBORN_PACKED MapVertexRecord
{
    int16_t z;
    int16_t x;
    int16_t y;
};
#pragma pack(pop)

static_assert(sizeof(RegionHeightsRecord) == 0x222);
static_assert(offsetof(RegionHeightsRecord, unused0) == 0x0);
static_assert(offsetof(RegionHeightsRecord, quarters) == 0x2);
static_assert(offsetof(RegionHeightsRecord, cells) == 0x22);
static_assert(sizeof(MapRecordHead) == 4);
static_assert(offsetof(MapRecordHead, length) == 0);
static_assert(offsetof(MapRecordHead, classId) == 2);
static_assert(sizeof(TerrainTileHead) == 4);
static_assert(offsetof(TerrainTileHead, count) == 0);
static_assert(offsetof(TerrainTileHead, itemBytes) == 2);
static_assert(sizeof(TerrainMeshRecord) == 0x28);
static_assert(offsetof(TerrainMeshRecord, classId) == 0x0);
static_assert(offsetof(TerrainMeshRecord, bytes) == 0x2);
static_assert(offsetof(TerrainMeshRecord, radius) == 0x4);
static_assert(offsetof(TerrainMeshRecord, boxMin) == 0x6);
static_assert(offsetof(TerrainMeshRecord, boxMax) == 0xC);
static_assert(offsetof(TerrainMeshRecord, centre) == 0x12);
static_assert(offsetof(TerrainMeshRecord, faceRadius) == 0x18);
static_assert(offsetof(TerrainMeshRecord, vertexCountLow) == 0x1A);
static_assert(offsetof(TerrainMeshRecord, vertexCountFar) == 0x1C);
static_assert(offsetof(TerrainMeshRecord, vertexCount) == 0x1E);
static_assert(offsetof(TerrainMeshRecord, faceEndLow) == 0x20);
static_assert(offsetof(TerrainMeshRecord, faceEndFar) == 0x22);
static_assert(offsetof(TerrainMeshRecord, faceEnd) == 0x24);
static_assert(offsetof(TerrainMeshRecord, verticesOffset) == 0x26);
static_assert(sizeof(MeshFaceRecord) == 8);
static_assert(offsetof(MeshFaceRecord, normal) == 0);
static_assert(offsetof(MeshFaceRecord, count) == 6);
static_assert(sizeof(MapVertexRecord) == 6);
static_assert(offsetof(MapVertexRecord, z) == 0);
static_assert(offsetof(MapVertexRecord, x) == 2);
static_assert(offsetof(MapVertexRecord, y) == 4);

// The class numbers of the map's objects.
enum class MapClass : uint16_t
{
    Tile = 0x2003,
    CellObjects = 0x2004,
    Polygon = 0x2005,
    Mesh = 0x2006,
    Points = 0x200E,
};

// The levels of the map's blocks: a region of 16 x 16 cells (65.5 km), a sub-block of 4 x 4 cells (16 km), a cell
// (4 km).
enum class MapLevel : uint8_t
{
    Region = 0,
    SubBlock = 2,
    Cell = 4,
};

// A world coordinate's block coordinate: the coordinate >> 17 (an arithmetic shift), kept in 16 bits.
constexpr uint16_t mapBlockOf(int32_t world)
{
    return static_cast<uint16_t>(core::x86::sar(world, 17));
}

// A block coordinate rounded down to the first cell of its block at the level (a cell's own at Cell).
constexpr uint16_t mapBlockCorner(uint16_t block, MapLevel level)
{
    switch (level)
    {
    case MapLevel::Region:
        return static_cast<uint16_t>(block & 0xFFF0);
    case MapLevel::SubBlock:
        return static_cast<uint16_t>(block & 0xFFFC);
    case MapLevel::Cell:
        break;
    }
    return block;
}

// The world coordinate of the centre of a block at the level: its corner (sign-extended) << 17 plus half its size.
constexpr int32_t mapBlockCentre(uint16_t block, MapLevel level)
{
    const int32_t half = level == MapLevel::Cell ? 0x10000 : (level == MapLevel::SubBlock ? 0x40000 : 0x100000);
    const int32_t corner = static_cast<int16_t>(mapBlockCorner(block, level));
    return core::x86::add(core::x86::shl(corner, 17), half);
}

// A block's file name: a region "zzzxxx.map", a sub-block (or a cell, by its sub-block) "zzzxxxs.map": the block
// coordinates >> 4 (logical, in 16 bits) in three lower-case hexadecimal digits each, z first, then the sub-block in
// its region, (x & 0xC) | (z & 0xC) >> 2.
struct MapFileName
{
    std::array<char, 12> text{};
    uint8_t length = 0;

    std::string_view view() const
    {
        return std::string_view(text.data(), length);
    }
};
MapFileName mapFileName(uint16_t blockZ, uint16_t blockX, MapLevel level);

enum class MapError : uint8_t
{
    None,
    CutShort,     // a part runs past the end of the block's bytes
    AfterEnd,     // bytes after the block's last part
    RecordLength, // a record's length is not what its parts read (shorter than its class number included)
    WrongClass,   // a record of another class than its place holds
    UnknownItem,  // a tile's item of a class a tile does not hold (the original's fatal error 5)
    TileCount,    // a tile's count of items below 0
    TileBytes,    // a tile's figure of its items' bytes is not theirs
    ItemLength,   // a polygon's or points' length is not that of its count of points
    MeshCutShort, // a mesh's head, its face offsets or its vertices past the item's end
    MeshSize,     // a mesh's byte count is not its item's
    MeshCounts,   // a mesh's counts of vertices or face ends below 0 or out of order
    MeshFace,     // a mesh's face past the item's end, or with fewer than 3 corners
    MeshCorner,   // a face's corner names no vertex of the mesh
};

// The error in words, for a message.
std::string_view mapErrorText(MapError error);

// A face of a checked mesh.
struct MeshFace
{
    std::array<int16_t, 3> normal{}; // z, x, y
    int16_t count = 0;
    std::span<const uint8_t> corners; // count corners, 16 bits each

    int16_t corner(int32_t index) const // index < count
    {
        const size_t at = static_cast<size_t>(index) * 2;
        return static_cast<int16_t>(corners[at] | (corners[at + 1] << 8));
    }
};

// A mesh item, checked by open: every face and its corners inside the item, every corner a vertex.
class TerrainMesh
{
public:
    // The item from its class number (its record's length bytes).
    MapError open(std::span<const uint8_t> item);
    // An item that open accepted before (a tile's item): not checked again.
    static TerrainMesh ofChecked(std::span<const uint8_t> item);

    const TerrainMeshRecord& head() const
    {
        return head_;
    }
    // The offset of the face at the index (index < faceEnd), from the item's first byte.
    uint16_t faceOffset(int32_t index) const;
    MeshFace face(int32_t index) const;
    MapVertexRecord vertex(int32_t index) const; // index < vertexCount

private:
    std::span<const uint8_t> item_;
    TerrainMeshRecord head_{};
};

// An item of a tile: its class number and its bytes from the class number (its record's length).
struct TerrainItem
{
    MapClass classId = MapClass::Polygon;
    std::span<const uint8_t> bytes;

    TerrainMesh mesh() const // classId == Mesh
    {
        return TerrainMesh::ofChecked(bytes);
    }
};

class TerrainItemCursor
{
public:
    // The next item; false after the last.
    bool next(TerrainItem& item);

private:
    friend class TerrainTile;
    std::span<const uint8_t> items_;
    size_t offset_ = 0;
    int32_t left_ = 0;
};

// A tile: a list of items. An absent tile (a record of length 0) has none.
class TerrainTile
{
public:
    bool present() const
    {
        return present_;
    }
    int16_t count() const
    {
        return count_;
    }
    TerrainItemCursor items() const;

private:
    friend class MapBlockReader;
    bool present_ = false;
    int16_t count_ = 0;
    std::span<const uint8_t> items_;
};

// A region's file (level 0): its flags, the coarse heights when bit 0 says so, its tile.
class MapRegion
{
public:
    // The file's bytes; on an error badOffset() is where the faulty part starts. The bytes must live while it is used.
    MapError open(std::span<const uint8_t> file);

    uint16_t flags() const
    {
        return flags_;
    }
    bool hasHeights() const
    {
        return (flags_ & 1) != 0;
    }
    const RegionHeightsRecord& heights() const // hasHeights()
    {
        return heights_;
    }
    const TerrainTile& tile() const
    {
        return tile_;
    }
    size_t badOffset() const
    {
        return badOffset_;
    }

private:
    uint16_t flags_ = 0;
    RegionHeightsRecord heights_{};
    TerrainTile tile_;
    size_t badOffset_ = 0;
};

// A cell of a sub-block: its tile and its objects' record (CellObjects: the body after the class number, empty when
// absent; .claude/docs/map.md).
struct MapCell
{
    TerrainTile tile;
    bool hasObjects = false;
    std::span<const uint8_t> objects;
};

// A sub-block's file (level 2): a 16-bit word, its tile, then its 16 cells, by (x & 3) << 2 | (z & 3).
class MapSubBlock
{
public:
    static constexpr size_t kCells = 16;

    MapError open(std::span<const uint8_t> file);

    int16_t word() const
    {
        return word_;
    }
    const TerrainTile& tile() const
    {
        return tile_;
    }
    const MapCell& cell(size_t index) const // index < kCells
    {
        return cells_[index];
    }
    size_t badOffset() const
    {
        return badOffset_;
    }

private:
    int16_t word_ = 0;
    TerrainTile tile_;
    std::array<MapCell, kCells> cells_{};
    size_t badOffset_ = 0;
};

} // namespace reborn::data
