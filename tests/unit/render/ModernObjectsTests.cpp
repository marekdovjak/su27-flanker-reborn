// render/modern's models and objects without GL (src/render/modern/ModelMeshes.cpp, ModernObjects.cpp), on a model
// and tables written here: a polygon cut into triangles (concave, repeated corners, 128 corners); a model's mesh (its
// lists, its levels as their ends, its colour entries, a decal's layer, a smooth face's corners' normals, its part and
// shadow); an object drawn as its model at the level its distance chooses, its part posed (the pivot where classic's
// 16-bit transform puts it, within its rounding), farther a mark, past its reach nothing; the colours resolved; the
// shadow by day; a trail begun at its object as drawn (the smooth motion's pose too), the ring's places ahead left out;
// the shades of every colour word within classic's ramp, the brightest at its top; a flat part's faces it is drawn
// over; a part drawn smaller lit by the sun as classic's; the light points at night as glowing lamps; the farthest left
// out where the draws are full.
#include "render/modern/LampGlow.h"
#include "render/modern/ModelMeshes.h"
#include "render/modern/ModernCamera.h"
#include "render/modern/ModernObjects.h"
#include "render/modern/SmoothMotion.h"

#include "core/Pose.h"
#include "core/X86.h"
#include "render/classic/Shading.h"
#include "scene/FrameSnapshot.h"
#include "scene/ObjectModels.h"
#include "sim/Ground.h"
#include "sim/SimObject.h"
#include "sim/Trail.h"
#include "unit/Test.h"
#include "unit/TestStd.h"
#include "unit/render/FlameSample.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <span>
#include <string_view>
#if !defined(REBORN_TEST_MINIMAL)
#include <string> // the first wrong shade's description (doctest's INFO)
#endif

namespace modern = reborn::render::modern;
namespace data = reborn::data;
namespace scene = reborn::scene;
namespace fixed = reborn::core::fixed;

namespace
{
constexpr int16_t kOne = 0x4000;
constexpr uint32_t kKind = 7;

bool closeTo(float a, float b, float within)
{
    return a - b <= within && b - a <= within;
}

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

    std::array<uint8_t, 2048> data{};
    size_t size = 0;
};

size_t head(Bytes& b, uint16_t size)
{
    const size_t at = b.size;

    b.u8(0x2E);
    b.u8(0);
    b.u8(0);
    b.u16(size);
    b.u16(0);
    b.u8(0);
    b.u8(0);
    b.u16(0); // the shift

    for (int i = 0; i < 16; ++i)
    {
        b.u8(0);
    }

    return at;
}

// The vertices of the sample (the model's units, x the nose, y up, z the right wing).
constexpr std::array<std::array<int16_t, 3>, 21> kVertices = {{
    {-200, -200, 0}, {200, -200, 0},  {200, 200, 0},   {-200, 200, 0}, // 0..3 a square facing -z
    {-50, -50, 0},   {50, -50, 0},    {0, 50, 0},                      // 4..6 a triangle on it (a marking)
    {0, 300, 0},     {0, 400, 0},                                      // 7, 8 a line's ends, the light points
    {0, 500, 0},     {300, 500, 0},   {300, 500, 100},                 // 9..14 an L in the plane y = 500
    {100, 500, 100}, {100, 500, 300}, {0, 500, 300},   {0, -600, 0},
    {0, kOne, 0},                  // 15, 16 a smooth face's corner and its normal
    {300, -600, 0},  {kOne, 0, 0}, // 17, 18
    {0, -600, 300},  {0, 0, kOne}, // 19, 20
}};

// The sample: faces 0 the square (front 0x0F03, no back), 1 the marking (patterned, its clear bits clear, an
// outline), 2 a line, 3 the L (front 0x4F07 lit, back 0x0F08), 4 a smooth detail face, 5 two light points, 6 a part
// (a nested square turned a quarter about the heading, moved along its x); levels: up to 0x7FFF the first three faces
// without detail, within 500 all with detail; the shadow the square and the part.
void writeModel(Bytes& b)
{
    b.size = 0;

    const size_t root = head(b, 800);

    b.set16(root + 0x11, b.here());
    b.u16(static_cast<uint32_t>(kVertices.size()));

    for (const std::array<int16_t, 3>& v : kVertices)
    {
        b.s16(v[0]);
        b.s16(v[1]);
        b.s16(v[2]);
    }

    const auto corners = [&b](std::initializer_list<uint16_t> list)
    {
        const uint16_t at = b.here();

        for (const uint16_t c : list)
        {
            b.u16(c);
        }

        return at;
    };

    const uint16_t squareCorners = corners({0, 1, 2, 3});
    const uint16_t markCorners = corners({4, 5, 6});
    const uint16_t lineCorners = corners({7, 8});
    const uint16_t lCorners = corners({9, 10, 11, 12, 13, 14});
    const uint16_t smoothCorners = corners({15, 17, 19, 19});
    std::array<uint16_t, 7> faces{};

    faces[0] = b.here();
    b.u8(2);
    b.u16(4);
    b.u16(squareCorners);
    b.u16(0x0F03);
    b.u16(0xFFFF);
    b.s16(0);
    b.s16(0);
    b.s16(-kOne);
    faces[1] = b.here();
    b.u8(3);
    b.u16(3);
    b.u16(markCorners);
    b.u16(0x0F04);
    b.u16(0xFFFF);
    b.u16(0x0F05);
    b.u16(8);
    faces[2] = b.here();
    b.u8(0);
    b.u16(2);
    b.u16(lineCorners);
    b.u16(0x0F06);
    faces[3] = b.here();
    b.u8(2);
    b.u16(6);
    b.u16(lCorners);
    b.u16(0x4F07);
    b.u16(0x0F08);
    b.s16(0);
    b.s16(kOne);
    b.s16(0);
    faces[4] = b.here();
    b.u8(4);
    b.u16(4);
    b.u16(smoothCorners);
    b.u16(0x0F09);
    b.u16(0x0F09);
    b.s16(0);
    b.s16(0);
    b.s16(kOne);
    faces[5] = b.here();
    b.u8(6);
    b.u16(2);
    b.u16(lineCorners);
    b.u16(0x0003);
    faces[6] = b.here();

    const size_t partAt = b.size;

    b.u8(0x10);
    b.u16(0); // the nested model, below
    b.u16(0);
    b.s16(0);
    b.s16(0);
    b.s16(1000); // the pivot
    b.u16(2);
    b.u16(0x0013); // a quarter turn about the heading
    b.u16(0);
    b.u16(0x0009); // along x by the argument
    b.u16(100);
    b.set16(root + 0x13, b.here());
    b.u16(static_cast<uint32_t>(faces.size()));

    for (const uint16_t f : faces)
    {
        b.u16(f);
    }

    b.set16(root + 0x0F, b.here());
    b.u16(2);

    for (const std::array<uint16_t, 3> level : {std::array<uint16_t, 3>{0x7FFF, 6, 3}, {500, 7, 7}})
    {
        b.u16(level[0]);
        b.u8(level[1]);
        b.u16(level[2]);
        b.u16(static_cast<uint32_t>(kVertices.size()));
    }

    b.set16(root + 0x17, b.here());
    b.u16(0x7FFF);
    b.u16(2);
    b.u16(4);
    b.u16(0);
    b.u16(6);

    const uint16_t nestedAt = b.here();
    const size_t nested = head(b, 400);

    b.set16(nested + 0x11, b.here());
    b.u16(4);

    for (size_t i = 0; i < 4; ++i)
    {
        b.s16(kVertices[i][0]);
        b.s16(kVertices[i][1]);
        b.s16(kVertices[i][2]);
    }

    const uint16_t nestedCorners = corners({0, 1, 2, 3});
    const uint16_t nestedFace = b.here();

    b.u8(2);
    b.u16(4);
    b.u16(nestedCorners);
    b.u16(0x0F0A);
    b.u16(0x0F0A);
    b.s16(0);
    b.s16(0);
    b.s16(-kOne);
    b.set16(nested + 0x13, b.here());
    b.u16(1);
    b.u16(nestedFace);
    b.set16(partAt + 1, nestedAt);
}

// A burst: one see-through face of eight corners about the model's middle, seen from every side.
void writeBurst(Bytes& b)
{
    b.size = 0;

    const size_t root = head(b, 800);

    b.set16(root + 0x11, b.here());

    constexpr std::array<std::array<int16_t, 2>, 8> kRound{
        {{600, 0}, {424, 424}, {0, 600}, {-424, 424}, {-600, 0}, {-424, -424}, {0, -600}, {424, -424}}};

    b.u16(static_cast<uint32_t>(kRound.size()));

    for (const std::array<int16_t, 2>& v : kRound)
    {
        b.s16(v[0]);
        b.s16(v[1]);
        b.s16(0);
    }

    const uint16_t corners = b.here();

    for (uint32_t i = 0; i < kRound.size(); ++i)
    {
        b.u16(i);
    }

    const uint16_t face = b.here();

    b.u8(3);
    b.u16(static_cast<uint32_t>(kRound.size()));
    b.u16(corners);
    b.u16(0x0F04);
    b.u16(0xFFFF);
    b.u16(0xFFFF);
    b.u16(8);
    b.set16(root + 0x13, b.here());
    b.u16(1);
    b.u16(face);
    b.set16(root + 0x0F, b.here());
    b.u16(1);
    b.u16(0x7FFF);
    b.u8(1);
    b.u16(1);
    b.u16(static_cast<uint32_t>(kRound.size()));
}

// The sine table of core's math (a quarter turn in 256 steps, 1.14), from the series.
void sineTable(data::TrigTableData& trig)
{
    for (size_t i = 0; i < trig.sine.size(); ++i)
    {
        const double x = static_cast<double>(i) * 16.0 * 2.0 * 3.14159265358979323846 / 16384.0;
        double term = x;
        double sum = 0.0;

        for (int n = 0; n < 12; ++n)
        {
            sum += term;
            term *= -x * x / static_cast<double>((2 * n + 2) * (2 * n + 3));
        }

        trig.sine[i] = static_cast<uint16_t>(sum * 16384.0 + 0.5);
    }
}

struct Shared
{
    Bytes bytes;
    data::Model model;
    data::PictureTables tables{};
    data::TrigTableData trig{};
    scene::ObjectModels models;
    // Blocks of their own (build.md "Traps": Symbian B's large blocks).
    modern::ModelMeshes& meshes = *new modern::ModelMeshes();
    modern::ModernObjects& objects = *new modern::ModernObjects();
    scene::FrameSnapshot& snapshot = *new scene::FrameSnapshot();

    Shared() = default;
    Shared(const Shared&) = delete;
    Shared& operator=(const Shared&) = delete;

    ~Shared()
    {
        delete &snapshot;
        delete &objects;
        delete &meshes;
    }
};

// The cases' objects on the heap, made at a case's first use and gone with the case (SharedCase): Symbian B's runtime
// has room for only a few such blocks beside the other tests' (build.md "Traps").
Shared* g_made = nullptr;

Shared& shared()
{
    Shared*& made = g_made;

    if (made == nullptr)
    {
        made = new Shared();
        writeModel(made->bytes);
        made->model.open(made->bytes.bytes());
        sineTable(made->trig);
        made->models.trig = &made->trig;
        made->models.models[kKind] = made->model;
        made->models.present[kKind] = true;

        data::ObjectKind& kind = made->models.kinds[kKind];

        kind.hasShape = true;
        kind.radius = 20;
        kind.drawDistance = 3000;

        for (size_t i = 0; i < made->tables.colourRamps.size(); ++i)
        {
            made->tables.colourRamps[i] = static_cast<uint8_t>(i);
        }

        made->tables.fillPatterns[14] = {0xF, 0xF, 0xF, 0xF, 0xF, 0xF, 0xF, 0xF}; // a new trail's
        made->tables.fillPatterns[8] = {0x05, 0x0A, 0x05, 0x0A, 0x05, 0x0A, 0x05, 0x0A};
        made->meshes.build(made->models, nullptr, nullptr);
    }

    return *made;
}

// A case's hold on the shared objects: they go at its end.
struct SharedCase
{
    SharedCase() = default;
    SharedCase(const SharedCase&) = delete;
    SharedCase& operator=(const SharedCase&) = delete;

    ~SharedCase()
    {
        delete g_made;
        g_made = nullptr;
    }
};

// A camera at the height given looking along the world's z from z = -distance (world units) at the object at the
// origin.
void place(scene::FrameSnapshot& s, int32_t distance, uint16_t cameraFlags)
{
    s = scene::FrameSnapshot{};
    s.viewDrawn = true;
    s.view = scene::ViewKind::Outside;
    s.camera.pose.axes.axis[0] = {kOne, 0, 0};
    s.camera.pose.axes.axis[1] = {0, -kOne, 0};
    s.camera.pose.axes.axis[2] = {0, 0, kOne};
    s.camera.pose.position = {0, 0, -distance};
    s.camera.rect.set(0, 0, 640, 480);
    s.camera.corners = scene::cockpitCorners(s.camera.rect, 100, 100);
    s.timeOfDay.cameraFlags = cameraFlags;
    s.timeOfDay.ambient = 0x2000;
    s.timeOfDay.sunLight = 0x2000;
    s.timeOfDay.sunDirection = {0, kOne, 0};
    s.objectCount = 1;

    scene::DrawnObject& o = s.objects[0];

    o.id = 1;
    o.kind = kKind;
    o.flags = 0;
    o.drawn.axes = fixed::identityAxes();
    o.drawn.position = {0, 0, 0};
}

modern::ModernCamera camera640(const scene::FrameSnapshot& s)
{
    modern::ModernCamera camera;

    camera.place(s.camera, modern::CameraTarget{640, 480, modern::kFieldOfViewOriginal});

    return camera;
}
} // namespace

TEST_CASE("modern objects: a polygon cut into triangles, concave, its corners repeated, of 128 corners")
{
    const SharedCase sharedCase;

    // An L of six corners (concave), its area 300 * 100 + 100 * 200 = 50,000.
    const std::array<modern::Vec3, 7> l = {{{0, 0, 0},
                                            {300, 0, 0},
                                            {300, 100, 0},
                                            {100, 100, 0},
                                            {100, 100, 0}, // repeated
                                            {100, 300, 0},
                                            {0, 300, 0}}};
    std::array<uint16_t, 3 * 128> out{};
    const size_t made = modern::triangulate(l, modern::Vec3{0, 0, 1}, out);

    CHECK(made == 4);

    float area = 0.0f;

    for (size_t t = 0; t < made; ++t)
    {
        const modern::Vec3& a = l[out[3 * t]];
        const modern::Vec3& b = l[out[3 * t + 1]];
        const modern::Vec3& c = l[out[3 * t + 2]];
        const float twice = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);

        CHECK(twice > 0.0f); // each the polygon's way round
        area += twice * 0.5f;
    }

    CHECK(closeTo(area, 50000.0f, 0.5f));

    // Seen from the other side (the normal reversed): the same area.
    const size_t back = modern::triangulate(l, modern::Vec3{0, 0, -1}, out);

    CHECK(back == 4);

    // A star of 128 corners (64 points): 126 triangles.
    std::array<modern::Vec3, 128> star{};

    for (size_t i = 0; i < star.size(); ++i)
    {
        const float r = (i & 1) != 0 ? 400.0f : 1000.0f;
        const int32_t angle = static_cast<int32_t>(i * 0x4000 / star.size());
        data::TrigTableData& trig = shared().trig;
        const float s = static_cast<float>(fixed::sine(trig.tables(), angle)) / kOne;
        const float c = static_cast<float>(fixed::cosine(trig.tables(), angle)) / kOne;

        star[i] = {r * c, r * s, 0.0f};
    }

    CHECK(modern::triangulate(star, modern::Vec3{0, 0, 1}, out) == 126);
}

TEST_CASE("modern objects: a model's mesh: its lists, levels, colour entries, decal, smooth normals, part, shadow")
{
    const SharedCase sharedCase;
    Shared& g = shared();
    const modern::ModelMeshes& meshes = g.meshes;

    REQUIRE(meshes.meshCount() == 2); // the nested square first

    const int32_t index = meshes.kindMesh(kKind);

    REQUIRE(index == 1);

    const modern::ModelMesh& mesh = meshes.mesh(index);

    // The square 2 triangles, the L 4; the marking, seen through, 1; the smooth face 1; the line 1 segment, the
    // outline 3; the lights 2; the shadow's square 2 triangles.
    CHECK(mesh.indexCount[modern::kListFaces] == 18);
    CHECK(mesh.indexCount[modern::kListSheer] == 3);
    CHECK(mesh.indexCount[modern::kListDetail] == 3);
    CHECK(mesh.indexCount[modern::kListLines] == 8);
    CHECK(mesh.indexCount[modern::kListLights] == 2);
    CHECK(mesh.indexCount[modern::kListShadow] == 6);
    CHECK(mesh.vertexCount == 4 + 3 + 3 + 2 + 6 + 3 + 2 + 4);

    // The levels: the first three faces (the square, the marking and its outline, the line), then all.
    REQUIRE(mesh.levelCount == 2);
    CHECK(mesh.hasLevels);

    const modern::MeshLevel& farLevel = meshes.level(mesh, 0);

    CHECK(farLevel.distance == 0x7FFF);
    CHECK(farLevel.ends[modern::kListFaces] == 6);
    CHECK(farLevel.ends[modern::kListSheer] == 3);
    CHECK(farLevel.ends[modern::kListDetail] == 0);
    CHECK(farLevel.ends[modern::kListLines] == 8);
    CHECK(farLevel.ends[modern::kListLights] == 0);

    const modern::MeshLevel& nearest = meshes.level(mesh, 1);

    CHECK(nearest.ends[modern::kListFaces] == 18);
    CHECK(nearest.ends[modern::kListSheer] == 3);
    CHECK(nearest.ends[modern::kListLights] == 2);

    // The colour entries: each word once by its use.
    REQUIRE(mesh.entryCount == 8);
    CHECK(meshes.entry(mesh, 0).word == 0x0F03);
    CHECK(meshes.entry(mesh, 0).use == modern::EntryUse::Polygon);
    CHECK(meshes.entry(mesh, 1).word == 0x0F04);
    CHECK(meshes.entry(mesh, 1).use == modern::EntryUse::Flat);
    CHECK(meshes.entry(mesh, 7).word == 0x0003);
    CHECK(meshes.entry(mesh, 7).use == modern::EntryUse::Light);

    // The light points again, for the glowing lamps: their places, the colour entry, every side's.
    REQUIRE(mesh.lampCount == 2);
    CHECK(meshes.lamp(mesh, 0).at.y == 300.0f);
    CHECK(meshes.lamp(mesh, 1).at.y == 400.0f);
    CHECK(meshes.lamp(mesh, 1).entry == 7);
    CHECK(meshes.mesh(0).lampCount == 0);

    // The part: the nested model, among the model's faces and the shadow's.
    REQUIRE(mesh.partCount == 1);

    const modern::MeshPart& part = meshes.part(mesh, 0);

    CHECK(part.faceNumber == 6);
    CHECK(part.nested == 0);
    CHECK(part.inModel);
    CHECK(part.inShadow);
    CHECK(mesh.hasShadow);
    CHECK(meshes.mesh(0).planar);
    CHECK_FALSE(mesh.planar);
}

TEST_CASE("modern objects: the mesh's vertices: the decal's layer, the back colour, a smooth face's normals")
{
    const SharedCase sharedCase;
    Shared& g = shared();
    std::array<modern::MeshVertex, 64> vertices{};

    struct Kept
    {
        std::array<modern::MeshVertex, 64>* out;
        size_t count = 0;
    } kept{&vertices};

    // The shared meshes built again with the vertices handed over, then as before (no second set: Symbian B's heap,
    // build.md "Traps").
    modern::ModelMeshes& meshes = g.meshes;

    meshes.build(
        g.models,
        [](void* context, const modern::ModelMesh& mesh, std::span<const modern::MeshVertex> v,
           const std::array<std::span<const uint16_t>, modern::kMeshLists>&) -> uint32_t
        {
            Kept& k = *static_cast<Kept*>(context);
            if (mesh.partCount > 0)
            {
                for (size_t i = 0; i < v.size() && i < k.out->size(); ++i)
                {
                    (*k.out)[i] = v[i];
                }
                k.count = v.size();
            }
            return 0;
        },
        &kept);

    meshes.build(g.models, nullptr, nullptr);
    REQUIRE(kept.count == 27);

    // The square (vertices 0..3): layer 0, its front the first entry, no back; the marking (4..6) a layer over it,
    // its pattern 8, its clear bits clear.
    CHECK(vertices[0].layer == 0.0f);
    CHECK(vertices[0].front == 0.0f);
    CHECK(vertices[0].back == -1.0f);
    CHECK(vertices[0].pz == -1.0f);
    CHECK(vertices[4].layer == 1.0f);
    CHECK(vertices[4].pattern == 8.0f);
    CHECK(vertices[4].second == -1.0f);

    // The L (12..17): front and back, its plane y = 500.
    CHECK(vertices[12].py == 1.0f);
    CHECK(vertices[12].pd == 500.0f);
    CHECK(vertices[12].back >= 0.0f);

    // The smooth face (18..20): each corner's normal the vertex after its own.
    CHECK(vertices[18].ny == 1.0f);
    CHECK(vertices[19].nx == 1.0f);
    CHECK(vertices[20].nz == 1.0f);
    CHECK(vertices[18].pz == 1.0f);
}

TEST_CASE("modern objects: an object's model at its level, its part posed, farther a mark, past its reach nothing")
{
    const SharedCase sharedCase;
    Shared& g = shared();
    modern::ModernObjects& objects = g.objects;

    objects.setModels(&g.models, &g.meshes, &g.tables);
    objects.setMap(nullptr);
    objects.setSettings(modern::ObjectSettings{1, 1, 3});
    objects.recordLevels(true);

    // At 200 m (6400 units) by day (the camera's flags: the shadows 1, the sun's window 2): the model at its nearest
    // level (its distance 200 - 50 = 150 within 500), the part, the shadow and the part's.
    place(g.snapshot, 6400, 3);

    modern::ModernCamera camera = camera640(g.snapshot);

    objects.build(g.snapshot, camera);
    CHECK(objects.sizeFactor() == 1.0f);
    REQUIRE(objects.levels().size() == 1);
    CHECK(objects.levels()[0].level == 1);
    CHECK(objects.levels()[0].lodDistance == 150);

    size_t models = 0;
    size_t shadows = 0;
    const modern::ModelDraw* part = nullptr;

    for (const modern::ModelDraw& d : objects.draws())
    {
        if (d.shadow != modern::ShadowMode::None)
        {
            ++shadows;
            continue;
        }

        ++models;

        if (d.mesh == 0)
        {
            part = &d;
        }
    }

    CHECK(models == 2);
    CHECK(shadows == 2);
    REQUIRE(part != nullptr);

    // The part: the pivot (0, 0, 1000), turned a quarter about the heading (its x along -z, its z along x), moved
    // along its x by 100: at (0, 0, 900) from the object, as classic's 16-bit transform puts it.
    fixed::Pose classic{fixed::identityAxes(), {0, 0, 0}};

    classic.position = fixed::toOuter(classic, fixed::Vector3i{0, 0, 1000});
    fixed::turnHeading(g.trig.tables(), classic.axes, 0x1000);
    classic.position = fixed::toOuter(classic, fixed::Vector3i{100, 0, 0});
    CHECK(closeTo(part->origin.x, static_cast<float>(classic.position.x), 1.0f));
    CHECK(closeTo(part->origin.y, static_cast<float>(classic.position.y), 1.0f));
    CHECK(closeTo(part->origin.z - 6400.0f, static_cast<float>(classic.position.z), 1.0f));
    CHECK(closeTo(part->origin.z, 6400.0f + 900.0f, 1.0f));
    CHECK(closeTo(part->axes[0].z, static_cast<float>(classic.axes.axis[0].z) / kOne, 0.001f));
    CHECK(closeTo(part->axes[2].x, static_cast<float>(classic.axes.axis[2].x) / kOne, 0.001f));

    // The colours: the square's flat word 0x0F03 by the ambient (0x2000 * 0xF0 >> 14 = 0x78) in ramp 3's 16 shades.
    const modern::ModelDraw* rootDraw = nullptr;

    for (const modern::ModelDraw& d : objects.draws())
    {
        rootDraw = d.mesh == 1 && d.shadow == modern::ShadowMode::None ? &d : rootDraw;
    }

    REQUIRE(rootDraw != nullptr);

    const modern::ModelDraw& root = *rootDraw;

    REQUIRE(root.entryCount == 8);

    const modern::ShadeEntry& square = objects.entries()[root.firstEntry];

    CHECK(square.kind == 2.0f);
    CHECK(square.value == 120.0f);
    CHECK(square.base == static_cast<float>(10 + ((3 + 2) << 4)));

    // The lit L: lit by the sun at its nearest level (flags 4).
    CHECK(objects.entries()[root.firstEntry + 4].kind == 3.0f);

    // By day no light points.
    CHECK(root.pointSize == 0.0f);

    // At 1000 m: the far level; at night no shadow; at the nearest level the light points, a pixel each beyond the
    // model's half size (400).
    place(g.snapshot, 32000, 0);
    objects.build(g.snapshot, camera640(g.snapshot));
    REQUIRE(objects.levels().size() == 1);
    CHECK(objects.levels()[0].level == 0);
    CHECK(objects.report().shadows == 0);
    place(g.snapshot, 15000, 0);
    objects.build(g.snapshot, camera640(g.snapshot));
    REQUIRE(objects.levels().size() == 1);
    CHECK(objects.levels()[0].level == 1);
    REQUIRE(!objects.draws().empty());
    CHECK(objects.draws()[0].pointSize == 1.0f);

    // Beyond half its draw distance (a kind drawn nearer than 20,000): an aircraft or a guided body a mark, else
    // nothing.
    place(g.snapshot, 1600 * 32, 1);
    g.snapshot.objects[0].farMark = true;
    objects.build(g.snapshot, camera640(g.snapshot));
    CHECK(objects.draws().empty());
    CHECK(objects.marks().size() == 1);
    g.snapshot.objects[0].farMark = false;
    objects.build(g.snapshot, camera640(g.snapshot));
    CHECK(objects.marks().empty());

    // With the detail twice the original's the model is drawn there.
    objects.setSettings(modern::ObjectSettings{1, 2, 3});
    objects.build(g.snapshot, camera640(g.snapshot));
    CHECK(objects.sizeFactor() == 2.0f);
    CHECK_FALSE(objects.draws().empty());

    // Past the draw distance: nothing; times the distance's multiplier 2 the mark again.
    objects.setSettings(modern::ObjectSettings{1, 1, 3});
    place(g.snapshot, 3100 * 32, 1);
    g.snapshot.objects[0].farMark = true;
    objects.build(g.snapshot, camera640(g.snapshot));
    CHECK(objects.marks().empty());
    objects.setSettings(modern::ObjectSettings{2, 1, 3});
    objects.build(g.snapshot, camera640(g.snapshot));
    CHECK(objects.marks().size() == 1);

    // At twice the target's size the level and the model's reach are the original's at half the distance.
    objects.setSettings(modern::ObjectSettings{1, 1, 3});
    place(g.snapshot, 1600 * 32, 1);

    modern::ModernCamera big;

    big.place(g.snapshot.camera, modern::CameraTarget{1280, 960, modern::kFieldOfViewOriginal});
    objects.build(g.snapshot, big);
    CHECK(objects.sizeFactor() == 2.0f);
    CHECK_FALSE(objects.draws().empty());
}

TEST_CASE("modern objects: a level of detail, a mark and the reach change over a fade, their parts filling the whole")
{
    const SharedCase sharedCase;
    Shared& g = shared();
    modern::ModernObjects& objects = g.objects;

    objects.setModels(&g.models, &g.meshes, &g.tables);
    objects.setMap(nullptr);
    objects.setSettings(modern::ObjectSettings{1, 1, 3});

    // The eye `metres` before the object now, `metresThen` at the fade's beginning, 10 steps before.
    const auto build = [&](int32_t metres, int32_t metresThen, bool farMark = false, int16_t velocity = 0)
    {
        place(g.snapshot, metres * 32, 0);
        g.snapshot.objects[0].velocity.z = velocity;
        g.snapshot.objects[0].farMark = farMark;

        modern::Fade fade;

        fade.on = true;
        fade.moved = {0.0f, 0.0f, static_cast<float>(metresThen - metres) * 32.0f};
        fade.steps = 10.0f;
        objects.setFade(fade);
        objects.build(g.snapshot, camera640(g.snapshot));
    };

    // From 720 m to 640: the level's distance from 540 to 480, the nearer level (within 500) shown a third, with its
    // part; the far one in the rest of the pixels, without.
    build(640, 720);
    REQUIRE(objects.draws().size() == 3);
    CHECK(objects.draws()[0].level == 1);
    CHECK(objects.draws()[0].from == 0);
    CHECK(objects.draws()[0].to == 85);
    CHECK(objects.draws()[1].mesh != objects.draws()[0].mesh);
    CHECK(objects.draws()[1].from == 0);
    CHECK(objects.draws()[1].to == 85);
    CHECK(objects.draws()[2].mesh == objects.draws()[0].mesh);
    CHECK(objects.draws()[2].level == 0);
    CHECK(objects.draws()[2].from == 85);
    CHECK(objects.draws()[2].to == 255);

    // Back from 640 to 720: the far level two thirds.
    build(720, 640);
    REQUIRE(objects.draws().size() == 3);
    CHECK(objects.draws()[0].level == 0);
    CHECK(objects.draws()[0].to == 170);
    CHECK(objects.draws()[1].level == 1);
    CHECK(objects.draws()[1].from == 170);
    CHECK(objects.draws()[1].to == 255);

    // No level between: whole.
    build(300, 380);
    REQUIRE(objects.draws().size() == 2);
    CHECK(objects.draws()[0].from == 0);
    CHECK(objects.draws()[0].to == 255);

    // An object that flies with the eye (80 m in the 10 steps) was as near then: whole.
    build(640, 720, false, 256);
    REQUIRE(objects.draws().size() == 2);
    CHECK(objects.draws()[0].level == 1);
    CHECK(objects.draws()[0].to == 255);

    // Half its draw distance, 1500 m: the model half shown, its mark the rest.
    build(1480, 1520, true);
    REQUIRE(objects.draws().size() == 1);
    CHECK(objects.draws()[0].to == 128);
    REQUIRE(objects.marks().size() == 1);
    CHECK(objects.marks()[0].share == 128);

    // Its draw distance: the mark going out, and gone.
    build(3010, 2990, true);
    CHECK(objects.draws().empty());
    REQUIRE(objects.marks().size() == 1);
    CHECK(objects.marks()[0].share == 128);
    build(3010, 3010, true);
    CHECK(objects.marks().empty());

    // The flat look, and no fade: at once.
    objects.setLook(modern::Look::Flat);
    build(640, 720);
    CHECK(objects.draws().size() == 2);
    CHECK(objects.draws()[0].to == 255);
    objects.setLook(modern::Look::Smooth);
    place(g.snapshot, 640 * 32, 0);
    objects.setFade(modern::Fade{});
    objects.build(g.snapshot, camera640(g.snapshot));
    CHECK(objects.draws().size() == 2);
    CHECK(objects.draws()[0].to == 255);
}

TEST_CASE("modern objects: the light points at night as glowing lamps, in the smooth look and with the setting only")
{
    const SharedCase sharedCase;
    Shared& g = shared();
    modern::ModernObjects& objects = g.objects;

    objects.setModels(&g.models, &g.meshes, &g.tables);
    objects.setMap(nullptr);
    objects.setSettings(modern::ObjectSettings{1, 1, 3});

    constexpr int32_t kAway = 15000;

    place(g.snapshot, kAway, 0); // at night (the camera's flags 0), the model at its nearest level

    const modern::ModernCamera camera = camera640(g.snapshot);

    // Off, as it begins: the original's dots.
    objects.build(g.snapshot, camera);
    CHECK(objects.lamps().empty());
    REQUIRE(!objects.draws().empty());
    CHECK(objects.draws()[0].pointSize == 1.0f);

    const size_t models = objects.draws().size();

    // On: the same models, their dots left out, two lamps where they were, half a radius up; as large as the least.
    objects.setLamps(true);
    objects.build(g.snapshot, camera);
    CHECK(objects.draws().size() == models);
    CHECK(objects.draws()[0].pointSize == 0.0f);
    REQUIRE(objects.lamps().size() == 2);
    CHECK(objects.report().lamps == 2);

    const modern::LampRadii radii = modern::lampRadii(1.0f);
    const float radius = radii.least; // 40 units at 15,000 are less
    const float raised = 0.5f * radius * static_cast<float>(kAway) / camera.pixelsY;

    for (size_t i = 0; i < 2; ++i)
    {
        const modern::LampDraw& lamp = objects.lamps()[i];

        CHECK(closeTo(lamp.at.x, 0.0f, 0.01f));
        CHECK(closeTo(lamp.at.y, 300.0f + 100.0f * static_cast<float>(i) + raised, 0.1f));
        CHECK(closeTo(lamp.at.z, static_cast<float>(kAway), 0.01f));
        CHECK(closeTo(lamp.size, 2.0f * radius, 0.001f));
        CHECK(closeTo(lamp.share, modern::lampShare(static_cast<float>(kAway)), 0.0001f));
        CHECK(lamp.colour == 10 + (3 | 0x10)); // the word 0x0003, as the dots'
    }

    // Near them larger, no more than the most.
    place(g.snapshot, 1000, 0);
    objects.build(g.snapshot, camera640(g.snapshot));
    REQUIRE(objects.lamps().size() == 2);
    CHECK(closeTo(objects.lamps()[0].size, 2.0f * radii.most, 0.001f));

    // The far level has no light points: no lamps. By day none, and none in the flat look, which keeps the dots.
    place(g.snapshot, 32000, 0);
    objects.build(g.snapshot, camera640(g.snapshot));
    CHECK(objects.lamps().empty());
    place(g.snapshot, kAway, 3);
    objects.build(g.snapshot, camera640(g.snapshot));
    CHECK(objects.lamps().empty());
    place(g.snapshot, kAway, 0);
    objects.setLook(modern::Look::Flat);
    objects.build(g.snapshot, camera640(g.snapshot));
    CHECK(objects.lamps().empty());
    REQUIRE(!objects.draws().empty());
    CHECK(objects.draws()[0].pointSize == 1.0f);
}

namespace
{
// A model with a flat part (a marking, 100 wide, in the plane z = 0, facing -z) and squares of 400 facing -z: 0
// sloping through the marking's plane (up to 5 above it), 1 bent (its corners out of one plane, the fold 8 above it), 2
// far above it, 3 bent the other way (two corners above it, under it where they overlap), 4 facing away; the part is 5,
// 6 a square as 0 after it. With `sides` two sides: the one toward -z draws the part before the squares 1 to 4 (0 alone
// before it), the one toward +z everything in order. The marking is lit by the sun; with `scale` (0x4000 = 1) it is
// drawn so much smaller.
void writeFlatPart(Bytes& b, bool sides, uint16_t scale = 0)
{
    b.size = 0;

    constexpr int16_t kSlope = 1630; // the slope's normal: 0.0995, 0, 0.995
    constexpr std::array<std::array<int16_t, 4>, 6> kDepths = {{
        {20, -20, -20, 20},
        {8, -8, 8, -8},
        {-90, -90, -90, -90},
        {-8, 8, -8, 8},
        {-3, -3, -3, -3},
        {20, -20, -20, 20},
    }};
    constexpr std::array<std::array<int16_t, 2>, 4> kSquare = {{{-200, -200}, {200, -200}, {200, 200}, {-200, 200}}};

    const auto square = [&b](uint16_t corners, int32_t normalX, int32_t normalZ, uint16_t colour = 0x0F03)
    {
        const uint16_t at = b.here();

        b.u8(2);
        b.u16(4);
        b.u16(corners);
        b.u16(colour);
        b.u16(0xFFFF);
        b.s16(normalX);
        b.s16(0);
        b.s16(normalZ);

        return at;
    };

    const auto cornersFrom = [&b](uint16_t first)
    {
        const uint16_t at = b.here();

        for (uint16_t c = 0; c < 4; ++c)
        {
            b.u16(static_cast<uint32_t>(first + c));
        }

        return at;
    };

    const size_t root = head(b, 800);

    b.set16(root + 0x11, b.here());
    b.u16(static_cast<uint32_t>(4 * kDepths.size()));

    for (const std::array<int16_t, 4>& depths : kDepths)
    {
        for (size_t c = 0; c < 4; ++c)
        {
            b.s16(kSquare[c][0]);
            b.s16(kSquare[c][1]);
            b.s16(depths[c]);
        }
    }

    std::array<uint16_t, 6> corners{};

    for (size_t i = 0; i < corners.size(); ++i)
    {
        corners[i] = cornersFrom(static_cast<uint16_t>(4 * i));
    }

    std::array<uint16_t, 7> faces{};

    for (size_t i = 0; i < corners.size(); ++i)
    {
        const bool slope = i == 0 || i == 5;

        faces[i < 5 ? i : 6] = square(corners[i], slope ? -kSlope : 0, i == 4 ? kOne : (slope ? -16303 : -kOne));
    }

    faces[5] = b.here();

    const size_t partAt = b.size;

    b.u8(0x10);

    for (int i = 0; i < 5; ++i)
    {
        b.u16(0); // the nested model (below), always drawn, no pivot
    }

    b.u16(scale != 0 ? 1 : 0); // its commands: the scale alone

    if (scale != 0)
    {
        b.u16(5);
        b.u16(scale);
    }

    b.set16(root + 0x13, b.here());
    b.u16(static_cast<uint32_t>(faces.size()));

    for (const uint16_t f : faces)
    {
        b.u16(f);
    }

    if (sides)
    {
        const auto list = [&b](std::initializer_list<uint16_t> numbers)
        {
            const uint16_t at = b.here();

            b.u16(static_cast<uint32_t>(numbers.size()));

            for (const uint16_t n : numbers)
            {
                b.u16(n);
            }

            return at;
        };

        const uint16_t front = list({0, 5, 1, 2, 3, 4, 6});
        const uint16_t behind = list({0, 1, 2, 3, 4, 5, 6});

        b.set16(root + 0x15, b.here());
        b.u16(2);

        for (const bool toFront : {true, false})
        {
            b.s16(0);
            b.s16(0);
            b.s16(toFront ? -kOne : kOne);
            b.u16(toFront ? front : behind);
        }
    }

    b.set16(partAt + 1, b.here());

    const size_t nested = head(b, 100);

    b.set16(nested + 0x11, b.here());
    b.u16(4);

    for (const std::array<int16_t, 2>& c : kSquare)
    {
        b.s16(c[0] / 4);
        b.s16(c[1] / 4);
        b.s16(0);
    }

    const uint16_t nestedCorners = cornersFrom(0);
    const uint16_t nestedFace = square(nestedCorners, 0, -kOne, 0x4F03);

    b.set16(nested + 0x13, b.here());
    b.u16(1);
    b.u16(nestedFace);
}
} // namespace

TEST_CASE("modern objects: a flat part is drawn over the faces before it that stand a little above it")
{
    const SharedCase sharedCase;
    Shared& g = shared();
    modern::ModernObjects& objects = g.objects;

    for (const bool sides : {false, true})
    {
        CAPTURE(sides);
        writeFlatPart(g.bytes, sides);
        REQUIRE(g.models.models[kKind].open(g.bytes.bytes()) == data::ModelError::None);
        g.meshes.build(g.models, nullptr, nullptr);

        const modern::ModelMesh& root = g.meshes.mesh(g.meshes.kindMesh(kKind));

        REQUIRE(root.faceCount == 7);
        objects.setModels(&g.models, &g.meshes, &g.tables);
        objects.setMap(nullptr);
        objects.setSettings(modern::ObjectSettings{1, 1, 3});

        // The marking's draw and the faces it is drawn over.
        const auto part = [&objects]() -> const modern::ModelDraw*
        {
            for (const modern::ModelDraw& d : objects.draws())
            {
                if (d.mesh == 0)
                {
                    return &d;
                }
            }

            return nullptr;
        };

        const auto isFace = [&](size_t cover, size_t number)
        {
            const modern::MeshFace face = g.meshes.face(root, number);

            return objects.covers()[cover].firstIndex == face.firstIndex &&
                   objects.covers()[cover].indexCount == face.indexCount && face.indexCount == 6 &&
                   objects.covers()[cover].list == modern::kListFaces;
        };

        // From -z, near: the sloping square and the bent one before the part (by the side's order the first alone).
        place(g.snapshot, 1000, 0);
        objects.build(g.snapshot, camera640(g.snapshot));

        const modern::ModelDraw* marking = part();

        REQUIRE(marking != nullptr);
        REQUIRE(marking->coverCount == (sides ? 1u : 2u));
        CHECK(isFace(marking->firstCover, 0));

        if (!sides)
        {
            CHECK(isFace(marking->firstCover + 1, 1));
        }

        REQUIRE(marking->under < objects.draws().size());
        CHECK(objects.draws()[marking->under].mesh == g.meshes.kindMesh(kKind));

        // Far off the layers alone hold it over them.
        place(g.snapshot, 12000, 0);
        objects.build(g.snapshot, camera640(g.snapshot));
        marking = part();
        REQUIRE(marking != nullptr);
        CHECK(marking->coverCount == 0);
        CHECK(objects.covers().empty());

        // From behind, where the squares and the marking face away: none.
        place(g.snapshot, 1000, 0);
        g.snapshot.camera.pose.axes.axis[0] = {-kOne, 0, 0};
        g.snapshot.camera.pose.axes.axis[2] = {0, 0, -kOne};
        g.snapshot.camera.pose.position = {0, 0, 1000};
        objects.build(g.snapshot, camera640(g.snapshot));
        marking = part();
        REQUIRE(marking != nullptr);
        CHECK(marking->coverCount == 0);
    }
}

TEST_CASE("modern objects: a part drawn smaller is lit by the sun as much less, as classic's")
{
    const SharedCase sharedCase;
    Shared& g = shared();
    modern::ModernObjects& objects = g.objects;
    constexpr int16_t kLight = 0x2000; // the ambient and the sun's light
    std::array<float, 2> shades{};

    for (size_t i = 0; i < 2; ++i)
    {
        const uint16_t scale = i == 0 ? 0x4000 : 0x2000;

        CAPTURE(scale);
        writeFlatPart(g.bytes, false, scale);
        REQUIRE(g.models.models[kKind].open(g.bytes.bytes()) == data::ModelError::None);
        g.meshes.build(g.models, nullptr, nullptr);
        objects.setModels(&g.models, &g.meshes, &g.tables);
        objects.setMap(nullptr);
        objects.setSettings(modern::ObjectSettings{1, 1, 3});

        // The object turned by about 17 degrees, the sun to one side of the eye.
        place(g.snapshot, 1000, 0);
        g.snapshot.timeOfDay.ambient = kLight;
        g.snapshot.timeOfDay.sunLight = kLight;
        g.snapshot.timeOfDay.sunDirection = {0x1000, 0, -0x3DFC};

        fixed::Axes axes = fixed::identityAxes();

        fixed::turnHeading(g.trig.tables(), axes, 0x300);
        g.snapshot.objects[0].drawn.axes = axes;
        objects.build(g.snapshot, camera640(g.snapshot));

        const modern::ModelDraw* marking = nullptr;

        for (const modern::ModelDraw& d : objects.draws())
        {
            marking = d.mesh == 0 ? &d : marking;
        }

        REQUIRE(marking != nullptr);
        REQUIRE(marking->entryCount == 1);

        // The marking's normal is -z of its own frame.
        shades[i] = modern::entryShade(objects.entries()[marking->firstEntry], kLight, kLight, -marking->sun.z, false);

        for (fixed::Vector3s& axis : axes.axis)
        {
            axis = {static_cast<int16_t>(axis.x * scale / kOne), static_cast<int16_t>(axis.y * scale / kOne),
                    static_cast<int16_t>(axis.z * scale / kOne)};
        }

        const uint8_t classic = reborn::render::classic::litColour(g.tables, 0x4F03, fixed::Vector3s{0, 0, -kOne}, axes,
                                                                   g.snapshot.timeOfDay.sunDirection, kLight, kLight,
                                                                   modern::kEngineColourBase);

        CHECK(closeTo(shades[i], static_cast<float>(classic), 1.0f));
    }

    // By half the sun's light darker, a quarter of the ramp's 16 shades.
    CHECK(closeTo(shades[0] - shades[1], 4.0f, 1.0f));
}

namespace
{
struct GroupLevel
{
    uint16_t distance = 0; // 0: none
    uint8_t flags = 0;
    uint16_t faces = 0;
};

// A group: a model with two polygons and one nested model three times as its parts, each at its place.
// The nested model: two detail polygons, a line, two polygons.
struct Group
{
    std::array<GroupLevel, 3> levels{};
    std::array<GroupLevel, 3> nested{};
    bool commanded = false; // each part turned by a command, by nothing
    uint16_t visibility = 0;
    bool sides = false;  // the group's faces chosen by a side
    bool planar = false; // the nested model all in one plane
    uint8_t second = 2;  // the kind of the group's second face
};

constexpr uint8_t kDetail = data::kModelLevelDetail;
constexpr uint8_t kLines = data::kModelLevelLines;
constexpr uint8_t kLit = data::kModelLevelLit;

void writeGroup(Bytes& b, const Group& group)
{
    using Corner = std::array<int16_t, 3>;

    b.size = 0;

    const auto vertices = [&b](size_t model, std::span<const Corner> list)
    {
        b.set16(model + 0x11, b.here());
        b.u16(static_cast<uint32_t>(list.size()));

        for (const Corner& v : list)
        {
            b.s16(v[0]);
            b.s16(v[1]);
            b.s16(v[2]);
        }
    };

    // A face of so many corners from a vertex on (kinds 0, 2, 4 and 6).
    const auto face = [&b](uint8_t kind, uint16_t first, uint16_t count, uint16_t colour, bool alongX)
    {
        const uint16_t corners = b.here();

        for (uint16_t c = 0; c < count; ++c)
        {
            b.u16(static_cast<uint32_t>(first + c));
        }

        const uint16_t at = b.here();

        b.u8(kind);
        b.u16(count);
        b.u16(corners);
        b.u16(colour);

        if (kind == 2 || kind == 4)
        {
            b.u16(colour);
            b.s16(alongX ? 0 : -kOne);
            b.s16(0);
            b.s16(alongX ? -kOne : 0);
        }

        return at;
    };

    const auto faces = [&b](size_t model, std::span<const uint16_t> list)
    {
        b.set16(model + 0x13, b.here());
        b.u16(static_cast<uint32_t>(list.size()));

        for (const uint16_t f : list)
        {
            b.u16(f);
        }
    };

    const auto levels = [&b](size_t model, const std::array<GroupLevel, 3>& list)
    {
        uint32_t count = 0;

        for (const GroupLevel& level : list)
        {
            count += level.distance != 0 ? 1 : 0;
        }

        if (count == 0)
        {
            return;
        }

        b.set16(model + 0x0F, b.here());
        b.u16(count);

        for (uint32_t i = 0; i < count; ++i)
        {
            b.u16(list[i].distance);
            b.u8(list[i].flags);
            b.u16(list[i].faces);
            b.u16(8);
        }
    };

    const size_t root = head(b, 800);
    const std::array<Corner, 8> ground = {
        {{-300, 0, 0}, {300, 0, 0}, {300, 40, 0}, {-300, 40, 0}, {0, 0, -90}, {0, 0, 90}, {0, 40, 90}, {0, 40, -90}}};

    vertices(root, ground);

    std::array<uint16_t, 5> rootFaces{};

    rootFaces[0] = face(2, 0, 4, 0x0F05, true);
    rootFaces[1] = face(group.second, 4, 4, 0x0F08, false);

    std::array<size_t, 3> parts{};

    for (size_t i = 0; i < parts.size(); ++i)
    {
        rootFaces[2 + i] = b.here();
        parts[i] = b.size;
        b.u8(0x10);
        b.u16(0); // the nested model, below
        b.u16(group.visibility);
        b.s16(200 * static_cast<int32_t>(i) - 250);
        b.s16(10 * static_cast<int32_t>(i));
        b.s16(70 * static_cast<int32_t>(i));
        b.u16(group.commanded ? 1 : 0);

        if (group.commanded)
        {
            b.u16(0x0012); // about the heading
            b.u16(0);
        }
    }

    faces(root, rootFaces);
    levels(root, group.levels);

    if (group.sides)
    {
        const uint16_t list = b.here();

        b.u16(5);

        for (uint16_t i = 0; i < 5; ++i)
        {
            b.u16(i);
        }

        b.set16(root + 0x15, b.here());
        b.u16(1);
        b.s16(0);
        b.s16(0);
        b.s16(-kOne);
        b.u16(list);
    }

    for (const size_t part : parts)
    {
        b.set16(part + 1, b.here());
    }

    const size_t nested = head(b, 100);
    const int16_t across = group.planar ? 0 : 50;
    const std::array<Corner, 10> tree = {{{-50, 0, 0},
                                          {50, 0, 0},
                                          {50, 200, 0},
                                          {-50, 200, 0},
                                          {0, 0, static_cast<int16_t>(-across)},
                                          {0, 0, across},
                                          {static_cast<int16_t>(50 - across), 200, across},
                                          {static_cast<int16_t>(50 - across), 200, static_cast<int16_t>(-across)},
                                          {0, -100, 0},
                                          {0, 0, 0}}};

    vertices(nested, tree);

    const std::array<uint16_t, 5> nestedFaces = {face(4, 0, 4, 0x4F03, true), face(4, 4, 4, 0x4F03, group.planar),
                                                 face(0, 8, 2, 0x0F06, true), face(2, 0, 4, 0x4F07, true),
                                                 face(2, 4, 4, 0x0F07, group.planar)};

    faces(nested, nestedFaces);
    levels(nested, group.nested);
}

// The meshes' vertices and indices as they are handed over.
struct KeptMeshes
{
    struct Mesh
    {
        std::array<modern::MeshVertex, 128> vertices{};
        std::array<std::array<uint16_t, 256>, modern::kMeshLists> indices{};
    };

    std::array<Mesh, 2> meshes{};
    uint32_t count = 0;

    static uint32_t keep(void* context, const modern::ModelMesh&, std::span<const modern::MeshVertex> vertices,
                         const std::array<std::span<const uint16_t>, modern::kMeshLists>& indices)
    {
        KeptMeshes& kept = *static_cast<KeptMeshes*>(context);
        Mesh& mesh = kept.meshes[kept.count % kept.meshes.size()];

        std::copy(vertices.begin(), vertices.end(), mesh.vertices.begin());

        for (size_t l = 0; l < indices.size(); ++l)
        {
            std::copy(indices[l].begin(), indices[l].end(), mesh.indices[l].begin());
        }

        return kept.count++;
    }
};

// What a picture's draws show, whatever their number and order: its triangles and lines, and the sum of their hashes
// (each corner's place, normal, plane, colours and layer).
struct Shown
{
    uint32_t triangles = 0;
    uint32_t lines = 0;
    uint64_t sum = 0;
};

Shown shownBy(const modern::ModernObjects& objects, const modern::ModelMeshes& meshes, const KeptMeshes& kept)
{
    Shown shown;

    for (const modern::ModelDraw& d : objects.draws())
    {
        const modern::ModelMesh& mesh = meshes.mesh(d.mesh);
        const modern::MeshLevel& level = meshes.level(mesh, d.level);
        const KeptMeshes::Mesh& from = kept.meshes[mesh.gpu];

        const auto primitives = [&](modern::MeshList list, size_t corners, uint32_t& count)
        {
            for (size_t i = 0; i < level.ends[list]; i += corners)
            {
                uint64_t hash = 0xCBF29CE484222325u + list;
                const auto mix = [&hash](float value)
                { hash = (hash ^ static_cast<uint64_t>(static_cast<int64_t>(value * 64.0f))) * 0x100000001B3u; };

                const auto colour = [&](float entry)
                {
                    const modern::ShadeEntry none{};
                    const modern::ShadeEntry& e =
                        entry < 0.0f ? none : objects.entries()[d.firstEntry + static_cast<size_t>(entry)];

                    for (const float value : {entry < 0.0f ? -1.0f : 1.0f, e.kind, e.base, e.scale, e.value})
                    {
                        mix(value);
                    }
                };

                for (size_t c = 0; c < corners; ++c)
                {
                    // The object's axes are the world's: only the origins differ.
                    const modern::MeshVertex& v = from.vertices[from.indices[list][i + c]];
                    const modern::Vec3 plane{v.px, v.py, v.pz};

                    for (const float value :
                         {v.x + d.origin.x, v.y + d.origin.y, v.z + d.origin.z, v.nx, v.ny, v.nz, v.px, v.py, v.pz,
                          v.pd + modern::dot(plane, d.origin), v.pattern, v.layer + d.layers})
                    {
                        mix(value);
                    }

                    colour(v.front);
                    colour(v.back);
                }

                shown.sum += hash;
                ++count;
            }
        };

        primitives(modern::kListFaces, 3, shown.triangles);

        if ((d.levelFlags & kDetail) != 0)
        {
            primitives(modern::kListDetail, 3, shown.triangles);
        }

        if ((d.levelFlags & kLines) != 0)
        {
            primitives(modern::kListLines, 2, shown.lines);
        }
    }

    return shown;
}
} // namespace

TEST_CASE("modern objects: a model whose parts only stand is one draw of all of them, the same at every distance")
{
    const SharedCase sharedCase;
    Shared& g = shared();
    modern::ModernObjects& objects = g.objects;
    const auto kept = reborn::test::make_unique<KeptMeshes>();

    const auto take = [&](const Group& group) -> const modern::ModelMesh&
    {
        writeGroup(g.bytes, group);
        CHECK(g.models.models[kKind].open(g.bytes.bytes()) == data::ModelError::None);
        kept->count = 0;
        g.meshes.build(g.models, &KeptMeshes::keep, kept.get());
        CHECK(g.meshes.meshCount() == 2);
        objects.setModels(&g.models, &g.meshes, &g.tables);
        objects.setMap(nullptr);
        objects.setSettings(modern::ObjectSettings{1, 1, 3});

        return g.meshes.mesh(g.meshes.kindMesh(kKind));
    };

    // From 40 m to 1,400 (the level's distance from 30 to 1,050).
    constexpr size_t kPlaces = 69;

    const auto shownAt = [&](size_t step, size_t& draws)
    {
        place(g.snapshot, (40 + 20 * static_cast<int32_t>(step)) * 32, 0);
        objects.build(g.snapshot, camera640(g.snapshot));
        draws = objects.draws().size();

        return shownBy(objects, g.meshes, *kept);
    };

    // Levels as the game's trees have them: the group's far one without the parts, theirs far off unlit detail alone,
    // near the lines and no detail; a group without levels, its parts seen up to their own.
    const std::array<Group, 3> groups = {{
        {{{{900, kLit, 2}, {600, kLit, 4}, {300, kLit | kLines, 5}}},
         {{{900, kDetail, 2}, {400, kLit, 4}, {200, kLit | kLines, 5}}}},
        {{{{900, kLit | kDetail, 2}, {700, kLit | kLines, 5}}}, {{{900, kLit | kDetail, 2}, {150, kLit | kLines, 5}}}},
        {{}, {{{900, kDetail, 2}, {400, kLit, 4}, {200, kLit | kLines, 5}}}},
    }};

    for (size_t i = 0; i < groups.size(); ++i)
    {
        CAPTURE(i);

        Group group = groups[i];
        const modern::ModelMesh& joined = take(group);

        CHECK(joined.joined);
        CHECK(joined.partCount == 0);
        CHECK(joined.radius > 330.0f); // the parts' farthest corner, not the group's own (300)

        std::array<Shown, kPlaces> whole{};
        size_t draws = 0;

        for (size_t p = 0; p < whole.size(); ++p)
        {
            whole[p] = shownAt(p, draws);
            CHECK(draws == 1);
        }

        CHECK(whole[0].triangles == 4 + 3 * 4);
        CHECK(whole[0].lines == 3);

        // The same group with its parts apart (a command, that turns them by nothing).
        group.commanded = true;

        const modern::ModelMesh& apart = take(group);

        CHECK_FALSE(apart.joined);
        CHECK(apart.partCount == 3);

        size_t most = 0;

        for (size_t p = 0; p < whole.size(); ++p)
        {
            CAPTURE(p);

            const Shown each = shownAt(p, draws);

            most = draws > most ? draws : most;
            CHECK(each.triangles == whole[p].triangles);
            CHECK(each.lines == whole[p].lines);
            CHECK(each.sum == whole[p].sum);
        }

        CHECK(most == 4);
    }

    // The parts stay apart: one hidden by a slot, chosen by a side, all in one plane (a marking); one seen from farther
    // than its model, lit at some of its levels only, with less of a list near than far; a group with a line of its
    // own, with lights.
    std::array<Group, 8> others{};

    others.fill(groups[0]);
    others[0].visibility = 1;
    others[1].sides = true;
    others[2].planar = true;
    others[3].nested[0].distance = 1000;
    others[4].nested = {{{900, kLit, 5}, {400, 0, 5}}};
    others[5].nested = {{{900, kLit, 5}, {400, kLit, 4}}};
    others[6].second = 0;
    others[7].second = 6;

    for (size_t i = 0; i < others.size(); ++i)
    {
        CAPTURE(i);

        const modern::ModelMesh& mesh = take(others[i]);

        CHECK_FALSE(mesh.joined);
        CHECK(mesh.partCount == 3);
    }
}

TEST_CASE("modern objects: the cockpit's subject is not drawn, nor the objects the cells hold")
{
    const SharedCase sharedCase;
    Shared& g = shared();
    modern::ModernObjects& objects = g.objects;

    objects.setModels(&g.models, &g.meshes, &g.tables);
    objects.setSettings(modern::ObjectSettings{1, 1, 3});
    place(g.snapshot, 6400, 1);
    g.snapshot.view = scene::ViewKind::Cockpit;
    g.snapshot.camera.subject.id = 1;
    objects.build(g.snapshot, camera640(g.snapshot));
    CHECK(objects.draws().empty());
    g.snapshot.camera.subject.id = 2;
    g.snapshot.objects[0].flags = reborn::sim::kObjectOnGround;
    objects.build(g.snapshot, camera640(g.snapshot));
    CHECK(objects.draws().empty());
    g.snapshot.objects[0].flags = 0;
    objects.build(g.snapshot, camera640(g.snapshot));
    CHECK_FALSE(objects.draws().empty());
}

namespace
{
// A map without a file: only the cells the flight changed have objects.
class NoMap final : public reborn::sim::MapFiles
{
public:
    std::span<const uint8_t> mapFile(std::string_view) override
    {
        return {};
    }
};
} // namespace

TEST_CASE("modern objects: more cells' objects than the draws' room: the farthest are left out, whichever way it looks")
{
    const SharedCase sharedCase;
    Shared& g = shared();
    modern::ModernObjects& objects = g.objects;
    NoMap map;

    objects.setModels(&g.models, &g.meshes, &g.tables);
    objects.setMap(&map);
    objects.setSettings(modern::ObjectSettings{16, 64, 3}); // every object's nearest level at 8 km too

    // The camera in its cell's middle; ahead of it an object of the list and one of its own cell, 1,000 in the next
    // cell, 3,000 in the one after.
    constexpr int32_t kCell = 40;
    constexpr int32_t kMiddle = (kCell << 17) + 0x10000;
    constexpr int32_t kNear = 0x4000;
    constexpr std::array<uint32_t, 3> kCounts{1, 1000, 3000};

    for (const auto [z, x] : {std::array<int16_t, 2>{1, 0}, {-1, 0}, {0, 1}, {0, -1}})
    {
        scene::FrameSnapshot& s = g.snapshot;

        place(s, 0, 3);
        s.camera.pose.position = {kMiddle, 0, kMiddle};
        s.camera.pose.axes.axis[0] = {static_cast<int16_t>(z * kOne), 0, static_cast<int16_t>(-x * kOne)};
        s.camera.pose.axes.axis[2] = {static_cast<int16_t>(x * kOne), 0, static_cast<int16_t>(z * kOne)};
        s.objects[0].drawn.position = {kMiddle + x * kNear, 0, kMiddle + z * kNear};

        const modern::ModernCamera camera = camera640(s);

        objects.build(s, camera);

        const size_t each = objects.draws().size(); // the model, its part, their shadows

        REQUIRE(each == 4);

        for (int32_t away = 0; away < 3; ++away)
        {
            scene::DrawnCell& cell = s.cells[s.cellCount++];

            cell.z = static_cast<uint16_t>(kCell + z * away);
            cell.x = static_cast<uint16_t>(kCell + x * away);
            cell.first = static_cast<uint32_t>(s.cellEntryCount);
            cell.count = kCounts[static_cast<size_t>(away)];

            for (uint32_t i = 0; i < cell.count; ++i)
            {
                scene::DrawnCellEntry& entry = s.cellEntries[s.cellEntryCount++];

                entry.kind = kKind;
                entry.z = static_cast<int16_t>(z * (kNear >> 3));
                entry.x = static_cast<int16_t>(x * (kNear >> 3));
            }
        }

        objects.build(s, camera);

        std::array<size_t, 3> drawn{};

        for (const modern::ModelDraw& d : objects.draws())
        {
            ++drawn[static_cast<size_t>(d.depth / 131072.0f)];
        }

        CHECK(objects.report().listObjects == 1);
        CHECK(drawn[0] == 2 * each); // the list's and the camera's cell's
        CHECK(drawn[1] == kCounts[1] * each);
        CHECK(drawn[2] == modern::ModernObjects::kMaxDraws - drawn[0] - drawn[1]);
        CHECK(objects.report().leftOut == kCounts[2] * each - drawn[2]);
    }

    objects.setMap(nullptr);
}

namespace
{
constexpr int32_t kStepWay = 640; // world units a step

// An object flying along x at kStepWay a step, at `clock` steps of it, and its trail as the simulation's ring has it in
// the phase `phase` of its 4 steps: at an offset (-184, 0, 464) the places where the offset's point is a step after
// each was last written (the newest a step ahead), without one where the object was. Each rounded down as the ring's
// are.
void trailSnapshot(scene::FrameSnapshot& s, int32_t clock, int32_t phase, bool offset)
{
    place(s, 6400, 3);
    s.step = s.picture = static_cast<uint32_t>(clock);
    s.stepClock = static_cast<uint32_t>(clock);
    s.timeSteps = clock;
    s.timeMs = (int64_t{clock} * 1000 + 15) / 16;
    s.objectCount = 2;
    s.objects[0] = scene::DrawnObject{};
    s.objects[0].id = 2;
    s.objects[0].afterGround = true;
    s.objects[0].trail = 0;

    scene::DrawnObject& o = s.objects[1];

    o.id = 1;
    o.kind = kKind;
    o.pose.axes = fixed::identityAxes();
    o.pose.position = {(clock - 1000) * kStepWay, 0, 0};
    o.drawn = o.pose;
    o.velocity = {static_cast<int16_t>(kStepWay), 0, 0};
    s.trailCount = 1;

    scene::DrawnTrail& t = s.trails[0];

    t = scene::DrawnTrail{};
    t.position = {4096, 0, 0};
    t.kind = offset ? uint8_t{reborn::sim::kTrailOffset} : uint8_t{0};
    t.widthShift = 2;
    t.colour = 9;
    t.steps = static_cast<uint32_t>(400 + phase);
    t.head = 10;
    t.tail = 20;
    t.followed = 1;

    if (offset)
    {
        t.offset = {-23, 0, 58};
    }

    for (int32_t i = 0; i <= 10; ++i)
    {
        const int32_t back = i == 0 ? 0 : phase + 1 + 4 * (i - 1); // the steps since its last write
        const int32_t x = o.pose.position.x - back * kStepWay + (offset ? kStepWay - 184 : 0);

        t.points[static_cast<size_t>(10 + i)] = {static_cast<int16_t>((x - 4096) >> 3), 0,
                                                 static_cast<int16_t>(offset ? 58 : 0)};
    }
}

// The middle of the ribbon's end at vertices `a` and `b`, in the world.
modern::Vec3 middle(const modern::ModernObjects& objects, const modern::ModernCamera& camera, size_t a, size_t b)
{
    const modern::Vec3& p = objects.trailVertices()[a].at;
    const modern::Vec3& q = objects.trailVertices()[b].at;

    return {(p.x + q.x) / 2 + static_cast<float>(camera.position.x),
            (p.y + q.y) / 2 + static_cast<float>(camera.position.y),
            (p.z + q.z) / 2 + static_cast<float>(camera.position.z)};
}
} // namespace

TEST_CASE("modern objects: a trail begins at its object as drawn, the ring's places not behind it left out")
{
    const SharedCase sharedCase;
    Shared& g = shared();
    modern::ModernObjects& objects = g.objects;

    objects.setModels(&g.models, &g.meshes, &g.tables);
    objects.setMap(nullptr);
    objects.setSettings(modern::ObjectSettings{1, 1, 3});

    for (int32_t phase = 0; phase < 4; ++phase)
    {
        // At an offset: the newest place a step ahead left out, and at phase 0 the one at the start.
        trailSnapshot(g.snapshot, 1000, phase, true);

        const modern::ModernCamera camera = camera640(g.snapshot);

        objects.build(g.snapshot, camera);
        REQUIRE(objects.trailVertices().size() == static_cast<size_t>(phase == 0 ? 9 : 10) * 6);

        modern::Vec3 begin = middle(objects, camera, 0, 1);

        CHECK(closeTo(begin.x, -184.0f, 0.1f));
        CHECK(closeTo(begin.y, 0.0f, 0.1f));
        CHECK(closeTo(begin.z, 464.0f, 0.1f));
        CHECK(objects.trailVertices()[0].share > 0.0f);

        const modern::Vec3 next = middle(objects, camera, 2, 5);

        CHECK(closeTo(next.x, -184.0f - static_cast<float>((phase == 0 ? 4 : phase) * kStepWay), 13.0f));

        // Let go: the ring's newest place as it is.
        g.snapshot.trails[0].followed = -1;
        objects.build(g.snapshot, camera);
        REQUIRE(objects.trailVertices().size() == 60);
        begin = middle(objects, camera, 0, 1);
        CHECK(closeTo(begin.x, static_cast<float>(kStepWay) - 184.0f, 13.0f));

        // Without an offset: from the object itself, its newest place (there too) left out.
        trailSnapshot(g.snapshot, 1000, phase, false);
        objects.build(g.snapshot, camera);
        REQUIRE(objects.trailVertices().size() == 60);
        begin = middle(objects, camera, 0, 1);
        CHECK(closeTo(begin.x, 0.0f, 0.1f));
        CHECK(closeTo(begin.z, 0.0f, 0.1f));
        CHECK(closeTo(middle(objects, camera, 2, 5).x, -static_cast<float>((phase + 1) * kStepWay), 13.0f));
    }

    // An object standing still: no way to be ahead on, every place kept.
    trailSnapshot(g.snapshot, 1000, 1, false);
    g.snapshot.objects[1].velocity = {};
    objects.build(g.snapshot, camera640(g.snapshot));
    CHECK(objects.trailVertices().size() == 66);
}

TEST_CASE("modern objects: a trail begins at the smooth motion's pose, between the steps too")
{
    const SharedCase sharedCase;
    Shared& g = shared();
    modern::ModernObjects& objects = g.objects;

    objects.setModels(&g.models, &g.meshes, &g.tables);
    objects.setMap(nullptr);
    objects.setSettings(modern::ObjectSettings{1, 1, 3});

    for (const modern::SmoothWay way : {modern::SmoothWay::Interpolate, modern::SmoothWay::Predict})
    {
        modern::SmoothMotion& motion = *new modern::SmoothMotion();

        motion.setWay(way);

        for (int32_t step = 0; step < 3; ++step)
        {
            trailSnapshot(g.snapshot, 1000 + step, step, true);
            motion.takeFrame(g.snapshot);
        }

        for (const int64_t since : {int64_t{0}, int64_t{20000}, int64_t{45000}})
        {
            motion.refresh(g.snapshot, since);
            REQUIRE(motion.report().smoothed);

            const modern::ModernCamera camera = camera640(g.snapshot);

            objects.build(g.snapshot, camera, &motion);
            REQUIRE(!objects.trailVertices().empty());

            const float drawn = static_cast<float>(motion.object(1).position.x);
            const modern::Vec3 begin = middle(objects, camera, 0, 1);

            CHECK(closeTo(begin.x, drawn - 184.0f, 0.2f));
            CHECK(closeTo(begin.z, 464.0f, 0.1f));
            CHECK(middle(objects, camera, 2, 5).x < begin.x - static_cast<float>(kStepWay) / 4.0f + 0.2f);
        }

        delete &motion;
    }
}

TEST_CASE("modern objects: the shades within classic's ramp, the brightest at the ramp's top")
{
    const SharedCase sharedCase;

    // Every colour word (16 brightnesses, 32 ramps, the own bit among them) flat and lit, at lights from none to past
    // the brightest, against classic's index (render/classic's flatColour and litColour's arithmetic): the flat look
    // classic's index (lit: within 1, the floats' rounding), the smooth look within the ramp, within half a shade of
    // classic's (lit: one and a half), and at the brightest light at the ramp's top.
    data::PictureTables* tables = new data::PictureTables();

    for (size_t i = 0; i < tables->colourRamps.size(); ++i)
    {
        tables->colourRamps[i] = static_cast<uint8_t>(i);
    }

    for (size_t i = 0; i < tables->defaultBrightness.size(); ++i)
    {
        tables->defaultBrightness[i] = 0xF0;
        tables->defaultRamps[i] = static_cast<uint8_t>(i);
    }

    // The ambient and the sun's light together within 16 bits (the original's sum wraps past them; the floats do not).
    constexpr std::array<int16_t, 6> ambients = {0, 0x1000, 0x2000, 0x3000, 0x4000, 0x5FFF};
    constexpr std::array<int16_t, 2> sunLights = {0, 0x2000};
    constexpr std::array<int16_t, 5> facings = {-0x4000, 0, 0x1000, 0x2000, 0x4000};
    size_t checked = 0;
    size_t flatWrong = 0;
    size_t outsideRamp = 0;
    size_t smoothApart = 0;
    size_t topChecked = 0;
    size_t topMissed = 0;

#if !defined(REBORN_TEST_MINIMAL)
    std::string first;
#endif

    for (uint32_t brightness = 0; brightness < 16; ++brightness)
    {
        for (uint32_t ramp = 0; ramp < 32; ++ramp)
        {
            const auto word = static_cast<uint16_t>(brightness << 8 | ramp);

            for (const bool lit : {false, true})
            {
                for (const int16_t ambient : ambients)
                {
                    for (const int16_t sunLight : sunLights)
                    {
                        for (const int16_t facing : facings)
                        {
                            const modern::ShadeEntry e = modern::shadeEntry(*tables, word, lit, ambient);
                            int32_t light = 0;
                            uint8_t classic = 0;

                            if (lit)
                            {
                                int16_t sum = ambient;

                                if (facing > 0)
                                {
                                    sum = reborn::core::x86::add(
                                        sum, static_cast<int16_t>(reborn::core::x86::sar(
                                                 reborn::core::x86::mul(int32_t{sunLight}, int32_t{facing}), 14)));
                                }

                                const scene::ColourShade shade = scene::litShade(*tables, word);

                                light = static_cast<int16_t>(reborn::core::x86::sar(
                                    reborn::core::x86::mul(int32_t{sum}, int32_t{shade.brightness}), 14));
                                classic =
                                    reborn::render::classic::shadedColour(shade.ramp, light, modern::kEngineColourBase);
                            }
                            else
                            {
                                const scene::ColourShade shade = scene::flatShade(*tables, word);

                                light = static_cast<int16_t>(reborn::core::x86::sar(
                                    reborn::core::x86::mul(int32_t{ambient}, int32_t{shade.brightness}), 14));
                                classic = reborn::render::classic::flatColour(*tables, word, ambient,
                                                                              modern::kEngineColourBase);
                            }

                            const float f = static_cast<float>(facing) / 16384.0f;
                            const float flat = modern::entryShade(e, ambient, sunLight, f, false);
                            const float smooth = modern::entryShade(e, ambient, sunLight, f, true);
                            const float c = static_cast<float>(classic);

                            ++checked;

                            const float slack = lit ? 1.0f : 0.0f;
                            const bool flatOk = flat >= c - slack && flat <= c + slack;
                            bool inRamp = true;
                            bool closeBy = true;

                            if (e.kind < 1.5f)
                            {
                                closeBy = smooth == c;
                            }
                            else
                            {
                                const float top = e.base + 256.0f * e.scale - 1.0f;

                                inRamp = smooth >= e.base && smooth <= top;
                                closeBy = smooth >= c - 0.5f - slack && smooth <= c + 0.5f + slack;

                                if (light >= 0xFF)
                                {
                                    ++topChecked;

                                    if (smooth != top || flat != top)
                                    {
                                        ++topMissed;
                                    }
                                }
                            }

                            flatWrong += flatOk ? 0 : 1;
                            outsideRamp += inRamp ? 0 : 1;
                            smoothApart += closeBy ? 0 : 1;

#if !defined(REBORN_TEST_MINIMAL)
                            if ((!flatOk || !inRamp || !closeBy) && first.empty())
                            {
                                first = "word " + std::to_string(word) + (lit ? " lit" : " flat") + " ambient " +
                                        std::to_string(ambient) + " sun " + std::to_string(sunLight) + " facing " +
                                        std::to_string(facing) + ": classic " + std::to_string(classic) + ", flat " +
                                        std::to_string(flat) + ", smooth " + std::to_string(smooth);
                            }
#endif
                        }
                    }
                }
            }
        }
    }

#if !defined(REBORN_TEST_MINIMAL)
    INFO(first);
#endif

    CHECK(checked == 16 * 32 * 2 * ambients.size() * sunLights.size() * facings.size());
    CHECK(flatWrong == 0);
    CHECK(outsideRamp == 0);
    CHECK(smoothApart == 0);
    CHECK(topChecked > 0);
    CHECK(topMissed == 0);
    delete tables;
}

TEST_CASE("modern objects: a smoke plume's puffs, as many as the original's, larger the older, none past its distance")
{
    const SharedCase sharedCase;
    Shared& g = shared();
    modern::ModernObjects& objects = g.objects;

    objects.setModels(&g.models, &g.meshes, &g.tables);
    objects.setMap(nullptr);
    objects.setSettings(modern::ObjectSettings{1, 1, 3});

    const auto puffs = [&](int32_t distance, int32_t age, uint32_t reach)
    {
        place(g.snapshot, distance, 3);
        g.snapshot.objectCount = 0;
        g.snapshot.trailCount = 0;
        g.snapshot.plumeCount = 1;
        g.snapshot.plumes[0] = scene::DrawnPlume{};
        g.snapshot.plumes[0].size = 20;
        g.snapshot.plumes[0].age = age;
        objects.setSettings(modern::ObjectSettings{reach, 1, 3});
        objects.build(g.snapshot, camera640(g.snapshot));

        return objects.report().puffs;
    };

    const auto patterns = g.tables.fillPatterns;

    for (auto& pattern : g.tables.fillPatterns)
    {
        pattern.fill(0xF);
    }

    // A dark puff is two: its under colour whole, its pattern's over it. The farthest comes in by its part of 8 steps.
    CHECK(puffs(4000, 7, 1) == 2);
    CHECK(puffs(4000, 68, 1) == 3 * 2 + 5);
    CHECK(puffs(4000, 2000, 1) == 3 * 2 + 12);
    CHECK(puffs(4000, -1, 1) == 0);

    // Past 256 times its size (5,120, the last unit whole: 5,376) by the original's depth, scaled by the view's
    // narrower half tangent, not by the straight way.
    const scene::ViewCorners& corners = g.snapshot.camera.corners;

    const auto wider = [](int32_t a, int32_t b)
    {
        a = a < 0 ? -a : a;
        b = b < 0 ? -b : b;

        return a > b ? a : b;
    };

    const int32_t across = wider(corners.left, corners.right);
    const int32_t up = wider(corners.top, corners.bottom);
    const int32_t farthest = 5376 * int32_t{corners.distance} / (across < up ? across : up);

    CHECK(farthest > 5376);
    CHECK(puffs(farthest - 100, 68, 1) == 3 * 2 + 5);
    CHECK(puffs(farthest + 100, 68, 1) == 0);
    CHECK(puffs(farthest + 100, 68, 2) == 3 * 2 + 5);
    CHECK(puffs(2 * farthest + 200, 68, 2) == 0);

    // On a target of twice the pixels it is twice as large: seen twice as far, but by the multiplier at most.
    const auto larger = [&](int32_t distance, uint32_t reach)
    {
        puffs(distance, 68, reach);

        modern::ModernCamera camera;

        CHECK(camera.place(g.snapshot.camera, modern::CameraTarget{1280, 960, modern::kFieldOfViewOriginal}));
        objects.build(g.snapshot, camera);

        return objects.report().puffs;
    };

    CHECK(larger(farthest + 100, 1) == 0);
    CHECK(larger(4 * farthest - 200, 2) == 3 * 2 + 5);
    CHECK(larger(4 * farthest + 400, 2) == 0);
    CHECK(larger(8 * farthest - 400, 4) == 3 * 2 + 5);
    CHECK(larger(8 * farthest + 800, 4) == 0);
    g.tables.fillPatterns = patterns;
    g.snapshot.plumeCount = 0;
    objects.setSettings(modern::ObjectSettings{1, 1, 3});
}

TEST_CASE("modern objects: a plume, a trail and an explosion as soft smoke, in the smooth look with the setting only")
{
    const SharedCase sharedCase;
    Shared& g = shared();
    modern::ModernObjects& objects = g.objects;

    for (auto& pattern : g.tables.fillPatterns)
    {
        pattern.fill(0xF);
    }

    for (size_t i = 0; i < 256; ++i)
    {
        g.snapshot.palette[i] = data::Rgb{uint8_t{100}, uint8_t{100}, uint8_t{100}};
    }

    objects.setMap(nullptr);
    objects.setSettings(modern::ObjectSettings{1, 1, 3});
    objects.setModels(&g.models, &g.meshes, &g.tables);

    const auto pieces = [&] { return objects.smoke() == nullptr ? size_t{0} : objects.smoke()->count(); };

    // A trail: a piece from each place to the next, none of the ribbon's corners.
    trailSnapshot(g.snapshot, 1000, 1, true);
    objects.build(g.snapshot, camera640(g.snapshot));

    const size_t ribbons = objects.trailVertices().size() / 6;

    CHECK(ribbons == 10);
    CHECK(pieces() == 0);
    objects.setSmoke(modern::Smoke::Soft);
    objects.build(g.snapshot, camera640(g.snapshot));
    CHECK(pieces() == ribbons);
    CHECK(objects.trailVertices().empty());
    CHECK_FALSE(objects.empty());
    objects.setLook(modern::Look::Flat);
    objects.build(g.snapshot, camera640(g.snapshot));
    CHECK(pieces() == 0);
    CHECK(objects.trailVertices().size() == ribbons * 6);
    objects.setLook(modern::Look::Smooth);

    // A plume: a piece a puff, where before a dark one was two discs.
    place(g.snapshot, 4000, 3);
    g.snapshot.objectCount = 0;
    g.snapshot.plumeCount = 1;
    g.snapshot.plumes[0] = scene::DrawnPlume{};
    g.snapshot.plumes[0].size = 20;
    g.snapshot.plumes[0].age = 68;
    objects.build(g.snapshot, camera640(g.snapshot));
    CHECK(pieces() == 3 + 5);
    CHECK(objects.trailVertices().empty());

    // It thins out over the last quarter of its reach (256 of its sizes and one unit's, by the original's depth), so
    // that it is not gone at once.
    const auto nearest = [&](int32_t distance)
    {
        g.snapshot.camera.pose.position.z = -distance;
        objects.build(g.snapshot, camera640(g.snapshot));

        return pieces() == 0 ? 0.0f : objects.smoke()->piece(pieces() - 1)[0].share;
    };

    const scene::ViewCorners& corners = g.snapshot.camera.corners;
    const float up = static_cast<float>(corners.top < 0 ? -corners.top : corners.top);
    const float farthest = 5376.0f * static_cast<float>(corners.distance) / up;
    const float near = nearest(static_cast<int32_t>(0.7f * farthest));

    CHECK(near > 0.0f);
    CHECK(closeTo(nearest(static_cast<int32_t>(0.875f * farthest)), 0.5f * near, 0.02f * near));
    CHECK(nearest(static_cast<int32_t>(0.99f * farthest)) < 0.06f * near);
    g.snapshot.camera.pose.position.z = -4000;
    objects.setSmoke(modern::Smoke::Strong); // more between them, and the fire's light
    objects.build(g.snapshot, camera640(g.snapshot));
    CHECK(pieces() > 3 + 5);
    objects.setSmoke(modern::Smoke::Off);
    objects.build(g.snapshot, camera640(g.snapshot));
    CHECK(pieces() == 0);
    CHECK_FALSE(objects.trailVertices().empty());

    // An effect: a see-through face with eight corners about the model's middle is a puff, not drawn as it is; it
    // thins out over its last steps.
    Bytes burst;

    writeBurst(burst);

    data::Model model;

    REQUIRE(model.open(burst.bytes()) == data::ModelError::None);
    g.models.models[kKind] = model;
    g.meshes.build(g.models, nullptr, nullptr);
    objects.setModels(&g.models, &g.meshes, &g.tables);
    place(g.snapshot, 4000, 3);

    scene::DrawnObject& o = g.snapshot.objects[0];

    o.afterGround = true;
    o.stateCount = 2;
    o.states[1] = 5;
    o.stepsLeft = 40;
    objects.build(g.snapshot, camera640(g.snapshot));
    CHECK(pieces() == 0);
    CHECK(objects.draws().size() == 1);
    objects.setSmoke(modern::Smoke::Soft);
    objects.build(g.snapshot, camera640(g.snapshot));
    REQUIRE(pieces() == 1);
    CHECK(objects.draws().empty());

    const float whole = objects.smoke()->piece(0)[0].share;

    CHECK(whole > 0.5f);
    o.stepsLeft = 4;
    o.states[1] = 41;
    objects.build(g.snapshot, camera640(g.snapshot));
    REQUIRE(pieces() == 1);
    CHECK(closeTo(objects.smoke()->piece(0)[0].share, whole / 2.0f, 0.01f));

    // Far away: beyond half its kind's draw distance (3,000 m) by the objects' reach, however low the detail.
    o.stepsLeft = 40;
    o.states[1] = 5;

    const auto far = [&](int32_t metres, uint32_t distance)
    {
        g.snapshot.camera.pose.position.z = -32 * metres;
        objects.setSettings(modern::ObjectSettings{distance, 1, 3});
        objects.build(g.snapshot, camera640(g.snapshot));

        return pieces();
    };

    CHECK(far(1400, 1) == 1);
    CHECK(far(1700, 1) == 0);
    CHECK(far(1700, 4) == 1);
    CHECK(far(5800, 4) == 1);
    CHECK(far(6200, 4) == 0);
    objects.setSettings(modern::ObjectSettings{1, 1, 3});
    g.snapshot.camera.pose.position.z = -4000;

    // A missile that went off is its own explosion, among the bodies in the air.
    o.afterGround = false;
    objects.build(g.snapshot, camera640(g.snapshot));
    CHECK(pieces() == 1);
    CHECK(objects.draws().empty());

    // Any other object with such a face keeps it.
    o.stepsLeft = -1;
    objects.build(g.snapshot, camera640(g.snapshot));
    CHECK(pieces() == 0);
    CHECK(objects.draws().size() == 1);
}

TEST_CASE("modern objects: a flame's faces as a soft flame, in the smooth look with the smoke's setting only")
{
    const SharedCase sharedCase;
    Shared& g = shared();
    modern::ModernObjects& objects = g.objects;

    g.tables.fillPatterns[reborn::test::FlameSample::kPattern].fill(0x5);
    objects.setMap(nullptr);
    objects.setSettings(modern::ObjectSettings{1, 1, 3});

    const reborn::test::FlameBytes bytes = reborn::test::FlameSample{}.bytes();
    data::Model model;

    REQUIRE(model.open(bytes) == data::ModelError::None);
    g.models.models[kKind] = model;
    g.meshes.build(g.models, nullptr, nullptr);
    objects.setModels(&g.models, &g.meshes, &g.tables);
    place(g.snapshot, 8000, 3);
    g.snapshot.palette.fill(data::Rgb{uint8_t{250}, uint8_t{250}, uint8_t{80}});

    const auto pieces = [&] { return objects.smoke() == nullptr ? size_t{0} : objects.smoke()->count(); };

    objects.build(g.snapshot, camera640(g.snapshot));
    CHECK(objects.draws().size() == 1);
    CHECK(pieces() == 0);
    objects.setSmoke(modern::Smoke::Soft);
    objects.build(g.snapshot, camera640(g.snapshot));
    CHECK(objects.draws().empty());

    const size_t soft = pieces();

    CHECK(soft > 20);
    CHECK(objects.smoke()->piece(0)[0].above == modern::kFlameAbove);
    objects.setSmoke(modern::Smoke::Strong); // and its light in the air
    objects.build(g.snapshot, camera640(g.snapshot));
    CHECK(pieces() == soft + 1);
    objects.setLook(modern::Look::Flat);
    objects.build(g.snapshot, camera640(g.snapshot));
    CHECK(objects.draws().size() == 1);
    CHECK(pieces() == 0);
    objects.setLook(modern::Look::Smooth);
    objects.setSmoke(modern::Smoke::Off);
    objects.build(g.snapshot, camera640(g.snapshot));
    CHECK(objects.draws().size() == 1);
    CHECK(pieces() == 0);
}

TEST_CASE(
    "modern objects: the cloud layer's clouds by the objects' reach, four times at most; soft by the smoke's setting")
{
    const SharedCase sharedCase;
    Shared& g = shared();
    modern::ModernObjects& objects = g.objects;

    objects.setMap(nullptr);
    objects.setModels(&g.models, &g.meshes, &g.tables);
    place(g.snapshot, 0, 3);
    g.snapshot.objectCount = 0;
    g.snapshot.palette.fill(data::Rgb{uint8_t{180}, uint8_t{180}, uint8_t{180}});

    // The kind's reach just over the squares' side: ahead of an eye at a square's beginning stands one in its square,
    // and as many more as the multiplier reaches.
    g.models.kinds[kKind].drawDistance = 0x7FFF;
    g.models.kinds[kKind].radius = 20;

    constexpr int32_t kSide = scene::kCloudSquareSide;

    g.snapshot.camera.pose.position = {0, 0, 0};

    for (scene::DrawnCloud& cloud : g.snapshot.clouds)
    {
        cloud = {kKind, {0, 0, kSide / 2}};
    }

    const auto draws = [&](uint32_t reach)
    {
        objects.setSettings(modern::ObjectSettings{reach, 1, 3});
        objects.build(g.snapshot, camera640(g.snapshot));

        return objects.draws().size();
    };

    CHECK(draws(1) == 0);
    g.snapshot.cloudLayer = true;

    const size_t one = draws(1);

    CHECK(one >= scene::kClouds);
    CHECK(one % scene::kClouds == 0);
    CHECK(draws(2) > one);

    const size_t four = draws(4);

    CHECK(four > draws(2));
    CHECK(draws(8) == four);
    CHECK(draws(64) == four);
    CHECK(draws(0) == one);

    // Soft: pieces in place of the draws, thinner the nearer to the end of the reach; the flat look has the models.
    const auto pieces = [&] { return objects.smoke() == nullptr ? size_t{0} : objects.smoke()->count(); };

    objects.setSmoke(modern::Smoke::Soft);
    CHECK(draws(1) == 0);
    CHECK(pieces() >= scene::kClouds);

    for (size_t i = 0; i < pieces(); ++i)
    {
        CHECK(objects.smoke()->piece(i)[0].above < modern::kFlameAbove);
        CHECK(objects.smoke()->piece(i)[0].share > 0.0f);
    }

    objects.setLook(modern::Look::Flat);
    CHECK(draws(1) == one);
    CHECK(pieces() == 0);
    objects.setLook(modern::Look::Smooth);
    objects.setSmoke(modern::Smoke::Off);
    CHECK(draws(1) == one);
    CHECK(pieces() == 0);
}
