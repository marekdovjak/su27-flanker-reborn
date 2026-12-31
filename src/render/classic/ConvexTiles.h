// render/classic: the map's polygons cut into convex pieces, as the original reads a tile while its OpenGL driver is
// chosen (.claude/docs/render-classic.md "Classic smooth: the map's polygons cut convex"): the cut of one polygon
// (ConvexCut) and the tiles made of the pieces, kept for the flight (ConvexTiles). Classic smooth draws them; classic
// flat draws the tiles as the files hold them. Portable: no allocation, the storage the host's.
#pragma once

#include "data/Map.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace reborn::render::classic
{

// A corner of a polygon to cut: its z and x in the tile's units, as doubles.
struct CutPoint
{
    double z = 0.0;
    double x = 0.0;
};

// The cut's tolerance: the original's 1 times its 1e-6 of single precision, as a double (the program's data).
inline constexpr double kCutTolerance = 1.0 * static_cast<double>(1e-6f);

// One polygon cut into convex pieces by diagonals between its corners, each piece cut again until none has a reflex
// corner, in the original's order and arithmetic (doubles, the tolerance on every test).
class ConvexCut
{
public:
    static constexpr size_t kMaxCorners = 512; // the original's buffer of a polygon's corners
    static constexpr size_t kMaxPieceCorners = 8192;

    // The pieces of the polygon of these corners: their count, or 0 when it stays as it is (fewer than 4 corners,
    // convex, no area, no diagonal found, more than kMaxCorners corners).
    int32_t cut(std::span<const CutPoint> points);
    // A piece's corners (indices into the points cut), index below the count cut gave.
    std::span<const uint16_t> piece(int32_t index) const;

private:
    struct Piece
    {
        uint32_t first = 0; // into corners_
        uint32_t count = 0;
    };

    // Cuts piece `which` in two at its best diagonal: the piece keeps one side, a new piece the other. False when it
    // stays as it is.
    bool split(size_t which);
    // The diagonals between two reflex corners rated (classes 2, 4, 5 and 6); the best class.
    uint32_t rateBetweenReflex(size_t count, size_t reflexCount);
    // The diagonals from a reflex corner to a convex one rated (classes 1, 3, and 4 with two reflex corners).
    uint32_t rateToConvex(size_t count, size_t reflexCount, uint32_t best);

    const CutPoint& at(size_t place) const // a corner of the ring
    {
        return points_[ring_[place]];
    }

    std::array<CutPoint, kMaxCorners> points_{};
    std::array<Piece, kMaxCorners> pieces_{};
    size_t pieceCount_ = 0;
    std::array<uint16_t, kMaxPieceCorners> corners_{};
    size_t cornersUsed_ = 0;
    std::array<uint16_t, kMaxCorners> pending_{}; // the pieces still to split, the latest first

    // One split's ring: the piece's last corner, its corners, its first again (places 0..count + 1); its reflex
    // corners (places in the ring) and per reflex corner the best diagonal so far: its class, its other end, its
    // squared length.
    std::array<uint16_t, kMaxCorners + 2> ring_{};
    std::array<uint16_t, kMaxCorners> reflex_{};
    std::array<uint32_t, kMaxCorners> kind_{};
    std::array<uint16_t, kMaxCorners> target_{};
    std::array<double, kMaxCorners> length_{};
};

// The tiles as the original reads them under its OpenGL driver: each polygon item cut into convex pieces, each piece a
// polygon item of the same style, word and detail size in the polygon's place; a polygon that stays as it is, and
// every other item, as the file holds it. Made at a tile's first drawing and kept by its bytes' place (a block's bytes
// are kept for the flight); when the storage is full it starts again.
class ConvexTiles
{
public:
    struct Entry
    {
        const uint8_t* key = nullptr; // the tile's items in the block's bytes; nullptr: free
        uint32_t offset = 0;          // the tile made, in the bytes
        uint32_t size = 0;
        int16_t count = 0;
        bool cut = false; // false: the tile as it is
    };

    // The bytes of the tiles made and the table of the tiles seen (its size a power of two).
    void setStorage(std::span<uint8_t> bytes, std::span<Entry> table);
    // The tile as the original's OpenGL driver has it; the tile itself without storage or when nothing in it is cut.
    // The tile given back stays valid until the next call.
    data::TerrainTile tile(const data::TerrainTile& tile);
    void reset();

    // Polygons cut and pieces made since the start (for the tests and the log).
    uint32_t polygonsCut() const
    {
        return polygonsCut_;
    }

private:
    // The tile made into bytes_ from used_; false when it does not fit.
    bool make(const data::TerrainTile& tile, Entry& entry);
    Entry* find(const uint8_t* key);

    ConvexCut cut_;
    std::array<CutPoint, ConvexCut::kMaxCorners> points_{};
    std::span<uint8_t> bytes_;
    size_t used_ = 0;
    std::span<Entry> table_;
    size_t entries_ = 0;
    uint32_t polygonsCut_ = 0;
};

} // namespace reborn::render::classic
