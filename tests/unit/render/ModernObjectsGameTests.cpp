// The modern objects with the player's game (render-modern.md "Tests"; with REBORN_GAME_DIR, and REBORN_TRACES_DIR
// holding frames/ for the second case; without them a case says so and passes): every model of SHPLIB.LBB builds
// into meshes; at every reference frame's step of the six reference flights, flown headless, the level of detail the
// modern objects give each model at the original's settings (640 x 480, the original's field of view, the
// multipliers 1) is the one classic flat's drawing chose, and the shades the modern objects' colours give (the
// smooth look's, render-modern.md "The objects") stay within classic's ramps at the frame's light, the brightest
// faces (the Su-27's white) at the ramp's top where classic's are.
// The mission's ground units (SHIP1.MIS), which live in the flight's cells, drawn by both renderers near a unit.
// The map's lamps at night around its airfields: they reach farther than their objects, which stay the same.
#define _CRT_SECURE_NO_WARNINGS // std::fopen, as the other platforms have it
#include <doctest/doctest.h>

#include "core/Pose.h"
#include "core/X86.h"
#include "data/FrameManifest.h"
#include "data/Library.h"
#include "data/PictureTables.h"
#include "data/Settings.h"
#include "render/classic/Shading.h"
#include "render/classic/WorldDraw.h"
#include "render/modern/FlameLook.h"
#include "render/modern/ModelMeshes.h"
#include "render/modern/ModernCamera.h"
#include "render/modern/ModernObjects.h"
#include "scene/FrameSnapshot.h"
#include "scene/ObjectModels.h"
#include "scene/Scene.h"
#include "sim/GameData.h"
#include "sim/HeadlessFlight.h"
#include "sim/World.h"
#include "unit/FrameFlightLimit.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

using namespace reborn;
namespace modern = reborn::render::modern;

namespace
{
#if defined(REBORN_GAME_DIR_STRING)
const char* const kGameDir = REBORN_GAME_DIR_STRING;
#else
const char* kGameDir = nullptr; // not const: MSVC 14.44 (VS 2022) warns C4127 on a constant test
#endif

// The game folder as a path, empty without it (a path of a null pointer is undefined: GCC warns, -Wnonnull, where it
// sees the null).
std::filesystem::path gameDir()
{
    return kGameDir == nullptr ? std::filesystem::path() : std::filesystem::path(kGameDir);
}

#if defined(REBORN_TRACES_DIR_STRING)
const char* const kTracesDir = REBORN_TRACES_DIR_STRING;
#else
const char* kTracesDir = nullptr;
#endif

std::optional<std::vector<uint8_t>> readFile(const std::filesystem::path& path)
{
    std::FILE* file = std::fopen(path.string().c_str(), "rb");

    if (file == nullptr)
    {
        return std::nullopt;
    }

    std::vector<uint8_t> bytes;
    uint8_t buffer[65536];
    size_t got = 0;

    while ((got = std::fread(buffer, 1, sizeof buffer, file)) > 0)
    {
        bytes.insert(bytes.end(), buffer, buffer + got);
    }

    std::fclose(file);

    return bytes;
}

class Folder final : public sim::GameFiles
{
public:
    std::span<const uint8_t> file(std::string_view name) override
    {
        auto found = files_.find(std::string(name));

        if (found == files_.end())
        {
            std::optional<std::vector<uint8_t>> bytes = readFile(gameDir() / std::string(name));

            found = files_.emplace(std::string(name), bytes ? std::move(*bytes) : std::vector<uint8_t>()).first;
        }

        return found->second;
    }

private:
    std::map<std::string, std::vector<uint8_t>> files_;
};

// The game's data and objects' models, loaded once.
struct Game
{
    Folder folder;
    sim::GameData data;
    sim::GameDataResult result;
    std::vector<uint8_t> arena;
    scene::ObjectModels models;
    scene::ObjectModelsResult loaded;
};

Game* game()
{
    static std::unique_ptr<Game> made;

    if (!made && kGameDir != nullptr)
    {
        made = std::make_unique<Game>();

        std::vector<uint8_t> scratch(2 * 0x10000);

        made->result = sim::loadGameData(made->folder, made->data, scratch);
        made->arena.resize(4 * 1024 * 1024);
        made->loaded = scene::loadObjectModels(made->folder, made->data, made->arena, made->models);
    }

    return made.get();
}

} // namespace

TEST_CASE("objects: the sides' markings painted in one colour each, nothing else changed")
{
    if (kGameDir == nullptr)
    {
        MESSAGE("REBORN_GAME_DIR not set: skipped");
        return;
    }

    // Its own copy of the models: the others' tests keep the flags.
    auto g = std::make_unique<Game>();
    std::vector<uint8_t> scratch(2 * 0x10000);

    g->result = sim::loadGameData(g->folder, g->data, scratch);
    g->arena.resize(4 * 1024 * 1024);
    REQUIRE(scene::loadObjectModels(g->folder, g->data, g->arena, g->models).error == scene::ObjectModelsError::None);

    const std::vector<uint8_t> before = g->arena;
    constexpr uint8_t kOwn = 1;

    CHECK(scene::paintSideMarks(g->arena, g->data.tables, kOwn, g->models) != 0);

    // Every face of a side's markings: the original's blue for the own side, its red for the others.
    std::vector<bool> mayChange(g->arena.size());
    size_t faces = 0;

    for (const auto& kinds : g->data.tables.sideKinds)
    {
        for (size_t side = 0; side < kinds.size(); ++side)
        {
            const data::ModelShape* shape =
                kinds[side] > 0 ? g->models.shape(static_cast<uint32_t>(kinds[side])) : nullptr;

            if (shape == nullptr)
            {
                continue;
            }

            const auto start = static_cast<size_t>(shape->bytesFrom(data::kModelOffsetBase).data() - g->arena.data());

            for (int32_t i = 0; i < shape->faceCount(); ++i)
            {
                const data::ModelFace face = shape->face(i);

                REQUIRE(face.kind() == data::ModelFaceKind::Polygon);
                CHECK(face.polygon().colour == (side == kOwn ? 0x4E01 : 0x4E04));
                CHECK(face.polygon().backColour == data::kModelColourNone);
                mayChange[start + face.place() + 5] = true;
                mayChange[start + face.place() + 6] = true;
                ++faces;
            }
        }
    }

    CHECK(faces != 0);

    size_t others = 0;

    for (size_t i = 0; i < before.size(); ++i)
    {
        others += before[i] != g->arena[i] && !mayChange[i] ? 1 : 0;
    }

    CHECK(others == 0);
}

TEST_CASE("modern objects: every model of SHPLIB.LBB builds into meshes")
{
    Game* g = game();

    if (g == nullptr)
    {
        MESSAGE("REBORN_GAME_DIR not set: skipped");
        return;
    }

    REQUIRE(g->loaded.error == scene::ObjectModelsError::None);

    auto meshes = std::make_unique<modern::ModelMeshes>();

    meshes->build(g->models, nullptr, nullptr);

    size_t kinds = 0;
    size_t built = 0;

    for (uint32_t kind = 0; kind < data::kObjectKinds; ++kind)
    {
        if (g->models.shape(kind) != nullptr)
        {
            ++kinds;
            built += meshes->kindMesh(kind) >= 0 ? 1 : 0;
        }
    }

    MESSAGE(kinds, " kinds' models, ", meshes->meshCount(), " meshes (the nested included), ", meshes->vertices,
            " vertices, ", meshes->triangles, " triangles; the most vertices of one ", meshes->mostVertices,
            ", the most colour entries ", meshes->mostEntries);
    CHECK(kinds == g->loaded.kept);
    CHECK(built == kinds);

    for (size_t e = 1; e < meshes->errors.size(); ++e)
    {
        CHECK_MESSAGE(meshes->errors[e] == 0, "meshes not whole by error ", e, ": ", meshes->errors[e]);
    }

    // The groups of trees, three of four objects of the map, are one mesh each.
    for (const uint32_t trees : {12u, 13u, 14u})
    {
        CAPTURE(trees);
        CHECK(meshes->mesh(meshes->kindMesh(trees)).joined);
    }

    // The flames (FlameLook.h): every aircraft's afterburners, every motor's; the player's two engines among them.
    std::array<float, data::kFillPatterns> quarter{};

    quarter.fill(0.25f);

    const auto flame = [&](int32_t mesh)
    {
        const data::ModelShape& shape = meshes->mesh(mesh).shape;

        return modern::flameShape(shape, shape.faceCount(), quarter, false).count > 0;
    };

    size_t flames = 0;

    for (size_t i = 0; i < meshes->meshCount(); ++i)
    {
        flames += flame(static_cast<int32_t>(i)) ? 1 : 0;
    }

    MESSAGE(flames, " meshes are flames");
    CHECK(flames >= 40);

    constexpr uint32_t kPlayer = 68;
    const modern::ModelMesh& player = meshes->mesh(meshes->kindMesh(kPlayer));
    size_t engines = 0;

    for (size_t i = 0; i < player.partCount; ++i)
    {
        const int32_t engine = meshes->part(player, i).nested;

        for (size_t k = 0; engine >= 0 && k < meshes->mesh(engine).partCount; ++k)
        {
            const int32_t inner = meshes->part(meshes->mesh(engine), k).nested;

            engines += inner >= 0 && flame(inner) ? 1 : 0;
        }
    }

    CHECK(engines == 2);
}

TEST_CASE("modern objects: every cloud of the game as a soft cloud, near, far, from below and above")
{
    Game* g = game();

    if (g == nullptr)
    {
        MESSAGE("REBORN_GAME_DIR not set: skipped");
        return;
    }

    REQUIRE(g->loaded.error == scene::ObjectModelsError::None);

    const std::optional<data::PictureTables> tables = data::readPictureTables(g->folder.file("FSIM.LBB"));

    REQUIRE(tables.has_value());

    auto meshes = std::make_unique<modern::ModelMeshes>();

    meshes->build(g->models, nullptr, nullptr);

    auto objects = std::make_unique<modern::ModernObjects>();

    objects->setModels(&g->models, meshes.get(), &*tables);
    objects->setSmoke(modern::Smoke::Soft);

    auto snapshot = std::make_unique<scene::FrameSnapshot>();

    snapshot->viewDrawn = true;
    snapshot->view = scene::ViewKind::Outside;
    snapshot->camera.pose.axes.axis[0] = {0x4000, 0, 0};
    snapshot->camera.pose.axes.axis[1] = {0, -0x4000, 0};
    snapshot->camera.pose.axes.axis[2] = {0, 0, 0x4000};
    snapshot->camera.rect.set(0, 0, 640, 480);
    snapshot->camera.corners = scene::cockpitCorners(snapshot->camera.rect, 100, 100);
    snapshot->palette.fill(data::Rgb{uint8_t{170}, uint8_t{170}, uint8_t{170}});
    snapshot->timeOfDay.ambient = 0x2000;
    snapshot->cloudLayer = true;

    modern::ModernCamera camera;
    size_t most = 0;

    for (const uint32_t kind : {303u, 304u, 305u, 306u, 307u, 312u, 313u, 314u})
    {
        CAPTURE(kind);
        REQUIRE(g->models.shape(kind) != nullptr);

        for (const int32_t height : {-20000, 0, 20000})
        {
            CAPTURE(height);

            // 60,000 units before the eye, the layer's other clouds beside it.
            snapshot->camera.pose.position = {0x80000, 0x80000, 0x10000};

            for (scene::DrawnCloud& cloud : snapshot->clouds)
            {
                cloud = {kind, {0x80000, 0x80000 + height, 0x10000 + 60000}};
            }

            REQUIRE(camera.place(snapshot->camera, modern::CameraTarget{640, 480, modern::kFieldOfViewOriginal}));
            objects->setSettings(modern::ObjectSettings{1, 1, 3});
            objects->build(*snapshot, camera);
            CHECK(objects->draws().empty());
            REQUIRE(objects->smoke() != nullptr);
            CHECK(objects->smoke()->leftOut() == 0);

            const size_t pieces = objects->smoke()->count();

            CHECK(pieces >= scene::kClouds * 20);
            CHECK(pieces <= scene::kClouds * modern::CloudShape::kMostPieces * 2);
            most = pieces > most ? pieces : most;
        }
    }

    MESSAGE("the most pieces of one cloud: ", most / scene::kClouds);
}

TEST_CASE("modern objects: the models built one by one as they are asked for are those built at once")
{
    Game* g = game();

    if (g == nullptr)
    {
        MESSAGE("REBORN_GAME_DIR not set: skipped");
        return;
    }

    REQUIRE(g->loaded.error == scene::ObjectModelsError::None);

    auto whole = std::make_unique<modern::ModelMeshes>();

    whole->build(g->models, nullptr, nullptr);

    auto meshes = std::make_unique<modern::ModelMeshes>();

    meshes->buildAsNeeded(g->models);
    CHECK(meshes->meshCount() == 0);

    // Asked for from the last kind to the first, twice each: it waits once, and only one that has a model.
    size_t kinds = 0;

    for (uint32_t kind = data::kObjectKinds; kind-- > 0;)
    {
        CHECK(meshes->kindMesh(kind) == -1);
        CHECK(meshes->kindMesh(kind) == -1);
        kinds += g->models.shape(kind) != nullptr ? 1 : 0;
    }

    CHECK(meshes->waiting() == kinds);

    size_t made = 0;

    while (const size_t now = meshes->makeWaiting(1, nullptr, nullptr))
    {
        CHECK(now == 1);
        ++made;
    }

    CHECK(made == kinds);
    CHECK(meshes->waiting() == 0);
    CHECK(meshes->meshCount() == whole->meshCount());
    CHECK(meshes->vertices == whole->vertices);
    CHECK(meshes->triangles == whole->triangles);

    for (uint32_t kind = 0; kind < data::kObjectKinds; ++kind)
    {
        CAPTURE(kind);

        const int32_t one = whole->kindMesh(kind);
        const int32_t other = meshes->kindMesh(kind);

        REQUIRE((one >= 0) == (other >= 0));

        if (one >= 0)
        {
            const modern::ModelMesh& a = whole->mesh(one);
            const modern::ModelMesh& b = meshes->mesh(other);

            CHECK(a.vertexCount == b.vertexCount);
            CHECK(a.indexCount == b.indexCount);
            CHECK(a.levelCount == b.levelCount);
            CHECK(a.entryCount == b.entryCount);
            CHECK(a.partCount == b.partCount);
            CHECK(a.faceCount == b.faceCount);
        }
    }

    for (size_t e = 1; e < meshes->errors.size(); ++e)
    {
        CHECK(meshes->errors[e] == 0);
    }
}

namespace
{
// The map's blocks of a library, each read once.
class LibraryMapFiles final : public sim::MapFiles
{
public:
    explicit LibraryMapFiles(const data::Library& library) : library_(library) {}

    std::span<const uint8_t> mapFile(std::string_view name) override
    {
        auto found = blocks_.find(std::string(name));

        if (found == blocks_.end())
        {
            std::vector<uint8_t> bytes;

            if (const std::optional<data::LibraryEntry> entry = library_.find(name))
            {
                bytes.resize(entry->size);

                if (library_.read(*entry, bytes) != data::LibraryRead::Ok)
                {
                    bytes.clear();
                }
            }

            found = blocks_.emplace(std::string(name), std::move(bytes)).first;
        }

        return found->second;
    }

private:
    const data::Library& library_;
    std::map<std::string, std::vector<uint8_t>> blocks_;
};

class Host final : public sim::FlightHost
{
public:
    void log(std::string_view line) override
    {
        lines += std::string(line) + "\n";
    }

    std::span<uint8_t> memory(size_t size) override
    {
        blocks_.push_back(std::make_unique<uint8_t[]>(size));
        return {blocks_.back().get(), size};
    }

    std::string lines;

private:
    std::vector<std::unique_ptr<uint8_t[]>> blocks_;
};

struct FlightLine
{
    std::string name;
    std::string file;
    bool play = false;
    int64_t steps = -1;
    uint32_t seed = 0;
    std::string keys;
};

std::vector<FlightLine> readFlights(const std::filesystem::path& path)
{
    std::vector<FlightLine> flights;
    const std::optional<std::vector<uint8_t>> bytes = readFile(path);

    if (!bytes)
    {
        return flights;
    }

    std::istringstream text(std::string(bytes->begin(), bytes->end()));
    std::string line;

    while (std::getline(text, line))
    {
        if (!line.empty() && line.back() == '\r')
        {
            line.pop_back();
        }

        if (line.empty() || line[0] == '#')
        {
            continue;
        }

        std::istringstream words(line);
        FlightLine flight;

        words >> flight.name >> flight.file;
        flight.play = flight.file.size() > 4 && flight.file.substr(flight.file.size() - 4) == ".TRK";

        std::string word;

        while (words >> word)
        {
            if (word == "fly")
            {
                // A track's file flown live as a mission, its step records not read.
                flight.play = false;

                continue;
            }

            const size_t equals = word.find('=');
            const std::string key = word.substr(0, equals);
            const std::string value = equals == std::string::npos ? std::string() : word.substr(equals + 1);

            if (key == "steps")
            {
                flight.steps = std::stoll(value);
            }
            else if (key == "seed")
            {
                flight.seed = static_cast<uint32_t>(std::stoul(value, nullptr, 16));
            }
            else if (key == "keys")
            {
                flight.keys = value;
            }
            else if (key == "view")
            {
                const size_t colon = value.find(':');
                const std::string script = colon == std::string::npos ? std::string() : value.substr(colon + 1);

                flight.keys = flight.keys.empty() ? script : flight.keys + "," + script;
            }
        }

        flights.push_back(flight);
    }

    return flights;
}

struct LevelResult
{
    std::string name;
    std::string error;
    uint32_t pictures = 0;
    uint32_t classicModels = 0; // the objects' own models classic drew
    uint32_t found = 0;         // of them, the modern objects' with the same kind and distance (the list's exactly)
    uint32_t same = 0;          // of those, the same level
    uint32_t cellsChecked = 0;  // the cells' objects: classic's distance through the modern meshes' levels
    uint32_t cellsSame = 0;
    uint32_t cellsFound = 0;   // the modern objects' of the same kind within 2 m of classic's distance
    std::string first;         // the first level that differs
    std::string missing;       // classic's models the modern objects have not
    uint32_t shades = 0;       // the models' shaded colour entries checked (flat and lit)
    uint32_t outsideRamp = 0;  // of them, the smooth look's shade outside its ramp at a facing from away to the sun
    uint32_t classicTop = 0;   // of them, classic's brightest shade (facing the sun) the ramp's top
    uint32_t smoothTop = 0;    // of those, the smooth look's within half a shade of the top
    std::string shadeFirst;    // the first entry that does not
    uint32_t cacheChecked = 0; // pictures built again with the cells' cache emptied and with it kept
    uint32_t cacheSame = 0;    // of them, the same draws and marks each time, the kept cache reading no cell
    uint32_t agreedSteps = 0;  // the frames compared are those before it (FrameFlightLimit.h)
    bool notYet = false;       // no frame before it
};

// A flight's pictures at its manifest's steps drawn by classic flat's world (its levels told) and given to the modern
// objects at the original's settings.
class Levels final : public sim::PictureListener
{
public:
    Levels(Game& game, const data::FrameManifest& manifest, LevelResult& result)
        : game_(game), manifest_(manifest), result_(result)
    {
        snapshot_ = std::make_unique<scene::FrameSnapshot>();
        objects_ = std::make_unique<modern::ModernObjects>();
        meshes_ = std::make_unique<modern::ModelMeshes>();
        meshes_->build(game_.models, nullptr, nullptr);
    }

    void firstPicture(sim::World& world) override
    {
        scene_.attach(world, snapshot_.get());
        scene_.firstPicture(world);

        const std::optional<data::PictureTables> tables = data::readPictureTables(game_.folder.file("FSIM.LBB"));

        if (!tables)
        {
            result_.error = "no picture's tables";
            return;
        }

        tables_ = *tables;
        files_ = std::make_unique<LibraryMapFiles>(world.demoMap ? world.game.demoMapLibrary : world.game.mapLibrary);
        blocks_ = std::make_unique<scene::TerrainBlocks>(*files_);
        draw_ =
            std::make_unique<render::classic::WorldDraw>(tables_, *blocks_, std::span<const uint8_t>(), &game_.models);
        draw_->setLevelFunction(&Levels::told, this);

        const data::Settings settings = data::readSettings(game_.folder.file(data::kSettingsName));

        objectDetail_ = settings.read ? settings.objectDetail : tables_.objectDetail;
        objects_->setModels(&game_.models, meshes_.get(), &tables_);
        objects_->setMap(files_.get());
        objects_->setSettings(modern::ObjectSettings{1, 1, objectDetail_});
        objects_->recordLevels(true);
        target_.assign(640 * 480, 0);
    }

    void picture(sim::World& world) override
    {
        scene_.picture(world);
    }

    void pictureEnd(sim::World& world, bool coloursChanged) override
    {
        scene_.pictureEnd(world, coloursChanged);

        if (!draw_ || !snapshot_->viewDrawn || !snapshot_->worldDrawn)
        {
            return;
        }

        for (size_t i = 0; i < manifest_.count(); ++i)
        {
            if (manifest_.entry(i).step == snapshot_->step && !done_[snapshot_->step])
            {
                done_[snapshot_->step] = true;
                compare();
            }
        }
    }

private:
    // Each model's shaded colour entries at the frame's light: the smooth look's shade within the ramp from facing away
    // to facing the sun, and where classic's index facing the sun (the original's arithmetic: the ambient and the
    // sun's light added in 16 bits, times the brightness >> 14, render/classic's shadedColour) is the ramp's top, the
    // smooth look's within half a shade of it.
    void shades(const sim::TimeOfDayState& t)
    {
        namespace x86 = core::x86;
        const std::span<const modern::ShadeEntry> entries = objects_->entries();

        for (const modern::ModelDraw& d : objects_->draws())
        {
            if (d.shadow != modern::ShadowMode::None)
            {
                continue;
            }

            for (size_t i = d.firstEntry; i < size_t{d.firstEntry} + d.entryCount && i < entries.size(); ++i)
            {
                const modern::ShadeEntry& e = entries[i];

                if (e.kind < 1.5f || e.kind > 3.5f)
                {
                    continue;
                }

                ++result_.shades;

                const float top = e.base + 256.0f * e.scale - 1.0f;
                const float away = modern::entryShade(e, t.ambient, t.sunLight, -1.0f, true);
                const float facing = modern::entryShade(e, t.ambient, t.sunLight, 1.0f, true);

                if (away < e.base || facing > top || away > facing)
                {
                    ++result_.outsideRamp;
                }

                int32_t light = static_cast<int32_t>(e.value);

                if (e.kind > 2.5f)
                {
                    const int16_t sum = x86::add(t.ambient, t.sunLight);
                    const auto brightness = static_cast<int32_t>(e.value * 16384.0f + 0.5f);

                    light = static_cast<int16_t>(x86::sar(x86::mul(int32_t{sum}, brightness), 14));
                }

                const auto offset = static_cast<int32_t>(e.base) - modern::kEngineColourBase;
                const uint32_t ramp = offset == 0x10 ? 0u : static_cast<uint32_t>((offset >> 4) - 2);
                const uint8_t classic = render::classic::shadedColour(ramp, light, modern::kEngineColourBase);

                if (static_cast<float>(classic) != top)
                {
                    continue;
                }

                ++result_.classicTop;

                if (facing >= top - 0.5f)
                {
                    ++result_.smoothTop;
                }
                else if (result_.shadeFirst.empty())
                {
                    result_.shadeFirst = "step " + std::to_string(snapshot_->step) + ": classic " +
                                         std::to_string(classic) + ", smooth " + std::to_string(facing);
                }
            }
        }
    }

    // The cells' cache changes no picture: the same objects built with the cache emptied (the map set again) and
    // again with it kept (then no cell read from the map), and their draws and marks the same.
    void cache(const scene::FrameSnapshot& s, const modern::ModernCamera& camera)
    {
        const auto same = [](const modern::ModelDraw& a, const modern::ModelDraw& b)
        {
            const auto vec = [](const modern::Vec3& u, const modern::Vec3& v)
            { return u.x == v.x && u.y == v.y && u.z == v.z; };

            return a.mesh == b.mesh && a.level == b.level && a.shadow == b.shadow && a.object == b.object &&
                   vec(a.origin, b.origin) && vec(a.axes[0], b.axes[0]) && vec(a.axes[2], b.axes[2]) &&
                   a.entryCount == b.entryCount;
        };

        const std::vector<modern::ModelDraw> first(objects_->draws().begin(), objects_->draws().end());
        const size_t marks = objects_->marks().size();

        const auto check = [&]
        {
            const std::span<const modern::ModelDraw> again = objects_->draws();
            bool equal = again.size() == first.size() && objects_->marks().size() == marks;

            for (size_t i = 0; equal && i < again.size(); ++i)
            {
                equal = same(again[i], first[i]);
            }

            return equal;
        };

        // Each build again from the drawing's generator where the picture's began (a part's flutter draws from it).
        objects_->setMap(files_.get());
        objects_->repeatDrawSeed();
        objects_->build(s, camera);

        // (The map's camera, up to thousands of km high, may reach no cell to read.)
        const bool emptied = check() && (objects_->report().cellsRead > 0 || s.view == scene::ViewKind::Map);

        objects_->repeatDrawSeed();
        objects_->build(s, camera);

        const bool kept = check() && objects_->report().cellsRead == 0;

        ++result_.cacheChecked;
        result_.cacheSame += emptied && kept ? 1 : 0;
    }

    static void told(void* context, const render::classic::ModelLevelChoice& choice)
    {
        static_cast<Levels*>(context)->classic_.push_back(choice);
    }

    void compare()
    {
        const scene::FrameSnapshot& s = *snapshot_;
        const scene::ViewCamera& c = s.camera;
        const sim::TimeOfDayState& t = s.timeOfDay;
        render::classic::WorldView view;

        view.pose = c.pose;
        view.left = c.rect.left;
        view.top = c.rect.top;
        view.width = c.rect.width;
        view.height = c.rect.height;
        view.right = c.rect.right;
        view.bottom = c.rect.bottom;
        view.cornerLeft = c.corners.left;
        view.cornerTop = c.corners.top;
        view.cornerRight = c.corners.right;
        view.cornerBottom = c.corners.bottom;
        view.cornerDistance = c.corners.distance;
        view.cameraFlags = t.cameraFlags;
        view.sunDirection = t.sunDirection;
        view.sunLight = t.sunLight;
        view.ambient = t.ambient;
        view.sunHeight = t.sunHeight;
        view.cloudLayer = s.cloudLayer;
        view.cloudHeight = s.cloudHeight;
        view.objects = std::span<const scene::DrawnObject>(s.objects.data(), s.objectCount);
        view.trails = std::span<const scene::DrawnTrail>(s.trails.data(), s.trailCount);
        view.cells = std::span<const scene::DrawnCell>(s.cells.data(), s.cellCount);
        view.cellEntries = std::span<const scene::DrawnCellEntry>(s.cellEntries.data(), s.cellEntryCount);
        view.unitWords = std::span<const int16_t>(s.unitWords.data(), s.unitWordCount);
        view.hiddenId = s.view == scene::ViewKind::Cockpit ? s.camera.subject.id : uint16_t{0};
        view.clock = s.stepClock;
        view.objectDetail = objectDetail_;
        classic_.clear();

        render::classic::Rasteriser raster;

        raster.setTarget({target_.data(), static_cast<uint32_t>(target_.size()), 640});

        render::classic::Painter painter(raster, nullptr);

        (void)draw_->draw(view, painter);

        modern::ModernCamera camera;

        if (!camera.place(c, modern::CameraTarget{640, 480, modern::kFieldOfViewOriginal}))
        {
            result_.error = "the modern camera cannot be placed at step " + std::to_string(s.step);
            return;
        }

        objects_->build(s, camera);
        ++result_.pictures;
        cache(s, camera);
        shades(t);

        std::vector<modern::LevelChoice> ours(objects_->levels().begin(), objects_->levels().end());
        std::vector<bool> used(ours.size(), false);

        std::stable_sort(classic_.begin(), classic_.end(),
                         [](const render::classic::ModelLevelChoice& a, const render::classic::ModelLevelChoice& b)
                         { return a.lodDistance < b.lodDistance; });

        for (const render::classic::ModelLevelChoice& theirs : classic_)
        {
            ++result_.classicModels;

            bool matched = false;

            for (size_t k = 0; k < ours.size() && !matched; ++k)
            {
                if (used[k] || ours[k].cell || ours[k].kind != theirs.kind ||
                    static_cast<uint16_t>(ours[k].lodDistance) != theirs.lodDistance)
                {
                    continue;
                }

                used[k] = true;
                matched = true;
                ++result_.found;

                if (ours[k].level == theirs.level)
                {
                    ++result_.same;
                }
                else if (result_.first.empty())
                {
                    result_.first = "step " + std::to_string(s.step) + " kind " + std::to_string(theirs.kind) +
                                    " distance " + std::to_string(theirs.lodDistance) + ": classic " +
                                    std::to_string(theirs.level) + ", modern " + std::to_string(ours[k].level);
                }
            }

            if (!matched)
            {
                // A cell's object (its distance measured in the cell's frame): classic's distance through the
                // modern mesh's levels.
                // Of the same kind, the nearest within 2 m; failing that the nearest above within 4 m: classic's
                // distance is made of 16-bit products each cut down by its shift, so in a turned view (the cockpit
                // panned to the mirrors) it lies up to 4 below the float one. Classic's in rising order (below), so
                // those of one kind close together take ours in the same order. (Its level is checked from classic's
                // own distance below.)
                size_t best = ours.size();
                int32_t bestApart = 3;

                for (size_t k = 0; k < ours.size(); ++k)
                {
                    int32_t apart = ours[k].lodDistance - static_cast<int32_t>(theirs.lodDistance);

                    apart = apart < 0 ? -apart : apart;

                    if (!used[k] && ours[k].cell && ours[k].kind == theirs.kind && apart < bestApart)
                    {
                        best = k;
                        bestApart = apart;
                    }
                }

                int32_t nearestAbove = 5;

                for (size_t k = 0; k < ours.size() && bestApart == 3; ++k)
                {
                    const int32_t above = ours[k].lodDistance - static_cast<int32_t>(theirs.lodDistance);

                    if (!used[k] && ours[k].cell && ours[k].kind == theirs.kind && above > 0 && above < nearestAbove)
                    {
                        best = k;
                        nearestAbove = above;
                    }
                }

                const bool foundCell = best < ours.size();

                if (foundCell)
                {
                    used[best] = true;
                    ++result_.cellsFound;
                }

                if (!foundCell && result_.missing.size() < 2000)
                {
                    result_.missing += " [step " + std::to_string(s.step) + " kind " + std::to_string(theirs.kind) +
                                       " lod " + std::to_string(theirs.lodDistance) + " ours:";

                    for (const modern::LevelChoice& o : ours)
                    {
                        if (o.kind == theirs.kind)
                        {
                            result_.missing += " " + std::to_string(o.lodDistance);
                        }
                    }

                    result_.missing += "]";
                }

                const int32_t mesh = meshes_->kindMesh(theirs.kind);

                if (mesh >= 0)
                {
                    ++result_.cellsChecked;

                    const modern::ModelMesh& model = meshes_->mesh(mesh);
                    const int32_t chosen = meshes_->chooseLevel(model, static_cast<float>(theirs.lodDistance), false);
                    const int32_t level = meshes_->level(model, static_cast<size_t>(chosen)).own;

                    if (level == theirs.level)
                    {
                        ++result_.cellsSame;
                    }
                    else if (result_.first.empty())
                    {
                        result_.first = "step " + std::to_string(s.step) + " a cell's kind " +
                                        std::to_string(theirs.kind) + ": classic " + std::to_string(theirs.level) +
                                        ", modern " + std::to_string(level);
                    }
                }
            }
        }
    }

    Game& game_;
    const data::FrameManifest& manifest_;
    LevelResult& result_;
    scene::Scene scene_;
    std::unique_ptr<scene::FrameSnapshot> snapshot_;
    data::PictureTables tables_{};
    std::unique_ptr<LibraryMapFiles> files_;
    std::unique_ptr<scene::TerrainBlocks> blocks_;
    std::unique_ptr<render::classic::WorldDraw> draw_;
    std::unique_ptr<modern::ModelMeshes> meshes_;
    std::unique_ptr<modern::ModernObjects> objects_;
    std::vector<render::classic::ModelLevelChoice> classic_;
    std::vector<uint8_t> target_;
    std::map<uint32_t, bool> done_;
    int32_t objectDetail_ = 3;
};

LevelResult runLevels(Game& game, const FlightLine& line, const std::filesystem::path& framesFolder)
{
    LevelResult result;

    result.name = line.name;

    const std::optional<std::vector<uint8_t>> manifestBytes =
        readFile(framesFolder / line.name / "run1" / "manifest.txt");

    if (!manifestBytes)
    {
        result.error = "no run1/manifest.txt";
        return result;
    }

    // Only the frames of the steps the flight's simulation agrees to (FrameFlightLimit.h).
    result.agreedSteps = reborn::test::agreedSteps(line.name);

    const std::string manifestText = reborn::test::framesCompared(
        std::string(manifestBytes->begin(), manifestBytes->end()), line.name, result.agreedSteps);

    if (manifestText.find("\nstep ") == std::string::npos && manifestText.rfind("step ", 0) != 0)
    {
        result.notYet = true;
        return result;
    }

    auto manifest = std::make_unique<data::FrameManifest>();

    if (manifest->parse(manifestText) != data::FrameManifestError::None)
    {
        result.error = "run1/manifest.txt cannot be read";
        return result;
    }

    std::optional<std::vector<uint8_t>> file = readFile(gameDir() / "MISSION" / line.file);

    if (!file)
    {
        file = readFile(gameDir() / line.file);
    }

    if (!file)
    {
        result.error = "no " + line.file;
        return result;
    }

    Folder files;
    Host host;
    Levels levels(game, *manifest, result);
    sim::FlightSetup setup;

    setup.play = line.play;
    setup.path = line.file;
    setup.file = *file;
    setup.keys = line.keys;
    setup.steps = line.steps;
    setup.seed = line.seed;
    setup.split = 0;
    setup.writer = "reborn-tests 1";
    setup.pictures = &levels;
    setup.drawnPrediction = false;
    setup.mirrors = reborn::test::mirrorsFlight(line.name) ? sim::MirrorsUse::On : sim::MirrorsUse::Off;

    const sim::FlightOutcome outcome = sim::runFlight(files, setup, host);

    if (outcome.exitCode != 0)
    {
        result.error = "the flight did not run: " + host.lines;
    }

    return result;
}
} // namespace

TEST_CASE("modern objects: the level of detail at the original's settings is classic flat's at the reference frames")
{
    Game* g = game();

    if (g == nullptr || kTracesDir == nullptr)
    {
        MESSAGE("skipped: no game folder or traces folder (REBORN_GAME_DIR, REBORN_TRACES_DIR)");
        return;
    }

    REQUIRE(g->loaded.error == scene::ObjectModelsError::None);

    const std::filesystem::path framesFolder = std::filesystem::path(kTracesDir) / "frames";
    const std::vector<FlightLine> flights = readFlights(framesFolder / "flights.txt");

    if (flights.empty())
    {
        MESSAGE("skipped: no reference frames (", framesFolder.string(), "/flights.txt)");
        return;
    }

    uint32_t classicTop = 0;

    for (const FlightLine& flight : flights)
    {
        const LevelResult r = runLevels(*g, flight, framesFolder);

        if (r.notYet)
        {
            MESSAGE(r.name, ": no frame before step ", r.agreedSteps, ", where its simulation stops agreeing");
            continue;
        }

        MESSAGE(r.name, ": ", r.pictures, " pictures, classic drew ", r.classicModels,
                " objects' models; the object "
                "list's found ",
                r.found, ", the same level ", r.same, "; the cells' found ", r.cellsFound, ", their levels the same ",
                r.cellsSame, " of ", r.cellsChecked,
                (r.first.empty() ? std::string() : "; first different: " + r.first));
        CHECK_MESSAGE(r.error.empty(), r.name, ": ", r.error);
        CHECK(r.pictures > 0);
        CHECK(r.same == r.found);
        CHECK(r.cellsSame == r.cellsChecked);
        CHECK_MESSAGE(r.found + r.cellsFound == r.classicModels, r.name, " not found:", r.missing);
        MESSAGE(r.name, ": ", r.shades, " shaded colours, classic's at the ramp's top ", r.classicTop,
                ", the smooth look's ", r.smoothTop);
        CHECK(r.outsideRamp == 0);
        CHECK(r.cacheChecked == r.pictures);
        CHECK(r.cacheSame == r.cacheChecked);
        CHECK_MESSAGE(r.smoothTop == r.classicTop, r.name, ": ", r.shadeFirst);
        classicTop += r.classicTop;
    }

    // The Su-27's white faces lit by day reach the top in the reference flights.
    CHECK(classicTop > 0);
}

namespace
{
// The mission's ground units, which live in the flight's cells and not in the map's file: SHIP1.MIS flown headless,
// at one picture a camera placed near a unit with antennae (its state words) and both renderers' objects built with
// the flight's changed cells and without them.
struct UnitsResult
{
    std::string error;
    uint32_t cells = 0;       // the snapshot's changed cells
    uint32_t entries = 0;     // their objects
    uint32_t units = 0;       // of them, with state words
    uint32_t classicWith = 0; // classic's models with the flight's cells, and without them
    uint32_t classicWithout = 0;
    uint32_t modernWith = 0; // the modern objects' cells' models, with and without
    uint32_t modernWithout = 0;
    bool checked = false;
};

class UnitsDrawn final : public sim::PictureListener
{
public:
    UnitsDrawn(Game& game, uint32_t step, UnitsResult& result) : game_(game), step_(step), result_(result)
    {
        snapshot_ = std::make_unique<scene::FrameSnapshot>();
        objects_ = std::make_unique<modern::ModernObjects>();
        meshes_ = std::make_unique<modern::ModelMeshes>();
        meshes_->build(game_.models, nullptr, nullptr);
    }

    void firstPicture(sim::World& world) override
    {
        scene_.attach(world, snapshot_.get());
        scene_.firstPicture(world);

        const std::optional<data::PictureTables> tables = data::readPictureTables(game_.folder.file("FSIM.LBB"));

        if (!tables)
        {
            result_.error = "no picture's tables";
            return;
        }

        tables_ = *tables;
        files_ = std::make_unique<LibraryMapFiles>(world.demoMap ? world.game.demoMapLibrary : world.game.mapLibrary);
        blocks_ = std::make_unique<scene::TerrainBlocks>(*files_);
        draw_ =
            std::make_unique<render::classic::WorldDraw>(tables_, *blocks_, std::span<const uint8_t>(), &game_.models);
        draw_->setLevelFunction(&UnitsDrawn::told, this);
        objects_->setModels(&game_.models, meshes_.get(), &tables_);
        objects_->setMap(files_.get());
        objects_->setSettings(modern::ObjectSettings{1, 1, 3});
        target_.assign(640 * 480, 0);
    }

    void picture(sim::World& world) override
    {
        scene_.picture(world);
    }

    void pictureEnd(sim::World& world, bool coloursChanged) override
    {
        scene_.pictureEnd(world, coloursChanged);

        if (draw_ && snapshot_->viewDrawn && snapshot_->worldDrawn && snapshot_->step >= step_ && !result_.checked)
        {
            result_.checked = true;
            check();
        }
    }

private:
    static void told(void* context, const render::classic::ModelLevelChoice&)
    {
        ++static_cast<UnitsDrawn*>(context)->told_;
    }

    uint32_t classic(const scene::FrameSnapshot& s, const core::fixed::Pose& pose, bool withCells)
    {
        const scene::ViewCamera& c = s.camera;
        const sim::TimeOfDayState& t = s.timeOfDay;
        render::classic::WorldView view;

        view.pose = pose;
        view.left = c.rect.left;
        view.top = c.rect.top;
        view.width = c.rect.width;
        view.height = c.rect.height;
        view.right = c.rect.right;
        view.bottom = c.rect.bottom;
        view.cornerLeft = c.corners.left;
        view.cornerTop = c.corners.top;
        view.cornerRight = c.corners.right;
        view.cornerBottom = c.corners.bottom;
        view.cornerDistance = c.corners.distance;
        view.cameraFlags = t.cameraFlags;
        view.sunDirection = t.sunDirection;
        view.sunLight = t.sunLight;
        view.ambient = t.ambient;
        view.sunHeight = t.sunHeight;
        view.cloudLayer = s.cloudLayer;
        view.cloudHeight = s.cloudHeight;

        if (withCells)
        {
            view.cells = std::span<const scene::DrawnCell>(s.cells.data(), s.cellCount);
            view.cellEntries = std::span<const scene::DrawnCellEntry>(s.cellEntries.data(), s.cellEntryCount);
            view.unitWords = std::span<const int16_t>(s.unitWords.data(), s.unitWordCount);
        }

        view.clock = s.stepClock;
        view.objectDetail = 3;
        told_ = 0;

        render::classic::Rasteriser raster;

        raster.setTarget({target_.data(), static_cast<uint32_t>(target_.size()), 640});

        render::classic::Painter painter(raster, nullptr);

        (void)draw_->draw(view, painter);

        return told_;
    }

    void check()
    {
        scene::FrameSnapshot& s = *snapshot_;

        result_.cells = static_cast<uint32_t>(s.cellCount);
        result_.entries = static_cast<uint32_t>(s.cellEntryCount);

        const scene::DrawnCell* unitCell = nullptr;
        const scene::DrawnCellEntry* unit = nullptr;

        for (size_t i = 0; i < s.cellCount; ++i)
        {
            const scene::DrawnCell& cell = s.cells[i];

            for (uint32_t k = 0; k < cell.count; ++k)
            {
                const scene::DrawnCellEntry& entry = s.cellEntries[size_t{cell.first} + k];

                if (entry.stateCount == 0)
                {
                    continue;
                }

                ++result_.units;

                if (unit == nullptr)
                {
                    unit = &entry;
                    unitCell = &cell;
                }
            }
        }

        if (unit == nullptr)
        {
            result_.error = "no unit with state words in the flight's cells";
            return;
        }

        // The camera 600 m behind and 150 m above the unit, looking at it.
        const core::fixed::Vector3i at{(int32_t{unitCell->x} << 17) + 0x10000 + int32_t{unit->x} * 8,
                                       int32_t{unit->y} * 8,
                                       (int32_t{unitCell->z} << 17) + 0x10000 + int32_t{unit->z} * 8};
        core::fixed::Pose pose;

        pose.position = {at.x, at.y + 4800, at.z - 19200};
        pose.axes = core::fixed::lookAlong(core::fixed::Vector3s{0, -4800 / 4, 19200 / 4},
                                           core::fixed::Vector3s{0, -0x4000, 0}, 0xFF, core::fixed::Vector3s{});
        result_.classicWith = classic(s, pose, true);
        result_.classicWithout = classic(s, pose, false);

        scene::ViewCamera camera = s.camera;

        camera.pose = pose;

        modern::ModernCamera modernCamera;

        if (!modernCamera.place(camera, modern::CameraTarget{640, 480, modern::kFieldOfViewOriginal}))
        {
            result_.error = "the modern camera cannot be placed";
            return;
        }

        const scene::ViewCamera kept = s.camera;

        s.camera = camera;
        objects_->build(s, modernCamera);
        result_.modernWith = objects_->report().cellObjects;

        const size_t cells = s.cellCount;

        s.cellCount = 0;
        objects_->build(s, modernCamera);
        result_.modernWithout = objects_->report().cellObjects;
        s.cellCount = cells;
        s.camera = kept;
    }

    Game& game_;
    uint32_t step_;
    UnitsResult& result_;
    scene::Scene scene_;
    std::unique_ptr<scene::FrameSnapshot> snapshot_;
    data::PictureTables tables_{};
    std::unique_ptr<LibraryMapFiles> files_;
    std::unique_ptr<scene::TerrainBlocks> blocks_;
    std::unique_ptr<render::classic::WorldDraw> draw_;
    std::unique_ptr<modern::ModelMeshes> meshes_;
    std::unique_ptr<modern::ModernObjects> objects_;
    std::vector<uint8_t> target_;
    uint32_t told_ = 0;
};
} // namespace

TEST_CASE("modern objects: the map's lamps at night glow from farther than their objects are drawn")
{
    Game* g = game();

    if (g == nullptr)
    {
        MESSAGE("skipped: no game folder (REBORN_GAME_DIR)");
        return;
    }

    REQUIRE(g->loaded.error == scene::ObjectModelsError::None);

    const std::optional<data::PictureTables> tables = data::readPictureTables(g->folder.file("FSIM.LBB"));

    REQUIRE(tables.has_value());

    LibraryMapFiles files(g->data.mapLibrary);
    auto meshes = std::make_unique<modern::ModelMeshes>();

    meshes->build(g->models, nullptr, nullptr);

    auto objects = std::make_unique<modern::ModernObjects>();

    objects->setModels(&g->models, meshes.get(), &*tables);
    objects->setMap(&files);
    objects->setSettings(modern::ObjectSettings{1, 1, 3});

    // From 300 m above the ground, 6 km south of each airfield, looking north at 1:00 (the night's camera flags).
    auto s = std::make_unique<scene::FrameSnapshot>();

    s->viewDrawn = true;
    s->view = scene::ViewKind::Outside;
    s->camera.pose.axes.axis[0] = {0x4000, 0, 0};
    s->camera.pose.axes.axis[1] = {0, -0x4000, 0};
    s->camera.pose.axes.axis[2] = {0, 0, 0x4000};
    s->camera.rect.set(0, 0, 640, 480);
    s->camera.corners = scene::cockpitCorners(s->camera.rect, 100, 100);

    size_t places = 0;
    size_t lamps = 0;
    size_t past = 0;

    for (const data::AirfieldData& airfield : g->data.tables.airfields)
    {
        if (airfield.length == 0)
        {
            continue;
        }

        ++places;
        s->camera.pose.position = {airfield.position.x, airfield.position.y + 300 * 32,
                                   airfield.position.z - 6000 * 32};

        modern::ModernCamera camera;

        camera.place(s->camera, modern::CameraTarget{640, 480, modern::kFieldOfViewOriginal});
        objects->setLook(modern::Look::Smooth);
        objects->setLamps(false);
        objects->build(*s, camera);

        const uint32_t models = objects->report().cellObjects;
        const size_t draws = objects->draws().size();

        CHECK(objects->lamps().empty());
        objects->setLamps(true);
        objects->build(*s, camera);
        CHECK(objects->report().cellObjects == models);
        CHECK(objects->draws().size() == draws);
        CHECK(objects->report().leftOut == 0);
        lamps += objects->lamps().size();

        for (const modern::LampDraw& lamp : objects->lamps())
        {
            past += lamp.at.z > 5000.0f * 32.0f ? 1 : 0;
        }

        objects->setLook(modern::Look::Flat);
        objects->build(*s, camera);
        CHECK(objects->lamps().empty());
        CHECK(objects->draws().size() == draws);
    }

    MESSAGE(places, " airfields, ", lamps, " lamps, ", past, " of them past 5 km");
    CHECK(places > 0);
    CHECK(lamps > 0);
    CHECK(past > 0);
}

TEST_CASE("objects: the mission's ground units drawn from the flight's cells by both renderers")
{
    Game* g = game();

    if (g == nullptr)
    {
        MESSAGE("skipped: no game folder (REBORN_GAME_DIR)");
        return;
    }

    REQUIRE(g->loaded.error == scene::ObjectModelsError::None);

    const std::optional<std::vector<uint8_t>> file = readFile(gameDir() / "MISSION" / "SHIP1.MIS");

    if (!file)
    {
        MESSAGE("skipped: no MISSION/SHIP1.MIS");
        return;
    }

    UnitsResult result;
    Folder files;
    Host host;
    UnitsDrawn units(*g, 40, result);
    sim::FlightSetup setup;

    setup.path = "SHIP1.MIS";
    setup.file = *file;
    setup.steps = 60;
    setup.seed = 1234;
    setup.split = 0;
    setup.writer = "reborn-tests 1";
    setup.pictures = &units;
    setup.drawnPrediction = false;

    const sim::FlightOutcome outcome = sim::runFlight(files, setup, host);

    REQUIRE_MESSAGE(outcome.exitCode == 0, host.lines);
    REQUIRE(result.checked);
    REQUIRE_MESSAGE(result.error.empty(), result.error);
    MESSAGE("SHIP1: ", result.cells, " changed cells, ", result.entries, " objects, ", result.units,
            " with state words; classic's models ", result.classicWith, " (without the flight's cells ",
            result.classicWithout, "), the modern cells' models ", result.modernWith, " (without ",
            result.modernWithout, ")");
    CHECK(result.cells > 0);
    CHECK(result.units > 0);
    CHECK(result.classicWith > result.classicWithout);
    CHECK(result.modernWith > result.modernWithout);
}
