// render/classic's world drawing (src/render/classic/WorldDraw.h) and the primitives recorded (Primitives.h) on tables
// and a map written here; every platform. Against the original's recorded frames: WorldDrawGameTests.cpp (the desktop,
// with the game and the reference frames).
#include "render/classic/Primitives.h"
#include "render/classic/WorldDraw.h"

#include "unit/Test.h"
#include "unit/data/MapSample.h"

#include <array>
#include <cstdint>
#include <optional>

using namespace reborn::render::classic;
using reborn::scene::TerrainBlocks;
using reborn::test::MapBytes;
namespace data = reborn::data;

namespace
{
constexpr int16_t kOne = 0x4000;

// The primitives handed over, kept by kind and place.
class Kept final : public PrimitiveSink
{
public:
    static constexpr size_t kMax = 512;

    void add(const Primitive& p) override
    {
        if (count < kMax)
        {
            all[count] = p;
            all[count].points = {};
            pointCount[count] = p.points.size();
            ++count;
        }
    }
    std::array<Primitive, kMax> all{};
    std::array<size_t, kMax> pointCount{};
    size_t count = 0;
};

// Map files by name (at most two), counting the look-ups.
class SampleFiles final : public reborn::sim::MapFiles
{
public:
    std::span<const uint8_t> mapFile(std::string_view name) override
    {
        ++lookUps;
        for (size_t i = 0; i < count; ++i)
        {
            if (names[i] == name)
            {
                return files[i].bytes();
            }
        }
        return {};
    }
    std::array<std::string_view, 2> names{};
    std::array<MapBytes, 2> files{};
    size_t count = 0;
    size_t lookUps = 0;
};

// The tables of these tests: two sky bands and two of the ground, a style, the patterns, the tile tree's radii.
void sampleTables(data::PictureTables& t)
{
    t = data::PictureTables{};
    t.skyBandsHead = {2, 2};
    t.skyBands[0] = {0x2000, 1, 2, 0};
    t.skyBands[1] = {0, 3, 4, 0};
    t.skyBands[2] = {0, 5, 6, 0};
    t.skyBands[3] = {0, 7, 8, 0};
    for (auto& pattern : t.fillPatterns)
    {
        pattern.fill(0xFF);
    }
    t.groundStyles[0] = {0, 20, 21, 0xFF, 0, 0x7F00};
    const std::array<uint16_t, data::kTileLevels> radii{5800, 2937, 1475, 775, 450, 312, 275};
    t.tileRadii = radii;
}

// A region at block (0, 0) whose tile holds one polygon of style 0: a square of 2000 x 2000 units (4 m each at the
// region's level) around the region's centre.
void writeRegion(MapBytes& region)
{
    region.clear();
    region.u16(0); // no heights
    const MapBytes::TileMark tile = region.beginTile(1);
    const size_t at = region.beginRecord(0x2005);
    region.u16(0); // the style
    region.u16(0); // a word
    region.u16(8); // the detail size: filled
    region.u16(4); // the points (z, x)
    const int16_t square[4][2] = {{-1000, -1000}, {1000, -1000}, {1000, 1000}, {-1000, 1000}};
    for (const auto& p : square)
    {
        region.u16(static_cast<uint16_t>(p[0]));
        region.u16(static_cast<uint16_t>(p[1]));
    }
    region.endRecord(at);
    region.endTile(tile);
}

// The view of these tests: the whole 640 x 480 target, the corners of a 90 degrees wide view.
WorldView sampleView()
{
    WorldView v;
    v.left = 0;
    v.top = 0;
    v.width = 640;
    v.height = 480;
    v.right = 639;
    v.bottom = 479;
    v.cornerLeft = -10000;
    v.cornerTop = -7500;
    v.cornerRight = 10000;
    v.cornerBottom = 7500;
    v.cornerDistance = 10000;
    v.pose.position = {0x100000, 32000, 0x100000};
    return v;
}

// The drawing's objects, large: on the heap, a scene per case. A Symbian thread's stack is small, and B's converter
// bounds a program's static data (build.md "Traps").
struct SceneData
{
    SampleFiles files;
    std::array<uint8_t, 640 * 480> target{};
    Kept kept;
    data::PictureTables tables;
    std::optional<TerrainBlocks> blocks;
    std::optional<WorldDraw> draw;
};

class Scene
{
public:
    Scene() : data_(new SceneData) {}
    ~Scene()
    {
        delete data_;
    }
    Scene(const Scene&) = delete;
    Scene& operator=(const Scene&) = delete;

    SceneData* operator->()
    {
        return data_;
    }

    // A drawing of the sample tables over the scene's files, with or without a sun's picture.
    WorldDraw& freshDraw(std::span<const uint8_t> sun = {})
    {
        data_->draw.reset();
        TerrainBlocks& blocks = data_->blocks.emplace(data_->files);
        sampleTables(data_->tables);
        return data_->draw.emplace(data_->tables, blocks, sun);
    }

    WorldDrawResult drawInto(const WorldView& view)
    {
        data_->target.fill(0xFF);
        data_->kept.count = 0;
        Rasteriser raster;
        raster.setTarget({data_->target.data(), static_cast<uint32_t>(data_->target.size()), 640});
        Painter painter(raster, &data_->kept);
        return data_->draw->draw(view, painter);
    }

private:
    SceneData* data_;
};
} // namespace

TEST_CASE("primitives: the hash, the kinds and a record laid out as the recorder's")
{
    CHECK(primitiveHash({}) == 2166136261u);
    const std::array<uint8_t, 1> a{'a'};
    CHECK(primitiveHash(a) == 0xE40C292Cu);
    const std::array<uint8_t, 1> reversed{0x86}; // 'a' = 0x61 with its bits reversed
    CHECK(primitiveHash(reversed, true) == 0xE40C292Cu);

    const std::span<const data::FrameKindSpec> kinds = framePrimitiveKinds();
    REQUIRE(kinds.size() == 10);
    CHECK(kinds[0].name == "polygon");
    CHECK(kinds[1].name == "line");
    CHECK(kinds[3].name == "pixel");
    CHECK(kinds[4].name == "symbol");
    CHECK(kinds[6].name == "picture");
    CHECK(kinds[9].name == "stamp");
    CHECK(kinds[0].fields.size() == 11);
    CHECK(kinds[0].pointFields.size() == 2);

    Primitive p;
    p.kind = PrimitiveKind::Polygon;
    p.centreX = 320;
    p.centreY = 240;
    p.clip = {0, 0, 639, 461};
    p.colour = 195;
    p.colour2 = 10;
    p.fill = 1;
    p.pattern = ~uint64_t{0};
    const std::array<Corner, 2> corners{Corner{-321, 241}, Corner{5, -6}};
    p.points = corners;
    data::FrameValues values;
    std::array<uint8_t, 64> points{};
    size_t pointBytes = 0;
    REQUIRE(framePrimitiveRecord(p, values, points, pointBytes));
    const std::span<const uint8_t> b = values.bytes();
    REQUIRE(b.size() == 24); // the state 13, colour, colour2, fill, the pattern 8
    CHECK(b[0] == 1);        // the target: the frame
    CHECK((b[1] | (b[2] << 8)) == 320);
    CHECK((b[11] | (b[12] << 8)) == 461);
    CHECK(b[13] == 195);
    CHECK(b[14] == 10);
    CHECK(b[15] == 1);
    CHECK(b[16] == 0xFF);
    CHECK(b[23] == 0xFF);
    REQUIRE(pointBytes == 8);
    CHECK(static_cast<int16_t>(points[0] | (points[1] << 8)) == -321);
    CHECK(static_cast<int16_t>(points[6] | (points[7] << 8)) == -6);

    p.kind = PrimitiveKind::Count; // no kind
    CHECK_FALSE(framePrimitiveRecord(p, values, points, pointBytes));
}

TEST_CASE("primitives: a painter hands over each call with its state, then draws it")
{
    static std::array<uint8_t, 64 * 32> target{};
    Rasteriser raster;
    raster.setTarget({target.data(), static_cast<uint32_t>(target.size()), 64});
    raster.setViewCentre(32, 16);
    raster.setClipRect({0, 0, 63, 31});
    Scene scene;
    Kept& kept = scene->kept;
    kept.count = 0;
    Painter painter(raster, &kept);

    raster.setColour(40);
    raster.setColour2(41);
    raster.setFillMode(0);
    const std::array<uint8_t, 8> pattern{1, 2, 3, 4, 5, 6, 7, 8};
    painter.setPattern(pattern.data());
    painter.setDepth(0x7F00);
    const std::array<Corner, 3> triangle{Corner{-10, -5}, Corner{10, -5}, Corner{0, 5}};
    painter.polygon(3, triangle);
    REQUIRE(kept.count == 1);
    CHECK(kept.all[0].kind == PrimitiveKind::Polygon);
    CHECK(kept.all[0].centreX == 32);
    CHECK(kept.all[0].colour == 40);
    CHECK(kept.all[0].colour2 == 41);
    CHECK(kept.all[0].pattern == 0x0807060504030201u);
    CHECK(kept.all[0].depth == 0x7F00);
    CHECK(kept.pointCount[0] == 3);
    CHECK(target[16 * 64 + 32] == 40); // drawn

    painter.pixel(1, 1, 7); // a pixel's colour is its own
    CHECK(kept.all[1].kind == PrimitiveKind::Pixel);
    CHECK(kept.all[1].colour == 7);
    CHECK(target[17 * 64 + 33] == 7);

    painter.lineClipped(-30, -15, 30, 15);
    CHECK(kept.all[2].kind == PrimitiveKind::Line);
    CHECK(kept.all[2].x2 == 30);

    // A symbol: its rows hashed as drawn (the file's bits reversed), the same before and after its first drawing
    // prepared it in place.
    std::array<uint8_t, 11> symbol{3, 0, 1, 0, 0, 0, 0, 0, 1, 0, 0xA0};
    const std::array<Corner, 2> at{Corner{0, 0}, Corner{4, 4}};
    painter.points(2, at, symbol);
    REQUIRE(kept.count == 5);
    const std::array<uint8_t, 1> drawn{0x05};
    CHECK(kept.all[3].kind == PrimitiveKind::Symbol);
    CHECK(kept.all[3].width == 3);
    CHECK(kept.all[3].height == 1);
    CHECK(kept.all[3].rowBytes == 1);
    CHECK(kept.all[3].hash == primitiveHash(drawn));
    CHECK(kept.all[4].hash == primitiveHash(drawn));
    CHECK(kept.all[4].x == 4);

    painter.markers(2, at, 9);
    CHECK(kept.count == 7);
    CHECK(kept.all[6].kind == PrimitiveKind::Pixel);
    CHECK(kept.all[6].colour == 9);

    // Without a sink it only draws.
    Painter quiet(raster, nullptr);
    quiet.pixel(2, 2, 8);
    CHECK(kept.count == 7);
    CHECK(target[18 * 64 + 34] == 8);
}

TEST_CASE("world drawing: the map's blocks kept apart, read once each")
{
    Scene scene;
    SampleFiles& files = scene->files;
    files.count = 1;
    files.names[0] = "000000.map";
    writeRegion(files.files[0]);
    files.lookUps = 0;
    TerrainBlocks& blocks = scene->blocks.emplace(files);
    const data::MapRegion* region = blocks.region(5, 7); // rounded to its region
    REQUIRE(region != nullptr);
    CHECK(region->tile().present());
    CHECK(blocks.region(0, 0) == region);
    CHECK(files.lookUps == 1);
    CHECK(blocks.region(0x10, 0) == nullptr); // absent, asked once
    CHECK(blocks.region(0x10, 0) == nullptr);
    CHECK(files.lookUps == 2);
    CHECK(blocks.subBlock(0, 0) == nullptr);
    CHECK(blocks.error() == data::MapError::None);
}

TEST_CASE("world drawing: the sky's and the ground's bands cover the view, far to near")
{
    Scene scene;
    WorldDraw& draw = scene.freshDraw();
    WorldView view = sampleView();
    view.pose.axes = reborn::core::fixed::identityAxes();
    view.pose.axes.axis[1] = {0, static_cast<int16_t>(-kOne), 0}; // level: right, down, ahead
    (void)scene.drawInto(view);
    CHECK(draw.camera().halfWidth == 321);
    REQUIRE(scene->kept.count >= 2);
    size_t left = 0;
    for (const uint8_t pixel : scene->target)
    {
        left += pixel == 0xFF ? 1 : 0;
    }
    CHECK(left == 0);
    // Every band a filled polygon in its colours (the engine's + 10), nothing else without a map.
    for (size_t i = 0; i < scene->kept.count; ++i)
    {
        CHECK(scene->kept.all[i].kind == PrimitiveKind::Polygon);
        CHECK(scene->kept.all[i].fill == 1);
        CHECK(scene->kept.all[i].colour >= 11);
        CHECK(scene->kept.all[i].colour <= 17);
    }
    // The farthest first: the ground's bands below the horizon (0x7FFE) before the sky's.
    CHECK(scene->kept.all[0].depth == 0x7FFE);
    CHECK(scene->kept.all[scene->kept.count - 1].depth < 0x7FFE);
    CHECK(scene->target[0] == 11);         // the top row the sky's first band
    CHECK(scene->target[479 * 640] == 15); // the first ground band: its level (-altitude / 2) below the view's bottom
}

TEST_CASE("world drawing: a tile's polygon by its style, nearer than the bands")
{
    Scene scene;
    scene->files.count = 1;
    scene->files.names[0] = "000000.map";
    writeRegion(scene->files.files[0]);
    WorldDraw& draw = scene.freshDraw();
    WorldView view = sampleView();
    // Looking straight down from 1000 m over the region's centre: right, down the screen towards -z, ahead down.
    view.pose.axes.axis[0] = {kOne, 0, 0};
    view.pose.axes.axis[1] = {0, 0, static_cast<int16_t>(-kOne)};
    view.pose.axes.axis[2] = {0, static_cast<int16_t>(-kOne), 0};
    (void)scene.drawInto(view);
    size_t found = scene->kept.count;
    for (size_t i = 0; i < scene->kept.count; ++i)
    {
        if (scene->kept.all[i].kind == PrimitiveKind::Polygon && scene->kept.all[i].colour == 30)
        {
            found = i;
        }
    }
    REQUIRE(found < scene->kept.count);
    const Primitive& polygon = scene->kept.all[found];
    CHECK(polygon.fill == 0);
    CHECK(polygon.colour2 == 31);
    CHECK(polygon.depth == 0x7F00);
    CHECK(found == scene->kept.count - 1); // the nearest
    CHECK(scene->target[240 * 640 + 320] == 30);
    for (size_t k = 0; k < static_cast<size_t>(WorldAnomaly::Count); ++k)
    {
        CHECK(draw.anomalies(static_cast<WorldAnomaly>(k)) == 0);
    }
}

TEST_CASE("world drawing: the sun straight ahead, its glare and its picture")
{
    Scene scene;
    static const std::array<uint8_t, 10> sun{0x49, 0x00, 2, 0, 2, 0, 50, 51, 52, 53}; // form 0, 2 x 2
    (void)scene.freshDraw(sun);
    WorldView view = sampleView();
    view.pose.axes = reborn::core::fixed::identityAxes();
    view.pose.axes.axis[1] = {0, static_cast<int16_t>(-kOne), 0};
    view.sunDirection = {0, 0, kOne};
    view.sunHeight = kOne;
    view.cameraFlags = 2;
    // ((0x4000 - 0x3C23) << 14) / 0x4AA = 13571, times the sun's height >> 14.
    CHECK(scene.drawInto(view).glare == 13571);
    size_t pictures = 0;
    for (size_t i = 0; i < scene->kept.count; ++i)
    {
        if (scene->kept.all[i].kind == PrimitiveKind::Picture)
        {
            ++pictures;
            CHECK(scene->kept.all[i].x == 0);
            CHECK(scene->kept.all[i].y == 0);
            CHECK(scene->kept.all[i].depth == 0x7F9B);
            CHECK(scene->kept.all[i].size == 10);
        }
    }
    CHECK(pictures == 1);

    // Below a cloud layer's top the sun is not drawn and gives no glare.
    view.cloudLayer = true;
    view.cloudHeight = 32000;
    CHECK(scene.drawInto(view).glare == 0);
    for (size_t i = 0; i < scene->kept.count; ++i)
    {
        CHECK(scene->kept.all[i].kind != PrimitiveKind::Picture);
    }
}
