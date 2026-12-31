// The noise the modern picture's own textures are made of (the hills' relief, the smoke's billows): values by chance
// at a lattice's points, smooth between them, the lattice repeating so that a tile of it has no seam. By numbers
// alone: the same on every platform. Portable, no GL.
#pragma once

#include <cstdint>

namespace reborn::render::modern
{

// A value by chance (0 to 1) at a lattice's point, the lattice `cells` wide and repeating.
inline float noiseAt(int32_t x, int32_t y, int32_t cells, uint32_t seed)
{
    const uint32_t cx = static_cast<uint32_t>(((x % cells) + cells) % cells);
    const uint32_t cy = static_cast<uint32_t>(((y % cells) + cells) % cells);
    uint32_t h = (cx * 374761393u + cy * 668265263u) ^ (seed * 2246822519u);

    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;

    return static_cast<float>(h & 0xFFFF) / 65535.0f;
}

// The same between the points (x and y 0 or more, in cells).
inline float smoothNoise(float x, float y, int32_t cells, uint32_t seed)
{
    const int32_t ix = static_cast<int32_t>(x);
    const int32_t iy = static_cast<int32_t>(y);
    const auto ease = [](float t) { return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f); };
    const float fx = ease(x - static_cast<float>(ix));
    const float fy = ease(y - static_cast<float>(iy));
    const float a = noiseAt(ix, iy, cells, seed) * (1.0f - fx) + noiseAt(ix + 1, iy, cells, seed) * fx;
    const float b = noiseAt(ix, iy + 1, cells, seed) * (1.0f - fx) + noiseAt(ix + 1, iy + 1, cells, seed) * fx;

    return a * (1.0f - fy) + b * fy;
}

} // namespace reborn::render::modern
