// The map's cells and their objects as the simulation keeps them: each 4 km cell's list of entries (the map's own
// objects as the map file holds them, the mission's ground objects added, the craters), its sub-block read when the
// simulation first needs it; the query of the ground's objects around a point and the nearest one; a hit on the map's
// objects (.claude/docs/sim.md "Ground objects and units", "The mission's targets, hits and craters").
#pragma once

#include "core/Pose.h"
#include "core/Types.h"
#include "data/Map.h"
#include "data/ObjectKinds.h"

#include <array>
#include <cstddef>

namespace reborn::sim
{

class MapFiles;
class GroundObject;

// A cell's object: its place from the cell's centre and its height (world units >> 3), its kind (0: a free entry),
// heading, health and the ground object tied to it (none for the map's own until a query makes one).
struct CellEntry
{
    int16_t z = 0;
    int16_t x = 0;
    int16_t y = 0;
    uint16_t kind = 0;
    int16_t heading = 0;
    int16_t health = 0;
    GroundObject* object = nullptr;
};

// A cell's list: its entries in the pool (`capacity` of them), those in use (`count`), where an add looks first;
// whether the flight changed it (an add, a remove, a hit): the picture draws such a list instead of the map's.
struct CellList
{
    uint32_t first = 0;
    int16_t capacity = 0;
    int16_t count = 0;
    int16_t next = 0;
    bool changed = false;
};

// The world point of a cell's centre (block coordinates z or x): the original's origin of a level-4 block.
constexpr int32_t cellCentre(uint16_t block)
{
    return data::mapBlockCentre(block, data::MapLevel::Cell);
}

class MapCells
{
public:
    // This code's limits: the sub-blocks touched in one flight (the map has 525, an absent one asked for counts too),
    // every cell's entries together (the map: 83,459; a list that grows leaves its old place). A flight low over the
    // whole map reads it all (the player's collision check).
    static constexpr size_t kMaxSubBlocks = 1024;
    static constexpr size_t kMaxEntries = 0x20000;
    static constexpr int16_t kGrowth = 8; // a full list grows by so many free entries

    // A new flight: nothing read. The map's blocks come from `files` (none: every sub-block is absent), the entries
    // kept by the kinds' models and the object detail (data::cellObjectKept).
    void reset(MapFiles* files, const data::ObjectKindTable* kinds, int32_t objectDetail);

    // The list of the cell (block coordinates: a position >> 17), its sub-block read from the map when first asked
    // for (the original's MapBlock_get: whether held or not); null when the map has no such sub-block, unless `hold`:
    // then it is an empty one from now on.
    CellList* cell(uint16_t blockZ, uint16_t blockX, bool hold);

    CellEntry& entry(const CellList& list, int32_t index)
    {
        return entries_[list.first + static_cast<uint32_t>(index)];
    }

    const CellEntry& entry(const CellList& list, int32_t index) const
    {
        return entries_[list.first + static_cast<uint32_t>(index)];
    }

    // The lists the flight changed (CellList::changed), each given to `visit(blockZ, blockX, list)` with its cell's
    // block coordinates: the sub-blocks in the order they were first asked for, a sub-block's cells in their order.
    template <typename Visit>
    void forEachChanged(Visit&& visit) const
    {
        for (size_t b = 0; b < subBlockCount_; ++b)
        {
            const SubBlock& block = subBlocks_[b];

            for (size_t c = 0; c < block.cells.size(); ++c)
            {
                if (block.cells[c].changed)
                {
                    // The cell's index is (x & 3) << 2 | (z & 3) within the sub-block's corner.
                    visit(static_cast<uint16_t>(block.z + (c & 3)), static_cast<uint16_t>(block.x + (c >> 2)),
                          block.cells[c]);
                }
            }
        }
    }

    // CellObjects_add: an entry of `kind` at (z, x, y) facing `heading`, its health the kind's, in the first free
    // entry from the list's `next` on, round; a full list grows by kGrowth. The entry's index; -1 when the pool is full
    // (this code's limit: counted in lost()).
    int32_t add(CellList& list, uint16_t kind, int16_t z, int16_t x, int16_t y, int16_t heading);
    // CellObjects_remove: the entry is free again.
    void remove(CellList& list, int32_t index);

    // MapBlock_addObject: an object of `kind` (1..0x16A, else nothing) into the cell of the point, at the point, its
    // height the kind's above the ground's `groundHeight` (world units) under it; its sub-block held.
    void addObject(uint16_t kind, const core::fixed::Vector3i& at, int16_t heading, int32_t groundHeight);

    // MapHit_apply: every entry of a known kind of the cells within `radius` of the point whose distance across (not
    // up) is below (its kind's radius + `radius`) << 5 and whose health is not below 0 loses `damage`; at 0 or less it
    // is let go by its object and becomes its kind's wreck (0: a free entry).
    void applyHit(const core::fixed::Vector3i& at, int16_t damage, int16_t radius);

    // Entries that found no room in the pool (this code's limit; none in the game's flights).
    uint32_t lost() const
    {
        return lost_;
    }

    // Sub-blocks read (present or absent), entries taken from the pool.
    size_t subBlocks() const
    {
        return subBlockCount_;
    }

    size_t entriesUsed() const
    {
        return used_;
    }

private:
    struct SubBlock
    {
        uint16_t z = 0; // its corner's block coordinates
        uint16_t x = 0;
        bool present = false; // read from the map, or held
        std::array<CellList, data::MapSubBlock::kCells> cells{};
    };

    SubBlock* subBlock(uint16_t cornerZ, uint16_t cornerX);
    void read(SubBlock& block);
    bool reserve(int32_t count, uint32_t& first);

    MapFiles* files_ = nullptr;
    const data::ObjectKindTable* kinds_ = nullptr;
    int32_t objectDetail_ = 3;
    // Both without {}: MSVC takes a gigabyte with it for every file that includes this (build.md "Traps").
    std::array<SubBlock, kMaxSubBlocks> subBlocks_;
    size_t subBlockCount_ = 0;
    std::array<CellEntry, kMaxEntries> entries_;
    uint32_t used_ = 0;
    uint32_t lost_ = 0;
};

// The ground's objects within a radius of a point, cell by cell (GroundQuery_init, GroundQuery_next): the cells of the
// square around it, x outer and z inner, each cell's entries in order; an entry of a kind with all of `flags` (0: any)
// whose distance from the point (each way in 1/8 units, the third term the point's height, not the difference) is
// within the radius; with `aboveEntry` (Correction::HighGround) the third term is the height above the entry. The map's
// sub-blocks are read on the way.
class GroundQuery
{
public:
    GroundQuery(MapCells& cells, const data::ObjectKindTable& kinds, const core::fixed::Vector3i& centre,
                int32_t radius, uint16_t flags, bool aboveEntry = false);

    // The next entry; false after the last. `entry()`, `object()` (its ground object, null for a map's object that
    // has none: the original makes one for the while) and `distance()` (whole units) describe it.
    bool next();

    CellEntry& entry() const
    {
        return *entry_;
    }

    GroundObject* object() const
    {
        return entry_->object;
    }

    int32_t distance() const
    {
        return distance_;
    }

    // The entry's cell (block coordinates) and its place in the cell's list.
    uint16_t blockZ() const
    {
        return static_cast<uint16_t>(bz_);
    }

    uint16_t blockX() const
    {
        return static_cast<uint16_t>(bx_);
    }

    int32_t index() const
    {
        return index_;
    }

    // The entry's world position (as the original makes it for an entry without an object).
    core::fixed::Vector3i entryPosition() const;

private:
    MapCells& cells_;
    const data::ObjectKindTable& kinds_;
    uint16_t flags_ = 0;
    bool aboveEntry_ = false;
    int16_t zMin_ = 0;
    int16_t zMax_ = 0;
    int16_t xMax_ = 0;
    int32_t z_ = 0;
    int32_t x_ = 0;
    int32_t y8_ = 0;
    int32_t radius8_ = 0;
    int16_t bz_ = 0;
    int16_t bx_ = 0;
    int32_t index_ = -1;
    int32_t distance_ = 0;
    int32_t originZ_ = 0; // the cell's centre
    int32_t originX_ = 0;
    CellEntry* entry_ = nullptr;
};

// FindNearestGroundObject's answer: the nearest entry's ground object, or a map's object with none (`entry` set,
// `object` null: what the original makes of it lives only while it is held: heldGroundObject), with the entry's cell,
// its place in the cell's list and its world position.
struct NearestGround
{
    GroundObject* object = nullptr;
    CellEntry* entry = nullptr;
    uint16_t cellZ = 0;
    uint16_t cellX = 0;
    int32_t index = -1;
    core::fixed::Vector3i position{};
};

// The nearest ground object to (z, x) (height 0) within `radius` with the kind flags `flags` (without 0x800), and
// with 0x800 one not claimed; none of the kind's flags `notFlags`. A nearer one only when strictly nearer.
NearestGround findNearestGround(MapCells& cells, const data::ObjectKindTable& kinds, int32_t z, int32_t x,
                                int32_t radius, uint16_t flags, uint16_t notFlags);

} // namespace reborn::sim
