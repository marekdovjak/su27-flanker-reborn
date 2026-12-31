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
            all[count].colours = {};
            pointCount[count] = p.points.size();
            colourCount[count] = p.colours.size();

            for (size_t i = 0; i < p.colours.size() && i < colours[count].size(); ++i)
            {
                colours[count][i] = p.colours[i];
            }

            ++count;
        }
    }

    std::array<Primitive, kMax> all{};
    std::array<size_t, kMax> pointCount{};
    std::array<size_t, kMax> colourCount{};
    std::array<std::array<uint8_t, 12>, kMax> colours{};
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

    WorldDrawResult drawInto(const WorldView& view, PaintDriver driver = PaintDriver::Software)
    {
        data_->target.fill(0xFF);
        data_->kept.count = 0;

        Rasteriser raster;

        raster.setTarget({data_->target.data(), static_cast<uint32_t>(data_->target.size()), 640});

        Painter painter(raster, &data_->kept, driver);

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

    REQUIRE(kinds.size() == 10); // classic flat's frames: the recorder's kinds only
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

TEST_CASE("primitives: the smooth driver's kinds and their records")
{
    const std::span<const data::FrameKindSpec> kinds = framePrimitiveKinds(true);

    REQUIRE(kinds.size() == static_cast<size_t>(PrimitiveKind::Count));

    for (size_t i = 0; i < framePrimitiveKinds().size(); ++i)
    {
        CHECK(kinds[i].name == framePrimitiveKinds()[i].name); // classic flat's first, in their order
    }

    CHECK(kinds[static_cast<size_t>(PrimitiveKind::SmoothPolygon)].name == "polygon.smooth");
    CHECK(kinds[static_cast<size_t>(PrimitiveKind::SmokePolygon)].name == "polygon.smoke");
    CHECK(kinds[static_cast<size_t>(PrimitiveKind::Polyline)].name == "polyline");
    CHECK(kinds[static_cast<size_t>(PrimitiveKind::Marker)].name == "marker");
    CHECK(kinds[static_cast<size_t>(PrimitiveKind::Point)].name == "point");
    CHECK(kinds[static_cast<size_t>(PrimitiveKind::SmoothPolygon)].pointFields.size() == 3);

    // A smooth polygon: the polygon's record, each corner x, y and its colour.
    Primitive p;

    p.kind = PrimitiveKind::SmoothPolygon;
    p.colour = 30;

    const std::array<Corner, 3> corners{Corner{1, 2}, Corner{-3, 4}, Corner{5, -6}};
    const std::array<uint8_t, 3> colours{200, 201, 202};

    p.points = corners;
    p.colours = colours;

    data::FrameValues values;
    std::array<uint8_t, 64> points{};
    size_t pointBytes = 0;

    REQUIRE(framePrimitiveRecord(p, values, points, pointBytes));
    CHECK(values.bytes().size() == 24);
    REQUIRE(pointBytes == 15);
    CHECK(points[4] == 200);
    CHECK(static_cast<int16_t>(points[5] | (points[6] << 8)) == -3);
    CHECK(points[14] == 202);

    // A polyline: its colour, its closing argument, its points.
    p.kind = PrimitiveKind::Polyline;
    p.closed = 1;
    REQUIRE(framePrimitiveRecord(p, values, points, pointBytes));
    CHECK(values.bytes().size() == 13 + 1 + 4);
    CHECK(values.bytes()[14] == 1);
    CHECK(pointBytes == 12);
}

TEST_CASE("primitives: the smooth driver hands its calls over and draws nothing; its fallback draws them")
{
    static std::array<uint8_t, 64 * 32> target{};

    target.fill(0);

    Rasteriser raster;

    raster.setTarget({target.data(), static_cast<uint32_t>(target.size()), 64});
    raster.setViewCentre(32, 16);
    raster.setClipRect({0, 0, 63, 31});

    Scene scene;
    Kept& kept = scene->kept;

    kept.count = 0;

    const std::array<uint8_t, 8> pattern{0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
    const std::array<Corner, 3> triangle{Corner{-10, -5}, Corner{10, -5}, Corner{0, 5}};
    const std::array<uint8_t, 3> colours{50, 51, 52};

    Painter smooth(raster, &kept, PaintDriver::Smooth);

    CHECK(smooth.smooth());
    raster.setColour(40);
    raster.setFillMode(0);
    smooth.setPattern(pattern.data());
    smooth.polygon(3, triangle);
    smooth.smoothPolygon(3, triangle, colours);
    smooth.markSmoke();
    smooth.polygon(3, triangle); // the smoke's fan, the flag cleared
    CHECK_FALSE(smooth.smokeMarked());
    smooth.polygon(3, triangle);
    smooth.polyline(3, triangle, 1);
    smooth.markers(2, triangle, 9);

    std::array<uint8_t, 11> symbol{3, 0, 1, 0, 0, 0, 0, 0, 1, 0, 0xA0};

    smooth.points(1, triangle, symbol);
    smooth.pixel(1, 1, 7);
    smooth.lineClipped(-30, -15, 30, 15);
    REQUIRE(kept.count == 10);
    CHECK(kept.all[0].kind == PrimitiveKind::Polygon);
    CHECK(kept.all[1].kind == PrimitiveKind::SmoothPolygon);
    CHECK(kept.colourCount[1] == 3);
    CHECK(kept.colours[1][2] == 52);
    CHECK(kept.all[2].kind == PrimitiveKind::SmokePolygon);
    CHECK(kept.all[3].kind == PrimitiveKind::Polygon);
    CHECK(kept.all[4].kind == PrimitiveKind::Polyline);
    CHECK(kept.all[4].closed == 1);
    CHECK(kept.pointCount[4] == 3);
    CHECK(kept.all[5].kind == PrimitiveKind::Marker);
    CHECK(kept.all[5].colour == 9);
    CHECK(kept.all[6].kind == PrimitiveKind::Marker);
    CHECK(kept.all[7].kind == PrimitiveKind::Point);
    CHECK(kept.all[7].colour == 40);
    CHECK(kept.all[7].width == 3);
    CHECK(kept.all[8].kind == PrimitiveKind::Pixel);
    CHECK(kept.all[9].kind == PrimitiveKind::Line);

    size_t drawn = 0;

    for (const uint8_t pixel : target)
    {
        drawn += pixel != 0 ? 1 : 0;
    }

    CHECK(drawn == 0);

    // The fallback (the cockpit view): the smooth polygon filled as a polygon in the colour set, the smoke's flag
    // kept, every call drawn.
    kept.count = 0;

    Painter fallback(raster, &kept, PaintDriver::SmoothSoftware);

    CHECK(fallback.smooth());
    fallback.setPattern(pattern.data());
    raster.setColour(41);
    raster.setFillMode(6);
    fallback.smoothPolygon(3, triangle, colours);
    CHECK(kept.all[0].kind == PrimitiveKind::Polygon);
    CHECK(target[16 * 64 + 32] == 41);
    fallback.markSmoke();
    fallback.polygon(3, triangle);
    CHECK(kept.all[1].kind == PrimitiveKind::Polygon);
    CHECK(fallback.smokeMarked());
    fallback.polyline(3, triangle, 1); // as the software's lines
    CHECK(kept.count == 5);
    CHECK(kept.all[4].kind == PrimitiveKind::Line);
    fallback.markers(1, triangle, 9);
    CHECK(kept.all[5].kind == PrimitiveKind::Pixel);

    // The software driver: the scene's choices its own, the flag has no effect.
    kept.count = 0;

    Painter software(raster, &kept);

    CHECK_FALSE(software.smooth());
    software.markSmoke();
    software.polygon(3, triangle);
    CHECK(kept.all[0].kind == PrimitiveKind::Polygon);
}

TEST_CASE("primitives: how the smooth driver draws each call")
{
    Primitive p;

    p.kind = PrimitiveKind::Polygon;
    p.centreX = 320;
    p.centreY = 240;
    p.colour = 30;

    const std::array<Corner, 4> square{Corner{-10, -10}, Corner{10, -10}, Corner{10, 10}, Corner{-10, 10}};

    p.points = square;

    SmoothLook look = smoothLook(p);

    CHECK(look.shape == SmoothShape::Polygon);
    CHECK(look.entry == 30);
    CHECK_FALSE(look.blend);
    CHECK_FALSE(look.stipple);
    CHECK(look.first == 0);
    CHECK(look.count == 4);
    CHECK(look.offsetX == 0);
    CHECK(look.offsetY == 0);

    p.fill = 6;
    CHECK(smoothLook(p).stipple);
    p.fill = 1;
    p.pattern = 0x0000000000000F0Fu; // 8 of the first 16 bits: alpha 136
    look = smoothLook(p);
    CHECK(look.blend);
    CHECK(look.alpha == 136);
    p.pattern = ~uint64_t{0}; // all 16: 272, its low byte
    CHECK(smoothLook(p).alpha == 16);
    p.fill = 2; // transparent: blended too
    CHECK(smoothLook(p).blend);

    // The first corner left out when it lies on its neighbours' column, or (else) on their row.
    const std::array<Corner, 4> column{Corner{0, 0}, Corner{0, 10}, Corner{10, 10}, Corner{0, -10}};

    p.points = column;
    CHECK(smoothLook(p).first == 1);
    CHECK(smoothLook(p).count == 3);

    const std::array<Corner, 4> row{Corner{0, 0}, Corner{10, 0}, Corner{10, 10}, Corner{-10, 0}};

    p.points = row;
    CHECK(smoothLook(p).first == 1);

    const std::array<Corner, 4> notOnRow{Corner{0, 0}, Corner{0, 10}, Corner{10, 10}, Corner{5, 0}};

    p.points = notOnRow; // the same column but not the last's: the row is not asked
    CHECK(smoothLook(p).first == 0);

    // Wholly beyond one side of the window: nothing.
    const std::array<Corner, 3> right{Corner{321, -500}, Corner{400, 0}, Corner{500, 500}};

    p.points = right;
    CHECK(smoothLook(p).shape == SmoothShape::None);

    const std::array<Corner, 3> across{Corner{-500, -500}, Corner{500, 0}, Corner{0, 500}};

    p.points = across;
    CHECK(smoothLook(p).shape == SmoothShape::Polygon);

    // A colour below the base reads past the palette's 256 entries.
    p.colour = 3;
    CHECK(smoothLook(p).entry == 259);

    // The smoke's fan, the shaded polygon, a marker's and a span's colour taken as an engine colour.
    p.kind = PrimitiveKind::SmokePolygon;
    p.colour = 30;
    CHECK(smoothLook(p).shape == SmoothShape::Fan);
    p.kind = PrimitiveKind::SmoothPolygon;
    CHECK(smoothLook(p).shape == SmoothShape::Shaded);
    CHECK(smoothLook(p).count == 3);
    p.kind = PrimitiveKind::Marker;
    p.colour = 7;
    p.centreX = 100;
    look = smoothLook(p);
    CHECK(look.shape == SmoothShape::Points);
    CHECK(look.entry == 17);
    CHECK(look.pointSize == 1);
    CHECK(look.offsetX == -220);
    p.kind = PrimitiveKind::Pixel;
    look = smoothLook(p);
    CHECK(look.entry == 17);
    CHECK(look.offsetX == 0); // a span: no view centre
    p.kind = PrimitiveKind::Point;
    p.colour = 30;
    CHECK(smoothLook(p).pointSize == 2);
    CHECK(smoothLook(p).entry == 30);
    p.kind = PrimitiveKind::Polyline;
    p.points = right;
    CHECK(smoothLook(p).shape == SmoothShape::None);
    p.points = across;
    CHECK(smoothLook(p).shape == SmoothShape::LineStrip);
    p.kind = PrimitiveKind::Line;
    CHECK(smoothLook(p).shape == SmoothShape::Lines);
    p.kind = PrimitiveKind::Text;
    CHECK(smoothLook(p).shape == SmoothShape::None);

    // A view centred across but not down: its polygons, polylines and points unmoved, its lines and smoke moved.
    p.centreX = 320;
    p.centreY = 231;
    p.points = square;

    for (const PrimitiveKind kind : {PrimitiveKind::Polygon, PrimitiveKind::SmoothPolygon, PrimitiveKind::Polyline,
                                     PrimitiveKind::Point, PrimitiveKind::Marker})
    {
        p.kind = kind;
        CHECK(smoothLook(p).offsetY == 0);
    }

    for (const PrimitiveKind kind : {PrimitiveKind::SmokePolygon, PrimitiveKind::Line})
    {
        p.kind = kind;
        CHECK(smoothLook(p).offsetY == -9);
    }

    p.centreX = 321;
    p.kind = PrimitiveKind::Polygon;
    CHECK(smoothLook(p).offsetY == -9);

    // The fan's middle: its corners' box's centre, after the first corner is left out.
    const std::array<Corner, 4> fan{Corner{-7, 0}, Corner{-7, 9}, Corner{20, 3}, Corner{-7, -4}};

    p.points = fan;
    p.kind = PrimitiveKind::SmokePolygon;
    look = smoothLook(p);
    CHECK(look.first == 1);
    CHECK(look.centre.x == 6);
    CHECK(look.centre.y == 2);
}

TEST_CASE(
    "primitives: the smooth driver's stipples: a new pattern set at once, the remembered one moved by a cached one")
{
    SmoothStipples s;
    const uint64_t a = 0x1111111111111111u;
    const uint64_t b = 0x2222222222222222u;
    const uint64_t c = 0x3333333333333333u;

    CHECK(s.use(a) == a);
    CHECK(s.use(b) == b); // new: set, the remembered place still a's
    CHECK(s.use(a) == b); // a's place is the remembered one: not set again, b's stipple stays (the slip)
    CHECK(s.use(b) == b);
    CHECK(s.use(c) == c);
    CHECK(s.use(b) == c); // b's place is the remembered one now: c's stipple stays
    CHECK(s.use(a) == a); // a's place 0: moved

    // 16 places, then each new one in the last place, never found again.
    for (uint64_t i = 0; i < 20; ++i)
    {
        CHECK(s.use(0x100 + i) == 0x100 + i);
    }

    const std::array<uint8_t, 128> mask = SmoothStipples::mask(0x0807060504030201u);

    CHECK(mask[0] == 1);
    CHECK(mask[3] == 1);
    CHECK(mask[4] == 2);
    CHECK(mask[31] == 8);
    CHECK(mask[32] == 1);
    CHECK(mask[127] == 8);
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

TEST_CASE("world drawing: the smooth driver's bands: the next band's colour at a slice's new corners")
{
    Scene scene;

    (void)scene.freshDraw();

    WorldView view = sampleView();

    view.pose.axes = reborn::core::fixed::identityAxes();
    view.pose.axes.axis[1] = {0, static_cast<int16_t>(-kOne), 0};
    view.pose.position.y = 2000; // low: the first ground band's level near the horizon, the last one in view
    (void)scene.drawInto(view, PaintDriver::Smooth);

    const Kept& kept = scene->kept;

    REQUIRE(kept.count >= 2);

    size_t smooth = 0;

    for (size_t i = 0; i < kept.count; ++i)
    {
        const Primitive& p = kept.all[i];
        const uint8_t own = static_cast<uint8_t>(p.colour - kColourBase);

        if (p.kind == PrimitiveKind::SmoothPolygon)
        {
            ++smooth;

            const size_t n = kept.colourCount[i];

            REQUIRE(n == kept.pointCount[i]);
            REQUIRE(n >= 3);
            REQUIRE(n <= kept.colours[i].size());

            // The next band's colour: the bands' colours are 1, 3, 5, 7 from the top.
            CHECK(kept.colours[i][0] == own + 2);
            CHECK(kept.colours[i][n - 1] == own + 2);

            for (size_t k = 1; k + 1 < n; ++k)
            {
                CHECK(kept.colours[i][k] == own);
            }
        }
        else
        {
            // Flat: the last ground band (no colour after the table), or a band filling the view.
            CHECK(p.kind == PrimitiveKind::Polygon);
            CHECK(p.fill == 0);
            CHECK(own == 7);
        }
    }

    CHECK(smooth >= 2);
    CHECK(kept.count == smooth + 1); // one flat: the last band

    for (const uint8_t pixel : scene->target)
    {
        CHECK(pixel == 0xFF); // the smooth driver draws nothing into the 8-bit frame
    }

    // A level view of one band is one flat polygon (the software's in its pattern).
    view.pose.axes.axis[1] = {0, 0, static_cast<int16_t>(-kOne)};
    view.pose.axes.axis[2] = {0, kOne, 0}; // straight up: every corner in the first band
    (void)scene.drawInto(view, PaintDriver::Smooth);
    REQUIRE(scene->kept.count == 1);
    CHECK(scene->kept.all[0].kind == PrimitiveKind::Polygon);
    CHECK(scene->kept.all[0].fill == 0);
    (void)scene.drawInto(view);
    CHECK(scene->kept.all[0].fill == 1);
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
