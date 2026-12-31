// The rasteriser's state, the pixels, the lines and the clip rectangle (.claude/docs/render-classic.md "The
// rasteriser"). The polygon's fill is in RasteriserFill.cpp, the symbols, the text and the pictures in
// RasteriserBlit.cpp.
#include "render/classic/Rasteriser.h"

#include "core/Bytes.h"
#include "render/classic/RasteriserMath.h"

namespace reborn::render::classic
{

namespace
{
constexpr std::array<std::string_view, static_cast<size_t>(Anomaly::Count)> kAnomalyText = {
    "classic renderer: a primitive dropped where the original's division faults",
    "classic renderer: a polygon dropped: more corners than the rasteriser takes, or fewer given than counted",
    "classic renderer: a polygon stopped where the original runs off its edge list",
    "classic renderer: a polygon stopped at a span the original would fill for 2^32 pixels",
    "classic renderer: a line dropped whose clip the original never ends",
    "classic renderer: a line dropped whose row's length wraps 16 bits",
    "classic renderer: a primitive cut where it reads past the bytes given",
};
} // namespace

void Rasteriser::report(Anomaly kind)
{
    uint32_t& count = anomalyCounts_[static_cast<size_t>(kind)];

    if (count == 0 && log_ != nullptr)
    {
        log_(logContext_, kAnomalyText[static_cast<size_t>(kind)]);
    }

    if (count != 0xFFFFFFFFu)
    {
        ++count;
    }
}

void Rasteriser::fillBytes(int64_t offset, int32_t count, uint8_t value)
{
    int64_t first = offset;
    int64_t end = offset + count;

    if (first < 0)
    {
        first = 0;
    }

    if (end > static_cast<int64_t>(target_.size))
    {
        end = target_.size;
    }

    if (first < end)
    {
        core::setBytes(target_.pixels + static_cast<size_t>(first), value, static_cast<size_t>(end - first));
    }
}

bool Rasteriser::narrowClipRect(int32_t x1, int32_t y1, int32_t x2, int32_t y2)
{
    const int16_t left = add16(x1, centreX_);
    const int16_t right = add16(x2, centreX_);
    const int16_t top = add16(y1, centreY_);
    const int16_t bottom = add16(y2, centreY_);

    if (left > clip_.x1)
    {
        clip_.x1 = left;
    }

    if (right < clip_.x2)
    {
        clip_.x2 = right;
    }

    if (top > clip_.y1)
    {
        clip_.y1 = top;
    }

    if (bottom < clip_.y2)
    {
        clip_.y2 = bottom;
    }

    return clip_.x1 <= clip_.x2 && clip_.y1 <= clip_.y2;
}

void Rasteriser::pixel(int32_t x, int32_t y, uint8_t colour)
{
    const int16_t px = add16(x, centreX_);

    if (px < clip_.x1 || px > clip_.x2)
    {
        return;
    }

    const int16_t py = add16(y, centreY_);

    if (py < clip_.y1 || py > clip_.y2)
    {
        return;
    }

    // Both halves unsigned: a clip rectangle left of or above the target's start writes far past it.
    put(int64_t{target_.stride} * static_cast<uint16_t>(py) + static_cast<uint16_t>(px), colour);
}

uint32_t Rasteriser::readPixel(int32_t x, int32_t y) const
{
    const int16_t px = add16(x, centreX_);
    const uint32_t outside = (static_cast<uint32_t>(x) & 0xFFFF0000u) | static_cast<uint16_t>(px);

    if (px < clip_.x1 || px > clip_.x2)
    {
        return outside;
    }

    const int16_t py = add16(y, centreY_);

    if (py < clip_.y1 || py > clip_.y2)
    {
        return outside;
    }

    return get(int64_t{target_.stride} * static_cast<uint16_t>(py) + static_cast<uint16_t>(px));
}

void Rasteriser::line(int32_t x1, int32_t y1, int32_t x2, int32_t y2)
{
    int16_t ax = static_cast<int16_t>(x1);
    int16_t ay = static_cast<int16_t>(y1);
    int16_t bx = static_cast<int16_t>(x2);
    const int16_t by = static_cast<int16_t>(y2);
    const uint8_t colour = colour_;
    const int64_t stride = target_.stride;

    if (by == ay)
    {
        // A row, left to right; its length in 16 bits.
        int16_t length = sub16(bx, ax);

        if (bx < ax)
        {
            ax = add16(ax, length);
            length = neg16(length);
        }

        const int32_t count = int32_t{length} + 1;

        if (count < 0)
        {
            report(Anomaly::LineReversed);
            return;
        }

        fillBytes(stride * static_cast<uint16_t>(ay) + ax, count, colour);

        return;
    }

    // From the upper end down.
    int16_t dy = sub16(by, ay);

    if (!(by > ay))
    {
        ay = add16(ay, dy);
        dy = neg16(dy);

        const int16_t swap = ax;

        ax = bx;
        bx = swap;
    }

    const int16_t strideWord = static_cast<int16_t>(target_.stride);
    int32_t step = strideWord;
    int16_t dx = 0;

    if (bx > ax)
    {
        dx = sub16(bx, ax);
        step += 1;
    }
    else if (bx < ax)
    {
        dx = neg16(sub16(bx, ax));
        step -= 1;
    }
    else
    {
        dx = dy;
    }

    int64_t offset = stride * static_cast<uint16_t>(ay) + ax;
    const int16_t stepWord = static_cast<int16_t>(step);

    if (dx == dy)
    {
        // Diagonal or vertical: a pixel a row.
        const int32_t count = int32_t{dy} + 1;

        if (count <= 0)
        {
            report(Anomaly::LineReversed);
            return;
        }

        for (int32_t i = 0; i < count; ++i)
        {
            put(offset, colour);
            offset += step;
        }

        return;
    }

    if (dx < dy)
    {
        // Steep: a row each pixel, a column when the error runs out. The count in 16 bits.
        const uint32_t count = static_cast<uint16_t>(add16(dy, 1));

        if (count == 0)
        {
            report(Anomaly::LineReversed);
            return;
        }

        const int32_t sideways = stepWord > strideWord ? 1 : -1;
        int16_t error = static_cast<int16_t>(static_cast<uint16_t>(dy) >> 1);

        put(offset, colour);

        for (uint32_t i = 1; i < count; ++i)
        {
            offset += strideWord;

            const int32_t next = int32_t{error} - dx;

            error = static_cast<int16_t>(next);

            if (next < 0)
            {
                error = add16(error, dy);
                offset += sideways;
            }

            put(offset, colour);
        }

        return;
    }

    // Flat: a column each pixel, a row when the error runs out.
    const uint32_t count = uint32_t{static_cast<uint16_t>(dx)} + 1;
    const int32_t sideways = stepWord < strideWord ? -1 : 1;
    int16_t error = static_cast<int16_t>(static_cast<uint16_t>(dx) >> 1);

    put(offset, colour);

    for (uint32_t i = 1; i < count; ++i)
    {
        offset += sideways;

        const int32_t next = int32_t{error} - dy;

        error = static_cast<int16_t>(next);

        if (next < 0)
        {
            error = add16(error, dx);
            offset += strideWord;
        }

        put(offset, colour);
    }
}

uint8_t Rasteriser::outcode(int16_t x, int16_t y) const
{
    uint8_t code = 0;

    if (x < clip_.x1)
    {
        code |= 1;
    }
    else if (x > clip_.x2)
    {
        code |= 2;
    }

    if (y < clip_.y1)
    {
        code |= 4;
    }
    else if (y > clip_.y2)
    {
        code |= 8;
    }

    return code;
}

void Rasteriser::lineClipped(int32_t x1, int32_t y1, int32_t x2, int32_t y2)
{
    int16_t ax = add16(x1, centreX_);
    int16_t ay = add16(y1, centreY_);
    int16_t bx = add16(x2, centreX_);
    int16_t by = add16(y2, centreY_);
    uint8_t codeB = outcode(bx, by);

    for (int32_t round = 0;; ++round)
    {
        uint8_t codeA = outcode(ax, ay);

        if ((codeA | codeB) == 0)
        {
            line(ax, ay, bx, by);
            return;
        }

        if ((codeA & codeB) != 0)
        {
            return;
        }

        if (round == kMaxClipRounds)
        {
            report(Anomaly::LineEndless);
            return;
        }

        if (codeA == 0)
        {
            // The end outside is clipped, the other kept.
            int16_t swap = ax;

            ax = bx;
            bx = swap;
            swap = ay;
            ay = by;
            by = swap;

            const uint8_t code = codeA;

            codeA = codeB;
            codeB = code;
        }

        if ((codeA & 3) != 0)
        {
            const int16_t side = (codeA & 1) != 0 ? clip_.x1 : clip_.x2;
            const int32_t product = int32_t{sub16(side, bx)} * int32_t{sub16(ay, by)};
            const auto division = core::x86::idiv(product, sub16(ax, bx));

            if (division.faulted())
            {
                report(Anomaly::DivisionFault);
                return;
            }

            ay = add16(division.quotient, by);
            ax = side;
        }
        else
        {
            const int16_t side = (codeA & 4) != 0 ? clip_.y1 : clip_.y2;
            const int32_t product = int32_t{sub16(ax, bx)} * int32_t{sub16(side, by)};
            const auto division = core::x86::idiv(product, sub16(ay, by));

            if (division.faulted())
            {
                report(Anomaly::DivisionFault);
                return;
            }

            ax = add16(division.quotient, bx);
            ay = side;
        }
    }
}

void Rasteriser::polyline(int32_t count, std::span<const Corner> points, int32_t closed)
{
    const int32_t lines = core::x86::sub(count, int32_t{1});
    size_t at = 0;

    for (int32_t i = 0; i < lines; ++i, ++at)
    {
        if (at + 1 >= points.size())
        {
            report(Anomaly::ReadPastData);
            return;
        }

        lineClipped(points[at].x, points[at].y, points[at + 1].x, points[at + 1].y);
    }

    if (closed != 0)
    {
        if (at >= points.size())
        {
            report(Anomaly::ReadPastData);
            return;
        }

        lineClipped(points[at].x, points[at].y, points[0].x, points[0].y);
    }
}

void Rasteriser::thickLine(int32_t x1, int32_t y1, int32_t x2, int32_t y2, int32_t width)
{
    using core::x86::add;
    using core::x86::sub;

    lineClipped(x1, y1, x2, y2);

    if (width <= 1)
    {
        return;
    }

    const int32_t dy = abs32(sub(y2, y1));
    const int32_t dx = abs32(sub(x2, x1));

    if (dy < dx)
    {
        lineClipped(x1, add(y1, 1), x2, add(y2, 1));

        if (width > 2)
        {
            lineClipped(x1, sub(y1, 1), x2, sub(y2, 1));
        }
    }
    else
    {
        lineClipped(add(x1, 1), y1, add(x2, 1), y2);

        if (width > 2)
        {
            lineClipped(sub(x1, 1), y1, sub(x2, 1), y2);
        }
    }
}

void Rasteriser::rectangle(int32_t x1, int32_t y1, int32_t x2, int32_t y2)
{
    const int16_t left = static_cast<int16_t>(x1);
    const int16_t top = static_cast<int16_t>(y1);
    const int16_t right = static_cast<int16_t>(x2);
    const int16_t bottom = static_cast<int16_t>(y2);
    const std::array<Corner, 4> corners = {Corner{left, top}, Corner{right, top}, Corner{right, bottom},
                                           Corner{left, bottom}};

    polygon(4, corners);
}

void Rasteriser::points(int32_t count, std::span<const Corner> points, std::span<uint8_t> symbolBytes)
{
    for (int32_t i = 0; i < count; ++i)
    {
        if (static_cast<size_t>(i) >= points.size())
        {
            report(Anomaly::ReadPastData);
            return;
        }

        symbol(symbolBytes, points[i].x, points[i].y);
    }
}

void Rasteriser::markers(int32_t count, std::span<const Corner> points, uint8_t colour)
{
    for (int32_t i = 0; i < count; ++i)
    {
        if (static_cast<size_t>(i) >= points.size())
        {
            report(Anomaly::ReadPastData);
            return;
        }

        pixel(points[i].x, points[i].y, colour);
    }
}

} // namespace reborn::render::classic
