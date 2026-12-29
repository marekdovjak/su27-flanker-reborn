#include "render/modern/HillRelief.h"

#include "render/modern/ModernCamera.h"

namespace reborn::render::modern
{

namespace
{
constexpr float kNear = static_cast<float>(scene::GroundKind::MeshNear);
constexpr float kHalfRegion = 32768.0f; // metres

float least(float a, float b, float c)
{
    const float d = a < b ? a : b;
    return d < c ? d : c;
}
float most(float a, float b, float c)
{
    const float d = a > b ? a : b;
    return d > c ? d : c;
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

int32_t HillSeams::squareOf(float metres)
{
    const int32_t s = static_cast<int32_t>((metres + kHalfRegion) / 512.0f);
    return s < 0 ? 0 : (s >= kSide ? kSide - 1 : s);
}

HillSeams::Triangle HillSeams::triangleOf(std::span<const scene::GroundVertex> corners, std::span<const uint32_t> three)
{
    Triangle t;
    for (size_t k = 0; k < 3; ++k)
    {
        const scene::GroundVertex& v = corners[three[k]];
        t.corners[k] = {v.x, v.y, v.z, v.nx, v.ny, v.nz, v.shade};
    }
    t.centreX = corners[three[0]].centreX;
    t.centreZ = corners[three[0]].centreZ;
    return t;
}

void HillSeams::begin()
{
    placeCount_ = 0;
    neighbourCount_ = 0;
    full_ = false;
}

void HillSeams::addNeighbours(std::span<const scene::GroundVertex> corners, std::span<const uint32_t> indices)
{
    constexpr float kFar = kHalfRegion + kOverhang;
    for (size_t i = 0; i + 2 < indices.size(); i += 3)
    {
        if (corners[indices[i]].kind != kNear)
        {
            continue;
        }
        const Triangle t = triangleOf(corners, indices.subspan(i, 3));
        const auto& c = t.corners;
        if (least(c[0].x, c[1].x, c[2].x) > kFar || most(c[0].x, c[1].x, c[2].x) < -kFar ||
            least(c[0].z, c[1].z, c[2].z) > kFar || most(c[0].z, c[1].z, c[2].z) < -kFar)
        {
            continue;
        }
        if (neighbourCount_ == neighbours_.size())
        {
            full_ = true;
            return;
        }
        neighbours_[neighbourCount_++] = t;
    }
}

void HillSeams::findPlaces(std::span<const scene::GroundVertex> corners, std::span<uint32_t> placeOf)
{
    heads_.fill(-1);
    placeCount_ = 0;
    for (size_t i = 0; i < corners.size(); ++i)
    {
        const scene::GroundVertex& v = corners[i];
        placeOf[i] = kNoPlace;
        if (v.kind != kNear)
        {
            continue;
        }
        int32_t& head = heads_[static_cast<size_t>(squareOf(v.z) * kSide + squareOf(v.x))];
        for (int32_t p = head; p >= 0 && placeOf[i] == kNoPlace; p = places_[static_cast<size_t>(p)].next)
        {
            const Place& q = places_[static_cast<size_t>(p)];
            if (q.own.x == v.x && q.own.y == v.y && q.own.z == v.z && q.centreX == v.centreX && q.centreZ == v.centreZ)
            {
                placeOf[i] = static_cast<uint32_t>(p);
            }
        }
        if (placeOf[i] != kNoPlace)
        {
            continue;
        }
        if (placeCount_ == places_.size())
        {
            full_ = true;
            continue;
        }
        placeOf[i] = static_cast<uint32_t>(placeCount_);
        places_[placeCount_] = {
            {v.x, v.y, v.z, v.nx, v.ny, v.nz, v.shade}, v.centreX, v.centreZ, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, head};
        head = static_cast<int32_t>(placeCount_++);
    }
    for (size_t i = 0; i < neighbourCount_; ++i)
    {
        say(neighbours_[i]);
    }
}

void HillSeams::gather(std::span<const scene::GroundVertex> corners, std::span<const uint32_t> indices)
{
    for (size_t i = 0; i + 2 < indices.size(); i += 3)
    {
        if (corners[indices[i]].kind == kNear)
        {
            say(triangleOf(corners, indices.subspan(i, 3)));
        }
    }
}

void HillSeams::say(const Triangle& triangle)
{
    const auto& [a, b, c] = triangle.corners;
    const float x0 = least(a.x, b.x, c.x) - kReach;
    const float x1 = most(a.x, b.x, c.x) + kReach;
    const float z0 = least(a.z, b.z, c.z) - kReach;
    const float z1 = most(a.z, b.z, c.z) + kReach;
    for (int32_t z = squareOf(z0); z <= squareOf(z1); ++z)
    {
        for (int32_t x = squareOf(x0); x <= squareOf(x1); ++x)
        {
            for (int32_t p = heads_[static_cast<size_t>(z * kSide + x)]; p >= 0;
                 p = places_[static_cast<size_t>(p)].next)
            {
                Place& q = places_[static_cast<size_t>(p)];
                if ((q.centreX == triangle.centreX && q.centreZ == triangle.centreZ) || q.own.x < x0 || q.own.x > x1 ||
                    q.own.z < z0 || q.own.z > z1)
                {
                    continue;
                }
                float share[3] = {};
                const float d =
                    nearest({q.own.x, q.own.y, q.own.z}, {a.x, a.y, a.z}, {b.x, b.y, b.z}, {c.x, c.y, c.z}, share);
                if (d >= kReach)
                {
                    continue;
                }
                // Steep in the distance, so the nearest triangle says the most.
                const float w = (1.0f - d / kReach) * (1.0f - d / kReach);
                q.nx += w * (share[0] * a.nx + share[1] * b.nx + share[2] * c.nx);
                q.ny += w * (share[0] * a.ny + share[1] * b.ny + share[2] * c.ny);
                q.nz += w * (share[0] * a.nz + share[1] * b.nz + share[2] * c.nz);
                q.shade += w * (share[0] * a.shade + share[1] * b.shade + share[2] * c.shade);
                q.weight += w;
            }
        }
    }
}

void HillSeams::apply(std::span<scene::GroundVertex> corners, std::span<const uint32_t> placeOf)
{
    for (size_t i = 0; i < corners.size(); ++i)
    {
        if (placeOf[i] == kNoPlace)
        {
            continue;
        }
        const Place& p = places_[placeOf[i]];
        if (p.weight <= 0.0f)
        {
            continue;
        }
        const float w = p.weight > 1.0f ? 1.0f : p.weight; // the others together at most as much as its own
        const Vec3 n{p.own.nx + w * p.nx / p.weight, p.own.ny + w * p.ny / p.weight, p.own.nz + w * p.nz / p.weight};
        const float length = squareRoot(dot(n, n));
        if (length > 0.0f)
        {
            corners[i].nx = n.x / length;
            corners[i].ny = n.y / length;
            corners[i].nz = n.z / length;
        }
        corners[i].shade = (p.own.shade + w * p.shade / p.weight) / (1.0f + w);
    }
}

void makeReliefTile(std::span<uint8_t> rgba, std::span<float> work)
{
    constexpr size_t side = kReliefTile;
    if (rgba.size() < 4 * side * side || work.size() < 2 * side * side)
    {
        return;
    }
    const std::span<float> height = work.first(side * side);
    const std::span<float> tint = work.subspan(side * side, side * side);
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

} // namespace reborn::render::modern
