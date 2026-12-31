#include "render/model/ModelPicture.h"

#include "data/Model.h"
#include "render/modern/ModernObjects.h"
#include "render/modern/ObjectPainter.h"
#include "scene/FrameSnapshot.h"
#include "scene/ObjectModels.h"
#include "scene/Views.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace reborn::render::model
{

using modern::ModelDraw;
using modern::Vec3;
using namespace reborn::render::gl;

namespace
{
constexpr uint16_t kSunFlag = 0x2; // the camera's flag of the time of day: the sun is up, no lamp shines
constexpr float kDegree = 3.14159265358979323846f / 180.0f;
constexpr float kFills = 0.94f;     // of the room's smaller side the model's sphere takes
constexpr float kSeenUnder = 14.0f; // degrees from the view's axis to the sphere's edge
constexpr float kSteepest = 89.0f;  // looked at from straight above it would have no heading

Vec3 times(const Vec3& v, float by)
{
    return {v.x * by, v.y * by, v.z * by};
}

Vec3 plus(const Vec3& a, const Vec3& b)
{
    return {a.x + b.x, a.y + b.y, a.z + b.z};
}

Vec3 less(const Vec3& a, const Vec3& b)
{
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}

Vec3 cross(const Vec3& a, const Vec3& b)
{
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

Vec3 unit(const Vec3& v)
{
    const float length = std::sqrt(modern::dot(v, v));

    return length > 0.0f ? times(v, 1.0f / length) : Vec3{1.0f, 0.0f, 0.0f};
}

// The way from the model's middle to the eye.
Vec3 eyeAt(float heading, float pitch)
{
    const float h = heading * kDegree;
    const float p = pitch * kDegree;

    return {std::cos(p) * std::cos(h), std::sin(p), std::cos(p) * std::sin(h)};
}

int16_t oneFourteen(float v)
{
    return static_cast<int16_t>(std::lround(std::clamp(v, -1.0f, 1.0f) * 16384.0f));
}

bool hasCorners(data::ModelFaceKind kind)
{
    using Kind = data::ModelFaceKind;

    return kind == Kind::Line || kind == Kind::Loop || kind == Kind::Polygon || kind == Kind::Patterned ||
           kind == Kind::Detail;
}

// The corners of a draw's faces, each given to `visit` in the world relative to the camera.
template <typename Visit>
void corners(const modern::ModelMeshes& meshes, const ModelDraw& draw, Visit&& visit)
{
    const modern::ModelMesh& mesh = meshes.mesh(draw.mesh);
    const int16_t shift = mesh.shape.head().shift;
    const float unit = shift > 0 && shift < 16 ? static_cast<float>(1u << shift) : 1.0f;

    const auto cornersOf = [&](const data::ModelShape& shape, int32_t faces, const Vec3& from)
    {
        const int16_t ownShift = shape.head().shift;
        const float scale = ownShift > 0 && ownShift < 16 ? static_cast<float>(1u << ownShift) : 1.0f;

        for (int32_t i = 0; i < faces; ++i)
        {
            const data::ModelFace face = shape.face(i);

            if (!hasCorners(face.kind()))
            {
                continue;
            }

            for (int32_t k = 0; k < face.cornerCount(); ++k)
            {
                const data::ModelVertexRecord v = shape.vertex(face.corner(k));
                const Vec3 at = plus(from, {v.x * scale, v.y * scale, v.z * scale});

                visit(plus(draw.origin, plus(times(draw.axes[0], at.x),
                                             plus(times(draw.axes[1], at.y), times(draw.axes[2], at.z)))));
            }
        }
    };

    const int32_t faces = std::min<int32_t>(mesh.shape.faceCount(), meshes.level(mesh, draw.level).faceCount);

    cornersOf(mesh.shape, faces, Vec3{});

    // A joined mesh draws its parts' models with its own faces.
    for (int32_t i = 0; mesh.joined && i < faces; ++i)
    {
        const data::ModelFace face = mesh.shape.face(i);

        if (face.kind() == data::ModelFaceKind::PartModel)
        {
            const data::ModelPartRecord part = face.part();
            const data::ModelShape nested = mesh.shape.nested(part.reference);

            cornersOf(nested, nested.faceCount(), {part.pivot[0] * unit, part.pivot[1] * unit, part.pivot[2] * unit});
        }
    }
}
} // namespace

struct ModelPicture::Parts
{
    const scene::ObjectModels* models = nullptr;
    data::PictureTables tables{};
    data::FramePalette palette{};
    ModelLight light{};
    modern::ModernObjects objects;
    modern::ObjectPainter painter;
    scene::FrameSnapshot snapshot;
    modern::ModernCamera camera;
    GLuint paletteTexture = 0;
    std::array<ModelBounds, data::kObjectKinds> bounds{};
    std::array<bool, data::kObjectKinds> measured{};
};

ModelPicture::ModelPicture() : parts_(std::make_unique<Parts>()) {}

ModelPicture::~ModelPicture()
{
    destroy();
}

void ModelPicture::setModels(const scene::ObjectModels& models, const data::PictureTables& tables,
                             const data::FramePalette& palette, const ModelLight& light)
{
    Parts& p = *parts_;

    p.models = &models;
    p.tables = tables;
    p.palette = palette;
    p.light = light;
    p.measured = {};

    modern::ObjectSettings settings;

    settings.distance = 1000; // of any kind, however near the flight leaves it out
    settings.detail = 1000000;
    p.objects.setSettings(settings);
    p.snapshot.viewDrawn = true;
    p.snapshot.worldDrawn = true;
    p.snapshot.view = scene::ViewKind::None;
    p.snapshot.timeOfDay = {};
    p.snapshot.timeOfDay.cameraFlags = kSunFlag; // without shadows: there is no ground
    p.snapshot.timeOfDay.ambient = light.ambient;
    p.snapshot.timeOfDay.sunLight = light.sun;
    p.snapshot.objectCount = 1;

    core::fixed::Pose& pose = p.snapshot.objects[0].drawn;

    pose = {};
    pose.axes.axis[0].x = 0x4000;
    pose.axes.axis[1].y = 0x4000;
    pose.axes.axis[2].z = 0x4000;
}

bool ModelPicture::create(const gl::Functions& functions, char* log, size_t logSize)
{
    Parts& p = *parts_;

    destroy();

    if (p.models == nullptr || !p.painter.create(functions, log, logSize))
    {
        return false;
    }

    gl_ = &functions;
    p.painter.setTables(p.tables);
    p.painter.setModels(p.models);
    p.objects.setModels(p.models, &p.painter.meshes(), &p.tables);

    std::array<uint8_t, 256 * 4> rgba{};

    for (size_t i = 0; i < p.palette.size(); ++i)
    {
        rgba[i * 4] = p.palette[i].r;
        rgba[i * 4 + 1] = p.palette[i].g;
        rgba[i * 4 + 2] = p.palette[i].b;
        rgba[i * 4 + 3] = 255;
    }

    functions.genTextures(1, &p.paletteTexture);
    functions.activeTexture(kTexture0 + 1);
    functions.bindTexture(kTexture2d, p.paletteTexture);
    setSampling(functions, Filter::Nearest, Wrap::ClampToEdge);
    functions.pixelStorei(kUnpackAlignment, 4);
    functions.texImage2D(kTexture2d, 0, static_cast<GLint>(kRgba), 256, 1, 0, kRgba, kUnsignedByte, rgba.data());
    functions.bindTexture(kTexture2d, 0);
    functions.activeTexture(kTexture0);

    return true;
}

void ModelPicture::destroy()
{
    if (gl_ == nullptr)
    {
        return;
    }

    Parts& p = *parts_;

    p.objects.setModels(nullptr, nullptr, nullptr);
    p.painter.setModels(nullptr);
    p.painter.destroy();
    gl_->deleteTextures(1, &p.paletteTexture);
    p.paletteTexture = 0;
    gl_ = nullptr;
}

// The kind's draws seen from `eye` (a direction from `middle`), so far from it.
bool ModelPicture::build(size_t kind, const Vec3& eye, const Vec3& middle, float distance)
{
    Parts& p = *parts_;

    if (gl_ == nullptr || kind == 0 || kind >= data::kObjectKinds)
    {
        return false;
    }

    modern::ModernCamera& camera = p.camera;
    const Vec3 at = plus(middle, times(eye, distance));
    const auto whole = [](float v) { return static_cast<int32_t>(std::floor(v)); };

    camera.position = {whole(at.x), whole(at.y), whole(at.z)};
    camera.fraction = {at.x - std::floor(at.x), at.y - std::floor(at.y), at.z - std::floor(at.z)};

    const Vec3 ahead = times(eye, -1.0f);
    const Vec3 right = unit(cross(ahead, {0.0f, 1.0f, 0.0f}));

    camera.axes = {right, cross(ahead, right), ahead};
    camera.scale = 1.0f;

    // The light comes over the viewer's left shoulder: the sides seen are shaded, none of them black.
    const Vec3 sun = unit(plus(times(camera.axes[0], -0.55f), plus(times(camera.axes[1], -0.75f), times(eye, 0.85f))));

    p.snapshot.timeOfDay.sunDirection.x = oneFourteen(sun.x);
    p.snapshot.timeOfDay.sunDirection.y = oneFourteen(sun.y);
    p.snapshot.timeOfDay.sunDirection.z = oneFourteen(sun.z);
    p.snapshot.objects[0].kind = static_cast<uint32_t>(kind);
    p.objects.setLook(modern::Look::Smooth);
    p.objects.repeatDrawSeed();
    p.objects.build(p.snapshot, camera);

    return !p.objects.draws().empty();
}

const ModelBounds& ModelPicture::bounds(size_t kind)
{
    static const ModelBounds kNone;
    Parts& p = *parts_;

    if (gl_ == nullptr || kind >= data::kObjectKinds)
    {
        return kNone;
    }

    if (p.measured[kind])
    {
        return p.bounds[kind];
    }

    p.measured[kind] = true;

    // From far away on every side: a model with sides draws each part only from where it is seen.
    constexpr float kFar = 200000.0f;
    modern::ModernCamera& camera = p.camera;

    camera.width = camera.height = 1000;
    camera.centreX = camera.centreY = camera.pixelsX = camera.pixelsY = 500.0f;

    std::vector<Vec3> places;

    for (const float pitch : {-80.0f, -35.0f, 0.0f, 35.0f, 80.0f})
    {
        for (int turn = 0; turn < 8; ++turn)
        {
            if (!build(kind, eyeAt(45.0f * static_cast<float>(turn), pitch), {}, kFar))
            {
                continue;
            }

            const Vec3 origin = camera.relative({0, 0, 0});

            for (const ModelDraw& draw : p.objects.draws())
            {
                corners(p.painter.meshes(), draw, [&](const Vec3& at) { places.push_back(less(at, origin)); });
            }
        }
    }

    ModelBounds& bounds = p.bounds[kind];

    if (places.empty())
    {
        return bounds;
    }

    Vec3 low = places.front();
    Vec3 high = low;

    for (const Vec3& at : places)
    {
        low = {std::min(low.x, at.x), std::min(low.y, at.y), std::min(low.z, at.z)};
        high = {std::max(high.x, at.x), std::max(high.y, at.y), std::max(high.z, at.z)};
    }

    bounds.size = less(high, low);
    bounds.middle = times(plus(low, high), 0.5f);

    for (const Vec3& at : places)
    {
        const Vec3 out = less(at, bounds.middle);

        bounds.radius = std::max(bounds.radius, std::sqrt(modern::dot(out, out)));
    }

    return bounds;
}

bool ModelPicture::draw(size_t kind, const ModelLook& look, const ModelRoom& room)
{
    Parts& p = *parts_;
    const float wide = room.fit.right - room.fit.left;
    const float high = room.fit.bottom - room.fit.top;
    const auto left = static_cast<GLint>(std::floor(std::max(room.cut.left, 0.0f)));
    const auto top = static_cast<GLint>(std::floor(std::max(room.cut.top, 0.0f)));
    const GLint right = std::min(static_cast<GLint>(std::ceil(room.cut.right)), room.width);
    const GLint bottom = std::min(static_cast<GLint>(std::ceil(room.cut.bottom)), room.height);

    if (gl_ == nullptr || !(wide >= 1.0f) || !(high >= 1.0f) || right <= left || bottom <= top)
    {
        return false;
    }

    const ModelBounds bounds = this->bounds(kind);

    if (!(bounds.radius > 0.0f))
    {
        return false;
    }

    const float distance = bounds.radius / std::sin(kSeenUnder * kDegree);
    modern::ModernCamera& camera = p.camera;

    camera.width = room.width;
    camera.height = room.height;
    camera.centreX = (room.fit.left + room.fit.right) * 0.5f;
    camera.centreY = (room.fit.top + room.fit.bottom) * 0.5f;

    // Nearer is a longer lens, not a step into the model.
    camera.pixelsX = camera.pixelsY =
        std::min(wide, high) * 0.5f * kFills / std::tan(kSeenUnder * kDegree) * std::max(look.nearer, 0.01f);

    if (!build(kind, eyeAt(look.heading, std::clamp(look.pitch, -kSteepest, kSteepest)), bounds.middle, distance))
    {
        return false;
    }

    const gl::Functions& f = *gl_;

    f.viewport(0, 0, room.width, room.height);
    f.enable(kScissorTest);
    f.scissor(left, room.height - bottom, right - left, bottom - top);
    f.disable(kStencilTest);
    f.colorMask(kTrue, kTrue, kTrue, kTrue);
    f.depthMask(kTrue);
    clearDepth(f, 1.0f);
    f.clear(kDepthBufferBit);

    const modern::DepthPass pass{distance - bounds.radius * 1.05f, distance + bounds.radius * 1.05f};
    const modern::ObjectPainter::Light light{static_cast<float>(p.light.ambient), static_cast<float>(p.light.sun)};

    p.painter.draw(p.objects, camera, pass, modern::Look::Smooth, light, p.paletteTexture, room.stencilBits > 0);
    f.disable(kDepthTest);
    f.disable(kBlend);
    f.disable(kScissorTest);
    f.activeTexture(kTexture0 + 1);
    f.bindTexture(kTexture2d, 0);
    f.activeTexture(kTexture0);
    f.useProgram(0);

    return p.painter.drawn() > 0;
}

} // namespace reborn::render::model
