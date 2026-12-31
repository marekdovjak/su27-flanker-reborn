#include "render/classic/SpanCopy.h"

#include "core/Bytes.h"

namespace reborn::render::classic
{

void copySpans(std::span<const data::MirrorSpan> spans, std::span<const uint8_t> from, int32_t fromStride,
               const Target& to, int32_t toTop, int32_t toLeft, const ClipRect& local)
{
    if (spans.empty())
    {
        return;
    }

    const int32_t left = local.x1;
    const int32_t right = local.x2;
    const int32_t bottom = local.y2;
    int32_t row = local.y1;
    const int64_t toStride = to.stride;
    int64_t source = int64_t{fromStride} * row;
    int64_t target = int64_t{toTop} * toStride + toLeft;

    const auto copy = [&](int32_t x1, int32_t x2)
    {
        if (x1 <= x2 && source + x1 >= 0 && source + x2 < static_cast<int64_t>(from.size()) && target + x1 >= 0 &&
            target + x2 < static_cast<int64_t>(to.size))
        {
            core::copyBytes(to.pixels + static_cast<size_t>(target + x1),
                            from.data() + static_cast<size_t>(source + x1), static_cast<size_t>(x2 - x1) + 1);

            return;
        }

        for (int32_t x = x1; x <= x2; ++x)
        {
            const int64_t s = source + x;
            const int64_t t = target + x;

            if (s >= 0 && s < static_cast<int64_t>(from.size()) && t >= 0 && t < static_cast<int64_t>(to.size))
            {
                to.pixels[t] = from[static_cast<size_t>(s)];
            }
        }
    };

    int32_t count = static_cast<int32_t>(spans.size());
    size_t at = 0;

    while (spans[at].y < row)
    {
        if (--count < 1)
        {
            return;
        }

        ++at;
    }

    int32_t next = spans[at].y;

    while (next <= bottom)
    {
        const data::MirrorSpan& span = spans[at];

        if (span.y == row && span.x1 <= right && span.x2 >= left)
        {
            copy(span.x1 <= left ? left : int32_t{span.x1}, span.x2 <= right ? int32_t{span.x2} : right);
        }

        ++at;

        if (--count < 1)
        {
            return;
        }

        next = spans[at].y;

        if (row < next)
        {
            ++row;
            target += toStride;
            source += fromStride;
        }
    }
}

} // namespace reborn::render::classic
