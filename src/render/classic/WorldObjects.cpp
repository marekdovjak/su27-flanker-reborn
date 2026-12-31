// The world's objects (.claude/docs/render-classic.md "The objects"): the object list's objects (SimObject_draw) and
// the cells' objects (CellObjects_draw) as draw items, a model's item drawn (ModelItem_draw) with its model
// (DrawModel), its parts' tree (DrawModelParts) and the shading of its colours (Shading.h). Every routine computes as
// the original's does, through core's x86 layer.
#include "render/classic/WorldDraw.h"

#include "render/classic/Shading.h"
#include "scene/ModelParts.h"

#include "core/FixedMath.h"
#include "core/X86.h"
#include "sim/SimObject.h"

namespace reborn::render::classic
{

namespace x86 = core::x86;
namespace fixed = core::fixed;
using core::fixed::Vector3i;

namespace
{
constexpr uint16_t kFlagDay = 0x1; // the camera's flag: the shadows drawn
constexpr uint16_t kFlagRadarMap = 0x4000;

// The model draw flags (the original's global).
constexpr uint32_t kDrawObjectModel = 0x1; // the object's own model: half its size kept, its shadow drawn
constexpr uint32_t kDrawInside = 0x2;      // inside a part or the shadow
constexpr uint32_t kDrawMirrored = 0x10;   // toggled by every axis a part's command flips

// An object kind's flags the drawing reads.
constexpr uint16_t kKindFlat = 0x40;
constexpr uint16_t kKindCrater = 0x80;
constexpr uint16_t kKindOnGround = 0x800;
constexpr int32_t kDepthFlat = 0x7F9A;
constexpr int32_t kDepthCrater = 0x7FFA;

// What the makers ask of the pool, the far objects' colour and glyph, the light points' symbols.
constexpr uint32_t kAskModel = 0x12A;
constexpr uint32_t kAskGlyph = 0xD;
constexpr uint32_t kAskPixel = 9;
constexpr uint8_t kFarColour = 8;
constexpr size_t kFarGlyph = 4;   // the dots' fifth symbol
constexpr size_t kLightSmall = 0; // the first: 1 x 1
constexpr size_t kLightMiddle = data::kTerrainPointSymbol;
constexpr int32_t kNearKinds = 20000; // a kind drawn nearer than this is a dot beyond half of it (aircraft only)
constexpr int32_t kKindsWithShape = 0x16B;

// A model's level of detail when the model has no levels.
constexpr uint8_t kLevelDetail = data::kModelLevelDetail;
constexpr uint8_t kLevelLines = data::kModelLevelLines;
constexpr uint8_t kLevelLit = data::kModelLevelLit;

int16_t low16(int32_t value)
{
    return static_cast<int16_t>(value);
}

Vector3s negated(const Vector3s& v)
{
    return {x86::neg(v.x), x86::neg(v.y), x86::neg(v.z)};
}
} // namespace

// ---- the colour slots (scene's ModelColours) ----

void WorldDraw::reportReads(const scene::SlotReads& reads)
{
    for (uint32_t i = 0; i < reads.pastColours; ++i)
    {
        report(WorldAnomaly::ModelData, "a model's colour slot past its table");
    }

    for (uint32_t i = 0; i < reads.pastScene; ++i)
    {
        report(WorldAnomaly::ModelData, "a scene's slot past the table");
    }
}

int32_t WorldDraw::colourWord(const ColourSlots& colours, int32_t index)
{
    scene::SlotReads reads;
    const int32_t word = scene::readSlot(false, index, colours, slots_, drawSeed_, reads);

    reportReads(reads);

    return word;
}

int32_t WorldDraw::sceneSlot(int32_t index)
{
    scene::SlotReads reads;
    const int32_t word = scene::readSlot(true, index, ColourSlots{}, slots_, drawSeed_, reads);

    reportReads(reads);

    return word;
}

uint16_t WorldDraw::resolveColour(uint16_t colour, const ColourSlots& colours)
{
    scene::SlotReads reads;
    const uint16_t word = scene::resolveColour(colour, colours, slots_, drawSeed_, reads);

    reportReads(reads);

    return word;
}

// ---- the shading ----

// The shading (Shading.h), its fill solid.
void WorldDraw::shadeFlat(uint16_t colour)
{
    Rasteriser& raster = painter_->rasteriser();

    raster.setFillMode(0);
    raster.setColour(flatColour(tables_, colour, camera_.ambient, kColourBase));
}

void WorldDraw::shadeLit(const Vector3s& normal, uint16_t colour)
{
    Rasteriser& raster = painter_->rasteriser();

    raster.setFillMode(0);
    raster.setColour(litColour(tables_, colour, normal, camera_.current->pose.axes, camera_.sunDirCamera,
                               camera_.sunLight, camera_.ambient, kColourBase));
}

// ---- the cloud layer ----

// CloudLayer_draw: the layer's clouds in the camera's square of the world and the eight around it, each an object of
// its kind.
void WorldDraw::drawClouds()
{
    if (!view_->cloudLayer)
    {
        return;
    }

    for (int32_t right = -scene::kCloudRing; right <= scene::kCloudRing; ++right)
    {
        for (int32_t ahead = -scene::kCloudRing; ahead <= scene::kCloudRing; ++ahead)
        {
            for (const scene::DrawnCloud& cloud : view_->clouds)
            {
                drawObject(scene::cloudObject(cloud, camera_.pose.position, right, ahead));
            }
        }
    }
}

// ---- the object list's objects ----

void WorldDraw::drawObjects(bool afterGround)
{
    if (models_ == nullptr)
    {
        return;
    }

    for (const scene::DrawnObject& object : view_->objects)
    {
        if ((object.flags & sim::kObjectOnGround) != 0 || object.afterGround != afterGround)
        {
            continue;
        }

        drawObject(object);
    }
}

// SimObject_draw: nothing for a kind without a model, beyond its draw distance or out of view; a kind drawn nearer
// than 20,000 is beyond half of it a dot (a pixel beyond three quarters, else a glyph), an aircraft or a guided body
// only; else the model in the drawn pose, with the object's state words.
void WorldDraw::drawObject(const scene::DrawnObject& object)
{
    if (models_ == nullptr)
    {
        return;
    }

    if (object.trail >= 0)
    {
        if (static_cast<size_t>(object.trail) < view_->trails.size())
        {
            drawTrail(view_->trails[static_cast<size_t>(object.trail)]);
        }

        return;
    }

    if (object.plume >= 0)
    {
        if (static_cast<size_t>(object.plume) < view_->plumes.size())
        {
            drawPlume(view_->plumes[static_cast<size_t>(object.plume)]);
        }

        return;
    }

    Camera& c = camera_;
    const uint32_t kind = view_->hiddenId != 0 && object.id == view_->hiddenId ? 0 : object.kind;
    const data::ModelShape* shape = models_->shape(kind);

    if (shape == nullptr)
    {
        return;
    }

    const data::ObjectKind& type = models_->kinds[kind & 0x1FF];
    const int32_t distance = c.distanceTo(object.drawn.position);

    if (type.drawDistance < distance)
    {
        return;
    }

    Vector3i at = fixed::toOuter(c.current->pose, object.drawn.position);

    at = {fixed::mulShift14Wide(at.x, c.scale.x), fixed::mulShift14Wide(at.y, c.scale.y),
          fixed::mulShift14Wide(at.z, c.scale.z)};

    const int32_t clip = sphereInView(at.x, at.y, at.z, x86::shl(int32_t{type.radius}, 5), c.scale.z);

    if (clip < 0)
    {
        return;
    }

    if (type.drawDistance < kNearKinds && x86::sar(int32_t{type.drawDistance}, 1) < distance)
    {
        if (!object.farMark)
        {
            return;
        }

        const int32_t across = x86::sar(at.z, 5);
        const auto x = x86::idiv(int64_t{x86::mul(int32_t{c.halfWidth}, x86::sar(at.x, 5))}, across);
        const auto y = x86::idiv(int64_t{x86::mul(int32_t{c.halfHeight}, x86::sar(at.y, 5))}, across);

        if (x.faulted() || y.faulted())
        {
            report(WorldAnomaly::ObjectFault, "an object's dot: a division fault (the object left out)");
            return;
        }

        Item item;

        item.x = low16(x.quotient);
        item.y = low16(y.quotient);
        item.colour = kFarColour;

        if (x86::mul(x86::sar(int32_t{type.drawDistance}, 2), int32_t{3}) < distance)
        {
            if (!list_.allocate(kAskPixel))
            {
                return;
            }

            item.kind = DrawItemKind::Pixel;
        }
        else
        {
            if (!list_.allocate(kAskGlyph))
            {
                return;
            }

            item.kind = DrawItemKind::Glyph;
        }

        add(item, drawItemBytes(item.kind), distance, {});

        return;
    }

    if (!list_.allocate(kAskModel) || modelItemCount_ >= modelItems_.size())
    {
        return;
    }

    ModelItem& model = modelItems_[modelItemCount_];

    model = ModelItem{};
    model.kind = kind;
    model.clip = low16(clip);

    const int16_t near = x86::sub(low16(distance), low16(x86::sar(distance, 2)));

    model.lodDistance = low16(x86::shl(int32_t{near}, tables_.modelLodShift & 0x1F));
    model.pose = fixed::compose(c.current->pose, object.drawn);

    // The object's drawState: its state words, and an AI aircraft's model turned by its sideslip and angle of attack.
    if (object.modelTurned && models_->trig != nullptr)
    {
        fixed::turnHeading(models_->trig->tables(), model.pose.axes, int32_t{object.turnHeading});
        fixed::turnPitch(models_->trig->tables(), model.pose.axes, int32_t{object.turnPitch});
    }

    // An effect made with a scale: the composed axes times it.
    if (object.modelScale != 0)
    {
        for (Vector3s& axis : model.pose.axes.axis)
        {
            axis = {low16(fixed::mulShift14(int32_t{axis.x}, int32_t{object.modelScale})),
                    low16(fixed::mulShift14(int32_t{axis.y}, int32_t{object.modelScale})),
                    low16(fixed::mulShift14(int32_t{axis.z}, int32_t{object.modelScale}))};
        }
    }

    // The player's drawState in a mirror: its model's pose as that mirror's first drawing of it left it.
    if (view_->kept != nullptr && view_->poseKept != nullptr && object.id == view_->keptId)
    {
        if (*view_->poseKept)
        {
            model.pose = *view_->kept;
        }
        else
        {
            *view_->kept = model.pose;
            *view_->poseKept = true;
        }
    }

    model.stateCount = object.stateCount;

    for (size_t i = 0; i < object.states.size() && i < object.stateCount; ++i)
    {
        model.states[2 * i] = static_cast<uint8_t>(object.states[i]);
        model.states[2 * i + 1] = static_cast<uint8_t>(static_cast<uint16_t>(object.states[i]) >> 8);
    }

    Item item;

    item.kind = DrawItemKind::Model;
    item.first = static_cast<uint32_t>(modelItemCount_);

    if (add(item, drawItemBytes(DrawItemKind::Model, model.stateCount), distance, {}))
    {
        ++modelItemCount_;
    }
}

// ---- the cells' objects ----

// CellObjects_draw: each kept object whose kind has a model, within its draw distance and in view: its model while
// its radius is at least 1/128 of the distance (the camera's axes turned by its heading, at its place), farther a
// glyph and farthest a pixel; the flat kinds and the craters at their fixed depths. A cell the flight changed (the
// mission's ground objects, hits, craters) is drawn from the flight's list, each entry with a unit's state words.
void WorldDraw::drawCellObjects(const data::MapCell& cell, const scene::DrawnCell* changed)
{
    if (models_ == nullptr)
    {
        return;
    }

    if (changed != nullptr)
    {
        for (uint32_t i = 0; i < changed->count; ++i)
        {
            const size_t index = size_t{changed->first} + i;

            if (index >= view_->cellEntries.size())
            {
                return;
            }

            const scene::DrawnCellEntry& entry = view_->cellEntries[index];
            std::span<const int16_t> states{};

            if (entry.stateCount != 0 && size_t{entry.firstState} + entry.stateCount <= view_->unitWords.size())
            {
                states = view_->unitWords.subspan(entry.firstState, entry.stateCount);
            }

            if (!drawCellObject(entry.z, entry.x, entry.y, entry.kind, entry.heading, states))
            {
                return;
            }
        }

        return;
    }

    if (!cell.hasObjects)
    {
        return;
    }

    const data::CellObjectList list = cell.objectList();

    for (int32_t i = 0; i < list.count(); ++i)
    {
        const data::CellObjectRecord entry = list.entry(i);

        if (!data::cellObjectKept(entry, models_->kinds, view_->objectDetail))
        {
            continue;
        }

        if (!drawCellObject(entry.z, entry.x, entry.y, entry.kind, entry.heading, {}))
        {
            return;
        }
    }
}

// One object of a cell (CellObjects_draw's loop): false when the rest of the cell is left out (the pool full when a
// model is due, a dot's division fault).
bool WorldDraw::drawCellObject(int16_t z, int16_t x, int16_t y, uint16_t entryKind, int16_t heading,
                               std::span<const int16_t> states)
{
    Camera& c = camera_;
    const Transform& view = *c.current;
    const int16_t radiusShift = static_cast<int16_t>(5 - view.unit);
    const uint16_t kindMask =
        (static_cast<uint16_t>(c.flags) & kFlagRadarMap) != 0 ? static_cast<uint16_t>(~kKindOnGround) : uint16_t{0};
    const uint32_t kind = entryKind & 0x1FF;
    const data::ObjectKind& type = models_->kinds[kind];

    if (models_->shape(kind) == nullptr || (kindMask != 0 && (kindMask & type.flags) == 0))
    {
        return true;
    }

    const Vector3s at = {z, x, y};
    const int16_t distance = low16(view.distanceTo(at));

    if (distance > type.drawDistance)
    {
        return true;
    }

    int16_t radius = type.radius;

    if (radiusShift > 0)
    {
        radius = low16(x86::shl(int32_t{radius}, radiusShift));
    }
    else if (radiusShift < 0)
    {
        radius = low16(x86::sar(int32_t{radius}, -radiusShift));
    }

    Vector3s screen{};
    const int16_t clip = low16(c.sphereInView(screen, at, radius));

    if (clip < 0)
    {
        return true;
    }

    Item item;
    int16_t stateCount = 0;

    if (type.radius >= low16(x86::sar(int32_t{distance}, 7)))
    {
        if (!list_.allocate(kAskModel) || modelItemCount_ >= modelItems_.size())
        {
            return false; // the pool is full: the rest of the cell is not drawn
        }

        ModelItem& model = modelItems_[modelItemCount_];

        model = ModelItem{};
        model.kind = kind;
        model.clip = clip;
        model.lodDistance = low16(x86::shl(int32_t{distance}, tables_.modelLodShift & 0x1F));

        // The model's axes: the camera's, in the map's z, x, y order (its axes 1, 2, 0).
        model.pose.axes = {{view.pose.axes.axis[1], view.pose.axes.axis[2], view.pose.axes.axis[0]}};

        const Vector3i offset = {x86::shl(int32_t{z}, 3), x86::shl(int32_t{x}, 3), x86::shl(int32_t{y}, 3)};

        model.pose.position = fixed::toOuter(view.pose, offset);

        if (heading != 0)
        {
            fixed::turnHeading(models_->trig->tables(), model.pose.axes, x86::neg(int32_t{heading}));
        }

        // A unit's state words (its drawState), at most the item's room.
        const size_t room = model.states.size() / 2;
        const size_t words = states.size() < room ? states.size() : room;

        for (size_t i = 0; i < words; ++i)
        {
            model.states[2 * i] = static_cast<uint8_t>(states[i]);
            model.states[2 * i + 1] = static_cast<uint8_t>(static_cast<uint16_t>(states[i]) >> 8);
        }

        model.stateCount = static_cast<int16_t>(words);
        stateCount = model.stateCount;
        item.kind = DrawItemKind::Model;
        item.first = static_cast<uint32_t>(modelItemCount_);
    }
    else
    {
        const auto px = x86::idiv(int64_t{x86::mul(int32_t{c.halfWidth}, int32_t{screen.x})}, int32_t{screen.z});
        const auto py = x86::idiv(int64_t{x86::mul(int32_t{c.halfHeight}, int32_t{screen.y})}, int32_t{screen.z});

        if (px.faulted() || py.faulted())
        {
            report(WorldAnomaly::ObjectFault, "a cell's object's dot: a division fault (the rest of the cell)");
            return false;
        }

        item.x = low16(px.quotient);
        item.y = low16(py.quotient);
        item.colour = kFarColour;

        if (low16(x86::sar(int32_t{distance}, 8)) > type.drawDistance)
        {
            item.kind = DrawItemKind::Pixel;

            if (!list_.allocate(kAskPixel))
            {
                return true;
            }
        }
        else
        {
            item.kind = DrawItemKind::Glyph;

            if (!list_.allocate(kAskGlyph))
            {
                return true;
            }
        }
    }

    int32_t depth = distance;

    if ((type.flags & (kKindFlat | kKindCrater)) != 0)
    {
        depth = (type.flags & kKindFlat) != 0 ? kDepthFlat : kDepthCrater;
    }

    if (add(item, drawItemBytes(item.kind, stateCount), depth, {}) && item.kind == DrawItemKind::Model)
    {
        ++modelItemCount_;
    }

    return true;
}

// ---- a model's item ----

// A model's item takes `0x2A + 2 × words` bytes of the pool and the next item taken starts right after it, so a model
// that reads past its state words reads that item (the pool's bytes are not cleared). Its first four bytes (the item's
// kind of drawing, an address of the original's) are left 0 here; then a model's item gives its kind, its sphere test,
// its distance, its pose (the three axes' shorts, then the position's three 32-bit values) and its state words' count
// and words; the ground's dots their count and each dot's symbol, x and y. Any other item's bytes, the dots' slots past
// their count and the last item's tail (what an earlier picture left) are left 0.
void WorldDraw::writePoolTails()
{
    const auto item = [&](int32_t number) -> const Item& { return items_[static_cast<size_t>(number)]; };

    for (int32_t n = 0; n + 1 < list_.count(); ++n)
    {
        if (item(n).kind != DrawItemKind::Model)
        {
            continue;
        }

        ModelItem& model = modelItems_[item(n).first];
        const Item& after = item(n + 1);
        std::array<int16_t, 128> words{};
        size_t count = 2; // the item's own first four bytes: not known here

        const auto put = [&](int32_t value)
        {
            if (count < words.size())
            {
                words[count++] = static_cast<int16_t>(value);
            }
        };

        if (after.kind == DrawItemKind::Model)
        {
            const ModelItem& next = modelItems_[after.first];

            put(static_cast<int32_t>(next.kind));
            put(next.clip);
            put(next.lodDistance);

            for (const Vector3s& axis : next.pose.axes.axis)
            {
                put(axis.x);
                put(axis.y);
                put(axis.z);
            }

            for (const int32_t value : {next.pose.position.x, next.pose.position.y, next.pose.position.z})
            {
                put(value & 0xFFFF);
                put(static_cast<int32_t>(static_cast<uint32_t>(value) >> 16));
            }

            put(next.stateCount);

            for (int16_t i = 0; i < next.stateCount; ++i)
            {
                put(static_cast<int16_t>(next.states[2 * static_cast<size_t>(i)] |
                                         next.states[2 * static_cast<size_t>(i) + 1] << 8));
            }
        }
        else if (after.kind == DrawItemKind::Dots)
        {
            put(after.count);

            for (size_t i = 0; i < 3 * static_cast<size_t>(after.count); ++i)
            {
                put(arena_[after.first + i]);
            }
        }
        else
        {
            continue;
        }

        for (size_t i = 0; i < count && static_cast<size_t>(model.stateCount) + i < model.states.size() / 2; ++i)
        {
            const size_t at = 2 * (static_cast<size_t>(model.stateCount) + i);

            model.states[at] = static_cast<uint8_t>(words[i]);
            model.states[at + 1] = static_cast<uint8_t>(static_cast<uint16_t>(words[i]) >> 8);
        }
    }
}

// ModelItem_draw: a transform of the item's pose linked and prepared, the item's sphere test and distance, the model
// of its kind drawn with its state words as its colours (none: its own). A division fault leaves the rest of it.
void WorldDraw::drawModelItem(const ModelItem& item, Painter& painter)
{
    painter_ = &painter;

    const data::ModelShape* shape = models_ != nullptr ? models_->shape(item.kind) : nullptr;

    if (shape == nullptr)
    {
        return;
    }

    Transform transform;

    transform.link(camera_);
    transform.pose = item.pose;
    transform.prepare(0);
    drawFlags_ = kDrawObjectModel;
    itemKind_ = item.kind;
    modelDistance_ = static_cast<uint16_t>(item.lodDistance);
    transform.clip = item.clip;
    modelFault_ = false;
    depth_ = 0;

    ColourSlots states;

    states.bytes = std::span<const uint8_t>(item.states.data(), item.states.size());
    drawModel(*shape, item.stateCount == 0 ? nullptr : &states, 1);

    if (modelFault_)
    {
        report(WorldAnomaly::ModelFault, "a division fault inside a model: the rest of its item left out");
    }

    transform.unlink();
}

// A face's corners through the vertices the last vertex function made at this depth: clipped (or copied, projected);
// false with nothing made, and a division fault ends the item.
bool WorldDraw::facePoints(const Transform& transform, const data::ModelFace& face, int32_t count, int32_t closed,
                           int16_t& made)
{
    made = 0;

    const ModelBuffer& buffer = modelBuffers_[static_cast<size_t>(depth_)];

    if (count < 0)
    {
        count = 0;
    }

    if (static_cast<size_t>(count) > indices_.size())
    {
        report(WorldAnomaly::ModelData, "a model's face of more corners than this code holds");
        return false;
    }

    for (int32_t i = 0; i < count; ++i)
    {
        const uint16_t index = face.corner(i);

        if (index >= buffer.made)
        {
            report(WorldAnomaly::ModelData, "a model's face names a vertex its level does not make");
            return false;
        }

        indices_[static_cast<size_t>(i)] = index;
    }

    const size_t vertices = static_cast<size_t>(buffer.made);
    const ClipResult result = transform.polygonFromVertices(
        clip_, std::span<const ClipCorner>(buffer.corners.data(), vertices),
        std::span<const ScreenPoint>(buffer.points.data(), vertices),
        std::span<const uint16_t>(indices_.data(), static_cast<size_t>(count)), closed != 0);

    switch (result.status)
    {
    case ClipStatus::Done:
        made = result.count;
        return made > 0;
    case ClipStatus::DivisionFault:
        modelFault_ = true;
        return false;
    default:
        report(WorldAnomaly::ClipDropped, "a model's polygon dropped where the original's clipper fails");
        return false;
    }
}

// DrawModel: the model through the camera's current transform: its shadow (an object's own model, by day, within the
// shadow's distance), its level of detail by the distance, its vertices, the faces of the side the eye is most in
// front of (or all), each by its kind.
void WorldDraw::drawModel(const data::ModelShape& shape, const ColourSlots* colours, int32_t lod)
{
    if (depth_ + 1 >= kModelDepth)
    {
        report(WorldAnomaly::ModelData, "a model nested deeper than this code follows");
        return;
    }

    ++depth_;

    struct DepthGuard
    {
        int32_t& depth;

        ~DepthGuard()
        {
            --depth;
        }
    } guard{depth_};

    Camera& c = camera_;
    Transform& current = *c.current;
    Rasteriser& raster = painter_->rasteriser();
    ModelBuffer& buffer = modelBuffers_[static_cast<size_t>(depth_)];
    const data::ModelHeadRecord& head = shape.head();
    const uint16_t savedFlags = static_cast<uint16_t>(drawFlags_);

    if (drawFlags_ == kDrawObjectModel)
    {
        halfSize_ = static_cast<uint32_t>(head.size >> 1);
    }

    ColourSlots own;

    if (colours == nullptr)
    {
        if (head.colours == 0)
        {
            own.bytes = std::span<const uint8_t>(defaultColours_.data(), defaultColours_.size());
        }
        else
        {
            const std::span<const uint8_t> table = shape.bytesFrom(head.colours);

            own.bytes = table.size() >= 2 ? table.subspan(2) : std::span<const uint8_t>();
        }

        colours = &own;
    }

    const int16_t shift = head.shift;

    // The vertices of a vertex count through a transform into this depth's buffer.
    const auto makeVertices = [&](const Transform& through, int32_t count) -> bool
    {
        if (count < 0)
        {
            count = 0;
        }

        if (static_cast<size_t>(count) > kModelVertices || count > shape.vertexCount())
        {
            report(WorldAnomaly::ModelData, "a model of more vertices than the original's buffer");
            buffer.made = 0;

            return false;
        }

        for (int32_t i = 0; i < count; ++i)
        {
            const data::ModelVertexRecord v = shape.vertex(i);

            modelSource_[static_cast<size_t>(i)] = {v.x, v.y, v.z};
        }

        const std::span<const Vector3s> source(modelSource_.data(), static_cast<size_t>(count));

        buffer.made = count;

        if (through.projected)
        {
            if (through.points(std::span<ScreenPoint>(buffer.points.data(), static_cast<size_t>(count)), source) !=
                x86::DivisionFault::None)
            {
                modelFault_ = true;
                return false;
            }
        }
        else
        {
            (void)through.corners(std::span<ClipCorner>(buffer.corners.data(), static_cast<size_t>(count)), source);
        }

        return true;
    };

    // The shadow: the shadow's faces through the camera's flattened pose, black in the shadow's pattern.
    if (shape.hasShadow() && (drawFlags_ & (kDrawObjectModel | kDrawInside)) != 0 &&
        (static_cast<uint16_t>(c.flags) & kFlagDay) != 0)
    {
        const data::ModelShadowHead shadowHead = shape.shadow();

        if (shadowHead.distance >= modelDistance_)
        {
            Transform shadow;

            shadow.pose = fixed::compose(c.flattened, current.pose);
            shadow.link(c);
            shadow.clip = -1;
            shadow.prepare(static_cast<uint8_t>(shift));

            if (makeVertices(shadow, shadowHead.vertexCount))
            {
                raster.setColour(kColourBase);
                raster.setFillMode(smooth_ ? 6 : 2); // the smooth driver's stipple; its fallback fills 6 solid
                painter_->setPattern(tables_.fillPatterns[data::kShadowPattern].data());

                const data::ModelFaceList faces = shape.shadowFaces();

                for (int32_t i = 0; i < static_cast<int16_t>(shadowHead.faceCount) && !modelFault_; ++i)
                {
                    const data::ModelFace face = shape.face(faces.face(i));

                    switch (face.kind())
                    {
                    case data::ModelFaceKind::Polygon:
                    case data::ModelFaceKind::Patterned:
                    case data::ModelFaceKind::Detail:
                    {
                        int16_t made = 0;

                        if (facePoints(shadow, face, face.cornerCount(), 1, made))
                        {
                            for (int16_t p = 0; p < made; ++p)
                            {
                                drawCorners_[static_cast<size_t>(p)] =
                                    Corner{clip_[static_cast<size_t>(p)].x, clip_[static_cast<size_t>(p)].y};
                            }

                            painter_->polygon(made,
                                              std::span<const Corner>(drawCorners_.data(), static_cast<size_t>(made)));
                        }

                        break;
                    }

                    case data::ModelFaceKind::PartModel:
                    case data::ModelFaceKind::PartKind:
                    case data::ModelFaceKind::PartSlotKind:
                        drawFlags_ |= kDrawInside;

                        if (face.part().reference != 0)
                        {
                            drawParts(shape, face, *colours);
                        }

                        drawFlags_ = savedFlags;
                        break;

                    default:
                        break;
                    }
                }
            }

            shadow.unlink();

            if (modelFault_)
            {
                return;
            }
        }

        if ((drawFlags_ & kDrawInside) != 0)
        {
            return;
        }
    }

    raster.setBitmapMode(0);
    raster.setFillMode(0);
    current.prepare(static_cast<uint8_t>(shift));

    if (current.clip == 0)
    {
        // Near enough to need no clipping: projected to pixels when beyond one and a half sizes.
        const int32_t size = head.size;
        const int16_t limit = low16(x86::sar(x86::add(size >> 1, size), (int32_t{shift} + c.distanceShift) & 0x1F));

        if (static_cast<uint32_t>(current.distanceTo(Vector3s{0, 0, 0})) >
            static_cast<uint32_t>(static_cast<int32_t>(limit)))
        {
            current.projectToPixels();
        }
    }

    // The level of detail: the last of the leading levels whose distance is above the object's.
    uint8_t levelFlags = 0;
    uint16_t faceCount = 0;
    uint16_t vertexCount = 0;

    if (head.levels == 0)
    {
        if (levelFunction_ != nullptr && savedFlags == kDrawObjectModel)
        {
            levelFunction_(levelContext_, ModelLevelChoice{itemKind_, 0, modelDistance_});
        }

        levelFlags = kLevelLines | kLevelLit;
        faceCount = head.faces == 0 ? uint16_t{0} : shape.faceCount();
        vertexCount = head.vertices == 0 ? uint16_t{0} : shape.vertexCount();
    }
    else
    {
        const int32_t levels = shape.levelCount();

        if (levels > 0)
        {
            int32_t n = 0;

            while (levels > n && shape.level(n).distance > modelDistance_)
            {
                ++n;
            }

            int32_t chosen = 0;

            if (n > 0)
            {
                chosen = n - 1;
            }
            else if (lod == 0)
            {
                return;
            }

            if (levelFunction_ != nullptr && savedFlags == kDrawObjectModel)
            {
                levelFunction_(levelContext_, ModelLevelChoice{itemKind_, chosen, modelDistance_});
            }

            const data::ModelLevelRecord level = shape.level(chosen);

            levelFlags = level.flags;
            faceCount = level.faceCount;
            vertexCount = level.vertexCount;
        }
    }

    buffer.made = 0;

    if (head.vertices != 0 && static_cast<int16_t>(vertexCount) > 0 &&
        !makeVertices(current, static_cast<int16_t>(vertexCount)))
    {
        return;
    }

    // The side the eye is most in front of chooses the faces.
    int16_t best = 0;
    uint16_t drawCount = faceCount;
    data::ModelFaceList sideFaces;

    if (head.sides != 0 && shape.sideCount() != 0)
    {
        for (int32_t i = 0; i < static_cast<int16_t>(shape.sideCount()); ++i)
        {
            const data::ModelSideRecord side = shape.side(i);
            const int16_t dot = low16(fixed::dot14(current.eye, {side.normal[0], side.normal[1], side.normal[2]}));

            if (dot > best)
            {
                sideFaces = shape.sideFaces(i);
                best = dot;
            }
        }

        if (best == 0)
        {
            return;
        }

        drawCount = sideFaces.count();
    }

    drawFlags_ &= ~kDrawObjectModel;

    const auto points = [this](int16_t made)
    {
        for (int16_t i = 0; i < made; ++i)
        {
            const ScreenPoint& at = clip_[static_cast<size_t>(i)];

            drawCorners_[static_cast<size_t>(i)] = Corner{at.x, at.y};
        }

        return std::span<const Corner>(drawCorners_.data(), static_cast<size_t>(made));
    };

    const auto resolve = [&](uint16_t colour) -> uint16_t { return resolveColour(colour, *colours); };

    for (int32_t k = 0; k < static_cast<int16_t>(drawCount) && !modelFault_; ++k)
    {
        int32_t number = k;

        if (best != 0)
        {
            number = sideFaces.face(k);

            if (static_cast<int16_t>(faceCount) <= static_cast<int16_t>(number))
            {
                continue;
            }
        }

        if (number < 0 || number >= shape.faceCount())
        {
            report(WorldAnomaly::ModelData, "a model's face number past its faces");
            continue;
        }

        const data::ModelFace face = shape.face(number);
        int16_t made = 0;

        switch (face.kind())
        {
        case data::ModelFaceKind::Line:
        case data::ModelFaceKind::Loop:
            if ((levelFlags & kLevelLines) != 0)
            {
                const int32_t closed = face.kind() == data::ModelFaceKind::Loop ? 1 : 0;

                if (facePoints(current, face, face.cornerCount(), closed, made))
                {
                    shadeFlat(resolve(face.line().colour));
                    painter_->polyline(made, points(made), closed);
                }
            }

            break;

        case data::ModelFaceKind::Detail:
            if ((levelFlags & kLevelDetail) == 0)
            {
                break;
            }

            [[fallthrough]];

        case data::ModelFaceKind::Polygon:
        {
            if (smooth_)
            {
                drawPolygonSmooth(shape, face, *colours, levelFlags);
                break;
            }

            const data::ModelPolygonRecord polygon = face.polygon();
            const uint16_t first = face.cornerCount() > 0 ? face.corner(0) : uint16_t{0};

            if (first >= shape.vertexCount())
            {
                report(WorldAnomaly::ModelData, "a model's face's first corner past its vertices");
                break;
            }

            const data::ModelVertexRecord v = shape.vertex(first);
            const Vector3s normal = {polygon.normal[0], polygon.normal[1], polygon.normal[2]};
            const int16_t facing = low16(current.facing({v.x, v.y, v.z}, normal));
            uint16_t word = facing < 0 ? polygon.backColour : polygon.colour;

            if (word == data::kModelColourNone)
            {
                break;
            }

            word = resolve(word);

            if (scene::colourLit(word, levelFlags))
            {
                shadeLit(facing < 0 ? negated(normal) : normal, word);
            }
            else
            {
                shadeFlat(word);
            }

            if (facePoints(current, face, face.cornerCount(), 1, made))
            {
                painter_->polygon(made, points(made));
            }

            break;
        }

        case data::ModelFaceKind::Patterned:
        {
            if (!facePoints(current, face, face.cornerCount(), 1, made))
            {
                break;
            }

            const data::ModelPatternedRecord patterned = face.patterned();
            const uint16_t colour = resolve(patterned.colour);

            if (colour != data::kModelColourNone)
            {
                shadeFlat(colour);

                if (patterned.pattern >= tables_.fillPatterns.size())
                {
                    report(WorldAnomaly::ModelData, "a model's pattern past the fill patterns");
                    painter_->setPattern(tables_.fillPatterns[0].data());
                }
                else
                {
                    painter_->setPattern(tables_.fillPatterns[patterned.pattern].data());
                }

                if (static_cast<int16_t>(patterned.secondColour) == -1)
                {
                    raster.setFillMode(2);
                }
                else
                {
                    const int16_t second = static_cast<int16_t>(resolve(patterned.secondColour));

                    if (int32_t{colour} == second)
                    {
                        raster.setFillMode(0);
                    }
                    else
                    {
                        const uint8_t firstColour = raster.colour();

                        shadeFlat(static_cast<uint16_t>(second));
                        raster.setColour2(raster.colour());
                        raster.setColour(firstColour);
                        raster.setFillMode(1);
                    }
                }

                painter_->polygon(made, points(made));
            }

            if (static_cast<int16_t>(patterned.outlineColour) != -1 && (levelFlags & kLevelLines) != 0)
            {
                shadeFlat(resolve(patterned.outlineColour));
                painter_->polyline(made, points(made), 1);
            }

            break;
        }

        case data::ModelFaceKind::Lights:
            if ((sceneSlot(0) & 1) != 0 && facePoints(current, face, face.cornerCount(), 2, made))
            {
                const uint16_t light = face.line().colour;
                const uint16_t word =
                    (light & data::kModelColourIndexed) == 0 ? static_cast<uint16_t>(light | 0x10) : resolve(light);
                const uint8_t ramp = tables_.colourRamps[word & 0x1F];

                raster.setColour(static_cast<uint8_t>(kColourBase + ramp));

                if (halfSize_ < modelDistance_)
                {
                    painter_->markers(made, points(made), ramp);
                }
                else
                {
                    size_t symbol = kFarGlyph;

                    if ((halfSize_ >> 1) < modelDistance_)
                    {
                        symbol = kLightSmall;
                    }
                    else if ((halfSize_ >> 2) < modelDistance_)
                    {
                        symbol = kLightMiddle;
                    }

                    painter_->points(made, points(made), symbols_[symbol]);
                }
            }

            break;

        case data::ModelFaceKind::PartModel:
        case data::ModelFaceKind::PartKind:
        case data::ModelFaceKind::PartSlotKind:
            if (face.part().reference != 0)
            {
                drawParts(shape, face, *colours);
            }

            drawFlags_ = savedFlags & ~(kDrawObjectModel | kDrawInside);
            break;

        default:
            break;
        }
    }

    if (!modelFault_)
    {
        drawFlags_ = savedFlags;
    }
}

// DrawModel's polygon (kinds 2 and 4) under the smooth driver: one of 2 corners or fewer is not drawn; one whose last
// corner repeats the one before (ModelFace::smooth) is the polygon of the others, lit (bit 14 and the level's flag 4)
// a colour at each corner by its own normal (the vertex after its own, normalised; turned when the face turns away),
// flat when they all come out one (fill 0, the last shade's colour), else flat in its shade; another as the software
// draws it, through the driver's polygon.
void WorldDraw::drawPolygonSmooth(const data::ModelShape& shape, const data::ModelFace& face,
                                  const ColourSlots& colours, uint8_t levelFlags)
{
    const uint16_t cornerCount = face.cornerCount();

    if (cornerCount <= 2)
    {
        return;
    }

    Transform& current = *camera_.current;
    Rasteriser& raster = painter_->rasteriser();
    const data::ModelPolygonRecord polygon = face.polygon();
    const uint16_t first = face.corner(0);

    if (first >= shape.vertexCount())
    {
        report(WorldAnomaly::ModelData, "a model's face's first corner past its vertices");
        return;
    }

    const data::ModelVertexRecord v = shape.vertex(first);
    const Vector3s normal = {polygon.normal[0], polygon.normal[1], polygon.normal[2]};
    const int16_t facing = low16(current.facing({v.x, v.y, v.z}, normal));
    uint16_t word = facing < 0 ? polygon.backColour : polygon.colour;

    if (word == data::kModelColourNone)
    {
        return;
    }

    word = resolveColour(word, colours);

    const auto points = [this](int16_t made)
    {
        for (int16_t i = 0; i < made; ++i)
        {
            const ScreenPoint& at = clip_[static_cast<size_t>(i)];

            drawCorners_[static_cast<size_t>(i)] = Corner{at.x, at.y};
        }

        return std::span<const Corner>(drawCorners_.data(), static_cast<size_t>(made));
    };

    int16_t made = 0;

    if (!face.smooth())
    {
        if (scene::colourLit(word, levelFlags))
        {
            shadeLit(facing < 0 ? negated(normal) : normal, word);
        }
        else
        {
            shadeFlat(word);
        }

        if (facePoints(current, face, cornerCount, 1, made))
        {
            painter_->polygon(made, points(made));
        }

        return;
    }

    const int32_t corners = int32_t{cornerCount} - 1;

    if (!facePoints(current, face, corners, 1, made))
    {
        return;
    }

    if (!scene::colourLit(word, levelFlags))
    {
        shadeFlat(word);
        painter_->polygon(made, points(made));

        return;
    }

    std::array<uint8_t, kSmoothCorners>& shade = modelBuffers_[static_cast<size_t>(depth_)].cornerColours;

    if (static_cast<size_t>(corners) > shade.size())
    {
        report(WorldAnomaly::ModelData, "a smooth face of more corners than the original's room for their colours");
        return;
    }

    int32_t changes = 0;

    for (int32_t i = 0; i < corners; ++i)
    {
        const data::ModelVertexRecord n = shape.vertex(int32_t{face.corner(i)} + 1);
        Vector3s along = {n.x, n.y, n.z};

        fixed::normalize(along);
        shadeLit(facing < 0 ? negated(along) : along, word);
        shade[static_cast<size_t>(i)] = static_cast<uint8_t>(raster.colour() - kColourBase);

        if (i != 0 && shade[static_cast<size_t>(i) - 1] != shade[static_cast<size_t>(i)])
        {
            ++changes;
        }
    }

    if (changes == 0)
    {
        raster.setFillMode(0);
        painter_->polygon(made, points(made));

        return;
    }

    // The corners' colours as the face's corners before the clip; a clipped face of more corners reads on into what
    // the faces before left in the room (the original's slip).
    const size_t known = static_cast<size_t>(made) < shade.size() ? static_cast<size_t>(made) : shade.size();

    if (static_cast<size_t>(made) > shade.size())
    {
        report(WorldAnomaly::ModelData, "a smooth face clipped to more corners than the room for their colours");
    }

    painter_->smoothPolygon(made, points(made), std::span<const uint8_t>(shade.data(), known),
                            static_cast<size_t>(corners));
}

// DrawModelNested: an object kind's model inside another, at detail 1.
void WorldDraw::drawNested(const data::ModelShape& shape, const ColourSlots* colours)
{
    drawModel(shape, colours, 1);
}

// DrawModelParts: a part hidden by its visibility's slot bit, else under a transform of its own (the current one, its
// pivot moved in), its commands each taking a value and turning, moving or scaling the part's axes and flipping them,
// then its model: one at an offset in this one, an object kind's, or the kind a colour slot names.
void WorldDraw::drawParts(const data::ModelShape& shape, const data::ModelFace& face, ColourSlots colours)
{
    const data::ModelPartRecord part = face.part();

    {
        scene::SlotReads reads;
        const bool hidden = scene::partHidden(part, colours, slots_, drawSeed_, reads);

        reportReads(reads);

        if (hidden)
        {
            return;
        }
    }

    Transform transform;

    transform.beginFromCurrent(camera_);

    struct Unlink
    {
        Transform& t;

        ~Unlink()
        {
            t.unlink();
        }
    } unlink{transform};

    const int16_t shift = shape.head().shift;
    const uint8_t modelShift = static_cast<uint8_t>(shape.head().shift);
    Vector3i offset = {part.pivot[0], part.pivot[1], part.pivot[2]};

    if (shift != 0)
    {
        offset = {x86::shl(offset.x, modelShift), x86::shl(offset.y, modelShift), x86::shl(offset.z, modelShift)};
    }

    transform.pose.position = fixed::toOuter(transform.pose, offset);

    const auto& trig = models_->trig->tables();
    core::fixed::Axes& axes = transform.pose.axes;

    const auto scaleAxis = [](Vector3s& axis, int32_t value)
    {
        const int32_t k = static_cast<int16_t>(value);

        axis = {low16(x86::sar(x86::mul(k, int32_t{axis.x}), 14)), low16(x86::sar(x86::mul(k, int32_t{axis.y}), 14)),
                low16(x86::sar(x86::mul(k, int32_t{axis.z}), 14))};
    };

    const auto move = [&](Vector3i to) { transform.pose.position = fixed::toOuter(transform.pose, to); };

    // The commands decoded by scene's PartCommands, each composed here in 16 bits as the original's.
    scene::PartCommands commands(shape, face, colours, slots_, drawSeed_);
    using Op = scene::PartOperation;

    for (;;)
    {
        scene::PartCommand command;
        scene::SlotReads reads;
        const scene::PartStep step = commands.next(command, reads);

        reportReads(reads);

        if (step == scene::PartStep::End)
        {
            break;
        }

        if (step == scene::PartStep::Fault)
        {
            modelFault_ = true;
            return;
        }

        if (step == scene::PartStep::NotDrawn)
        {
            return;
        }

        const int32_t value = command.value;
        bool flips = true;

        switch (command.operation)
        {
        case Op::None:
            break;

        case Op::Scale:
            scaleAxis(axes.axis[0], value);
            scaleAxis(axes.axis[1], value);
            scaleAxis(axes.axis[2], value);
            break;

        case Op::MirroredOnly:
            flips = (drawFlags_ & kDrawMirrored) != 0;
            break;

        case Op::MoveX:
            move({x86::shl(value, modelShift & 0x1F), 0, 0});
            break;

        case Op::Roll:
            fixed::turnRoll(trig, axes, static_cast<int16_t>(value));
            break;

        case Op::RollQuarter:
            fixed::turnRoll(trig, axes, 0x1000);
            break;

        case Op::RollQuarterBack:
            fixed::turnRoll(trig, axes, -0x1000);
            break;

        case Op::ScaleX:
            scaleAxis(axes.axis[0], value);
            break;

        case Op::MoveY:
            move({0, x86::shl(value, modelShift & 0x1F), 0});
            break;

        case Op::Heading:
            fixed::turnHeading(trig, axes, static_cast<int16_t>(value));
            break;

        case Op::HeadingQuarter:
            fixed::turnHeading(trig, axes, 0x1000);
            break;

        case Op::HeadingQuarterBack:
            fixed::turnHeading(trig, axes, -0x1000);
            break;

        case Op::ScaleY:
            scaleAxis(axes.axis[1], value);
            break;

        case Op::MoveZ:
            move({0, 0, x86::shl(value, modelShift & 0x1F)});
            break;

        case Op::Pitch:
            fixed::turnPitch(trig, axes, static_cast<int16_t>(value));
            break;

        case Op::PitchQuarter:
            fixed::turnPitch(trig, axes, 0x1000);
            break;

        case Op::PitchQuarterBack:
            fixed::turnPitch(trig, axes, -0x1000);
            break;

        case Op::ScaleZ:
            scaleAxis(axes.axis[2], value);
            break;
        }

        const auto flip = [&](Vector3s& axis)
        {
            drawFlags_ ^= kDrawMirrored;
            axis = negated(axis);
        };

        if (flips && command.flip2)
        {
            flip(axes.axis[2]);
        }

        if (flips && command.flip0)
        {
            flip(axes.axis[0]);
        }

        if (flips && command.flip1)
        {
            flip(axes.axis[1]);
        }
    }

    colours = commands.colours();

    switch (face.kind())
    {
    case data::ModelFaceKind::PartKind:
    {
        const int32_t kind = static_cast<int16_t>(part.reference);

        if (kind > 0 && kind < kKindsWithShape)
        {
            if (const data::ModelShape* nested = models_->shape(static_cast<uint32_t>(kind)))
            {
                drawNested(*nested, &colours);
            }
        }

        break;
    }

    case data::ModelFaceKind::PartModel:
    {
        const data::ModelShape nested = shape.nested(part.reference);

        drawModel(nested, &colours, 0);

        break;
    }

    case data::ModelFaceKind::PartSlotKind:
    {
        const int32_t slot = static_cast<int16_t>(part.reference) & 0xFF;

        if (slot > 0x80)
        {
            return;
        }

        const int32_t kind = colourWord(colours, slot);

        if (kind > 0 && kind < kKindsWithShape)
        {
            if (const data::ModelShape* nested = models_->shape(static_cast<uint32_t>(kind)))
            {
                drawNested(*nested, nullptr);
            }
        }

        break;
    }

    default:
        break;
    }
}

} // namespace reborn::render::classic
