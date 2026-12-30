// scene's ground meshes (src/scene/GroundMeshes.h) on the game's map (the desktop, with the game folder as
// REBORN_GAME_DIR and the reference traces as REBORN_TRACES_DIR; without them the cases say so and pass): every chunk
// of MAP.LBB and MAP0.LBB made, and the drawn surface under the points the references' player flew over against sim's
// Ground (.claude/docs/scene.md "The ground's meshes").
#define _CRT_SECURE_NO_WARNINGS // std::fopen, as the other platforms have it
#include "data/FileLookup.h"
#include "data/Library.h"
#include "data/PictureTables.h"
#include "data/Trace.h"
#include "render/modern/HillRelief.h"
#include "scene/GroundMeshes.h"
#include "scene/PictureLooks.h"
#include "sim/Ground.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

using namespace reborn;
using namespace reborn::data;

namespace
{
#if defined(REBORN_GAME_DIR_STRING)
const char* const kGameDir = REBORN_GAME_DIR_STRING;
#else
const char* kGameDir = nullptr; // not const: MSVC 14.44 (VS 2022) warns C4127 on a constant test
#endif
#if defined(REBORN_TRACES_DIR_STRING)
const char* const kTracesDir = REBORN_TRACES_DIR_STRING;
#else
const char* kTracesDir = nullptr; // not const: MSVC 14.44 (VS 2022) warns C4127 on a constant test
#endif

std::optional<std::vector<uint8_t>> readFile(const std::string& path)
{
    std::FILE* file = std::fopen(path.c_str(), "rb");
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

// The map's blocks read from a library, each once.
class LibraryMapFiles final : public sim::MapFiles
{
public:
    bool open(const std::string& path)
    {
        std::optional<std::vector<uint8_t>> bytes = readFile(path);
        if (!bytes)
        {
            return false;
        }
        bytes_ = std::move(*bytes);
        return library_.open(bytes_) == LibraryError::None;
    }
    std::span<const uint8_t> mapFile(std::string_view name) override
    {
        const std::string key(name);
        auto kept = files_.find(key);
        if (kept == files_.end())
        {
            std::vector<uint8_t> file;
            if (const std::optional<LibraryEntry> entry = library_.find(name))
            {
                file.resize(entry->size);
                REQUIRE(library_.read(*entry, file) == LibraryRead::Ok);
            }
            kept = files_.emplace(key, std::move(file)).first;
        }
        return kept->second;
    }
    const Library& library() const
    {
        return library_;
    }

private:
    std::vector<uint8_t> bytes_;
    Library library_;
    std::map<std::string, std::vector<uint8_t>> files_;
};

// A chunk made: the builder's output kept.
struct Chunk
{
    std::vector<scene::GroundVertex> vertices;
    std::vector<uint32_t> indices;
    size_t flat = 0;
    scene::GroundCounts counts;
    size_t contestedIndices = 0;
    std::vector<scene::ContestedFace> contested;
    std::vector<scene::FaceRivals> rivals;
    bool present = false;
};

double millisecondsSince(std::chrono::steady_clock::time_point start)
{
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
}

struct Maker
{
    explicit Maker(const PictureTables& tables)
    {
        builder->setTables(tables);
    }
    std::unique_ptr<scene::GroundChunkBuilder> builder = std::make_unique<scene::GroundChunkBuilder>();
    std::vector<scene::GroundVertex> vertices = std::vector<scene::GroundVertex>(1 << 18);
    std::vector<uint32_t> indices = std::vector<uint32_t>(1 << 20);
    double slowestStep = 0.0; // ms: the longest addSubBlock or finish
    std::vector<uint32_t> scratch = std::vector<uint32_t>(1 << 20);

    Chunk make(LibraryMapFiles& files, uint16_t z, uint16_t x)
    {
        Chunk chunk;
        builder->begin(z, x, vertices, indices);
        MapRegion region;
        const std::span<const uint8_t> regionBytes = files.mapFile(mapFileName(z, x, MapLevel::Region).view());
        if (!regionBytes.empty())
        {
            REQUIRE(region.open(regionBytes) == MapError::None);
            builder->addRegion(region);
            chunk.present = true;
        }
        for (int s = 0; s < 16; ++s)
        {
            const uint16_t bz = static_cast<uint16_t>(z + 4 * (s & 3));
            const uint16_t bx = static_cast<uint16_t>(x + 4 * (s >> 2));
            const std::span<const uint8_t> bytes = files.mapFile(mapFileName(bz, bx, MapLevel::SubBlock).view());
            if (bytes.empty())
            {
                continue;
            }
            MapSubBlock sub;
            REQUIRE(sub.open(bytes) == MapError::None);
            const auto start = std::chrono::steady_clock::now();
            builder->addSubBlock(bz, bx, sub);
            slowestStep = std::max(slowestStep, millisecondsSince(start));
            const auto next = std::chrono::steady_clock::now();
            builder->findRivals();
            slowestStep = std::max(slowestStep, millisecondsSince(next));
            chunk.present = true;
        }
        const auto start = std::chrono::steady_clock::now();
        builder->finish(scratch);
        slowestStep = std::max(slowestStep, millisecondsSince(start));
        chunk.vertices.assign(vertices.begin(), vertices.begin() + static_cast<ptrdiff_t>(builder->vertexCount()));
        chunk.indices.assign(indices.begin(), indices.begin() + static_cast<ptrdiff_t>(builder->indexCount()));
        chunk.flat = builder->flatIndexCount();
        chunk.counts = builder->counts();
        chunk.contestedIndices = builder->contestedIndexCount();
        chunk.contested.assign(builder->contested().begin(), builder->contested().end());
        chunk.rivals.assign(builder->rivals().begin(), builder->rivals().end());
        return chunk;
    }
};

std::optional<PictureTables> gameTables()
{
    const std::optional<std::vector<uint8_t>> fsim = readFile(std::string(kGameDir) + "/FSIM.LBB");
    REQUIRE(fsim.has_value());
    return readPictureTables(*fsim);
}

} // namespace

TEST_CASE("ground meshes game: every chunk of both maps made")
{
    if (kGameDir == nullptr)
    {
        MESSAGE("skipped: no game folder (REBORN_GAME_DIR)");
        return;
    }
    const std::optional<PictureTables> tables = gameTables();
    REQUIRE(tables.has_value());
    Maker maker(*tables);
    for (const std::string_view name : {kMapLibraryName, kDemoMapLibraryName})
    {
        auto files = std::make_unique<LibraryMapFiles>();
        REQUIRE(files->open(std::string(kGameDir) + "/" + std::string(name)));
        // The regions named by any block of the library.
        std::set<std::pair<uint16_t, uint16_t>> regions;
        for (uint16_t e = 0; e < files->library().count(); ++e)
        {
            const LibraryEntry entry = files->library().entry(e); // (the name is a view into it)
            const std::string_view file = entry.nameView();
            if (file.size() < 10 || file.substr(file.size() - 4) != ".map")
            {
                continue;
            }
            const auto hex = [&](size_t at)
            {
                uint32_t v = 0;
                for (size_t i = 0; i < 3; ++i)
                {
                    const char c = file[at + i];
                    v = v * 16 + static_cast<uint32_t>(c <= '9' ? c - '0' : c - 'a' + 10);
                }
                return static_cast<uint16_t>(v << 4);
            };
            regions.insert({hex(0), hex(3)});
        }
        scene::GroundCounts total;
        size_t chunks = 0;
        size_t mostVertices = 0;
        size_t mostIndices = 0;
        size_t contested = 0;
        size_t rivals = 0;
        size_t mostContested = 0;
        size_t mostRivals = 0;
        uint32_t mostLayers = 0;
        double slowestMs = 0.0;
        for (const auto& [z, x] : regions)
        {
            const auto start = std::chrono::steady_clock::now();
            const Chunk chunk = maker.make(*files, z, x);
            const double ms = millisecondsSince(start);
            slowestMs = ms > slowestMs ? ms : slowestMs;
            CHECK(chunk.present);
            CHECK_FALSE(chunk.counts.full);
            ++chunks;
            mostVertices = chunk.vertices.size() > mostVertices ? chunk.vertices.size() : mostVertices;
            mostIndices = chunk.indices.size() > mostIndices ? chunk.indices.size() : mostIndices;
            contested += chunk.contested.size();
            rivals += chunk.rivals.size();
            mostContested = chunk.contested.size() > mostContested ? chunk.contested.size() : mostContested;
            mostRivals = chunk.rivals.size() > mostRivals ? chunk.rivals.size() : mostRivals;
            std::vector<int32_t> keys(chunk.contested.size());
            std::vector<uint8_t> layers(chunk.contested.size());
            const uint32_t used = scene::contestedLayers(chunk.contested, chunk.rivals, nullptr, keys, layers);
            mostLayers = used > mostLayers ? used : mostLayers;
            total.polygons += chunk.counts.polygons;
            total.polygonsLeftOut += chunk.counts.polygonsLeftOut;
            total.polygonsForced += chunk.counts.polygonsForced;
            total.points += chunk.counts.points;
            total.styleOneDots += chunk.counts.styleOneDots;
            total.meshes += chunk.counts.meshes;
            total.meshFaces += chunk.counts.meshFaces;
            total.meshFacesTurning += chunk.counts.meshFacesTurning;
            total.meshFacesForced += chunk.counts.meshFacesForced;
            total.meshSkirts += chunk.counts.meshSkirts;
            total.subBlocks += chunk.counts.subBlocks;
            total.cells += chunk.counts.cells;
            // The sea level's layers in order, the meshes after them; the regions' tiles' polygons all the sea's
            // (the sea past the map's last regions takes its style, render-modern.md "The ground").
            for (size_t i = 0; i < chunk.flat; ++i)
            {
                const scene::GroundVertex& v = chunk.vertices[chunk.indices[i]];
                CHECK(v.kind < 2.5f);
                CHECK((v.kind < -0.5f) == (v.kind < 0.5f && v.style == static_cast<float>(scene::kStyleAlwaysFilled)));
                if (v.kind == 0.0f && v.levelOrRadius == 0.0f)
                {
                    CHECK(v.style == static_cast<float>(scene::kStyleSea));
                }
            }
            for (size_t i = chunk.flat; i < chunk.indices.size(); ++i)
            {
                CHECK(chunk.vertices[chunk.indices[i]].kind > 2.5f);
            }
        }
        MESSAGE(name, ": ", chunks, " chunks, ", total.subBlocks, " sub-blocks, ", total.cells, " cells' tiles; ",
                total.polygons, " polygons filled (", total.polygonsForced, " forced, ", total.polygonsLeftOut,
                " left out), ", total.points, " points, ", total.styleOneDots, " dots of style 1, ", total.meshes,
                " meshes of ", total.meshFaces, " faces (", total.meshFacesTurning, " turning back, ",
                total.meshFacesForced, " forced), ", total.meshSkirts, " skirts; ", contested, " contested faces in ",
                rivals, " pairs of rivals, at most ", mostContested, " and ", mostRivals, " a chunk, in at most ",
                mostLayers, " layers; at most ", mostVertices, " vertices and ", mostIndices,
                " indices a chunk; the slowest made in ", slowestMs, " ms, its longest step ", maker.slowestStep,
                " ms");
        // SCE 1.5 (recorded 2026-12-20): the same polygons in both maps, their meshes apart.
        const bool demo = name == kDemoMapLibraryName;
        CHECK(chunks == 155);
        CHECK(total.subBlocks == 525);
        CHECK(total.meshes == (demo ? 929u : 834u));
        CHECK(total.meshFaces == (demo ? 10947u : 16651u));
        CHECK(total.meshSkirts == (demo ? 6980u : 7567u));
        // The faces whose outline turns back, and those in almost one plane with others (recorded 2026-12-25).
        CHECK(total.meshFacesTurning == (demo ? 494u : 394u));
        CHECK(total.meshFacesForced == (demo ? 14u : 1u));
        CHECK(contested == (demo ? 4390u : 6513u));
        CHECK(rivals == (demo ? 3254u : 4476u));
        CHECK(mostLayers <= 10);
        CHECK(total.polygonsForced == 0);
        CHECK(total.polygons + total.polygonsLeftOut == 1135 + 617 + 12635);
        CHECK(mostVertices < scene::GroundChunkBuilder::kChunkVertices);
        CHECK(mostIndices < scene::GroundChunkBuilder::kChunkIndices);
    }
}

TEST_CASE("ground meshes game: the drawn surface under the references' player is sim's ground")
{
    if (kGameDir == nullptr || kTracesDir == nullptr)
    {
        MESSAGE("skipped: no game folder (REBORN_GAME_DIR) or reference traces (REBORN_TRACES_DIR)");
        return;
    }
    const std::optional<PictureTables> tables = gameTables();
    REQUIRE(tables.has_value());
    Maker maker(*tables);
    auto files = std::make_unique<LibraryMapFiles>();
    REQUIRE(files->open(std::string(kGameDir) + "/" + std::string(kMapLibraryName)));
    auto ground = std::make_unique<sim::Ground>(*files);
    std::map<std::pair<uint16_t, uint16_t>, Chunk> chunks;
    size_t points = 0;
    size_t onMeshes = 0;
    size_t unseen = 0;
    double worst = 0.0;
    for (const std::string flight : {"T_FTOFF_CLIMB-a", "T_FREEF_TURNS-a", "AIR1-a", "SWEEP1-a"})
    {
        const std::optional<std::vector<uint8_t>> bytes = readFile(std::string(kTracesDir) + "/" + flight + ".trace");
        REQUIRE_MESSAGE(bytes.has_value(), flight);
        TraceReader reader;
        REQUIRE(reader.open(*bytes) == TraceError::None);
        const TraceFieldTable& objects = reader.objectFields();
        const TraceField id = objects.field(*objects.find("id"));
        const TraceField px = objects.field(*objects.find("position.x"));
        const TraceField pz = objects.field(*objects.find("position.z"));
        TraceCursor cursor = reader.steps();
        TraceStep step;
        while (cursor.next(step))
        {
            for (uint32_t i = 0; i < step.objectCount; ++i)
            {
                if (traceValue(id, step.object(i)).asInt() != 1) // the player in the four references
                {
                    continue;
                }
                const int32_t z = static_cast<int32_t>(traceValue(pz, step.object(i)).asInt());
                const int32_t x = static_cast<int32_t>(traceValue(px, step.object(i)).asInt());
                const uint16_t rz = mapBlockCorner(mapBlockOf(z), MapLevel::Region);
                const uint16_t rx = mapBlockCorner(mapBlockOf(x), MapLevel::Region);
                auto chunk = chunks.find({rz, rx});
                if (chunk == chunks.end())
                {
                    chunk = chunks.emplace(std::make_pair(rz, rx), maker.make(*files, rz, rx)).first;
                }
                // The point the sim looks at: whole metres from the sub-block's centre (its >> 5).
                const uint16_t sz = mapBlockOf(z);
                const uint16_t sx = mapBlockOf(x);
                const int64_t subZ = mapBlockCentre(sz, MapLevel::SubBlock);
                const int64_t subX = mapBlockCentre(sx, MapLevel::SubBlock);
                const int64_t metreZ = (int64_t{z} - subZ) >> 5;
                const int64_t metreX = (int64_t{x} - subX) >> 5;
                const float atZ = static_cast<float>(subZ - mapBlockCentre(rz, MapLevel::Region)) / 32.0f +
                                  static_cast<float>(metreZ);
                const float atX = static_cast<float>(subX - mapBlockCentre(rx, MapLevel::Region)) / 32.0f +
                                  static_cast<float>(metreX);
                float drawn = 0.0f;
                const bool mesh = scene::drawnMeshHeight(
                    chunk->second.vertices,
                    std::span<const uint32_t>(chunk->second.indices).subspan(chunk->second.flat), atX, atZ, drawn);
                const sim::GroundHeight simHeight = ground->height(z, x);
                REQUIRE(simHeight.fault == core::x86::DivisionFault::None);
                ++points;
                onMeshes += mesh ? 1 : 0;
                if (mesh && simHeight.height == 0 && drawn > 0.5f)
                {
                    // The original's own look does not see the face drawn there (its outline's test refuses it):
                    // the original draws it, and its sim flies through.
                    MapSubBlock sub;
                    REQUIRE(sub.open(files->mapFile(mapFileName(sz, sx, MapLevel::SubBlock).view())) ==
                            MapError::None);
                    TerrainItemCursor items = sub.tile().items();
                    TerrainItem item;
                    while (items.next(item))
                    {
                        if (item.classId == MapClass::Mesh)
                        {
                            CHECK_FALSE(sim::meshHeightAt(item.mesh(), static_cast<int16_t>(metreZ),
                                                          static_cast<int16_t>(metreX))
                                            .found);
                        }
                    }
                    ++unseen;
                    continue;
                }
                // The sim's heights are whole metres (its plane's offset truncated toward 0) on a face's plane by its
                // stored normal through its first corner; the drawn faces go through all their corners.
                const double difference = static_cast<double>(drawn) - simHeight.height / 32.0;
                const double size = difference < 0 ? -difference : difference;
                worst = size > worst ? size : worst;
                CHECK_MESSAGE(size < 1.25, flight << " step " << step.number << ": drawn " << drawn << " m, sim "
                                                 << simHeight.height / 32.0 << " m");
            }
        }
    }
    MESSAGE(points, " points of the references' player, ", onMeshes, " over a mesh: the drawn surface at most ",
            worst, " m from sim's ground (whole metres); ", unseen, " where the original's own look sees no face");
    // Recorded 2026-12-20: T_FTOFF_CLIMB's climb over a plateau's top the original's look never finds.
    CHECK(unseen == 16);
}

TEST_CASE("ground meshes game: the hills' light and colour joined over the pieces' and the regions' borders")
{
    if (kGameDir == nullptr)
    {
        MESSAGE("skipped: no game folder (REBORN_GAME_DIR)");
        return;
    }
    const std::optional<PictureTables> tables = gameTables();
    REQUIRE(tables.has_value());
    Maker maker(*tables);
    auto seams = std::make_unique<render::modern::HillSeams>();
    auto files = std::make_unique<LibraryMapFiles>();
    REQUIRE(files->open(std::string(kGameDir) + "/" + std::string(kMapLibraryName)));
    size_t mostPlaces = 0;
    size_t mostNeighbours = 0;
    double slowestMs = 0.0;
    size_t borders = 0;  // near faces' corners within a metre of one of the next region's
    double before = 0.0; // how far their normals are from one another, added up
    double after = 0.0;
    std::map<std::pair<int, int>, std::vector<scene::GroundVertex>> kept[2];
    for (int z = -10; z < 10; ++z)
    {
        for (int x = -10; x < 10; ++x)
        {
            const uint16_t blockZ = static_cast<uint16_t>(z * 16);
            const uint16_t blockX = static_cast<uint16_t>(x * 16);
            seams->begin();
            for (int s = 0; s < 36; ++s)
            {
                const int bz = 4 * (s % 6) - 4;
                const int bx = 4 * (s / 6) - 4;
                if (bz >= 0 && bz < 16 && bx >= 0 && bx < 16)
                {
                    continue;
                }
                const uint16_t nz = static_cast<uint16_t>(blockZ + bz);
                const uint16_t nx = static_cast<uint16_t>(blockX + bx);
                const std::span<const uint8_t> bytes = files->mapFile(mapFileName(nz, nx, MapLevel::SubBlock).view());
                MapSubBlock sub;
                if (bytes.empty() || sub.open(bytes) != MapError::None)
                {
                    continue;
                }
                maker.builder->begin(blockZ, blockX, maker.vertices, maker.indices);
                maker.builder->addNeighbour(nz, nx, sub);
                maker.builder->finish(maker.scratch);
                CHECK(maker.builder->flatIndexCount() == 0);
                CHECK(maker.builder->contestedIndexCount() == 0);
                seams->addNeighbours({maker.vertices.data(), maker.builder->vertexCount()},
                                     {maker.indices.data(), maker.builder->meshIndexCount()});
            }
            Chunk chunk = maker.make(*files, blockZ, blockX);
            if (!chunk.present)
            {
                continue;
            }
            kept[0][{z, x}] = chunk.vertices;
            const auto start = std::chrono::steady_clock::now();
            std::vector<uint32_t> placeOf(chunk.vertices.size());
            seams->findPlaces(chunk.vertices, placeOf);
            seams->gather(chunk.vertices, std::span(chunk.indices).subspan(chunk.flat));
            seams->apply(chunk.vertices, placeOf);
            slowestMs = std::max(slowestMs, millisecondsSince(start));
            CHECK_FALSE(seams->full());
            mostPlaces = std::max(mostPlaces, seams->placeCount());
            mostNeighbours = std::max(mostNeighbours, seams->neighbourCount());
            kept[1][{z, x}] = chunk.vertices;
        }
    }
    constexpr float kNear = static_cast<float>(scene::GroundKind::MeshNear);
    for (const auto& [place, corners] : kept[0])
    {
        for (const auto& [dz, dx] : {std::pair{0, 1}, {1, 0}})
        {
            const auto beside = kept[0].find({place.first + dz, place.second + dx});
            if (beside == kept[0].end())
            {
                continue;
            }
            const auto& mine = kept[1][place];
            const auto& theirs = kept[1][beside->first];
            for (size_t i = 0; i < corners.size(); ++i)
            {
                const scene::GroundVertex& a = corners[i];
                if (a.kind != kNear || (dx != 0 ? a.x : a.z) < 30000.0f)
                {
                    continue;
                }
                for (size_t k = 0; k < beside->second.size(); ++k)
                {
                    const scene::GroundVertex& b = beside->second[k];
                    if (b.kind != kNear || std::abs(b.x + 65536.0f * static_cast<float>(dx) - a.x) > 1.0f ||
                        std::abs(b.z + 65536.0f * static_cast<float>(dz) - a.z) > 1.0f || std::abs(b.y - a.y) > 1.0f)
                    {
                        continue;
                    }
                    const auto apart = [](const scene::GroundVertex& m, const scene::GroundVertex& n)
                    {
                        return std::sqrt((m.nx - n.nx) * (m.nx - n.nx) + (m.ny - n.ny) * (m.ny - n.ny) +
                                         (m.nz - n.nz) * (m.nz - n.nz));
                    };
                    ++borders;
                    before += apart(a, b);
                    after += apart(mine[i], theirs[k]);
                }
            }
        }
    }
    MESSAGE(kept[0].size(), " regions, at most ", mostPlaces, " places and ", mostNeighbours,
            " neighbours' triangles, the slowest ", slowestMs, " ms; ", borders, " corners at a region's border, ",
            before / static_cast<double>(borders), " apart before, ", after / static_cast<double>(borders), " after");
    CHECK(borders == 301);
    CHECK(after < 0.1 * before); // recorded 2026-12-29: 0.213 and 0.018 a corner
}
