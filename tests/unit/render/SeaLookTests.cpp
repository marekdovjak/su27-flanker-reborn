// The look of the modern picture's sea (src/render/modern/SeaLook.cpp; render-modern.md "The sea"): the waves' tile
// repeats and tells how steep it is at any size, the mask knows the map's water, the sun's glint goes with the sun and
// with the pilot's sight.
#include "render/modern/SeaLook.h"

#include "scene/FrameSnapshot.h"
#include "unit/Test.h"
#include "unit/data/MapSample.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <vector>

namespace data = reborn::data;
namespace modern = reborn::render::modern;
namespace scene = reborn::scene;

namespace
{
constexpr size_t kMask = modern::SeaMask::kSide;
constexpr int32_t kMiddle = modern::SeaMask::kRegions / 2;

// The mask's pixel of a region's own (z, x), both from its corner.
uint8_t held(const modern::SeaMask& mask, int32_t z, int32_t x, size_t row, size_t column)
{
    return mask.pixels()[(static_cast<size_t>(z) * modern::SeaMask::kPerRegion + row) * kMask +
                         static_cast<size_t>(x) * modern::SeaMask::kPerRegion + column];
}

// A region's block of the polygons given: a style and its points.
struct Region
{
    std::unique_ptr<reborn::test::MapBytes> bytes = std::make_unique<reborn::test::MapBytes>();
    data::MapRegion block;

    explicit Region(std::initializer_list<std::pair<uint16_t, std::vector<std::array<int16_t, 2>>>> polygons)
    {
        bytes->u16(0);

        const auto tile = bytes->beginTile(static_cast<uint16_t>(polygons.size()));

        for (const auto& [style, points] : polygons)
        {
            bytes->polygonAt(style, 100, points);
        }

        bytes->endTile(tile);
        REQUIRE(block.open(bytes->bytes()) == data::MapError::None);
    }
};

// Tables whose sky is one red band over one blue one, the water's styles in colours of their own.
data::PictureTables tables()
{
    data::PictureTables made;

    made.skyBandsHead = {3, 3};

    for (size_t i = 0; i < 4; ++i)
    {
        made.skyBands[i].colour = static_cast<uint8_t>(i);
        made.skyBands[i].colour2 = static_cast<uint8_t>(i);
    }

    for (size_t style = 0; style < data::kGroundStyles; ++style)
    {
        made.groundStyles[style].colour = static_cast<uint8_t>(0x30 + style);
    }

    return made;
}
} // namespace

TEST_CASE("the sea's waves: the tile goes over its edges, leans no way, and keeps how steep it is")
{
    constexpr size_t kSide = modern::kWavesTile;
    std::vector<uint8_t> tile(4 * kSide * kSide);
    std::vector<float> work(2 * kSide * kSide);

    modern::makeWavesTile(tile, work);

    double across = 0.0;
    double up = 0.0;
    double square = 0.0;
    double held = 0.0;
    int inside = 0; // the most two pixels side by side differ
    int edge = 0;
    bool steep = true;

    for (size_t y = 0; y < kSide; ++y)
    {
        for (size_t x = 0; x < kSide; ++x)
        {
            const auto red = [&](size_t px) { return static_cast<int>(tile[4 * (y * kSide + px % kSide)]); };
            const uint8_t* const pixel = &tile[4 * (y * kSide + x)];
            const double a = pixel[0] / 127.5 - 1.0;
            const double b = pixel[1] / 127.5 - 1.0;

            across += a;
            up += b;
            square += a * a + b * b;

            const double both = a * a + b * b < 0.5 ? a * a + b * b : 0.5; // the most the blue holds

            steep = steep && std::abs(pixel[2] / 510.0 - both) < 0.02;
            held += pixel[2] / 510.0;

            const int step = std::abs(red(x + 1) - red(x));
            int& kept = x + 1 == kSide ? edge : inside;

            kept = step > kept ? step : kept;
        }
    }

    constexpr double kPixels = kSide * kSide;

    CHECK(std::abs(across / kPixels) < 0.01);
    CHECK(std::abs(up / kPixels) < 0.01);
    CHECK(square / kPixels == doctest::Approx(0.0625).epsilon(0.03)); // 1/4 at the root of the mean
    CHECK(steep);
    CHECK(held / kPixels == doctest::Approx(square / kPixels).epsilon(0.01)); // so few are steeper that nothing is lost
    CHECK(edge > 0);
    CHECK(edge <= inside);
}

TEST_CASE("the sea's mask: the regions' water, sea where the map has no region")
{
    const auto mask = std::make_unique<modern::SeaMask>();

    mask->clear();
    CHECK(held(*mask, 0, 0, 0, 0) == 255);
    CHECK(held(*mask, kMiddle, kMiddle, 5, 5) == 255);

    // The half of low z sea, a square of land's style in it and a lake in the other half; the places in 4 m.
    const Region half({{0, {{-8192, -8192}, {-8192, 8192}, {0, 8192}, {0, -8192}}},
                       {1, {{-4096, -4096}, {-4096, 4096}, {-2048, 4096}, {-2048, -4096}}},
                       {4, {{2048, 0}, {2048, 2048}, {4096, 2048}, {4096, 0}}}});

    mask->set(kMiddle, kMiddle + 1, half.block.tile());

    for (size_t column = 0; column < modern::SeaMask::kPerRegion; ++column)
    {
        CAPTURE(column);
        CHECK(held(*mask, kMiddle, kMiddle + 1, 0, column) == 255);
        CHECK(held(*mask, kMiddle, kMiddle + 1, 7, column) == 255);
        CHECK(held(*mask, kMiddle, kMiddle + 1, 8, column) == 0);
        CHECK(held(*mask, kMiddle, kMiddle + 1, 10, column) == (column == 8 || column == 9 ? 255 : 0));
        CHECK(held(*mask, kMiddle, kMiddle, 8, column) == 255); // the region beside it
    }

    // A coast across the pixels: each holds its share.
    const Region corner({{0, {{-8192, -8192}, {-8192, 8192}, {8192, -8192}}}});

    mask->set(3, 4, corner.block.tile());
    CHECK(held(*mask, 3, 4, 0, 0) == 255);
    CHECK(held(*mask, 3, 4, 15, 15) == 0);
    CHECK(held(*mask, 3, 4, 7, 8) > 80);
    CHECK(held(*mask, 3, 4, 7, 8) < 175);

    // Past the mask nothing is written.
    mask->set(-1, 0, corner.block.tile());
    mask->set(0, modern::SeaMask::kRegions, corner.block.tile());
    CHECK(held(*mask, 0, 0, 15, 15) == 255);
    CHECK(held(*mask, 1, 0, 15, 15) == 255);
}

TEST_CASE("the sea's numbers: the sky's colours, the glint where the sun is seen and as the sight fades")
{
    const auto snapshot = std::make_unique<scene::FrameSnapshot>();
    const data::PictureTables made = tables();

    snapshot->palette[data::kGameColourBase] = {255, 0, 0};        // high in the sky
    snapshot->palette[data::kGameColourBase + 2] = {0, 0, 255};    // at the horizon
    snapshot->palette[data::kGameColourBase + 0x30] = {0, 255, 0}; // the sea's own
    snapshot->timeOfDay.sunDirection = {0, 0x2D41, 0x2D41};
    snapshot->timeOfDay.sunLight = 0x4000;
    snapshot->timeOfDay.cameraFlags = 2; // the sun is shown

    const reborn::core::fixed::Vector3i eye{0, 1000 * 32, 0};
    const auto numbers = [&](modern::Sea sea, double seconds = 0.0)
    { return modern::seaNumbers(sea, eye, seconds, *snapshot, made); };

    const modern::SeaNumbers day = numbers(modern::Sea::Soft);

    CHECK(day.skyHigh[0] == 1.0f);
    CHECK(day.skyLow[2] == 1.0f);
    CHECK(day.haze[1] + day.haze[2] == doctest::Approx(1.0f)); // between the sea and the sky
    CHECK(day.glint[3] > 0.0f);
    CHECK(numbers(modern::Sea::Waves).glint[3] > day.glint[3]);
    CHECK(numbers(modern::Sea::Strong).glint[3] > numbers(modern::Sea::Waves).glint[3]);

    // Low it is warmer, below the horizon there is none.
    snapshot->timeOfDay.sunDirection = {0, 0x0800, 0x3F7F};
    CHECK(numbers(modern::Sea::Soft).glint[2] < day.glint[2]);
    snapshot->timeOfDay.sunDirection = {0, -0x0800, 0x3F7F};
    CHECK(numbers(modern::Sea::Soft).glint[3] == 0.0f);
    snapshot->timeOfDay.sunDirection = {0, 0x2D41, 0x2D41};

    // Under the clouds, or with the sun not shown, none.
    snapshot->cloudLayer = true;
    snapshot->cloudHeight = 2000 * 32;
    CHECK(numbers(modern::Sea::Soft).glint[3] == 0.0f);
    snapshot->cloudLayer = false;
    snapshot->timeOfDay.cameraFlags = 0;
    CHECK(numbers(modern::Sea::Soft).glint[3] == 0.0f);
    snapshot->timeOfDay.cameraFlags = 2;

    // By the pilot's g toward black, or toward red, as the palette.
    snapshot->fade = 0x2000;
    CHECK(numbers(modern::Sea::Soft).glint[0] == doctest::Approx(0.5f * day.glint[0]));
    CHECK(numbers(modern::Sea::Soft).glint[1] == doctest::Approx(0.5f * day.glint[1]));
    snapshot->fade = -0x2000;
    CHECK(numbers(modern::Sea::Soft).glint[0] == doctest::Approx(1.0f));
    CHECK(numbers(modern::Sea::Soft).glint[1] == doctest::Approx(0.5f * day.glint[1]));
    snapshot->fade = 0;

    // The waves drift with the flight's time and stay where they are without it.
    CHECK(numbers(modern::Sea::Waves, 10.0).waves != numbers(modern::Sea::Waves).waves);

    for (const float place : numbers(modern::Sea::Strong, 5000.0).waves)
    {
        CHECK(place >= 0.0f);
        CHECK(place < 1.0f);
    }
}
