#include "sim/MapCells.h"

#include "core/FixedMath.h"
#include "core/X86.h"
#include "sim/Ground.h"
#include "sim/GroundObjects.h"

namespace reborn::sim
{

using namespace core;

namespace
{
constexpr int16_t kLastKind = 0x16A; // the kinds a hit or an added object may be (the original's bound)
constexpr uint16_t kOnGround = 0x800;

const data::ObjectKind& kindOf(const data::ObjectKindTable& kinds, uint32_t kind)
{
    static const data::ObjectKind none{};
    const size_t index = kind & 0x1FF;

    return index < kinds.size() ? kinds[index] : none;
}

size_t cellIndex(uint16_t blockZ, uint16_t blockX)
{
    return static_cast<size_t>(((blockX & 3) << 2) | (blockZ & 3));
}
} // namespace

void MapCells::reset(MapFiles* files, const data::ObjectKindTable* kinds, int32_t objectDetail)
{
    files_ = files;
    kinds_ = kinds;
    objectDetail_ = objectDetail & 3;
    subBlockCount_ = 0;
    used_ = 0;
    lost_ = 0;
}

bool MapCells::reserve(int32_t count, uint32_t& first)
{
    if (count < 0 || used_ + static_cast<uint32_t>(count) > kMaxEntries)
    {
        return false;
    }

    first = used_;
    used_ += static_cast<uint32_t>(count);

    return true;
}

MapCells::SubBlock* MapCells::subBlock(uint16_t cornerZ, uint16_t cornerX)
{
    for (size_t i = 0; i < subBlockCount_; ++i)
    {
        if (subBlocks_[i].z == cornerZ && subBlocks_[i].x == cornerX)
        {
            return &subBlocks_[i];
        }
    }

    if (subBlockCount_ == kMaxSubBlocks)
    {
        ++lost_;
        return nullptr;
    }

    SubBlock& block = subBlocks_[subBlockCount_++];

    block.z = cornerZ;
    block.x = cornerX;
    read(block);

    return &block;
}

void MapCells::read(SubBlock& block)
{
    block.present = false;
    block.cells = {};

    if (files_ == nullptr || kinds_ == nullptr)
    {
        return;
    }

    const data::MapFileName name = data::mapFileName(block.z, block.x, data::MapLevel::SubBlock);
    const std::span<const uint8_t> bytes = files_->mapFile(name.view());

    if (bytes.empty())
    {
        return;
    }

    data::MapSubBlock file;

    if (file.open(bytes) != data::MapError::None)
    {
        return; // a damaged block is taken as absent (the original's fatal error; as the ground's heights do)
    }

    block.present = true;

    for (size_t c = 0; c < data::MapSubBlock::kCells; ++c)
    {
        const data::MapCell& cell = file.cell(c);

        if (!cell.hasObjects)
        {
            continue;
        }

        const data::CellObjectList list = cell.objectList();
        int32_t kept = 0;

        for (int32_t i = 0; i < list.count(); ++i)
        {
            kept += data::cellObjectKept(list.entry(i), *kinds_, objectDetail_) ? 1 : 0;
        }

        CellList& out = block.cells[c];

        if (!reserve(kept, out.first))
        {
            lost_ += static_cast<uint32_t>(kept);
            continue;
        }

        for (int32_t i = 0; i < list.count(); ++i)
        {
            const data::CellObjectRecord record = list.entry(i);

            if (!data::cellObjectKept(record, *kinds_, objectDetail_))
            {
                continue;
            }

            CellEntry& e = entries_[out.first + static_cast<uint32_t>(out.count++)];

            e.z = record.z;
            e.x = record.x;
            e.y = record.y;
            e.kind = static_cast<uint16_t>(record.kind & data::kCellObjectKindBits);
            e.heading = record.heading;
            e.health = kindOf(*kinds_, e.kind).health;
            e.object = nullptr;
        }

        out.capacity = out.count;
        out.next = 0;
    }
}

CellList* MapCells::cell(uint16_t blockZ, uint16_t blockX, bool hold)
{
    SubBlock* block = subBlock(data::mapBlockCorner(blockZ, data::MapLevel::SubBlock),
                               data::mapBlockCorner(blockX, data::MapLevel::SubBlock));

    if (block == nullptr)
    {
        return nullptr;
    }

    if (!block->present)
    {
        if (!hold)
        {
            return nullptr;
        }

        block->present = true; // held: an empty sub-block from now on
    }

    return &block->cells[cellIndex(blockZ, blockX)];
}

int32_t MapCells::add(CellList& list, uint16_t kind, int16_t z, int16_t x, int16_t y, int16_t heading)
{
    if (list.capacity <= list.count)
    {
        const int32_t capacity = list.capacity + kGrowth;
        uint32_t first = 0;

        if (!reserve(capacity, first))
        {
            ++lost_;
            return -1;
        }

        for (int32_t i = 0; i < list.capacity; ++i)
        {
            entries_[first + static_cast<uint32_t>(i)] = entries_[list.first + static_cast<uint32_t>(i)];
        }

        for (int32_t i = 0; i < kGrowth; ++i)
        {
            CellEntry& e = entries_[first + static_cast<uint32_t>(list.count + i)];

            e.kind = 0;
            e.object = nullptr;
        }

        list.first = first;
        list.capacity = static_cast<int16_t>(capacity);
    }

    if (list.capacity <= list.next)
    {
        list.next = 0;
    }

    while (entry(list, list.next).kind != 0)
    {
        list.next = static_cast<int16_t>(list.next + 1);

        if (list.capacity <= list.next)
        {
            list.next = 0;
        }
    }

    CellEntry& e = entry(list, list.next);

    e.kind = kind;
    e.heading = heading;
    e.z = z;
    e.x = x;
    e.y = y;
    e.object = nullptr;
    e.health = kinds_ != nullptr ? kindOf(*kinds_, kind).health : int16_t{0};
    list.count = static_cast<int16_t>(list.count + 1);
    list.changed = true;

    return list.next;
}

void MapCells::remove(CellList& list, int32_t index)
{
    if (index >= 0 && index < list.capacity)
    {
        CellEntry& e = entry(list, index);

        e.kind = 0;
        e.object = nullptr;
        list.count = static_cast<int16_t>(list.count - 1);
        list.changed = true;
    }
}

void MapCells::addObject(uint16_t kind, const fixed::Vector3i& at, int16_t heading, int32_t groundHeight)
{
    if (static_cast<int16_t>(kind) <= 0 || static_cast<int16_t>(kind) > kLastKind || kinds_ == nullptr)
    {
        return;
    }

    const uint16_t blockZ = data::mapBlockOf(at.z);
    const uint16_t blockX = data::mapBlockOf(at.x);
    const int16_t z = static_cast<int16_t>(x86::sar(x86::sub(at.z, cellCentre(blockZ)), 3));
    const int16_t x = static_cast<int16_t>(x86::sar(x86::sub(at.x, cellCentre(blockX)), 3));
    const int16_t y =
        static_cast<int16_t>(kindOf(*kinds_, kind).height + static_cast<int16_t>(x86::sar(groundHeight, 3)));

    if (CellList* list = cell(blockZ, blockX, true))
    {
        add(*list, kind, z, x, y, heading);
    }
}

void MapCells::applyHit(const fixed::Vector3i& at, int16_t damage, int16_t radius)
{
    if (kinds_ == nullptr)
    {
        return;
    }

    const int16_t zMin = static_cast<int16_t>(x86::sar(x86::sub(at.z, int32_t{radius}), 17));
    const int16_t zMax = static_cast<int16_t>(x86::sar(x86::add(at.z, int32_t{radius}), 17));
    const int16_t xMax = static_cast<int16_t>(x86::sar(x86::add(int32_t{radius}, at.x), 17));

    for (int16_t bx = static_cast<int16_t>(x86::sar(x86::sub(at.x, int32_t{radius}), 17)); bx <= xMax;
         bx = static_cast<int16_t>(bx + 1))
    {
        for (int16_t bz = zMin; bz <= zMax; bz = static_cast<int16_t>(bz + 1))
        {
            CellList* list = cell(static_cast<uint16_t>(bz), static_cast<uint16_t>(bx), false);

            if (list == nullptr || list->capacity <= 0)
            {
                continue;
            }

            const int32_t originZ = cellCentre(static_cast<uint16_t>(bz));
            const int32_t originX = cellCentre(static_cast<uint16_t>(bx));

            for (int32_t index = 0; index < list->capacity; ++index)
            {
                CellEntry& e = entry(*list, index);
                const int16_t kind = static_cast<int16_t>(e.kind);

                if (kind <= 0 || kind > kLastKind)
                {
                    continue;
                }

                const data::ObjectKind& k = kindOf(*kinds_, e.kind);
                const int32_t reach = x86::shl(int32_t{k.radius} + int32_t{radius}, 5);
                const int32_t distance =
                    fixed::approxLength3(x86::sub(x86::sub(at.x, x86::shl(int32_t{e.x}, 3)), originX), 0,
                                         x86::sub(x86::sub(at.z, x86::shl(int32_t{e.z}, 3)), originZ));

                if (distance >= reach || e.health < 0)
                {
                    continue;
                }

                e.health = static_cast<int16_t>(e.health - damage);
                list->changed = true;

                if (e.health > 0)
                {
                    continue;
                }

                const uint16_t wreck = k.wreck;

                e.object = nullptr;

                if (e.kind != wreck)
                {
                    e.kind = wreck;

                    if (wreck == 0)
                    {
                        list->count = static_cast<int16_t>(list->count - 1);
                    }
                }
            }
        }
    }
}

GroundQuery::GroundQuery(MapCells& cells, const data::ObjectKindTable& kinds, const fixed::Vector3i& centre,
                         int32_t radius, uint16_t flags, bool aboveEntry)
    : cells_(cells), kinds_(kinds), flags_(flags), aboveEntry_(aboveEntry)
{
    z_ = centre.z;
    x_ = centre.x;
    zMin_ = static_cast<int16_t>(x86::sar(x86::sub(centre.z, radius), 17));
    y8_ = x86::sar(centre.y, 3);

    const int16_t xMin = static_cast<int16_t>(x86::sar(x86::sub(centre.x, radius), 17));

    radius8_ = x86::sar(radius, 3);
    index_ = -1;
    zMax_ = static_cast<int16_t>(x86::sar(x86::add(centre.z, radius), 17));
    xMax_ = static_cast<int16_t>(x86::sar(x86::add(centre.x, radius), 17));
    bz_ = zMin_;
    bx_ = xMin;
}

bool GroundQuery::next()
{
    ++index_;

    while (bx_ <= xMax_)
    {
        while (bz_ <= zMax_)
        {
            if (CellList* list = cells_.cell(static_cast<uint16_t>(bz_), static_cast<uint16_t>(bx_), false))
            {
                originZ_ = cellCentre(static_cast<uint16_t>(bz_));
                originX_ = cellCentre(static_cast<uint16_t>(bx_));

                const int32_t z8 = x86::sar(x86::sub(z_, originZ_), 3);
                const int32_t x8 = x86::sar(x86::sub(x_, originX_), 3);

                for (; index_ < list->capacity; ++index_)
                {
                    CellEntry& e = cells_.entry(*list, index_);

                    if (e.kind == 0)
                    {
                        continue;
                    }

                    if (flags_ != 0)
                    {
                        // The wanted flags sign-extended against the kind's zero-extended (the original's compare).
                        const int32_t wanted = static_cast<int16_t>(flags_);

                        if ((int32_t{kindOf(kinds_, e.kind).flags} & wanted) != wanted)
                        {
                            continue;
                        }
                    }

                    distance_ = fixed::approxLength3(x86::sub(z8, int32_t{e.z}), x86::sub(x8, int32_t{e.x}),
                                                     aboveEntry_ ? x86::sub(y8_, int32_t{e.y}) : y8_);

                    if (radius8_ <= distance_)
                    {
                        continue;
                    }

                    distance_ = x86::shl(distance_, 3);
                    entry_ = &e;

                    return true;
                }
            }

            index_ = 0;
            bz_ = static_cast<int16_t>(bz_ + 1);
        }

        index_ = 0;
        bx_ = static_cast<int16_t>(bx_ + 1);
        bz_ = zMin_;
    }

    return false;
}

fixed::Vector3i GroundQuery::entryPosition() const
{
    return {x86::add(originX_, x86::shl(int32_t{entry_->x}, 3)), x86::shl(int32_t{entry_->y}, 3),
            x86::add(originZ_, x86::shl(int32_t{entry_->z}, 3))};
}

NearestGround findNearestGround(MapCells& cells, const data::ObjectKindTable& kinds, int32_t z, int32_t x,
                                int32_t radius, uint16_t flags, uint16_t notFlags)
{
    GroundQuery query(cells, kinds, {x, 0, z}, radius, static_cast<uint16_t>(flags & ~kOnGround));
    NearestGround nearest;

    while (query.next())
    {
        if (radius <= query.distance())
        {
            continue;
        }

        GroundObject* object = query.object();

        if ((flags & kOnGround) != 0 && object != nullptr && object->claimEnd != 0)
        {
            continue;
        }

        const uint32_t kind = object != nullptr ? object->kind : query.entry().kind;

        if (notFlags != 0 && (uint32_t{notFlags} & kindOf(kinds, kind).flags) != 0)
        {
            continue;
        }

        radius = query.distance();
        nearest.object = object;
        nearest.entry = &query.entry();
        nearest.cellZ = query.blockZ();
        nearest.cellX = query.blockX();
        nearest.index = query.index();
        nearest.position = query.entryPosition();
    }

    return nearest;
}

} // namespace reborn::sim
