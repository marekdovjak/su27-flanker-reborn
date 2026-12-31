#include "render/map/MapObjectSet.h"

#include "data/Map.h"
#include "render/map/MapLight.h"
#include "render/modern/ModelMeshes.h"
#include "render/modern/ModernCamera.h"
#include "scene/FrameSnapshot.h"
#include "scene/ObjectModels.h"
#include "scene/TerrainBlocks.h"
#include "sim/Ground.h"
#include "sim/TimeOfDay.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <optional>
#include <span>

namespace reborn::render::map
{

using modern::Vec3;

namespace
{
constexpr float kUnits = 32.0f; // the world's a metre
constexpr double kTurn = 2.0 * 3.14159265358979323846 / 16384.0;
// A face over another in its plane, and a flat object over the ground, a layer: metres along the face's normal. More
// than a 16-bit depth's step (the ground's heights over 65,536), and the most layers a model has (16) still under a
// pixel.
constexpr float kLayerUp = 0.04f;
// A face turned farther down than this is seen from no place of the view.
constexpr float kNeverSeen = -0.6f;
// The eye above an object: how high, and how far aside of it at most (the view's corners).
constexpr float kEyeUp = 1000.0f;
constexpr float kEyeAside = 0.6f;

Vec3 along(const std::array<Vec3, 3>& axes, const Vec3& v)
{
    return {axes[0].x * v.x + axes[1].x * v.y + axes[2].x * v.z, axes[0].y * v.x + axes[1].y * v.y + axes[2].y * v.z,
            axes[0].z * v.x + axes[1].z * v.y + axes[2].z * v.z};
}

Vec3 less(const Vec3& a, const Vec3& b)
{
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}

Vec3 cross(const Vec3& a, const Vec3& b)
{
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

uint8_t channel(float v)
{
    return static_cast<uint8_t>(std::clamp(v, 0.0f, 255.0f) + 0.5f);
}

// The palette's colour at a shade between two entries.
void colourAt(const data::FramePalette& palette, float shade, uint8_t* rgb)
{
    const float held = std::clamp(shade, 0.0f, 255.0f);
    const auto low = static_cast<size_t>(held);
    const size_t high = std::min<size_t>(low + 1, 255);
    const float share = held - static_cast<float>(low);
    const auto mix = [share](uint8_t a, uint8_t b)
    { return channel(static_cast<float>(a) + (static_cast<float>(b) - static_cast<float>(a)) * share); };

    rgb[0] = mix(palette[low].r, palette[high].r);
    rgb[1] = mix(palette[low].g, palette[high].g);
    rgb[2] = mix(palette[low].b, palette[high].b);
}

// The share of a pattern's 4 x 4 bits that are set.
float shareOf(const data::PictureTables& tables, float pattern)
{
    const auto at = static_cast<size_t>(pattern + 0.5f);

    if (at >= data::kFillPatterns)
    {
        return 1.0f;
    }

    int set = 0;

    for (size_t row = 0; row < 4; ++row)
    {
        for (int bit = 0; bit < 4; ++bit)
        {
            set += (tables.fillPatterns[at][row] >> bit) & 1;
        }
    }

    return static_cast<float>(set) / 16.0f;
}

// A map without blocks: the models are asked for in a cell of their own.
class NoMap final : public sim::MapFiles
{
public:
    std::span<const uint8_t> mapFile(std::string_view) override
    {
        return {};
    }
};

// The meshes' vertices and indices, which ModelMeshes hands over and does not keep.
struct KeptMesh
{
    std::vector<modern::MeshVertex> vertices;
    std::array<std::vector<uint16_t>, modern::kMeshLists> indices;
};

uint32_t keepMesh(void* context, const modern::ModelMesh&, std::span<const modern::MeshVertex> vertices,
                  const std::array<std::span<const uint16_t>, modern::kMeshLists>& indices)
{
    auto& kept = *static_cast<std::vector<KeptMesh>*>(context);
    KeptMesh mesh;

    mesh.vertices.assign(vertices.begin(), vertices.end());

    for (size_t i = 0; i < indices.size(); ++i)
    {
        mesh.indices[i].assign(indices[i].begin(), indices[i].end());
    }

    kept.push_back(std::move(mesh));

    return static_cast<uint32_t>(kept.size() - 1);
}

// The kinds' models as the flight draws them, seen from above.
class ModelMaker
{
public:
    ModelMaker(MapObjectSet& set, const scene::ObjectModels& models, const data::PictureTables& tables,
               const sim::TimeOfDayState& light)
        : set_(set), tables_(tables), meshes_(std::make_unique<modern::ModelMeshes>()),
          objects_(std::make_unique<modern::ModernObjects>()), snapshot_(std::make_unique<scene::FrameSnapshot>())
    {
        meshes_->build(models, &keepMesh, &kept_);
        objects_->setModels(&models, meshes_.get(), &tables);
        objects_->setMap(&noMap_);

        // From any distance, in the greatest detail.
        modern::ObjectSettings settings;

        settings.distance = 1000;
        settings.detail = 1000000;
        objects_->setSettings(settings);
        snapshot_->viewDrawn = true;
        snapshot_->worldDrawn = true;
        snapshot_->timeOfDay = light;
        snapshot_->timeOfDay.cameraFlags &= static_cast<uint16_t>(~kDay); // no shadows
        snapshot_->cells[0].count = 1;
        snapshot_->cellCount = 1;
        snapshot_->cellEntryCount = 1;
        camera_.axes = {Vec3{0.0f, 0.0f, 1.0f}, Vec3{-1.0f, 0.0f, 0.0f}, Vec3{0.0f, -1.0f, 0.0f}};
        camera_.width = 1000;
        camera_.height = 1000;
        camera_.centreX = 500.0f;
        camera_.centreY = 500.0f;
        camera_.pixelsX = 250.0f; // twice as wide as it is far
        camera_.pixelsY = 250.0f;
    }

    void make(uint16_t kind)
    {
        // A model with sides shows the faces of the side the eye is most in front of: all those an eye anywhere over
        // the object has, the depth and the faces' own direction choosing among them.
        drawn_.clear();
        look(kind, 0.0f, 0.0f);

        for (int i = 0; i < 8; ++i)
        {
            const double angle = (i + 0.5) * kTurn * 2048.0;

            look(kind, static_cast<float>(std::cos(angle)) * kEyeAside,
                 static_cast<float>(std::sin(angle)) * kEyeAside);
        }

        MapObjectModel model;

        model.firstPiece = static_cast<uint32_t>(set_.pieces.size());

        for (const Drawn& drawn : drawn_)
        {
            pieces(drawn, model);
        }

        model.pieces = static_cast<uint32_t>(set_.pieces.size()) - model.firstPiece;
        set_.models[kind] = model;
    }

private:
    static constexpr uint16_t kDay = 1;

    // A mesh of the model in its place, the sides seen of it (a bit each).
    struct Drawn
    {
        modern::ModelDraw draw;
        Vec3 origin{}; // from the object's place
        uint32_t sides = 0;
        bool whole = false;
        std::vector<modern::ShadeEntry> entries;
    };

    void look(uint16_t kind, float north, float east)
    {
        // The cell (0, 0) around its centre.
        constexpr int32_t kCentre = 0x10000;

        snapshot_->cellEntries[0].kind = kind;
        camera_.position = {kCentre + static_cast<int32_t>(north * kEyeUp * kUnits),
                            static_cast<int32_t>(kEyeUp * kUnits),
                            kCentre + static_cast<int32_t>(east * kEyeUp * kUnits)};
        objects_->repeatDrawSeed();
        objects_->build(*snapshot_, camera_);

        const Vec3 place = camera_.relative({kCentre, 0, kCentre});

        for (const modern::ModelDraw& draw : objects_->draws())
        {
            const Vec3 origin = less(draw.origin, place);

            const auto same = std::find_if(drawn_.begin(), drawn_.end(),
                                           [&](const Drawn& d)
                                           {
                                               return d.draw.mesh == draw.mesh && near(d.origin, origin, 0.5f) &&
                                                      near(d.draw.axes[0], draw.axes[0], 0.001f) &&
                                                      near(d.draw.axes[1], draw.axes[1], 0.001f) &&
                                                      near(d.draw.axes[2], draw.axes[2], 0.001f);
                                           });

            const bool first = same == drawn_.end(); // asked before the list grows
            Drawn& d = first ? drawn_.emplace_back() : *same;

            if (first || d.entries.empty())
            {
                d.draw = draw;
                d.origin = origin;

                const auto entries = objects_->entries().subspan(draw.firstEntry, draw.entryCount);

                d.entries.assign(entries.begin(), entries.end());
            }

            if (draw.side < 0)
            {
                d.whole = true;
            }
            else
            {
                d.sides |= uint32_t{1} << draw.side;
            }
        }
    }

    static bool near(const Vec3& a, const Vec3& b, float most)
    {
        const Vec3 d = less(a, b);

        return std::abs(d.x) <= most && std::abs(d.y) <= most && std::abs(d.z) <= most;
    }

    uint32_t shade(const Drawn& drawn, float entry, float second, float pattern)
    {
        MapObjectShade out;
        const auto at = static_cast<size_t>(entry + 0.5f);
        const modern::ShadeEntry first = at < drawn.entries.size() ? drawn.entries[at] : modern::ShadeEntry{};

        out.byLight = first.kind > 2.5f;
        out.lit = first;
        colourAt(set_.palette, modern::entryShade(first, set_.ambient, set_.sunLight, 1.0f, true), out.rgba);

        if (second > -1.5f)
        {
            const float share = shareOf(tables_, pattern);
            const auto other = static_cast<size_t>(second + 0.5f);

            if (second < 0.0f)
            {
                out.rgba[3] = channel(255.0f * share);
            }
            else if (other < drawn.entries.size())
            {
                uint8_t rgb[3];

                colourAt(set_.palette,
                         modern::entryShade(drawn.entries[other], set_.ambient, set_.sunLight, 1.0f, true), rgb);

                for (int i = 0; i < 3; ++i)
                {
                    out.rgba[i] = channel(static_cast<float>(rgb[i]) +
                                          (static_cast<float>(out.rgba[i]) - static_cast<float>(rgb[i])) * share);
                }
            }

            out.byLight = false; // the patterned faces are flat
        }

        set_.shades.push_back(out);

        return static_cast<uint32_t>(set_.shades.size() - 1);
    }

    // One mesh of the model as its pieces: a list each.
    void pieces(const Drawn& drawn, MapObjectModel& model)
    {
        const modern::ModelMesh& mesh = meshes_->mesh(drawn.draw.mesh);
        const KeptMesh& kept = kept_[mesh.gpu];
        const modern::MeshLevel& level = meshes_->level(mesh, drawn.draw.level);
        std::array<Building, kMapObjectLists> lists;
        const auto shown = [&](const modern::MeshVertex& v)
        { return drawn.whole || (static_cast<uint32_t>(v.sides + 0.5f) & drawn.sides) != 0; };

        const auto triangles = [&](modern::MeshList from)
        {
            const std::vector<uint16_t>& indices = kept.indices[from];
            const size_t end = std::min<size_t>(level.ends[from], indices.size());

            for (size_t i = 0; i + 2 < end; i += 3)
            {
                const std::array<const modern::MeshVertex*, 3> v = {
                    &kept.vertices[indices[i]], &kept.vertices[indices[i + 1]], &kept.vertices[indices[i + 2]]};

                if (!shown(*v[0]))
                {
                    continue;
                }

                for (const bool back : {false, true})
                {
                    triangle(drawn, v, back, lists);
                }
            }
        };

        triangles(modern::kListFaces);

        if ((drawn.draw.levelFlags & data::kModelLevelDetail) != 0)
        {
            triangles(modern::kListDetail);
        }

        triangles(modern::kListSheer);

        if ((drawn.draw.levelFlags & data::kModelLevelLines) != 0)
        {
            Building& lines = lists[static_cast<size_t>(MapObjectList::Lines)];
            const std::vector<uint16_t>& indices = kept.indices[modern::kListLines];
            const size_t end = std::min<size_t>(level.ends[modern::kListLines], indices.size());

            for (size_t i = 0; i + 1 < end; i += 2)
            {
                if (!shown(kept.vertices[indices[i]]))
                {
                    continue;
                }

                for (size_t k = 0; k < 2; ++k)
                {
                    const modern::MeshVertex& v = kept.vertices[indices[i + k]];
                    MapObjectCorner corner;

                    corner.at = placed(drawn, v, Vec3{0.0f, 1.0f, 0.0f}, 1.0f);
                    corner.shade =
                        lines.shade(v.front, -2.0f, -1.0f, [&] { return shade(drawn, v.front, -2.0f, -1.0f); });
                    lines.add(corner);
                }
            }
        }

        for (size_t i = 0; i < lists.size(); ++i)
        {
            keep(static_cast<MapObjectList>(i), lists[i], model);
        }
    }

    // A list of a mesh being made.
    struct Building
    {
        struct Known
        {
            float front;
            float second;
            float pattern;
            uint32_t shade;
        };

        std::vector<MapObjectCorner> corners;
        std::vector<Known> shades;

        template <typename Make>
        uint32_t shade(float front, float second, float pattern, Make&& make)
        {
            for (const Known& k : shades)
            {
                if (k.front == front && k.second == second && k.pattern == pattern)
                {
                    return k.shade;
                }
            }

            shades.push_back({front, second, pattern, make()});

            return shades.back().shade;
        }

        void add(const MapObjectCorner& corner)
        {
            corners.push_back(corner);
        }
    };

    static Vec3 placed(const Drawn& drawn, const modern::MeshVertex& v, const Vec3& out, float layers)
    {
        const Vec3 p = along(drawn.draw.axes, {v.x, v.y, v.z});
        const float up = layers * kLayerUp;

        return {(drawn.origin.x + p.x) / kUnits + out.x * up, (drawn.origin.y + p.y) / kUnits + out.y * up,
                (drawn.origin.z + p.z) / kUnits + out.z * up};
    }

    void triangle(const Drawn& drawn, const std::array<const modern::MeshVertex*, 3>& v, bool back,
                  std::array<Building, kMapObjectLists>& lists)
    {
        const float entry = back ? v[0]->back : v[0]->front;

        if (entry < 0.0f)
        {
            return;
        }

        const float sign = back ? -1.0f : 1.0f;
        const Vec3 plane = along(drawn.draw.axes, {v[0]->px * sign, v[0]->py * sign, v[0]->pz * sign});
        const float length = std::sqrt(modern::dot(plane, plane));

        if (!(length > 0.0f))
        {
            return;
        }

        const Vec3 out{plane.x / length, plane.y / length, plane.z / length};

        if (out.y < kNeverSeen)
        {
            return;
        }

        const bool clear = v[0]->second > -1.5f && v[0]->second < 0.0f;
        Building& list = lists[static_cast<size_t>(clear ? MapObjectList::Clear : MapObjectList::Solid)];
        const uint32_t colour = list.shade(entry, v[0]->second, v[0]->pattern,
                                           [&] { return shade(drawn, entry, v[0]->second, v[0]->pattern); });
        std::array<MapObjectCorner, 3> corners;

        for (size_t i = 0; i < 3; ++i)
        {
            corners[i].at = placed(drawn, *v[i], out, v[i]->layer + drawn.draw.layers);
            corners[i].normal = along(drawn.draw.axes, {v[i]->nx * sign, v[i]->ny * sign, v[i]->nz * sign});
            corners[i].shade = colour;
        }

        // Against the clock as seen from the side it is drawn on: the other side is culled.
        const Vec3 wound = cross(less(corners[1].at, corners[0].at), less(corners[2].at, corners[0].at));

        if (modern::dot(wound, out) < 0.0f)
        {
            std::swap(corners[1], corners[2]);
        }

        for (const MapObjectCorner& corner : corners)
        {
            list.add(corner);
        }
    }

    void keep(MapObjectList list, const Building& from, MapObjectModel& model)
    {
        if (from.corners.empty())
        {
            return;
        }

        MapObjectPiece piece;

        piece.list = list;
        piece.firstCorner = static_cast<uint32_t>(set_.corners.size());
        piece.firstIndex = static_cast<uint32_t>(set_.indices.size());

        Vec3 low = from.corners[0].at;
        Vec3 high = low;

        for (const MapObjectCorner& c : from.corners)
        {
            low = {std::min(low.x, c.at.x), std::min(low.y, c.at.y), std::min(low.z, c.at.z)};
            high = {std::max(high.x, c.at.x), std::max(high.y, c.at.y), std::max(high.z, c.at.z)};
            model.reach = std::max(model.reach, std::hypot(c.at.x, c.at.z));
            model.top = std::max(model.top, c.at.y);

            // Each corner once.
            uint32_t at = 0;
            const uint32_t count = static_cast<uint32_t>(set_.corners.size()) - piece.firstCorner;

            for (; at < count; ++at)
            {
                const MapObjectCorner& k = set_.corners[piece.firstCorner + at];

                if (k.shade == c.shade && near(k.at, c.at, 0.0f) && near(k.normal, c.normal, 0.0f))
                {
                    break;
                }
            }

            if (at == count)
            {
                if (count > 0xFFFF)
                {
                    return; // no model of the game has a piece as large
                }

                set_.corners.push_back(c);
            }

            set_.indices.push_back(static_cast<uint16_t>(at));
        }

        piece.corners = static_cast<uint32_t>(set_.corners.size()) - piece.firstCorner;
        piece.indices = static_cast<uint32_t>(set_.indices.size()) - piece.firstIndex;
        piece.size = std::max({high.x - low.x, high.z - low.z, (high.y - low.y) * 0.5f});
        set_.pieces.push_back(piece);
    }

    MapObjectSet& set_;
    const data::PictureTables& tables_;
    std::vector<KeptMesh> kept_;
    NoMap noMap_;
    std::unique_ptr<modern::ModelMeshes> meshes_;
    std::unique_ptr<modern::ModernObjects> objects_;
    std::unique_ptr<scene::FrameSnapshot> snapshot_;
    modern::ModernCamera camera_;
    std::vector<Drawn> drawn_;
};
} // namespace

MapObjectSet makeMapObjects(sim::MapFiles& files, const scene::ObjectModels& models, const data::PictureTables& tables,
                            const data::FramePalette& palette, const sim::TimeOfDayState& light, int32_t detail)
{
    MapObjectSet set;

    set.palette = palette;
    set.ambient = static_cast<float>(light.ambient);
    set.sunLight = static_cast<float>(light.sunLight);
    set.models.resize(data::kObjectKinds);

    std::vector<bool> made(data::kObjectKinds);
    std::optional<ModelMaker> maker;
    scene::TerrainBlocks blocks(files);
    constexpr int kCells = 512; // the map lies around the world's middle; its block coordinates wrap in 16 bits

    for (int bz = -kCells; bz < kCells; bz += 4)
    {
        for (int bx = -kCells; bx < kCells; bx += 4)
        {
            const data::MapSubBlock* sub = blocks.subBlock(static_cast<uint16_t>(bz), static_cast<uint16_t>(bx));

            for (size_t c = 0; sub != nullptr && c < 16; ++c)
            {
                const data::MapCell& from = sub->cell(c);

                if (!from.hasObjects)
                {
                    continue;
                }

                MapObjectCell cell;

                cell.north = (bx + static_cast<int>(c >> 2)) * 4096 + 2048;
                cell.east = (bz + static_cast<int>(c & 3)) * 4096 + 2048;
                cell.firstObject = static_cast<uint32_t>(set.objects.size());

                const data::CellObjectList list = from.objectList();

                for (int32_t i = 0; i < list.count(); ++i)
                {
                    const data::CellObjectRecord entry = list.entry(i);
                    const auto kind = static_cast<uint16_t>(entry.kind & 0x1FF);

                    if (!data::cellObjectKept(entry, models.kinds, detail) || models.shape(kind) == nullptr)
                    {
                        continue;
                    }

                    if (!made[kind])
                    {
                        if (!maker)
                        {
                            maker.emplace(set, models, tables, light);
                        }

                        maker->make(kind);
                        made[kind] = true;
                    }

                    const MapObjectModel& model = set.models[kind];

                    if (model.pieces == 0)
                    {
                        continue;
                    }

                    MapObject object;

                    object.north = static_cast<float>(entry.x) * 8.0f / kUnits;
                    object.up = static_cast<float>(entry.y) * 8.0f / kUnits;
                    object.east = static_cast<float>(entry.z) * 8.0f / kUnits;
                    object.kind = kind;
                    object.heading = static_cast<int16_t>(entry.heading);
                    set.objects.push_back(object);
                    set.highest = std::max(set.highest, object.up + model.top);
                    cell.reach =
                        std::max(cell.reach, std::max(std::abs(object.north), std::abs(object.east)) + model.reach);
                }

                cell.objects = static_cast<uint32_t>(set.objects.size()) - cell.firstObject;

                if (cell.objects > 0)
                {
                    set.cells.push_back(cell);
                }
            }
        }
    }

    return set;
}

void makeMapCell(const MapObjectSet& set, const MapObjectCell& cell, std::vector<MapCellPart>& parts)
{
    struct Item
    {
        float size;
        uint32_t object;
        uint32_t piece;
    };

    parts.clear();

    std::array<std::vector<Item>, kMapObjectLists> items;

    for (uint32_t i = 0; i < cell.objects; ++i)
    {
        const uint32_t at = cell.firstObject + i;
        const MapObjectModel& model = set.models[set.objects[at].kind];

        for (uint32_t k = 0; k < model.pieces; ++k)
        {
            const MapObjectPiece& piece = set.pieces[model.firstPiece + k];

            items[static_cast<size_t>(piece.list)].push_back({piece.size, at, model.firstPiece + k});
        }
    }

    for (size_t l = 0; l < items.size(); ++l)
    {
        std::stable_sort(items[l].begin(), items[l].end(),
                         [](const Item& a, const Item& b) { return a.size > b.size; });

        MapCellPart* part = nullptr;

        for (const Item& item : items[l])
        {
            const MapObjectPiece& piece = set.pieces[item.piece];
            const MapObject& object = set.objects[item.object];

            if (part == nullptr || part->vertices.size() + piece.corners > 65536)
            {
                part = &parts.emplace_back();
                part->list = static_cast<MapObjectList>(l);
            }

            // The model's axes turned by the entry's heading, as the flight turns them.
            const double angle = -object.heading * kTurn;
            const auto s = static_cast<float>(std::sin(angle));
            const auto c = static_cast<float>(std::cos(angle));
            const auto turned = [s, c](const Vec3& v) { return Vec3{v.x * c + v.z * s, v.y, v.z * c - v.x * s}; };
            const auto first = static_cast<uint32_t>(part->vertices.size());

            for (uint32_t i = 0; i < piece.corners; ++i)
            {
                const MapObjectCorner& corner = set.corners[piece.firstCorner + i];
                const Vec3 at = turned(corner.at);
                MapObjectVertex v;

                v.north = object.north + at.x;
                v.up = object.up + at.y;
                v.east = object.east + at.z;
                v.size = piece.size;

                const MapObjectShade& shade = set.shades[corner.shade];

                std::copy(std::begin(shade.rgba), std::end(shade.rgba), std::begin(v.rgba));

                if (shade.byLight)
                {
                    const Vec3 n = turned(corner.normal);
                    const float facing = n.x * kMapLight[0] + n.y * kMapLight[1] + n.z * kMapLight[2];

                    colourAt(set.palette, modern::entryShade(shade.lit, set.ambient, set.sunLight, facing, true),
                             v.rgba);
                }

                part->vertices.push_back(v);
            }

            for (uint32_t i = 0; i < piece.indices; ++i)
            {
                part->indices.push_back(static_cast<uint16_t>(first + set.indices[piece.firstIndex + i]));
            }

            if (part->steps.empty() || part->steps.back().size != piece.size)
            {
                part->steps.push_back({piece.size, 0});
            }

            part->steps.back().end = static_cast<uint32_t>(part->indices.size());
        }
    }
}

uint32_t indicesFrom(const std::vector<MapObjectStep>& steps, float size)
{
    const auto past = std::partition_point(steps.begin(), steps.end(),
                                           [size](const MapObjectStep& step) { return step.size >= size; });

    return past == steps.begin() ? 0 : std::prev(past)->end;
}

} // namespace reborn::render::map
