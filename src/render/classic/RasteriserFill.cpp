// The polygon's fill: its edges, its rows and its spans in the six fill modes (.claude/docs/render-classic.md "The
// polygon").
#include "render/classic/Rasteriser.h"

#include "core/Bytes.h"
#include "render/classic/RasteriserMath.h"

namespace reborn::render::classic
{

namespace
{
bool usesPattern(uint8_t routines)
{
    return routines == 1 || routines == 2 || routines == 4 || routines == 5;
}
} // namespace

void Rasteriser::chooseFillRoutines()
{
    const uint16_t mode = static_cast<uint16_t>((fillMode_ & 7) | 0x200);

    if (mode == chosenFillMode_)
    {
        return;
    }

    const uint8_t low = static_cast<uint8_t>(fillMode_ & 7);

    fillRoutines_ = low <= 5 ? low : uint8_t{0};
    chosenFillMode_ = mode;
    fillMode_ = mode;
}

void Rasteriser::beginRows(int16_t y)
{
    row_ = y;
    rowOffset_ = int64_t{target_.stride} * static_cast<uint16_t>(y);

    const uint8_t colour = colour_;
    const uint8_t colour2 = colour2_;

    switch (fillRoutines_)
    {
    case 1:
    case 2:
        // Each row's 4 pixels from the low 4 bits of a pattern byte: the colours, and where a bit is clear the
        // second colour (mode 1) or the pixel kept (mode 2: a mask).
        for (size_t r = 0; r < 4; ++r)
        {
            uint32_t colours = 0;
            uint32_t masks = 0;

            for (uint32_t bit = 0; bit < 4; ++bit)
            {
                const bool set = ((pattern_[r] >> bit) & 1) != 0;
                const uint8_t value = set ? colour : (fillRoutines_ == 1 ? colour2 : uint8_t{0});

                colours |= uint32_t{value} << (bit * 8);
                masks |= uint32_t{set ? uint8_t{0} : uint8_t{0xFF}} << (bit * 8);
            }

            pattern4Colours_[r] = colours;
            pattern4Masks_[r] = masks;
        }

        break;

    case 4:
        for (size_t r = 0; r < 8; ++r)
        {
            for (size_t bit = 0; bit < 8; ++bit)
            {
                pattern8_[r * 8 + bit] = ((pattern_[r] >> bit) & 1) != 0 ? colour : colour2;
            }
        }

        break;

    case 5:
        for (size_t r = 0; r < 8; ++r)
        {
            for (size_t bit = 0; bit < 8; ++bit)
            {
                const bool set = ((pattern_[r] >> bit) & 1) != 0;

                pattern8_[r * 8 + bit] = set ? colour : uint8_t{0};
                pattern8_[64 + r * 8 + bit] = set ? uint8_t{0} : uint8_t{0xFF};
            }
        }

        break;

    default:
        break;
    }
}

void Rasteriser::nextRow()
{
    rowOffset_ += static_cast<int16_t>(target_.stride);
    row_ = add16(row_, 1);
}

bool Rasteriser::span(int16_t x1, int16_t x2)
{
    const int32_t count = int32_t{sub16(x2, x1)} + 1;
    const int64_t offset = rowOffset_ + x1;

    if (count < 0 || (count == 0 && fillRoutines_ != 0))
    {
        // The original's loop counts 2^32 pixels (a solid span of 0 pixels draws none).
        report(Anomaly::SpanReversed);

        return false;
    }

    switch (fillRoutines_)
    {
    case 0:
        fillBytes(offset, count, colour_);
        break;

    case 1:
    case 2:
    {
        // The columns follow the address (the target starts on 4 bytes); the rows the target's row.
        const uint32_t colours = pattern4Colours_[static_cast<uint16_t>(row_) & 3];
        const uint32_t masks = fillRoutines_ == 1 ? 0u : pattern4Masks_[static_cast<uint16_t>(row_) & 3];
        const Within within = pixelsWithin(offset, count);
        uint8_t* const pixels = target_.pixels;

        const auto one = [&](uint32_t at)
        {
            const uint32_t shift = (at & 3) * 8;

            pixels[at] = static_cast<uint8_t>((pixels[at] & (masks >> shift)) | (colours >> shift));
        };

        uint32_t at = within.first;

        if (core::onWord(pixels))
        {
            // Four pixels at once from the first that lies on 4 bytes.
            for (; at < within.end && (at & 3) != 0; ++at)
            {
                one(at);
            }

            if (masks == 0)
            {
                for (; within.end - at >= 4; at += 4)
                {
                    core::putWord(pixels + at, colours);
                }
            }
            else
            {
                for (; within.end - at >= 4; at += 4)
                {
                    core::putWord(pixels + at, (core::wordAt(pixels + at) & masks) | colours);
                }
            }
        }

        for (; at < within.end; ++at)
        {
            one(at);
        }

        break;
    }

    case 3:
    {
        const Within within = pixelsWithin(offset, count);
        uint8_t* const pixels = target_.pixels;
        const uint8_t from = colour2_;
        const uint8_t to = colour_;

        for (uint32_t at = within.first; at < within.end; ++at)
        {
            if (pixels[at] == from)
            {
                pixels[at] = to;
            }
        }

        break;
    }

    case 4:
    {
        // The columns follow x. Above 8 pixels the original aligns its stores to the address and reads 2 or 4 bytes
        // of the row at once, past the row's end into the next row (the last row into the masks after the table).
        const uint8_t* row = &pattern8_[(static_cast<uint16_t>(row_) & 7) * 8];
        uint32_t column = static_cast<uint16_t>(x1) & 7;

        if (count <= 8)
        {
            for (int32_t i = 0; i < count; ++i)
            {
                put(offset + i, row[column]);
                column = (column + 1) & 7;
            }

            break;
        }

        int64_t at = offset;
        int32_t left = count;

        if ((at & 1) != 0)
        {
            put(at, row[column]);
            ++at;
            column = (column + 1) & 7;
            --left;
        }

        if ((at & 2) != 0)
        {
            put(at, row[column]);
            put(at + 1, row[column + 1]);
            at += 2;
            column = (column + 2) & 7;
            left -= 2;
        }

        for (uint32_t words = static_cast<uint32_t>(left) >> 2; words > 0; --words)
        {
            for (uint32_t k = 0; k < 4; ++k)
            {
                put(at + k, row[column + k]);
            }

            at += 4;
            column = (column + 4) & 7;
        }

        if ((left & 2) != 0)
        {
            put(at, row[column]);
            put(at + 1, row[column + 1]);
            at += 2;
            column = (column + 2) & 7;
        }

        if ((left & 1) != 0)
        {
            put(at, row[column]);
        }

        break;
    }

    case 5:
    {
        const size_t row = (static_cast<uint16_t>(row_) & 7) * 8;
        const Within within = pixelsWithin(offset, count);
        uint32_t column = (static_cast<uint16_t>(x1) + static_cast<uint32_t>(int64_t{within.first} - offset)) & 7;
        uint8_t* const pixels = target_.pixels;
        const uint8_t* const colours = &pattern8_[row];
        const uint8_t* const masks = &pattern8_[64 + row];

        for (uint32_t at = within.first; at < within.end; ++at)
        {
            pixels[at] = static_cast<uint8_t>((pixels[at] & masks[column]) | colours[column]);
            column = (column + 1) & 7;
        }

        break;
    }

    default:
        break;
    }

    return true;
}

void Rasteriser::polygon(int32_t count, std::span<const Corner> corners)
{
    chooseFillRoutines();

    const int16_t n = static_cast<int16_t>(count);

    if (n <= 1 || corners.data() == nullptr)
    {
        return;
    }

    if (n > kMaxCorners || static_cast<size_t>(n) > corners.size())
    {
        report(Anomaly::PolygonCorners);
        return;
    }

    int16_t minX = add16(corners[0].x, centreX_);
    int16_t maxX = minX;
    int16_t minY = add16(corners[0].y, centreY_);
    int16_t maxY = minY;
    int32_t edgeCount = 0;
    int32_t previous = n - 1;

    for (int32_t i = 0; i < n; ++i)
    {
        const int16_t ax = add16(corners[i].x, centreX_);

        if (ax < minX)
        {
            minX = ax;
        }
        else if (ax > maxX)
        {
            maxX = ax;
        }

        const int16_t ay = add16(corners[i].y, centreY_);

        if (ay < minY)
        {
            minY = ay;
        }
        else if (ay > maxY)
        {
            maxY = ay;
        }

        const int16_t bx = add16(corners[previous].x, centreX_);
        const int16_t by = add16(corners[previous].y, centreY_);

        previous = i;

        if (by == ay)
        {
            continue; // a row: no edge
        }

        const bool currentOnTop = by > ay;
        const int16_t topX = currentOnTop ? ax : bx;
        const int16_t topY = currentOnTop ? ay : by;
        const int16_t bottomX = currentOnTop ? bx : ax;
        const int16_t bottomY = currentOnTop ? by : ay;

        if (bottomY < clip_.y1 || topY > clip_.y2)
        {
            continue;
        }

        Edge& edge = edges_[edgeCount];

        edge.x = topX;
        edge.top = topY;
        edge.bottom = bottomY;
        edge.dy = sub16(bottomY, topY);

        const int16_t dx = sub16(bottomX, topX);

        if (bottomX >= topX)
        {
            edge.direction = 1;
            edge.dx = dx;
        }
        else
        {
            edge.direction = -1;
            edge.dx = neg16(dx);
        }

        edge.whole = 0;
        edge.error = 0;

        if (edge.dx >= edge.dy)
        {
            // Flatter than 45 degrees: whole steps a row, (|dx| + 1) / dy - 1 of them.
            const auto division = core::x86::idiv(int32_t{add16(edge.dx, 1)}, edge.dy);

            if (division.faulted())
            {
                report(Anomaly::DivisionFault);
                return;
            }

            const int16_t whole = sub16(division.quotient, 1);

            edge.dx = sub16(edge.dx, mul16(whole, edge.dy));
            edge.whole = mul16(edge.direction, whole);
        }

        if (clip_.y1 > edge.top)
        {
            // Moved down to the clip rectangle's top. The original adds a step and sets the error only when the
            // division leaves no remainder (render-classic.md "The polygon").
            const int16_t rows = sub16(clip_.y1, edge.top);

            edge.top = add16(edge.top, rows);

            if (edge.dx != 0)
            {
                const auto division = core::x86::idiv(int32_t{edge.dx} * int32_t{rows}, edge.dy);

                if (division.faulted())
                {
                    report(Anomaly::DivisionFault);
                    return;
                }

                int16_t moved = division.quotient;

                if (division.remainder == 0)
                {
                    moved = add16(moved, 1);
                    edge.error = edge.dy;
                }

                int16_t shift = mul16(edge.whole, rows);

                shift = edge.direction > 0 ? add16(shift, moved) : sub16(shift, moved);
                edge.x = add16(edge.x, shift);
            }
        }

        list_[edgeCount] = static_cast<int16_t>(edgeCount);
        ++edgeCount;
    }

    if (edgeCount <= 1)
    {
        return;
    }

    fillEdges(edgeCount, minX, maxX, minY, maxY);
}

bool Rasteriser::fillEdges(int32_t edgeCount, int16_t minX, int16_t maxX, int16_t minY, int16_t maxY)
{
    // Which sides cut the spans: 2 the left, 1 the right.
    int16_t sides = 0;

    if (minX > clip_.x2)
    {
        return true;
    }

    if (minX < clip_.x1)
    {
        sides |= 2;
    }

    if (maxX < clip_.x1)
    {
        return true;
    }

    if (maxX > clip_.x2)
    {
        sides |= 1;
    }

    if (minY > clip_.y2)
    {
        return true;
    }

    if (minY < clip_.y1)
    {
        minY = clip_.y1;
    }

    if (maxY < clip_.y1)
    {
        return true;
    }

    if (maxY > clip_.y2)
    {
        maxY = clip_.y2;
    }

    // By the top row, then x, keeping the order of equal ones (the original's exchange sort).
    for (int32_t i = 1; i < edgeCount; ++i)
    {
        const int16_t moving = list_[i];
        int32_t j = i;

        while (j > 0)
        {
            const Edge& before = edges_[list_[j - 1]];
            const Edge& edge = edges_[moving];

            if (before.top > edge.top || (before.top == edge.top && before.x > edge.x))
            {
                list_[j] = list_[j - 1];
                --j;
            }
            else
            {
                break;
            }
        }

        list_[j] = moving;
    }

    if (usesPattern(fillRoutines_) && pattern_ == nullptr)
    {
        report(Anomaly::ReadPastData);
        return false;
    }

    beginRows(minY);

    int16_t y = minY;

    // The edges that start on the first row, and the rows until one of them ends or the next starts.
    int32_t pending = 0;
    int16_t last = maxY;

    for (;;)
    {
        const Edge& edge = edges_[list_[pending]];

        if (y != edge.top)
        {
            if (last > edge.top)
            {
                last = edge.top;
            }

            break;
        }

        ++pending;

        if (last > edge.bottom)
        {
            last = edge.bottom;
        }

        if (pending == edgeCount)
        {
            break;
        }
    }

    int32_t active = pending;
    int16_t rows = add16(sub16(last, y), 1);

    for (int32_t guard = 0;; ++guard)
    {
        if (guard > 0x30000)
        {
            report(Anomaly::PolygonEdges);
            return false;
        }

        // The row's spans, a pair of edges each (the original draws one pair even with fewer than two active).
        int32_t pairs = static_cast<uint16_t>(active) >> 1;
        int32_t next = 0;
        int16_t ax = 0;
        int16_t bx = 0;

        const auto takePair = [&]() -> bool
        {
            if (next + 1 >= edgeCount)
            {
                report(Anomaly::PolygonEdges);
                return false;
            }

            ax = edges_[list_[next]].x;
            bx = edges_[list_[next + 1]].x;
            next += 2;

            return true;
        };

        if (sides >= 2)
        {
            // Left of the clip rectangle: skipped, or cut; the rest only cut on the right.
            for (;;)
            {
                if (!takePair())
                {
                    return false;
                }

                if (bx < clip_.x1)
                {
                    if (--pairs > 0)
                    {
                        continue;
                    }

                    pairs = 0;

                    break;
                }

                if (ax < clip_.x1)
                {
                    ax = clip_.x1;
                }

                if (ax > clip_.x2)
                {
                    pairs = 0;
                    break;
                }

                if (bx > clip_.x2)
                {
                    bx = clip_.x2;
                }

                if (!span(ax, bx))
                {
                    return false;
                }

                --pairs;

                break;
            }

            if (pairs > 0)
            {
                while (pairs > 0)
                {
                    if (!takePair())
                    {
                        return false;
                    }

                    if (ax > clip_.x2)
                    {
                        break;
                    }

                    if (bx > clip_.x2)
                    {
                        bx = clip_.x2;
                    }

                    if (!span(ax, bx))
                    {
                        return false;
                    }

                    --pairs;
                }
            }
        }
        else if (sides == 1)
        {
            do
            {
                if (!takePair())
                {
                    return false;
                }

                if (ax > clip_.x2)
                {
                    break;
                }

                if (bx > clip_.x2)
                {
                    bx = clip_.x2;
                }

                if (!span(ax, bx))
                {
                    return false;
                }
            } while (--pairs > 0);
        }
        else
        {
            do
            {
                if (!takePair())
                {
                    return false;
                }

                if (!span(ax, bx))
                {
                    return false;
                }
            } while (--pairs > 0);
        }

        const int32_t rowsLeft = int32_t{rows} - 1;

        rows = static_cast<int16_t>(rowsLeft);

        if (rowsLeft <= 0)
        {
            if (!(y < maxY))
            {
                return true;
            }

            // The edges that ended on this row out, those that start on it in; the rows until the next event.
            int32_t kept = 0;

            for (int32_t i = 0; i < active; ++i)
            {
                if (y < edges_[list_[i]].bottom)
                {
                    list_[kept++] = list_[i];
                }
            }

            last = maxY;

            while (pending < edgeCount)
            {
                const Edge& edge = edges_[list_[pending]];

                if (y != edge.top)
                {
                    last = edge.top;
                    break;
                }

                list_[kept++] = list_[pending++];
            }

            active = kept;

            if (active == 0)
            {
                report(Anomaly::PolygonEdges);
                return false;
            }

            for (int32_t i = 0; i < active; ++i)
            {
                if (last > edges_[list_[i]].bottom)
                {
                    last = edges_[list_[i]].bottom;
                }
            }

            rows = sub16(last, y);
        }

        // Every active edge a row down: its whole step, then single steps while the error is below 0.
        if (active == 0)
        {
            report(Anomaly::PolygonEdges);
            return false;
        }

        for (int32_t i = 0; i < active; ++i)
        {
            Edge& edge = edges_[list_[i]];
            int16_t x = add16(edge.x, edge.whole);
            int32_t error = int32_t{edge.error} - edge.dx;
            int16_t errorWord = static_cast<int16_t>(error);

            if (error < 0)
            {
                if (edge.dy <= 0)
                {
                    report(Anomaly::PolygonEdges);
                    return false;
                }

                do
                {
                    x = add16(x, edge.direction);
                    error = int32_t{errorWord} + edge.dy;
                    errorWord = static_cast<int16_t>(error);
                } while (error < 0);
            }

            edge.x = x;
            edge.error = errorWord;
        }

        y = add16(y, 1);
        nextRow();

        if (active - 1 <= 0)
        {
            return true;
        }

        // By x, keeping the order of equal ones.
        for (int32_t i = 1; i < active; ++i)
        {
            const int16_t moving = list_[i];
            int32_t j = i;

            while (j > 0 && edges_[list_[j - 1]].x > edges_[moving].x)
            {
                list_[j] = list_[j - 1];
                --j;
            }

            list_[j] = moving;
        }
    }
}

} // namespace reborn::render::classic
