#include "render/modern/ReliefTrial.h"

#include "render/modern/ModernCamera.h"

#include <vector>

namespace reborn::render::modern::trial
{

namespace
{
constexpr int32_t kSide = 128; // cells of 512 m over a region

struct Place
{
    float x, y, z, nx, ny, nz, shade, cx, cz;
    float sx, sy, sz, ss, sw; // the sum of the other meshes', its weight
    int32_t next;
};

float least(float a, float b)
{
    return a < b ? a : b;
}
float most(float a, float b)
{
    return a > b ? a : b;
}
int32_t cellOf(float metres)
{
    const int32_t c = static_cast<int32_t>((metres + 32768.0f) / 512.0f);
    return c < 0 ? 0 : (c >= kSide ? kSide - 1 : c);
}

// The nearest point of a triangle to p, as its corners' shares; the distance.
float nearest(const Vec3& p, const Vec3& a, const Vec3& b, const Vec3& c, float (&share)[3])
{
    const auto minus = [](const Vec3& u, const Vec3& v) { return Vec3{u.x - v.x, u.y - v.y, u.z - v.z}; };
    const Vec3 ab = minus(b, a);
    const Vec3 ac = minus(c, a);
    const Vec3 ap = minus(p, a);
    const float d1 = dot(ab, ab);
    const float d2 = dot(ab, ac);
    const float d3 = dot(ac, ac);
    const float d4 = dot(ap, ab);
    const float d5 = dot(ap, ac);
    const float area = d1 * d3 - d2 * d2;
    float best = 1.0e18f;
    const auto offer = [&](float v, float w)
    {
        const Vec3 at{a.x + v * ab.x + w * ac.x, a.y + v * ab.y + w * ac.y, a.z + v * ab.z + w * ac.z};
        const Vec3 way = minus(p, at);
        const float d = dot(way, way);
        if (d < best)
        {
            best = d;
            share[0] = 1.0f - v - w;
            share[1] = v;
            share[2] = w;
        }
    };
    const auto held = [](float t) { return t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t); };
    if (area > 0.0f)
    {
        const float v = (d3 * d4 - d2 * d5) / area;
        const float w = (d1 * d5 - d2 * d4) / area;
        if (v >= 0.0f && w >= 0.0f && v + w <= 1.0f)
        {
            offer(v, w);
            return squareRoot(best);
        }
    }
    offer(d1 > 0.0f ? held(d4 / d1) : 0.0f, 0.0f);
    offer(0.0f, d3 > 0.0f ? held(d5 / d3) : 0.0f);
    const Vec3 bc = minus(c, b);
    const float along = dot(bc, bc);
    const float t = along > 0.0f ? held(dot(minus(p, b), bc) / along) : 0.0f;
    offer(1.0f - t, t);
    return squareRoot(best);
}
} // namespace

void smoothSeams(std::span<scene::GroundVertex> corners, std::span<const uint32_t> indices, float reach,
                 SeamReport& report)
{
    constexpr float kNear = static_cast<float>(scene::GroundKind::MeshNear);
    constexpr float kSkirt = static_cast<float>(scene::GroundKind::MeshSkirt);
    std::vector<Place> places;
    std::vector<int32_t> heads(size_t{kSide} * kSide, -1);
    std::vector<int32_t> of(corners.size(), -1);
    for (size_t i = 0; i < corners.size(); ++i)
    {
        const scene::GroundVertex& v = corners[i];
        if (v.kind != kNear)
        {
            continue;
        }
        int32_t& head = heads[static_cast<size_t>(cellOf(v.z) * kSide + cellOf(v.x))];
        for (int32_t p = head; p >= 0 && of[i] < 0; p = places[static_cast<size_t>(p)].next)
        {
            const Place& q = places[static_cast<size_t>(p)];
            of[i] = q.x == v.x && q.y == v.y && q.z == v.z && q.cx == v.centreX && q.cz == v.centreZ ? p : -1;
        }
        if (of[i] < 0)
        {
            places.push_back({v.x, v.y, v.z, v.nx, v.ny, v.nz, v.shade, v.centreX, v.centreZ, 0.0f, 0.0f, 0.0f, 0.0f,
                              0.0f, head});
            of[i] = head = static_cast<int32_t>(places.size()) - 1;
        }
    }
    report.corners += places.size();
    // Each place takes the nearest triangle of every other mesh about it (all of them, by their weights).
    for (size_t t = 0; t + 2 < indices.size(); t += 3)
    {
        const scene::GroundVertex& a = corners[indices[t]];
        const scene::GroundVertex& b = corners[indices[t + 1]];
        const scene::GroundVertex& c = corners[indices[t + 2]];
        if (a.kind != kNear)
        {
            continue;
        }
        const float x0 = least(a.x, least(b.x, c.x)) - reach;
        const float x1 = most(a.x, most(b.x, c.x)) + reach;
        const float z0 = least(a.z, least(b.z, c.z)) - reach;
        const float z1 = most(a.z, most(b.z, c.z)) + reach;
        for (int32_t cz = cellOf(z0); cz <= cellOf(z1); ++cz)
        {
            for (int32_t cx = cellOf(x0); cx <= cellOf(x1); ++cx)
            {
                for (int32_t p = heads[static_cast<size_t>(cz * kSide + cx)]; p >= 0;
                     p = places[static_cast<size_t>(p)].next)
                {
                    Place& q = places[static_cast<size_t>(p)];
                    if ((q.cx == a.centreX && q.cz == a.centreZ) || q.x < x0 || q.x > x1 || q.z < z0 || q.z > z1)
                    {
                        continue;
                    }
                    float share[3] = {};
                    const float d = nearest({q.x, q.y, q.z}, {a.x, a.y, a.z}, {b.x, b.y, b.z}, {c.x, c.y, c.z}, share);
                    if (d >= reach)
                    {
                        continue;
                    }
                    // Steep in the distance, so the nearest triangle says the most.
                    const float w = (1.0f - d / reach) * (1.0f - d / reach);
                    q.sx += w * (share[0] * a.nx + share[1] * b.nx + share[2] * c.nx);
                    q.sy += w * (share[0] * a.ny + share[1] * b.ny + share[2] * c.ny);
                    q.sz += w * (share[0] * a.nz + share[1] * b.nz + share[2] * c.nz);
                    q.ss += w * (share[0] * a.shade + share[1] * b.shade + share[2] * c.shade);
                    q.sw = q.sw + w;
                    ++report.distances[0];
                }
            }
        }
    }
    for (size_t i = 0; i < corners.size(); ++i)
    {
        if (of[i] < 0)
        {
            continue;
        }
        const Place& p = places[static_cast<size_t>(of[i])];
        if (p.sw <= 0.0f)
        {
            continue;
        }
        const float w = p.sw > 1.0f ? 1.0f : p.sw; // the others' together at most as much as its own
        const Vec3 n{p.nx + w * p.sx / p.sw, p.ny + w * p.sy / p.sw, p.nz + w * p.sz / p.sw};
        const float length = squareRoot(dot(n, n));
        if (length > 0.0f)
        {
            corners[i].nx = n.x / length;
            corners[i].ny = n.y / length;
            corners[i].nz = n.z / length;
        }
        corners[i].shade = (p.shade + w * p.ss / p.sw) / (1.0f + w);
    }
    (void)kSkirt;
}

namespace
{
// A value by chance at a lattice's point, the lattice `cells` wide and repeating.
float chance(int32_t x, int32_t y, int32_t cells, uint32_t seed)
{
    const uint32_t cx = static_cast<uint32_t>(((x % cells) + cells) % cells);
    const uint32_t cy = static_cast<uint32_t>(((y % cells) + cells) % cells);
    uint32_t h = (cx * 374761393u + cy * 668265263u) ^ (seed * 2246822519u);
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;
    return static_cast<float>(h & 0xFFFF) / 65535.0f;
}

float smoothValue(float x, float y, int32_t cells, uint32_t seed)
{
    const int32_t ix = static_cast<int32_t>(x);
    const int32_t iy = static_cast<int32_t>(y);
    const auto ease = [](float t) { return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f); };
    const float fx = ease(x - static_cast<float>(ix));
    const float fy = ease(y - static_cast<float>(iy));
    const float a = chance(ix, iy, cells, seed) * (1.0f - fx) + chance(ix + 1, iy, cells, seed) * fx;
    const float b = chance(ix, iy + 1, cells, seed) * (1.0f - fx) + chance(ix + 1, iy + 1, cells, seed) * fx;
    return a * (1.0f - fy) + b * fy;
}
} // namespace

void fineRelief(std::span<uint8_t> rgba)
{
    constexpr size_t side = kFineSide;
    std::vector<float> height(side * side);
    std::vector<float> tint(side * side);
    for (size_t y = 0; y < side; ++y)
    {
        for (size_t x = 0; x < side; ++x)
        {
            float h = 0.0f;
            float t = 0.0f;
            float share = 0.5f;
            int32_t cells = 5;
            for (uint32_t octave = 0; octave < 5; ++octave, share *= 0.52f, cells *= 2)
            {
                const float u = static_cast<float>(x) / side * static_cast<float>(cells);
                const float v = static_cast<float>(y) / side * static_cast<float>(cells);
                // Ridges: folded about the middle, so valleys run between sharp crests.
                float n = smoothValue(u, v, cells, 11 + octave) * 2.0f - 1.0f;
                n = 1.0f - (n < 0.0f ? -n : n);
                h += share * n * n;
                t += share * smoothValue(u, v, cells, 71 + octave);
            }
            height[y * side + x] = h;
            tint[y * side + x] = t;
        }
    }
    const auto byteOf = [](float v)
    {
        const float b = v * 255.0f + 0.5f;
        return static_cast<uint8_t>(b < 0.0f ? 0.0f : (b > 255.0f ? 255.0f : b));
    };
    for (size_t y = 0; y < side; ++y)
    {
        for (size_t x = 0; x < side; ++x)
        {
            const auto at = [&](size_t px, size_t py) { return height[(py % side) * side + (px % side)]; };
            const float dx = at(x + 1, y) - at(x + side - 1, y);
            const float dy = at(x, y + 1) - at(x, y + side - 1);
            uint8_t* out = &rgba[4 * (y * side + x)];
            out[0] = byteOf(0.5f + 2.5f * dx);
            out[1] = byteOf(0.5f + 2.5f * dy);
            out[2] = byteOf((tint[y * side + x] - 0.5f) * 1.6f + 0.5f + 0.35f * (at(x, y) - 0.5f));
            out[3] = 255;
        }
    }
}

} // namespace reborn::render::modern::trial
