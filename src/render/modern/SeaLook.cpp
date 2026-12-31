#include "render/modern/SeaLook.h"

#include "render/modern/SkyBackdrop.h"
#include "scene/FrameSnapshot.h"
#include "scene/PictureLooks.h"
#include "scene/PoseSmoothing.h"

#include <array>

namespace reborn::render::modern
{

namespace
{

constexpr size_t kTile = kWavesTile;
constexpr double kTurn = 6.283185307179586;

// A number of 0 to 1 by its place and a seed.
float drawn(uint32_t a, uint32_t b, uint32_t seed)
{
    uint32_t h = a * 0x9E3779B1u ^ b * 0x85EBCA77u ^ seed * 0xC2B2AE3Du;

    h ^= h >> 15;
    h *= 0x2C1B3C6Du;
    h ^= h >> 12;
    h *= 0x297A2D39u;
    h ^= h >> 15;

    return static_cast<float>(h >> 8) / 16777216.0f;
}

// Noise between the corners of `cells` squares a side, going on over the tile's edges.
float noise(float u, float v, uint32_t cells, uint32_t seed)
{
    const uint32_t x = static_cast<uint32_t>(u);
    const uint32_t y = static_cast<uint32_t>(v);
    float fx = u - static_cast<float>(x);
    float fy = v - static_cast<float>(y);

    fx = fx * fx * (3.0f - 2.0f * fx);
    fy = fy * fy * (3.0f - 2.0f * fy);

    const auto at = [&](uint32_t i, uint32_t k) { return drawn((x + i) % cells, (y + k) % cells, seed); };
    const float low = at(0, 0) + (at(1, 0) - at(0, 0)) * fx;
    const float high = at(0, 1) + (at(1, 1) - at(0, 1)) * fx;

    return low + (high - low) * fy;
}

constexpr float kOne = 16384.0f;        // the directions' and the lights' 1
constexpr double kUnitsPerKm = 32000.0; // the world's
constexpr float kHazeSky = 0.58f;       // of the sky in the far sea, the rest its own colour
constexpr float kLowSun = 0.4f;         // the sine under which the glint turns warm
constexpr float kSettingSun = 0.05f;    // and under which it goes

float share(double v)
{
    const double w = v - static_cast<double>(static_cast<int64_t>(v));

    return static_cast<float>(w < 0.0 ? w + 1.0 : w);
}

} // namespace

std::array<uint8_t, 4> waterColours(const data::PictureTables& tables)
{
    std::array<uint8_t, 4> colours{};

    for (size_t i = 0; i < colours.size(); ++i)
    {
        colours[i] = static_cast<uint8_t>(tables.groundStyles[static_cast<size_t>(kWaterStyles[i])].colour +
                                          data::kGameColourBase);
    }

    return colours;
}

SeaNumbers seaNumbers(Sea sea, const core::fixed::Vector3i& eye, double seconds, const scene::FrameSnapshot& snapshot,
                      const data::PictureTables& tables)
{
    SeaNumbers n;

    // The eye's places in the tile's layers. The waves go north, a layer of the wind with them.
    const double x = eye.x / kUnitsPerKm;
    const double z = eye.z / kUnitsPerKm;

    const auto placed =
        [&](std::array<float, 4>& out, const std::array<WaveLayer, 2>& layers, const std::array<double, 2>& drift)
    {
        for (size_t i = 0; i < layers.size(); ++i)
        {
            out[2 * i] = share(x * layers[i].across + z * layers[i].up - seconds * drift[i]);
            out[2 * i + 1] = share(-x * layers[i].up + z * layers[i].across);
        }
    };

    placed(n.waves, kWaveLayers, {0.025, 0.012});
    placed(n.wind, kWindLayers, {0.0004, 0.0});

    const auto unit = [](const data::Rgb& c) { return std::array<float, 3>{c.r / 255.0f, c.g / 255.0f, c.b / 255.0f}; };

    // The sky: its lowest band, and one a third of the way down to it.
    const scene::SkyBands bands(tables);
    const int32_t last = int32_t{tables.skyBandsHead.groundFirst} - 1;

    if (const data::SkyBandRecord* const low = bands.band(last))
    {
        n.skyLow = unit(scene::bandColour(tables, *low, snapshot.palette));
        n.skyHigh = n.skyLow;
    }

    if (const data::SkyBandRecord* const high = bands.band(last / 3))
    {
        n.skyHigh = unit(scene::bandColour(tables, *high, snapshot.palette));
    }

    const std::array<float, 3> own = unit(snapshot.palette[waterColours(tables)[0]]);

    for (size_t i = 0; i < 3; ++i)
    {
        n.haze[i] = own[i] + (n.skyLow[i] - own[i]) * kHazeSky;
    }

    // The sun's glint: where the sun is seen, warmer and weaker as it sets, and faded as the frame's palette is by the
    // pilot's g (scene.md "The palette").
    const sim::TimeOfDayState& day = snapshot.timeOfDay;
    const float high = static_cast<float>(day.sunDirection.y) / kOne;

    if (sea == Sea::Off || !sunSeen(eye.y, snapshot) || high <= 0.0f)
    {
        return n;
    }

    const float warm = high < kLowSun ? 1.0f - high / kLowSun : 0.0f;
    const float setting = high < kSettingSun ? high / kSettingSun : 1.0f;
    const float most = sea == Sea::Soft ? 0.55f : (sea == Sea::Waves ? 0.72f : 0.85f);
    const float faded = static_cast<float>(snapshot.fade < 0 ? -int32_t{snapshot.fade} : int32_t{snapshot.fade}) / kOne;
    const float red = snapshot.fade < 0 ? 1.0f : 0.0f;

    n.glint = {1.0f + (red - 1.0f) * faded, (0.98f - 0.20f * warm) * (1.0f - faded),
               (0.92f - 0.44f * warm) * (1.0f - faded), setting * static_cast<float>(day.sunLight) / kOne * most};

    return n;
}

void SeaMask::clear()
{
    pixels_.fill(255);
}

void SeaMask::set(int32_t z, int32_t x, const data::TerrainTile& tile)
{
    if (z < 0 || x < 0 || z >= kRegions || x >= kRegions)
    {
        return;
    }

    // Four by four places a pixel: a row's as bits, a polygon's by the even-odd rule.
    constexpr int32_t kFine = 4 * static_cast<int32_t>(kPerRegion);
    static_assert(kFine == 64);
    std::array<uint64_t, kFine> rows{};
    constexpr float kStep = 16384.0f / kFine; // of the region's side in its points' units (4 m)
    const auto placeOf = [](int32_t i) { return (static_cast<float>(i) + 0.5f) * kStep - 8192.0f; };
    data::TerrainItemCursor cursor = tile.items();
    data::TerrainItem item;

    while (cursor.next(item))
    {
        if (item.classId != data::MapClass::Polygon || !isWaterStyle(item.polygon().head().style))
        {
            continue;
        }

        const data::TerrainPolygon polygon = item.polygon();
        const int32_t count = polygon.head().count;

        for (int32_t row = 0; row < kFine; ++row)
        {
            const float up = placeOf(row);
            uint64_t bits = 0;

            for (int32_t i = 0, j = count - 1; i < count; j = i++)
            {
                const data::MapPointRecord a = polygon.point(i);
                const data::MapPointRecord b = polygon.point(j);

                if ((a.z > up) == (b.z > up))
                {
                    continue;
                }

                const float at = static_cast<float>(a.x) + (up - static_cast<float>(a.z)) *
                                                               static_cast<float>(b.x - a.x) /
                                                               static_cast<float>(b.z - a.z);

                // The places before the edge turn: inside with an odd number of edges after them.
                const float before = (at + 8192.0f) / kStep - 0.5f;
                const int32_t turned =
                    before <= 0.0f ? 0 : (before >= kFine ? kFine : static_cast<int32_t>(before) + 1);

                bits ^= turned >= kFine ? ~uint64_t{0} : (uint64_t{1} << turned) - 1;
            }

            rows[static_cast<size_t>(row)] |= bits;
        }
    }

    for (size_t row = 0; row < kPerRegion; ++row)
    {
        for (size_t column = 0; column < kPerRegion; ++column)
        {
            int32_t held = 0;

            for (size_t i = 0; i < 16; ++i)
            {
                held += static_cast<int32_t>((rows[4 * row + i / 4] >> (4 * column + i % 4)) & 1);
            }

            pixels_[(static_cast<size_t>(z) * kPerRegion + row) * kSide + static_cast<size_t>(x) * kPerRegion +
                    column] = static_cast<uint8_t>(held * 255 / 16);
        }
    }
}

void makeWavesTile(std::span<uint8_t> rgba, std::span<float> work)
{
    if (rgba.size() < 4 * kTile * kTile || work.size() < 2 * kTile * kTile)
    {
        return;
    }

    for (float& w : work)
    {
        w = 0.0f;
    }

    // A sine a pixel of the side long; a wave's place in it is a whole number.
    std::array<float, kTile> cosines{};

    for (size_t i = 0; i < kTile; ++i)
    {
        double s = 0.0;
        double c = 0.0;

        scene::smooth::sineCosine(kTurn * static_cast<double>(i) / kTile, s, c);
        cosines[i] = static_cast<float>(c);
    }

    // The waves: 6 to 90 along a side, as many of each length's octave, most of them running one way.
    constexpr uint32_t kWaves = 96;
    double square = 0.0;

    for (uint32_t w = 0; w < kWaves; ++w)
    {
        double length = 6.0;
        const double octaves = 3.9 * (w + drawn(w, 1, 5)) / kWaves;

        for (int i = 0; i < static_cast<int>(octaves); ++i)
        {
            length *= 2.0;
        }

        length *= 1.0 + (octaves - static_cast<int>(octaves));

        // Two draws added: more near the middle; up to 70 degrees to a side.
        const double way = (drawn(w, 2, 5) + drawn(w, 3, 5) - 1.0) * 1.25;
        double s = 0.0;
        double c = 0.0;

        scene::smooth::sineCosine(way, s, c);

        const int32_t across = static_cast<int32_t>(length * c + 0.5);
        const int32_t up = static_cast<int32_t>(length * s + (s < 0.0 ? -0.5 : 0.5));
        const double size = scene::smooth::squareRoot(static_cast<double>(across * across + up * up));
        const float much = 0.6f + 0.8f * drawn(w, 4, 5);
        const float slopeX = much * static_cast<float>(across / size);
        const float slopeY = much * static_cast<float>(up / size);
        const uint32_t phase = static_cast<uint32_t>(drawn(w, 6, 5) * kTile);

        square += 0.5 * much * much;

        for (size_t y = 0; y < kTile; ++y)
        {
            uint32_t at = phase + static_cast<uint32_t>(up) * static_cast<uint32_t>(y);

            for (size_t x = 0; x < kTile; ++x, at += static_cast<uint32_t>(across))
            {
                const float value = cosines[at % kTile];

                work[2 * (y * kTile + x)] += slopeX * value;
                work[2 * (y * kTile + x) + 1] += slopeY * value;
            }
        }
    }

    const float scale = 0.25f / static_cast<float>(scene::smooth::squareRoot(square));

    const auto byteOf = [](float v)
    {
        const float b = v * 255.0f + 0.5f;

        return static_cast<uint8_t>(b < 0.0f ? 0.0f : (b > 255.0f ? 255.0f : b));
    };

    for (size_t y = 0; y < kTile; ++y)
    {
        for (size_t x = 0; x < kTile; ++x)
        {
            const size_t i = y * kTile + x;
            const float across = work[2 * i] * scale;
            const float up = work[2 * i + 1] * scale;
            float soft = 0.0f;
            float share = 0.5f;
            uint32_t cells = 8;

            for (uint32_t octave = 0; octave < 5; ++octave, share *= 0.55f, cells *= 2)
            {
                soft += share * noise(static_cast<float>(x) / kTile * static_cast<float>(cells),
                                      static_cast<float>(y) / kTile * static_cast<float>(cells), cells, 31 + octave);
            }

            rgba[4 * i] = byteOf(0.5f + 0.5f * across);
            rgba[4 * i + 1] = byteOf(0.5f + 0.5f * up);
            rgba[4 * i + 2] = byteOf(2.0f * (across * across + up * up));
            rgba[4 * i + 3] = byteOf((soft / 1.08f - 0.5f) * 1.9f + 0.5f);
        }
    }
}

} // namespace reborn::render::modern
