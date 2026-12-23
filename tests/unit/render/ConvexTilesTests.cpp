// render/classic's ConvexCut and ConvexTiles (src/render/classic/ConvexTiles.h, .claude/docs/render-classic.md
// "Classic smooth: the map's polygons cut convex"; the cut against the original's routine:
// tests/unit/fsimcode/ConvexOriginalTests.cpp): what stays whole, an L cut in two either way round, the pieces convex
// and made of the polygon's corners; a tile made of the pieces (the other items as they are, the style, word and
// detail kept), kept for the next drawing, a tile without a cut given back as it is, the polygon of 202 corners cut
// without its corners 101 to 111 and its pieces given the polygon's own corners by their numbers; every platform.
#include "render/classic/ConvexTiles.h"

#include "unit/Test.h"

#include <array>
#include <cstdint>
#include <memory>
#include <span>

using namespace reborn::render::classic;
using reborn::data::MapClass;
using reborn::data::MapPointRecord;
using reborn::data::TerrainItem;
using reborn::data::TerrainItemCursor;
using reborn::data::TerrainTile;

namespace
{

// Items written as a tile's body holds them after its head.
struct Items
{
    std::array<uint8_t, 4096> bytes{};
    size_t size = 0;
    int16_t count = 0;

    void u16(int32_t value)
    {
        bytes[size++] = static_cast<uint8_t>(value);
        bytes[size++] = static_cast<uint8_t>(static_cast<uint32_t>(value) >> 8);
    }
    void polygon(int16_t style, int16_t word, int16_t detail, std::span<const std::array<int16_t, 2>> points)
    {
        u16(static_cast<int32_t>(10 + 4 * points.size()));
        u16(0x2005);
        u16(style);
        u16(word);
        u16(detail);
        u16(static_cast<int32_t>(points.size()));
        for (const std::array<int16_t, 2>& p : points)
        {
            u16(p[0]);
            u16(p[1]);
        }
        ++count;
    }
    void points(uint8_t colour, int16_t z, int16_t x)
    {
        u16(9);
        u16(0x200E);
        bytes[size++] = colour;
        u16(1);
        u16(z);
        u16(x);
        ++count;
    }
    TerrainTile tile() const
    {
        return TerrainTile::ofItems(count, std::span<const uint8_t>(bytes.data(), size));
    }
};

// Each piece's turns all one way, as the cut sees them.
bool convex(std::span<const CutPoint> points, std::span<const uint16_t> piece, double sign)
{
    const size_t n = piece.size();
    for (size_t i = 0; i < n; ++i)
    {
        const CutPoint& a = points[piece[(i + n - 1) % n]];
        const CutPoint& c = points[piece[i]];
        const CutPoint& b = points[piece[(i + 1) % n]];
        const double turn = (b.z - c.z) * (a.x - c.x) - (a.z - c.z) * (b.x - c.x);
        if (turn * sign < -kCutTolerance)
        {
            return false;
        }
    }
    return true;
}

constexpr std::array<std::array<int16_t, 2>, 6> kL{{{0, 0}, {20, 0}, {20, 10}, {10, 10}, {10, 20}, {0, 20}}};

std::array<CutPoint, 6> lPoints(bool reversed)
{
    std::array<CutPoint, 6> points{};
    for (size_t i = 0; i < kL.size(); ++i)
    {
        const std::array<int16_t, 2>& p = kL[reversed ? kL.size() - 1 - i : i];
        points[i] = CutPoint{static_cast<double>(p[0]), static_cast<double>(p[1])};
    }
    return points;
}

} // namespace

TEST_CASE("convex cut: a triangle, a square, a flat polygon and a convex one stay whole")
{
    auto cut = std::make_unique<ConvexCut>();
    const std::array<CutPoint, 3> triangle{{{0, 0}, {10, 0}, {0, 10}}};
    CHECK(cut->cut(triangle) == 0);
    const std::array<CutPoint, 4> square{{{0, 0}, {10, 0}, {10, 10}, {0, 10}}};
    CHECK(cut->cut(square) == 0);
    const std::array<CutPoint, 5> flat{{{0, 0}, {10, 0}, {20, 0}, {30, 0}, {40, 0}}};
    CHECK(cut->cut(flat) == 0);
    const std::array<CutPoint, 6> hexagon{{{0, 0}, {10, -5}, {20, 0}, {20, 10}, {10, 15}, {0, 10}}};
    CHECK(cut->cut(hexagon) == 0);
}

TEST_CASE("convex cut: an L in two convex pieces of its corners, either way round")
{
    auto cut = std::make_unique<ConvexCut>();
    for (const bool reversed : {false, true})
    {
        const std::array<CutPoint, 6> points = lPoints(reversed);
        REQUIRE(cut->cut(points) == 2);
        size_t corners = 0;
        // The area's sign: the turns of the pieces' corners go the polygon's way.
        double area = 0.0;
        for (size_t i = 0; i < points.size(); ++i)
        {
            const CutPoint& before = points[(i + points.size() - 1) % points.size()];
            area += points[i].x * before.z - before.x * points[i].z;
        }
        for (int32_t p = 0; p < 2; ++p)
        {
            const std::span<const uint16_t> piece = cut->piece(p);
            CHECK(piece.size() >= 3);
            CHECK(convex(points, piece, area > 0 ? 1.0 : -1.0));
            for (const uint16_t c : piece)
            {
                CHECK(c < points.size());
            }
            corners += piece.size();
        }
        CHECK(corners == points.size() + 2); // a diagonal's two ends in both
    }
}

TEST_CASE("convex tiles: a tile made of the pieces, kept; a tile without a cut as it is")
{
    auto tiles = std::make_unique<ConvexTiles>();
    auto bytes = std::make_unique<std::array<uint8_t, 8192>>();
    auto table = std::make_unique<std::array<ConvexTiles::Entry, 16>>();
    tiles->setStorage(*bytes, *table);

    Items items;
    items.points(7, 1, 2);
    items.polygon(5, 0x1234, 9, kL);
    constexpr std::array<std::array<int16_t, 2>, 4> square{{{0, 0}, {10, 0}, {10, 10}, {0, 10}}};
    items.polygon(6, 0, 3, square);
    const TerrainTile tile = items.tile();
    const TerrainTile made = tiles->tile(tile);
    REQUIRE(made.count() == 4);
    CHECK(made.itemBytes().data() != tile.itemBytes().data());
    CHECK(tiles->polygonsCut() == 1);

    auto cut = std::make_unique<ConvexCut>();
    REQUIRE(cut->cut(lPoints(false)) == 2);
    TerrainItemCursor cursor = made.items();
    TerrainItem item;
    REQUIRE(cursor.next(item));
    CHECK(item.classId == MapClass::Points);
    for (int32_t p = 0; p < 2; ++p)
    {
        REQUIRE(cursor.next(item));
        REQUIRE(item.classId == MapClass::Polygon);
        const auto polygon = item.polygon();
        CHECK(polygon.head().style == 5);
        CHECK(polygon.head().word == 0x1234);
        CHECK(polygon.head().detailSize == 9);
        const std::span<const uint16_t> piece = cut->piece(p);
        REQUIRE(polygon.head().count == static_cast<int16_t>(piece.size()));
        for (size_t j = 0; j < piece.size(); ++j)
        {
            const MapPointRecord point = polygon.point(static_cast<int32_t>(j));
            CHECK(point.z == kL[piece[j]][0]);
            CHECK(point.x == kL[piece[j]][1]);
        }
    }
    REQUIRE(cursor.next(item));
    CHECK(item.polygon().head().style == 6);
    CHECK(item.polygon().head().count == 4);
    CHECK_FALSE(cursor.next(item));

    // Kept: the same bytes at the next drawing, the polygon not cut again.
    CHECK(tiles->tile(tile).itemBytes().data() == made.itemBytes().data());
    CHECK(tiles->polygonsCut() == 1);

    // Nothing to cut: the tile itself.
    Items whole;
    whole.polygon(6, 0, 3, square);
    const TerrainTile plain = whole.tile();
    CHECK(tiles->tile(plain).itemBytes().data() == plain.itemBytes().data());

    // Without storage: every tile as it is.
    auto none = std::make_unique<ConvexTiles>();
    CHECK(none->tile(tile).itemBytes().data() == tile.itemBytes().data());
}

TEST_CASE("convex tiles: the polygon of 202 corners cut without its corners 101 to 111, its own corners in the pieces")
{
    // A rectangle's outline of 202 corners, a dent at corner 20; corners 101 to 111 lie on its right side.
    std::array<std::array<int16_t, 2>, 202> outline{};
    size_t n = 0;
    for (int16_t i = 0; i <= 100; ++i)
    {
        outline[n++] = {static_cast<int16_t>(2 * i), 0};
    }
    for (int16_t i = 1; i <= 50; ++i)
    {
        outline[n++] = {200, static_cast<int16_t>(2 * i)};
    }
    for (int16_t i = 0; i < 50; ++i)
    {
        outline[n++] = {static_cast<int16_t>(196 - 4 * i), 100};
    }
    outline[n++] = {0, 50};
    REQUIRE(n == 202);
    outline[20][1] = 10;

    auto tiles = std::make_unique<ConvexTiles>();
    auto bytes = std::make_unique<std::array<uint8_t, 8192>>();
    auto table = std::make_unique<std::array<ConvexTiles::Entry, 16>>();
    tiles->setStorage(*bytes, *table);
    auto items = std::make_unique<Items>();
    items->polygon(1, 0, 20, outline);
    const TerrainTile made = tiles->tile(items->tile());

    auto points = std::make_unique<std::array<CutPoint, 191>>();
    size_t k = 0;
    for (size_t i = 0; i < outline.size(); ++i)
    {
        if (i < 101 || i > 111)
        {
            (*points)[k++] = CutPoint{static_cast<double>(outline[i][0]), static_cast<double>(outline[i][1])};
        }
    }
    auto cut = std::make_unique<ConvexCut>();
    const int32_t pieces = cut->cut(*points);
    REQUIRE(pieces >= 2);
    REQUIRE(made.count() == pieces);
    TerrainItemCursor cursor = made.items();
    TerrainItem item;
    bool pastSlip = false;
    for (int32_t p = 0; p < pieces; ++p)
    {
        REQUIRE(cursor.next(item));
        const auto polygon = item.polygon();
        const std::span<const uint16_t> piece = cut->piece(p);
        REQUIRE(polygon.head().count == static_cast<int16_t>(piece.size()));
        for (size_t j = 0; j < piece.size(); ++j)
        {
            const MapPointRecord point = polygon.point(static_cast<int32_t>(j));
            CHECK(point.z == outline[piece[j]][0]);
            CHECK(point.x == outline[piece[j]][1]);
            pastSlip = pastSlip || piece[j] >= 101;
        }
    }
    CHECK(pastSlip);
}
