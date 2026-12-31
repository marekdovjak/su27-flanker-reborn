// render/classic's objects (src/render/classic/WorldObjects.cpp): an object near as its model, farther a glyph,
// farthest a pixel; the hidden subject; the colour words' shading, the scene's slots, the patterned faces, the parts'
// visibility and the shadow, on a model and tables written here; every platform. Against the original's frames: the
// pictures' ratchet (tests/frames/).
#include "render/classic/Primitives.h"
#include "render/classic/WorldDraw.h"

#include "sim/SimObject.h"
#include "unit/Test.h"

#include <array>
#include <cstdint>
#include <new>

using namespace reborn::render::classic;
using reborn::scene::ObjectModels;
using reborn::scene::TerrainBlocks;
namespace data = reborn::data;
namespace fixed = reborn::core::fixed;

namespace
{
constexpr int16_t kOne = 0x4000;
constexpr uint32_t kKind = 5;

class Kept final : public PrimitiveSink
{
public:
    static constexpr size_t kMax = 256;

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
    size_t countOf(PrimitiveKind kind) const
    {
        size_t n = 0;
        for (size_t i = 0; i < count; ++i)
        {
            n += all[i].kind == kind ? 1 : 0;
        }
        return n;
    }
    const Primitive* last(PrimitiveKind kind) const
    {
        for (size_t i = count; i-- > 0;)
        {
            if (all[i].kind == kind)
            {
                return &all[i];
            }
        }
        return nullptr;
    }
    std::array<Primitive, kMax> all{};
    std::array<size_t, kMax> pointCount{};
    std::array<size_t, kMax> colourCount{};
    std::array<std::array<uint8_t, 8>, kMax> colours{};
    size_t count = 0;
};

class NoMap final : public reborn::sim::MapFiles
{
public:
    std::span<const uint8_t> mapFile(std::string_view) override
    {
        return {};
    }
};

// A model's bytes (offsets counted from 4 bytes before the file).
class Bytes
{
public:
    void u8(uint32_t v)
    {
        data[size++] = static_cast<uint8_t>(v);
    }
    void u16(uint32_t v)
    {
        u8(v);
        u8(v >> 8);
    }
    void s16(int32_t v)
    {
        u16(static_cast<uint32_t>(v));
    }
    void set16(size_t at, uint32_t v)
    {
        data[at] = static_cast<uint8_t>(v);
        data[at + 1] = static_cast<uint8_t>(v >> 8);
    }
    uint16_t here() const
    {
        return static_cast<uint16_t>(size + data::kModelOffsetBase);
    }
    std::span<const uint8_t> bytes() const
    {
        return {data.data(), size};
    }
    std::array<uint8_t, 1024> data{};
    size_t size = 0;
};

// What the sample model holds.
struct Sample
{
    uint16_t colour = 0x0F03;        // the square's front colour word
    bool patterned = false;          // the square a patterned face (kind 3) instead
    uint16_t secondColour = 0xFFFF;  // its second colour
    uint16_t partVisibility = 0;     // a part (a nested square, moved along y) hidden by this word
    bool shadow = false;             // a shadow of the square
    // The square a smooth polygon: its corners 0, 2, 4, 6 and 6 again, each corner's normal the vertex after it;
    // all four normals the same, or each its own.
    bool smoothFace = false;
    bool sameNormals = false;
};

// A square of 400 x 400 in the model's x-y plane facing -z (the camera), then a part of a nested square.
void writeModel(Bytes& b, const Sample& s)
{
    b.size = 0;
    const auto head = [&b]()
    {
        const size_t at = b.size;
        b.u8(0x2E);
        b.u8(0);
        b.u8(0);
        b.u16(400); // the size
        b.u16(0);
        b.u8(0);    // byte 7
        b.u8(0);
        b.u16(0);   // the shift
        for (int i = 0; i < 16; ++i)
        {
            b.u8(0);
        }
        return at;
    };
    const auto square = [&b](size_t at, const Sample& sample)
    {
        b.set16(at + 0x11, b.here());
        const std::array<std::array<int16_t, 3>, 4> places{
            std::array<int16_t, 3>{-200, -200, 0}, {200, -200, 0}, {200, 200, 0}, {-200, 200, 0}};
        const std::array<std::array<int16_t, 3>, 4> normals{std::array<int16_t, 3>{0, 0, -kOne},
                                                            {kOne, 0, 0},
                                                            {0, static_cast<int16_t>(-kOne), 0},
                                                            {0, 0, kOne / 2}};
        b.u16(sample.smoothFace ? 8 : 4);
        for (size_t i = 0; i < 4; ++i)
        {
            for (const int16_t c : places[i])
            {
                b.s16(c);
            }
            if (sample.smoothFace)
            {
                for (const int16_t c : normals[sample.sameNormals ? 0 : i])
                {
                    b.s16(c);
                }
            }
        }
        const uint16_t corners = b.here();
        for (uint16_t i = 0; i < 4; ++i)
        {
            b.u16(sample.smoothFace ? 2 * i : i);
        }
        if (sample.smoothFace)
        {
            b.u16(6);
        }
        const uint16_t face = b.here();
        if (sample.smoothFace)
        {
            b.u8(2);
            b.u16(5);
            b.u16(corners);
            b.u16(sample.colour);
            b.u16(0xFFFF);
            b.s16(0);
            b.s16(0);
            b.s16(-kOne);
        }
        else if (sample.patterned)
        {
            b.u8(3);
            b.u16(4);
            b.u16(corners);
            b.u16(sample.colour);
            b.u16(sample.secondColour);
            b.u16(0xFFFF); // no outline
            b.u16(8);      // the pattern
        }
        else
        {
            b.u8(2);
            b.u16(4);
            b.u16(corners);
            b.u16(sample.colour);
            b.u16(0xFFFF);
            b.s16(0);
            b.s16(0);
            b.s16(-kOne);
        }
        return face;
    };

    const size_t root = head();
    const uint16_t face = square(root, s);
    uint16_t part = 0;
    size_t partAt = 0;
    if (s.partVisibility != 0xFFFF)
    {
        partAt = b.size;
        part = b.here();
        b.u8(0x10);
        b.u16(0); // the nested model, below
        b.u16(s.partVisibility);
        b.s16(0);
        b.s16(0);
        b.s16(0);
        b.u16(1);
        b.u16(0x0011); // move along y by the argument
        b.u16(500);
    }
    b.set16(root + 0x13, b.here());
    b.u16(part != 0 ? 2 : 1);
    b.u16(face);
    if (part != 0)
    {
        b.u16(part);
    }
    if (s.shadow)
    {
        b.set16(root + 0x17, b.here());
        b.u16(0x7FFF); // drawn within any distance
        b.u16(1);
        b.u16(4);
        b.u16(0); // the face number
    }
    if (part != 0)
    {
        const uint16_t nestedAt = b.here();
        const size_t nested = head();
        Sample plain;
        plain.colour = 0x0F05;
        const uint16_t nestedFace = square(nested, plain);
        b.set16(nested + 0x13, b.here());
        b.u16(1);
        b.u16(nestedFace);
        b.set16(partAt + 1, nestedAt);
    }
}

void sampleTables(data::PictureTables& t)
{
    t = data::PictureTables{};
    t.skyBandsHead = {1, 1};
    t.skyBands[0] = {0, 1, 1, 0};
    t.skyBands[1] = {0, 2, 2, 0};
    for (size_t i = 0; i < t.fillPatterns.size(); ++i)
    {
        t.fillPatterns[i].fill(static_cast<uint8_t>(i));
    }
    for (size_t i = 0; i < t.colourRamps.size(); ++i)
    {
        t.colourRamps[i] = static_cast<uint8_t>(i);
    }
    const std::array<uint16_t, data::kTileLevels> radii{5800, 2937, 1475, 775, 450, 312, 275};
    t.tileRadii = radii;
}

// The cases' objects on the heap, made once: in static storage they would pass the 1 MB a Symbian program's static
// data may have (build.md "Traps").
struct Shared
{
    NoMap files;
    Bytes bytes;
    data::PictureTables tables;
    data::TrigTableData trig{};
    ObjectModels models;
    std::array<uint8_t, 640 * 480> target{};
    Kept kept;
    alignas(TerrainBlocks) unsigned char blocksStorage[sizeof(TerrainBlocks)];
    alignas(WorldDraw) unsigned char drawStorage[sizeof(WorldDraw)];
    std::array<reborn::scene::DrawnObject, 1> objects{};
};
Shared& g_shared = *new Shared();
NoMap& g_files = g_shared.files;
Bytes& g_bytes = g_shared.bytes;
data::PictureTables& g_tables = g_shared.tables;
data::TrigTableData& g_trig = g_shared.trig;
ObjectModels& g_models = g_shared.models;
std::array<uint8_t, 640 * 480>& g_target = g_shared.target;
Kept& g_kept = g_shared.kept;
unsigned char* const g_blocksStorage = g_shared.blocksStorage;
unsigned char* const g_drawStorage = g_shared.drawStorage;
std::array<reborn::scene::DrawnObject, 1>& g_objects = g_shared.objects;

WorldDraw& freshDraw(const Sample& sample, int16_t drawDistance, uint16_t kindFlags = 0)
{
    writeModel(g_bytes, sample);
    g_models.kinds = {};
    g_models.present = {};
    g_models.trig = &g_trig;
    data::ObjectKind& kind = g_models.kinds[kKind];
    kind.hasShape = true;
    kind.radius = 400;
    kind.drawDistance = drawDistance;
    kind.flags = kindFlags;
    CHECK(g_models.models[kKind].open(g_bytes.bytes()) == data::ModelError::None);
    g_models.present[kKind] = true;
    TerrainBlocks& blocks = *new (g_blocksStorage) TerrainBlocks(g_files);
    sampleTables(g_tables);
    return *new (g_drawStorage) WorldDraw(g_tables, blocks, {}, &g_models);
}

// The camera level at a height, looking along +z; the object `ahead` units in front of it, its axes the world's.
WorldView viewWith(int32_t ahead, uint32_t flags = reborn::sim::kObjectAircraft)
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
    v.pose.axes = fixed::identityAxes();
    v.pose.axes.axis[1] = {0, static_cast<int16_t>(-kOne), 0};
    v.ambient = 0x2000;
    reborn::scene::DrawnObject& o = g_objects[0];
    o = {};
    o.id = 7;
    o.kind = kKind;
    o.flags = flags;
    o.farMark = (flags & reborn::sim::kObjectAircraft) != 0;
    o.drawn.position = {v.pose.position.x, v.pose.position.y, v.pose.position.z + ahead};
    o.drawn.axes = fixed::identityAxes();
    v.objects = g_objects;
    return v;
}

void drawInto(WorldDraw& draw, const WorldView& view, PaintDriver driver = PaintDriver::Software)
{
    g_target.fill(0xFF);
    g_kept.count = 0;
    Rasteriser raster;
    raster.setTarget({g_target.data(), static_cast<uint32_t>(g_target.size()), 640});
    Painter painter(raster, &g_kept, driver);
    (void)draw.draw(view, painter);
}

// The smooth polygons of the objects' models (the bands' at colours 11 and 12 left out).
size_t modelSmoothPolygons()
{
    size_t n = 0;
    for (size_t i = 0; i < g_kept.count; ++i)
    {
        const Primitive& p = g_kept.all[i];
        n += p.kind == PrimitiveKind::SmoothPolygon && p.colour != 11 && p.colour != 12 ? 1 : 0;
    }
    return n;
}

// The polygons of the objects' models (the bands are filled in fill mode 1 at colours 11 and 12).
size_t modelPolygons()
{
    size_t n = 0;
    for (size_t i = 0; i < g_kept.count; ++i)
    {
        const Primitive& p = g_kept.all[i];
        n += p.kind == PrimitiveKind::Polygon && p.colour != 11 && p.colour != 12 ? 1 : 0;
    }
    return n;
}
} // namespace

TEST_CASE("world objects: the model near, a glyph and a pixel farther (an aircraft only), nothing past its distance")
{
    Sample s;
    s.partVisibility = 0xFFFF; // no part
    WorldDraw& draw = freshDraw(s, 10000);
    drawInto(draw, viewWith(4000));
    const int32_t near = draw.camera().distanceTo(g_objects[0].drawn.position);
    REQUIRE(near > 0);
    CHECK(modelPolygons() == 1);
    CHECK(g_kept.countOf(PrimitiveKind::Symbol) == 0);

    // A draw distance below 20,000: beyond its half a glyph, beyond three quarters a pixel, both in colour 8.
    WorldDraw& glyph = freshDraw(s, static_cast<int16_t>(near * 2 - 1));
    drawInto(glyph, viewWith(4000));
    CHECK(modelPolygons() == 0);
    REQUIRE(g_kept.countOf(PrimitiveKind::Symbol) == 1);
    CHECK(g_kept.last(PrimitiveKind::Symbol)->colour == 18);
    WorldDraw& pixel = freshDraw(s, static_cast<int16_t>(near + near / 4 - 1));
    drawInto(pixel, viewWith(4000));
    CHECK(modelPolygons() == 0);
    CHECK(g_kept.countOf(PrimitiveKind::Symbol) == 0);
    REQUIRE(g_kept.countOf(PrimitiveKind::Pixel) == 1);
    CHECK(g_kept.last(PrimitiveKind::Pixel)->colour == 18);
    // Not an aircraft: nothing beyond the half.
    WorldDraw& ground = freshDraw(s, static_cast<int16_t>(near * 2 - 1));
    drawInto(ground, viewWith(4000, 0));
    CHECK(g_kept.countOf(PrimitiveKind::Symbol) == 0);
    CHECK(modelPolygons() == 0);
    // Past its draw distance: nothing.
    WorldDraw& far = freshDraw(s, static_cast<int16_t>(near - 1));
    drawInto(far, viewWith(4000));
    CHECK(modelPolygons() == 0);
    CHECK(g_kept.countOf(PrimitiveKind::Pixel) == 0);
}

TEST_CASE("world objects: the cockpit's subject and the objects on the ground are not drawn")
{
    Sample s;
    s.partVisibility = 0xFFFF;
    WorldDraw& draw = freshDraw(s, 10000);
    WorldView view = viewWith(4000);
    view.hiddenId = 7;
    drawInto(draw, view);
    CHECK(modelPolygons() == 0);
    view.hiddenId = 8;
    drawInto(draw, view);
    CHECK(modelPolygons() == 1);
    drawInto(draw, viewWith(4000, reborn::sim::kObjectAircraft | reborn::sim::kObjectOnGround));
    CHECK(modelPolygons() == 0);
}

TEST_CASE("world objects: a colour word shaded flat by the ambient, its ramp, the scene's blinking slot")
{
    Sample s;
    s.partVisibility = 0xFFFF;
    // Ramp 3, brightness 0xF0: the ambient 0x2000 * 0xF0 >> 14 = 120, ramp 3's 16 shades from (3 + 2) * 16.
    WorldDraw& draw = freshDraw(s, 10000);
    drawInto(draw, viewWith(4000));
    REQUIRE(modelPolygons() == 1);
    CHECK(g_kept.last(PrimitiveKind::Polygon)->colour == 10 + (120 >> 4) + (5 << 4));
    CHECK(g_kept.last(PrimitiveKind::Polygon)->fill == 0);
    // Grey (ramp 0): 32 shades from 0x10.
    s.colour = 0x0F00;
    WorldDraw& grey = freshDraw(s, 10000);
    drawInto(grey, viewWith(4000));
    CHECK(g_kept.last(PrimitiveKind::Polygon)->colour == 10 + (120 >> 3) + 0x10);
    // Self-lit (bit 4): the ramp's own index.
    s.colour = 0x0F13;
    WorldDraw& self = freshDraw(s, 10000);
    drawInto(self, viewWith(4000));
    CHECK(g_kept.last(PrimitiveKind::Polygon)->colour == 10 + 0x13);
    // The scene's slot 7: 0x1F while the clock's bit 4 is clear, else 8 (no brightness: the ramp's index).
    s.colour = 0xC007;
    WorldDraw& blink = freshDraw(s, 10000);
    WorldView view = viewWith(4000);
    view.clock = 0x20;
    drawInto(blink, view);
    CHECK(g_kept.last(PrimitiveKind::Polygon)->colour == 10 + 0x1F);
    view.clock = 0x30;
    drawInto(blink, view);
    CHECK(g_kept.last(PrimitiveKind::Polygon)->colour == 10 + 8);
    // A colour of 0xFFFF: the face not drawn.
    s.colour = 0xFFFF;
    WorldDraw& none = freshDraw(s, 10000);
    drawInto(none, viewWith(4000));
    CHECK(modelPolygons() == 0);
}

TEST_CASE("world objects: a patterned face: transparent, one colour or two")
{
    Sample s;
    s.partVisibility = 0xFFFF;
    s.patterned = true;
    s.colour = 0x0013;
    s.secondColour = 0xFFFF;
    WorldDraw& clear = freshDraw(s, 10000);
    drawInto(clear, viewWith(4000));
    REQUIRE(modelPolygons() == 1);
    const Primitive* p = g_kept.last(PrimitiveKind::Polygon);
    CHECK(p->fill == 2);
    CHECK(p->colour == 10 + 0x13);
    CHECK((p->pattern & 0xFF) == 8);
    s.secondColour = 0x0013;
    WorldDraw& same = freshDraw(s, 10000);
    drawInto(same, viewWith(4000));
    CHECK(g_kept.last(PrimitiveKind::Polygon)->fill == 0);
    s.secondColour = 0x0014;
    WorldDraw& two = freshDraw(s, 10000);
    drawInto(two, viewWith(4000));
    p = g_kept.last(PrimitiveKind::Polygon);
    CHECK(p->fill == 1);
    CHECK(p->colour == 10 + 0x13);
    CHECK(p->colour2 == 10 + 0x14);
}

TEST_CASE("world objects: a part drawn moved, hidden by its slot's bit; the shadow by day")
{
    Sample s;
    s.partVisibility = 0;
    WorldDraw& draw = freshDraw(s, 10000);
    drawInto(draw, viewWith(4000));
    REQUIRE(modelPolygons() == 2);
    // The part's square moved up: higher on the screen than the model's own.
    REQUIRE(g_kept.pointCount[g_kept.count - 1] == 4);
    // Hidden by bit 1 of the scene's slot 7 (0x1F at clock 0: the word inverted unless bit 0x80).
    s.partVisibility = 0x8000 | 0x80 | 0x70 | 1;
    WorldDraw& hidden = freshDraw(s, 10000);
    drawInto(hidden, viewWith(4000));
    CHECK(modelPolygons() == 1);
    s.partVisibility = 0x8000 | 0x70 | 1; // inverted: the bit clear, drawn
    WorldDraw& shown = freshDraw(s, 10000);
    drawInto(shown, viewWith(4000));
    CHECK(modelPolygons() == 2);

    // The shadow: black (the colour base) in the shadow's pattern, transparent, before the model, by day only.
    s.partVisibility = 0xFFFF;
    s.shadow = true;
    WorldDraw& shadow = freshDraw(s, 10000);
    WorldView view = viewWith(4000);
    view.cameraFlags = 1;
    view.pose.position.y = 600; // low: the shadow on the ground in view
    g_objects[0].drawn.position.y = 600;
    view.sunDirection = {0, kOne, 0};
    drawInto(shadow, view);
    REQUIRE(modelPolygons() == 2);
    size_t first = 0;
    while (first < g_kept.count && (g_kept.all[first].kind != PrimitiveKind::Polygon || g_kept.all[first].fill == 1))
    {
        ++first;
    }
    REQUIRE(first < g_kept.count);
    CHECK(g_kept.all[first].colour == 10);
    CHECK(g_kept.all[first].fill == 2);
    CHECK((g_kept.all[first].pattern & 0xFF) == data::kShadowPattern);
    view.cameraFlags = 0;
    drawInto(shadow, view);
    CHECK(modelPolygons() == 1);

    // Under the smooth driver the shadow's fill is 6 (its stipple), the rest the same.
    view.cameraFlags = 1;
    drawInto(shadow, view, PaintDriver::Smooth);
    REQUIRE(modelPolygons() == 2);
    first = 0;
    while (first < g_kept.count && (g_kept.all[first].kind != PrimitiveKind::Polygon || g_kept.all[first].colour != 10))
    {
        ++first;
    }
    REQUIRE(first < g_kept.count);
    CHECK(g_kept.all[first].fill == 6);
    CHECK((g_kept.all[first].pattern & 0xFF) == data::kShadowPattern);
}

TEST_CASE("world objects: a smooth face under the smooth driver: a colour at each corner by its normal")
{
    Sample s;
    s.partVisibility = 0xFFFF;
    s.smoothFace = true;
    s.colour = 0x4F03; // lit
    WorldView view = viewWith(4000);
    view.sunDirection = {0, 0, kOne};
    view.sunLight = 0x3000;
    view.ambient = 0x1000;
    WorldDraw& draw = freshDraw(s, 10000);

    // The software driver: one flat polygon of the five corners (the last repeated), shaded by the face's normal.
    drawInto(draw, view);
    REQUIRE(modelPolygons() == 1);
    const Primitive* flat = g_kept.last(PrimitiveKind::Polygon);
    REQUIRE(flat != nullptr);
    CHECK(g_kept.pointCount[g_kept.count - 1] == 5);

    // The smooth driver: the four corners, each its own shade: a smooth polygon.
    drawInto(draw, view, PaintDriver::Smooth);
    CHECK(modelSmoothPolygons() == 1);
    CHECK(modelPolygons() == 0);
    const size_t at = g_kept.count - 1;
    REQUIRE(g_kept.all[at].kind == PrimitiveKind::SmoothPolygon);
    REQUIRE(g_kept.colourCount[at] == 4);
    bool differ = false;
    for (size_t i = 1; i < 4; ++i)
    {
        differ = differ || g_kept.colours[at][i] != g_kept.colours[at][0];
    }
    CHECK(differ);
    // The colour set is the last corner's shade.
    CHECK(g_kept.all[at].colour == g_kept.colours[at][3] + kColourBase);

    // The same normal at every corner: one shade, a flat polygon in it (fill 0).
    s.sameNormals = true;
    WorldDraw& same = freshDraw(s, 10000);
    drawInto(same, view, PaintDriver::Smooth);
    CHECK(modelSmoothPolygons() == 0);
    REQUIRE(modelPolygons() == 1);
    CHECK(g_kept.all[g_kept.count - 1].fill == 0);
    CHECK(g_kept.pointCount[g_kept.count - 1] == 4);

    // Not lit: flat in its colour.
    s.sameNormals = false;
    s.colour = 0x0F03;
    WorldDraw& unlit = freshDraw(s, 10000);
    drawInto(unlit, view, PaintDriver::Smooth);
    CHECK(modelSmoothPolygons() == 0);
    CHECK(modelPolygons() == 1);
}

TEST_CASE("world objects: a smoke plume's puffs, dark at its source, thin above, none past its distance")
{
    Sample s;
    WorldDraw& draw = freshDraw(s, 10000);
    static reborn::scene::DrawnPlume plume;
    plume = {};
    plume.size = 20;
    const auto drawnAt = [&](int32_t ahead, int32_t age)
    {
        WorldView v = viewWith(ahead);
        reborn::scene::DrawnObject& o = g_objects[0];
        plume.position = o.drawn.position;
        plume.age = age;
        o.kind = 0;
        o.flags = 0;
        o.farMark = false;
        o.plume = 0;
        v.plumes = {&plume, 1};
        drawInto(draw, v);
    };
    const auto puffs = [](uint8_t colour, uint8_t fill)
    {
        size_t n = 0;
        for (size_t i = 0; i < g_kept.count; ++i)
        {
            const Primitive& p = g_kept.all[i];
            n += p.kind == PrimitiveKind::Polygon && p.colour == colour && p.fill == fill ? 1 : 0;
        }
        return n;
    };
    constexpr uint8_t kDark = kColourBase + 0xE;
    constexpr uint8_t kThin = kColourBase + 0x8;
    // Its source's puff alone until 8 steps are over; then one more every 8 steps.
    drawnAt(4000, 7);
    CHECK(puffs(kDark, 1) == 1);
    CHECK(puffs(kThin, 2) == 0);
    drawnAt(4000, 64);
    CHECK(puffs(kDark, 1) == 3);
    CHECK(puffs(kThin, 2) == 5);
    // At most 3 dark ones and 12 thin ones, however old.
    drawnAt(4000, 2000);
    CHECK(puffs(kDark, 1) == 3);
    CHECK(puffs(kThin, 2) == 12);
    // Past 256 times its size, and before its first step: none.
    drawnAt(12000, 64);
    CHECK(puffs(kDark, 1) + puffs(kThin, 2) == 0);
    drawnAt(4000, -1);
    CHECK(puffs(kDark, 1) + puffs(kThin, 2) == 0);

    // Under the smooth driver each puff is the smoke's fan.
    WorldView v = viewWith(4000);
    reborn::scene::DrawnObject& o = g_objects[0];
    plume.position = o.drawn.position;
    plume.age = 64;
    o.kind = 0;
    o.flags = 0;
    o.farMark = false;
    o.plume = 0;
    v.plumes = {&plume, 1};
    drawInto(draw, v, PaintDriver::Smooth);
    CHECK(g_kept.countOf(PrimitiveKind::SmokePolygon) == 8);
}

TEST_CASE("world objects: a cloud stands in every square of the world at its place in it, the squares by the eye's")
{
    namespace scene = reborn::scene;
    constexpr int32_t kSide = scene::kCloudSquareSide;
    const scene::DrawnCloud cloud{kKind, {1000, 70000, kSide - 1000}};
    // The square of an eye before the world's origin begins at -kSide.
    for (const fixed::Vector3i eye :
         {fixed::Vector3i{5, 100, 5}, {kSide - 1, 0, kSide - 1}, {-1, 0, 3 * kSide + 77}, {-3 * kSide, 9, 0}})
    {
        const auto first = [](int32_t v) { return v >= 0 ? v / kSide * kSide : -((-v + kSide - 1) / kSide) * kSide; };
        const fixed::Vector3i at = scene::cloudPlace(cloud, eye, 0, 0);
        CHECK(at.x == first(eye.x) + 1000);
        CHECK(at.y == 70000);
        CHECK(at.z == first(eye.z) + kSide - 1000);
        const fixed::Vector3i beside = scene::cloudPlace(cloud, eye, 1, -1);
        CHECK(beside.x == at.x + kSide);
        CHECK(beside.y == at.y);
        CHECK(beside.z == at.z - kSide);
    }
    // Past the world's end it comes from its beginning.
    const fixed::Vector3i last = scene::cloudPlace(cloud, {INT32_MAX, 0, 0}, 1, 0);
    CHECK(last.x == INT32_MIN + 1000);
    const scene::DrawnObject object = scene::cloudObject(cloud, {5, 100, 5}, 0, 0);
    CHECK(object.kind == kKind);
    CHECK(object.id == 0);
    CHECK(object.drawn.axes.axis[1].y == kOne);
}

TEST_CASE(
    "world objects: the cloud layer's clouds are drawn while there is one, not for the radar's map nor the model alone")
{
    Sample s;
    s.partVisibility = 0xFFFF;
    WorldDraw& draw = freshDraw(s, 10000);
    WorldView view = viewWith(4000, 0);
    view.objects = {};
    const int32_t inSquare = view.pose.position.z & (reborn::scene::kCloudSquareSide - 1);
    // One ahead in the eye's square, one behind the eye.
    const std::array<reborn::scene::DrawnCloud, 2> clouds{
        {{kKind, {0, view.pose.position.y, inSquare + 4000}}, {kKind, {0, view.pose.position.y, inSquare - 4000}}}};
    view.clouds = clouds;
    drawInto(draw, view);
    CHECK(modelPolygons() == 0);
    view.cloudLayer = true;
    drawInto(draw, view);
    CHECK(modelPolygons() == 1);
    view.objectsAlone = true;
    drawInto(draw, view);
    CHECK(modelPolygons() == 0);
    view.objectsAlone = false;
    view.cameraFlags = 0x4000; // the radar screen's camera
    drawInto(draw, view);
    CHECK(modelPolygons() == 0);
}
