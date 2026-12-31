// A region's ground put in cells (.claude/docs/render-modern.md "The ground in cells"): a part's triangles sorted by
// where they lie, a range of indices for each cell with its box, so that a picture sends the graphics chip only the
// ranges its view may show. Which triangles lie over which stays as the builder ordered them: only those of one style
// change places among themselves. For a chip that is slow over corners it throws away (Symbian's phones: a region has
// tens of thousands and a view shows a tenth). Portable, no GL.
#pragma once

#include "render/modern/ModernCamera.h"
#include "scene/GroundMeshes.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace reborn::render::modern
{

// What a pass of a picture may show of a region: places in metres from the region's centre, in the world's axes.
struct GroundView
{
    // A half of space nothing of is seen: where dot(normal, place) is more than `from`.
    struct Side
    {
        Vec3 normal;
        float from = 0.0f;
    };

    std::array<Side, 6> sides{};
    Vec3 eye;
    std::array<float, 3> reach{}; // how far a tile's centre may be, by the levels 0, 2 and 4
    float meshReach = 0.0f;       // and a mesh's
    float meshWhole = 0.0f;       // a mesh's no farther than this is neither coming nor going (0: any may be)
    bool dots = true;             // the style 1 polygons' corners
    bool points = true;
    bool farSets = true; // the meshes' far and low faces (the flat look's)

    // Whether a box may show (never false for one that does).
    bool box(const Vec3& low, const Vec3& high) const;
};

// The view's six sides and its eye; `offset`: the region's centre from the camera (world units), `slack`: so many
// pixels past the picture's edges are seen too (a dot is drawn around its place). The reaches and what is drawn are
// the caller's to set.
GroundView groundView(const ModernCamera& camera, const DepthPass& pass, const Vec3& offset, float slack);

class GroundCells
{
public:
    static constexpr int32_t kCellsAcross = 8; // a region's side
    static constexpr float kRegionMetres = 65536.0f;

    GroundCells() = default;

    ~GroundCells()
    {
        clear();
    }

    GroundCells(const GroundCells&) = delete;
    GroundCells& operator=(const GroundCells&) = delete;

    // Takes a part's triangles (the ground at sea level's in the builder's order, or the meshes'). False without
    // memory: nothing is held then.
    bool make(std::span<const scene::GroundVertex> vertices, std::span<const uint16_t> indices, bool meshes);
    void clear();

    // The indices of the ranges `view` may show, in the order they are drawn, written into `out` (indexCount() of them
    // fit always); how many.
    size_t choose(const GroundView& view, std::span<uint16_t> out) const;
    // The same of the meshes', whose order is the depth's: those that are neither coming nor going first; `whole`: how
    // many of the indices are theirs.
    size_t chooseMeshes(const GroundView& view, std::span<uint16_t> out, size_t& whole) const;

    size_t indexCount() const
    {
        return indexCount_;
    }

    size_t rangeCount() const
    {
        return rangeCount_;
    }

private:
    enum class What : uint8_t
    {
        Polygon,
        Dot,
        Point,
        Mesh,
        FarSet
    };
    // The box and the tiles' (or the meshes') centres in steps of kStep metres.
    static constexpr float kStep = 4.0f;

    struct Range
    {
        uint32_t first = 0; // among the indices
        uint32_t count = 0;
        std::array<int16_t, 3> low{};
        std::array<int16_t, 3> high{};
        std::array<int16_t, 2> centreLow{};
        std::array<int16_t, 2> centreHigh{};
        What what = What::Polygon;
        uint8_t level = 0; // 0, 1, 2: the tile's level 0, 2, 4
    };

    static bool seen(const GroundView& view, const Range& range);
    static bool whole(const GroundView& view, const Range& range);
    size_t take(const Range& range, std::span<uint16_t> out, size_t count) const;

    uint16_t* indices_ = nullptr;
    Range* ranges_ = nullptr;
    size_t indexCount_ = 0;
    size_t rangeCount_ = 0;
};

} // namespace reborn::render::modern
