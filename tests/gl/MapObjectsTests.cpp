// The map's own objects on the editor's map (render/map's MapObjects, .claude/docs/render-map.md "The objects"): a box
// written here lies where the editor's camera says, in both views, at the sea's level and on a hill; what is too small
// is left out, what is far not drawn, the new cells made a few at a time. With REBORN_GAME_DIR: the objects of some
// regions of the game's map are the flight's (ModernObjects' of the same map), each with the flight's shape; that case
// needs no context.
#include <doctest/doctest.h>

#include "app/Files.h"
#include "data/Library.h"
#include "data/PictureTables.h"
#include "editor/MapCamera.h"
#include "gl/GlTestContext.h"
#include "render/map/MapGround.h"
#include "render/map/MapObjectSet.h"
#include "render/map/MapObjects.h"
#include "render/modern/ModelMeshes.h"
#include "render/modern/ModernCamera.h"
#include "render/modern/ModernObjects.h"
#include "render/modern/ModernRenderer.h"
#include "scene/FrameSnapshot.h"
#include "scene/ObjectModels.h"
#include "scene/Scene.h"
#include "sim/GameData.h"
#include "sim/Ground.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace gl = reborn::render::gl;
namespace modern = reborn::render::modern;
using namespace reborn;
using render::map::MapGround;
using render::map::MapMesh;
using render::map::MapObject;
using render::map::MapObjectCell;
using render::map::MapObjectCorner;
using render::map::MapObjectList;
using render::map::MapObjectModel;
using render::map::MapObjectPiece;
using render::map::MapObjects;
using render::map::MapObjectSet;
using render::map::MapObjectShade;
using render::map::MapPart;
using render::map::MapVertex;
using render::map::MapView;

namespace
{
constexpr int kWide = 640;
constexpr int kHigh = 480;
constexpr double kTurn = 2.0 * 3.14159265358979323846 / 16384.0; // of a heading's unit

using Colour = std::array<int, 3>;
constexpr Colour kLand{0, 120, 0};
constexpr Colour kRoof{250, 0, 0};
constexpr Colour kFront{0, 0, 250};
constexpr Colour kWall{120, 120, 120};

// The box: from its middle to its front (along its nose), to its side, and up.
constexpr float kLong = 60.0f;
constexpr float kBroad = 30.0f;
constexpr float kTall = 40.0f;

void square(MapPart& part, double half, double up, const Colour& colour)
{
    const auto first = static_cast<uint16_t>(part.vertices.size());

    for (int corner = 0; corner < 4; ++corner)
    {
        MapVertex v;

        v.north = static_cast<float>((corner & 1) != 0 ? half : -half);
        v.east = static_cast<float>((corner & 2) != 0 ? half : -half);
        v.up = static_cast<float>(up);

        for (size_t i = 0; i < 3; ++i)
        {
            v.rgba[i] = static_cast<uint8_t>(colour[i]);
        }

        part.vertices.push_back(v);
    }

    for (const int corner : {0, 1, 2, 2, 1, 3})
    {
        part.indices.push_back(static_cast<uint16_t>(first + corner));
    }
}

uint32_t shade(MapObjectSet& set, const Colour& colour)
{
    MapObjectShade made;

    for (size_t i = 0; i < 3; ++i)
    {
        made.rgba[i] = static_cast<uint8_t>(colour[i]);
    }

    set.shades.push_back(made);

    return static_cast<uint32_t>(set.shades.size() - 1);
}

// Two triangles of the piece being made, their corners against the clock as seen from outside.
void face(MapObjectSet& set, MapObjectPiece& piece, const std::array<modern::Vec3, 4>& at, const Colour& colour)
{
    const uint32_t painted = shade(set, colour);
    const auto first = static_cast<uint16_t>(piece.corners);

    for (const modern::Vec3& place : at)
    {
        MapObjectCorner corner;

        corner.at = place;
        corner.shade = painted;
        set.corners.push_back(corner);
    }

    for (const int corner : {0, 1, 2, 0, 2, 3})
    {
        set.indices.push_back(static_cast<uint16_t>(first + corner));
    }

    piece.corners += 4;
    piece.indices += 6;
}

// A kind of one piece: a box so high (0: its roof alone), the piece as large as it is said to be.
void addBox(MapObjectSet& set, float tall, float size)
{
    MapObjectPiece piece;

    piece.size = size;
    piece.firstCorner = static_cast<uint32_t>(set.corners.size());
    piece.firstIndex = static_cast<uint32_t>(set.indices.size());

    const float a = kLong;
    const float b = kBroad;
    const float h = tall;

    face(set, piece, {{{a, h, -b}, {-a, h, -b}, {-a, h, b}, {a, h, b}}}, kRoof);

    if (tall > 0.0f)
    {
        face(set, piece, {{{a, 0, b}, {a, 0, -b}, {a, h, -b}, {a, h, b}}}, kFront);
        face(set, piece, {{{-a, 0, -b}, {-a, 0, b}, {-a, h, b}, {-a, h, -b}}}, kWall);
        face(set, piece, {{{-a, 0, b}, {a, 0, b}, {a, h, b}, {-a, h, b}}}, kWall);
        face(set, piece, {{{a, 0, -b}, {-a, 0, -b}, {-a, h, -b}, {a, h, -b}}}, kWall);
    }

    MapObjectModel model;

    model.firstPiece = static_cast<uint32_t>(set.pieces.size());
    model.pieces = 1;
    model.reach = std::hypot(a, b);
    model.top = h;
    set.pieces.push_back(piece);
    set.models.push_back(model);
}

void addCell(MapObjectSet& set, int32_t north, int32_t east, const std::vector<MapObject>& objects)
{
    MapObjectCell cell;

    cell.north = north;
    cell.east = east;
    cell.firstObject = static_cast<uint32_t>(set.objects.size());
    cell.objects = static_cast<uint32_t>(objects.size());
    cell.reach = 2200.0f;
    set.cells.push_back(cell);
    set.objects.insert(set.objects.end(), objects.begin(), objects.end());
}

struct Scene
{
    const gl::Functions& f = *glTestContext();
    gl::Target target{};
    std::vector<uint8_t> rgba = std::vector<uint8_t>(static_cast<size_t>(kWide) * kHigh * 4);
    MapGround ground;
    MapObjects objects;

    Scene()
    {
        while (f.getError() != gl::kNoError)
        {
        }

        REQUIRE(gl::makeTarget(f, target, kWide, kHigh));
        f.bindFramebuffer(gl::kFramebuffer, target.framebuffer);

        std::array<char, 1024> log{};

        REQUIRE_MESSAGE(ground.create(f, log.data(), log.size()), log.data());
        REQUIRE_MESSAGE(objects.create(f, log.data(), log.size()), log.data());
    }

    ~Scene()
    {
        objects.destroy();
        ground.destroy();
        gl::deleteTarget(f, target);
        f.bindFramebuffer(gl::kFramebuffer, f.windowFramebuffer);
    }

    bool draw(const MapView& view, bool whole = false)
    {
        ground.draw(view, kWide, kHigh);

        const bool more = objects.draw(view, kWide, kHigh, ground.highest(), whole);

        f.pixelStorei(gl::kPackAlignment, 4);
        f.readPixels(0, 0, kWide, kHigh, gl::kRgba, gl::kUnsignedByte, rgba.data());
        CHECK(f.getError() == gl::kNoError);

        return more;
    }

    Colour at(double x, double y) const
    {
        REQUIRE((x >= 0.0 && x < kWide && y >= 0.0 && y < kHigh));

        const auto column = static_cast<size_t>(x);
        const auto row = static_cast<size_t>(kHigh - 1 - static_cast<int>(y));
        const uint8_t* p = &rgba[(row * kWide + column) * 4];

        return {p[0], p[1], p[2]};
    }
};

MapView viewOf(const editor::MapCamera& camera)
{
    MapView view;

    view.north = camera.north();
    view.east = camera.east();
    view.metresPerPixel = camera.scale();
    view.height = camera.height();
    view.right = camera.middleX() - kWide / 2.0;
    view.above = kHigh / 2.0 - camera.middleY();

    return view;
}

MapMesh landWithHill(double hill)
{
    MapMesh mesh;

    mesh.highest = static_cast<float>(hill);

    MapPart land;

    square(land, 20000.0, 0.0, kLand);

    MapPart top;

    top.north = 2000;
    top.east = 2000;
    top.relief = true;
    square(top, 800.0, hill, kLand);
    mesh.parts = {land, top};

    return mesh;
}
} // namespace

TEST_CASE("map's objects: a box is where the editor's camera says, turned by its heading, both views")
{
    if (glTestContext() == nullptr)
    {
        return;
    }

    constexpr double kHill = 300.0;
    constexpr int16_t kHeading = 0x0555; // 30 degrees
    MapObjectSet set;

    addBox(set, kTall, 2.0f * kLong);
    addCell(set, 2048, 2048,
            {{-1100.0f, 0.0f, -1100.0f, 0, kHeading}, {-48.0f, static_cast<float>(kHill), -48.0f, 0, kHeading}});
    set.highest = static_cast<float>(kHill) + kTall;

    Scene scene;

    scene.ground.setMesh(landWithHill(kHill));
    scene.objects.setObjects(&set);

    struct Box
    {
        double north;
        double east;
        double up;
    };

    for (const Box& box : {Box{948.0, 948.0, 0.0}, Box{2000.0, 2000.0, kHill}})
    {
        for (const bool perspective : {true, false})
        {
            CAPTURE(box.up);
            CAPTURE(perspective);

            const auto flat = [&box](double, double) { return box.up; };
            editor::MapCamera camera;

            camera.setPlace(260.0, 250.0, 520.0, 460.0); // the page's part beside a panel
            camera.setPerspective(perspective, flat);

            const double nose = kHeading * kTurn;

            // The view's middle 220 m before the box's front: with perspective the front is seen, the back is not.
            camera.look(box.north + 220.0 * std::cos(nose), box.east + 220.0 * std::sin(nose), 2.0, flat);
            CHECK_FALSE(scene.draw(viewOf(camera)));
            CHECK(scene.objects.cellsDrawn() == 1);

            const auto seen = [&](double ahead, double right, double up)
            {
                double x = 0.0;
                double y = 0.0;

                camera.toPage({box.north + ahead * std::cos(nose) - right * std::sin(nose),
                               box.east + ahead * std::sin(nose) + right * std::cos(nose), box.up + up},
                              x, y);

                return scene.at(x, y);
            };

            const double edge = 2.5 * camera.scale();

            for (const double along : {-1.0, 1.0})
            {
                for (const double across : {-1.0, 1.0})
                {
                    CAPTURE(along);
                    CAPTURE(across);
                    CHECK(seen(along * (kLong - edge), across * (kBroad - edge), kTall) == kRoof);
                }
            }

            // Past the roof's edges: the land behind the box, the front before it where it is seen.
            CHECK(seen(-kLong - edge, 0.0, kTall) == kLand);
            CHECK(seen(kLong + edge, 0.0, kTall) == (perspective ? kFront : kLand));
            CHECK(seen(kLong, 0.0, kTall / 2.0) == (perspective ? kFront : seen(kLong, 0.0, kTall)));
            CHECK(seen(kLong + edge, 0.0, 0.0) == kLand);
        }
    }
}

TEST_CASE("map's objects: the small left out, the far not drawn, a hill before one hides it")
{
    if (glTestContext() == nullptr)
    {
        return;
    }

    constexpr double kScale = 2.0; // metres a pixel
    MapObjectSet set;

    addBox(set, 0.0f, static_cast<float>(1.9 * kScale)); // too small
    addBox(set, 0.0f, static_cast<float>(3.0 * kScale)); // half there
    addBox(set, 0.0f, static_cast<float>(4.1 * kScale)); // whole
    addCell(set, 0, 0, {{0.0f, 0.5f, -300.0f, 0, 0}, {0.0f, 0.5f, 0.0f, 1, 0}, {0.0f, 0.5f, 300.0f, 2, 0}});
    addCell(set, 2048, 2048, {{-48.0f, 0.5f, -48.0f, 2, 0}}); // in the hill

    Scene scene;

    scene.ground.setMesh(landWithHill(300.0));
    scene.objects.setObjects(&set);

    MapView view;

    view.metresPerPixel = kScale;
    CHECK_FALSE(scene.draw(view));
    CHECK(scene.at(kWide / 2.0 - 150.0, kHigh / 2.0) == kLand);

    const Colour half = scene.at(kWide / 2.0, kHigh / 2.0);

    CHECK(std::abs(half[0] - 125) <= 3);
    CHECK(std::abs(half[1] - 60) <= 3);
    CHECK(scene.at(kWide / 2.0 + 150.0, kHigh / 2.0) == kRoof);
    view.north = 2000.0;
    view.east = 2000.0;
    CHECK_FALSE(scene.draw(view));
    CHECK(scene.at(kWide / 2.0, kHigh / 2.0) == kLand);
    view.north = 0.0;
    view.east = 0.0;
    view.metresPerPixel = MapObjects::kFarthest / kWide;
    CHECK_FALSE(scene.draw(view));
    CHECK(scene.objects.cellsDrawn() == 0);
}

TEST_CASE("map's objects: the new cells made a few at a time, all at once for a whole picture")
{
    if (glTestContext() == nullptr)
    {
        return;
    }

    MapObjectSet set;

    addBox(set, 0.0f, 100.0f);

    const std::vector<MapObject> many(MapObjects::kCornersAtOnce / 4 * 6 / 10, MapObject{0.0f, 0.5f, 0.0f, 0, 0});

    for (const int32_t east : {0, 4096, -4096, 8192})
    {
        addCell(set, 0, east, many);
    }

    MapView view;

    view.metresPerPixel = 25.0;

    for (const bool whole : {false, true})
    {
        CAPTURE(whole);

        Scene scene;

        scene.ground.setMesh(landWithHill(10.0));
        scene.objects.setObjects(&set);

        const auto shown = [&](double east) { return scene.at(kWide / 2.0 + east / 25.0, kHigh / 2.0) == kRoof; };

        CHECK(scene.draw(view, whole) == !whole);
        CHECK(shown(0.0)); // the nearest to the middle first
        CHECK(shown(8192.0 - 1000.0) == false);

        if (!whole)
        {
            CHECK(scene.objects.cellsDrawn() == 2);
            CHECK_FALSE(scene.draw(view, whole));
        }

        CHECK(scene.objects.cellsDrawn() == 4);
        CHECK(shown(4096.0));
        CHECK(shown(-4096.0));
    }
}

#if defined(REBORN_GAME_DIR_STRING)
namespace
{
class GameFolder final : public sim::GameFiles
{
public:
    std::span<const uint8_t> file(std::string_view name) override
    {
        const auto [found, added] = files_.try_emplace(std::string(name));
        std::string error;

        if (added && !app::readWholeFile(app::pathIn(REBORN_GAME_DIR_STRING, name), found->second, error))
        {
            found->second.clear();
        }

        return found->second;
    }

private:
    std::map<std::string, std::vector<uint8_t>> files_;
};

class LibraryBlocks final : public sim::MapFiles
{
public:
    explicit LibraryBlocks(const data::Library& library) : library_(library) {}

    std::span<const uint8_t> mapFile(std::string_view name) override
    {
        const auto [found, added] = blocks_.try_emplace(std::string(name));
        const std::optional<data::LibraryEntry> entry = added ? library_.find(name) : std::nullopt;

        if (entry)
        {
            found->second.resize(entry->size);

            if (library_.read(*entry, found->second) != data::LibraryRead::Ok)
            {
                found->second.clear();
            }
        }

        return found->second;
    }

private:
    const data::Library& library_;
    std::map<std::string, std::vector<uint8_t>> blocks_;
};

struct KeptMesh
{
    std::vector<modern::MeshVertex> vertices;
    std::array<std::vector<uint16_t>, modern::kMeshLists> indices;
};

uint32_t keepMesh(void* context, const modern::ModelMesh&, std::span<const modern::MeshVertex> vertices,
                  const std::array<std::span<const uint16_t>, modern::kMeshLists>& indices)
{
    auto& kept = *static_cast<std::vector<KeptMesh>*>(context);
    KeptMesh& mesh = kept.emplace_back();

    mesh.vertices.assign(vertices.begin(), vertices.end());

    for (size_t i = 0; i < indices.size(); ++i)
    {
        mesh.indices[i].assign(indices[i].begin(), indices[i].end());
    }

    return static_cast<uint32_t>(kept.size() - 1);
}

modern::Vec3 turned(const std::array<modern::Vec3, 3>& axes, float x, float y, float z)
{
    return {axes[0].x * x + axes[1].x * y + axes[2].x * z, axes[0].y * x + axes[1].y * y + axes[2].y * z,
            axes[0].z * x + axes[1].z * y + axes[2].z * z};
}

using Corners = std::vector<modern::Vec3>; // metres from an object's place

// How many of the corners have none of the others beside them. A layer lifts a corner by a few centimetres, at most by
// some 60.
size_t astray(const Corners& of, const Corners& from)
{
    constexpr float kMost = 0.7f;

    return static_cast<size_t>(std::count_if(of.begin(), of.end(),
                                             [&](const modern::Vec3& p)
                                             {
                                                 return std::none_of(from.begin(), from.end(),
                                                                     [&](const modern::Vec3& q)
                                                                     {
                                                                         return std::abs(p.x - q.x) <= kMost &&
                                                                                std::abs(p.y - q.y) <= kMost &&
                                                                                std::abs(p.z - q.z) <= kMost;
                                                                     });
                                             }));
}

// An object's place in the map's units of 8 (a quarter of a metre: north, up, east) and its kind's mesh.
using Place = std::tuple<int32_t, int32_t, int32_t, int32_t>;

// The flight's objects seen from an eye looking straight down, in the greatest detail from any distance.
class Flight
{
public:
    Flight(const scene::ObjectModels& models, const data::PictureTables& tables, sim::MapFiles& blocks,
           const sim::TimeOfDayState& light)
    {
        meshes->build(models, &keepMesh, &kept_);
        objects->setModels(&models, meshes.get(), &tables);
        objects->setMap(&blocks);
        snapshot_->viewDrawn = true;
        snapshot_->worldDrawn = true;
        snapshot_->timeOfDay = light;
        camera_.axes = {modern::Vec3{0.0f, 0.0f, 1.0f}, modern::Vec3{-1.0f, 0.0f, 0.0f},
                        modern::Vec3{0.0f, -1.0f, 0.0f}};
        camera_.width = 1000;
        camera_.height = 1000;
        camera_.centreX = 500.0f;
        camera_.centreY = 500.0f;
    }

    // From metres; `half`: how far it sees to each side for every metre of its height.
    void look(double north, double up, double east, double half, int32_t detail)
    {
        camera_.pixelsX = static_cast<float>(500.0 / half);
        camera_.pixelsY = camera_.pixelsX;
        camera_.position = {static_cast<int32_t>(north * 32.0), static_cast<int32_t>(up * 32.0),
                            static_cast<int32_t>(east * 32.0)};

        modern::ObjectSettings settings;

        settings.distance = 1000;
        settings.detail = 1000000;
        settings.cellDetail = detail;
        objects->setSettings(settings);
        objects->build(*snapshot_, camera_);
    }

    // The object after the one that ends at `end` of the draws: false past the last.
    bool next(size_t& first, size_t& end) const
    {
        const auto draws = objects->draws();

        first = end;

        while (end < draws.size() && draws[end].object == draws[first].object)
        {
            ++end;
        }

        return end > first;
    }

    Place placeOf(size_t draw) const
    {
        const modern::ModelDraw& d = objects->draws()[draw];
        const auto at = [](float from, int32_t eye)
        { return static_cast<int32_t>(std::lround((double{from} + eye) / 8.0)); };

        return {at(d.origin.x, camera_.position.x), at(d.origin.y, camera_.position.y),
                at(d.origin.z, camera_.position.z), d.mesh};
    }

    // The corners of the draws' models from the place: every one, and those of the faces turned upwards that are drawn.
    void corners(size_t first, size_t end, const Place& place, Corners& all, Corners& seen) const
    {
        const modern::Vec3 from =
            camera_.relative({std::get<0>(place) * 8, std::get<1>(place) * 8, std::get<2>(place) * 8});

        for (const modern::ModelDraw& draw : objects->draws().subspan(first, end - first))
        {
            const modern::ModelMesh& mesh = meshes->mesh(draw.mesh);
            const KeptMesh& kept = kept_[mesh.gpu];

            const auto corner = [&](const modern::MeshVertex& v)
            {
                const modern::Vec3 p = turned(draw.axes, v.x, v.y, v.z);

                return modern::Vec3{(draw.origin.x - from.x + p.x) / 32.0f, (draw.origin.y - from.y + p.y) / 32.0f,
                                    (draw.origin.z - from.z + p.z) / 32.0f};
            };

            for (const modern::MeshVertex& v : kept.vertices)
            {
                all.push_back(corner(v));
            }

            const std::vector<uint16_t>& faces = kept.indices[modern::kListFaces];
            const size_t count =
                std::min<size_t>(faces.size(), meshes->level(mesh, draw.level).ends[modern::kListFaces]);

            for (size_t i = 0; i + 2 < count; i += 3)
            {
                const modern::MeshVertex& v = kept.vertices[faces[i]];
                const bool side = draw.side < 0 || ((static_cast<uint32_t>(v.sides + 0.5f) >> draw.side) & 1) != 0;
                const modern::Vec3 out = turned(draw.axes, v.px, v.py, v.pz);
                const float up = out.y / std::sqrt(modern::dot(out, out));

                if (side && ((v.front >= 0.0f && up > 0.1f) || (v.back >= 0.0f && up < -0.1f)))
                {
                    for (size_t c = 0; c < 3; ++c)
                    {
                        seen.push_back(corner(kept.vertices[faces[i + c]]));
                    }
                }
            }
        }
    }

    std::unique_ptr<modern::ModelMeshes> meshes = std::make_unique<modern::ModelMeshes>();
    std::unique_ptr<modern::ModernObjects> objects = std::make_unique<modern::ModernObjects>();

private:
    std::vector<KeptMesh> kept_;
    std::unique_ptr<scene::FrameSnapshot> snapshot_ = std::make_unique<scene::FrameSnapshot>();
    modern::ModernCamera camera_;
};
} // namespace

TEST_CASE("map's objects: of some regions of the game's map they are the flight's, of the flight's shape")
{
    GameFolder folder;
    const auto game = std::make_unique<sim::GameData>();
    std::vector<uint8_t> scratch(2 * 0x10000);

    REQUIRE(sim::loadGameData(folder, *game, scratch).error == sim::GameDataError::None);

    std::vector<uint8_t> arena(4 * 1024 * 1024);
    const auto models = std::make_unique<scene::ObjectModels>();

    REQUIRE(scene::loadObjectModels(folder, *game, arena, *models).error == scene::ObjectModelsError::None);

    const std::optional<data::PictureTables> tables = data::readPictureTables(folder.file("FSIM.LBB"));

    REQUIRE(tables.has_value());

    LibraryBlocks blocks(game->mapLibrary);
    sim::TimeOfDayState light;

    light.ambient = 100;
    light.sunLight = 100;
    light.cameraFlags = 0; // no shadows

    Flight flight(*models, *tables, blocks, light);

    for (const int32_t detail : {0, 3})
    {
        CAPTURE(detail);

        const MapObjectSet set =
            render::map::makeMapObjects(blocks, *models, *tables, game->palette.framePalette(), light, detail);

        REQUIRE_FALSE(set.cells.empty());

        struct Known
        {
            uint32_t object;
            bool met = false;
        };

        const auto units = [](double metres) { return static_cast<int32_t>(std::lround(metres * 4.0)); };
        std::multimap<Place, Known> known;

        for (const MapObjectCell& cell : set.cells)
        {
            for (uint32_t i = cell.firstObject; i < cell.firstObject + cell.objects; ++i)
            {
                const MapObject& o = set.objects[i];

                known.insert({{units(double{o.north} + cell.north), units(o.up), units(double{o.east} + cell.east),
                               flight.meshes->kindMesh(o.kind)},
                              Known{i}});
            }
        }

        std::map<uint16_t, std::pair<Place, uint32_t>> kinds; // one object of each kind met
        size_t compared = 0;

        // An airfield, a town, a village with a bridge, a bridge 20 m high, another town.
        for (const auto& [north, east] : {std::pair{-1200.0, -1200.0},
                                          {-45700.0, -36900.0},
                                          {124764.0, -116032.0},
                                          {63326.0, -89234.0},
                                          {-43000.0, -34800.0}})
        {
            CAPTURE(north);

            constexpr double kUp = 3000.0;
            constexpr double kHalf = 1500.0; // the region: so far to each side; what is seen is a little more

            flight.look(north, kUp, east, 0.7, detail);
            CHECK(flight.objects->report().leftOut == 0);
            CHECK(flight.objects->report().marks == 0);

            size_t strangers = 0; // the flight's objects the editor has not

            for (size_t first = 0, end = 0; flight.next(first, end);)
            {
                // The object's own place is where its kind's mesh is, one of its draws.
                bool found = false;

                for (size_t d = first; d < end && !found; ++d)
                {
                    const Place place = flight.placeOf(d);
                    auto [k, past] = known.equal_range(place);

                    for (; k != past && !found; ++k)
                    {
                        if (!std::exchange(k->second.met, true))
                        {
                            found = true;
                            kinds.try_emplace(set.objects[k->second.object].kind, place, k->second.object);
                        }
                    }
                }

                strangers += found ? 0 : 1;
                compared += found ? 1 : 0;
            }

            CHECK(strangers == 0);

            size_t here = 0;
            size_t missed = 0; // the editor's objects of the region the flight has not

            for (auto& [place, entry] : known)
            {
                if (std::abs(std::get<0>(place) / 4.0 - north) < kHalf &&
                    std::abs(std::get<2>(place) / 4.0 - east) < kHalf)
                {
                    ++here;
                    missed += entry.met ? 0 : 1;
                }

                entry.met = false;
            }

            CHECK(missed == 0);
            CHECK((here > 0 || detail == 0));
        }

        // The shape: the editor's corners are the flight's from one eye or another around the object (a model with
        // sides shows each only some), and what the flight shows of it from straight above the editor has.
        for (const auto& [kind, of] : kinds)
        {
            CAPTURE(kind);

            const auto& [place, index] = of;
            const MapObject& object = set.objects[index];

            CAPTURE(object.heading);

            Corners all;
            Corners seen;
            Corners aside;

            for (int eye = 0; eye <= 8; ++eye)
            {
                constexpr double kUp = 900.0;
                const double away = eye == 0 ? 0.0 : 0.55 * kUp;
                const double angle = eye * 2048.0 * kTurn;

                flight.look(std::get<0>(place) / 4.0 + away * std::cos(angle), kUp,
                            std::get<2>(place) / 4.0 + away * std::sin(angle), 0.8, detail);

                for (size_t first = 0, end = 0; flight.next(first, end);)
                {
                    bool its = false;

                    for (size_t d = first; d < end && !its; ++d)
                    {
                        its = flight.placeOf(d) == place;
                    }

                    if (its)
                    {
                        flight.corners(first, end, place, all, eye == 0 ? seen : aside);
                    }
                }
            }

            MapObjectCell alone;

            alone.firstObject = index;
            alone.objects = 1;

            std::vector<render::map::MapCellPart> parts;

            render::map::makeMapCell(set, alone, parts);

            Corners mine;

            for (const render::map::MapCellPart& part : parts)
            {
                for (const render::map::MapObjectVertex& v : part.vertices)
                {
                    mine.push_back({v.north - object.north, v.up - object.up, v.east - object.east});
                }
            }

            CHECK_FALSE(mine.empty());
            CHECK(astray(mine, all) == 0);
            CHECK(astray(seen, mine) == 0);
        }

        MESSAGE("detail ", detail, ": ", set.objects.size(), " objects in ", set.cells.size(), " cells, ", compared,
                " compared with the flight's, ", kinds.size(), " kinds' shapes");
    }
}

TEST_CASE("modern objects: those of the game's map gathered into one draw are the picture each by itself makes")
{
    gl::Functions* context = glTestContext();

    REQUIRE(context != nullptr);

    GameFolder folder;
    auto game = std::make_unique<sim::GameData>();
    std::vector<uint8_t> scratch(2 * 0x10000);

    REQUIRE(sim::loadGameData(folder, *game, scratch).error == sim::GameDataError::None);

    scene::ObjectModels models;
    std::vector<uint8_t> arena(4 * 1024 * 1024);

    REQUIRE(scene::loadObjectModels(folder, *game, arena, models).error == scene::ObjectModelsError::None);

    const std::optional<data::PictureTables> tables = data::readPictureTables(folder.file("FSIM.LBB"));

    REQUIRE(tables.has_value());

    LibraryBlocks blocks(game->mapLibrary);

    // Every shade a colour of its own; from 60 m over an airfield, looking along it a little down.
    auto snapshot = std::make_unique<scene::FrameSnapshot>();

    snapshot->viewDrawn = true;
    snapshot->worldDrawn = true;
    snapshot->view = scene::ViewKind::Outside;

    for (size_t i = 0; i < snapshot->palette.size(); ++i)
    {
        snapshot->palette[i] = {static_cast<uint8_t>(i), static_cast<uint8_t>(255 - i), static_cast<uint8_t>(i * 7)};
    }

    snapshot->timeOfDay.ambient = 0x1400;
    snapshot->timeOfDay.sunLight = 0x2400;
    snapshot->timeOfDay.sunDirection = {0x1400, 0x3A00, 0x0A00};
    snapshot->timeOfDay.cameraFlags = 1 | 2 | 4;
    snapshot->camera.pose.axes.axis[0] = {0x4000, 0, 0};
    snapshot->camera.pose.axes.axis[1] = {0, -0x3F0E, -0x0B00};
    snapshot->camera.pose.axes.axis[2] = {0, -0x0B00, 0x3F0E};
    snapshot->camera.rect.set(0, 0, 640, 480);
    snapshot->camera.corners = scene::cockpitCorners(snapshot->camera.rect, 100, 100);

    std::array<std::unique_ptr<modern::ModernRenderer>, 3> renderers; // each by itself, the still, the small too

    for (size_t i = 0; i < renderers.size(); ++i)
    {
        renderers[i] = std::make_unique<modern::ModernRenderer>();
        REQUIRE(renderers[i]->create(*context));
        renderers[i]->setTables(*tables);
        renderers[i]->setLook(modern::Look::Smooth);
        renderers[i]->setGroundCells(i == 2);
        renderers[i]->setGroundPacked(i != 0);
        renderers[i]->setMapFiles(&blocks);
        renderers[i]->setGroundWhole(true);
        renderers[i]->setObjectSettings({4, 8, 3});
        renderers[i]->setGathering(i != 0, i == 2 ? 300 : 0);
        renderers[i]->setObjectModels(&models, &blocks);
    }

    const auto picture = [&](size_t which)
    {
        std::vector<uint8_t> rgba(640 * 480 * 4);

        REQUIRE(renderers[which]->capture(*snapshot, 0, 640, 480, rgba));

        return rgba;
    };

    const auto differ = [](const std::vector<uint8_t>& a, const std::vector<uint8_t>& b)
    {
        size_t count = 0;

        for (size_t i = 0; i < a.size(); i += 4)
        {
            const auto away = [&](size_t c) { return std::abs(int{a[i + c]} - int{b[i + c]}); };

            count += away(0) > 2 || away(1) > 2 || away(2) > 2 ? 1 : 0;
        }

        return count;
    };

    size_t placesThatMove = 0;

    for (const auto& [north, east] : {std::pair{-1200.0, -1200.0}, {-43500.0, -34800.0}, {124764.0, -116032.0}})
    {
        CAPTURE(north);
        snapshot->camera.pose.position = {static_cast<int32_t>((north - 900.0) * 32.0), 60 * 32,
                                          static_cast<int32_t>(east * 32.0)};

        const std::vector<uint8_t> single = picture(0);
        const size_t draws = renderers[0]->report().objectDraws;

        CHECK(draws > 20);

        // The first picture each by itself (what stands still is not known yet), then together, then as kept.
        for (int i = 0; i < 4; ++i)
        {
            CAPTURE(i);

            const std::vector<uint8_t> gathered = picture(1);
            const size_t other = differ(single, gathered);

            CHECK(other <= 40); // where two shadows or two half-covering patterns lie over one another

            if (i >= 1)
            {
                CHECK(renderers[1]->report().objectDraws * 4 < draws);
                MESSAGE(draws, " draws, together ", renderers[1]->report().objectDraws, ", pixels apart ", other);
            }
            else
            {
                CHECK(renderers[1]->report().objectDraws == draws);
            }
        }

        // While the camera moves only the small draws, put together for every picture as it is.
        for (int i = 0; i < 3; ++i)
        {
            CAPTURE(i);
            snapshot->camera.pose.position.x += 640;

            const std::vector<uint8_t> moved = picture(0);
            const size_t apart = renderers[0]->report().objectDraws;

            CHECK(differ(moved, picture(1)) == 0);
            CHECK(renderers[1]->report().objectDraws == apart);

            const size_t other = differ(moved, picture(2));

            CHECK(other <= 40);
            CHECK(renderers[2]->report().objectDraws * 2 < apart);
            MESSAGE(apart, " draws, moving together ", renderers[2]->report().objectDraws, ", pixels apart ", other);
        }

        // Another light: shaded again.
        snapshot->timeOfDay.sunLight = 0x1000;
        CHECK(differ(picture(0), single) > 0);
        CHECK(differ(picture(0), picture(1)) <= 40);
        snapshot->timeOfDay.sunLight = 0x2400;

        // The clock goes on: what it turns (an aerial) is drawn by itself, the others stay together in every picture.
        (void)picture(1);

        const size_t together = renderers[1]->report().objectDraws;
        size_t moving = 0;

        for (int i = 0; i < 12; ++i)
        {
            CAPTURE(i);
            snapshot->stepClock += i % 3 == 0 ? 16 : 0;
            CHECK(differ(picture(0), picture(1)) <= 40);
            CHECK(renderers[1]->report().objectDraws * 4 < draws);
            moving = std::max(moving, renderers[1]->report().objectDraws - together);
        }

        placesThatMove += moving != 0 ? 1 : 0;
        MESSAGE("draws of what the clock turns: ", moving);
        snapshot->stepClock = 0;

        // Another view: once more each by itself, then together.
        snapshot->camera.pose.position.y += 32;
        (void)picture(1);
        CHECK(renderers[1]->report().objectDraws * 2 > draws);
        CHECK(differ(picture(0), picture(1)) <= 40);
        CHECK(renderers[1]->report().objectDraws * 4 < draws);
    }

    CHECK(placesThatMove > 0);

    for (const auto& renderer : renderers)
    {
        renderer->destroy();
    }
}
#endif
