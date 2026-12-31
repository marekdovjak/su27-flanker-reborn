// The original's draw pool and draw list (.claude/docs/render-classic.md "The draw list"): nothing is drawn while a
// scene is walked; each object, tile or cockpit item makes draw items in a pool of bytes and puts each on the list
// with a depth; the list is sorted far to near by the original's own quicksort (so items of equal depth come out in
// its order) and drawn from the farthest. The pool and the list keep the original's limits: an item takes the bytes
// the original's item takes, an item that does not fit or comes after the list's last place is left out.
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <span>

namespace reborn::render::classic
{

inline constexpr int32_t kDrawPoolBytes = 100000; // the pool the original allocates at its start
inline constexpr int32_t kDrawListLength = 2000;  // the entries of the list on DrawScene's stack

// The draw items' kinds (the original's classes of DrawItem) and what each draws.
enum class DrawItemKind : uint8_t
{
    ControlsIndicator, // the stick and the rudder as a cross (option J), in front of everything
    Dots,              // up to 24 dots on the ground: a pixel or a small symbol each
    Polygon,           // a filled polygon (a fill mode, two colours, a pattern), then its outline
    Points,            // a symbol at each point, or markers
    Image,             // a picture (the sun)
    Glyph,             // a far object: one glyph in a colour
    Pixel,             // a farther object: one pixel
    Model,             // a near object: its model drawn through its pose in camera space
    Smoke,             // a puff of smoke: a polygon scaled by its size
};

// The bytes an item takes in the pool (the original's item sizes): a polygon's and the points' grow with their
// points (a polygon's with its extra bytes per point), a model's with its state words.
int32_t drawItemBytes(DrawItemKind kind, int16_t count = 0, uint8_t extraPerPoint = 0);

// The pool's two counters (DrawPool_begin, _alloc, _commit, _end): an item is allocated where the free bytes start
// when more bytes are free than it asks (never exactly the rest), and takes its bytes when it is put on the list.
class DrawPool
{
public:
    void begin(int32_t bytes = kDrawPoolBytes)
    {
        next_ = 0;
        left_ = static_cast<uint32_t>(bytes);
    }

    void end()
    {
        next_ = 0;
        left_ = 0;
    }

    // Where an item of this many bytes starts (its offset in the pool), or nothing (unsigned compare).
    std::optional<uint32_t> allocate(uint32_t bytes) const
    {
        if (left_ > bytes)
        {
            return next_;
        }

        return std::nullopt;
    }

    void commit(uint32_t bytes)
    {
        next_ += bytes;
        left_ -= bytes;
    }

    uint32_t next() const
    {
        return next_;
    }

    uint32_t left() const
    {
        return left_;
    }

private:
    uint32_t next_ = 0;
    uint32_t left_ = 0;
};

// An entry of the list: the item (its number among the items put on the list) and its depth.
struct DrawEntry
{
    uint32_t item;
    int32_t depth;
};

// How a sort went.
enum class SortResult : uint8_t
{
    Sorted,
    Endless, // a part divides into itself: the original recurses until its stack is gone; left as it lies
};

// DrawList_sort: the original's quicksort, the largest depth first. Its pivot is the middle entry's depth cut to 16
// bits and sign-extended (the original's slip, kept), so with depths beyond 16 bits a scan can run past its part of
// the list (the original reads on through what lies beyond; here it stops at the part's end) and then the part
// divides into itself for ever. The original recurses into the left part, then the right one, and the two can share an
// entry, so their order counts: here the parts wait in `pending` (as many places as the list has entries is enough).
struct DrawRange
{
    int32_t first;
    int32_t last;
};

SortResult sortDrawList(std::span<DrawEntry> list, int32_t first, int32_t last, std::span<DrawRange> pending);

// The list of one scene: Camera_addDrawItem's limits, the sort, the order of drawing.
class DrawList
{
public:
    void begin()
    {
        count_ = 0;
        pool_.begin();
    }

    // DrawPool_alloc: where an item of the kind would start, nothing when the pool is full.
    std::optional<uint32_t> allocate(int32_t bytes) const
    {
        return pool_.allocate(static_cast<uint32_t>(bytes));
    }

    // Camera_addDrawItem: an item of so many bytes put on the list at its depth (its bytes taken from the pool), or
    // left out when the list is full (nothing taken). Returns the item's number, nothing when left out.
    std::optional<uint32_t> add(int32_t bytes, int32_t depth)
    {
        if (count_ >= kDrawListLength)
        {
            return std::nullopt;
        }

        pool_.commit(static_cast<uint32_t>(bytes));

        const uint32_t item = static_cast<uint32_t>(count_);

        entries_[static_cast<size_t>(count_)] = {item, depth};
        ++count_;

        return item;
    }

    // Sorted far to near (DrawScene's sort of the whole list).
    SortResult sort()
    {
        if (count_ <= 0)
        {
            return SortResult::Sorted;
        }

        return sortDrawList(std::span<DrawEntry>(entries_.data(), static_cast<size_t>(count_)), 0, count_ - 1,
                            pending_);
    }

    // The entries in the order they are drawn (after sort(): the farthest first).
    std::span<const DrawEntry> entries() const
    {
        return {entries_.data(), static_cast<size_t>(count_)};
    }

    void end()
    {
        pool_.end();
    }

    int32_t count() const
    {
        return count_;
    }

    const DrawPool& pool() const
    {
        return pool_;
    }

private:
    DrawPool pool_;
    std::array<DrawEntry, kDrawListLength> entries_{};
    std::array<DrawRange, kDrawListLength> pending_{};
    int32_t count_ = 0;
};

} // namespace reborn::render::classic
