// The look of the modern picture's sea (.claude/docs/render-modern.md "The sea"): which of the ground's styles are
// water, the numbers its shader takes of a picture (the sky it mirrors, the sun's glint, its haze, the waves' places),
// where the map's far sea is and the tile of the waves, made by numbers alone. Portable, no GL.
#pragma once

#include "core/Pose.h"
#include "data/Map.h"
#include "data/PictureTables.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace reborn::scene
{
struct FrameSnapshot;
}

namespace reborn::render::modern
{

// Off: one colour, as the original's. Soft: the sky in it and the sun's glint, no waves. Waves: small waves besides.
// Strong: patches of wind and a little foam besides.
enum class Sea : uint8_t
{
    Off,
    Soft,
    Waves,
    Strong
};

// The ground's styles that are water (map.md "The format"): the sea, the rivers, the lakes, the shallow sea at a coast.
inline constexpr std::array<int16_t, 4> kWaterStyles{0, 3, 4, 6};

constexpr bool isWaterStyle(int32_t style)
{
    return style == kWaterStyles[0] || style == kWaterStyles[1] || style == kWaterStyles[2] || style == kWaterStyles[3];
}

// Their colours in the frame's palette, by which the shader knows them (each style has a colour of its own).
std::array<uint8_t, 4> waterColours(const data::PictureTables& tables);

// What the shader takes of a picture; colours 0 to 1.
struct SeaNumbers
{
    std::array<float, 3> skyLow{}; // the sky at the horizon and higher up
    std::array<float, 3> skyHigh{};
    std::array<float, 3> haze{};  // the sea far away
    std::array<float, 4> glint{}; // the sun's colour in it, and how much of it (0: no sun seen)
    // The eye's places in the waves' two layers and in the patches of wind (0 to 1 in the tile), with their drift.
    std::array<float, 4> waves{};
    std::array<float, 4> wind{};
};

// `seconds`: the flight's time at the picture's moment (the waves drift with it).
SeaNumbers seaNumbers(Sea sea, const core::fixed::Vector3i& eye, double seconds, const scene::FrameSnapshot& snapshot,
                      const data::PictureTables& tables);

// How the tile's layers lie on the sea: a place's metres north and west in km times (across, up) and turned; the
// shader has the same numbers.
struct WaveLayer
{
    double across = 0.0;
    double up = 0.0;
};

inline constexpr std::array<WaveLayer, 2> kWaveLayers{{{4.55, 2.65}, {1.13, -0.37}}};     // sides of 190 and 840 m
inline constexpr std::array<WaveLayer, 2> kWindLayers{{{0.071, 0.043}, {0.019, -0.031}}}; // of 12 and 28 km

// Where the whole map has sea, for the strip between the ground's reach and the horizon: a square picture of the
// regions around the world's middle (across: x, up: z), 255 for sea, by the regions' own polygons alone. Where the map
// has no region is sea, as in the simulation.
class SeaMask
{
public:
    static constexpr int32_t kRegions = 32;  // along a side, half of them on each side of the middle
    static constexpr size_t kPerRegion = 16; // pixels along a region's side: 4 km each
    static constexpr size_t kSide = kPerRegion * static_cast<size_t>(kRegions);

    void clear(); // sea everywhere
    // The region at (z, x), 0 to kRegions - 1 from the most eastern and the most southern: its water, the rest land.
    void set(int32_t z, int32_t x, const data::TerrainTile& tile);

    std::span<const uint8_t> pixels() const
    {
        return pixels_;
    }

private:
    std::array<uint8_t, kSide * kSide> pixels_{};
};

// The waves: a tile of slopes repeating in both ways. Red and green: the slope across and up (a half: none), of at
// most 1 and 1/4 at the root of the mean square; blue: twice the slope's square (at most 1), so that a smaller level of
// the texture still tells how much slope it no longer shows; alpha: a soft noise of its own.
inline constexpr size_t kWavesTile = 512;
void makeWavesTile(std::span<uint8_t> rgba, std::span<float> work); // 4 and 2 a pixel

} // namespace reborn::render::modern
