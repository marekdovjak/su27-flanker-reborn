// The ground under a point as the original computes it from the map's blocks: the height of the mesh face under a
// point, the ground's height (0 over the sea) and the coarse height of a region's cell or quarter
// (.claude/docs/map.md "The ground's heights"). The blocks come from the map's library by their file names and are
// kept in a small cache; which blocks are kept never changes a result.
#pragma once

#include "core/Pose.h"
#include "core/Types.h"
#include "core/X86.h"
#include "data/Map.h"

#include <array>
#include <span>
#include <string_view>

namespace reborn::sim
{

// The bytes of a map block's file by its name, from the library in the map's slot (MAP.LBB, or MAP0.LBB for the demo
// tracks), or empty when it has no such file. The bytes must stay while the ground is used.
class MapFiles
{
public:
    virtual std::span<const uint8_t> mapFile(std::string_view name) = 0;

protected:
    ~MapFiles() = default;
};

// A mesh's height under a point: found and the height in metres, or a division fault (a vertical face holding the
// point: the original's division faults there).
struct MeshHeight
{
    bool found = false;
    int16_t height = 0;
    core::x86::DivisionFault fault = core::x86::DivisionFault::None;
};

// The height of the mesh's near face under the point (z, x), in metres from the sub-block's centre.
MeshHeight meshHeightAt(const data::TerrainMesh& mesh, int16_t z, int16_t x);

// Does the face's outline, seen from above, hold the point (z, x)? As the original decides it.
bool meshFaceHolds(const data::TerrainMesh& mesh, const data::MeshFace& face, int16_t z, int16_t x);

// A point as the terrain's segment tests take it: (z, x, y), in metres from a sub-block's centre.
using TerrainPoint = std::array<int16_t, 3>;

// Where the segment from..to enters the box min..max, as the fraction of the way (0x4000 at `to`): 0 when `from` is
// inside, -1 when the segment misses it (.claude/docs/map.md "The line of sight").
int16_t segmentHitsBox(const TerrainPoint& min, const TerrainPoint& max, const TerrainPoint& from,
                       const TerrainPoint& to);

// Where the segment from..to first meets the mesh's near faces, as the fraction of the way (0x4000 at `to`), or
// `limit` when it meets none nearer.
// `hit` (when given) takes the meeting's point each time a face is met no farther than the best so far.
int16_t meshHitSegment(const data::TerrainMesh& mesh, const TerrainPoint& from, const TerrainPoint& to, int16_t limit,
                       TerrainPoint* hit = nullptr);

// The ground's height in world units (a multiple of 32: whole metres), or the division fault of the face under it.
struct GroundHeight
{
    int32_t height = 0;
    core::x86::DivisionFault fault = core::x86::DivisionFault::None;
};

// Which coarse height of a region: its 4 km cell's or its 16 km quarter's.
enum class RegionDetail : uint8_t
{
    Quarter,
    Cell,
};

// A coarse height in world units, clamped to 0..2000 m; outOfRange where the original logs "AltRegion = %ld".
struct RegionHeight
{
    int32_t height = 0;
    bool outOfRange = false;
};

class Ground
{
public:
    explicit Ground(MapFiles& files) : files_(files) {}

    // The ground's height under the world point (z, x): 0 where the region has no heights or the cell's coarse
    // height is 0 (the sea), else the first mesh item of the cell's sub-block whose near face holds the point, 0 when
    // none does.
    GroundHeight height(int32_t z, int32_t x);

    // The coarse height of the region's cell or quarter under the world point (z, x); 0 without the region's heights.
    RegionHeight regionHeight(int32_t z, int32_t x, RegionDetail detail);

    // Does the ground leave the segment between the world points from and to free (the original's line of sight:
    // the sub-blocks it crosses, each asked whether its meshes meet the segment)? True where the map has no ground.
    // `hit` (when given) takes the point where the ground met it.
    bool lineOfSight(int32_t fromX, int32_t fromY, int32_t fromZ, int32_t toX, int32_t toY, int32_t toZ,
                     core::fixed::Vector3i* hit = nullptr);

    // Where the segment from..to first meets the ground (the line of sight's point) or, free of the relief, the sea
    // level (height 0) when `to` is below it, as the fraction of the way (0x4000 at `to`), the point in `hit`; -1 when
    // it meets neither. `from` at or below the height 0: 0 there (map.md "The segment's hit").
    int16_t segmentHit(const core::fixed::Vector3i& from, const core::fixed::Vector3i& to, core::fixed::Vector3i& hit);

    // The highest coarse height (the 4 km cells' values as the region's table holds them, not clamped, from 0) of the
    // cells the segment from..to crosses, a cell at a time from from's to to's, in world units.
    int32_t maxHeightAlong(const core::fixed::Vector3i& from, const core::fixed::Vector3i& to);

    // The first damaged block met (taken as absent, where the original ends the game): its error and file name.
    data::MapError error() const
    {
        return error_;
    }

    std::string_view badFile() const
    {
        return badFile_.view();
    }

private:
    template <typename Block>
    struct Kept
    {
        bool used = false;
        bool present = false;
        uint16_t z = 0;
        uint16_t x = 0;
        uint32_t lastUse = 0;
        Block block;
    };

    static constexpr size_t kRegions = 8;
    static constexpr size_t kSubBlocks = 32;

    // The block of the coordinates (rounded to its level), nothing when the map has no file of it or it is damaged.
    const data::MapRegion* region(uint16_t z, uint16_t x);
    const data::MapSubBlock* subBlock(uint16_t z, uint16_t x);
    // The line of sight's piece within one sub-block (z, x, y each); false when the ground meets it.
    bool lineOfSightBlock(uint16_t z, uint16_t x, const std::array<int32_t, 3>& from, const std::array<int32_t, 3>& to,
                          core::fixed::Vector3i* hit);
    template <typename Block, size_t N>
    const Block* find(std::array<Kept<Block>, N>& kept, uint16_t z, uint16_t x, data::MapLevel level);

    MapFiles& files_;
    std::array<Kept<data::MapRegion>, kRegions> regions_{};
    std::array<Kept<data::MapSubBlock>, kSubBlocks> subBlocks_{};
    uint32_t clock_ = 0;
    data::MapError error_ = data::MapError::None;
    data::MapFileName badFile_;
};

} // namespace reborn::sim
