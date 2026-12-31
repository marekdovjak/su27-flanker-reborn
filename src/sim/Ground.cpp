#include "sim/Ground.h"

#include "core/FixedMath.h"
#include "core/Pose.h"

#include <initializer_list>
#include <utility>

namespace reborn::sim
{

namespace x86 = core::x86;
using data::MapLevel;

namespace
{
// A difference of two coordinates in 16 bits (it wraps), sign-extended.
int32_t difference16(int16_t a, int16_t b)
{
    return static_cast<int16_t>(x86::sub(a, b));
}

// A cell's index in a region's table of coarse heights, and a quarter's.
size_t cellIndex(uint16_t z, uint16_t x)
{
    return static_cast<size_t>(((x & 0xF) << 4) | (z & 0xF));
}

size_t quarterIndex(uint16_t z, uint16_t x)
{
    return static_cast<size_t>((x & 0xC) | ((z & 0xC) >> 2));
}

// The outcodes of a point against a box, axis by axis: the point's z (its first) 1 below, 2 above; its x 4 and 8; its
// y 0x10 and 0x20.
constexpr uint8_t kBelow0 = 0x01;
constexpr uint8_t kAbove0 = 0x02;
constexpr uint8_t kBelow1 = 0x04;
constexpr uint8_t kAbove1 = 0x08;
constexpr uint8_t kBelow2 = 0x10;
constexpr uint8_t kAbove2 = 0x20;

// (bound - from) << 14 / (to - from), the differences in 16 bits, the quotient cut to 16 bits.
int16_t fractionTo(int16_t bound, int16_t from, int16_t to)
{
    const int32_t part = x86::shl(int32_t{static_cast<int16_t>(x86::sub(bound, from))}, 14);
    const int32_t whole = static_cast<int16_t>(x86::sub(to, from));

    return static_cast<int16_t>(x86::idiv<int32_t>(int64_t{part}, whole).quotient);
}

// from + (to - from) * t >> 14, in 16 bits.
int16_t pointAt(int16_t from, int16_t to, int16_t t)
{
    const int32_t whole = static_cast<int16_t>(x86::sub(to, from));

    return static_cast<int16_t>(x86::add(x86::sar(x86::mul(whole, int32_t{t}), 14), int32_t{from}));
}

core::fixed::Vector3s shortVector(int32_t a, int32_t b, int32_t c)
{
    return {static_cast<int16_t>(a), static_cast<int16_t>(b), static_cast<int16_t>(c)};
}
} // namespace

int16_t segmentHitsBox(const TerrainPoint& min, const TerrainPoint& max, const TerrainPoint& from,
                       const TerrainPoint& to)
{
    // The outcodes axis by axis in the order y, z, x (the point's third, first, second): both ends outside on the
    // same side of one is a miss.
    uint8_t fromCode = 0;
    uint8_t toCode = 0;

    const auto outcode = [&](size_t axis, uint8_t below, uint8_t above)
    {
        if (max[axis] < from[axis])
        {
            fromCode |= above;
        }
        else if (from[axis] < min[axis])
        {
            fromCode |= below;
        }

        if (max[axis] < to[axis])
        {
            toCode |= above;
        }
        else if (to[axis] < min[axis])
        {
            toCode |= below;
        }

        return (fromCode & toCode) == 0;
    };

    if (!outcode(2, kBelow2, kAbove2) || !outcode(0, kBelow0, kAbove0) || !outcode(1, kBelow1, kAbove1))
    {
        return -1;
    }

    if (fromCode == 0)
    {
        return 0;
    }

    // The entry on each axis `from` is outside of: its z's when above 0, its x's and y's when above the one so far.
    // The axis taken drops out of the mask that then says which axes to check at that fraction (the original's: the
    // mask takes the place of `to`'s outcode, so with no fraction taken `to`'s outcode says it).
    int16_t t = 0;

    if ((fromCode & (kBelow0 | kAbove0)) != 0)
    {
        const int16_t at = fractionTo((fromCode & kBelow0) != 0 ? min[0] : max[0], from[0], to[0]);

        if (at > 0)
        {
            toCode = static_cast<uint8_t>(~kBelow0);
            t = at;
        }
    }

    if ((fromCode & (kBelow1 | kAbove1)) != 0)
    {
        const int16_t at = fractionTo((fromCode & kBelow1) != 0 ? min[1] : max[1], from[1], to[1]);

        if (t < at)
        {
            toCode = static_cast<uint8_t>(~kBelow1);
            t = at;
        }
    }

    if ((fromCode & (kBelow2 | kAbove2)) != 0)
    {
        const int16_t at = fractionTo((fromCode & kBelow2) != 0 ? min[2] : max[2], from[2], to[2]);

        if (t < at)
        {
            toCode = static_cast<uint8_t>(~kBelow2);
            t = at;
        }
    }

    for (const auto& [axis, bit] : {std::pair<size_t, uint8_t>{0, kBelow0}, {1, kBelow1}, {2, kBelow2}})
    {
        if ((toCode & bit) == 0)
        {
            continue;
        }

        const int16_t c = pointAt(from[axis], to[axis], t);

        if (min[axis] > c || c > max[axis])
        {
            return -1;
        }
    }

    return t;
}

int16_t meshHitSegment(const data::TerrainMesh& mesh, const TerrainPoint& from, const TerrainPoint& to, int16_t limit,
                       TerrainPoint* hit)
{
    using core::fixed::Vector3s;
    const data::TerrainMeshRecord& head = mesh.head();
    const TerrainPoint boxMin = head.boxMin;
    const TerrainPoint boxMax = head.boxMax;
    const int16_t entry = segmentHitsBox(boxMin, boxMax, from, to);

    if (entry < 0 || limit < entry)
    {
        return limit;
    }

    int16_t best = limit;
    const Vector3s segment = shortVector(x86::sub(to[0], from[0]), x86::sub(to[1], from[1]), x86::sub(to[2], from[2]));
    Vector3s direction = segment;

    core::fixed::normalize(direction);

    const int32_t faceRadius = head.faceRadius;
    const int32_t faceEnd = static_cast<uint16_t>(head.faceEnd);

    // The near faces in their groups (the faces that start at the same vertex): a group whose vertex lies farther than
    // the face radius from the segment's line is passed over face by face; each face of the others whose front
    // `from` is on and that the segment goes towards faster than `from` is above it gives the fraction where it
    // meets the face's plane, taken when not beyond the best so far and inside the face's outline from above.
    int16_t group = -1;

    for (int32_t index = static_cast<uint16_t>(head.faceEndFar); index < faceEnd; ++index)
    {
        data::MeshFace face = mesh.face(index);

        if (face.corner(0) == group)
        {
            continue;
        }

        group = face.corner(0);

        const data::MapVertexRecord v = mesh.vertex(group);
        const Vector3s offLine = core::fixed::cross14(
            shortVector(x86::sub(v.z, from[0]), x86::sub(v.x, from[1]), x86::sub(v.y, from[2])), direction);

        if (core::fixed::approxLength3(offLine.x, offLine.y, offLine.z) > faceRadius)
        {
            continue;
        }

        for (;;)
        {
            if (face.corner(0) != group)
            {
                --index; // the next group: the outer loop takes this face again
                break;
            }

            const Vector3s normal = shortVector(face.normal[0], face.normal[1], face.normal[2]);
            const Vector3s rel = shortVector(x86::sub(from[0], v.z), x86::sub(from[1], v.x), x86::sub(from[2], v.y));
            const int16_t above = static_cast<int16_t>(core::fixed::dot14(normal, rel));

            if (above >= 0)
            {
                const int16_t toward =
                    static_cast<int16_t>(-int32_t{static_cast<int16_t>(core::fixed::dot14(segment, normal))});

                if (above < toward)
                {
                    const int16_t t = static_cast<int16_t>(x86::shl(int32_t{above}, 14) / toward);

                    if (t <= best)
                    {
                        const int16_t z = pointAt(from[0], to[0], t);
                        const int16_t x = pointAt(from[1], to[1], t);

                        if (meshFaceHolds(mesh, face, z, x))
                        {
                            best = t;

                            if (hit != nullptr)
                            {
                                *hit = {z, x, pointAt(from[2], to[2], t)};
                            }
                        }
                    }
                }
            }

            ++index;

            if (index >= faceEnd)
            {
                break;
            }

            face = mesh.face(index);
        }
    }

    return best;
}

bool meshFaceHolds(const data::TerrainMesh& mesh, const data::MeshFace& face, int16_t z, int16_t x)
{
    // Each edge from the corner before (the last corner first) must have the point on its inner side: a negative
    // side is outside, a side of 0 (on the edge's line) holds the point at once, without the edges after it.
    data::MapVertexRecord from = mesh.vertex(face.corner(face.count - 1));

    for (int32_t k = 0; k < face.count; ++k)
    {
        const data::MapVertexRecord to = mesh.vertex(face.corner(k));
        const int32_t side = x86::add(x86::mul(int32_t{from.x} - to.x, int32_t{z} - from.z),
                                      x86::mul(int32_t{to.z} - from.z, int32_t{x} - from.x));

        if (side < 0)
        {
            return false;
        }

        if (side == 0)
        {
            return true;
        }

        from = to;
    }

    return true;
}

MeshHeight meshHeightAt(const data::TerrainMesh& mesh, int16_t z, int16_t x)
{
    const data::TerrainMeshRecord& head = mesh.head();

    if (z < head.boxMin[0] || z > head.boxMax[0] || x < head.boxMin[1] || x > head.boxMax[1])
    {
        return {};
    }

    // The near faces come in groups that start at the same vertex: a group whose vertex lies farther than the face
    // radius is passed over whole. A face that does not hold the point leaves its group open, so the next face of the
    // group measures the distance again (the original's way: the same answer, only slower).
    int16_t passedOver = -1;

    for (int32_t index = head.faceEndFar; index < head.faceEnd; ++index)
    {
        const data::MeshFace face = mesh.face(index);
        const int16_t first = face.corner(0);

        if (first == passedOver)
        {
            continue;
        }

        const data::MapVertexRecord vertex = mesh.vertex(first);
        const int32_t distance = core::fixed::approxLength2(difference16(vertex.z, z), difference16(vertex.x, x));

        if (distance > head.faceRadius)
        {
            passedOver = first;
            continue;
        }

        if (!meshFaceHolds(mesh, face, z, x))
        {
            continue;
        }

        // The face's plane through its first vertex: y + ((v.x - x) n.x + (v.z - z) n.z) / n.y, the sums in 32 bits,
        // the quotient truncated, added in 16 bits.
        const int32_t rise = x86::add(x86::mul(int32_t{vertex.x} - x, int32_t{face.normal[1]}),
                                      x86::mul(int32_t{vertex.z} - z, int32_t{face.normal[0]}));
        const x86::Division<int32_t> step = x86::idiv<int32_t>(int64_t{rise}, int32_t{face.normal[2]});

        if (step.faulted())
        {
            return {false, 0, step.fault};
        }

        return {true, x86::add(vertex.y, static_cast<int16_t>(step.quotient)), x86::DivisionFault::None};
    }

    return {};
}

GroundHeight Ground::height(int32_t z, int32_t x)
{
    const uint16_t blockZ = data::mapBlockOf(z);
    const uint16_t blockX = data::mapBlockOf(x);
    const data::MapRegion* region = this->region(blockZ, blockX);

    if (region == nullptr || !region->hasHeights() || region->heights().cells[cellIndex(blockZ, blockX)] == 0)
    {
        return {};
    }

    // The point in metres from the sub-block's centre, in 16 bits.
    const int16_t pointZ =
        static_cast<int16_t>(x86::sar(x86::sub(z, data::mapBlockCentre(blockZ, MapLevel::SubBlock)), 5));
    const int16_t pointX =
        static_cast<int16_t>(x86::sar(x86::sub(x, data::mapBlockCentre(blockX, MapLevel::SubBlock)), 5));
    const data::MapSubBlock* subBlock = this->subBlock(blockZ, blockX);

    if (subBlock == nullptr)
    {
        return {};
    }

    data::TerrainItemCursor items = subBlock->tile().items();
    data::TerrainItem item;

    while (items.next(item))
    {
        if (item.classId != data::MapClass::Mesh)
        {
            continue;
        }

        const MeshHeight found = meshHeightAt(item.mesh(), pointZ, pointX);

        if (found.fault != x86::DivisionFault::None)
        {
            return {0, found.fault};
        }

        if (found.found)
        {
            return {x86::shl(int32_t{found.height}, 5), x86::DivisionFault::None};
        }
    }

    return {};
}

RegionHeight Ground::regionHeight(int32_t z, int32_t x, RegionDetail detail)
{
    const uint16_t blockZ = data::mapBlockOf(z);
    const uint16_t blockX = data::mapBlockOf(x);
    const data::MapRegion* region = this->region(blockZ, blockX);

    if (region == nullptr || !region->hasHeights())
    {
        return {};
    }

    const data::RegionHeightsRecord& heights = region->heights();
    int32_t value = detail == RegionDetail::Cell ? heights.cells[cellIndex(blockZ, blockX)]
                                                 : heights.quarters[quarterIndex(blockZ, blockX)];
    constexpr int32_t kHighest = 2000; // metres
    RegionHeight result;

    if (value < 0 || value > kHighest)
    {
        result.outOfRange = true;
        value = value < 0 ? 0 : kHighest;
    }

    result.height = x86::shl(value, 5);

    return result;
}

int32_t Ground::maxHeightAlong(const core::fixed::Vector3i& from, const core::fixed::Vector3i& to)
{
    constexpr int32_t kCellSize = 0x20000;
    constexpr int32_t kMostCells = 256; // this code's guard: a segment of the callers' crosses a few cells
    int16_t stepZ = 1;
    int16_t stepX = 1;
    int32_t sizeZ = kCellSize;
    int32_t sizeX = kCellSize;
    int16_t highest = 0;
    uint16_t blockZ = data::mapBlockOf(from.z);
    uint16_t blockX = data::mapBlockOf(from.x);
    const uint16_t endZ = data::mapBlockOf(to.z);
    const uint16_t endX = data::mapBlockOf(to.x);

    // The cell's centre.
    int32_t edgeZ = x86::add(x86::shl(int32_t{static_cast<int16_t>(blockZ)}, 17), kCellSize >> 1);
    int32_t edgeX = x86::add(x86::shl(int32_t{static_cast<int16_t>(blockX)}, 17), kCellSize >> 1);

    if (to.z < from.z)
    {
        stepZ = -1;
        sizeZ = -kCellSize;
    }

    if (to.x < from.x)
    {
        stepX = -1;
        sizeX = -kCellSize;
    }

    edgeZ = x86::add(edgeZ, x86::sar(sizeZ, 1));
    edgeX = x86::add(edgeX, x86::sar(sizeX, 1));

    for (int32_t cells = 0; cells < kMostCells; ++cells)
    {
        const data::MapRegion* block = region(blockZ, blockX);

        if (block != nullptr && block->hasHeights())
        {
            const int16_t value = block->heights().cells[cellIndex(blockZ, blockX)];

            if (highest < value)
            {
                highest = value;
            }
        }

        if (endZ == blockZ && endX == blockX)
        {
            break;
        }

        // The next cell across the edge the segment reaches first (its share of the way, 0x4000 the whole).
        int16_t alongZ = 0x7FFF;
        int16_t alongX = 0x7FFF;

        if (endZ != blockZ)
        {
            alongZ = static_cast<int16_t>(
                core::fixed::divShift14Wide(x86::sub(edgeZ, from.z), x86::sub(to.z, from.z)).value);
        }

        if (endX != blockX)
        {
            alongX = static_cast<int16_t>(
                core::fixed::divShift14Wide(x86::sub(edgeX, from.x), x86::sub(to.x, from.x)).value);
        }

        if (alongZ < alongX)
        {
            blockZ = static_cast<uint16_t>(blockZ + stepZ);
            edgeZ = x86::add(edgeZ, sizeZ);
        }
        else
        {
            blockX = static_cast<uint16_t>(blockX + stepX);
            edgeX = x86::add(edgeX, sizeX);
        }
    }

    return x86::shl(int32_t{highest}, 5);
}

bool Ground::lineOfSightBlock(uint16_t z, uint16_t x, const std::array<int32_t, 3>& from,
                              const std::array<int32_t, 3>& to, core::fixed::Vector3i* hit)
{
    // The region's quarter: no heights, or both ends above its highest point: free.
    const data::MapRegion* region = this->region(z, x);

    if (region == nullptr || !region->hasHeights())
    {
        return true;
    }

    const data::RegionHeightsRecord& heights = region->heights();
    const int32_t highest = x86::shl(int32_t{heights.quarters[quarterIndex(z, x)]}, 5);

    if (from[2] > highest && to[2] > highest)
    {
        return true;
    }

    // The sub-block's meshes, the ends in metres from its centre (16 bits).
    const data::MapSubBlock* subBlock = this->subBlock(z, x);

    if (subBlock == nullptr)
    {
        return true;
    }

    const int32_t centreZ = data::mapBlockCentre(z, MapLevel::SubBlock);
    const int32_t centreX = data::mapBlockCentre(x, MapLevel::SubBlock);

    const auto local = [&](const std::array<int32_t, 3>& p)
    {
        return TerrainPoint{static_cast<int16_t>(x86::sar(x86::sub(p[0], centreZ), 5)),
                            static_cast<int16_t>(x86::sar(x86::sub(p[1], centreX), 5)),
                            static_cast<int16_t>(x86::sar(p[2], 5))};
    };

    const TerrainPoint a = local(from);
    const TerrainPoint b = local(to);
    int16_t best = 0x7FFF;
    TerrainPoint met{};
    data::TerrainItemCursor items = subBlock->tile().items();
    data::TerrainItem item;

    while (items.next(item))
    {
        if (item.classId != data::MapClass::Mesh)
        {
            continue;
        }

        const int16_t at = meshHitSegment(item.mesh(), a, b, best, hit != nullptr ? &met : nullptr);

        if (at >= 0 && best > at)
        {
            best = at;
        }
    }

    if (best > 0x4000)
    {
        return true;
    }

    // The point met, back in world units (its height from 0).
    if (hit != nullptr)
    {
        *hit = {x86::add(x86::mul(int32_t{met[1]}, 0x20), centreX), x86::shl(int32_t{met[2]}, 5),
                x86::add(x86::mul(int32_t{met[0]}, 0x20), centreZ)};
    }

    return false;
}

bool Ground::lineOfSight(int32_t fromX, int32_t fromY, int32_t fromZ, int32_t toX, int32_t toY, int32_t toZ,
                         core::fixed::Vector3i* hit)
{
    // The segment's pieces by the sub-blocks it crosses, from the start's towards the end's (z, x, y each): at each
    // step the nearer of the next z edge and the next x edge, the crossing's other coordinates along the whole
    // segment; the first piece the ground meets ends the walk.
    const std::array<int32_t, 3> start{fromZ, fromX, fromY};
    const std::array<int32_t, 3> end{toZ, toX, toY};
    const auto blockOf = [](int32_t v) { return static_cast<uint16_t>(data::mapBlockOf(v) & 0xFFFC); };
    uint16_t blockZ = blockOf(start[0]);
    uint16_t blockX = blockOf(start[1]);
    const uint16_t endZ = blockOf(end[0]);
    const uint16_t endX = blockOf(end[1]);

    if (endZ == blockZ && endX == blockX)
    {
        return lineOfSightBlock(blockZ, blockX, start, end, hit);
    }

    constexpr int32_t kBlockSize = 0x80000;
    const int32_t stepZ = start[0] > end[0] ? -kBlockSize : kBlockSize;
    const int32_t stepX = start[1] > end[1] ? -kBlockSize : kBlockSize;
    int32_t edgeZ = x86::add(data::mapBlockCentre(blockZ, MapLevel::SubBlock), stepZ >> 1);
    int32_t edgeX = x86::add(data::mapBlockCentre(blockX, MapLevel::SubBlock), stepX >> 1);
    std::array<int32_t, 3> piece = start;

    // A walk never needs more pieces than the blocks between its ends (this code's guard against a wrapped world).
    for (int32_t pieces = 0; pieces < 0x10000; ++pieces)
    {
        int16_t alongZ = 0x7FFF;
        int16_t alongX = 0x7FFF;

        if (endZ != blockZ)
        {
            alongZ = static_cast<int16_t>(
                core::fixed::divShift14Wide(x86::sub(edgeZ, start[0]), x86::sub(end[0], start[0])).value);
        }

        if (endX != blockX)
        {
            alongX = static_cast<int16_t>(
                core::fixed::divShift14Wide(x86::sub(edgeX, start[1]), x86::sub(end[1], start[1])).value);
        }

        if (endZ == blockZ && endX == blockX)
        {
            return lineOfSightBlock(blockZ, blockX, piece, end, hit);
        }

        const bool crossesZ = alongX > alongZ;
        std::array<int32_t, 3> crossing{};

        if (crossesZ)
        {
            const int32_t along = x86::sub(edgeZ, start[0]);
            const int32_t whole = x86::sub(end[0], start[0]);

            crossing = {edgeZ, x86::add(start[1], core::fixed::mulDiv(along, x86::sub(end[1], start[1]), whole).value),
                        x86::add(start[2], core::fixed::mulDiv(along, x86::sub(end[2], start[2]), whole).value)};
        }
        else
        {
            const int32_t along = x86::sub(edgeX, start[1]);
            const int32_t whole = x86::sub(end[1], start[1]);

            crossing = {x86::add(start[0], core::fixed::mulDiv(along, x86::sub(end[0], start[0]), whole).value), edgeX,
                        x86::add(start[2], core::fixed::mulDiv(along, x86::sub(end[2], start[2]), whole).value)};
        }

        if (!lineOfSightBlock(blockZ, blockX, piece, crossing, hit))
        {
            return false;
        }

        if (crossesZ)
        {
            blockZ = static_cast<uint16_t>(blockZ + (stepZ > 0 ? 4 : -4));
            edgeZ = x86::add(edgeZ, stepZ);
        }
        else
        {
            blockX = static_cast<uint16_t>(blockX + (stepX > 0 ? 4 : -4));
            edgeX = x86::add(edgeX, stepX);
        }

        piece = crossing;
    }

    return true;
}

int16_t Ground::segmentHit(const core::fixed::Vector3i& from, const core::fixed::Vector3i& to,
                           core::fixed::Vector3i& hit)
{
    using core::fixed::approxLength3;

    // From at or below the sea level: met where it is.
    if (from.y < 1)
    {
        hit = {from.x, 0, from.z};
        return 0;
    }

    core::fixed::Vector3i point = to;
    int32_t along = 0;
    int32_t whole = 0;

    if (!lineOfSight(from.x, from.y, from.z, to.x, to.y, to.z, &point))
    {
        // The relief: the share of the way to its point (both lengths without a root).
        whole = approxLength3(x86::sub(to.x, from.x), x86::sub(to.y, from.y), x86::sub(to.z, from.z));
        along = approxLength3(x86::sub(from.x, point.x), x86::sub(from.y, point.y), x86::sub(from.z, point.z));
    }
    else
    {
        // Free of the relief: the sea level, when `to` is below it.
        if (to.y >= 0)
        {
            return -1;
        }

        whole = x86::sub(from.y, to.y);
        point = {x86::add(core::fixed::mulDiv(from.y, x86::sub(to.x, from.x), whole).value, from.x), 0,
                 x86::add(core::fixed::mulDiv(from.y, x86::sub(to.z, from.z), whole).value, from.z)};
        along = from.y;
    }

    const int16_t fraction = static_cast<int16_t>(core::fixed::divShift14Wide(along, whole).value);

    if (fraction >= 0)
    {
        hit = point;
    }

    return fraction;
}

const data::MapRegion* Ground::region(uint16_t z, uint16_t x)
{
    return find(regions_, z, x, MapLevel::Region);
}

const data::MapSubBlock* Ground::subBlock(uint16_t z, uint16_t x)
{
    return find(subBlocks_, z, x, MapLevel::SubBlock);
}

template <typename Block, size_t N>
const Block* Ground::find(std::array<Kept<Block>, N>& kept, uint16_t z, uint16_t x, MapLevel level)
{
    const uint16_t cornerZ = data::mapBlockCorner(z, level);
    const uint16_t cornerX = data::mapBlockCorner(x, level);

    ++clock_;

    Kept<Block>* oldest = &kept[0];

    for (Kept<Block>& entry : kept)
    {
        if (entry.used && entry.z == cornerZ && entry.x == cornerX)
        {
            entry.lastUse = clock_;
            return entry.present ? &entry.block : nullptr;
        }

        if (!entry.used || (oldest->used && entry.lastUse < oldest->lastUse))
        {
            oldest = &entry;
        }
    }

    Kept<Block>& entry = *oldest;

    entry.used = true;
    entry.z = cornerZ;
    entry.x = cornerX;
    entry.lastUse = clock_;
    entry.present = false;

    const data::MapFileName name = data::mapFileName(cornerZ, cornerX, level);
    const std::span<const uint8_t> bytes = files_.mapFile(name.view());

    if (!bytes.empty())
    {
        const data::MapError error = entry.block.open(bytes);

        if (error == data::MapError::None)
        {
            entry.present = true;
        }
        else if (error_ == data::MapError::None)
        {
            error_ = error;
            badFile_ = name;
        }
    }

    return entry.present ? &entry.block : nullptr;
}

} // namespace reborn::sim
