#include "render/modern/ModernObjects.h"

#include "render/modern/FlameLook.h"
#include "render/modern/LampGlow.h"

#include "core/FixedMath.h"
#include "core/X86.h"
#include "scene/FrameSnapshot.h"
#include "scene/ModelParts.h"
#include "scene/ObjectModels.h"
#include "sim/SimObject.h"
#include "sim/Trail.h"

#include <new>

namespace reborn::render::modern
{

namespace x86 = core::x86;
namespace fixed = core::fixed;

namespace
{
constexpr float kOne = 16384.0f;
constexpr float kFlatPartLayers = 4.0f; // a flat part over what it lies on (its plane may only near the curved one)
constexpr float kSamePlane = 0.999f;    // two flat parts' normals this near parallel ...
constexpr float kPlaneApart = 4.0f;  // ... and their planes this near (world units): the later drawn over the earlier
constexpr float kLiesAlong = 0.9f;   // a face a flat part lies on: their normals this near parallel ...
constexpr float kLiesWithin = 0.25f; // ... and above it by at most this part of its shorter side
constexpr float kLevelFace = 0.25f;  // a face's corners this near one plane (the model's units): taken whole
constexpr float kNearest = 8.0f;     // nothing nearer the camera than this (world units) is drawn

// The original's numbers the objects' drawing reads (render-classic.md "The objects").
constexpr int32_t kNearKinds = 20000;      // a kind drawn nearer than this: beyond half of it a dot (aircraft only)
constexpr int32_t kKindsWithShape = 0x16B; // a part's kind below this
constexpr uint16_t kKindFlat = 0x40;
constexpr uint16_t kKindCrater = 0x80;
constexpr uint16_t kKindOnGround = 0x800;
constexpr uint8_t kColourBase = kEngineColourBase;
constexpr uint8_t kFarColour = 8;            // the marks'
constexpr size_t kFarGlyph = 4;              // the dots' fifth symbol: the far objects' and the nearest light points'
constexpr uint16_t kFlagDay = 0x1;           // the camera's flag: the shadows drawn
constexpr float kLowestSun = 9502.0f / kOne; // the shadow's sun at least this high (0x251E)
constexpr int kMaxDepth = 16;                // the parts' nesting followed
constexpr float kGroundLayers = 2.0f;        // a flat kind's and a crater's layers over the ground
constexpr float kTrailJoin = 0.25f; // a trail's first place this part of a step's way behind its start, or farther

int32_t sideFacing(const data::ModelShape& shape, const Vec3& eye);

Vec3 add(const Vec3& a, const Vec3& b)
{
    return {a.x + b.x, a.y + b.y, a.z + b.z};
}

Vec3 scaled(const Vec3& a, float k)
{
    return {a.x * k, a.y * k, a.z * k};
}

Vec3 negated(const Vec3& a)
{
    return {-a.x, -a.y, -a.z};
}

// A smoothed coordinate to the simulation's integers, the nearest.
int32_t roundedUnits(double value)
{
    const double held = value > 2147483647.0 ? 2147483647.0 : (value < -2147483648.0 ? -2147483648.0 : value);

    return static_cast<int32_t>(held < 0.0 ? held - 0.5 : held + 0.5);
}

int32_t greater(int32_t a, int32_t b)
{
    return a > b ? a : b;
}

float lesser(float a, float b)
{
    return a < b ? a : b;
}

// How much is left of what thins out over the last quarter of its reach (the soft smoke, the clouds): none at its end.
float thinning(float away, float reach)
{
    constexpr float kThins = 0.25f;
    const float left = reach > 0.0f ? 1.0f - away / reach : 0.0f;

    return left <= 0.0f ? 0.0f : (left < kThins ? left / kThins : 1.0f);
}

// A share (0 to 1) as the draws hold it.
uint8_t partOf255(float share)
{
    return static_cast<uint8_t>(share * 255.0f + 0.5f);
}

// The light a fire throws into the air around it (the strong smoke).
constexpr SmokeColour kFireLight{1.0f, 0.42f, 0.14f, 1.0f};

Vec3 cross(const Vec3& a, const Vec3& b)
{
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

Vec3 along(const std::array<Vec3, 3>& axes, const Vec3& v)
{
    return add(add(scaled(axes[0], v.x), scaled(axes[1], v.y)), scaled(axes[2], v.z));
}

// The inverse of the axes (as columns) applied to v; v itself when they have no inverse.
Vec3 inverseAlong(const std::array<Vec3, 3>& m, const Vec3& v)
{
    const Vec3& a = m[0];
    const Vec3& b = m[1];
    const Vec3& c = m[2];

    // The rows of the inverse: the cross products over the determinant.
    const Vec3 r0{b.y * c.z - b.z * c.y, b.z * c.x - b.x * c.z, b.x * c.y - b.y * c.x};
    const Vec3 r1{c.y * a.z - c.z * a.y, c.z * a.x - c.x * a.z, c.x * a.y - c.y * a.x};
    const Vec3 r2{a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
    const float determinant = dot(a, r0);

    if (determinant == 0.0f)
    {
        return v;
    }

    return {dot(r0, v) / determinant, dot(r1, v) / determinant, dot(r2, v) / determinant};
}

Vec3 unit(const Vec3& v)
{
    const float length = squareRoot(dot(v, v));

    return length > 0.0f ? scaled(v, 1.0f / length) : v;
}

// A ramp's first frame index and its shades per unit of light (render-classic.md "The objects": ramp 0 grey, 32
// shades from 0x10; the others 16 from (ramp + 2) << 4; ramp 0xE is 7, else the low 3 bits, 7 as 0).
void rampOf(uint32_t ramp, ShadeEntry& entry)
{
    uint32_t r = 7;

    if (ramp != 0xE)
    {
        r = ramp & 7;

        if (r == 7)
        {
            r = 0;
        }
    }

    entry.base = r == 0 ? static_cast<float>(kColourBase + 0x10) : static_cast<float>(kColourBase + ((r + 2) << 4));
    entry.scale = r == 0 ? 1.0f / 8.0f : 1.0f / 16.0f;
}

// The double-precision sine of a binary angle (0x4000 a whole turn), for models drawn without the game's tables.
float seriesSine(int32_t angle)
{
    double x = static_cast<double>(angle & 0x3FFF) * (2.0 * 3.14159265358979323846 / 16384.0);

    if (x > 3.14159265358979323846)
    {
        x -= 2.0 * 3.14159265358979323846;
    }

    const double x2 = x * x;
    double term = x;
    double sum = 0.0;

    for (int n = 0; n < 12; ++n)
    {
        sum += term;
        term *= -x2 / static_cast<double>((2 * n + 2) * (2 * n + 3));
    }

    return static_cast<float>(sum);
}
} // namespace

void ModernObjects::setModels(const scene::ObjectModels* models, const ModelMeshes* meshes,
                              const data::PictureTables* tables)
{
    models_ = models;
    meshes_ = meshes;
    tables_ = tables;
    softKinds_.fill(0);
    flames_.fill(0);

    if (cloudShapes_ != nullptr)
    {
        cloudShapes_->count = 0;
    }

    forgetCells();

    if (tables_ != nullptr)
    {
        for (size_t i = 0; i < patternShares_.size(); ++i)
        {
            patternShares_[i] = patternShare(i);
        }

        seed_ = tables_->drawSeed;

        for (size_t i = 0; i < data::kModelColourSlots; ++i)
        {
            defaultColours_[2 * i] = static_cast<uint8_t>(tables_->defaultModelColours[i]);
            defaultColours_[2 * i + 1] = static_cast<uint8_t>(tables_->defaultModelColours[i] >> 8);
        }
    }
}

struct ModernObjects::CellCache
{
    std::array<CellSlot, size_t{kCellSlotsSide} * kCellSlotsSide> slots;
    std::array<CellObject, kMaxCachedObjects> pool;
    size_t used = 0;
};

ModernObjects::~ModernObjects()
{
    delete cells_;
    delete[] lamps_;
    delete smoke_;
    delete cloudShapes_;
    delete shadowGround_;
}

void ModernObjects::setLamps(bool on)
{
    if (on && lamps_ == nullptr)
    {
        lamps_ = new (std::nothrow) LampDraw[kMaxLamps];
    }

    lampsOn_ = on && lamps_ != nullptr;
}

void ModernObjects::setSmoke(Smoke look)
{
    if (look != Smoke::Off && smoke_ == nullptr)
    {
        smoke_ = new (std::nothrow) SoftSmoke;
    }

    if (look != Smoke::Off && cloudShapes_ == nullptr)
    {
        cloudShapes_ = new (std::nothrow) CloudShapes;
    }

    smokeLook_ = smoke_ != nullptr ? look : Smoke::Off;
}

void ModernObjects::setGroundShadows(bool on)
{
    if (on && shadowGround_ == nullptr)
    {
        shadowGround_ = new (std::nothrow) ShadowGround;

        if (shadowGround_ != nullptr)
        {
            shadowGround_->setMap(mapFiles_);
        }
    }

    groundShadows_ = on && shadowGround_ != nullptr;
}

void ModernObjects::setMap(sim::MapFiles* files)
{
    mapFiles_ = files;

    if (shadowGround_ != nullptr)
    {
        shadowGround_->setMap(files);
    }

    blocks_.reset();
    ground_.reset();
    forgetCells();

    if (files != nullptr)
    {
        if (cells_ == nullptr)
        {
            cells_ = new (std::nothrow) CellCache;
        }

        blocks_.emplace(*files);
        ground_.emplace(*files);
    }
}

float ModernObjects::sine(int32_t angle) const
{
    if (models_ != nullptr && models_->trig != nullptr)
    {
        return static_cast<float>(fixed::sine(models_->trig->tables(), angle)) / kOne;
    }

    return seriesSine(angle);
}

float ModernObjects::cosine(int32_t angle) const
{
    if (models_ != nullptr && models_->trig != nullptr)
    {
        return static_cast<float>(fixed::cosine(models_->trig->tables(), angle)) / kOne;
    }

    return seriesSine(angle + 0x1000);
}

scene::ColourWords ModernObjects::ownColours(const data::ModelShape& shape) const
{
    scene::ColourWords own;

    if (shape.head().colours == 0)
    {
        own.bytes = std::span<const uint8_t>(defaultColours_.data(), defaultColours_.size());
    }
    else
    {
        const std::span<const uint8_t> table = shape.bytesFrom(shape.head().colours);

        own.bytes = table.size() >= 2 ? table.subspan(2) : std::span<const uint8_t>();
    }

    return own;
}

float ModernObjects::groundUnder(int32_t x, int32_t z)
{
    int32_t height = 0;

    if (ground_)
    {
        height = ground_->height(z, x).height;
    }

    return static_cast<float>(int64_t{height} - cameraAt_.y);
}

void ModernObjects::build(const scene::FrameSnapshot& snapshot, const ModernCamera& camera, const SmoothMotion* motion)
{
    // The radar screen's scene through its own tables (the radar's ramps), as the original swaps them in around it.
    const data::PictureTables* const viewTables = tables_;

    if (screen_ != nullptr && tables_ != nullptr && screen_->tables != nullptr)
    {
        tables_ = screen_->tables;
    }

    buildScene(snapshot, camera, screen_ != nullptr ? nullptr : motion);
    tables_ = viewTables;
}

void ModernObjects::buildScene(const scene::FrameSnapshot& snapshot, const ModernCamera& camera,
                               const SmoothMotion* motion)
{
    drawCount_ = 0;
    coverCount_ = 0;
    markCount_ = 0;
    lampCount_ = 0;
    entryCount_ = 0;
    lastEntryFirst_ = 0;
    lastEntryCount_ = 0;
    resolved_.fill(Resolved{});
    levelCount_ = 0;
    report_ = ObjectsReport{};

    const bool smoothed =
        motion != nullptr && motion->report().smoothed && motion->objectCount() == snapshot.objectCount;

    // The random shapes (an explosion's, a flutter) new every half step, about as often as the original draws a
    // picture: at every refresh they would blur.
    const uint64_t moment =
        smoothed ? uint64_t{motion->momentSteps()} * 2 + (motion->momentFraction() >> 15) : UINT64_MAX;

    if (moment == UINT64_MAX || moment != seedMoment_)
    {
        buildSeed_ = seed_;
    }

    seed_ = buildSeed_;
    seedMoment_ = moment;

    if (models_ == nullptr || meshes_ == nullptr || tables_ == nullptr || !snapshot.viewDrawn)
    {
        if (smoke_ != nullptr)
        {
            smoke_->begin(camera, smokeLook_);
        }

        return;
    }

    snapshot_ = &snapshot;

    if (smoke_ != nullptr)
    {
        smoke_->begin(camera, smokeLook_);
    }

    const std::array<float, 4> tangents{camera.tangentX(static_cast<float>(camera.width)), camera.tangentX(0.0f),
                                        camera.tangentY(static_cast<float>(camera.height)), camera.tangentY(0.0f)};

    for (size_t i = 0; i < sides_.size(); ++i)
    {
        sides_[i] = {tangents[i], squareRoot(1.0f + tangents[i] * tangents[i])};
    }

    cameraAt_ = camera.position;
    camera_ = &camera;

    sim::TimeOfDayState t = smoothed ? motion->timeOfDay() : snapshot.timeOfDay;

    if (screen_ != nullptr)
    {
        t.cameraFlags = screen_->flags;
        t.sunDirection = screen_->sun;
        t.ambient = screen_->ambient;
        t.sunLight = screen_->sunLight;
    }

    if (smoothed)
    {
        slots_.set(*tables_, t.cameraFlags, motion->momentSteps(), motion->momentFraction());
    }
    else
    {
        slots_.set(*tables_, t.cameraFlags, snapshot.stepClock);
    }

    sunWorld_ = unit(Vec3{t.sunDirection.x / kOne, t.sunDirection.y / kOne, t.sunDirection.z / kOne});
    ambient_ = static_cast<float>(t.ambient);
    sunLight_ = static_cast<float>(t.sunLight);
    day_ = (t.cameraFlags & kFlagDay) != 0;

    const std::optional<int16_t> night = slots_.word(0, seed_);

    night_ = night && (*night & 1) != 0;

    // The size factor: the target's pixels per unit of tangent over the original's (its view's half height over its
    // corner's tangent), times the detail.
    const scene::ViewCorners& corners = screen_ != nullptr ? screen_->corners : snapshot.camera.corners;
    const int32_t top = corners.top < 0 ? -corners.top : corners.top;
    const int32_t bottom = corners.bottom < 0 ? -corners.bottom : corners.bottom;
    const int32_t across = top > bottom ? top : bottom;
    const float original =
        across > 0 ? static_cast<float>(camera.halfHeight) * corners.distance / static_cast<float>(across) : 0.0f;
    const float detail = settings_.detail == 0 ? 1.0f : static_cast<float>(settings_.detail);
    const float pixels = original > 0.0f ? camera.pixelsY / original : 1.0f;

    sizeFactor_ = pixels * detail;

    // A plume's reach is the original's of its puff's size on the target: with more pixels it is seen farther, by the
    // objects' multiplier once more at most (so at 1 the original's).
    const float farther = settings_.distance == 0 ? 1.0f : static_cast<float>(settings_.distance);

    plumeFactor_ = farther * (pixels < 1.0f ? 1.0f : lesser(pixels, farther));

    // The distances' shift: the camera's (the radar screen's looks their own).
    distanceShift_ = screen_ != nullptr ? (screen_->distanceShift & 0x1F) : 5;
    cameraScale_ = camera.scale > 0.0f ? camera.scale : 1.0f;

    const auto side = [&](size_t symbol)
    {
        const float width = symbol < tables_->dotSymbols.size()
                                ? static_cast<float>(tables_->dotSymbols[symbol].symbol().head().width)
                                : 1.0f;
        const float pixels = width * cameraScale_;

        return pixels < 1.0f ? 1.0f : pixels;
    };

    lightSizes_ = {side(0), side(data::kTerrainPointSymbol), side(kFarGlyph)};
    markSize_ = side(kFarGlyph);

    trailVertexCount_ = 0;
    cutCount_ = 0;

    // The picture's moment from the snapshot's step (the smoke rises between the steps).
    const float steps = steps_ =
        smoothed ? static_cast<float>(int64_t{motion->momentSteps()} - static_cast<int64_t>(snapshot.timeSteps)) +
                       static_cast<float>(motion->momentFraction()) / 65536.0f
                 : 0.0f;

    // The radar screen's camera: the cells' objects alone.
    const size_t plumeCount = screen_ != nullptr ? 0 : snapshot.plumeCount;
    const size_t objectCount = screen_ != nullptr ? 0 : snapshot.objectCount;

    for (size_t i = 0; i < plumeCount; ++i)
    {
        const scene::DrawnPlume& smoke = snapshot.plumes[i];
        const size_t at = static_cast<size_t>(smoke.followed);

        if (smoothed && smoke.followed >= 0 && at < snapshot.objectCount)
        {
            const Vec3 source = camera.relativeSmoothed(motion->object(at).position);

            plume(smoke, steps, &source, camera);

            continue;
        }

        plume(smoke, steps, nullptr, camera);
    }

    for (size_t i = 0; i < objectCount; ++i)
    {
        const scene::DrawnObject& object = snapshot.objects[i];

        if (object.plume >= 0)
        {
            continue;
        }

        if (object.trail >= 0 && static_cast<size_t>(object.trail) < snapshot.trailCount)
        {
            const scene::DrawnTrail& ribbon = snapshot.trails[static_cast<size_t>(object.trail)];

            if (ribbon.followed < 0 || static_cast<size_t>(ribbon.followed) >= snapshot.objectCount)
            {
                trail(ribbon, nullptr, camera);
                continue;
            }

            const size_t at = static_cast<size_t>(ribbon.followed);
            const TrailStart start =
                trailStart(ribbon, snapshot.objects[at], smoothed ? &motion->object(at) : nullptr, camera);

            trail(ribbon, &start, camera);

            continue;
        }

        listObject(object, smoothed ? &motion->object(i) : nullptr, camera, settings_.distance);
    }

    if (screen_ == nullptr && snapshot.cloudLayer)
    {
        cloudLayer(snapshot, camera);
    }

    if (softens())
    {
        smoke_->sort();
        report_.puffs = static_cast<uint32_t>(smoke_->count());
        report_.leftOut += smoke_->leftOut();
    }

    cellObjects(camera);
    report_.draws = static_cast<uint32_t>(drawCount_);
    report_.marks = static_cast<uint32_t>(markCount_);
    report_.lamps = static_cast<uint32_t>(lampCount_);
    snapshot_ = nullptr;
    camera_ = nullptr;
}

bool ModernObjects::inView(const ModernCamera& camera, const Vec3& centre, float radius, float& depth) const
{
    const Vec3 c = camera.toCamera(centre);

    depth = c.z;

    if (!(c.z + radius > kNearest))
    {
        return false;
    }

    // Beyond a side x = tangent * z (or y): the centre past it by more than the radius.
    const auto outside = [&](const ViewSide& side, float distance) { return distance > radius * side.length; };

    return !(outside(sides_[0], c.x - sides_[0].tangent * c.z) || outside(sides_[1], sides_[1].tangent * c.z - c.x) ||
             outside(sides_[2], c.y - sides_[2].tangent * c.z) || outside(sides_[3], sides_[3].tangent * c.z - c.y));
}

namespace
{
// The view's half tangents across and up, each its wider side's: the original's camera space is scaled so that the
// wider of the two is 1 and the depth by the narrower (render-modern.md "The objects").
struct HalfTangents
{
    float x = 0.0f;
    float y = 0.0f;
};

HalfTangents halfTangents(const ModernCamera& camera)
{
    const auto wider = [](float a, float b)
    {
        a = a < 0.0f ? -a : a;
        b = b < 0.0f ? -b : b;

        return a > b ? a : b;
    };

    return {wider(camera.tangentX(0.0f), camera.tangentX(static_cast<float>(camera.width))),
            wider(camera.tangentY(0.0f), camera.tangentY(static_cast<float>(camera.height)))};
}
} // namespace

bool ModernObjects::inOriginalView(const ModernCamera& camera, const Vec3& centre, float radius)
{
    // The original scales its camera's space so that the wider of the view's half tangents, across and up, is 1 and
    // the narrower the depth's scale: an object is in view while its depth is above minus its radius and its scaled
    // distance across and up is below three radii past the depth (render-modern.md "The objects").
    const Vec3 c = camera.toCamera(centre);
    const auto [tx, ty] = halfTangents(camera);

    if (!(tx > 0.0f) || !(ty > 0.0f))
    {
        return false;
    }

    const float k = tx < ty ? tx : ty;
    const float z = c.z * k;

    if (!(z + radius * k > 0.0f))
    {
        return false;
    }

    const float reach = 3.0f * radius + z;
    const float x = c.x * k / tx;
    const float y = c.y * k / ty;

    return x < reach && x > -reach && y < reach && y > -reach;
}

float ModernObjects::reachOf(const data::ObjectKind& type, int32_t mesh) const
{
    // The kind's sphere or its model's, whichever is larger, widened by half (the original's tests are as wide: an
    // object at the view's edge is drawn).
    const float kind = static_cast<float>(type.radius) * 32.0f;
    const float model = mesh >= 0 ? meshes_->mesh(mesh).radius : 0.0f;

    return 1.5f * (kind > model ? kind : model);
}

void ModernObjects::mark(const Vec3& at, float pixels, const ModernCamera& camera, float share)
{
    (void)camera;

    if (markCount_ >= marks_.size())
    {
        ++report_.leftOut;
        return;
    }

    marks_[markCount_++] =
        MarkDraw{at, pixels < 1.0f ? 1.0f : pixels, static_cast<uint8_t>(kColourBase + kFarColour), partOf255(share)};
}

int32_t ModernObjects::distanceBefore(int32_t distance, const core::fixed::Vector3i& at,
                                      const core::fixed::Vector3s& velocity) const
{
    if (!fades())
    {
        return distance;
    }

    const auto across = [&](int32_t eye, int32_t place, float moved, int16_t speed)
    { return x86::sub(x86::sub(eye, place), roundedUnits(moved - static_cast<float>(speed) * fade_.steps)); };

    return x86::sar(fixed::approxLength3(across(cameraAt_.x, at.x, fade_.moved.x, velocity.x),
                                         across(cameraAt_.y, at.y, fade_.moved.y, velocity.y),
                                         across(cameraAt_.z, at.z, fade_.moved.z, velocity.z)),
                    distanceShift_);
}

void ModernObjects::cloudLayer(const scene::FrameSnapshot& snapshot, const ModernCamera& camera)
{
    // The original's nine squares hold every cloud within its kinds' draw distance; a longer reach takes more of them.
    uint32_t multiplier = settings_.distance < kMostCloudReach ? settings_.distance : kMostCloudReach;

    multiplier = multiplier == 0 ? 1 : multiplier;

    const int32_t rings = scene::kCloudRing * static_cast<int32_t>(multiplier);

    for (int32_t right = -rings; right <= rings; ++right)
    {
        for (int32_t ahead = -rings; ahead <= rings; ++ahead)
        {
            for (const scene::DrawnCloud& cloud : snapshot.clouds)
            {
                const scene::DrawnObject object = scene::cloudObject(cloud, cameraAt_, right, ahead);

                if (softens() && cloudShapes_ != nullptr)
                {
                    softCloud(object, camera, multiplier);
                    continue;
                }

                listObject(object, nullptr, camera, multiplier);
            }
        }
    }
}

size_t ModernObjects::cloudShapeOf(uint32_t kind, int32_t meshIndex)
{
    CloudShapes& all = *cloudShapes_;

    for (size_t i = 0; i < all.count; ++i)
    {
        if (all.kinds[i] == kind)
        {
            return i;
        }
    }

    if (all.count == CloudShapes::kKinds)
    {
        return CloudShapes::kKinds;
    }

    const size_t made = all.count++;

    all.kinds[made] = kind;

    CloudShape& shape = all.shapes[made];

    shape = CloudShape{};

    const ModelMesh& mesh = meshes_->mesh(meshIndex);

    // Its bulges: the parts, where they stand in its own frame, as wide as they are.
    Frame whole;

    whole.axes = {Vec3{1.0f, 0.0f, 0.0f}, Vec3{0.0f, 1.0f, 0.0f}, Vec3{0.0f, 0.0f, 1.0f}};

    scene::ColourWords colours = ownColours(mesh.shape);

    for (size_t i = 0; i < mesh.partCount && shape.count < CloudShape::kMostPieces; ++i)
    {
        const MeshPart& part = meshes_->part(mesh, i);
        Frame posed;

        if (part.nested < 0 || !posePart(mesh, part, whole, colours, posed))
        {
            continue;
        }

        const float scale = squareRoot(dot(posed.axes[0], posed.axes[0]));
        const float radius = meshes_->mesh(part.nested).radius * scale;

        shape.pieces[shape.count++] = {posed.origin.x, 0.0f, posed.origin.z, radius, radius};
    }

    // Its outline and its two shades: its own flat face, whose back is seen from above.
    std::array<Vec3, 64> outline;
    size_t corners = 0;
    const int16_t shift = mesh.shape.head().shift;
    const float size = shift > 0 && shift < 16 ? static_cast<float>(1u << shift) : 1.0f;

    for (int32_t i = 0; i < mesh.shape.faceCount() && corners == 0; ++i)
    {
        const data::ModelFace face = mesh.shape.face(i);

        if (face.kind() != data::ModelFaceKind::Polygon)
        {
            continue;
        }

        const data::ModelPolygonRecord record = face.polygon();

        all.under[made] = record.colour;
        all.top[made] = record.backColour;

        for (int32_t k = 0; k < face.cornerCount() && corners < outline.size(); ++k)
        {
            const data::ModelVertexRecord v = mesh.shape.vertex(face.corner(k));

            outline[corners++] = {v.x * size, 0.0f, v.z * size};
        }
    }

    fillCloud(shape, {outline.data(), corners});

    return made;
}

void ModernObjects::softCloud(const scene::DrawnObject& object, const ModernCamera& camera, uint32_t multiplier)
{
    const int32_t meshIndex = models_->shape(object.kind) != nullptr ? meshes_->kindMesh(object.kind) : -1;

    if (meshIndex < 0)
    {
        return;
    }

    const data::ObjectKind& type = models_->kinds[object.kind & 0x1FF];
    const Vec3 at = camera.relative(object.drawn.position);

    // Thinner over its last part, so that none comes at once.
    const float reach = static_cast<float>(type.drawDistance) * 32.0f * static_cast<float>(multiplier);
    const float share = thinning(squareRoot(dot(at, at)), reach);
    float depth = 0.0f;

    if (!(share > 0.0f) || !inView(camera, at, reachOf(type, meshIndex), depth))
    {
        return;
    }

    const size_t shape = cloudShapeOf(object.kind, meshIndex);

    if (shape == CloudShapes::kKinds)
    {
        return;
    }

    const scene::ColourWords colours = ownColours(meshes_->mesh(meshIndex).shape);
    CloudPlace place;

    place.at = at;
    place.share = share;
    place.seed = object.kind * 1031u;
    place.top = ownColour(cloudShapes_->top[shape], colours);
    place.under = ownColour(cloudShapes_->under[shape], colours);
    place.sun = sunWorld_;
    addCloud(*smoke_, camera, cloudShapes_->shapes[shape], place, smokeLook_);
}

void ModernObjects::listObject(const scene::DrawnObject& object, const scene::smooth::SmoothPose* pose,
                               const ModernCamera& camera, uint32_t multiplier)
{
    if ((object.flags & sim::kObjectOnGround) != 0)
    {
        return; // the cells hold it
    }

    const uint16_t subject = snapshot_->camera.subject.id;
    const bool hidden = hiddenSet_
                            ? hiddenId_ != 0 && object.id == hiddenId_
                            : snapshot_->view == scene::ViewKind::Cockpit && subject != 0 && object.id == subject;
    const uint32_t kind = hidden ? 0 : object.kind;

    if (models_->shape(kind) == nullptr)
    {
        return;
    }

    const int32_t meshIndex = meshes_->kindMesh(kind);

    if (meshIndex < 0)
    {
        return;
    }

    const data::ObjectKind& type = models_->kinds[kind & 0x1FF];

    // Where it is: its drawn pose, or the smooth motion's (its distances from the position rounded to the integers).
    core::fixed::Vector3i p = object.drawn.position;

    if (pose != nullptr)
    {
        p = {roundedUnits(pose->position.x), roundedUnits(pose->position.y), roundedUnits(pose->position.z)};
    }

    // The original's distance (the camera's units, metres): its approximate length.
    const int32_t distance = x86::sar(
        fixed::approxLength3(x86::sub(cameraAt_.x, p.x), x86::sub(cameraAt_.y, p.y), x86::sub(cameraAt_.z, p.z)), 5);
    const float reach = static_cast<float>(type.drawDistance) * static_cast<float>(multiplier);
    const float away = static_cast<float>(distance);
    const int32_t distanceThen = distanceBefore(distance, p, object.velocity);
    const float awayThen = static_cast<float>(distanceThen);
    const float shown = fadeShare(!(away > reach), reach - away, reach - awayThen);

    if (shown <= 0.0f)
    {
        return;
    }

    const Vec3 at = pose != nullptr ? camera.relativeSmoothed(pose->position) : camera.relative(p);
    float depth = 0.0f;

    // Its sphere in the view, or in the original's wider test (classic draws what that keeps).
    if (!inView(camera, at, reachOf(type, meshIndex), depth) &&
        !inOriginalView(camera, at, static_cast<float>(type.radius) * 32.0f))
    {
        return;
    }

    float asModel = shown;

    // An explosion or another effect: as far as the multiplier says, whatever the detail (it has no mark beyond it).
    const bool effect = object.stateCount == 2 && object.stepsLeft >= 0;

    if (type.drawDistance < kNearKinds)
    {
        const float byDistance = static_cast<float>(multiplier);
        const float factor = effect && byDistance > sizeFactor_ ? byDistance : sizeFactor_;
        const float near = static_cast<float>(type.drawDistance >> 1) * factor;
        const float within = fadeShare(!(away > near), near - away, near - awayThen);

        if (within < 1.0f && object.farMark)
        {
            const bool pixel =
                away >
                static_cast<float>(x86::mul(static_cast<int32_t>(type.drawDistance >> 2), int32_t{3})) * sizeFactor_;

            mark(at, pixel ? cameraScale_ : markSize_, camera, lesser(shown, 1.0f - within));
        }

        asModel = lesser(shown, within);
    }

    if (asModel <= 0.0f)
    {
        return;
    }

    // The level of detail's distance: the original's (16 bits) at the original's size, else over the size factor.
    const auto lodOf = [this](int32_t metres)
    {
        const int32_t held = metres > 0x7FFF ? 0x7FFF : metres;
        const int16_t nearer = x86::sub(static_cast<int16_t>(held), static_cast<int16_t>(held >> 2));

        return static_cast<int32_t>(static_cast<int16_t>(x86::shl(int32_t{nearer}, tables_->modelLodShift & 0x1F)));
    };

    const auto lodDistanceOf = [&](int32_t metres)
    {
        return sizeFactor_ == 1.0f ? static_cast<float>(static_cast<uint16_t>(lodOf(metres)))
                                   : static_cast<float>(metres - (metres >> 2)) *
                                         static_cast<float>(1u << (tables_->modelLodShift & 0x1F)) / sizeFactor_;
    };

    const int32_t lodInt = lodOf(distance);
    Item item;

    item.lodDistance = lodDistanceOf(distance);
    item.lodBefore = distanceThen == distance ? item.lodDistance : lodDistanceOf(distanceThen);
    item.lamps = asModel;
    item.to = asModel;
    item.halfSize = static_cast<float>(models_->shape(kind)->head().size >> 1);
    item.object = static_cast<uint32_t>(report_.listObjects + report_.cellObjects);
    item.shadows = day_;
    item.ground = item.shadows ? groundUnder(p.x, p.z) : 0.0f;

    Frame frame;

    for (size_t i = 0; i < 3; ++i)
    {
        if (pose != nullptr)
        {
            const scene::smooth::Vec3d& a = pose->axes[i];

            frame.axes[i] = Vec3{static_cast<float>(a.x), static_cast<float>(a.y), static_cast<float>(a.z)};
        }
        else
        {
            const core::fixed::Vector3s& a = object.drawn.axes.axis[i];

            frame.axes[i] = Vec3{a.x / kOne, a.y / kOne, a.z / kOne};
        }
    }

    if (object.modelTurned)
    {
        // An AI aircraft's model turned by its sideslip about its up axis, then by its angle of attack about its wing
        // (its drawState, as classic's after the pose is composed).
        const float sh = sine(object.turnHeading);
        const float ch = cosine(object.turnHeading);
        const Vec3 a0 = frame.axes[0];
        const Vec3 a2 = frame.axes[2];

        frame.axes[0] = Vec3{ch * a0.x - sh * a2.x, ch * a0.y - sh * a2.y, ch * a0.z - sh * a2.z};
        frame.axes[2] = Vec3{ch * a2.x + sh * a0.x, ch * a2.y + sh * a0.y, ch * a2.z + sh * a0.z};

        const float sp = sine(object.turnPitch);
        const float cp = cosine(object.turnPitch);
        const Vec3 b0 = frame.axes[0];
        const Vec3 b1 = frame.axes[1];

        frame.axes[0] = Vec3{cp * b0.x + sp * b1.x, cp * b0.y + sp * b1.y, cp * b0.z + sp * b1.z};
        frame.axes[1] = Vec3{cp * b1.x - sp * b0.x, cp * b1.y - sp * b0.y, cp * b1.z - sp * b0.z};
    }

    if (object.modelScale != 0)
    {
        // An effect made with a scale.
        const float scale = object.modelScale / kOne;

        for (Vec3& axis : frame.axes)
        {
            axis = Vec3{axis.x * scale, axis.y * scale, axis.z * scale};
        }
    }

    frame.origin = at;

    std::array<uint8_t, 2 * scene::kModelStateWords> bytes{};
    scene::ColourWords states;

    for (size_t i = 0; i < object.stateCount && i < object.states.size(); ++i)
    {
        bytes[2 * i] = static_cast<uint8_t>(object.states[i]);
        bytes[2 * i + 1] = static_cast<uint8_t>(static_cast<uint16_t>(object.states[i]) >> 8);
    }

    states.bytes = std::span<const uint8_t>(bytes.data(), 2 * size_t{object.stateCount});
    ++report_.listObjects;

    const size_t before = drawCount_;

    rootKind_ = kind;
    rootCell_ = false;
    rootLod_ = lodInt;

    if (softens() && effect)
    {
        uint8_t& soft = softKinds_[kind & 0x1FF];

        if (soft == 0)
        {
            soft = softMesh(meshIndex, 0) ? 2 : 1;
        }

        if (soft == 2)
        {
            effect_.ground = groundUnder(p.x, p.z);
            softEffect(object, meshIndex, frame, item);

            return;
        }
    }

    model(meshIndex, frame, object.stateCount == 0 ? nullptr : &states, false, item, 0);
    (void)before;
}

ModernObjects::TrailStart ModernObjects::trailStart(const scene::DrawnTrail& t, const scene::DrawnObject& object,
                                                    const scene::smooth::SmoothPose* pose, const ModernCamera& camera)
{
    TrailStart start{pose != nullptr ? camera.relativeSmoothed(pose->position) : camera.relative(object.drawn.position),
                     Vec3{static_cast<float>(object.velocity.x), static_cast<float>(object.velocity.y),
                          static_cast<float>(object.velocity.z)}};
    const std::array<float, 3> offset{8.0f * t.offset.x, 8.0f * t.offset.y, 8.0f * t.offset.z};

    for (size_t k = 0; k < offset.size(); ++k)
    {
        const core::fixed::Vector3s& whole = object.drawn.axes.axis[k];
        const Vec3 axis = pose != nullptr
                              ? Vec3{static_cast<float>(pose->axes[k].x), static_cast<float>(pose->axes[k].y),
                                     static_cast<float>(pose->axes[k].z)}
                              : Vec3{whole.x / kOne, whole.y / kOne, whole.z / kOne};

        start.at.x += offset[k] * axis.x;
        start.at.y += offset[k] * axis.y;
        start.at.z += offset[k] * axis.z;
    }

    return start;
}

// A trail in this renderer's own way (render-modern.md "The trails"): the original's ribbon along the ring from its
// newest place to where it faded (classic's end, the same widths along it), turned across the line of sight at every
// place (not once for the whole trail), its colour the original's flat shade; in the smooth look translucent by its
// pattern's share, continuous along it, in the flat look the original's pattern by the target's pixels per piece.
// While it follows its object it begins at `start`: the original's newest place is a step ahead of the object (above
// FM12, at an offset), so the ring's places not yet behind the start are left out.
void ModernObjects::trail(const scene::DrawnTrail& t, const TrailStart* start, const ModernCamera& camera)
{
    constexpr int16_t kLast = static_cast<int16_t>(scene::DrawnTrail::kPoints - 1);

    if (t.steps == 0 || t.tail == t.head || t.head < 0 || t.head > kLast || t.tail < 0 || t.tail > kLast)
    {
        return;
    }

    // Drawn within the original's reach (its transform's unit below 5: about 16 km) times the objects' multiplier.
    const Vec3 origin = camera.relative(t.position);
    const float reach = kTrailReach * static_cast<float>(settings_.distance == 0 ? 1u : settings_.distance);

    if (dot(origin, origin) > reach * reach)
    {
        return;
    }

    const float thins = softens() ? thinning(squareRoot(dot(origin, origin)), reach) : 1.0f;

    // The places from the newest to the end, each its width's and its pattern's measures (classic's arithmetic).
    struct Place
    {
        Vec3 at;
        float half = 0.0f; // world units
        float share = 1.0f;
        float pattern = 0.0f;
        bool ends = false; // a short trail's pattern ran out before it
        int32_t laid = 0;  // the trail's step it was laid at
    };

    std::array<Place, scene::DrawnTrail::kPoints + 1> places{}; // the start and the ring's
    size_t count = 0;

    // A place is a sum of parts each rounded down to 8 units (the position; at an offset the velocity and the offset
    // turned too): put back by their mean, or the ribbon would step down from the start to its first place.
    const float rounded = (t.kind & sim::kTrailOffset) != 0 ? 12.0f : 4.0f;
    const float speed = start != nullptr ? squareRoot(dot(start->velocity, start->velocity)) : 0.0f;
    bool leading = start != nullptr;
    const int16_t first = static_cast<int16_t>((t.steps & 3) + 1);
    int16_t width = static_cast<int16_t>(static_cast<int16_t>(t.width) + static_cast<int16_t>(t.age));
    int16_t measure = static_cast<int16_t>(t.age);
    int16_t tail = t.tail;
    const bool shortTrail = (t.kind & sim::kTrailShort) != 0;
    const float widthScale = 8.0f / static_cast<float>(1u << (t.widthShift & 0x1F));

    const auto addPlace = [&](const Vec3& at)
    {
        Place& place = places[count++];

        place.at = at;
        place.half = widthScale * static_cast<float>(width);
        place.laid = static_cast<int32_t>(t.steps & 0xFFFFF) - (measure - static_cast<int16_t>(t.age));

        int32_t pattern = shortTrail ? 0xC - (measure >> 3) : 0xE - (measure >> 4);

        if (pattern < 1)
        {
            place.ends = shortTrail;
            pattern = 1;
        }

        place.pattern = static_cast<float>(pattern < static_cast<int32_t>(data::kFillPatterns)
                                               ? pattern
                                               : static_cast<int32_t>(data::kFillPatterns) - 1);
        place.share = patternShare(static_cast<size_t>(place.pattern));
    };

    if (start != nullptr)
    {
        addPlace(start->at);
    }

    for (int16_t i = t.head;;)
    {
        const core::fixed::Vector3s& p = t.points[static_cast<size_t>(i)];
        const Vec3 at{origin.x + 8.0f * p.x + rounded, origin.y + 8.0f * p.y + rounded,
                      origin.z + 8.0f * p.z + rounded};

        if (leading)
        {
            // Left out while not behind the start by a part of a step's way (nearer, the places' rounding would bend
            // the ribbon).
            const Vec3 way{at.x - start->at.x, at.y - start->at.y, at.z - start->at.z};

            leading = dot(way, start->velocity) > -kTrailJoin * speed * speed;
        }

        if (!leading)
        {
            addPlace(at);
        }

        const int16_t step = i == t.head ? first : int16_t{4};

        width = static_cast<int16_t>(width + step);
        measure = static_cast<int16_t>(measure + step);

        if (width >= 0xF0)
        {
            tail = i;
        }

        if (tail == i || count == places.size())
        {
            break;
        }

        i = static_cast<int16_t>(i == kLast ? 0 : i + 1);
    }

    if (count < 2)
    {
        return;
    }

    // At least a pixel wide at its distance (a thinner ribbon falls between the pixels' centres and breaks into
    // dashes), the smooth look's share thinned by as much as it was widened (the start, a
    // point, by its first place's width: the ribbon is seen from its beginning).
    const float startHalf = places[1].half;

    for (size_t k = 0; k < count; ++k)
    {
        Place& place = places[k];
        const float depth = dot(camera.axes[2], place.at);
        const float least = camera.pixelsY > 0.0f && depth > 0.0f ? 0.5f * depth / camera.pixelsY : 0.0f;

        if (place.half < least)
        {
            const float half = k == 0 && start != nullptr && startHalf > place.half ? startHalf : place.half;

            place.share *= half < least ? half / least : 1.0f;
            place.half = least;
        }
    }

    // The original's flat shade (classic's frame index).
    const ShadeEntry shade = shadeEntry(*tables_, scene::trailShade(t.colour), false, static_cast<int16_t>(ambient_));
    const float colour = entryShade(shade, ambient_, sunLight_, 0.0f, false);

    // Across the line of sight at each place: the ribbon's direction there crossed with the way from the eye.
    std::array<Vec3, scene::DrawnTrail::kPoints + 1> across{};

    for (size_t k = 0; k < count; ++k)
    {
        const Vec3& before = places[k == 0 ? 0 : k - 1].at;
        const Vec3& after = places[k + 1 < count ? k + 1 : k].at;
        const Vec3 along{after.x - before.x, after.y - before.y, after.z - before.z};
        const Vec3& eye = places[k].at;
        Vec3 side{along.y * eye.z - along.z * eye.y, along.z * eye.x - along.x * eye.z,
                  along.x * eye.y - along.y * eye.x};
        const float length = squareRoot(dot(side, side));

        across[k] = length > 0.0f ? Vec3{side.x / length, side.y / length, side.z / length} : Vec3{};
    }

    if (softens())
    {
        // Its billows stay where they were laid: how far along they are goes by the step each place was laid at.
        constexpr float kTilesAStep = 0.06f;
        const SmokeColour smoke = colourOf(colour);
        const uint32_t seed = 0x5A17u + static_cast<uint32_t>(t.colour);
        std::array<SmokeRibbonPlace, scene::DrawnTrail::kPoints + 1> soft;

        for (size_t k = 0; k < count; ++k)
        {
            const Place& place = places[k];

            soft[k].at = place.at;
            soft[k].across = across[k];
            soft[k].half = place.half;
            soft[k].share = thins * place.share;
            soft[k].along = kTilesAStep * static_cast<float>(place.laid);
        }

        if (start != nullptr && speed > 0.0f)
        {
            const Vec3 way = add(places[0].at, negated(places[1].at));

            soft[0].along = soft[1].along + kTilesAStep * squareRoot(dot(way, way)) / speed;
        }

        for (size_t k = 0; k + 1 < count && !places[k].ends; ++k)
        {
            smoke_->ribbon(soft[k], soft[k + 1], smoke, seed);
        }

        ++report_.trails;

        return;
    }

    for (size_t k = 0; k + 1 < count; ++k)
    {
        if (places[k].ends)
        {
            break;
        }

        if (trailVertexCount_ + 6 > trailVertices_.size())
        {
            ++report_.leftOut;
            return;
        }

        const auto corner = [&](size_t at, float sign, float pattern) -> TrailVertex
        {
            const Place& place = places[at];
            const Vec3& a = across[at];

            return TrailVertex{Vec3{place.at.x + sign * place.half * a.x, place.at.y + sign * place.half * a.y,
                                    place.at.z + sign * place.half * a.z},
                               colour, place.share, pattern};
        };

        // The piece's pattern (the flat look) its first place's, as classic's.
        const float pattern = places[k].pattern;
        const TrailVertex a = corner(k, 1.0f, pattern);
        const TrailVertex b = corner(k, -1.0f, pattern);
        const TrailVertex c = corner(k + 1, -1.0f, pattern);
        const TrailVertex d = corner(k + 1, 1.0f, pattern);
        TrailVertex* v = &trailVertices_[trailVertexCount_];

        v[0] = a;
        v[1] = b;
        v[2] = c;
        v[3] = a;
        v[4] = c;
        v[5] = d;
        trailVertexCount_ += 6;
    }

    ++report_.trails;
}

// A smoke plume in this renderer's own way (render-modern.md "The smoke plumes"): the original's column of puffs (its
// places, sizes, colours and patterns; classic's WorldSmoke.cpp) in floats, the age going on between the steps, so it
// rises evenly instead of by an eighth of a puff a step; a puff's opacity follows, and the last one comes gradually.
void ModernObjects::plume(const scene::DrawnPlume& p, float steps, const Vec3* source, const ModernCamera& camera)
{
    constexpr float kDenseFirst = 14.0f;
    constexpr float kThinFirst = 12.0f;
    constexpr uint8_t kDarkColour = 0xE;
    constexpr uint8_t kDarkUnder = 0xC;
    constexpr uint8_t kThinColour = 0x8;
    constexpr float kFullPattern = static_cast<float>(data::kFillPatterns - 1);
    float age = static_cast<float>(p.age) + steps;

    if (p.age < 0 || p.age > 0x7FFF)
    {
        return; // (the original's: an older one draws nothing)
    }

    age = age < 0.0f ? 0.0f : age;

    float size = static_cast<float>(p.size);
    Vec3 at = source != nullptr ? *source : camera.relative(p.position);

    // The original's reach: 256 times the size by the depth in its scaled camera space, not by the straight way (its
    // depth's scale below 1, so a plume farther than 256 sizes is still drawn), here times the plumes' factor.
    const HalfTangents half = halfTangents(camera);
    const float depthScale = half.x < half.y ? half.x : half.y;
    const float reach = (size + 1.0f) * 256.0f * plumeFactor_;
    const float deep = dot(camera.axes[2], at) * depthScale;

    if (!(deep < reach))
    {
        return;
    }

    const float thins = softens() ? thinning(deep, reach) : 1.0f;

    // From a puff to the next, what that grows by, and the two ways the thin smoke sways.
    const auto times = [](const Vec3& v, float by) { return Vec3{v.x * by, v.y * by, v.z * by}; };
    const auto sum = [](const Vec3& a, const Vec3& b) { return Vec3{a.x + b.x, a.y + b.y, a.z + b.z}; };
    Vec3 along{0.0f, size, 0.0f};
    Vec3 growth{0.0f, size * 0.25f, size * 0.25f};
    Vec3 sway{size * 0.25f, 0.0f, 0.0f};
    Vec3 swayAcross{0.0f, 0.0f, size * 0.25f};
    float grow = 1.0f / 8.0f;
    float darkStep = 10.0f;
    float darkLast = kDenseFirst;

    if (p.rising)
    {
        const Vec3 way{-static_cast<float>(p.velocity.x), -static_cast<float>(p.velocity.y),
                       -static_cast<float>(p.velocity.z)};

        along = dot(way, way) > 0.0f ? times(unit(way), size) : Vec3{};
        growth = times(along, 0.25f);

        const auto axis = [&](size_t k)
        {
            const core::fixed::Vector3s& a = p.axes.axis[k];

            return times(Vec3{a.x / kOne, a.y / kOne, a.z / kOne}, size * 0.5f);
        };

        sway = axis(1);
        swayAcross = axis(2);
        grow = 1.0f / 16.0f;
        darkStep = 4.0f;
        darkLast = 6.0f;
    }

    const int32_t whole = static_cast<int32_t>(age);
    const float part = (static_cast<float>(whole & 7) + (age - static_cast<float>(whole))) / 8.0f;

    struct Puff
    {
        Vec3 at;
        float size = 0.0f;
        float dense = 0.0f;
        float share = 1.0f;
        bool thin = false;
        uint32_t born = 0; // which one of the plume's it is, the same all its life (0: the one at the source)
    };

    std::array<Puff, 24> puffs{};
    size_t count = 0;

    puffs[count++] = Puff{at, size, kDenseFirst, 1.0f, false};
    at = sum(at, times(along, part));
    size *= 1.0f + grow * part;

    float dense = kDenseFirst;
    bool thin = false;

    for (int32_t left = (whole >> 3) - 1; left > 0 && dense > 0.0f && count < puffs.size(); --left)
    {
        const float step = thin ? 1.0f : darkStep;
        Puff& puff = puffs[count++];

        puff.at = at;

        if (thin)
        {
            const int32_t turn = left & 3;

            puff.at = sum(at, times(turn == 0 || turn == 3 ? sway : swayAcross, turn < 2 ? 1.0f : -1.0f));
        }

        puff.size = size;
        puff.dense = dense - step * part;
        puff.dense = puff.dense < 0.0f ? 0.0f : puff.dense;
        puff.share = left == 1 ? part : 1.0f;
        puff.thin = thin;
        puff.born = static_cast<uint32_t>(left);

        if (!thin && dense < darkLast)
        {
            thin = true;
            dense = kThinFirst;
        }
        else
        {
            dense -= step;
        }

        at = sum(at, along);
        along = sum(along, growth);
        size *= 1.0f + grow;
    }

    const auto densityOf = [&](float dense)
    {
        const float place = dense + 1.0f > kFullPattern ? kFullPattern : dense + 1.0f;
        const size_t lower = static_cast<size_t>(place);
        const size_t upper = lower + 1 < data::kFillPatterns ? lower + 1 : lower;

        return patternShare(lower) + (place - static_cast<float>(lower)) * (patternShare(upper) - patternShare(lower));
    };

    if (softens())
    {
        // The same puffs as billows: the dark ones fire that turns to smoke as it thins, the smoke's own drawn less
        // near than the fire, which stands before what burns.
        constexpr float kFireNearer = 4.0f;
        constexpr float kSmokeNearer = 1.5f;
        constexpr float kFireDrift = 0.02f; // tiles a step
        constexpr float kSmokeDrift = 0.003f;
        const uint32_t own = static_cast<uint32_t>(p.position.x >> 5) * 31u + static_cast<uint32_t>(p.position.z >> 5);
        const uint32_t seed = p.followed >= 0 ? 977u : own;
        SmokeColour red = colourOf(static_cast<float>(kEngineColourBase + kDarkUnder));
        SmokeColour yellow = colourOf(static_cast<float>(kEngineColourBase + kDarkColour));

        red.glow = yellow.glow = 1.0f;

        const SmokeColour grey = colourOf(static_cast<float>(kEngineColourBase + kThinColour));
        const SmokeColour black{0.35f * grey.r, 0.35f * grey.g, 0.35f * grey.b, 0.0f};
        const float ground = p.rising ? kNoSmokeGround : puffs[0].at.y;

        const auto softOf = [&](const Puff& s)
        {
            SmokePuff made;

            made.at = s.at;
            made.radius = s.size;
            made.ground = ground;
            made.seed = seed + 0x9E37u * s.born;

            const float share = thins * s.share;

            if (s.thin)
            {
                // Darker near the fire.
                made.colour = mixed(grey, black, s.dense / kDenseFirst * 0.7f);
                made.share = share * densityOf(s.dense);
                made.nearer = kSmokeNearer;
                made.drift = kSmokeDrift * age;
            }
            else
            {
                // It burns on above its source, redder, and turns to smoke only at its end.
                constexpr float kBurns = 0.3f;
                const float left = s.dense / kDenseFirst;

                made.colour =
                    mixed(black, mixed(red, yellow, densityOf(s.dense)), left < kBurns ? left / kBurns : 1.0f);
                made.share = share * (0.6f + 0.4f * left);
                made.ground = kNoSmokeGround;
                made.nearer = kFireNearer;
                made.drift = kFireDrift * age;
            }

            return made;
        };

        const bool strong = smokeLook_ == Smoke::Strong;

        for (size_t i = 0; i < count; ++i)
        {
            SmokePuff made = softOf(puffs[i]);

            // Strong: one more between it and the next, so the column has no gaps; both together as dense as one.
            if (strong && i > 0 && i + 1 < count && puffs[i].thin && puffs[i + 1].thin)
            {
                const SmokePuff next = softOf(puffs[i + 1]);
                SmokePuff middle = made;

                middle.at = scaled(add(made.at, next.at), 0.5f);
                middle.radius = 0.5f * (made.radius + next.radius);
                middle.share = 0.6f * 0.5f * (made.share + next.share);
                middle.colour = mixed(made.colour, next.colour, 0.5f);
                middle.seed = made.seed + 0x51EDu;
                smoke_->puff(middle);
                made.share *= 0.8f;
            }

            smoke_->puff(made);
        }

        if (strong)
        {
            // The fire's light in the air around it.
            SmokePuff halo = softOf(puffs[0]);

            halo.radius *= 3.5f;
            halo.share *= 0.22f;
            halo.colour = kFireLight;
            halo.halo = true;
            smoke_->puff(halo);
        }

        return;
    }

    // The original draws a puff at the eye only while the plume's sphere (32 sizes) is not wholly before it.
    const bool anyAtEye = originalSphereSeen(camera, puffs[0].at, static_cast<float>(p.size) * 32.0f) != 0;

    // The farthest first (translucent, over each other).
    std::array<uint8_t, 24> order{};

    for (size_t i = 0; i < count; ++i)
    {
        size_t k = i;
        const float depth = dot(camera.axes[2], puffs[i].at);

        for (; k > 0 && dot(camera.axes[2], puffs[order[k - 1]].at) < depth; --k)
        {
            order[k] = order[k - 1];
        }

        order[k] = static_cast<uint8_t>(i);
    }

    for (size_t i = 0; i < count; ++i)
    {
        const Puff& s = puffs[order[i]];
        const float share = densityOf(s.dense);
        const float pattern = static_cast<float>((static_cast<int32_t>(s.dense) & 0xC) + 2); // the original's

        if (s.thin)
        {
            puff(s.at, s.size, kThinColour, s.share * share, pattern, anyAtEye, camera);
        }
        else
        {
            puff(s.at, s.size, kDarkUnder, s.share, kFullPattern, anyAtEye, camera);
            puff(s.at, s.size, kDarkColour, s.share * share, pattern, anyAtEye, camera);
        }
    }
}

int32_t ModernObjects::originalSphereSeen(const ModernCamera& camera, const Vec3& centre, float radius)
{
    // The original's camera space scaled so that the wider of the view's half tangents is 1 and the depth by the
    // narrower (inOriginalView); the sphere's radius not scaled.
    const Vec3 c = camera.toCamera(centre);
    const auto [tx, ty] = halfTangents(camera);

    if (!(tx > 0.0f) || !(ty > 0.0f))
    {
        return -1;
    }

    const float k = tx < ty ? tx : ty;
    const float reach = c.z * k + radius;
    const float x = c.x * k / tx;
    const float y = c.y * k / ty;

    if (reach < 1.0f || reach < (x < 0.0f ? -x : x) || reach < (y < 0.0f ? -y : y))
    {
        return -1;
    }

    return 2.0f * radius < reach ? 0 : 1;
}

// One puff facing the eye: in the smooth look a soft disc, in the flat one the original's eight-cornered polygon in its
// pattern. The original draws it as if it stood four of its sizes nearer, so the ground does not cut it: moved so far
// along the line of sight, as large on the target as before. A puff whose sphere reaches the eye (the eye in the
// smoke) the original draws at the eye, its largest, over the whole view: here a quad over the view just past the
// nearest depth, the puff's colour and pattern whole (the smooth look's disc at its middle).
void ModernObjects::puff(const Vec3& at, float radius, uint8_t colour, float share, float pattern, bool anyAtEye,
                         const ModernCamera& camera)
{
    if (share > 0.0f && anyAtEye && originalSphereSeen(camera, at, radius) > 0)
    {
        if (trailVertexCount_ + 6 > trailVertices_.size())
        {
            ++report_.leftOut;
            return;
        }

        constexpr float kAtEye = 2.0f * kNearest; // the eye's quad's depth
        constexpr float kOver = 1.25f;            // past the view's edges
        const float left = camera.tangentX(0.0f) * kAtEye * kOver;
        const float right = camera.tangentX(static_cast<float>(camera.width)) * kAtEye * kOver;
        const float top = camera.tangentY(0.0f) * kAtEye * kOver;
        const float bottom = camera.tangentY(static_cast<float>(camera.height)) * kAtEye * kOver;

        const auto corner = [&](float x, float y)
        {
            const Vec3& r = camera.axes[0];
            const Vec3& d = camera.axes[1];
            const Vec3& a = camera.axes[2];

            return TrailVertex{Vec3{x * r.x + y * d.x + kAtEye * a.x, x * r.y + y * d.y + kAtEye * a.y,
                                    x * r.z + y * d.z + kAtEye * a.z},
                               static_cast<float>(kEngineColourBase + colour),
                               share,
                               pattern,
                               0.0f,
                               0.0f};
        };

        const TrailVertex a = corner(left, top);
        const TrailVertex b = corner(right, top);
        const TrailVertex c = corner(right, bottom);
        const TrailVertex d = corner(left, bottom);

        for (const TrailVertex& v : {a, b, c, a, c, d})
        {
            trailVertices_[trailVertexCount_++] = v;
        }

        ++report_.puffs;

        return;
    }

    constexpr float kSoftEdge = 1.15f; // the soft disc's edge over the original's, whose fall-off begins inside it
    constexpr float kFar = 59.0f / 64.0f;
    constexpr float kNear = 17.0f / 64.0f;
    constexpr float kBevelAcross = 24.0f / 64.0f;
    constexpr float kBevelDown = 42.0f / 64.0f;
    constexpr float kNearer = 4.0f;
    constexpr float kLeastShare = 0.25f; // of its distance, at the nearest
    float depth = 0.0f;

    if (share <= 0.0f || !inView(camera, at, radius * kSoftEdge, depth) || depth <= kNearest)
    {
        return;
    }

    float nearer = 1.0f - kNearer * radius / depth;

    nearer = nearer < kLeastShare ? kLeastShare : nearer;

    const bool soft = look_ == Look::Smooth;
    constexpr size_t kCorners = 8;
    const std::array<std::array<float, 2>, kCorners> octagon = {{{kFar, kNear},
                                                                 {kBevelAcross, kBevelDown},
                                                                 {-kBevelAcross, kBevelDown},
                                                                 {-kFar, kNear},
                                                                 {-kFar, -kNear},
                                                                 {-kBevelAcross, -kBevelDown},
                                                                 {kBevelAcross, -kBevelDown},
                                                                 {kFar, -kNear}}};
    const std::array<std::array<float, 2>, 4> square = {{{1.0f, 1.0f}, {-1.0f, 1.0f}, {-1.0f, -1.0f}, {1.0f, -1.0f}}};
    const size_t corners = soft ? square.size() : octagon.size();

    if (trailVertexCount_ + 3 * (corners - 2) > trailVertices_.size())
    {
        ++report_.leftOut;
        return;
    }

    const auto corner = [&](size_t i) -> TrailVertex
    {
        const std::array<float, 2>& c = soft ? square[i] : octagon[i];
        const float across = radius * (soft ? kSoftEdge : 1.0f) * nearer;
        const Vec3& right = camera.axes[0];
        const Vec3& down = camera.axes[1];
        const float x = c[0] * across;
        const float y = c[1] * across;

        return TrailVertex{Vec3{at.x * nearer + x * right.x + y * down.x, at.y * nearer + x * right.y + y * down.y,
                                at.z * nearer + x * right.z + y * down.z},
                           static_cast<float>(kEngineColourBase + colour),
                           share,
                           pattern,
                           soft ? c[0] : 0.0f,
                           soft ? c[1] : 0.0f};
    };

    for (size_t i = 1; i + 1 < corners; ++i)
    {
        trailVertices_[trailVertexCount_++] = corner(0);
        trailVertices_[trailVertexCount_++] = corner(i);
        trailVertices_[trailVertexCount_++] = corner(i + 1);
    }

    ++report_.puffs;
}

float ModernObjects::patternShare(size_t pattern) const
{
    if (tables_ == nullptr || pattern >= tables_->fillPatterns.size())
    {
        return 1.0f;
    }

    uint32_t bits = 0;

    for (size_t r = 0; r < 4; ++r)
    {
        for (uint32_t b = tables_->fillPatterns[pattern][r] & 0xFu; b != 0; b >>= 1)
        {
            bits += b & 1u;
        }
    }

    return static_cast<float>(bits) / 16.0f;
}

SmokeColour ModernObjects::colourOf(float index) const
{
    const int32_t whole = static_cast<int32_t>(index + 0.5f);
    const data::Rgb c = snapshot_->palette[static_cast<size_t>(whole < 0 ? 0 : (whole > 255 ? 255 : whole))];

    return {static_cast<float>(c.r) / 255.0f, static_cast<float>(c.g) / 255.0f, static_cast<float>(c.b) / 255.0f, 0.0f};
}

namespace
{
// A see-through face of an effect's model as a puff: round about the model's origin (its corners' mean distance), or
// lying flat (its middle and half sides along the model's axes 0 and 2).
struct SoftFace
{
    bool round = false;
    bool flat = false;
    float radius = 0.0f;
    Vec3 middle{};
    float sideX = 0.0f;
    float sideZ = 0.0f;
};

SoftFace softFace(const data::ModelShape& shape, const data::ModelFace& face)
{
    SoftFace out;
    const int32_t count = face.cornerCount();

    if (face.kind() != data::ModelFaceKind::Patterned || count < 8)
    {
        return out;
    }

    const int16_t shift = shape.head().shift;
    const float unitSize = shift > 0 && shift < 16 ? static_cast<float>(1u << shift) : 1.0f;
    Vec3 sum{};
    Vec3 least{1.0e9f, 1.0e9f, 1.0e9f};
    Vec3 most{-1.0e9f, -1.0e9f, -1.0e9f};
    float reach = 0.0f;

    for (int32_t i = 0; i < count; ++i)
    {
        const data::ModelVertexRecord v = shape.vertex(face.corner(i));
        const Vec3 p{v.x * unitSize, v.y * unitSize, v.z * unitSize};

        sum = add(sum, p);
        least = {lesser(least.x, p.x), lesser(least.y, p.y), lesser(least.z, p.z)};
        most = {p.x > most.x ? p.x : most.x, p.y > most.y ? p.y : most.y, p.z > most.z ? p.z : most.z};
        reach += squareRoot(dot(p, p));
    }

    out.radius = reach / static_cast<float>(count);

    const Vec3 centre = scaled(sum, 1.0f / static_cast<float>(count));

    // The puffs' faces have 8 to 12 corners about the origin; the larger ones lie on the ground.
    constexpr int32_t kMostRound = 12;
    constexpr float kOffMiddle = 0.4f;

    if (count <= kMostRound && dot(centre, centre) < kOffMiddle * kOffMiddle * out.radius * out.radius)
    {
        out.round = true;
    }
    else if (most.y - least.y < 1.0f)
    {
        out.flat = true;
        out.middle = scaled(add(least, most), 0.5f);
        out.sideX = 0.5f * (most.x - least.x);
        out.sideZ = 0.5f * (most.z - least.z);
    }

    return out;
}

// A number for a puff or a part's draws of an effect: the same whatever else of the effect is drawn.
uint32_t mixedSeed(uint32_t own, uint64_t path)
{
    uint64_t h = (path ^ (uint64_t{own} << 32) ^ own) * 0x9E3779B97F4A7C15u;

    h ^= h >> 29;
    h *= 0xBF58476D1CE4E5B9u;

    return static_cast<uint32_t>(h >> 32);
}
} // namespace

bool ModernObjects::softMesh(int32_t index, int depth) const
{
    if (index < 0 || depth > kMaxDepth)
    {
        return false;
    }

    const ModelMesh& mesh = meshes_->mesh(index);

    for (int32_t i = 0; i < mesh.shape.faceCount(); ++i)
    {
        if (softFace(mesh.shape, mesh.shape.face(i)).round)
        {
            return true;
        }
    }

    for (size_t i = 0; i < mesh.partCount; ++i)
    {
        const MeshPart& part = meshes_->part(mesh, i);

        if (part.inModel && part.face.kind() == data::ModelFaceKind::PartModel && softMesh(part.nested, depth + 1))
        {
            return true;
        }
    }

    return false;
}

void ModernObjects::softEffect(const scene::DrawnObject& object, int32_t mesh, const Frame& frame, const Item& given)
{
    const uint32_t seedBefore = seed_;
    const float moment = static_cast<float>(object.states[1]) + steps_;
    const float age = moment > 0.0f ? moment : 0.0f;
    const int32_t whole = static_cast<int32_t>(age);

    // It thins out before it is gone (the original's is there until then): over half a second, a short one's last
    // third.
    constexpr float kThins = 8.0f;
    const float left = static_cast<float>(object.stepsLeft) + static_cast<float>(object.states[1]) - moment;
    const float third = (moment + left) / 3.0f;
    const float thins = lesser(kThins, third > 1.0f ? third : 1.0f);

    effect_.on = true;
    effect_.own = object.id;
    effect_.share = left < thins ? (left > 0.0f ? left / thins : 0.0f) : 1.0f;

    Item item = given;

    item.shadows = false;
    item.lodBefore = item.lodDistance;

    SoftSmoke::Ages& ages = smoke_->ages;

    ages.nowCount = ages.nextCount = 0;

    const bool recorded = recordLevels_;

    for (const bool next : {false, true})
    {
        std::array<uint8_t, 4> bytes{};
        const uint16_t at = static_cast<uint16_t>(whole + (next ? 1 : 0));

        bytes[0] = static_cast<uint8_t>(object.states[0]);
        bytes[1] = static_cast<uint8_t>(static_cast<uint16_t>(object.states[0]) >> 8);
        bytes[2] = static_cast<uint8_t>(at);
        bytes[3] = static_cast<uint8_t>(at >> 8);

        scene::ColourWords states;

        states.bytes = bytes;
        effect_.next = next;
        effect_.path = 0;
        effect_.age = static_cast<float>(at);
        seed_ = mixedSeed(effect_.own, 0);
        recordLevels_ = recorded && !next;
        model(mesh, frame, &states, false, item, 0);
    }

    recordLevels_ = recorded;
    effect_.on = false;
    seed_ = seedBefore;

    const float part = age - static_cast<float>(whole);

    if (smokeLook_ == Smoke::Strong)
    {
        // The fire's light in the air around it: from its puffs' middle, as strong as the share of them that burns.
        SmokePuff halo;
        float burning = 0.0f;
        float all = 0.0f;
        float farthest = 0.0f;

        for (size_t i = 0; i < ages.nowCount; ++i)
        {
            const SmokePuff& p = ages.now[i];
            const float much = p.share * p.colour.glow;

            all += p.share;
            burning += much;
            halo.at = add(halo.at, scaled(p.at, much));

            if (much > 0.0f)
            {
                const Vec3 off = add(p.at, negated(frame.origin));
                const float reach = squareRoot(dot(off, off)) + p.radius;

                farthest = reach > farthest ? reach : farthest;
            }
        }

        if (burning > 0.0f)
        {
            const float per = 1.0f / burning;

            halo.at = scaled(halo.at, per);
            halo.colour = kFireLight;
            halo.halo = true;
            halo.radius = 1.9f * farthest;
            halo.share = 0.32f * burning / all;
            halo.nearer = 0.5f;
            halo.ground = effect_.ground;
            halo.seed = effect_.own;
            smoke_->puff(halo);
        }
    }

    smoke_->addBetween(part);
}

void ModernObjects::addPuffs(const ModelMesh& mesh, const MeshLevel& level, const Frame& frame,
                             const scene::ColourWords& colours, const Item& item, bool& others, bool& kept)
{
    others = false;
    kept = false;

    SoftSmoke::Ages& ages = smoke_->ages;
    std::array<SmokePuff, SoftSmoke::kMaxPuffs>& list = effect_.next ? ages.next : ages.now;
    size_t& count = effect_.next ? ages.nextCount : ages.nowCount;
    SmokePuff made; // the round faces of one model stand in one place: one puff

    // How much the model is flattened (an explosion's smoke sinks at its end): a puff stays round and thins instead.
    const std::array<float, 3> lengths{squareRoot(dot(frame.axes[0], frame.axes[0])),
                                       squareRoot(dot(frame.axes[1], frame.axes[1])),
                                       squareRoot(dot(frame.axes[2], frame.axes[2]))};
    float longest = lengths[0] > lengths[1] ? lengths[0] : lengths[1];

    longest = lengths[2] > longest ? lengths[2] : longest;

    const float volume = dot(cross(frame.axes[0], frame.axes[1]), frame.axes[2]);
    const float squashed = longest > 0.0f ? (volume < 0.0f ? -volume : volume) / (longest * longest * longest) : 0.0f;
    constexpr float kThinFrom = 0.45f;
    const float thinned = squashed < kThinFrom ? squashed / kThinFrom : 1.0f;
    const float share = effect_.share * thinned * (item.to - item.from);

    for (int32_t i = 0; i < level.faceCount && i < mesh.shape.faceCount(); ++i)
    {
        const data::ModelFace face = mesh.shape.face(i);

        if (face.kind() >= data::ModelFaceKind::PartModel)
        {
            continue;
        }

        const SoftFace soft = softFace(mesh.shape, face);

        if (!soft.round && !soft.flat)
        {
            others = true;
            kept = kept || face.kind() == data::ModelFaceKind::Patterned;

            continue;
        }

        const data::ModelPatternedRecord record = face.patterned();

        if (record.colour == data::kModelColourNone)
        {
            continue;
        }

        SmokeColour colour = ownColour(record.colour, colours);
        float dense = patternShare(static_cast<size_t>(record.pattern));

        if (record.secondColour != data::kModelColourNone)
        {
            colour = mixed(ownColour(record.secondColour, colours), colour, dense);
            dense = 1.0f;
        }

        if (soft.flat)
        {
            SmokePuff patch;

            patch.at = add(frame.origin, along(frame.axes, soft.middle));
            patch.radius = 1.0f;
            patch.colour = colour;
            patch.share = dense * effect_.share * (item.to - item.from);
            patch.seed = mixedSeed(effect_.own, effect_.path + static_cast<uint64_t>(i) + 1);
            patch.drift = 0.004f * effect_.age;

            if (!effect_.next)
            {
                smoke_->patch(patch, scaled(frame.axes[0], soft.sideX), scaled(frame.axes[2], soft.sideZ));
            }

            continue;
        }

        const float both = 1.0f - (1.0f - made.share) * (1.0f - dense);

        made.colour = made.share > 0.0f ? mixed(made.colour, colour, dense / (made.share + dense)) : colour;
        made.share = both;
        made.radius = soft.radius > made.radius ? soft.radius : made.radius;
    }

    if (made.share <= 0.0f || !(share > 0.0f) || count == list.size())
    {
        return;
    }

    made.at = frame.origin;
    made.radius *= longest;
    made.share *= share;
    made.nearer = 1.5f + made.colour.glow;
    made.ground = effect_.ground;
    made.seed = mixedSeed(effect_.own, effect_.path);
    made.drift = (made.colour.glow > 0.5f ? 0.012f : 0.004f) * effect_.age;
    made.path = effect_.path;
    list[count++] = made;
}

SmokeColour ModernObjects::ownColour(uint16_t word, const scene::ColourWords& colours)
{
    scene::SlotReads reads;
    const uint16_t resolved = scene::resolveColour(word, colours, slots_, seed_, reads);
    const ShadeEntry entry = shadeEntry(*tables_, resolved, false, static_cast<int16_t>(ambient_));
    SmokeColour c = colourOf(entryShade(entry, ambient_, sunLight_, 0.0f, false));

    // Red to yellow burns.
    const float warm = (c.r - c.b) * 2.5f;

    c.glow = warm < 0.0f ? 0.0f : (warm > 1.0f ? 1.0f : warm);

    return c;
}

bool ModernObjects::softFlame(int32_t index, const MeshLevel& level, const Frame& frame,
                              const scene::ColourWords& colours, const Item& item)
{
    uint8_t& known = flames_[static_cast<size_t>(index)];
    const ModelMesh& mesh = meshes_->mesh(index);

    if (known == 1 || (known == 3 && !inFlame_))
    {
        return false;
    }

    const FlameShape flame = flameShape(mesh.shape, level.faceCount, patternShares_, inFlame_);

    if (known == 0)
    {
        const bool alone = flameShape(mesh.shape, level.faceCount, patternShares_, false).count > 0;
        const bool part = flameShape(mesh.shape, level.faceCount, patternShares_, true).count > 0;

        known = alone ? 2 : (part ? 3 : 1);
    }

    if (flame.count == 0)
    {
        return false;
    }

    FlamePlace place;

    place.axes = frame.axes;
    place.origin = frame.origin;

    for (size_t i = 0; i < flame.count; ++i)
    {
        place.colours[i] = ownColour(flame.layers[i].colour, colours);
    }

    place.share = item.to - item.from;
    place.seed = static_cast<uint32_t>(index) * 31u;

    constexpr float kFlicker = 0.19f;       // tiles a step
    constexpr uint32_t kFlickerSteps = 100; // whole tiles

    place.moment = kFlicker * (static_cast<float>(snapshot_->step % kFlickerSteps) + steps_);
    addFlame(*smoke_, *camera_, flame, place, smokeLook_);

    return true;
}

void ModernObjects::forgetCells()
{
    if (cells_ == nullptr)
    {
        return;
    }

    for (CellSlot& slot : cells_->slots)
    {
        slot.used = false;
    }

    cells_->used = 0;
}

template <typename Visit>
void ModernObjects::readCell(int32_t bz, int32_t bx, const data::MapSubBlock& sub, Visit&& visit)
{
    const data::MapCell& cell = sub.cell(static_cast<size_t>(((bx & 3) << 2) | (bz & 3)));

    if (!cell.hasObjects)
    {
        return;
    }

    const int64_t centreZ = (int64_t{bz} << 17) + 0x10000;
    const int64_t centreX = (int64_t{bx} << 17) + 0x10000;
    const data::CellObjectList list = cell.objectList();

    for (int32_t i = 0; i < list.count(); ++i)
    {
        const data::CellObjectRecord entry = list.entry(i);

        if (!data::cellObjectKept(entry, models_->kinds, settings_.cellDetail))
        {
            continue;
        }

        const uint32_t kind = entry.kind & 0x1FF;
        const int32_t meshIndex = meshes_->kindMesh(kind);

        if (models_->shape(kind) == nullptr || meshIndex < 0)
        {
            continue;
        }

        CellObject object;

        object.at = {static_cast<int32_t>(centreX + int64_t{entry.x} * 8), int32_t{entry.y} * 8,
                     static_cast<int32_t>(centreZ + int64_t{entry.z} * 8)};
        object.mesh = meshIndex;
        object.kind = static_cast<uint16_t>(kind);
        object.heading = static_cast<int16_t>(entry.heading);
        object.drawDistance = models_->kinds[kind].drawDistance;
        object.reach = reachOf(models_->kinds[kind], meshIndex);
        object.lamps = lampsFar(meshIndex);
        visit(object);
    }
}

ModernObjects::CellSlot& ModernObjects::slotAt(int32_t bz, int32_t bx)
{
    return cells_
        ->slots[static_cast<size_t>((bz & (kCellSlotsSide - 1)) * kCellSlotsSide + (bx & (kCellSlotsSide - 1)))];
}

const ModernObjects::CellSlot& ModernObjects::cellSlot(int32_t bz, int32_t bx)
{
    CellSlot& slot = slotAt(bz, bx);

    if (slot.used && slot.z == bz && slot.x == bx)
    {
        return slot;
    }

    ++report_.cellsRead;
    slot = CellSlot{};
    slot.used = true;
    slot.z = bz;
    slot.x = bx;

    const data::MapSubBlock* sub = blocks_->subBlock(static_cast<uint16_t>(bz), static_cast<uint16_t>(bx));

    if (sub == nullptr)
    {
        return slot;
    }

    slot.present = true;

    // Its objects counted first: the pool emptied when they do not fit (the cells before forgotten), walked from the
    // map each picture when they never fit.
    uint32_t count = 0;

    readCell(bz, bx, *sub, [&](const CellObject&) { ++count; });

    if (cells_->used + count > cells_->pool.size())
    {
        forgetCells();
        slot.used = true;
        slot.present = true;
        slot.z = bz;
        slot.x = bx;

        if (count > cells_->pool.size())
        {
            return slot;
        }
    }

    slot.cached = true;
    slot.first = static_cast<uint32_t>(cells_->used);

    constexpr int32_t kHighest = 0x7FFFFFFF;
    core::fixed::Vector3i low{kHighest, kHighest, kHighest};
    core::fixed::Vector3i high{-kHighest - 1, -kHighest - 1, -kHighest - 1};
    float farthestReach = 0.0f;

    readCell(bz, bx, *sub,
             [&](const CellObject& object)
             {
                 cells_->pool[cells_->used++] = object;
                 low = {object.at.x < low.x ? object.at.x : low.x, object.at.y < low.y ? object.at.y : low.y,
                        object.at.z < low.z ? object.at.z : low.z};
                 high = {object.at.x > high.x ? object.at.x : high.x, object.at.y > high.y ? object.at.y : high.y,
                         object.at.z > high.z ? object.at.z : high.z};
                 farthestReach = object.reach > farthestReach ? object.reach : farthestReach;
                 slot.drawDistance = object.drawDistance > slot.drawDistance ? object.drawDistance : slot.drawDistance;
                 slot.lamps = slot.lamps || object.lamps;
             });

    slot.count = count;

    if (count > 0)
    {
        slot.centre = {static_cast<int32_t>((int64_t{low.x} + high.x) / 2),
                       static_cast<int32_t>((int64_t{low.y} + high.y) / 2),
                       static_cast<int32_t>((int64_t{low.z} + high.z) / 2)};

        const auto half = [](int32_t from, int32_t to)
        { return static_cast<int32_t>((int64_t{to} - from) / 2 + 1); }; // the centre's rounding in it

        slot.half = {half(low.x, high.x), half(low.y, high.y), half(low.z, high.z)};

        const float dx = static_cast<float>(int64_t{high.x} - low.x) * 0.5f;
        const float dy = static_cast<float>(int64_t{high.y} - low.y) * 0.5f;
        const float dz = static_cast<float>(int64_t{high.z} - low.z) * 0.5f;

        // Every object's sphere inside, with room for the float's rounding of the places relative to the camera.
        slot.radius = (squareRoot(dx * dx + dy * dy + dz * dz) + farthestReach) * 1.01f + 64.0f;
    }

    return slot;
}

void ModernObjects::cellObjects(const ModernCamera& camera)
{
    if (!blocks_ || cells_ == nullptr)
    {
        return;
    }

    // The radar screen's tree is centred on the point its drawing gives (the scope's ground point, the TV's aim
    // point), so its cells are measured from there.
    const core::fixed::Vector3i& c = screen_ != nullptr ? screen_->centre : cameraAt_;

    // The cells' reach as the original's tiles' tree gives it at level 4 (render-classic.md "The tiles' tree"), in
    // units of 256, by the altitude; times the objects' multiplier.
    const auto reachAt = [](int32_t altitude)
    {
        int32_t share = 0x4000;

        if (altitude < 0x2580)
        {
            share = 0x154F;

            if (altitude > 0xC80)
            {
                share = static_cast<int16_t>(
                    x86::idiv(int64_t{x86::shl(int32_t{static_cast<int16_t>(altitude)}, 14)}, int32_t{0x2580})
                        .quotient);
            }
        }

        return static_cast<int32_t>(static_cast<uint16_t>(x86::sar(x86::mul(share, int32_t{1500}), 14) + 0x16B));
    };

    // The radar screen's camera: its own branch of the tree, every level's reach 0x5DC (scene.md "The radar screen"),
    // here every cell within it of the centre (more than the original's, which keeps to the way there from the eye).
    const int32_t reach4 = screen_ != nullptr ? 0x5DC : reachAt(c.y);
    const int64_t multiplier = settings_.distance == 0 ? 1 : settings_.distance;
    const auto held = [](int64_t units) { return units > kMaxCellReach ? int64_t{kMaxCellReach} : units; };
    int64_t reach = held(int64_t{reach4} * 256 * multiplier);
    const int64_t reach256 = reach >> 8;

    // The same at the fade's beginning: a cell fades by its own distances, seen from there along the axes then.
    const bool fading = fades();
    const core::fixed::Vector3i then{x86::sub(c.x, roundedUnits(fade_.moved.x)),
                                     x86::sub(c.y, roundedUnits(fade_.moved.y)),
                                     x86::sub(c.z, roundedUnits(fade_.moved.z))};
    const int64_t reachThen256 = fading ? held(int64_t{reachAt(then.y)} * 256 * multiplier) >> 8 : reach256;

    // The glowing lamps reach farther where the objects' multiplier is small.
    const bool glows = glowing();

    if (glows && multiplier < int64_t{kLampDistance})
    {
        const int64_t lamps = int64_t{reach4} * 256 * int64_t{kLampDistance};

        reach = lamps > kMaxCellReach ? int64_t{kMaxCellReach} : lamps;
    }

    const int64_t lamps256 = reach >> 8;
    const auto block = [](int64_t at) { return static_cast<int32_t>(at >> 17); };
    const int32_t more = fading ? 1 : 0; // those going out
    const int32_t zFrom = block(int64_t{c.z} - reach) - more;
    const int32_t zTo = block(int64_t{c.z} + reach) + more;
    const int32_t xFrom = block(int64_t{c.x} - reach) - more;
    const int32_t xTo = block(int64_t{c.x} + reach) + more;
    const float fullMultiplier = static_cast<float>(multiplier);

    // Whether a thing no nearer than so far along each axis is farther than its kind is drawn, now and at the fade's
    // beginning: the original's distance is never less than the way along one axis.
    const auto units = [](float v)
    {
        const int32_t whole = roundedUnits(v);

        return whole < 0 ? -whole : whole;
    };

    const int32_t moved =
        fading ? greater(greater(units(fade_.moved.x), units(fade_.moved.y)), units(fade_.moved.z)) : 0;

    const auto past = [&](int32_t x, int32_t y, int32_t z, uint16_t drawDistance)
    {
        return ((greater(greater(x, z), y) - moved) >> distanceShift_) >
               int32_t{drawDistance} * static_cast<int32_t>(multiplier) + static_cast<int32_t>(kCellDistanceSlack);
    };

    const auto way = [](int32_t from, int32_t to)
    {
        const int32_t apart = x86::sub(to, from);

        return apart < 0 ? -apart : apart;
    };

    // Whether none of the cell's objects would be drawn, seen without looking at any: most cells, and sooner known than
    // how far the cell is.
    const auto nothing = [&](const CellSlot& slot)
    {
        float depth = 0.0f;

        return slot.count == 0 ||
               (!(slot.lamps && glows) &&
                past(way(c.x, slot.centre.x) - slot.half.x, way(c.y, slot.centre.y) - slot.half.y,
                     way(c.z, slot.centre.z) - slot.half.z, slot.drawDistance)) ||
               !inView(camera, camera.relative(slot.centre), slot.radius, depth);
    };

    // The cells the flight changed: a bit for each, some for several.
    std::array<uint16_t, 16> changes{};

    for (size_t i = 0; i < snapshot_->cellCount; ++i)
    {
        const scene::DrawnCell& cell = snapshot_->cells[i];

        changes[cell.z & 15u] = static_cast<uint16_t>(changes[cell.z & 15u] | 1u << (cell.x & 15u));
    }

    const auto drawCell = [&](int32_t bz, int32_t bx)
    {
        // A cell the flight changed (the mission's ground objects, hits, craters): its objects as the flight has
        // them, a unit's with its state words.
        const scene::DrawnCell* const changed =
            (changes[static_cast<size_t>(bz & 15)] >> (bx & 15) & 1) == 0
                ? nullptr
                : snapshot_->changedCell(static_cast<uint16_t>(bz), static_cast<uint16_t>(bx));
        const CellSlot* slot = changed != nullptr ? nullptr : &slotAt(bz, bx);

        if (slot != nullptr && !(slot->used && slot->z == bz && slot->x == bx))
        {
            slot = nullptr; // not read yet
        }

        if (slot != nullptr && (!slot->present || (slot->cached && nothing(*slot))))
        {
            report_.cells += slot->present ? 1 : 0;
            report_.cellsOut += slot->present ? 1 : 0;

            return;
        }

        const int64_t centreZ = (int64_t{bz} << 17) + 0x10000;
        const int64_t centreX = (int64_t{bx} << 17) + 0x10000;

        // The original measures the cell's tile from the eye in the camera's axes (approxLength3 is not the same
        // turned), its centre lowered by the tree's levels 0 and 2 (render-classic.md "The tiles' tree").
        const auto tileFrom = [&](const core::fixed::Vector3i& eye, const std::array<Vec3, 3>& axes)
        {
            // (32 bits hold a way within the reach: a phone's processor turns 64 into a double by a routine.)
            const double wx = static_cast<double>(static_cast<int32_t>(centreX - eye.x));
            const double wy = static_cast<double>(static_cast<int32_t>(int64_t{-kTileLowered} - eye.y));
            const double wz = static_cast<double>(static_cast<int32_t>(centreZ - eye.z));

            const auto along = [&](const Vec3& axis)
            {
                const double v = (wx * axis.x + wy * axis.y + wz * axis.z) * (1.0 / 256.0);
                const auto whole = static_cast<int32_t>(v);

                return static_cast<double>(whole) > v ? whole - 1 : whole;
            };

            return fixed::approxLength3(along(axes[0]), along(axes[1]), along(axes[2]));
        };

        const int32_t tile = tileFrom(c, camera.axes);
        float shown = tile > reach256 ? 0.0f : 1.0f;

        if (fading && 4 * int64_t{tile} > 3 * reach256) // no cell comes from past the reach nearer than this
        {
            shown = fadeShare(shown > 0.0f, static_cast<float>(reach256 - tile),
                              static_cast<float>(reachThen256 - tileFrom(then, fade_.axes)));
        }

        if (tile > lamps256 && shown <= 0.0f)
        {
            return;
        }

        if (changed != nullptr)
        {
            ++report_.cells;
            changedCellObjects(camera, *changed, centreZ, centreX, fullMultiplier, shown);

            return;
        }

        const bool read = slot == nullptr;

        slot = read ? &cellSlot(bz, bx) : slot;

        if (!slot->present)
        {
            return;
        }

        ++report_.cells;

        if (!slot->cached)
        {
            const data::MapSubBlock* sub = blocks_->subBlock(static_cast<uint16_t>(bz), static_cast<uint16_t>(bx));

            if (sub != nullptr)
            {
                readCell(bz, bx, *sub,
                         [&](const CellObject& object) { cellObject(camera, object, fullMultiplier, shown); });
            }

            return;
        }

        if ((shown <= 0.0f && !slot->lamps) || (read && nothing(*slot)))
        {
            ++report_.cellsOut;
            return;
        }

        for (uint32_t i = 0; i < slot->count; ++i)
        {
            const CellObject& object = cells_->pool[slot->first + i];

            if (!(object.lamps && glows) &&
                past(way(c.x, object.at.x), way(c.y, object.at.y), way(c.z, object.at.z), object.drawDistance))
            {
                continue; // most of a cell's
            }

            cellObject(camera, object, fullMultiplier, shown);
        }
    };

    // In rings from the middle outward: what a full table leaves out is the farthest.
    const int32_t zMiddle = block(c.z);
    const int32_t xMiddle = block(c.x);
    const int32_t rings = greater(greater(zMiddle - zFrom, zTo - zMiddle), greater(xMiddle - xFrom, xTo - xMiddle));

    for (int32_t ring = 0; ring <= rings; ++ring)
    {
        for (int32_t bz = zMiddle - ring; bz <= zMiddle + ring; ++bz)
        {
            const bool side = bz == zMiddle - ring || bz == zMiddle + ring; // else the row's two ends alone

            for (int32_t bx = xMiddle - ring; bx <= xMiddle + ring; bx += side ? 1 : 2 * ring)
            {
                if (bz >= zFrom && bz <= zTo && bx >= xFrom && bx <= xTo)
                {
                    drawCell(bz, bx);
                }
            }
        }
    }
}

void ModernObjects::changedCellObjects(const ModernCamera& camera, const scene::DrawnCell& cell, int64_t centreZ,
                                       int64_t centreX, float fullMultiplier, float shown)
{
    for (uint32_t i = 0; i < cell.count; ++i)
    {
        const size_t index = size_t{cell.first} + i;

        if (index >= snapshot_->cellEntryCount)
        {
            return;
        }

        const scene::DrawnCellEntry& entry = snapshot_->cellEntries[index];
        const uint32_t kind = entry.kind & 0x1FF;
        const int32_t meshIndex = meshes_->kindMesh(kind);

        if (models_->shape(kind) == nullptr || meshIndex < 0)
        {
            continue;
        }

        CellObject object;

        object.at = {static_cast<int32_t>(centreX + int64_t{entry.x} * 8), int32_t{entry.y} * 8,
                     static_cast<int32_t>(centreZ + int64_t{entry.z} * 8)};
        object.mesh = meshIndex;
        object.kind = static_cast<uint16_t>(kind);
        object.heading = entry.heading;
        object.drawDistance = models_->kinds[kind].drawDistance;
        object.reach = reachOf(models_->kinds[kind], meshIndex);
        object.lamps = lampsFar(meshIndex);

        std::span<const int16_t> states{};

        if (entry.stateCount != 0 && size_t{entry.firstState} + entry.stateCount <= snapshot_->unitWordCount)
        {
            states = std::span<const int16_t>(snapshot_->unitWords.data() + entry.firstState, entry.stateCount);
        }

        cellObject(camera, object, fullMultiplier, shown, states);
    }
}

bool ModernObjects::lampsFar(int32_t mesh) const
{
    const ModelMesh& m = meshes_->mesh(mesh);

    return m.lampCount > 0 && m.levelCount > 0 && meshes_->level(m, 0).ends[kListLights] > 0;
}

uint8_t ModernObjects::lightColour(uint16_t word, const scene::ColourWords& colours)
{
    scene::SlotReads reads;
    const uint16_t own = (word & data::kModelColourIndexed) == 0
                             ? static_cast<uint16_t>(word | 0x10)
                             : scene::resolveColour(word, colours, slots_, seed_, reads);

    return static_cast<uint8_t>(kColourBase + tables_->colourRamps[own & 0x1F]);
}

// A lamp's glow: as large as it is near, within the least and the most; its light weaker with the distance, so that a
// far town is a haze of faint points and not a line. The glow is raised by a part of its size: a lamp stands on the
// ground, and the ground before it would cut its lower half.
void ModernObjects::addLamps(const ModelMesh& mesh, uint32_t count, const Frame& frame, int32_t side,
                             const scene::ColourWords& colours, float share)
{
    constexpr float kRaised = 0.5f; // of its radius
    const ModernCamera& camera = *camera_;
    const LampRadii radii = lampRadii(cameraScale_);

    count = count < mesh.lampCount ? count : mesh.lampCount;

    uint16_t entry = 0xFFFF;
    uint8_t colour = 0;

    for (uint32_t i = 0; i < count; ++i)
    {
        const MeshLamp& lamp = meshes_->lamp(mesh, i);

        if (side >= 0 && (lamp.sides & (uint32_t{1} << side)) == 0)
        {
            continue;
        }

        if (lamp.entry != entry)
        {
            entry = lamp.entry;
            colour = lightColour(meshes_->entry(mesh, entry).word, colours);
        }

        Vec3 at = add(frame.origin, along(frame.axes, lamp.at));
        const float depth = dot(camera.axes[2], at);

        if (!(depth > kNearest) || share <= 0.0f)
        {
            continue;
        }

        if (lampCount_ >= kMaxLamps)
        {
            ++report_.leftOut;
            return;
        }

        float radius = kLampGlow * camera.pixelsY / depth;

        radius = radius < radii.least ? radii.least : (radius > radii.most ? radii.most : radius);
        at.y += kRaised * radius * depth / camera.pixelsY;
        lamps_[lampCount_++] = LampDraw{at, 2.0f * radius, share * lampShare(depth), colour};
    }
}

void ModernObjects::cellObject(const ModernCamera& camera, const CellObject& object, float fullMultiplier, float shown,
                               std::span<const int16_t> stateWords)
{
    const core::fixed::Vector3i& c = cameraAt_;
    const uint32_t kind = object.kind;
    const int32_t meshIndex = object.mesh;

    // The radar screen's camera draws no kind whose flags say no more than that it stands on the ground.
    if (screen_ != nullptr && (models_->kinds[kind].flags & static_cast<uint16_t>(~kKindOnGround)) == 0)
    {
        return;
    }

    const core::fixed::Vector3i& p = object.at;
    const int32_t distance =
        x86::sar(fixed::approxLength3(x86::sub(c.x, p.x), x86::sub(c.y, p.y), x86::sub(c.z, p.z)), distanceShift_);

    // The original measures it from the eye's place in the cell's frame, which its 16-bit transforms round by a unit or
    // two of 8: an object at the draw distance may come out 1 farther here (render-modern.md "The objects", which
    // objects).
    const float reach = static_cast<float>(object.drawDistance) * fullMultiplier + kCellDistanceSlack;
    const float away = static_cast<float>(distance);
    const int32_t distanceThen = distanceBefore(distance, p, {});
    const float awayThen = static_cast<float>(distanceThen);

    shown = lesser(shown, fadeShare(!(away > reach), reach - away, reach - awayThen));

    const bool lampsHere = object.lamps && glowing();

    // Its lamps to their own reach, weaker over its last part so that none goes out at once.
    float lampsLeft = 1.0f;

    if (lampsHere)
    {
        const float most = static_cast<float>(kLampDistance);
        const float end = static_cast<float>(object.drawDistance) * (fullMultiplier > most ? fullMultiplier : most);

        lampsLeft = end > 0.0f ? (1.0f - away / end) / kLampFades : 0.0f;
        lampsLeft = lampsLeft > 1.0f ? 1.0f : lampsLeft;
    }

    if (shown <= 0.0f && (!lampsHere || lampsLeft <= 0.0f))
    {
        return;
    }

    const Vec3 at = camera.relative(p);
    float depth = 0.0f;

    if (!inView(camera, at, object.reach, depth))
    {
        return;
    }

    const data::ObjectKind& type = models_->kinds[kind];

    // Too small for its model (its radius under the whole of the distance's 128th): a mark.
    const float over = sizeFactor_ == 1.0f ? away : away / sizeFactor_;
    const float overThen = sizeFactor_ == 1.0f ? awayThen : awayThen / sizeFactor_;
    const float large = (static_cast<float>(type.radius) + 1.0f) * 128.0f;
    const float within = fadeShare(over < large, large - over, large - overThen);
    const float asModel = lesser(shown, within);

    if (within < 1.0f && shown > 0.0f)
    {
        mark(at, markSize_, camera, lesser(shown, 1.0f - within));
    }

    if (asModel <= 0.0f && !lampsHere)
    {
        return;
    }

    // The ground's axes turned by the entry's heading (negated).
    Frame frame;
    const int32_t angle = -int32_t{object.heading};
    const float s = sine(angle);
    const float k = cosine(angle);

    frame.axes = {Vec3{k, 0.0f, -s}, Vec3{0.0f, 1.0f, 0.0f}, Vec3{s, 0.0f, k}};
    frame.origin = at;

    if (asModel < 1.0f && lampsHere)
    {
        // Its lamps alone, of its farthest level.
        const ModelMesh& mesh = meshes_->mesh(meshIndex);
        const int32_t faceSide = sideFacing(mesh.shape, inverseAlong(frame.axes, negated(frame.origin)));

        if (faceSide != -1)
        {
            addLamps(mesh, meshes_->level(mesh, 0).ends[kListLights], frame,
                     faceSide >= 0 && mesh.sideCount > 0 ? faceSide : -1, ownColours(mesh.shape),
                     lampsLeft * (1.0f - asModel));
        }
    }

    if (asModel <= 0.0f)
    {
        return;
    }

    const auto lodOf = [this](int32_t metres)
    {
        const int32_t held = metres > 0x7FFF ? 0x7FFF : metres;

        return static_cast<int32_t>(static_cast<int16_t>(x86::shl(held, tables_->modelLodShift & 0x1F)));
    };

    const auto lodDistanceOf = [&](int32_t metres)
    {
        return sizeFactor_ == 1.0f ? static_cast<float>(static_cast<uint16_t>(lodOf(metres)))
                                   : static_cast<float>(metres) *
                                         static_cast<float>(1u << (tables_->modelLodShift & 0x1F)) / sizeFactor_;
    };

    const int32_t lodInt = lodOf(distance);
    Item item;

    item.lamps = lampsLeft * asModel;
    item.to = asModel;
    item.lodDistance = lodDistanceOf(distance);
    item.lodBefore = distanceThen == distance ? item.lodDistance : lodDistanceOf(distanceThen);
    item.halfSize = static_cast<float>(models_->shape(kind)->head().size >> 1);
    item.object = static_cast<uint32_t>(report_.listObjects + report_.cellObjects);
    item.shadows = day_;
    item.ground = static_cast<float>(int64_t{p.y} - c.y);
    item.layers = (type.flags & (kKindFlat | kKindCrater)) != 0 ? kGroundLayers : 0.0f;
    ++report_.cellObjects;
    rootKind_ = kind;
    rootCell_ = true;
    rootLod_ = lodInt;

    // A unit's state words (its drawState: its antennae, its side), at most the original's item's room.
    std::array<uint8_t, 2 * scene::kUnitStateWords> bytes{};
    scene::ColourWords states;
    const size_t words = stateWords.size() < scene::kUnitStateWords ? stateWords.size() : scene::kUnitStateWords;

    for (size_t i = 0; i < words; ++i)
    {
        bytes[2 * i] = static_cast<uint8_t>(stateWords[i]);
        bytes[2 * i + 1] = static_cast<uint8_t>(static_cast<uint16_t>(stateWords[i]) >> 8);
    }

    states.bytes = std::span<const uint8_t>(bytes.data(), 2 * words);
    item.still = words == 0;
    model(meshIndex, frame, words == 0 ? nullptr : &states, false, item, 0);
}

ModelDraw* ModernObjects::addDraw(int32_t mesh, const Frame& frame, const Item& item)
{
    if (drawCount_ >= draws_.size())
    {
        ++report_.leftOut;
        return nullptr;
    }

    ModelDraw& draw = draws_[drawCount_++];

    draw = ModelDraw{};
    draw.mesh = mesh;
    draw.axes = frame.axes;
    draw.origin = frame.origin;
    draw.object = item.object;
    draw.layers = item.layers;
    draw.still = item.still;
    draw.under = item.under;
    draw.firstCover = item.firstCover;
    draw.coverCount = item.coverCount;
    draw.from = partOf255(item.from);
    draw.to = partOf255(item.to);

    const ModelMesh& m = meshes_->mesh(mesh);
    float scale = 0.0f;

    for (const Vec3& axis : frame.axes)
    {
        const float length = squareRoot(dot(axis, axis));

        scale = length > scale ? length : scale;
    }

    draw.radius = m.radius * (scale > 0.0f ? scale : 1.0f);
    draw.depth = camera_ != nullptr ? dot(camera_->axes[2], frame.origin) : 0.0f;
    draw.eye = inverseAlong(frame.axes, negated(frame.origin));

    // Not made unit: the sun lights a model drawn smaller as much less, as the original's normals turned by its axes.
    draw.sun = {dot(frame.axes[0], sunWorld_), dot(frame.axes[1], sunWorld_), dot(frame.axes[2], sunWorld_)};

    return &draw;
}

ShadeEntry shadeEntry(const data::PictureTables& tables, uint16_t word, bool lit, int16_t ambient)
{
    ShadeEntry out;

    // The ramps remapped (classic's Shading.cpp): the ramp's brightness (<< 6 a 0x4000 scale) and the table again.
    const auto remapRamp = [&](uint8_t& ramp)
    {
        const size_t at = ramp & (data::kColourRamps - 1);
        const int32_t factor = static_cast<int16_t>(x86::shl(int32_t{tables.rampScale[at]}, 6));

        ramp = tables.colourRamps[at];

        return factor;
    };

    if (lit)
    {
        scene::ColourShade shade = scene::litShade(tables, word);
        float value = static_cast<float>(shade.brightness) / kOne;

        if (tables.rampsRemapped)
        {
            value *= static_cast<float>(remapRamp(shade.ramp)) / kOne;
        }

        rampOf(shade.ramp, out);
        out.kind = 3.0f;
        out.value = value;

        return out;
    }

    scene::ColourShade shade = scene::flatShade(tables, word);

    if (shade.own)
    {
        out.kind = 1.0f;
        out.base = static_cast<float>(kColourBase + shade.ramp);

        return out;
    }

    int32_t light = static_cast<int16_t>(x86::sar(x86::mul(int32_t{ambient}, int32_t{shade.brightness}), 14));

    if (tables.rampsRemapped)
    {
        const int32_t factor = remapRamp(shade.ramp);

        light = static_cast<int16_t>(x86::sar(x86::mul(factor, light), 14));
    }

    rampOf(shade.ramp, out);
    out.kind = 2.0f;
    light = light < 0 ? 0 : (light > 0xFF ? 0xFF : light);
    out.value = static_cast<float>(light);

    return out;
}

float entryShade(const ShadeEntry& entry, float ambient, float sunLight, float facing, bool smooth)
{
    // The models' shader's shadeOf (ObjectPainter.cpp), step by step.
    if (entry.kind < 1.5f)
    {
        return entry.base;
    }

    float value = entry.value;

    if (entry.kind > 2.5f)
    {
        value = (ambient + sunLight * (facing > 0.0f ? facing : 0.0f)) * entry.value;
    }

    value = value < 0.0f ? 0.0f : (value > 255.0f ? 255.0f : value);

    if (smooth)
    {
        const float top = 256.0f * entry.scale - 1.0f;
        const float shade = value * entry.scale - 0.5f;

        return entry.base + (shade < 0.0f ? 0.0f : (shade > top ? top : shade));
    }

    return entry.base + static_cast<float>(static_cast<int32_t>(value * entry.scale));
}

void ModernObjects::resolveEntries(ModelDraw& draw, const ModelMesh& mesh, const scene::ColourWords& colours,
                                   bool fixed)
{
    // The same mesh with the same colours was drawn in this picture: its range again.
    Resolved& kept = resolved_[static_cast<size_t>(draw.mesh) % resolved_.size()];
    const Resolved now{draw.mesh,
                       draw.levelFlags,
                       seed_,
                       colours.bytes.data(),
                       colours.bytes.size(),
                       static_cast<uint32_t>(entryCount_)};

    if (fixed && kept.mesh == now.mesh && kept.levelFlags == now.levelFlags && kept.seed == now.seed &&
        kept.colours == now.colours && kept.size == now.size)
    {
        draw.firstEntry = kept.first;
        draw.entryCount = mesh.entryCount;
        lastEntryFirst_ = draw.firstEntry;
        lastEntryCount_ = mesh.entryCount;

        return;
    }

    if (entryCount_ + mesh.entryCount > entries_.size())
    {
        ++report_.leftOut;
        draw.entryCount = 0;

        return;
    }

    draw.firstEntry = static_cast<uint32_t>(entryCount_);
    draw.entryCount = mesh.entryCount;

    for (size_t i = 0; i < mesh.entryCount; ++i)
    {
        const ColourEntry& e = meshes_->entry(mesh, i);
        ShadeEntry out;
        scene::SlotReads reads;

        if (e.use == EntryUse::Light)
        {
            out.kind = 1.0f;
            out.base = static_cast<float>(lightColour(e.word, colours));
        }
        else
        {
            const uint16_t word = scene::resolveColour(e.word, colours, slots_, seed_, reads);

            out = shadeEntry(*tables_, word, e.use == EntryUse::Polygon && scene::colourLit(word, draw.levelFlags),
                             static_cast<int16_t>(ambient_));
        }

        entries_[entryCount_++] = out;
    }

    // The same entries as the draw before (a row of one kind's objects in one light): its range kept, so the painter
    // need not give them again.
    if (lastEntryCount_ == mesh.entryCount && mesh.entryCount > 0)
    {
        bool same = true;

        for (size_t i = 0; same && i < mesh.entryCount; ++i)
        {
            const ShadeEntry& a = entries_[lastEntryFirst_ + i];
            const ShadeEntry& b = entries_[draw.firstEntry + i];

            same = a.kind == b.kind && a.base == b.base && a.scale == b.scale && a.value == b.value;
        }

        if (same)
        {
            entryCount_ = draw.firstEntry;
            draw.firstEntry = static_cast<uint32_t>(lastEntryFirst_);
        }
    }

    lastEntryFirst_ = draw.firstEntry;
    lastEntryCount_ = mesh.entryCount;

    if (fixed)
    {
        kept = now;
        kept.first = draw.firstEntry;
    }
}

namespace
{
// The side a model's faces are chosen by from the eye's place in its frame (render-classic.md "The objects", a model's
// side): the one whose normal is most toward the eye (the first of equals); -1 when none is toward it (the original
// draws nothing of the model), -2 when the model has no sides.
int32_t sideFacing(const data::ModelShape& shape, const Vec3& eye)
{
    if (shape.head().sides == 0 || shape.sideCount() == 0)
    {
        return -2;
    }

    int32_t chosen = -1;
    float best = 0.0f;

    for (int32_t i = 0; i < static_cast<int32_t>(shape.sideCount()); ++i)
    {
        const data::ModelSideRecord side = shape.side(i);
        const float toward = eye.x * static_cast<float>(side.normal[0]) + eye.y * static_cast<float>(side.normal[1]) +
                             eye.z * static_cast<float>(side.normal[2]);

        if (toward > best)
        {
            best = toward;
            chosen = i;
        }
    }

    return chosen;
}
} // namespace

void ModernObjects::model(int32_t meshIndex, const Frame& frame, const scene::ColourWords* colours, bool nested,
                          const Item& item, int depth)
{
    if (depth > kMaxDepth || meshIndex < 0)
    {
        return;
    }

    const ModelMesh& mesh = meshes_->mesh(meshIndex);
    const scene::ColourWords own = colours == nullptr ? ownColours(mesh.shape) : *colours;

    // The shadow of the object's own model by day, within the shadow's distance.
    if (depth == 0 && item.shadows && mesh.hasShadow)
    {
        shadow(meshIndex, frame, own, item, 0);
    }

    const int32_t level = meshes_->chooseLevel(mesh, item.lodDistance, nested);

    if (depth == 0 && recordLevels_ && levelCount_ < levels_.size())
    {
        const int32_t original = level < 0 ? level : int32_t{meshes_->level(mesh, static_cast<size_t>(level)).own};

        levels_[levelCount_++] = LevelChoice{rootKind_, original, rootLod_, rootCell_};
    }

    const int32_t before =
        item.lodBefore == item.lodDistance ? level : meshes_->chooseLevel(mesh, item.lodBefore, nested);

    if (before == level)
    {
        modelAtLevel(meshIndex, level, frame, own, item, depth);
        return;
    }

    // The level changed since the fade's beginning: the new one in its share of the pixels, the old one in the rest,
    // each with its own parts.
    const float end =
        static_cast<float>(meshes_->level(mesh, static_cast<size_t>(level > before ? level : before)).distance);
    const float nearer = fadeShare(level > before, end - item.lodDistance, end - item.lodBefore);
    const float share = level > before ? nearer : 1.0f - nearer;
    const float middle = item.from + (item.to - item.from) * share;
    Item now = item;

    now.lodBefore = item.lodDistance;
    now.to = middle;
    now.lamps = item.lamps * share;

    if (share > 0.0f)
    {
        modelAtLevel(meshIndex, level, frame, own, now, depth);
    }

    Item then = item;

    then.lodDistance = item.lodBefore;
    then.from = middle;
    then.lamps = item.lamps * (1.0f - share);

    if (share < 1.0f)
    {
        modelAtLevel(meshIndex, before, frame, own, then, depth);
    }
}

void ModernObjects::modelAtLevel(int32_t meshIndex, int32_t level, const Frame& frame, const scene::ColourWords& own,
                                 const Item& item, int depth)
{
    if (level < 0)
    {
        return;
    }

    const ModelMesh& mesh = meshes_->mesh(meshIndex);

    // A model with sides: the faces and parts of the side the eye is most in front of, as the original draws them
    // (the faces of the level within it, the depth hiding the far ones); with none toward the eye, nothing of it.
    const int32_t faceSide = sideFacing(mesh.shape, inverseAlong(frame.axes, negated(frame.origin)));

    if (faceSide == -1)
    {
        return;
    }

    const bool bySide = faceSide >= 0 && mesh.sideCount > 0;
    const MeshLevel& chosen = meshes_->level(mesh, static_cast<size_t>(level));
    bool faces = true;
    bool sheer = true;

    if (effect_.on)
    {
        addPuffs(mesh, chosen, frame, own, item, faces, sheer);
        faces = faces && !effect_.next;
    }

    const bool flame = !effect_.on && !item.flatten && softens() && softFlame(meshIndex, chosen, frame, own, item);

    faces = faces && !flame;

    ModelDraw* draw = faces ? addDraw(meshIndex, frame, item) : nullptr;

    if (draw != nullptr)
    {
        draw->puffs = !sheer;
        draw->level = static_cast<uint16_t>(level);
        draw->levelFlags = chosen.flags;
        draw->side = bySide ? faceSide : -1;

        if (item.flatten)
        {
            draw->shadow = ShadowMode::Flattened;
            layShadow(*draw, item);
        }
        else
        {
            resolveEntries(*draw, mesh, own, item.still);

            if (chosen.ends[kListLights] > 0 && glowing())
            {
                addLamps(mesh, chosen.ends[kListLights], frame, bySide ? faceSide : -1, own, item.lamps);
            }
            else if (night_ && chosen.ends[kListLights] > 0)
            {
                // The light points: a pixel beyond the half size, else the dots' symbols by the distance.
                float side = 1.0f;

                if (!(item.halfSize < item.lodDistance))
                {
                    side = lightSizes_[2];

                    if (item.halfSize * 0.5f < item.lodDistance)
                    {
                        side = lightSizes_[0];
                    }
                    else if (item.halfSize * 0.25f < item.lodDistance)
                    {
                        side = lightSizes_[1];
                    }
                }

                draw->pointSize = side < cameraScale_ ? cameraScale_ : side;

                if (draw->pointSize < 1.0f)
                {
                    draw->pointSize = 1.0f;
                }
            }
        }
    }

    FlatParts flat{mesh, frame, draw != nullptr && !item.flatten ? static_cast<int32_t>(draw - draws_.data()) : -1,
                   bySide ? faceSide : -1, chosen};

    for (size_t i = 0; i < mesh.partCount; ++i)
    {
        const MeshPart& part = meshes_->part(mesh, i);

        if (!part.inModel || part.faceNumber >= chosen.faceCount ||
            (bySide && (part.sides & (uint32_t{1} << faceSide)) == 0))
        {
            continue;
        }

        const uint64_t path = effect_.path;
        const bool inFlame = inFlame_;

        inFlame_ = flame;

        if (effect_.on)
        {
            // Its draws of chance by its place in the model: the same at every picture and at both ages.
            constexpr int kDigit = 7;
            constexpr int kDigits = 8;
            const int shift = depth < kDigits ? kDigit * (kDigits - depth) : 0;

            effect_.path |= static_cast<uint64_t>((part.faceNumber + 1) & 0x7F) << shift;
            seed_ = mixedSeed(effect_.own, effect_.path);
        }

        scene::ColourWords moved = own;
        Frame posed;

        if (posePart(mesh, part, frame, moved, posed))
        {
            childModel(part, posed, moved, item, depth, false, &flat);
        }

        effect_.path = path;
        inFlame_ = inFlame;
    }
}

float ModernObjects::flatRank(int32_t mesh, const Frame& posed, FlatParts& flat) const
{
    // The mesh's plane where the part is posed: two of its directions and a point through the part's axes.
    const ModelMesh& m = meshes_->mesh(mesh);
    const Vec3& n = m.planeNormal;
    const Vec3 helper = (n.x > 0.9f || n.x < -0.9f) ? Vec3{0.0f, 1.0f, 0.0f} : Vec3{1.0f, 0.0f, 0.0f};
    const Vec3 first = cross(n, helper);
    const Vec3 second = cross(n, first);
    const Vec3 normal = unit(cross(along(posed.axes, first), along(posed.axes, second)));
    const Vec3 point = add(posed.origin, along(posed.axes, scaled(n, m.planeDistance)));
    const float distance = dot(normal, point);
    float rank = 0.0f;

    for (size_t i = 0; i < flat.count; ++i)
    {
        const FlatPart& earlier = flat.parts[i];
        const float facing = dot(normal, earlier.normal);
        const float apart = facing < 0.0f ? distance + earlier.distance : distance - earlier.distance;

        if ((facing >= kSamePlane || facing <= -kSamePlane) && apart <= kPlaneApart && apart >= -kPlaneApart &&
            earlier.rank + 1.0f > rank)
        {
            rank = earlier.rank + 1.0f;
        }
    }

    if (flat.count < flat.parts.size())
    {
        flat.parts[flat.count++] = FlatPart{normal, distance, rank};
    }

    return rank;
}

namespace
{
// A point of a flat part's plane by the part's rectangle: 0..1 along each of its two sides within it.
struct PlanePoint
{
    float u = 0.0f;
    float v = 0.0f;
};

// A polygon of the plane cut to where `sign` times (u, or v) is at most `most` (Sutherland and Hodgman's way); the
// count of points left in `out`.
size_t cutPolygon(std::span<const PlanePoint> in, bool alongV, float sign, float most, std::span<PlanePoint> out)
{
    size_t made = 0;
    const auto over = [&](const PlanePoint& p) { return sign * (alongV ? p.v : p.u) - most; };

    for (size_t i = 0; i < in.size(); ++i)
    {
        const PlanePoint& a = in[i];
        const PlanePoint& b = in[(i + 1) % in.size()];
        const float overA = over(a);
        const float overB = over(b);

        if (overA <= 0.0f && made < out.size())
        {
            out[made++] = a;
        }

        if ((overA > 0.0f) != (overB > 0.0f) && made < out.size())
        {
            const float t = overA / (overA - overB);

            out[made++] = {a.u + t * (b.u - a.u), a.v + t * (b.v - a.v)};
        }
    }

    return made;
}
} // namespace

void ModernObjects::coverFlatPart(int32_t mesh, const MeshPart& part, const Frame& posed, const FlatParts& flat,
                                  Item& item)
{
    if (flat.draw < 0)
    {
        return;
    }

    // The part's rectangle and the eye in its model's frame.
    const std::array<Vec3, 3>& axes = flat.frame.axes;
    const Vec3 toModel = negated(flat.frame.origin);
    const std::array<Vec3, 4>& plane = meshes_->mesh(mesh).planeCorners;
    const auto inModel = [&](const Vec3& corner)
    { return inverseAlong(axes, add(add(posed.origin, along(posed.axes, corner)), toModel)); };
    const Vec3 eye = inverseAlong(axes, toModel);
    const Vec3 at = inModel(plane[0]);
    const Vec3 sideU = add(inModel(plane[1]), negated(at));
    const Vec3 sideV = add(inModel(plane[3]), negated(at));
    const Vec3 across = cross(sideU, sideV);
    const float area2 = dot(across, across);

    if (!(area2 > 0.0f))
    {
        return;
    }

    const Vec3 normal = unit(across);
    const float lengthU = squareRoot(dot(sideU, sideU));
    const float lengthV = squareRoot(dot(sideV, sideV));
    const float shorter = lengthU < lengthV ? lengthU : lengthV;
    const Vec3 fromEye = add(eye, negated(at));
    const float eyeHigh = dot(normal, fromEye); // over the part's plane, on either side

    // The model's faces drawn before the part, in the original's order: the side's list, or their numbers.
    const data::ModelShape& shape = flat.mesh.shape;
    const int16_t shift = shape.head().shift;
    const float unitSize = shift > 0 && shift < 16 ? static_cast<float>(1u << shift) : 1.0f;
    data::ModelFaceList list;
    int32_t count = part.faceNumber;

    if (flat.side >= 0)
    {
        list = shape.sideFaces(flat.side);
        count = list.count();
    }

    // The layers it is drawn over its model already hold a face this share of the distance above it (half of them: the
    // face may be a decal itself).
    constexpr float kHeld = 0.5f * kFlatPartLayers * kLayerShare;

    item.under = static_cast<uint32_t>(flat.draw);
    item.firstCover = static_cast<uint32_t>(coverCount_);

    std::array<Vec3, kMaxPolygonCorners> corners;
    std::array<uint16_t, 3 * kMaxPolygonCorners> cut;
    std::array<PlanePoint, 2 * kMaxPolygonCorners> first;
    std::array<PlanePoint, 2 * kMaxPolygonCorners> second;

    // Whether a flat piece of a face (its corners, its normal out to the eye's side) stands above the part.
    const auto above = [&](std::span<const Vec3> points, const Vec3& out) -> bool
    {
        const float level = dot(out, points[0]);
        const float eyeAbove = dot(out, eye) - level;

        if (!(eyeAbove > 0.0f))
        {
            return false;
        }

        // Where it lies over the part's rectangle as the eye sees it: how far the part lies under its plane there (the
        // most at a corner of the overlap).
        for (size_t c = 0; c < points.size(); ++c)
        {
            // The corner along the eye's ray onto the part's plane; one as high over it as the eye straight down.
            Vec3 from = add(points[c], negated(at));
            const float below = eyeHigh - dot(normal, from);

            if (below * eyeHigh > 0.0f)
            {
                from = add(fromEye, scaled(add(points[c], negated(eye)), eyeHigh / below));
            }

            first[c] = {dot(cross(from, sideV), across) / area2, dot(cross(sideU, from), across) / area2};
        }

        size_t left = cutPolygon(std::span<const PlanePoint>(first.data(), points.size()), false, 1.0f, 1.0f, second);

        left = cutPolygon(std::span<const PlanePoint>(second.data(), left), false, -1.0f, 0.0f, first);
        left = cutPolygon(std::span<const PlanePoint>(first.data(), left), true, 1.0f, 1.0f, second);
        left = cutPolygon(std::span<const PlanePoint>(second.data(), left), true, -1.0f, 0.0f, first);

        float deepest = 0.0f;

        for (size_t c = 0; c < left; ++c)
        {
            const Vec3 p = add(at, add(scaled(sideU, first[c].u), scaled(sideV, first[c].v)));
            const float under = level - dot(out, p);

            deepest = under > deepest ? under : deepest;
        }

        return deepest <= kLiesWithin * shorter && deepest > kHeld * (deepest + eyeAbove);
    };

    for (int32_t i = 0; i < count; ++i)
    {
        const int32_t number = flat.side >= 0 ? list.face(i) : i;

        if (number == part.faceNumber)
        {
            break;
        }

        if (number >= flat.level.faceCount)
        {
            continue;
        }

        const data::ModelFace face = shape.face(number);

        if (face.kind() != data::ModelFaceKind::Polygon &&
            (face.kind() != data::ModelFaceKind::Detail || (flat.level.flags & data::kModelLevelDetail) == 0))
        {
            continue;
        }

        const data::ModelPolygonRecord record = face.polygon();
        const Vec3 out{record.normal[0] / kOne, record.normal[1] / kOne, record.normal[2] / kOne};
        const float parallel = dot(out, normal);
        const int32_t cornerCount = face.smooth() ? face.cornerCount() - 1 : face.cornerCount();

        if ((parallel < kLiesAlong && parallel > -kLiesAlong) || cornerCount < 3 ||
            cornerCount > static_cast<int32_t>(kMaxPolygonCorners))
        {
            continue;
        }

        bool under = true; // every corner under the part's plane, as the eye sees it

        for (int32_t c = 0; c < cornerCount; ++c)
        {
            const data::ModelVertexRecord v = shape.vertex(face.corner(c));
            const Vec3 p{v.x * unitSize, v.y * unitSize, v.z * unitSize};

            corners[static_cast<size_t>(c)] = p;
            under = under && dot(normal, add(p, negated(at))) * eyeHigh <= 0.0f;
        }

        if (under)
        {
            continue;
        }

        // Drawn toward the eye, by its own normal as the original asks it; its plane then by its corners.
        const bool back = dot(out, add(eye, negated(corners[0]))) < 0.0f;

        if ((back ? record.backColour : record.colour) == data::kModelColourNone)
        {
            continue;
        }

        const std::span<const Vec3> points(corners.data(), static_cast<size_t>(cornerCount));
        const auto toEye = [&](const Vec3& n) { return (dot(n, out) < 0.0f) != back ? negated(n) : n; };
        const Vec3 own = unit(newellNormal(points));
        bool level = true;

        for (const Vec3& p : points)
        {
            const float off = dot(own, add(p, negated(corners[0])));

            level = level && off <= kLevelFace && off >= -kLevelFace;
        }

        bool covers = level && above(points, toEye(own));

        // Corners out of one plane: as it is drawn, a triangle at a time.
        const size_t triangles = level ? 0 : triangulate(points, own, cut);

        for (size_t t = 0; t < triangles && !covers; ++t)
        {
            const std::array<Vec3, 3> three = {corners[cut[3 * t]], corners[cut[3 * t + 1]], corners[cut[3 * t + 2]]};

            covers = above(three, toEye(unit(newellNormal(three))));
        }

        const MeshFace drawn = meshes_->face(flat.mesh, static_cast<size_t>(number));

        if (covers && drawn.indexCount > 0 && coverCount_ < covers_.size())
        {
            covers_[coverCount_++] = drawn;
            ++item.coverCount;
        }
    }
}

void ModernObjects::childModel(const MeshPart& part, const Frame& posed, scene::ColourWords& moved, const Item& parent,
                               int depth, bool inShadow, FlatParts* flat)
{
    // A flat part's model (a marking) lies on its model: a layer over it, and over each flat part before it in its
    // plane, and over its model's faces before it that stand above it.
    const auto over = [&](int32_t mesh)
    {
        Item item = parent;

        item.coverCount = 0;

        if (mesh >= 0 && meshes_->mesh(mesh).planar)
        {
            item.layers += kFlatPartLayers * (1.0f + (flat != nullptr ? flatRank(mesh, posed, *flat) : 0.0f));

            if (flat != nullptr)
            {
                coverFlatPart(mesh, part, posed, *flat, item);
            }
        }

        return item;
    };

    const data::ModelPartRecord record = part.face.part();

    switch (part.face.kind())
    {
    case data::ModelFaceKind::PartModel:
        if (part.nested >= 0)
        {
            if (inShadow)
            {
                shadow(part.nested, posed, moved, parent, depth + 1);
            }
            else
            {
                model(part.nested, posed, &moved, true, over(part.nested), depth + 1);
            }
        }

        break;

    case data::ModelFaceKind::PartKind:
    {
        const int32_t kind = static_cast<int16_t>(record.reference);

        if (kind > 0 && kind < kKindsWithShape && models_->shape(static_cast<uint32_t>(kind)) != nullptr)
        {
            const int32_t mesh = meshes_->kindMesh(static_cast<uint32_t>(kind));

            if (inShadow)
            {
                shadow(mesh, posed, moved, parent, depth + 1);
            }
            else
            {
                model(mesh, posed, &moved, false, over(mesh), depth + 1);
            }
        }

        break;
    }

    case data::ModelFaceKind::PartSlotKind:
    {
        const int32_t slot = static_cast<int16_t>(record.reference) & 0xFF;

        if (slot > 0x80)
        {
            break;
        }

        scene::SlotReads reads;
        const int32_t kind = scene::readSlot(false, slot, moved, slots_, seed_, reads);

        if (kind > 0 && kind < kKindsWithShape && models_->shape(static_cast<uint32_t>(kind)) != nullptr)
        {
            const int32_t mesh = meshes_->kindMesh(static_cast<uint32_t>(kind));

            if (mesh < 0)
            {
                break;
            }

            if (inShadow)
            {
                shadow(mesh, posed, ownColours(meshes_->mesh(mesh).shape), parent, depth + 1);
            }
            else
            {
                model(mesh, posed, nullptr, false, over(mesh), depth + 1);
            }
        }

        break;
    }

    default:
        break;
    }
}

void ModernObjects::flatten(ModelDraw& draw, const Item& item) const
{
    // Along the sun onto the ground under the object (the original's flattening: the sun at least 0x251E high).
    const float up = sunWorld_.y > kLowestSun ? sunWorld_.y : kLowestSun;
    const float kx = -sunWorld_.x / up;
    const float kz = -sunWorld_.z / up;

    for (Vec3& axis : draw.axes)
    {
        axis = Vec3{axis.x + kx * axis.y, 0.0f, axis.z + kz * axis.y};
    }

    const Vec3 o = draw.origin;
    const float above = o.y - item.ground;

    draw.origin = Vec3{o.x + kx * above, item.ground, o.z + kz * above};
    draw.entryCount = 0;
}

void ModernObjects::layShadow(ModelDraw& draw, const Item& item)
{
    if (!groundShadows_ || !ground_ || look_ != Look::Smooth || camera_ == nullptr)
    {
        flatten(draw, item);
        return;
    }

    const Vec3 sun{sunWorld_.x, sunWorld_.y > kLowestSun ? sunWorld_.y : kLowestSun, sunWorld_.z};
    std::array<ShadowPiece, ShadowGround::kMaxPieces> pieces;
    const size_t count = shadowGround_->under(*ground_, cameraAt_, draw.origin, draw.radius, sun, pieces);
    ModelDraw whole = draw;

    whole.entryCount = 0;
    --drawCount_; // its pieces take its place

    for (size_t i = 0; i < count; ++i)
    {
        const ShadowPiece& piece = pieces[i];

        if (drawCount_ == draws_.size() || cutCount_ + piece.cutCount > cuts_.size())
        {
            ++report_.leftOut;
            return;
        }

        ModelDraw& laid = draws_[drawCount_++];

        laid = whole;

        // Along the sun onto the piece's plane.
        const float facing = dot(piece.normal, sun);

        const auto moved = [&](const Vec3& v, float off)
        {
            const float by = off / facing;

            return Vec3{v.x - sun.x * by, v.y - sun.y * by, v.z - sun.z * by};
        };

        for (Vec3& axis : laid.axes)
        {
            axis = moved(axis, dot(piece.normal, axis));
        }

        laid.origin = moved(laid.origin, dot(piece.normal, laid.origin) - piece.level);
        laid.depth = dot(camera_->axes[2], laid.origin);
        laid.radius = whole.radius * squareRoot(dot(sun, sun)) / facing;
        laid.firstCut = static_cast<uint32_t>(cutCount_);
        laid.cutCount = static_cast<uint32_t>(piece.cutCount);

        for (size_t k = 0; k < piece.cutCount; ++k)
        {
            cuts_[cutCount_++] = piece.cuts[k];
        }

        ++report_.shadowPieces;
    }
}

void ModernObjects::shadow(int32_t meshIndex, const Frame& frame, const scene::ColourWords& colours, const Item& item,
                           int depth)
{
    if (depth > kMaxDepth || meshIndex < 0)
    {
        return;
    }

    const ModelMesh& mesh = meshes_->mesh(meshIndex);

    if (!mesh.hasShadow)
    {
        // A part's model without a shadow of its own, inside a shadow: its faces at its level, flattened.
        Item flat = item;

        flat.flatten = true;
        model(meshIndex, frame, &colours, false, flat, depth);

        return;
    }

    const float end = static_cast<float>(mesh.shadowDistance);
    const float shown = fadeShare(!(end < item.lodDistance), end - item.lodDistance, end - item.lodBefore);

    if (shown <= 0.0f)
    {
        return;
    }

    Item within = item;

    within.to = lesser(item.to, item.from + shown);

    if (mesh.indexCount[kListShadow] > 0)
    {
        if (ModelDraw* draw = addDraw(meshIndex, frame, within))
        {
            draw->shadow = ShadowMode::List;
            layShadow(*draw, item);
            ++report_.shadows;
        }
    }

    for (size_t i = 0; i < mesh.partCount; ++i)
    {
        const MeshPart& part = meshes_->part(mesh, i);

        if (!part.inShadow)
        {
            continue;
        }

        scene::ColourWords moved = colours;
        Frame posed;

        if (!posePart(mesh, part, frame, moved, posed))
        {
            continue;
        }

        childModel(part, posed, moved, within, depth, true, nullptr);
    }
}

bool ModernObjects::posePart(const ModelMesh& mesh, const MeshPart& part, const Frame& frame,
                             scene::ColourWords& colours, Frame& out)
{
    const data::ModelPartRecord record = part.face.part();

    if (record.reference == 0)
    {
        return false;
    }

    scene::SlotReads reads;

    if (scene::partHidden(record, colours, slots_, seed_, reads))
    {
        return false;
    }

    out = frame;

    const int16_t shift = mesh.shape.head().shift;
    const float unitSize = shift > 0 && shift < 16 ? static_cast<float>(1u << shift) : 1.0f;
    std::array<Vec3, 3>& axes = out.axes;

    out.origin =
        add(out.origin,
            along(axes, Vec3{record.pivot[0] * unitSize, record.pivot[1] * unitSize, record.pivot[2] * unitSize}));

    // Two axes turned: first = c * first + s * second, second = c * second - s * first.
    const auto turn = [&](size_t first, size_t second, int32_t angle)
    {
        const float s = sine(angle);
        const float c = cosine(angle);
        const Vec3 a = axes[first];
        const Vec3 b = axes[second];

        axes[first] = add(scaled(a, c), scaled(b, s));
        axes[second] = add(scaled(b, c), scaled(a, -s));
    };

    scene::PartCommands commands(mesh.shape, part.face, colours, slots_, seed_);
    using Op = scene::PartOperation;

    for (;;)
    {
        scene::PartCommand command;
        const scene::PartStep step = commands.next(command, reads);

        if (step == scene::PartStep::End)
        {
            break;
        }

        if (step != scene::PartStep::Command)
        {
            return false;
        }

        const float value = static_cast<float>(static_cast<int16_t>(command.value)) / kOne;
        const float move = static_cast<float>(command.value) * unitSize;
        bool flips = true;

        switch (command.operation)
        {
        case Op::None:
            break;

        case Op::Scale:
            for (Vec3& axis : axes)
            {
                axis = scaled(axis, value);
            }

            break;

        case Op::MirroredOnly:
            flips = out.mirrored;
            break;

        case Op::MoveX:
            out.origin = add(out.origin, scaled(axes[0], move));
            break;

        case Op::MoveY:
            out.origin = add(out.origin, scaled(axes[1], move));
            break;

        case Op::MoveZ:
            out.origin = add(out.origin, scaled(axes[2], move));
            break;

        case Op::Roll:
            turn(1, 2, command.value);
            break;

        case Op::RollQuarter:
            turn(1, 2, 0x1000);
            break;

        case Op::RollQuarterBack:
            turn(1, 2, -0x1000);
            break;

        case Op::Heading:
            turn(2, 0, command.value);
            break;

        case Op::HeadingQuarter:
            turn(2, 0, 0x1000);
            break;

        case Op::HeadingQuarterBack:
            turn(2, 0, -0x1000);
            break;

        case Op::Pitch:
            turn(0, 1, command.value);
            break;

        case Op::PitchQuarter:
            turn(0, 1, 0x1000);
            break;

        case Op::PitchQuarterBack:
            turn(0, 1, -0x1000);
            break;

        case Op::ScaleX:
            axes[0] = scaled(axes[0], value);
            break;

        case Op::ScaleY:
            axes[1] = scaled(axes[1], value);
            break;

        case Op::ScaleZ:
            axes[2] = scaled(axes[2], value);
            break;
        }

        if (flips && command.flip2)
        {
            axes[2] = negated(axes[2]);
            out.mirrored = !out.mirrored;
        }

        if (flips && command.flip0)
        {
            axes[0] = negated(axes[0]);
            out.mirrored = !out.mirrored;
        }

        if (flips && command.flip1)
        {
            axes[1] = negated(axes[1]);
            out.mirrored = !out.mirrored;
        }
    }

    colours = commands.colours();

    return true;
}

} // namespace reborn::render::modern
