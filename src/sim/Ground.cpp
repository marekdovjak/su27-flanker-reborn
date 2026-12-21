#include "sim/Ground.h"

#include "core/FixedMath.h"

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
} // namespace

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
