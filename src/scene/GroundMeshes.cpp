#include "scene/GroundMeshes.h"

#include "core/FixedMath.h"
#include "core/X86.h"
#include "data/Palette.h"
#include "data/Symbol.h"
#include "scene/PictureLooks.h"

#include <utility>

namespace reborn::scene
{

namespace
{
namespace x86 = core::x86;

constexpr float kMetresPerUnit = 1.0f / 32.0f;
constexpr int32_t kTileCentreUnit = 256;    // a tile's distance is its centre's position >> 8 (8 m)
constexpr uint8_t kStyleOneDotColour = 0xE; // the original's dots of style 1: colour 0xE, the fourth dot symbol
constexpr size_t kStyleOneDotSymbol = 3;
constexpr float kSolidPattern = 17.0f; // the ground's fill mode 0: one colour (the renderer's pattern 17: all set)
constexpr size_t kMaxMeshVertices = 2048;
// Two faces are rivals where triangles of theirs overlap, seen from above, over a piece at least so wide (twice its
// area over its outline: a shared edge's rounding is no overlap), and nowhere in it farther apart than the rounding of
// the map's heights (metres).
constexpr double kRivalWidth = 2.0;
constexpr double kRivalHeight = 1.0;
constexpr int32_t kRegionUnits = 0x200000; // a region's side in world units

float squareRootOf(float value)
{
    if (!(value > 0.0f))
    {
        return 0.0f;
    }

    float r = value > 1.0f ? value : 1.0f;

    for (int i = 0; i < 40; ++i)
    {
        const float next = 0.5f * (r + value / r);

        if (next == r)
        {
            break;
        }

        r = next;
    }

    return r;
}

int64_t cross(int64_t az, int64_t ax, int64_t bz, int64_t bx, int64_t cz, int64_t cx)
{
    return (bz - az) * (cx - ax) - (bx - ax) * (cz - az);
}

// The world units from one block's centre to another's, in metres.
float metresBetween(uint16_t from, data::MapLevel fromLevel, uint16_t to, data::MapLevel toLevel)
{
    const int64_t a = data::mapBlockCentre(from, fromLevel);
    const int64_t b = data::mapBlockCentre(to, toLevel);

    return static_cast<float>(b - a) * kMetresPerUnit;
}

float patternOf(int32_t fillMode, int32_t pattern)
{
    // 0 one colour; 1 and 4 the two colours by the pattern, 2 and 5 the same with the clear bits kept (taken as the
    // second colour here); 3 recolours what lies under (taken as one colour).
    if (fillMode == 0 || fillMode == 3 || fillMode > 5 || pattern < 0 ||
        static_cast<size_t>(pattern) >= data::kFillPatterns)
    {
        return kSolidPattern;
    }

    return static_cast<float>(pattern);
}

float frameIndex(int32_t colour)
{
    return static_cast<float>((colour + data::kGameColourBase) & 0xFF);
}

// Whether two triangles are rivals: the first cut by the second's sides (seen from above, relative to its first
// corner), the piece left wide enough and their planes near enough at every corner of it.
bool rivalTriangles(const std::array<const GroundVertex*, 3>& first, const std::array<const GroundVertex*, 3>& second)
{
    struct Point
    {
        double x = 0.0;
        double y = 0.0;
        double z = 0.0;
    };

    // Most pairs lie apart by their bounds, across the ground or by the height.
    const auto apart = [&first, &second](float GroundVertex::* axis, float by)
    {
        const float a0 = first[0]->*axis;
        const float a1 = first[1]->*axis;
        const float a2 = first[2]->*axis;
        const float b0 = second[0]->*axis;
        const float b1 = second[1]->*axis;
        const float b2 = second[2]->*axis;
        const auto low = [](float p, float q, float r) { return p < q ? (p < r ? p : r) : (q < r ? q : r); };
        const auto high = [](float p, float q, float r) { return p > q ? (p > r ? p : r) : (q > r ? q : r); };

        return high(a0, a1, a2) + by <= low(b0, b1, b2) || high(b0, b1, b2) + by <= low(a0, a1, a2);
    };

    if (apart(&GroundVertex::x, 0.0f) || apart(&GroundVertex::z, 0.0f) ||
        apart(&GroundVertex::y, 1.001f * static_cast<float>(kRivalHeight)))
    {
        return false;
    }

    const GroundVertex& origin = *first[0];

    const auto local = [&origin](const GroundVertex& v)
    {
        return Point{static_cast<double>(v.x) - static_cast<double>(origin.x), static_cast<double>(v.y),
                     static_cast<double>(v.z) - static_cast<double>(origin.z)};
    };

    const auto side = [](const Point& a, const Point& b, const Point& p)
    { return (b.x - a.x) * (p.z - a.z) - (b.z - a.z) * (p.x - a.x); };
    std::array<Point, 3> a{local(*first[0]), local(*first[1]), local(*first[2])};
    std::array<Point, 3> b{local(*second[0]), local(*second[1]), local(*second[2])};
    double areaA = side(a[0], a[1], a[2]);
    double areaB = side(b[0], b[1], b[2]);

    if (areaA == 0.0 || areaB == 0.0)
    {
        return false;
    }

    if (areaB < 0.0)
    {
        std::swap(b[1], b[2]);
        areaB = -areaB;
    }

    if (areaA < 0.0)
    {
        std::swap(a[1], a[2]);
        areaA = -areaA;
    }

    // The others mostly by a side of one with all of the other beyond it (neighbours share one).
    for (size_t k = 0; k < 3; ++k)
    {
        const Point& a0 = a[k];
        const Point& a1 = a[(k + 1) % 3];
        const Point& b0 = b[k];
        const Point& b1 = b[(k + 1) % 3];

        if ((side(a0, a1, b[0]) <= 0.0 && side(a0, a1, b[1]) <= 0.0 && side(a0, a1, b[2]) <= 0.0) ||
            (side(b0, b1, a[0]) <= 0.0 && side(b0, b1, a[1]) <= 0.0 && side(b0, b1, a[2]) <= 0.0))
        {
            return false;
        }
    }

    // A triangle cut by three lines: at most six corners.
    std::array<Point, 8> piece{a[0], a[1], a[2]};
    size_t corners = 3;

    for (size_t k = 0; k < 3 && corners >= 3; ++k)
    {
        const Point& from = b[k];
        const Point& to = b[(k + 1) % 3];
        std::array<Point, 8> kept{};
        size_t count = 0;

        for (size_t i = 0; i < corners && count + 2 <= kept.size(); ++i)
        {
            const Point& p = piece[i];
            const Point& q = piece[(i + 1) % corners];
            const double sp = side(from, to, p);
            const double sq = side(from, to, q);

            if (sp >= 0.0)
            {
                kept[count++] = p;
            }

            if ((sp > 0.0 && sq < 0.0) || (sp < 0.0 && sq > 0.0))
            {
                const double t = sp / (sp - sq);

                kept[count++] = Point{p.x + t * (q.x - p.x), p.y + t * (q.y - p.y), p.z + t * (q.z - p.z)};
            }
        }

        piece = kept;
        corners = count;
    }

    if (corners < 3)
    {
        return false;
    }

    double area = 0.0;
    double outline = 0.0;

    for (size_t i = 0; i < corners; ++i)
    {
        const Point& p = piece[i];
        const Point& q = piece[(i + 1) % corners];
        const double gap =
            (side(b[1], b[2], p) * b[0].y + side(b[2], b[0], p) * b[1].y + side(b[0], b[1], p) * b[2].y) / areaB - p.y;

        if (gap > kRivalHeight || gap < -kRivalHeight)
        {
            return false;
        }

        area += p.x * q.z - q.x * p.z; // twice

        const double x = q.x > p.x ? q.x - p.x : p.x - q.x;
        const double z = q.z > p.z ? q.z - p.z : p.z - q.z;

        outline += x > z ? x + 0.5 * z : z + 0.5 * x; // its length without a root, at most 12 % over
    }

    return (area < 0.0 ? -area : area) >= kRivalWidth * outline;
}

} // namespace

uint32_t contestedLayers(std::span<const ContestedFace> faces, std::span<const FaceRivals> rivals, const GroundEye* eye,
                         std::span<int32_t> keys, std::span<uint8_t> layers)
{
    const size_t count = faces.size();

    if (keys.size() < count || layers.size() < count)
    {
        return 0;
    }

    for (size_t i = 0; i < count; ++i)
    {
        const ContestedFace& face = faces[i];

        keys[i] = eye == nullptr
                      ? 0
                      : core::fixed::approxLength3(eye->z - face.z, eye->x - face.x, eye->y - face.y) + face.more;
        layers[i] = 0;
    }

    // Pushed down pair by pair until every pair lies right: the order of any two is one of all, so it ends.
    uint32_t used = count > 0 ? 1 : 0;

    for (bool moved = true; moved;)
    {
        moved = false;

        for (const FaceRivals& pair : rivals)
        {
            const bool first = keys[pair.a] <= keys[pair.b]; // the lower number, the earlier in the file
            const uint8_t top = layers[first ? pair.a : pair.b];
            uint8_t& under = layers[first ? pair.b : pair.a];

            if (under <= top && top < 0xFF)
            {
                under = static_cast<uint8_t>(top + 1);
                used = under + 1u > used ? under + 1u : used;
                moved = true;
            }
        }
    }

    return used;
}

GroundReach groundReach(int32_t altitude, bool mapView)
{
    // The original's numbers (render-classic.md "The tiles' tree"), in its units of a tile's centre (8 m).
    GroundReach result;

    const auto ringsByAltitude = [altitude]()
    {
        if (altitude > 0x55F00)
        {
            return 4;
        }

        if (altitude > 0x27100)
        {
            return 3;
        }

        return (altitude > 0x7D00 ? 1 : 0) + 1;
    };

    std::array<uint16_t, data::kTileLevels> reach{};

    if (mapView)
    {
        result.rings = altitude > 0x30D400 ? 16 : (altitude > 0x138800 ? 8 : ringsByAltitude());
        reach = {0xE947, 0x5DC, 0x5DC, 0x5DC, 0x5DC, 0, 0};
    }
    else
    {
        int16_t share = 0x4000;

        if (altitude < 0x2580)
        {
            share = 0x154F;

            if (altitude > 0xC80)
            {
                const int32_t low = static_cast<int16_t>(static_cast<uint16_t>(static_cast<uint32_t>(altitude)));

                share = static_cast<int16_t>(x86::idiv(int64_t{x86::shl(low, 14)}, int32_t{0x2580}).quotient);
            }
        }

        const uint16_t near2 = static_cast<uint16_t>(x86::sar(x86::mul(int32_t{share}, int32_t{3000}), 14));
        const uint16_t near4 = static_cast<uint16_t>(x86::sar(x86::mul(int32_t{share}, int32_t{1500}), 14));

        reach = {0x57E4, near2, near2, near4, near4, 0xFA, 0xFA};
        result.rings = ringsByAltitude();
    }

    uint16_t more = 0x16B8;

    for (size_t i = 0; i < reach.size(); ++i)
    {
        reach[i] = static_cast<uint16_t>(reach[i] + more);
        more = static_cast<uint16_t>(more >> 1);
        result.metres[i] = static_cast<float>(reach[i]) * static_cast<float>(kTileCentreUnit) * kMetresPerUnit;
    }

    return result;
}

GroundLayers groundLayers(const data::PictureTables& tables)
{
    GroundLayers layers;

    for (size_t i = 0; i < data::kGroundStyles; ++i)
    {
        // Below it: every style the original paints first (a greater depth, or the same depth and a lower number).
        uint8_t below = 0;

        for (size_t k = 0; k < data::kGroundStyles; ++k)
        {
            const int32_t a = tables.groundStyles[k].depth;
            const int32_t b = tables.groundStyles[i].depth;

            if (a > b || (a == b && k < i))
            {
                ++below;
            }
        }

        layers.rank[i] = below;
    }

    return layers;
}

int32_t MeshShading::colour(int32_t faceColour, int32_t y) const
{
    if (lowColour == highColour || y == 0)
    {
        return faceColour;
    }

    if (highY == lowY)
    {
        return lowColour;
    }

    // The original: a float of the colours' span over the heights' span, times the height above the lowest,
    // truncated, added in 8 bits.
    const float perMetre = static_cast<float>(highColour - lowColour) / static_cast<float>(highY - lowY);
    const double share = static_cast<double>(y - lowY) * static_cast<double>(perMetre);
    const int32_t steps = static_cast<int32_t>(share);

    return (lowColour + steps) & 0xFF;
}

MeshShading meshShading(const data::TerrainMesh& mesh, const data::PictureTables& tables)
{
    MeshShading shading;
    const data::TerrainMeshRecord& head = mesh.head();

    shading.lowColour = 0xFF;
    shading.highColour = 0;
    shading.lowY = -1;
    shading.highY = -1;

    for (int32_t i = head.faceEndFar; i < head.faceEnd; ++i)
    {
        const data::MeshStyleRecord* style = meshStyle(tables, meshNearStyle(i));

        if (style == nullptr)
        {
            continue;
        }

        const int32_t colour = style->colour;

        shading.lowColour = colour < shading.lowColour ? colour : shading.lowColour;
        shading.highColour = colour > shading.highColour ? colour : shading.highColour;

        const data::MeshFace face = mesh.face(i);

        for (int32_t k = 0; k < face.count; ++k)
        {
            const int32_t y = mesh.vertex(face.corner(k)).y;

            if (shading.lowY < 0 || y < shading.lowY)
            {
                shading.lowY = y;
            }

            if (shading.highY < 0 || y > shading.highY)
            {
                shading.highY = y;
            }
        }
    }

    if (shading.lowColour > shading.highColour)
    {
        shading.lowColour = shading.highColour = 0;
    }

    return shading;
}

void GroundChunkBuilder::setTables(const data::PictureTables& tables)
{
    tables_ = tables;
    layers_ = groundLayers(tables);
}

void GroundChunkBuilder::begin(uint16_t regionZ, uint16_t regionX, std::span<GroundVertex> vertices,
                               std::span<uint32_t> indices)
{
    regionZ_ = data::mapBlockCorner(regionZ, data::MapLevel::Region);
    regionX_ = data::mapBlockCorner(regionX, data::MapLevel::Region);
    vertices_ = vertices;
    indices_ = indices;
    vertexCount_ = 0;
    flatIndices_ = 0;
    meshIndices_ = 0;
    contestedIndices_ = 0;
    contestedCount_ = 0;
    rivalCount_ = 0;
    faceCount_ = 0;
    setCount_ = 0;
    counts_ = GroundCounts{};
    highest_ = 0.0f;
}

bool GroundChunkBuilder::room(size_t vertices, size_t indices) const
{
    return vertexCount_ + vertices <= vertices_.size() && flatIndices_ + meshIndices_ + indices <= indices_.size() &&
           vertexCount_ + vertices <= 0xFFFFFFFFu;
}

void GroundChunkBuilder::flatTriangle(uint32_t a, uint32_t b, uint32_t c, uint8_t layer)
{
    triangleLayer_[flatIndices_ / 3] = layer;
    indices_[flatIndices_++] = a;
    indices_[flatIndices_++] = b;
    indices_[flatIndices_++] = c;
}

void GroundChunkBuilder::meshTriangle(uint32_t a, uint32_t b, uint32_t c)
{
    // From the end, three at a time; finish puts them after the sea level's in their order.
    if (meshIndices_ / 3 == triangleContested_.size())
    {
        counts_.full = true;
        return;
    }

    triangleContested_[meshIndices_ / 3] = false;
    meshIndices_ += 3;

    const size_t at = indices_.size() - meshIndices_;

    indices_[at] = a;
    indices_[at + 1] = b;
    indices_[at + 2] = c;
}

void GroundChunkBuilder::addRegion(const data::MapRegion& region)
{
    // A region's tile in units of 2^7 world units (4 m) from the region's centre.
    addTile(region.tile(), 0, 0.0f, 0.0f, 128.0f * kMetresPerUnit);
}

void GroundChunkBuilder::addSubBlock(uint16_t blockZ, uint16_t blockX, const data::MapSubBlock& subBlock)
{
    using data::MapLevel;
    const uint16_t z = data::mapBlockCorner(blockZ, MapLevel::SubBlock);
    const uint16_t x = data::mapBlockCorner(blockX, MapLevel::SubBlock);

    ++counts_.subBlocks;
    findRivals(); // the sub-block's before, if not asked for

    // The sub-block's tile in metres (2^5 world units) from its centre, each cell's in quarters of a metre from its
    // own.
    addTile(subBlock.tile(), 2, metresBetween(regionZ_, MapLevel::Region, z, MapLevel::SubBlock),
            metresBetween(regionX_, MapLevel::Region, x, MapLevel::SubBlock), 1.0f);

    for (size_t cell = 0; cell < 16; ++cell)
    {
        const data::MapCell& here = subBlock.cell(cell);

        if (!here.tile.present())
        {
            continue;
        }

        ++counts_.cells;

        const uint16_t cellZ = static_cast<uint16_t>(z + (cell & 3));
        const uint16_t cellX = static_cast<uint16_t>(x + (cell >> 2));

        addTile(here.tile, 4, metresBetween(regionZ_, MapLevel::Region, cellZ, MapLevel::Cell),
                metresBetween(regionX_, MapLevel::Region, cellX, MapLevel::Cell), 8.0f * kMetresPerUnit);
    }
}

void GroundChunkBuilder::addNeighbour(uint16_t blockZ, uint16_t blockX, const data::MapSubBlock& subBlock)
{
    nearFacesAlone_ = true;
    addSubBlock(blockZ, blockX, subBlock);
    nearFacesAlone_ = false;
}

void GroundChunkBuilder::addTile(const data::TerrainTile& tile, int32_t level, float offsetZ, float offsetX, float unit)
{
    data::TerrainItemCursor cursor = tile.items();
    data::TerrainItem item;

    while (cursor.next(item))
    {
        if (nearFacesAlone_ && item.classId != data::MapClass::Mesh)
        {
            continue;
        }

        switch (item.classId)
        {
        case data::MapClass::Polygon:
            addPolygon(item.polygon(), level, offsetZ, offsetX, unit);
            break;
        case data::MapClass::Points:
            addPoints(item.points(), offsetZ, offsetX, unit, level);
            break;
        case data::MapClass::Mesh:
            addMesh(item.mesh(), offsetZ, offsetX);
            break;
        default:
            break;
        }
    }
}

void GroundChunkBuilder::addDot(float z, float x, GroundKind kind, int16_t style, uint8_t colour, float size,
                                float centreZ, float centreX, int32_t level, uint8_t layer)
{
    if (!room(4, 6) || flatIndices_ / 3 + 2 > triangleLayer_.size())
    {
        counts_.full = true;
        return;
    }

    const uint32_t first = static_cast<uint32_t>(vertexCount_);
    constexpr std::array<std::array<float, 2>, 4> corners{{{-1.0f, -1.0f}, {1.0f, -1.0f}, {1.0f, 1.0f}, {-1.0f, 1.0f}}};

    for (const auto& corner : corners)
    {
        GroundVertex& v = vertices_[vertexCount_++];

        v = GroundVertex{};
        v.x = x;
        v.z = z;
        v.kind = static_cast<float>(kind);
        v.style = static_cast<float>(style);
        v.shade = v.colour = v.colour2 = frameIndex(colour);
        v.pattern = kSolidPattern;
        v.centreX = centreX;
        v.centreZ = centreZ;
        v.levelOrRadius = static_cast<float>(level);
        v.cornerX = corner[0];
        v.cornerY = corner[1];
        v.size = size;
    }

    flatTriangle(first, first + 1, first + 2, layer);
    flatTriangle(first, first + 2, first + 3, layer);
}

void GroundChunkBuilder::addPolygon(const data::TerrainPolygon& polygon, int32_t level, float offsetZ, float offsetX,
                                    float unit)
{
    const data::TerrainPolygonHead& head = polygon.head();
    const int16_t style = head.style;
    const data::GroundStyleRecord* look = groundStyle(tables_, style);
    const int32_t count = head.count < 0 ? 0 : head.count;

    if (style == kStyleNeverDrawn || look == nullptr || static_cast<size_t>(count) > kMaxCorners)
    {
        ++counts_.polygonsLeftOut;
        return;
    }

    for (int32_t i = 0; i < count; ++i)
    {
        const data::MapPointRecord p = polygon.point(i);

        cutter_.points[static_cast<size_t>(i)] = OutlineCutter::Point{p.z, p.x};
    }

    if (style == kStyleWithDots)
    {
        // Its first half of corners as dots (drawn with the camera's flag 0x10), at its style's depth.
        const data::Symbol symbol = tables_.dotSymbols[kStyleOneDotSymbol].symbol();

        for (int32_t i = 0; i < count / 2; ++i)
        {
            const OutlineCutter::Point& p = cutter_.points[static_cast<size_t>(i)];

            addDot(offsetZ + static_cast<float>(p.z) * unit, offsetX + static_cast<float>(p.x) * unit,
                   GroundKind::StyleOneDot, style, kStyleOneDotColour, static_cast<float>(symbol.head().width), offsetZ,
                   offsetX, level, static_cast<uint8_t>(layers_.layer(style) + 1));
            ++counts_.styleOneDots;
        }
    }

    // Filled when its detail size halved is above the ground's detail (0); else its outline only, which the original
    // draws in the style's outline colour (none of SCE 1.5's styles has one): not drawn here.
    if (head.detailSize < 2 || count < 3)
    {
        ++counts_.polygonsLeftOut;
        return;
    }

    size_t made = 0;
    const bool clean = cutter_.triangulate(static_cast<size_t>(count), made);

    if (made == 0)
    {
        ++counts_.polygons; // no area: nothing to draw
        return;
    }

    if (!room(static_cast<size_t>(count), 3 * made) || flatIndices_ / 3 + made > triangleLayer_.size())
    {
        counts_.full = true;
        return;
    }

    ++counts_.polygons;
    counts_.polygonsForced += clean ? 0 : 1;

    const uint32_t first = static_cast<uint32_t>(vertexCount_);
    const float pattern = patternOf(look->fillMode, look->pattern);

    for (int32_t i = 0; i < count; ++i)
    {
        const OutlineCutter::Point& p = cutter_.points[static_cast<size_t>(i)];
        GroundVertex& v = vertices_[vertexCount_++];

        v = GroundVertex{};
        v.x = offsetX + static_cast<float>(p.x) * unit;
        v.z = offsetZ + static_cast<float>(p.z) * unit;
        v.kind = static_cast<float>(style == kStyleAlwaysFilled ? GroundKind::FilledPolygon : GroundKind::Polygon);
        v.style = static_cast<float>(style);
        v.shade = v.colour = frameIndex(look->colour);
        v.colour2 = frameIndex(look->colour2);
        v.pattern = pattern;
        v.centreX = offsetX;
        v.centreZ = offsetZ;
        v.levelOrRadius = static_cast<float>(level);
    }

    const uint8_t layer = layers_.layer(style);

    for (size_t t = 0; t < made; ++t)
    {
        flatTriangle(first + cutter_.triangles[t][0], first + cutter_.triangles[t][1], first + cutter_.triangles[t][2],
                     layer);
    }
}

void GroundChunkBuilder::addPoints(const data::TerrainPoints& points, float offsetZ, float offsetX, float unit,
                                   int32_t level)
{
    const data::TerrainPointsHead& head = points.head();
    const uint8_t colour = tables_.colourRamps[head.colour & 0x1F];
    const data::Symbol symbol = tables_.dotSymbols[data::kTerrainPointSymbol].symbol();

    for (int32_t i = 0; i < head.count; ++i)
    {
        const data::MapPointRecord p = points.point(i);

        addDot(offsetZ + static_cast<float>(p.z) * unit, offsetX + static_cast<float>(p.x) * unit, GroundKind::Point,
               -1, colour, static_cast<float>(symbol.head().width), offsetZ, offsetX, level, GroundLayers::kPoints);
        ++counts_.points;
    }
}

void GroundChunkBuilder::addMesh(const data::TerrainMesh& mesh, float offsetZ, float offsetX)
{
    const data::TerrainMeshRecord& head = mesh.head();
    const size_t vertexCount = head.vertexCount < 0 ? 0 : static_cast<size_t>(head.vertexCount);

    if (vertexCount > kMaxMeshVertices)
    {
        counts_.full = true;
        return;
    }

    ++counts_.meshes;

    const MeshShading shading = meshShading(mesh, tables_);
    const data::MeshStyleRecord* low = meshStyle(tables_, kMeshStyleLow);
    const float centreX = offsetX + static_cast<float>(head.centre[1]);
    const float centreY = static_cast<float>(head.centre[2]);
    const float centreZ = offsetZ + static_cast<float>(head.centre[0]);

    // The normals at the vertices: each face's (its outline's, Newell's sum: twice its area long, turned to the side
    // of the face's own normal) added at its corners, then made unit; the near faces' and the far faces' apart.
    for (int set = 0; set < (nearFacesAlone_ ? 1 : 2); ++set)
    {
        const int32_t from = set == 0 ? head.faceEndFar : 0;
        const int32_t to = set == 0 ? head.faceEnd : head.faceEndFar;

        if (!nearFacesAlone_)
        {
            beginFaces(set == 0);
        }

        for (size_t i = 0; i < 3 * vertexCount; ++i)
        {
            normals_[i] = 0.0f;
        }

        for (int32_t f = from; f < to; ++f)
        {
            const data::MeshFace face = mesh.face(f);
            float nx = 0.0f;
            float ny = 0.0f;
            float nz = 0.0f;

            for (int32_t k = 0; k < face.count; ++k)
            {
                const data::MapVertexRecord a = mesh.vertex(face.corner(k));
                const data::MapVertexRecord b = mesh.vertex(face.corner((k + 1) % face.count));

                nx += static_cast<float>(a.y - b.y) * static_cast<float>(a.z + b.z);
                ny += static_cast<float>(a.z - b.z) * static_cast<float>(a.x + b.x);
                nz += static_cast<float>(a.x - b.x) * static_cast<float>(a.y + b.y);
            }

            const float given = nx * static_cast<float>(face.normal[1]) + ny * static_cast<float>(face.normal[2]) +
                                nz * static_cast<float>(face.normal[0]);

            if (given < 0.0f)
            {
                nx = -nx;
                ny = -ny;
                nz = -nz;
            }

            for (int32_t k = 0; k < face.count; ++k)
            {
                const size_t v = static_cast<size_t>(face.corner(k));

                normals_[3 * v] += nx;
                normals_[3 * v + 1] += ny;
                normals_[3 * v + 2] += nz;
            }
        }

        for (int32_t f = from; f < to; ++f)
        {
            const data::MeshFace face = mesh.face(f);
            const size_t corners = face.count < 0 ? 0 : static_cast<size_t>(face.count);

            if (!room(corners, 3 * (corners - 2)))
            {
                counts_.full = true;
                return;
            }

            ++counts_.meshFaces;

            const bool near = set == 0;
            const data::MeshStyleRecord* style = near ? meshStyle(tables_, meshNearStyle(f)) : low;
            const GroundKind kind = near                  ? GroundKind::MeshNear
                                    : f < head.faceEndLow ? GroundKind::MeshLow
                                                          : GroundKind::MeshFar;
            const uint32_t first = static_cast<uint32_t>(vertexCount_);

            for (size_t k = 0; k < corners; ++k)
            {
                const size_t index = static_cast<size_t>(face.corner(static_cast<int32_t>(k)));
                const data::MapVertexRecord p = mesh.vertex(static_cast<int32_t>(index));
                GroundVertex& v = vertices_[vertexCount_++];

                v = GroundVertex{};
                v.x = offsetX + static_cast<float>(p.x);
                v.y = static_cast<float>(p.y);
                v.z = offsetZ + static_cast<float>(p.z);
                v.kind = static_cast<float>(kind);

                const float nx = normals_[3 * index];
                const float ny = normals_[3 * index + 1];
                const float nz = normals_[3 * index + 2];
                const float length = squareRootOf(nx * nx + ny * ny + nz * nz);

                if (length > 0.0f)
                {
                    v.nx = nx / length;
                    v.ny = ny / length;
                    v.nz = nz / length;
                }

                const int32_t faceColour = style != nullptr ? style->colour : 0;

                v.shade = frameIndex(near ? shading.colour(faceColour, p.y) : faceColour);
                v.colour = frameIndex(faceColour);
                v.colour2 = frameIndex(style != nullptr ? style->colour2 : 0);
                v.pattern = patternOf(1, style != nullptr ? style->pattern : 0);
                v.centreX = centreX;
                v.centreY = centreY;
                v.centreZ = centreZ;
                v.levelOrRadius = static_cast<float>(head.radius);
                highest_ = v.y > highest_ ? v.y : highest_;
            }

            const size_t triangles = cutter_.cutFace(mesh, face);

            counts_.meshFacesTurning += cutter_.turning ? 1 : 0;
            counts_.meshFacesForced += cutter_.forced ? 1 : 0;

            const GroundVertex& corner = vertices_[first];
            ContestedFace sorted;

            sorted.near = near;
            sorted.x = static_cast<int32_t>(near ? corner.x : centreX);
            sorted.y = static_cast<int32_t>(near ? corner.y : centreY);
            sorted.z = static_cast<int32_t>(near ? corner.z : centreZ);
            sorted.more = near ? 0 : f + 1;

            if (!nearFacesAlone_)
            {
                addFace(first, corners, triangles, sorted);
            }

            for (size_t t = 0; t < triangles; ++t)
            {
                meshTriangle(first + cutter_.triangles[t][0], first + cutter_.triangles[t][1],
                             first + cutter_.triangles[t][2]);
            }
        }

        if (set == 0 && !nearFacesAlone_)
        {
            addSkirts(mesh, shading, offsetZ, offsetX, centreX, centreY, centreZ);
        }
    }
}

void GroundChunkBuilder::beginFaces(bool near)
{
    if (setCount_ == sets_.size())
    {
        counts_.full = true;
        return;
    }

    FaceSet& set = sets_[setCount_++];

    set = FaceSet{};
    set.near = near;
    set.first = set.end = static_cast<uint32_t>(faceCount_);
}

void GroundChunkBuilder::addFace(uint32_t firstVertex, size_t corners, size_t triangles, const ContestedFace& sorted)
{
    if (faceCount_ == faces_.size() || setCount_ == 0)
    {
        counts_.full = true;
        return;
    }

    Face& face = faces_[faceCount_++];

    face = Face{};
    face.sorted = sorted;
    face.firstTriangle = static_cast<uint32_t>(meshIndices_ / 3);
    face.triangleCount = static_cast<uint32_t>(triangles);

    FaceSet& set = sets_[setCount_ - 1];

    for (size_t k = 0; k < corners; ++k)
    {
        const GroundVertex& v = vertices_[firstVertex + k];
        const std::array<float, 2> at{v.x, v.z};

        for (size_t axis = 0; axis < 2; ++axis)
        {
            face.low[axis] = k == 0 || at[axis] < face.low[axis] ? at[axis] : face.low[axis];
            face.high[axis] = k == 0 || at[axis] > face.high[axis] ? at[axis] : face.high[axis];
        }
    }

    for (size_t axis = 0; axis < 2; ++axis)
    {
        const bool first = set.first == set.end;

        set.low[axis] = first || face.low[axis] < set.low[axis] ? face.low[axis] : set.low[axis];
        set.high[axis] = first || face.high[axis] > set.high[axis] ? face.high[axis] : set.high[axis];
    }

    set.end = static_cast<uint32_t>(faceCount_);
}

std::array<const GroundVertex*, 3> GroundChunkBuilder::meshCorners(uint32_t triangle) const
{
    const size_t at = indices_.size() - 3 * (static_cast<size_t>(triangle) + 1);

    return {&vertices_[indices_[at]], &vertices_[indices_[at + 1]], &vertices_[indices_[at + 2]]};
}

bool GroundChunkBuilder::rivalFaces(const Face& a, const Face& b) const
{
    for (uint32_t i = 0; i < a.triangleCount; ++i)
    {
        for (uint32_t k = 0; k < b.triangleCount; ++k)
        {
            if (rivalTriangles(meshCorners(a.firstTriangle + i), meshCorners(b.firstTriangle + k)))
            {
                return true;
            }
        }
    }

    return false;
}

void GroundChunkBuilder::findRivals()
{
    // Every two faces of the sub-block's near sets, and of its far ones (never both drawn: the same mesh's; of two
    // meshes at the sets' distance the depth decides), whose bounds overlap.
    const auto apart = [](const auto& a, const auto& b)
    { return a.low[0] >= b.high[0] || b.low[0] >= a.high[0] || a.low[1] >= b.high[1] || b.low[1] >= a.high[1]; };
    const size_t firstRivals = rivalCount_;
    const size_t faceCount = faceCount_;
    const size_t setCount = setCount_;

    faceCount_ = 0; // looked at once
    setCount_ = 0;

    for (size_t s = 0; s < setCount; ++s)
    {
        for (size_t r = s; r < setCount; ++r)
        {
            if (sets_[s].near != sets_[r].near || apart(sets_[s], sets_[r]))
            {
                continue;
            }

            // The second set's faces that reach the first's bounds: of two meshes a strip along their border.
            size_t reaching = 0;

            for (uint32_t k = sets_[r].first; k < sets_[r].end; ++k)
            {
                if (r == s || !apart(faces_[k], sets_[s]))
                {
                    reaching_[reaching++] = static_cast<uint16_t>(k);
                }
            }

            for (uint32_t i = sets_[s].first; i < sets_[s].end; ++i)
            {
                if (apart(faces_[i], sets_[r]))
                {
                    continue;
                }

                for (size_t n = r == s ? i + 1 - sets_[s].first : 0; n < reaching; ++n)
                {
                    const uint16_t k = reaching_[n];

                    if (apart(faces_[i], faces_[k]) || !rivalFaces(faces_[i], faces_[k]))
                    {
                        continue;
                    }

                    if (rivalCount_ == rivals_.size())
                    {
                        counts_.full = true;
                        rivalCount_ = firstRivals; // this sub-block's left out

                        return;
                    }

                    // Their numbers in the sub-block for now.
                    rivals_[rivalCount_++] = FaceRivals{static_cast<uint16_t>(i), k};
                    faces_[i].contested = faces_[k].contested = true;
                }
            }
        }
    }

    // The contested faces numbered in the file's order.
    for (size_t i = 0; i < faceCount; ++i)
    {
        Face& face = faces_[i];

        if (!face.contested)
        {
            continue;
        }

        if (contestedCount_ == contested_.size())
        {
            counts_.full = true;
            rivalCount_ = firstRivals;

            return;
        }

        face.number = static_cast<uint16_t>(contestedCount_);

        ContestedFace& kept = contested_[contestedCount_++];

        kept = face.sorted;
        kept.firstIndex = 3 * face.firstTriangle; // among the meshes' as made, until finish
        kept.indexCount = 3 * face.triangleCount;

        for (uint32_t t = 0; t < face.triangleCount; ++t)
        {
            triangleContested_[face.firstTriangle + t] = true;
        }
    }

    for (size_t p = firstRivals; p < rivalCount_; ++p)
    {
        rivals_[p] = FaceRivals{faces_[rivals_[p].a].number, faces_[rivals_[p].b].number};
    }
}

size_t OutlineCutter::cutFace(const data::TerrainMesh& mesh, const data::MeshFace& face)
{
    // A fan from its first corner where every triangle of it lies on the same side seen from above (a convex face, and
    // most others), else (an outline that turns back: 193 near and 681 far faces of SCE 1.5's maps) its ears, as the
    // tiles' polygons: a fan would reach outside the outline there.
    turning = forced = false;

    const size_t corners = face.count < 0 ? 0 : static_cast<size_t>(face.count);

    if (corners < 3 || corners > kMaxCorners)
    {
        return 0;
    }

    for (size_t k = 0; k < corners; ++k)
    {
        const data::MapVertexRecord p = mesh.vertex(face.corner(static_cast<int32_t>(k)));

        points[k] = Point{p.z, p.x};
    }

    bool left = false;
    bool right = false;

    for (size_t k = 1; k + 1 < corners; ++k)
    {
        const int64_t side =
            cross(points[0].z, points[0].x, points[k].z, points[k].x, points[k + 1].z, points[k + 1].x);

        left = left || side > 0;
        right = right || side < 0;
    }

    size_t made = 0;

    if (left && right)
    {
        turning = true;
        forced = !triangulate(corners, made);

        if (made > 0)
        {
            return made;
        }
    }

    for (size_t k = 1; k + 1 < corners; ++k)
    {
        triangles[made++] = {0, static_cast<uint16_t>(k), static_cast<uint16_t>(k + 1)};
    }

    return made;
}

void GroundChunkBuilder::addSkirts(const data::TerrainMesh& mesh, const MeshShading& shading, float offsetZ,
                                   float offsetX, float centreX, float centreY, float centreZ)
{
    // The near faces' outer edges (each used by one face only) whose corners are not both at or below sea level, each a
    // quad straight down to sea level: the ground around a mesh lies at 0 m (map.md "The ground's heights"), so a mesh
    // whose edge stands above it would show the backdrop between its edge and the ground. Its corners keep their
    // corner's normal; the colour at the top the corner's shade, at the bottom the face's colour by height at 0.
    const data::TerrainMeshRecord& head = mesh.head();
    size_t edgeCount = 0;

    for (int32_t f = head.faceEndFar; f < head.faceEnd; ++f)
    {
        const data::MeshFace face = mesh.face(f);

        for (int32_t k = 0; k < face.count; ++k)
        {
            const int32_t p = face.corner(k);
            const int32_t q = face.corner((k + 1) % face.count);
            const uint16_t a = static_cast<uint16_t>(p < q ? p : q);
            const uint16_t b = static_cast<uint16_t>(p < q ? q : p);
            size_t e = 0;

            while (e < edgeCount && !(edges_[e].a == a && edges_[e].b == b))
            {
                ++e;
            }

            if (e == edgeCount)
            {
                if (edgeCount == edges_.size())
                {
                    counts_.full = true;
                    return;
                }

                edges_[edgeCount++] = MeshEdge{a, b, f, 0};
            }

            ++edges_[e].uses;
        }
    }

    for (size_t e = 0; e < edgeCount; ++e)
    {
        const MeshEdge& edge = edges_[e];
        const data::MapVertexRecord pa = mesh.vertex(edge.a);
        const data::MapVertexRecord pb = mesh.vertex(edge.b);

        if (edge.uses != 1 || (pa.y <= 0 && pb.y <= 0))
        {
            continue;
        }

        if (!room(4, 6))
        {
            counts_.full = true;
            return;
        }

        ++counts_.meshSkirts;

        const data::MeshStyleRecord* style = meshStyle(tables_, meshNearStyle(edge.face));
        const int32_t faceColour = style != nullptr ? style->colour : 0;
        const uint32_t first = static_cast<uint32_t>(vertexCount_);
        const std::array<uint16_t, 4> corners{edge.a, edge.b, edge.b, edge.a};

        for (size_t c = 0; c < 4; ++c)
        {
            const size_t index = corners[c];
            const bool bottom = c >= 2;
            const data::MapVertexRecord p = mesh.vertex(static_cast<int32_t>(index));
            const int32_t y = bottom ? (p.y < 0 ? p.y : 0) : p.y;
            GroundVertex& v = vertices_[vertexCount_++];

            v = GroundVertex{};
            v.x = offsetX + static_cast<float>(p.x);
            v.y = static_cast<float>(y);
            v.z = offsetZ + static_cast<float>(p.z);
            v.kind = static_cast<float>(GroundKind::MeshSkirt);

            const float nx = normals_[3 * index];
            const float ny = normals_[3 * index + 1];
            const float nz = normals_[3 * index + 2];
            const float length = squareRootOf(nx * nx + ny * ny + nz * nz);

            if (length > 0.0f)
            {
                v.nx = nx / length;
                v.ny = ny / length;
                v.nz = nz / length;
            }

            v.shade = frameIndex(shading.colour(faceColour, y));
            v.colour = frameIndex(faceColour);
            v.colour2 = frameIndex(style != nullptr ? style->colour2 : 0);
            v.pattern = patternOf(1, style != nullptr ? style->pattern : 0);
            v.centreX = centreX;
            v.centreY = centreY;
            v.centreZ = centreZ;
            v.levelOrRadius = static_cast<float>(head.radius);
        }

        meshTriangle(first, first + 1, first + 2);
        meshTriangle(first, first + 2, first + 3);
    }
}

bool OutlineCutter::triangulate(size_t count, size_t& made)
{
    made = 0;

    // The ring of corners without repeats (a corner the same as the one before, the last the same as the first).
    size_t n = 0;

    for (size_t i = 0; i < count; ++i)
    {
        const Point& p = points[i];

        if (n > 0 && points[ring[n - 1]].z == p.z && points[ring[n - 1]].x == p.x)
        {
            continue;
        }

        ring[n++] = static_cast<uint16_t>(i);
    }

    while (n > 1 && points[ring[n - 1]].z == points[ring[0]].z && points[ring[n - 1]].x == points[ring[0]].x)
    {
        --n;
    }

    if (n < 3)
    {
        return true;
    }

    int64_t area = 0;

    for (size_t i = 0; i < n; ++i)
    {
        const Point& a = points[ring[i]];
        const Point& b = points[ring[(i + 1) % n]];

        area += int64_t{a.z} * b.x - int64_t{b.z} * a.x;
    }

    if (area == 0)
    {
        return true;
    }

    const int64_t sign = area > 0 ? 1 : -1;

    const auto turn = [&](size_t i)
    {
        const Point& a = points[ring[(i + n - 1) % n]];
        const Point& b = points[ring[i]];
        const Point& c = points[ring[(i + 1) % n]];

        return cross(a.z, a.x, b.z, b.x, c.z, c.x) * sign;
    };

    const auto remove = [&](size_t i)
    {
        for (size_t k = i; k + 1 < n; ++k)
        {
            ring[k] = ring[k + 1];
        }

        --n;
    };

    const auto emit = [&](size_t i)
    {
        if (made < triangles.size())
        {
            triangles[made++] = {ring[(i + n - 1) % n], ring[i], ring[(i + 1) % n]};
        }
    };

    bool clean = true;
    size_t at = 0;

    while (n > 3)
    {
        bool found = false;

        for (size_t step = 0; step < n && !found; ++step)
        {
            const size_t i = (at + step) % n;
            const int64_t t = turn(i);

            if (t == 0)
            {
                // A straight corner: no triangle.
                remove(i);
                at = i % n;
                found = true;

                break;
            }

            if (t < 0)
            {
                continue;
            }

            // An ear: no corner that is not convex lies in its triangle or on it (corners at its own places apart).
            const Point& a = points[ring[(i + n - 1) % n]];
            const Point& b = points[ring[i]];
            const Point& c = points[ring[(i + 1) % n]];
            bool ear = true;

            for (size_t k = 0; k < n && ear; ++k)
            {
                const Point& p = points[ring[k]];

                if ((p.z == a.z && p.x == a.x) || (p.z == b.z && p.x == b.x) || (p.z == c.z && p.x == c.x) ||
                    turn(k) > 0)
                {
                    continue;
                }

                if (cross(a.z, a.x, b.z, b.x, p.z, p.x) * sign >= 0 &&
                    cross(b.z, b.x, c.z, c.x, p.z, p.x) * sign >= 0 && cross(c.z, c.x, a.z, a.x, p.z, p.x) * sign >= 0)
                {
                    ear = false;
                }
            }

            if (ear)
            {
                emit(i);
                remove(i);
                at = i % n;
                found = true;
            }
        }

        if (!found)
        {
            // Not a simple polygon (its edges cross or touch): the first convex corner's triangle by force.
            clean = false;

            size_t i = 0;

            while (i < n && turn(i) <= 0)
            {
                ++i;
            }

            i = i == n ? 0 : i;
            emit(i);
            remove(i);
            at = i % n;
        }
    }

    if (turn(1) != 0)
    {
        emit(1);
    }

    return clean;
}

void GroundChunkBuilder::finish(std::span<uint32_t> scratch)
{
    findRivals();

    const size_t triangles = flatIndices_ / 3;
    const size_t total = flatIndices_ + meshIndices_;

    if (scratch.size() < total)
    {
        counts_.full = true;
        flatIndices_ = 0;
        meshIndices_ = 0;
        contestedCount_ = 0;
        rivalCount_ = 0;

        return;
    }

    // The sea level's triangles by layer, in their order within a layer.
    std::array<size_t, GroundLayers::kCount + 1> start{};

    for (size_t t = 0; t < triangles; ++t)
    {
        ++start[triangleLayer_[t] + 1u];
    }

    for (size_t k = 1; k < start.size(); ++k)
    {
        start[k] += start[k - 1];
    }

    for (size_t t = 0; t < triangles; ++t)
    {
        const size_t to = 3 * start[triangleLayer_[t]]++;

        scratch[to] = indices_[3 * t];
        scratch[to + 1] = indices_[3 * t + 1];
        scratch[to + 2] = indices_[3 * t + 2];
    }

    // The meshes' triangles in their order after them, the contested faces' last, each face's together.
    size_t to = flatIndices_;

    const auto copy = [&](size_t triangle)
    {
        const size_t from = indices_.size() - 3 * (triangle + 1);

        scratch[to] = indices_[from];
        scratch[to + 1] = indices_[from + 1];
        scratch[to + 2] = indices_[from + 2];
        to += 3;
    };

    const size_t meshTriangles = meshIndices_ / 3;

    for (size_t t = 0; t < meshTriangles; ++t)
    {
        if (!triangleContested_[t])
        {
            copy(t);
        }
    }

    const size_t contestedStart = to;

    for (size_t c = 0; c < contestedCount_; ++c)
    {
        ContestedFace& face = contested_[c];
        const size_t firstTriangle = face.firstIndex / 3; // among the meshes', as made

        face.firstIndex = static_cast<uint32_t>(to - contestedStart);

        for (size_t t = 0; t < face.indexCount / 3; ++t)
        {
            copy(firstTriangle + t);
        }
    }

    contestedIndices_ = to - contestedStart;

    for (size_t i = 0; i < total; ++i)
    {
        indices_[i] = scratch[i];
    }
}

int64_t GroundSquares::centreUnitsZ(int32_t i) const
{
    return int64_t{data::mapBlockCentre(centreZ, data::MapLevel::Region)} + int64_t{kRegionUnits} * i;
}

int64_t GroundSquares::centreUnitsX(int32_t k) const
{
    return int64_t{data::mapBlockCentre(centreX, data::MapLevel::Region)} + int64_t{kRegionUnits} * k;
}

float GroundSquares::nearestMetres(int32_t i, int32_t k) const
{
    const auto nearest = [](int64_t centre, int64_t at)
    {
        int64_t d = centre - at;

        d = d < 0 ? -d : d;
        d -= kRegionUnits / 2;

        return d < 0 ? 0.0f : static_cast<float>(d) * kMetresPerUnit;
    };

    const float dz = nearest(centreUnitsZ(i), eyeZ);
    const float dx = nearest(centreUnitsX(k), eyeX);

    return squareRootOf(dz * dz + dx * dx);
}

GroundSquares groundSquares(const core::fixed::Vector3i& eye, int32_t rings)
{
    GroundSquares squares;

    squares.rings = rings < 0 ? 0 : (rings > GroundSquares::kMaxRings ? GroundSquares::kMaxRings : rings);
    squares.centreZ = data::mapBlockCorner(data::mapBlockOf(eye.z), data::MapLevel::Region);
    squares.centreX = data::mapBlockCorner(data::mapBlockOf(eye.x), data::MapLevel::Region);
    squares.eyeZ = eye.z;
    squares.eyeX = eye.x;

    return squares;
}

size_t seaBeyondMap(const GroundSquares& squares, float reach, std::span<const RegionState> states,
                    const data::PictureTables& tables, std::span<GroundVertex> out)
{
    const data::GroundStyleRecord* look = groundStyle(tables, kStyleSea);

    if (look == nullptr || states.size() < squares.count())
    {
        return 0;
    }

    const float colour = frameIndex(look->colour);
    const float colour2 = frameIndex(look->colour2);
    const float pattern = patternOf(look->fillMode, look->pattern);
    constexpr float kHalf = static_cast<float>(kRegionUnits / 2) * kMetresPerUnit;
    constexpr std::array<std::array<float, 2>, 4> corners{{{-1.0f, -1.0f}, {1.0f, -1.0f}, {1.0f, 1.0f}, {-1.0f, 1.0f}}};
    size_t made = 0;

    for (int32_t i = -squares.rings; i <= squares.rings; ++i)
    {
        for (int32_t k = -squares.rings; k <= squares.rings; ++k)
        {
            if (states[squares.index(i, k)] != RegionState::Absent || squares.nearestMetres(i, k) > reach)
            {
                continue;
            }

            if (made + 4 > out.size())
            {
                return made;
            }

            const float cz = static_cast<float>(squares.centreUnitsZ(i) - squares.eyeZ) * kMetresPerUnit;
            const float cx = static_cast<float>(squares.centreUnitsX(k) - squares.eyeX) * kMetresPerUnit;

            for (const auto& corner : corners)
            {
                GroundVertex& v = out[made++];

                v = GroundVertex{};
                v.x = cx + corner[0] * kHalf;
                v.z = cz + corner[1] * kHalf;
                v.kind = static_cast<float>(GroundKind::Polygon);
                v.style = static_cast<float>(kStyleSea);
                v.shade = v.colour = colour;
                v.colour2 = colour2;
                v.pattern = pattern;
                v.centreX = cx;
                v.centreZ = cz;
                v.levelOrRadius = 0.0f;
            }
        }
    }

    return made;
}

bool drawnMeshHeight(std::span<const GroundVertex> vertices, std::span<const uint32_t> meshIndices, float x, float z,
                     float& height)
{
    bool found = false;

    for (size_t t = 0; t + 2 < meshIndices.size(); t += 3)
    {
        const GroundVertex& a = vertices[meshIndices[t]];

        if (a.kind != static_cast<float>(GroundKind::MeshNear))
        {
            continue;
        }

        const GroundVertex& b = vertices[meshIndices[t + 1]];
        const GroundVertex& c = vertices[meshIndices[t + 2]];
        const double d = static_cast<double>(b.x - a.x) * (c.z - a.z) - static_cast<double>(c.x - a.x) * (b.z - a.z);

        if (d == 0.0)
        {
            continue;
        }

        const double u = (static_cast<double>(x - a.x) * (c.z - a.z) - static_cast<double>(c.x - a.x) * (z - a.z)) / d;
        const double v = (static_cast<double>(b.x - a.x) * (z - a.z) - static_cast<double>(x - a.x) * (b.z - a.z)) / d;
        constexpr double kEdge = -1.0e-6;

        if (u < kEdge || v < kEdge || u + v > 1.0 - kEdge)
        {
            continue;
        }

        const float y = static_cast<float>(a.y + u * (b.y - a.y) + v * (c.y - a.y));

        if (!found || y > height)
        {
            height = y;
        }

        found = true;
    }

    return found;
}

} // namespace reborn::scene
