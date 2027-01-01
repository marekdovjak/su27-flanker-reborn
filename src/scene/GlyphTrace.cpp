#include "scene/GlyphTrace.h"

#include "data/Font.h"
#include "data/Symbol.h"

#include <bit>

namespace reborn::scene
{

namespace
{
using Point = GlyphTracer::Point;

float absolute(float v)
{
    return v < 0.0f ? -v : v;
}

float least(float a, float b)
{
    return b < a ? b : a;
}

float most(float a, float b)
{
    return a < b ? b : a;
}

// The square root (no <cmath> in the portable code): a first guess from the bits, then Newton's steps.
float squareRoot(float v)
{
    if (!(v > 0.0f))
    {
        return 0.0f;
    }

    float r = std::bit_cast<float>((std::bit_cast<uint32_t>(v) >> 1) + 0x1FC00000u);

    for (int32_t i = 0; i < 4; ++i)
    {
        r = 0.5f * (r + v / r);
    }

    return r;
}

// The arc tangent of y / x in radians, -pi .. pi (a polynomial within about 1e-5 of it).
float arcTangent2(float y, float x)
{
    constexpr float kPi = 3.14159265358979f;
    const float ax = absolute(x);
    const float ay = absolute(y);

    if (ax == 0.0f && ay == 0.0f)
    {
        return 0.0f;
    }

    const bool swapped = ay > ax;
    const float z = swapped ? ax / ay : ay / ax;
    const float z2 = z * z;
    float a =
        z * (0.99997726f +
             z2 * (-0.33262347f + z2 * (0.19354346f + z2 * (-0.11643287f + z2 * (0.05265332f + z2 * -0.01172120f)))));

    if (swapped)
    {
        a = kPi / 2.0f - a;
    }

    if (x < 0.0f)
    {
        a = kPi - a;
    }

    return y < 0.0f ? -a : a;
}

// The tangent of an angle of 0 .. 0.8 radians (the series of its sine and cosine).
float tangent(float x)
{
    const float x2 = x * x;
    float s = x;
    float c = 1.0f;
    float sTerm = x;
    float cTerm = 1.0f;

    for (int32_t n = 1; n < 7; ++n)
    {
        sTerm *= -x2 / static_cast<float>((2 * n) * (2 * n + 1));
        cTerm *= -x2 / static_cast<float>((2 * n - 1) * (2 * n));
        s += sTerm;
        c += cTerm;
    }

    return s / c;
}

float distance(Point a, Point b)
{
    return squareRoot((b.x - a.x) * (b.x - a.x) + (b.y - a.y) * (b.y - a.y));
}

// Of p from the line through a and b.
float off(Point p, Point a, Point b)
{
    const float length = distance(a, b);

    if (length == 0.0f)
    {
        return distance(a, p);
    }

    return absolute((b.x - a.x) * (p.y - a.y) - (b.y - a.y) * (p.x - a.x)) / length;
}

// By how much the line a, b, c turns in b, radians.
float turnAngle(Point a, Point b, Point c)
{
    const float ux = b.x - a.x;
    const float uy = b.y - a.y;
    const float vx = c.x - b.x;
    const float vy = c.y - b.y;

    return absolute(arcTangent2(ux * vy - uy * vx, ux * vx + uy * vy));
}

bool same(Point a, Point b)
{
    return a.x == b.x && a.y == b.y;
}

// Directions: the first four clockwise (y goes down), then the diagonals.
constexpr int32_t kDx[8] = {1, 0, -1, 0, 1, -1, -1, 1};
constexpr int32_t kDy[8] = {0, 1, 0, -1, 1, 1, -1, -1};
constexpr int32_t kBack[8] = {2, 3, 0, 1, 6, 7, 4, 5};
constexpr int16_t kUnknown = -1;
// A stroke's pixels at least: a shorter one is a stair of a slope, a curve or a letter. A scale's tick, one end free
// and the other on a stroke's run, may have fewer.
constexpr int32_t kLeastStroke = 4;
constexpr int32_t kLeastTick = 3;

int32_t clampIndex(int32_t v, int32_t lo, int32_t hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}
} // namespace

bool fontGlyph(std::span<const uint8_t> font, uint8_t glyph, GlyphBitmap& out)
{
    if (font.size() < data::Font::kHeadSize)
    {
        return false;
    }

    const int32_t width = font[2] | (font[3] << 8);
    const int32_t height = font[4] | (font[5] << 8);

    if (width <= 0 || height <= 0 || width > GlyphBitmap::kMaxSide || height > GlyphBitmap::kMaxSide)
    {
        return false;
    }

    out.width = width;
    out.height = height;

    for (int32_t y = 0; y < height; ++y)
    {
        for (int32_t x = 0; x < width; ++x)
        {
            out.pixels[static_cast<size_t>(y * width + x)] =
                data::fontPixel(font, glyph, static_cast<uint32_t>(x), static_cast<uint32_t>(y)) ? 1 : 0;
        }
    }

    return true;
}

bool symbolGlyph(std::span<const uint8_t> symbol, GlyphBitmap& out, int32_t& hotX, int32_t& hotY)
{
    data::Symbol s;

    if (s.open(symbol) != data::SymbolError::None)
    {
        return false;
    }

    const int32_t width = s.head().width;
    const int32_t height = s.rows();

    if (width < 0 || height < 0 || width > GlyphBitmap::kMaxSide || height > GlyphBitmap::kMaxSide)
    {
        return false;
    }

    out.width = width;
    out.height = height;
    hotX = s.head().hotX;
    hotY = s.head().hotY;

    for (int32_t y = 0; y < height; ++y)
    {
        for (int32_t x = 0; x < width; ++x)
        {
            out.pixels[static_cast<size_t>(y * width + x)] = s.pixel(x, y) ? 1 : 0;
        }
    }

    return true;
}

bool colourGlyph(std::span<const uint8_t> pixels, std::span<const uint8_t> drawn, int32_t width, int32_t height,
                 int32_t left, int32_t top, int32_t right, int32_t bottom, uint8_t index, GlyphBitmap& out)
{
    const int32_t w = right > left ? right - left : 0;
    const int32_t h = bottom > top ? bottom - top : 0;
    const size_t size = width > 0 && height > 0 ? static_cast<size_t>(width) * static_cast<size_t>(height) : 0;

    if (w > GlyphBitmap::kMaxSide || h > GlyphBitmap::kMaxSide || size > pixels.size() || size > drawn.size())
    {
        return false;
    }

    out.width = w;
    out.height = h;

    for (int32_t y = 0; y < h; ++y)
    {
        for (int32_t x = 0; x < w; ++x)
        {
            const int32_t px = left + x;
            const int32_t py = top + y;
            bool set = false;

            if (size != 0 && px >= 0 && py >= 0 && px < width && py < height)
            {
                const size_t at = static_cast<size_t>(py) * static_cast<size_t>(width) + static_cast<size_t>(px);

                set = drawn[at] != 0 && pixels[at] == index;
            }

            out.pixels[static_cast<size_t>(y * w + x)] = set ? 1 : 0;
        }
    }

    return true;
}

// The glyph's pixels, none of them numbered; false when it has none or is too large.
bool GlyphTracer::read(const GlyphBitmap& glyph)
{
    width_ = glyph.width;
    height_ = glyph.height;

    if (width_ <= 0 || height_ <= 0 || width_ > kSide || height_ > kSide)
    {
        return false;
    }

    for (int32_t y = 0; y < height_; ++y)
    {
        for (int32_t x = 0; x < width_; ++x)
        {
            part_[index(x, y)] = glyph.at(x, y) ? kUnknown : int16_t{0};
            used_[index(x, y)] = 0;
        }
    }

    return true;
}

bool GlyphTracer::trace(const GlyphBitmap& glyph)
{
    count_ = 0;
    full_ = false;

    if (!read(glyph))
    {
        return width_ >= 0 && height_ >= 0 && width_ <= kSide && height_ <= kSide;
    }

    // The parts numbered; each area drawn and taken out, then the lines of what is left.
    int16_t numbered = 0;

    for (int32_t y = 0; y < height_; ++y)
    {
        for (int32_t x = 0; x < width_; ++x)
        {
            if (part_[index(x, y)] == kUnknown)
            {
                ++numbered;

                if (number(x, y, numbered) && !area(numbered))
                {
                    return false;
                }
            }
        }
    }

    return lines() && !full_;
}

bool GlyphTracer::number(int32_t x, int32_t y, int16_t numbered)
{
    bool isArea = false;
    size_t top = 0;

    todo_[top++] = static_cast<uint32_t>(x) | (static_cast<uint32_t>(y) << 16);
    part_[index(x, y)] = numbered;

    while (top != 0)
    {
        const uint32_t at = todo_[--top];
        const int32_t px = static_cast<int32_t>(at & 0xFFFF);
        const int32_t py = static_cast<int32_t>(at >> 16);

        isArea = isArea || (set(px + 1, py) && set(px, py + 1) && set(px + 1, py + 1));

        for (int32_t dir = 0; dir < 8; ++dir)
        {
            const int32_t nx = px + kDx[dir];
            const int32_t ny = py + kDy[dir];

            if (part(nx, ny) != kUnknown)
            {
                continue;
            }

            part_[index(nx, ny)] = numbered;
            todo_[top++] = static_cast<uint32_t>(nx) | (static_cast<uint32_t>(ny) << 16);
        }
    }

    return isArea;
}

// ---- areas ----

bool GlyphTracer::area(int16_t which)
{
    const int32_t stride = width_ + 1;
    const auto at = [&](int32_t x, int32_t y) -> uint8_t& { return starts_[static_cast<size_t>(y * stride + x)]; };

    for (int32_t y = 0; y <= height_; ++y)
    {
        for (int32_t x = 0; x <= width_; ++x)
        {
            at(x, y) = 0;
        }
    }

    // The edges of its pixels, the pixel to their right: per corner, those that start there (1 << direction).
    for (int32_t y = 0; y < height_; ++y)
    {
        for (int32_t x = 0; x < width_; ++x)
        {
            if (part(x, y) != which)
            {
                continue;
            }

            if (part(x, y - 1) != which)
            {
                at(x, y) |= 1;
            }

            if (part(x + 1, y) != which)
            {
                at(x + 1, y) |= 2;
            }

            if (part(x, y + 1) != which)
            {
                at(x + 1, y + 1) |= 4;
            }

            if (part(x - 1, y) != which)
            {
                at(x, y + 1) |= 8;
            }
        }
    }

    edgeCount_ = 0;

    for (int32_t y = 0; y <= height_; ++y)
    {
        for (int32_t x = 0; x <= width_; ++x)
        {
            while (at(x, y) != 0)
            {
                size_t sides = 0;
                int32_t px = x;
                int32_t py = y;
                int32_t dir = 0;

                while ((at(px, py) & (1 << dir)) == 0)
                {
                    ++dir;
                }

                for (;;)
                {
                    at(px, py) = static_cast<uint8_t>(at(px, py) & ~(1 << dir));

                    if (sides == 0 || sides_[sides - 1].dir != dir)
                    {
                        if (sides == kMaxSides)
                        {
                            return false;
                        }

                        sides_[sides++] = Side{px, py, dir, 0};
                    }

                    ++sides_[sides - 1].length;
                    px += kDx[dir];
                    py += kDy[dir];

                    const uint8_t next = at(px, py);

                    if (next == 0)
                    {
                        break;
                    }

                    // Left first: pixels that touch by a corner hang together.
                    dir = (dir + 3) & 3;

                    while ((next & (1 << dir)) == 0)
                    {
                        dir = (dir + 1) & 3;
                    }
                }

                if (!slope(0, sides))
                {
                    return false;
                }
            }
        }
    }

    for (size_t i = 0; i < static_cast<size_t>(width_) * static_cast<size_t>(height_); ++i)
    {
        if (part_[i] == which)
        {
            part_[i] = 0;
        }
    }

    return fill();
}

// An outline added to the edges, with slopes in place of its stairs.
bool GlyphTracer::slope(size_t first, size_t count)
{
    Side* s = sides_.data() + first;
    size_t n = count;

    if (n > 1 && s[0].dir == s[n - 1].dir)
    {
        // It started inside a side.
        s[0].x = s[n - 1].x;
        s[0].y = s[n - 1].y;
        s[0].length += s[n - 1].length;
        --n;
    }

    if (n < 4)
    {
        return true;
    }

    const auto turn = [&](size_t i) { return (s[(i + 1) % n].dir - s[i % n].dir + 4) & 3; }; // behind side i

    // One pixel of a slope, not the end of a stroke.
    const auto step = [&](size_t i) { return s[i % n].length == 1 && turn(i) != turn(i + n - 1); };
    size_t points = 0;

    for (size_t i = 0; i < n; ++i)
    {
        // The corner between sides i and j.
        const size_t j = (i + 1) % n;
        const Side& a = s[i];
        const Side& b = s[j];
        const Point corner{static_cast<float>(b.x) - 0.5f, static_cast<float>(b.y) - 0.5f};

        if (points + 2 > points_.size())
        {
            return false;
        }

        if (step(i) || step(j))
        {
            const float before = least(static_cast<float>(a.length) * 0.5f, static_cast<float>(b.length));
            const float behind = least(static_cast<float>(b.length) * 0.5f, static_cast<float>(a.length));

            points_[points++] = Point{corner.x - static_cast<float>(kDx[a.dir]) * before,
                                      corner.y - static_cast<float>(kDy[a.dir]) * before};
            points_[points++] = Point{corner.x + static_cast<float>(kDx[b.dir]) * behind,
                                      corner.y + static_cast<float>(kDy[b.dir]) * behind};
        }
        else
        {
            points_[points++] = corner;
        }
    }

    for (size_t i = 0; i < points; ++i)
    {
        const Point a = points_[i];
        const Point b = points_[(i + 1) % points];

        if (!same(a, b))
        {
            if (edgeCount_ == kMaxEdges)
            {
                return false;
            }

            edges_[edgeCount_++] = Edge{a, b};
        }
    }

    return true;
}

// What the edges enclose, in bands from one corner's height to the next one below.
bool GlyphTracer::fill()
{
    size_t ys = 0;

    for (size_t i = 0; i < edgeCount_; ++i)
    {
        // Sorted in, each height once.
        const float y = edges_[i].a.y;
        size_t at = 0;

        while (at < ys && ys_[at] < y)
        {
            ++at;
        }

        if (at < ys && ys_[at] == y)
        {
            continue;
        }

        for (size_t k = ys; k > at; --k)
        {
            ys_[k] = ys_[k - 1];
        }

        ys_[at] = y;
        ++ys;
    }

    for (size_t i = 0; i + 1 < ys; ++i)
    {
        const float top = ys_[i];
        const float bottom = ys_[i + 1];
        const float middle = (top + bottom) / 2.0f;
        size_t crossings = 0;

        for (size_t e = 0; e < edgeCount_; ++e)
        {
            const Point a = edges_[e].a;
            const Point b = edges_[e].b;

            if ((a.y < middle) == (b.y < middle))
            {
                continue;
            }

            const float slopeX = (b.x - a.x) / (b.y - a.y);
            const Crossing c{a.x + (top - a.y) * slopeX, a.x + (bottom - a.y) * slopeX};

            // Sorted in by the middle's place.
            size_t at = crossings;

            while (at > 0 && crossings_[at - 1].top + crossings_[at - 1].bottom > c.top + c.bottom)
            {
                crossings_[at] = crossings_[at - 1];
                --at;
            }

            crossings_[at] = c;
            ++crossings;
        }

        for (size_t k = 0; k + 1 < crossings; k += 2)
        {
            const Crossing& l = crossings_[k];
            const Crossing& r = crossings_[k + 1];
            const Point quad[] = {{l.top, top}, {r.top, top}, {r.bottom, bottom}, {l.bottom, bottom}};

            if (!polygon(quad))
            {
                return false;
            }
        }
    }

    return true;
}

// ---- lines ----

// Whether the pixel is joined with its neighbour in this direction; diagonally only if they are not joined round the
// corner.
bool GlyphTracer::joined(int32_t x, int32_t y, int32_t dir) const
{
    const int32_t nx = x + kDx[dir];
    const int32_t ny = y + kDy[dir];

    return set(x, y) && set(nx, ny) && (dir < 4 || (!set(nx, y) && !set(x, ny)));
}

int32_t GlyphTracer::joints(int32_t x, int32_t y) const
{
    int32_t n = 0;

    for (int32_t dir = 0; dir < 8; ++dir)
    {
        n += joined(x, y, dir) ? 1 : 0;
    }

    return n;
}

bool GlyphTracer::lines()
{
    for (int32_t y = 0; y < height_; ++y)
    {
        for (int32_t x = 0; x < width_; ++x)
        {
            const int32_t j = joints(x, y);

            if (!set(x, y) || j == 2)
            {
                continue;
            }

            if (j == 0)
            {
                const float l = static_cast<float>(x) - 0.5f;
                const float t = static_cast<float>(y) - 0.5f;
                const Point square[] = {{l, t}, {l + 1.0f, t}, {l + 1.0f, t + 1.0f}, {l, t + 1.0f}};

                if (!polygon(square))
                {
                    return false;
                }
            }

            for (int32_t dir = 0; dir < 8; ++dir)
            {
                if (!follow(x, y, dir))
                {
                    return false;
                }
            }
        }
    }

    // What is left are closed lines.
    for (int32_t y = 0; y < height_; ++y)
    {
        for (int32_t x = 0; x < width_; ++x)
        {
            for (int32_t dir = 0; dir < 8; ++dir)
            {
                if (!follow(x, y, dir))
                {
                    return false;
                }
            }
        }
    }

    return true;
}

// ---- strokes ----

void GlyphTracer::takeStrokes(GlyphBitmap& glyph)
{
    strokeCount_ = 0;

    if (!read(glyph))
    {
        return;
    }

    int16_t numbered = 0;

    for (int32_t y = 0; y < height_; ++y)
    {
        for (int32_t x = 0; x < width_; ++x)
        {
            if (part_[index(x, y)] != kUnknown)
            {
                continue;
            }

            ++numbered;

            const size_t before = strokeCount_;

            if (number(x, y, numbered) || !partStrokes(numbered))
            {
                if (strokeCount_ == kMaxStrokes)
                {
                    strokeCount_ = 0;
                    return;
                }

                strokeCount_ = before;

                // Not taken: not to be met again below.
                for (int16_t& p : std::span<int16_t>(part_.data(), index(0, height_)))
                {
                    p = p == numbered ? int16_t{0} : p;
                }
            }
        }
    }

    for (size_t i = 0; i < index(0, height_); ++i)
    {
        glyph.pixels[i] = part_[i] != 0 ? uint8_t{0} : glyph.pixels[i];
    }
}

// The part as strokes, when it is nothing else: level and upright ones that meet, or one slanted line.
bool GlyphTracer::partStrokes(int16_t which)
{
    bool slanted = false;
    int32_t ends = 0;
    int32_t endX = 0;
    int32_t endY = 0;
    bool oneLine = true;

    for (int32_t y = 0; y < height_; ++y)
    {
        for (int32_t x = 0; x < width_; ++x)
        {
            if (part(x, y) != which)
            {
                continue;
            }

            const int32_t j = joints(x, y);

            for (int32_t dir = 4; dir < 8; ++dir)
            {
                slanted = slanted || joined(x, y, dir);
            }

            if (j == 1)
            {
                ++ends;
                endX = x;
                endY = y;
            }

            oneLine = oneLine && (j == 1 || j == 2);
        }
    }

    if (!slanted)
    {
        return levelStrokes(which);
    }

    if (!oneLine || ends != 2)
    {
        return false;
    }

    int32_t dir = 0;

    while (!joined(endX, endY, dir))
    {
        ++dir;
    }

    size_t count = 0;

    if (!walk(endX, endY, dir, count) || count < static_cast<size_t>(kLeastStroke) || straighten(count, false) != 2)
    {
        return false;
    }

    return addStroke(straight_[0], straight_[1]);
}

bool GlyphTracer::levelStrokes(int16_t which)
{
    for (int32_t y = 0; y < height_; ++y)
    {
        for (int32_t x = 0; x < width_; ++x)
        {
            if (part(x, y) != which)
            {
                continue;
            }

            bool stroke = false;

            for (int32_t dir = 0; dir < 2; ++dir)
            {
                const int32_t dx = kDx[dir];
                const int32_t dy = kDy[dir];

                if (!set(x + dx, y + dy) && !set(x - dx, y - dy))
                {
                    continue;
                }

                stroke = true;

                if (set(x - dx, y - dy))
                {
                    continue; // not its first pixel
                }

                int32_t n = 1;

                while (set(x + dx * n, y + dy * n))
                {
                    ++n;
                }

                // On how many sides another stroke goes on from an end: none, a corner (one), within its run (two).
                const auto sides = [&](int32_t ex, int32_t ey)
                { return (set(ex + dy, ey + dx) ? 1 : 0) + (set(ex - dy, ey - dx) ? 1 : 0); };
                const int32_t lastX = x + dx * (n - 1);
                const int32_t lastY = y + dy * (n - 1);
                const int32_t first = sides(x, y);
                const int32_t last = sides(lastX, lastY);
                const bool tick = first + last == 2 && first != last;

                if (n < (tick ? kLeastTick : kLeastStroke))
                {
                    return false;
                }

                // A level stroke goes round a corner, an upright one stops within it; either stops within a run.
                const int32_t within = dir == 0 ? 2 : 1;
                const float from = first >= within ? 0.5f : 0.0f;
                const float to = last >= within ? 0.5f : 0.0f;
                const float fx = static_cast<float>(dx);
                const float fy = static_cast<float>(dy);

                if (!addStroke({static_cast<float>(x) + fx * from, static_cast<float>(y) + fy * from},
                               {static_cast<float>(lastX) - fx * to, static_cast<float>(lastY) - fy * to}))
                {
                    return false;
                }
            }

            if (!stroke)
            {
                return false; // a lone pixel
            }
        }
    }

    return true;
}

bool GlyphTracer::addStroke(Point a, Point b)
{
    if (strokeCount_ == kMaxStrokes)
    {
        return false;
    }

    strokes_[strokeCount_++] = Edge{a, b};

    return true;
}

// Along the line's pixels from an end or a crossing to the next one: into line_, x and y then the last. False: no room.
bool GlyphTracer::walk(int32_t& x, int32_t& y, int32_t dir, size_t& count)
{
    const int32_t x0 = x;
    const int32_t y0 = y;

    count = 0;
    line_[count++] = Point{static_cast<float>(x), static_cast<float>(y)};

    for (;;)
    {
        used_[index(x, y)] = static_cast<uint8_t>(used_[index(x, y)] | (1 << dir));
        x += kDx[dir];
        y += kDy[dir];
        used_[index(x, y)] = static_cast<uint8_t>(used_[index(x, y)] | (1 << kBack[dir]));

        if (count == kMaxLine)
        {
            return false;
        }

        line_[count++] = Point{static_cast<float>(x), static_cast<float>(y)};

        if ((x == x0 && y == y0) || joints(x, y) != 2)
        {
            break;
        }

        const int32_t back = kBack[dir];

        for (dir = 0; dir < 8; ++dir)
        {
            if (dir != back && joined(x, y, dir))
            {
                break;
            }
        }
    }

    return true;
}

// The line from an end or a crossing to the next one.
bool GlyphTracer::follow(int32_t x, int32_t y, int32_t dir)
{
    if (!joined(x, y, dir) || (used_[index(x, y)] & (1 << dir)) != 0)
    {
        return true;
    }

    const int32_t x0 = x;
    const int32_t y0 = y;
    size_t count = 0;

    if (!walk(x, y, dir, count))
    {
        return false;
    }

    const bool closed = x == x0 && y == y0;
    const size_t points = straighten(count, closed);

    if (points < 2)
    {
        return points != 0;
    }

    const size_t n = points - 1; // segments
    const Point* line = straight_.data();

    // How much longer at point i: pointed corners, whole pixels at the ends.
    const auto longer = [&](size_t i)
    {
        if (!closed && (i == 0 || i == n))
        {
            return 0.5f;
        }

        const float angle = turnAngle(line[i != 0 ? i - 1 : n - 1], line[i], line[i < n ? i + 1 : 1]);

        return least(0.5f, 0.5f * tangent(least(angle, 1.6f) / 2.0f));
    };

    for (size_t i = 0; i < n; ++i)
    {
        if (!segment(line[i], line[i + 1], longer(i), longer(i + 1)))
        {
            return false;
        }
    }

    return true;
}

// A line of pixels without its stairs: straight from corner to corner where it can be meant straight, else a curve.
// Into straight_; its count of points (0: no room).
size_t GlyphTracer::straighten(size_t count, bool closed)
{
    const int32_t n = static_cast<int32_t>(count) - 1;
    const auto point = [&](int32_t i)
    { return line_[static_cast<size_t>(closed ? ((i % n) + n) % n : clampIndex(i, 0, n))]; };

    const auto mean = [&](int32_t i, int32_t reach)
    {
        Point sum{};

        for (int32_t k = -reach; k <= reach; ++k)
        {
            sum.x += point(i + k).x;
            sum.y += point(i + k).y;
        }

        const float c = static_cast<float>(2 * reach + 1);

        return Point{sum.x / c, sum.y / c};
    };

    const auto bend = [&](int32_t i)
    {
        if (!closed && (i < 2 || i > n - 2))
        {
            return 0.0f;
        }

        return turnAngle(point(i - 3), point(i), point(i + 3));
    };

    // Corners turn by more than a small circle does.
    size_t corners = 0;

    for (int32_t i = closed ? 0 : 1; i < n; ++i)
    {
        const float here = bend(i);
        bool highest = here > 1.4f;

        for (int32_t k = 1; k <= 2 && highest; ++k)
        {
            highest = bend(i - k) < here && bend(i + k) <= here;
        }

        if (highest)
        {
            if (corners + 2 >= corners_.size())
            {
                return 0;
            }

            corners_[corners++] = i;
        }
    }

    size_t out = 0;

    if (closed && corners == 0)
    {
        // Round.
        for (int32_t i = 0; i <= n; ++i)
        {
            straight_[out++] = mean(i, n < 24 ? 1 : 2);
        }

        return out;
    }

    if (closed)
    {
        corners_[corners] = corners_[0] + n;
        ++corners;
    }
    else
    {
        for (size_t k = corners; k > 0; --k)
        {
            corners_[k] = corners_[k - 1];
        }

        corners_[0] = 0;
        corners_[corners + 1] = n;
        corners += 2;
    }

    straight_[out++] = point(corners_[0]);

    for (size_t k = 0; k + 1 < corners; ++k)
    {
        const int32_t from = corners_[k];
        const int32_t to = corners_[k + 1];
        const Point a = point(from);
        const Point b = point(to);
        float away = 0.0f;

        for (int32_t i = from + 1; i < to; ++i)
        {
            away = most(away, off(point(i), a, b));
        }

        const float allowed = least(0.8f, distance(a, b) * 0.1f); // a few pixels are no slope but a shape

        if (away > allowed)
        {
            for (int32_t i = from + 1; i < to; ++i)
            {
                if (out + 1 >= straight_.size())
                {
                    return 0;
                }

                int32_t reach = 3;

                reach = i - from < reach ? i - from : reach;
                reach = to - i < reach ? to - i : reach;
                straight_[out++] = to - from < 6 ? point(i) : mean(i, reach);
            }
        }

        if (out >= straight_.size())
        {
            return 0;
        }

        straight_[out++] = b;
    }

    return out;
}

// One pixel wide across its run (per column or row, as the original's lines).
bool GlyphTracer::segment(Point a, Point b, float before, float behind)
{
    const float length = distance(a, b);

    if (length == 0.0f)
    {
        return true;
    }

    const float dx = (b.x - a.x) / length;
    const float dy = (b.y - a.y) / length;
    const float half = 0.5f * most(absolute(dx), absolute(dy));
    const float nx = -dy * half;
    const float ny = dx * half;

    a = Point{a.x - dx * before, a.y - dy * before};
    b = Point{b.x + dx * behind, b.y + dy * behind};

    const Point quad[] = {{a.x + nx, a.y + ny}, {b.x + nx, b.y + ny}, {b.x - nx, b.y - ny}, {a.x - nx, a.y - ny}};

    return polygon(quad);
}

// A convex polygon as triangles.
bool GlyphTracer::polygon(std::span<const Point> points)
{
    for (size_t i = 2; i < points.size(); ++i)
    {
        if (count_ == kMaxTriangles)
        {
            full_ = true;
            return false;
        }

        float* t = out_.data() + count_ * 6;

        t[0] = points[0].x;
        t[1] = points[0].y;
        t[2] = points[i - 1].x;
        t[3] = points[i - 1].y;
        t[4] = points[i].x;
        t[5] = points[i].y;
        ++count_;
    }

    return true;
}

} // namespace reborn::scene
