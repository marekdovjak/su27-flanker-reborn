// The ground's meshes the modern renderer draws (.claude/docs/scene.md "The ground's meshes"): a chunk of the map, a
// region with its sub-blocks and their cells, made into triangles once: the tiles' polygons by their styles (cut into
// triangles), the points and the style 1 polygons' dots as small squares, the meshes' faces (the low, far and near
// sets) with their normals made from the meshes and the colour by height the original's OpenGL driver gives them. The
// ground at sea level in the original's painter's order of its styles' depths, the meshes after it. Positions in
// metres from the chunk's centre, the world's axes (x, y up, z). Also the ground's reach by the altitude as the
// original computes it, the drawn surface's height under a point, and the sea past the map's last regions. Portable,
// no GL.
#pragma once

#include "core/Pose.h"
#include "data/Map.h"
#include "data/PictureTables.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace reborn::scene
{

// What a vertex of the ground is part of.
enum class GroundKind : uint8_t
{
    Polygon = 0,     // a tile's polygon, at sea level
    StyleOneDot = 1, // a style 1 polygon's corner (its first half) drawn as a dot at night (the camera's flag 0x10)
    Point = 2,       // a points item's point (the camera's flag 8)
    MeshNear = 3,    // a mesh's near face
    MeshFar = 4,     // a far face not of the low set
    MeshLow = 5,     // a low face (also of the far set)
    // 6: the renderer's dots near the camera
    MeshSkirt = 7, // the smooth look only: a near face's outer edge carried down to sea level (a mesh above it)
};

// A vertex of the ground: 20 floats, as the GPU takes it.
struct GroundVertex
{
    float x = 0.0f; // metres from the chunk's centre: east, up, the map's z
    float y = 0.0f;
    float z = 0.0f;
    float kind = 0.0f; // GroundKind
    float nx = 0.0f;   // the normal (unit): up at sea level; a mesh's smoothed over its faces at the vertex
    float ny = 1.0f;
    float nz = 0.0f;
    float style = -1.0f; // a polygon's (and its dots') style; -1 the others
    float shade = 0.0f;  // the smooth look's colour: a frame index (a mesh's near faces: by the height)
    float colour = 0.0f; // the flat look's colours (frame indices) and the pattern's number
    float colour2 = 0.0f;
    float pattern = 0.0f;
    float centreX = 0.0f; // the tile's centre (metres from the chunk's, at sea level) and its level; a mesh's centre
    float centreY = 0.0f; // and its radius (metres)
    float centreZ = 0.0f;
    float levelOrRadius = 0.0f;
    float cornerX = 0.0f; // a dot's corner (-1 or 1) and its side in the original's pixels; 0 the others
    float cornerY = 0.0f;
    float size = 0.0f;
    float spare = 0.0f;
};
static_assert(sizeof(GroundVertex) == 20 * sizeof(float));

// The original's numbers of the ground's drawing by the altitude (render-classic.md "The tiles' tree"): the rings of
// regions around the camera's and each level's reach (a tile's centre at most so far from the eye), in metres.
struct GroundReach
{
    int32_t rings = 0;
    std::array<float, data::kTileLevels> metres{};
};
GroundReach groundReach(int32_t altitude, bool mapView = false);

// The drawing order of the ground's styles at sea level: the original paints them by their depth in the draw list, the
// farthest first. A style's place in that order (0 the lowest), the dots of style 1 just above its polygons, the points
// above every polygon.
struct GroundLayers
{
    std::array<uint8_t, data::kGroundStyles> rank{};
    uint8_t layer(int16_t style) const
    {
        return static_cast<uint8_t>(2 * rank[static_cast<size_t>(style)]);
    }
    static constexpr uint8_t kPoints = 2 * data::kGroundStyles;
    static constexpr uint8_t kCount = kPoints + 1;
};
GroundLayers groundLayers(const data::PictureTables& tables);

// What a chunk's making found (counted; the tests and the log).
struct GroundCounts
{
    uint32_t polygons = 0;        // polygons filled
    uint32_t polygonsLeftOut = 0; // style 5, a style past the table, an outline only, under 3 corners
    uint32_t polygonsForced = 0;  // cut into triangles by force (not a simple polygon: crossing or touching edges)
    uint32_t points = 0;          // the points items' points
    uint32_t styleOneDots = 0;
    uint32_t meshes = 0;
    uint32_t meshFaces = 0;  // all the meshes' faces (low, far and near)
    uint32_t meshSkirts = 0; // the near faces' outer edges above sea level carried down to it
    uint32_t subBlocks = 0;
    uint32_t cells = 0; // the cells' tiles
    bool full = false;  // a part did not fit: the chunk is missing it
};

// A mesh's near faces' colour by height, as the original's OpenGL driver gives it (scene.md "The ground's meshes"):
// over the faces, the lowest and the highest of their styles' colours and of their corners' heights; a corner at
// height 0 takes its face's colour, any other the lowest colour plus its height's share of the colours' span
// (truncated). One colour only: every corner its face's colour.
struct MeshShading
{
    int32_t lowColour = 0;
    int32_t highColour = 0;
    int32_t lowY = 0;
    int32_t highY = 0;
    int32_t colour(int32_t faceColour, int32_t y) const;
};
MeshShading meshShading(const data::TerrainMesh& mesh, const data::PictureTables& tables);

// The chunk of the map a region's block coordinates name (both & 0xFFF0) made into triangles: begin, the region's
// tile and the sub-blocks (each with its cells) in any order, then finish. Writes into the spans given; a part that
// does not fit is left out (counts().full). The triangles of the ground at sea level come first, sorted by their layer
// (the original's order), the meshes' after them.
class GroundChunkBuilder
{
public:
    void setTables(const data::PictureTables& tables);

    void begin(uint16_t regionZ, uint16_t regionX, std::span<GroundVertex> vertices, std::span<uint32_t> indices);
    void addRegion(const data::MapRegion& region);
    void addSubBlock(uint16_t blockZ, uint16_t blockX, const data::MapSubBlock& subBlock);
    // Sorts the sea level's triangles by layer (a counting sort through `scratch`, as many entries as the indices).
    void finish(std::span<uint32_t> scratch);

    size_t vertexCount() const
    {
        return vertexCount_;
    }
    size_t indexCount() const
    {
        return flatIndices_ + meshIndices_;
    }
    // The sea level's triangles' indices first, then the meshes'.
    size_t flatIndexCount() const
    {
        return flatIndices_;
    }
    size_t meshIndexCount() const
    {
        return meshIndices_;
    }
    const GroundCounts& counts() const
    {
        return counts_;
    }
    float highest() const // the highest point (metres)
    {
        return highest_;
    }

    // The most corners of a polygon (the original's buffer).
    static constexpr size_t kMaxCorners = 0x400;
    // Room enough for a chunk: SCE 1.5's largest takes 46,413 vertices and 64,779 indices (GroundMeshesGameTests).
    static constexpr size_t kChunkVertices = 98304;
    static constexpr size_t kChunkIndices = 3 * 65536;

private:
    struct Point2
    {
        int32_t z = 0;
        int32_t x = 0;
    };
    void addTile(const data::TerrainTile& tile, int32_t level, float offsetZ, float offsetX, float unit);
    void addPolygon(const data::TerrainPolygon& polygon, int32_t level, float offsetZ, float offsetX, float unit);
    void addPoints(const data::TerrainPoints& points, float offsetZ, float offsetX, float unit, int32_t level);
    void addDot(float z, float x, GroundKind kind, int16_t style, uint8_t colour, float size, float centreZ,
                float centreX, int32_t level, uint8_t layer);
    void addMesh(const data::TerrainMesh& mesh, float offsetZ, float offsetX);
    bool room(size_t vertices, size_t indices) const;
    void flatTriangle(uint32_t a, uint32_t b, uint32_t c, uint8_t layer);
    void meshTriangle(uint32_t a, uint32_t b, uint32_t c);
    // Cuts the polygon of `count` corners (points_) into triangles of their numbers; false when forced.
    bool triangulate(size_t count, std::span<std::array<uint16_t, 3>> out, size_t& made);

    data::PictureTables tables_{};
    GroundLayers layers_{};
    std::span<GroundVertex> vertices_;
    std::span<uint32_t> indices_;
    size_t vertexCount_ = 0;
    size_t flatIndices_ = 0; // from the start
    size_t meshIndices_ = 0; // from the end, reversed into place by finish
    GroundCounts counts_{};
    float highest_ = 0.0f;
    uint16_t regionZ_ = 0;
    uint16_t regionX_ = 0;
    std::array<uint8_t, 0x10000> triangleLayer_{}; // the sea level's triangles' layers, while the chunk is made
    std::array<Point2, kMaxCorners> points_{};
    std::array<uint16_t, kMaxCorners> ring_{};
    std::array<std::array<uint16_t, 3>, kMaxCorners> triangles_{};
    std::array<float, 3 * 2048> normals_{};
    struct MeshEdge
    {
        uint16_t a = 0; // the mesh's vertices, the lower number first
        uint16_t b = 0;
        int32_t face = 0; // the first face that has it
        uint32_t uses = 0;
    };
    static constexpr size_t kMaxMeshEdges = 8192;
    std::array<MeshEdge, kMaxMeshEdges> edges_{};
    void addSkirts(const data::TerrainMesh& mesh, const MeshShading& shading, float offsetZ, float offsetX,
                   float centreX, float centreY, float centreZ);
};

// The regions' squares around the camera's region: `i` along z and `k` along x, each from -rings to rings.
struct GroundSquares
{
    static constexpr int32_t kMaxRings = 8;
    static constexpr size_t kMaxSquares = (2 * kMaxRings + 1) * (2 * kMaxRings + 1);
    int32_t rings = 0;    // at most kMaxRings
    uint16_t centreZ = 0; // the camera's region (block coordinates, & 0xFFF0)
    uint16_t centreX = 0;
    int32_t eyeZ = 0; // the camera (world units)
    int32_t eyeX = 0;

    size_t count() const
    {
        return static_cast<size_t>((2 * rings + 1) * (2 * rings + 1));
    }
    size_t index(int32_t i, int32_t k) const
    {
        return static_cast<size_t>((i + rings) * (2 * rings + 1) + (k + rings));
    }
    // A square's region (block coordinates, wrapping in 16 bits as the map's names do).
    uint16_t regionZ(int32_t i) const
    {
        return static_cast<uint16_t>(centreZ + 16 * i);
    }
    uint16_t regionX(int32_t k) const
    {
        return static_cast<uint16_t>(centreX + 16 * k);
    }
    // A square's centre (world units, not wrapped).
    int64_t centreUnitsZ(int32_t i) const;
    int64_t centreUnitsX(int32_t k) const;
    // Across the ground from the camera to the square's nearest point (metres; 0 inside).
    float nearestMetres(int32_t i, int32_t k) const;
};
GroundSquares groundSquares(const core::fixed::Vector3i& eye, int32_t rings);

// What the renderer knows of a square's region: not yet read, some block of the map there, or none.
enum class RegionState : uint8_t
{
    Unknown = 0,
    Present = 1,
    Absent = 2,
};

// The style of the sea's polygons: SCE 1.5's regions' tiles have polygons of this style only (GroundMeshesGameTests).
inline constexpr int16_t kStyleSea = 0;

// The sea past the map's last regions (render-modern.md "The ground": the smooth look; past them the simulation's
// ground is the sea at 0 m): over each square whose region is Absent (`states`, by `squares.index`) and whose nearest
// point is within `reach` metres, a quad of the sea's style at sea level from corner to corner, as a region's tile's
// polygon (kind Polygon, level 0, the tile's centre the square's): its two triangles (0, 1, 2) and (0, 2, 3). The
// positions and the centres in metres from the camera across the ground (y 0). Returns the vertices written (4 a
// square, as many squares as fit).
size_t seaBeyondMap(const GroundSquares& squares, float reach, std::span<const RegionState> states,
                    const data::PictureTables& tables, std::span<GroundVertex> out);

// The drawn surface's height under a point (metres from the chunk's centre) by the meshes' near faces: the highest of
// the triangles that hold it seen from above; false where none does.
bool drawnMeshHeight(std::span<const GroundVertex> vertices, std::span<const uint32_t> meshIndices, float x, float z,
                     float& height);

} // namespace reborn::scene
