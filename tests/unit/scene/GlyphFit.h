// How far a glyph's traced outline lies from its bitmap (.claude/docs/pictures.md "The glyphs traced", "Tests"): the
// farthest point of the triangles from the glyph's set pixels (each pixel the square around its centre), and the
// farthest set pixel's centre from the triangles. Both within a pixel: the outline is within a pixel of its bitmap.
// Portable (the tests' own math, no <cmath>).
#pragma once

#include "scene/GlyphTrace.h"

#include <cstddef>
#include <span>

namespace reborn::tests
{

struct GlyphFit
{
    float shapeToBitmap = 0.0f; // the farthest sample of the triangles from a set pixel's square
    float bitmapToShape = 0.0f; // the farthest set pixel's centre from the triangles
};

inline float fitSquareRoot(float v)
{
    if (!(v > 0.0f))
    {
        return 0.0f;
    }

    float r = v > 1.0f ? v : 1.0f;

    for (int i = 0; i < 40; ++i)
    {
        r = 0.5f * (r + v / r);
    }

    return r;
}

// The distance of a point from the segment a, b, squared.
inline float segmentDistance2(float px, float py, float ax, float ay, float bx, float by)
{
    const float dx = bx - ax;
    const float dy = by - ay;
    const float length2 = dx * dx + dy * dy;
    float t = length2 > 0.0f ? ((px - ax) * dx + (py - ay) * dy) / length2 : 0.0f;

    t = t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;

    const float ex = ax + t * dx - px;
    const float ey = ay + t * dy - py;

    return ex * ex + ey * ey;
}

inline float triangleDistance(float px, float py, const float* t)
{
    const auto side = [&](float ax, float ay, float bx, float by)
    { return (bx - ax) * (py - ay) - (by - ay) * (px - ax); };
    const float s0 = side(t[0], t[1], t[2], t[3]);
    const float s1 = side(t[2], t[3], t[4], t[5]);
    const float s2 = side(t[4], t[5], t[0], t[1]);

    if ((s0 >= 0.0f && s1 >= 0.0f && s2 >= 0.0f) || (s0 <= 0.0f && s1 <= 0.0f && s2 <= 0.0f))
    {
        return 0.0f;
    }

    float d = segmentDistance2(px, py, t[0], t[1], t[2], t[3]);
    const float d1 = segmentDistance2(px, py, t[2], t[3], t[4], t[5]);
    const float d2 = segmentDistance2(px, py, t[4], t[5], t[0], t[1]);

    d = d1 < d ? d1 : d;
    d = d2 < d ? d2 : d;

    return fitSquareRoot(d);
}

// The distance of a point from the nearest set pixel's square (a large number when none is within 3 pixels).
inline float bitmapDistance(const scene::GlyphBitmap& glyph, float px, float py)
{
    const int cx = static_cast<int>(px + 0.5f + 1000.0f) - 1000;
    const int cy = static_cast<int>(py + 0.5f + 1000.0f) - 1000;
    float best = 100.0f;

    for (int y = cy - 3; y <= cy + 3; ++y)
    {
        for (int x = cx - 3; x <= cx + 3; ++x)
        {
            if (!glyph.at(x, y))
            {
                continue;
            }

            float dx = (px > static_cast<float>(x) ? px - static_cast<float>(x) : static_cast<float>(x) - px) - 0.5f;
            float dy = (py > static_cast<float>(y) ? py - static_cast<float>(y) : static_cast<float>(y) - py) - 0.5f;

            dx = dx < 0.0f ? 0.0f : dx;
            dy = dy < 0.0f ? 0.0f : dy;

            const float d = fitSquareRoot(dx * dx + dy * dy);

            best = d < best ? d : best;
        }
    }

    return best;
}

inline GlyphFit glyphFit(const scene::GlyphBitmap& glyph, std::span<const float> triangles)
{
    GlyphFit fit;
    const size_t count = triangles.size() / 6;

    // The triangles sampled on a grid of their corners' weights, a quarter of a pixel apart or finer.
    for (size_t i = 0; i < count; ++i)
    {
        const float* t = triangles.data() + i * 6;
        float longest = 0.0f;

        for (int k = 0; k < 3; ++k)
        {
            const float* a = t + 2 * k;
            const float* b = t + 2 * ((k + 1) % 3);
            const float l = fitSquareRoot((b[0] - a[0]) * (b[0] - a[0]) + (b[1] - a[1]) * (b[1] - a[1]));

            longest = l > longest ? l : longest;
        }

        const int steps = static_cast<int>(longest * 4.0f) + 1;

        for (int u = 0; u <= steps; ++u)
        {
            for (int v = 0; u + v <= steps; ++v)
            {
                const float wu = static_cast<float>(u) / static_cast<float>(steps);
                const float wv = static_cast<float>(v) / static_cast<float>(steps);
                const float ww = 1.0f - wu - wv;
                const float px = wu * t[0] + wv * t[2] + ww * t[4];
                const float py = wu * t[1] + wv * t[3] + ww * t[5];
                const float d = bitmapDistance(glyph, px, py);

                fit.shapeToBitmap = d > fit.shapeToBitmap ? d : fit.shapeToBitmap;
            }
        }
    }

    for (int y = 0; y < glyph.height; ++y)
    {
        for (int x = 0; x < glyph.width; ++x)
        {
            if (!glyph.at(x, y))
            {
                continue;
            }

            float best = 100.0f;

            for (size_t i = 0; i < count && best > 0.0f; ++i)
            {
                const float d =
                    triangleDistance(static_cast<float>(x), static_cast<float>(y), triangles.data() + i * 6);

                best = d < best ? d : best;
            }

            fit.bitmapToShape = best > fit.bitmapToShape ? best : fit.bitmapToShape;
        }
    }

    return fit;
}

} // namespace reborn::tests
