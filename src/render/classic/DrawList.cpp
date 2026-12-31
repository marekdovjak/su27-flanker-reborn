#include "render/classic/DrawList.h"

#include "core/X86.h"

#include <utility>

namespace reborn::render::classic
{

namespace x86 = core::x86;

int32_t drawItemBytes(DrawItemKind kind, int16_t count, uint8_t extraPerPoint)
{
    switch (kind)
    {
    case DrawItemKind::ControlsIndicator:
        return 4;
    case DrawItemKind::Dots:
        return 0x96;
    case DrawItemKind::Polygon:
        return x86::add(x86::mul(int32_t{extraPerPoint} + 4, int32_t{count}), int32_t{0xD});
    case DrawItemKind::Points:
        return x86::add(x86::mul(int32_t{count}, int32_t{4}), int32_t{0xB});
    case DrawItemKind::Image:
        return 0xC;
    case DrawItemKind::Glyph:
        return 0xD;
    case DrawItemKind::Pixel:
        return 9;
    case DrawItemKind::Model:
        return x86::add(x86::mul(int32_t{count}, int32_t{2}), int32_t{0x2A});
    case DrawItemKind::Smoke:
        return 0xE;
    }

    return 0;
}

SortResult sortDrawList(std::span<DrawEntry> list, int32_t first, int32_t last, std::span<DrawRange> pending)
{
    // The original's recursion as a loop: the left part next, the right one waiting until all of the left is done.
    size_t waiting = 0;
    const auto depth = [&list](int32_t i) { return list[static_cast<size_t>(i)].depth; };

    for (;;)
    {
        int32_t i = first;
        int32_t j = last;
        const int32_t pivot = static_cast<int16_t>(depth(x86::sar(x86::add(first, last) & ~int32_t{1}, 1)));

        do
        {
            while (depth(i) > pivot)
            {
                if (++i > last)
                {
                    break;
                }
            }

            while (depth(j) < pivot)
            {
                if (--j < first)
                {
                    break;
                }
            }

            if (!(j < i))
            {
                std::swap(list[static_cast<size_t>(i)], list[static_cast<size_t>(j)]);
                ++i;
                --j;
            }
        } while (j > i);

        const bool left = first < j;
        const bool right = i < last;

        // A scan that ran past its part leaves the part whole on one side: the original divides it again, for ever.
        if ((left && j == last) || (right && i == first))
        {
            return SortResult::Endless;
        }

        if (right)
        {
            if (waiting >= pending.size())
            {
                return SortResult::Endless;
            }

            pending[waiting++] = {i, last};
        }

        if (left)
        {
            last = j;
            continue;
        }

        if (waiting == 0)
        {
            return SortResult::Sorted;
        }

        --waiting;
        first = pending[waiting].first;
        last = pending[waiting].last;
    }
}

} // namespace reborn::render::classic
