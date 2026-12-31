// render/classic's draw pool and list (src/render/classic/DrawList.h): the items' sizes, the limits, the sort and its
// order of equal depths; every platform. Against the original's own: tests/unit/fsimcode/PipelineOriginalTests.cpp.
#include "render/classic/DrawList.h"

#include "unit/Test.h"

#include <array>
#include <cstdint>

using namespace reborn::render::classic;

TEST_CASE("draw list: the items' bytes and the pool")
{
    CHECK(drawItemBytes(DrawItemKind::Polygon, 4) == 4 * 4 + 0xD);
    CHECK(drawItemBytes(DrawItemKind::Polygon, 4, 1) == 4 * 5 + 0xD);
    CHECK(drawItemBytes(DrawItemKind::Points, 3) == 3 * 4 + 0xB);
    CHECK(drawItemBytes(DrawItemKind::Model, 0x1C) == 0x1C * 2 + 0x2A);
    CHECK(drawItemBytes(DrawItemKind::Pixel) == 9);
    CHECK(drawItemBytes(DrawItemKind::Dots) == 0x96);

    DrawPool pool;

    pool.begin(100);
    CHECK(pool.allocate(99).has_value());
    CHECK_FALSE(pool.allocate(100).has_value()); // never exactly the rest
    pool.commit(60);
    CHECK(pool.next() == 60);
    CHECK(pool.left() == 40);
    CHECK_FALSE(pool.allocate(40).has_value());
    pool.end();
    CHECK(pool.left() == 0);
}

TEST_CASE("draw list: its length, the sort far to near")
{
    DrawList list;

    list.begin();

    for (int32_t i = 0; i < kDrawListLength; ++i)
    {
        CHECK(list.add(9, i).has_value());
    }

    CHECK_FALSE(list.add(9, 0).has_value());
    CHECK(list.count() == kDrawListLength);
    CHECK(list.pool().next() == static_cast<uint32_t>(9 * kDrawListLength));

    // Equal depths come out in the order the original's quicksort leaves them.
    list.begin();

    for (const int32_t depth : {5, 1, 5, 3, 9})
    {
        list.add(4, depth);
    }

    CHECK(list.sort() == SortResult::Sorted);

    const std::array<uint32_t, 5> order = {4, 2, 0, 3, 1};

    for (size_t i = 0; i < order.size(); ++i)
    {
        CHECK(list.entries()[i].item == order[i]);
    }

    // Depths beyond 16 bits: the cut pivot lets a scan run past its part, which then divides into itself.
    std::array<DrawRange, 3> pending{};
    std::array<DrawEntry, 3> cut = {{{0, 0x10000}, {1, 5}, {2, -0x10000}}};

    CHECK(sortDrawList(cut, 0, 2, pending) == SortResult::Sorted);

    std::array<DrawEntry, 2> wide = {{{0, 0x10000}, {1, 0x10000}}};

    CHECK(sortDrawList(wide, 0, 1, pending) == SortResult::Endless);
}
