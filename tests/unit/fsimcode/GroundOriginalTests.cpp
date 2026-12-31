// sim's ground against the original's own routines, run from the player's FSIM.LBB (Windows x86, with the game folder
// given to CMake as REBORN_GAME_DIR; without it the cases say so and pass): a mesh's height under a point, the ground's
// height and a region's coarse height over millions of points of both maps, and meshes and height tables made here
// with any values (.claude/docs/map.md "Tests"). The original finds its blocks in its cache of map blocks: the tests
// fill that cache beforehand with the blocks in the original's memory layout, so nothing is loaded and no file is read.
#include "data/FileLookup.h"
#include "data/Library.h"
#include "data/Map.h"
#include "sim/Ground.h"
#include "sim/MapCells.h"
#include "unit/data/MapSample.h"
#include "unit/fsimcode/OriginalImage.h"

#include <doctest/doctest.h>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

using namespace reborn::data;
using namespace reborn::sim;
using reborn::core::fixed::Vector3i;
using reborn::core::x86::DivisionFault;
using reborn::test::MapBytes;
using reborn::test::OriginalImage;
using reborn::test::OriginalResult;
using reborn::test::SampleFace;
using reborn::test::SampleMesh;

namespace
{
// The routines' and globals' places in SCE 1.5's FSIM.LBB.
constexpr uint32_t kMeshHeightAt = 0x401D00;  // this (mesh; short* height, z, x): 1 and the height, or 0
constexpr uint32_t kTerrainHeight = 0x412AF0; // cdecl (z, x)
constexpr uint32_t kRegionHeight = 0x412BF0;  // cdecl (position {x, y, z}*, detail)
constexpr uint32_t kLog = 0x41C6B0;           // cdecl (format, ...): the "AltRegion = %ld" message
constexpr uint32_t kBlockHash = 0x4659D0;     // 256 chains of the map blocks' slots
constexpr uint32_t kMeshVtable = 0x45E188;    // the items' vtables: slot 1 their class number
constexpr uint32_t kPolygonVtable = 0x45E1B8;
constexpr uint32_t kPointsVtable = 0x45E1D0;
constexpr uint32_t kMeshClassId = 0x413990;
constexpr uint32_t kPolygonClassId = 0x4139B0;
constexpr uint32_t kPointsClassId = 0x413900;
constexpr uint32_t kGroundQueryInit = 0x4030E0; // this (query 0x28 bytes, filter at +0x1A null; centre*, radius, flags)
constexpr uint32_t kGroundQueryNext = 0x403150; // this (query): the entry's object, or 0; the distance at +0x24
constexpr uint32_t kLineOfSight = 0x4127A0;     // cdecl (from {x, y, z}*, to*, hit* or null): 1 free, 0 met
constexpr uint32_t kSegmentHit = 0x412CE0;      // cdecl (from {x, y, z}*, to*, hit*): the fraction, or -1
constexpr uint32_t kMeshHitSegment = 0x401E50;  // this (mesh; from (z, x, y)*, to*, limit, hit* or null)
constexpr uint32_t kSegmentHitsBox = 0x416DE0;  // cdecl (min (z, x, y)*, max*, from*, to*, hit* or null)
constexpr uint32_t kOriginalKinds = 0x47E9A8;   // the kinds: 0x12 bytes each, their flags at +0xA

class Random
{
public:
    uint32_t next()
    {
        state_ ^= state_ << 13;
        state_ ^= state_ >> 17;
        state_ ^= state_ << 5;

        return state_;
    }

    int32_t range(int32_t low, int32_t high) // low..high
    {
        return low + static_cast<int32_t>(next() % static_cast<uint32_t>(high - low + 1));
    }

private:
    uint32_t state_ = 0x6C8E9CF5u;
};

class Comparison
{
public:
    explicit Comparison(const char* name) : name_(name) {}
    void same(bool equal, const char* what)
    {
        ++calls_;

        if (!equal && differences_++ == 0)
        {
            first_ = what;
        }
    }

    uint64_t calls() const
    {
        return calls_;
    }

    void check() const
    {
        MESSAGE(std::string(name_) << ": " << calls_ << " calls");

        if (differences_ != 0)
        {
            MESSAGE(std::string(name_) << ": " << differences_ << " differences, the first: " << first_);
        }

        CHECK(differences_ == 0);
    }

private:
    const char* name_;
    uint64_t calls_ = 0;
    uint64_t differences_ = 0;
    std::string first_;
};

std::optional<std::vector<uint8_t>> readFile(const std::string& path)
{
    std::FILE* file = nullptr;

    if (fopen_s(&file, path.c_str(), "rb") != 0 || file == nullptr)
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

uint32_t address(const void* p)
{
    return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p));
}

// The original's memory: the blocks as its loader makes them, and its cache of blocks filled with them.
class OriginalMap
{
public:
    explicit OriginalMap(OriginalImage& image) : image_(image)
    {
        std::memset(image_.bytesAt(kBlockHash), 0, 256 * 4);
    }

    // A tile as the original keeps it: the records' lengths 2 more (the vtable in place of the class number).
    uint8_t* tile(const TerrainTile& tile)
    {
        if (!tile.present())
        {
            return nullptr;
        }

        std::vector<uint8_t> bytes(8, 0);

        bytes[4] = static_cast<uint8_t>(tile.count());
        bytes[5] = static_cast<uint8_t>(tile.count() >> 8);

        TerrainItemCursor items = tile.items();
        TerrainItem item;

        while (items.next(item))
        {
            const uint16_t length = static_cast<uint16_t>(item.bytes.size() + 2);

            bytes.push_back(static_cast<uint8_t>(length));
            bytes.push_back(static_cast<uint8_t>(length >> 8));

            const uint32_t vtable = address(image_.bytesAt(item.classId == MapClass::Mesh      ? kMeshVtable
                                                           : item.classId == MapClass::Polygon ? kPolygonVtable
                                                                                               : kPointsVtable));

            for (int i = 0; i < 4; ++i)
            {
                bytes.push_back(static_cast<uint8_t>(vtable >> (8 * i)));
            }

            bytes.insert(bytes.end(), item.bytes.begin() + 2, item.bytes.end());
        }

        return keep(bytes);
    }

    // A mesh item alone, as the original keeps it (the vtable before its bytes after the class number).
    uint8_t* mesh(std::span<const uint8_t> item)
    {
        std::vector<uint8_t> bytes(4, 0);
        const uint32_t vtable = address(image_.bytesAt(kMeshVtable));

        std::memcpy(bytes.data(), &vtable, 4);
        bytes.insert(bytes.end(), item.begin() + 2, item.end());

        return keep(bytes);
    }

    void region(uint16_t z, uint16_t x, const MapRegion* region)
    {
        uint8_t* data = nullptr;

        if (region != nullptr)
        {
            std::vector<uint8_t> block(0xE, 0);

            block[4] = static_cast<uint8_t>(region->flags());

            if (region->hasHeights())
            {
                std::vector<uint8_t> heights(sizeof(RegionHeightsRecord));

                std::memcpy(heights.data(), &region->heights(), heights.size());

                const uint32_t at = address(keep(heights));

                std::memcpy(block.data() + 6, &at, 4);
            }

            const uint32_t tileAt = address(tile(region->tile()));

            std::memcpy(block.data() + 0xA, &tileAt, 4);
            data = keep(block);
        }

        slot(z, x, 0, data);
    }

    void subBlock(uint16_t z, uint16_t x, const MapSubBlock* subBlock)
    {
        uint8_t* data = nullptr;

        if (subBlock != nullptr)
        {
            std::vector<uint8_t> block(0x8A, 0);
            const uint32_t tileAt = address(tile(subBlock->tile()));

            std::memcpy(block.data() + 6, &tileAt, 4);

            for (size_t c = 0; c < MapSubBlock::kCells; ++c)
            {
                const uint32_t cellTile = address(tile(subBlock->cell(c).tile));

                std::memcpy(block.data() + 0xA + 8 * c, &cellTile, 4);
            }

            data = keep(block);
        }

        slot(z, x, 2, data);
    }

    // A sub-block whose cells hold the lists given (their addresses, 0: none) and no tiles.
    void subBlockObjects(uint16_t z, uint16_t x, const std::array<uint32_t, MapSubBlock::kCells>& lists)
    {
        std::vector<uint8_t> block(0x8A, 0);

        for (size_t c = 0; c < MapSubBlock::kCells; ++c)
        {
            std::memcpy(block.data() + 0xE + 8 * c, &lists[c], 4);
        }

        slot(z, x, 2, keep(block));
    }

    // A cell's list in the original's layout (a vtable never called, count, capacity, next, then 0x10 bytes an entry:
    // z, x, y, kind, heading, health, object).
    uint32_t cellObjects(const CellList& list, const MapCells& cells, const std::vector<uint32_t>& objects)
    {
        std::vector<uint8_t> bytes(0xA + 0x10 * static_cast<size_t>(list.capacity), 0);

        std::memcpy(bytes.data() + 4, &list.count, 2);
        std::memcpy(bytes.data() + 6, &list.capacity, 2);
        std::memcpy(bytes.data() + 8, &list.next, 2);

        for (int32_t i = 0; i < list.capacity; ++i)
        {
            const CellEntry& e = const_cast<MapCells&>(cells).entry(list, i);
            uint8_t* at = bytes.data() + 0xA + 0x10 * static_cast<size_t>(i);

            std::memcpy(at + 0, &e.z, 2);
            std::memcpy(at + 2, &e.x, 2);
            std::memcpy(at + 4, &e.y, 2);
            std::memcpy(at + 6, &e.kind, 2);
            std::memcpy(at + 8, &e.heading, 2);
            std::memcpy(at + 0xA, &e.health, 2);
            std::memcpy(at + 0xC, &objects[static_cast<size_t>(i)], 4);
        }

        return address(keep(bytes));
    }

private:
    uint8_t* keep(const std::vector<uint8_t>& bytes)
    {
        kept_.push_back(std::make_unique<uint8_t[]>(bytes.size() + 16));
        std::memcpy(kept_.back().get(), bytes.data(), bytes.size());

        return kept_.back().get();
    }

    // A slot of the cache (0x12 bytes) at the head of its chain: next, held, level, z, x, objects, last use, data.
    void slot(uint16_t z, uint16_t x, uint8_t level, uint8_t* data)
    {
        std::vector<uint8_t> slot(0x12, 0);

        slot[5] = level;
        std::memcpy(slot.data() + 6, &z, 2);
        std::memcpy(slot.data() + 8, &x, 2);

        const uint32_t dataAt = address(data);

        std::memcpy(slot.data() + 0xE, &dataAt, 4);

        const uint32_t chain =
            static_cast<uint32_t>(static_cast<int16_t>(x) * 32 + level + static_cast<int16_t>(z)) & 0xFF;
        uint8_t* head = image_.bytesAt(kBlockHash + 4 * chain);

        std::memcpy(slot.data(), head, 4);

        const uint32_t at = address(keep(slot));

        std::memcpy(head, &at, 4);
    }

    OriginalImage& image_;
    std::vector<std::unique_ptr<uint8_t[]>> kept_;
};

// A map library's files by name, each read once; also files given by the tests.
class TestMapFiles final : public MapFiles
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

    void add(const std::string& name, std::span<const uint8_t> bytes)
    {
        files_[name].assign(bytes.begin(), bytes.end());
    }

    std::span<const uint8_t> mapFile(std::string_view name) override
    {
        const std::string key(name);
        auto kept = files_.find(key);

        if (kept == files_.end())
        {
            std::vector<uint8_t> file;

            if (library_.isOpen())
            {
                if (const std::optional<LibraryEntry> entry = library_.find(name))
                {
                    file.resize(entry->size);
                    library_.read(*entry, file);
                }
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

struct Original
{
    OriginalImage image;
    std::string error;
};

Original& original()
{
    static Original* loaded = []
    {
        Original* o = new Original;
        const std::string folder = reborn::test::gameFolder();

        if (folder.empty())
        {
            o->error = "no game folder (REBORN_GAME_DIR)";
            return o;
        }

        if (!o->image.load(folder + "/FSIM.LBB"))
        {
            o->error = o->image.error();
            return o;
        }

        // The message of a coarse height out of 0..2000 m: a plain return (it only logs).
        *o->image.bytesAt(kLog) = 0xC3;

        return o;
    }();

    return *loaded;
}

bool available()
{
    if (!original().error.empty())
    {
        MESSAGE("skipped: " << original().error);
        return false;
    }

    return true;
}

// The original's height of a mesh it keeps at `mesh` under (z, x).
MeshHeight originalMeshHeight(uint8_t* mesh, int16_t z, int16_t x)
{
    int16_t height = 0x5A5A;
    const uint32_t args[3] = {address(&height), static_cast<uint32_t>(static_cast<uint16_t>(z)),
                              static_cast<uint32_t>(static_cast<uint16_t>(x))};
    const OriginalResult r = original().image.callThis(kMeshHeightAt, address(mesh), args, 3);
    MeshHeight result;

    if (r.exception == EXCEPTION_INT_DIVIDE_BY_ZERO)
    {
        result.fault = DivisionFault::DivideByZero;
    }
    else if (r.exception == EXCEPTION_INT_OVERFLOW)
    {
        result.fault = DivisionFault::QuotientTooLarge;
    }
    else if (r.exception != 0)
    {
        result.fault = static_cast<DivisionFault>(0xFF);
    }
    else if ((r.eax & 0xFFFF) != 0)
    {
        result.found = true;
        result.height = height;
    }

    return result;
}

bool sameMeshHeight(const MeshHeight& a, const MeshHeight& b)
{
    return a.found == b.found && a.fault == b.fault && (!a.found || a.height == b.height);
}

std::string describe(const char* what, int32_t z, int32_t x, int64_t original, int64_t ours)
{
    char text[200];

    std::snprintf(text, sizeof text, "%s at (%d, %d): original %lld, ours %lld", what, z, x,
                  static_cast<long long>(original), static_cast<long long>(ours));

    return text;
}

int64_t meshValue(const MeshHeight& h)
{
    return h.fault != DivisionFault::None ? -1000000 - static_cast<int>(h.fault) : (h.found ? h.height : -999999);
}

// A point near a mesh: inside its box or a little outside, on a vertex, or by an edge.
void pointNear(Random& random, const TerrainMesh& mesh, int16_t& z, int16_t& x)
{
    const TerrainMeshRecord& head = mesh.head();

    switch (random.next() % 4)
    {
    case 0: // a vertex
    {
        const MapVertexRecord v = mesh.vertex(random.range(0, head.vertexCount - 1));

        z = static_cast<int16_t>(v.z + random.range(-1, 1));
        x = static_cast<int16_t>(v.x + random.range(-1, 1));

        break;
    }

    case 1: // between two corners of a face
    {
        const MeshFace face = mesh.face(random.range(0, head.faceEnd - 1));
        const MapVertexRecord a = mesh.vertex(face.corner(random.range(0, face.count - 1)));
        const MapVertexRecord b = mesh.vertex(face.corner(random.range(0, face.count - 1)));
        const int32_t t = random.range(0, 16);

        z = static_cast<int16_t>(a.z + (b.z - a.z) * t / 16);
        x = static_cast<int16_t>(a.x + (b.x - a.x) * t / 16);

        break;
    }

    default: // the box and a margin
        z = static_cast<int16_t>(random.range(head.boxMin[0] - 20, head.boxMax[0] + 20));
        x = static_cast<int16_t>(random.range(head.boxMin[1] - 20, head.boxMax[1] + 20));
        break;
    }
}

struct LoadedMap
{
    TestMapFiles files;
    std::vector<std::pair<uint16_t, uint16_t>> regions; // the regions' corners
};

// The map's library, its regions and their sub-blocks put into the original's cache (and the regions around them as
// absent).
bool loadMap(std::string_view libraryName, LoadedMap& map, OriginalMap& memory)
{
    if (!map.files.open(reborn::test::gameFolder() + "/" + std::string(libraryName)))
    {
        return false;
    }

    int32_t lowZ = 0x7FFF, highZ = -0x8000, lowX = 0x7FFF, highX = -0x8000;
    const Library& library = map.files.library();

    for (uint16_t i = 0; i < library.count(); ++i)
    {
        const std::string name(library.entry(i).nameView());

        if (name.size() != 10)
        {
            continue;
        }

        const int32_t z = static_cast<int16_t>(std::stoi(name.substr(0, 3), nullptr, 16) << 4);
        const int32_t x = static_cast<int16_t>(std::stoi(name.substr(3, 3), nullptr, 16) << 4);

        map.regions.push_back({static_cast<uint16_t>(z), static_cast<uint16_t>(x)});
        lowZ = std::min(lowZ, z);
        highZ = std::max(highZ, z);
        lowX = std::min(lowX, x);
        highX = std::max(highX, x);
    }

    for (int32_t z = lowZ - 16; z <= highZ + 16; z += 16)
    {
        for (int32_t x = lowX - 16; x <= highX + 16; x += 16)
        {
            const uint16_t rz = static_cast<uint16_t>(z);
            const uint16_t rx = static_cast<uint16_t>(x);
            const std::span<const uint8_t> regionFile = map.files.mapFile(mapFileName(rz, rx, MapLevel::Region).view());
            auto region = std::make_unique<MapRegion>();
            const bool haveRegion = !regionFile.empty() && region->open(regionFile) == MapError::None;

            memory.region(rz, rx, haveRegion ? region.get() : nullptr);

            for (uint16_t sub = 0; sub < 16; ++sub)
            {
                const uint16_t sz = static_cast<uint16_t>(rz + 4 * (sub & 3));
                const uint16_t sx = static_cast<uint16_t>(rx + (sub & 0xC));
                const std::span<const uint8_t> file = map.files.mapFile(mapFileName(sz, sx, MapLevel::SubBlock).view());
                auto block = std::make_unique<MapSubBlock>();
                const bool have = !file.empty() && block->open(file) == MapError::None;

                memory.subBlock(sz, sx, have ? block.get() : nullptr);
            }
        }
    }

    return true;
}
} // namespace

TEST_CASE("original: the items' vtables give the class numbers the ground asks")
{
    if (!available())
    {
        return;
    }

    OriginalImage& image = original().image;

    for (const auto [vtable, classId] :
         {std::pair{kMeshVtable, kMeshClassId}, {kPolygonVtable, kPolygonClassId}, {kPointsVtable, kPointsClassId}})
    {
        uint32_t slot = 0;

        std::memcpy(&slot, image.bytesAt(vtable + 4), 4);
        CHECK(slot == address(image.at(classId)));
    }
}

TEST_CASE("original: every mesh of both maps, its height under points near it")
{
    if (!available())
    {
        return;
    }

    Comparison compare("mesh height (game meshes)");
    Random random;

    for (const std::string_view libraryName : {kMapLibraryName, kDemoMapLibraryName})
    {
        OriginalMap memory(original().image);
        TestMapFiles files;

        REQUIRE(files.open(reborn::test::gameFolder() + "/" + std::string(libraryName)));

        const Library& library = files.library();

        for (uint16_t i = 0; i < library.count(); ++i)
        {
            const std::string name(library.entry(i).nameView());

            if (name.size() != 11)
            {
                continue;
            }

            MapSubBlock block;

            REQUIRE(block.open(files.mapFile(name)) == MapError::None);

            TerrainItemCursor items = block.tile().items();
            TerrainItem item;

            while (items.next(item))
            {
                if (item.classId != MapClass::Mesh)
                {
                    continue;
                }

                const TerrainMesh mesh = item.mesh();
                uint8_t* kept = memory.mesh(item.bytes);

                for (int n = 0; n < 2000; ++n)
                {
                    int16_t z = 0;
                    int16_t x = 0;

                    pointNear(random, mesh, z, x);

                    const MeshHeight theirs = originalMeshHeight(kept, z, x);
                    const MeshHeight ours = meshHeightAt(mesh, z, x);

                    if (sameMeshHeight(theirs, ours))
                    {
                        compare.same(true, "");
                    }
                    else
                    {
                        compare.same(false, describe(name.c_str(), z, x, meshValue(theirs), meshValue(ours)).c_str());
                    }
                }
            }
        }
    }

    compare.check();
    CHECK(compare.calls() > 3000000);
}

TEST_CASE("original: meshes made here with any values")
{
    if (!available())
    {
        return;
    }

    Comparison compare("mesh height (made meshes)");
    Random random;
    OriginalMap memory(original().image);
    static MapBytes bytes;
    size_t faults = 0;
    size_t found = 0;

    for (int m = 0; m < 3000; ++m)
    {
        SampleMesh sample;

        // Small meshes, near meshes and meshes over the whole 16-bit range.
        const int32_t spread = m % 3 == 0 ? 40 : (m % 3 == 1 ? 3000 : 32767);
        const int32_t centreZ = random.range(-32768 + spread, 32767 - spread);
        const int32_t centreX = random.range(-32768 + spread, 32767 - spread);

        sample.vertexCount = 0;

        const size_t vertices = static_cast<size_t>(random.range(3, 12));

        for (size_t v = 0; v < vertices; ++v)
        {
            sample.vertex(static_cast<int16_t>(centreZ + random.range(-spread, spread)),
                          static_cast<int16_t>(centreX + random.range(-spread, spread)),
                          static_cast<int16_t>(random.next()));
        }

        const size_t faces = static_cast<size_t>(random.range(1, 12));

        for (size_t f = 0; f < faces; ++f)
        {
            SampleFace face;

            for (int16_t& n : face.normal)
            {
                const uint32_t pick = random.next() % 8;

                n = pick == 0 ? 0 : (pick == 1 ? -1 : (pick == 2 ? -32768 : static_cast<int16_t>(random.next())));
            }

            face.count = static_cast<uint8_t>(random.range(3, 8));

            // Faces of a group start at the same vertex.
            const int16_t first = f > 0 && random.next() % 2 == 0
                                      ? sample.faces[f - 1].corners[0]
                                      : static_cast<int16_t>(random.range(0, static_cast<int32_t>(vertices) - 1));

            face.corners[0] = first;

            for (uint8_t k = 1; k < face.count; ++k)
            {
                face.corners[k] = static_cast<int16_t>(random.range(0, static_cast<int32_t>(vertices) - 1));
            }

            sample.faces[sample.faceCount++] = face;
        }

        sample.faceEndFar = static_cast<int16_t>(random.range(0, static_cast<int32_t>(faces) - 1));
        sample.faceEndLow = sample.faceEndFar;

        const uint32_t radius = random.next() % 4;

        sample.faceRadius = radius == 0
                                ? static_cast<int16_t>(random.next())
                                : static_cast<int16_t>(random.range(0, spread * 2 > 32767 ? 32767 : spread * 2));
        bytes.clear();
        bytes.mesh(sample);

        const std::span<const uint8_t> item = bytes.bytes().subspan(2);
        TerrainMesh mesh;

        REQUIRE(mesh.open(item) == MapError::None);

        uint8_t* kept = memory.mesh(item);

        for (int n = 0; n < 1000; ++n)
        {
            int16_t z = 0;
            int16_t x = 0;

            if (n % 10 == 0)
            {
                z = static_cast<int16_t>(random.next());
                x = static_cast<int16_t>(random.next());
            }
            else
            {
                pointNear(random, mesh, z, x);
            }

            const MeshHeight theirs = originalMeshHeight(kept, z, x);
            const MeshHeight ours = meshHeightAt(mesh, z, x);

            faults += ours.fault != DivisionFault::None ? 1 : 0;
            found += ours.found ? 1 : 0;
            compare.same(
                sameMeshHeight(theirs, ours),
                sameMeshHeight(theirs, ours) ? "" : describe("made", z, x, meshValue(theirs), meshValue(ours)).c_str());
        }
    }

    MESSAGE(found << " found, " << faults << " division faults");
    CHECK(found > 100000);
    CHECK(faults > 100);
    compare.check();
}

TEST_CASE("original: the ground's height over both maps")
{
    if (!available())
    {
        return;
    }

    Comparison compare("ground height");
    Random random;
    size_t aboveZero = 0;

    for (const std::string_view libraryName : {kMapLibraryName, kDemoMapLibraryName})
    {
        OriginalMap memory(original().image);
        auto map = std::make_unique<LoadedMap>();

        REQUIRE(loadMap(libraryName, *map, memory));

        auto ground = std::make_unique<Ground>(map->files);
        int32_t lowZ = 0x7FFFFFFF, highZ = -0x7FFFFFFF - 1, lowX = 0x7FFFFFFF, highX = -0x7FFFFFFF - 1;

        for (const auto& [z, x] : map->regions)
        {
            lowZ = std::min(lowZ, static_cast<int32_t>(static_cast<int16_t>(z)));
            highZ = std::max(highZ, static_cast<int32_t>(static_cast<int16_t>(z)));
            lowX = std::min(lowX, static_cast<int32_t>(static_cast<int16_t>(x)));
            highX = std::max(highX, static_cast<int32_t>(static_cast<int16_t>(x)));
        }

        const auto compareAt = [&](int32_t z, int32_t x)
        {
            const uint32_t args[2] = {static_cast<uint32_t>(z), static_cast<uint32_t>(x)};
            const OriginalResult r = original().image.callStack(kTerrainHeight, args, 2);
            const GroundHeight ours = ground->height(z, x);
            const bool same =
                r.exception == 0 && ours.fault == DivisionFault::None && static_cast<int32_t>(r.eax) == ours.height;

            aboveZero += ours.height > 0 ? 1 : 0;
            compare.same(
                same, same ? ""
                           : describe(std::string(libraryName).c_str(), z, x, static_cast<int32_t>(r.eax), ours.height)
                                 .c_str());
        };

        // Every sub-block with meshes: points near its meshes, in the world.
        const Library& library = map->files.library();

        for (uint16_t i = 0; i < library.count(); ++i)
        {
            const std::string name(library.entry(i).nameView());

            if (name.size() != 11)
            {
                continue;
            }

            const uint16_t sub = static_cast<uint16_t>(std::stoi(name.substr(6, 1), nullptr, 16));
            const uint16_t sz =
                static_cast<uint16_t>((std::stoi(name.substr(0, 3), nullptr, 16) << 4) | ((sub & 3) << 2));
            const uint16_t sx = static_cast<uint16_t>((std::stoi(name.substr(3, 3), nullptr, 16) << 4) | (sub & 0xC));
            MapSubBlock block;

            REQUIRE(block.open(map->files.mapFile(name)) == MapError::None);

            const int32_t centreZ = mapBlockCentre(sz, MapLevel::SubBlock);
            const int32_t centreX = mapBlockCentre(sx, MapLevel::SubBlock);
            TerrainItemCursor items = block.tile().items();
            TerrainItem item;

            while (items.next(item))
            {
                if (item.classId != MapClass::Mesh)
                {
                    continue;
                }

                const TerrainMesh mesh = item.mesh();

                for (int n = 0; n < 800; ++n)
                {
                    int16_t z = 0;
                    int16_t x = 0;

                    pointNear(random, mesh, z, x);
                    compareAt(centreZ + z * 32 + random.range(0, 31), centreX + x * 32 + random.range(0, 31));
                }
            }
        }

        // Anywhere over the map and around it.
        for (int n = 0; n < 1000000; ++n)
        {
            const int32_t z = random.range((lowZ - 16) * 0x20000, (highZ + 32) * 0x20000 - 1);
            const int32_t x = random.range((lowX - 16) * 0x20000, (highX + 32) * 0x20000 - 1);

            compareAt(z, x);
        }

        CHECK(ground->error() == MapError::None);
    }

    MESSAGE(aboveZero << " points above 0 m");
    CHECK(aboveZero > 500000);
    CHECK(compare.calls() > 3000000);
    compare.check();
}

TEST_CASE("original: the coarse heights of the maps' regions and of tables made here")
{
    if (!available())
    {
        return;
    }

    Comparison compare("region height");
    Random random;

    const auto compareAt = [&](Ground& ground, int32_t z, int32_t x, int32_t detail, const char* what)
    {
        const int32_t position[3] = {x, 0, z};
        const uint32_t args[2] = {address(position), static_cast<uint32_t>(detail)};
        const OriginalResult r = original().image.callStack(kRegionHeight, args, 2);
        const RegionHeight ours = ground.regionHeight(z, x, detail == 4 ? RegionDetail::Cell : RegionDetail::Quarter);
        const bool same = r.exception == 0 && static_cast<int32_t>(r.eax) == ours.height;

        compare.same(same, same ? "" : describe(what, z, x, static_cast<int32_t>(r.eax), ours.height).c_str());
    };

    for (const std::string_view libraryName : {kMapLibraryName, kDemoMapLibraryName})
    {
        OriginalMap memory(original().image);
        auto map = std::make_unique<LoadedMap>();

        REQUIRE(loadMap(libraryName, *map, memory));

        auto ground = std::make_unique<Ground>(map->files);

        for (const auto& [rz, rx] : map->regions)
        {
            for (int32_t cz = -16; cz < 32; ++cz)
            {
                for (int32_t cx = -16; cx < 32; ++cx)
                {
                    const int32_t z = (static_cast<int16_t>(rz) + cz) * 0x20000 + random.range(0, 0x1FFFF);
                    const int32_t x = (static_cast<int16_t>(rx) + cx) * 0x20000 + random.range(0, 0x1FFFF);

                    for (const int32_t detail : {4, 0, 2, 5})
                    {
                        compareAt(*ground, z, x, detail, std::string(libraryName).c_str());
                    }
                }
            }
        }
    }

    // Tables made here: any 16-bit heights, so the clamps and their message are reached.
    static MapBytes bytes;

    for (int t = 0; t < 300; ++t)
    {
        OriginalMap memory(original().image);
        auto files = std::make_unique<TestMapFiles>();

        bytes.clear();
        bytes.region(1, 0);

        for (size_t i = 0; i < 16 + 256; ++i)
        {
            const uint32_t pick = random.next() % 4;
            const int32_t value = pick == 0
                                      ? random.range(-3, 3)
                                      : (pick == 1 ? random.range(1995, 2005) : static_cast<int16_t>(random.next()));

            bytes.set16(MapBytes::kHeightsAt + 2 + 2 * i, static_cast<uint16_t>(value));
        }

        // A world coordinate's block is 15 bits (-0x4000..0x3FFF): the region's corner within them.
        const uint16_t rz = static_cast<uint16_t>(static_cast<int32_t>(random.next() & 0x7FF0) - 0x4000);
        const uint16_t rx = static_cast<uint16_t>(static_cast<int32_t>(random.next() & 0x7FF0) - 0x4000);

        files->add(std::string(mapFileName(rz, rx, MapLevel::Region).view()), bytes.bytes());

        MapRegion region;

        REQUIRE(region.open(bytes.bytes()) == MapError::None);
        memory.region(rz, rx, &region);

        auto ground = std::make_unique<Ground>(*files);

        for (int32_t c = 0; c < 256; ++c)
        {
            const int32_t z = static_cast<int32_t>(static_cast<uint32_t>(static_cast<int16_t>(rz) + (c & 15)) << 17) +
                              random.range(0, 0x1FFFF);
            const int32_t x = static_cast<int32_t>(static_cast<uint32_t>(static_cast<int16_t>(rx) + (c >> 4)) << 17) +
                              random.range(0, 0x1FFFF);

            compareAt(*ground, z, x, 4, "made");
            compareAt(*ground, z, x, 0, "made");
        }
    }

    compare.check();
}

TEST_CASE("original: the ground's query of the cells' objects, in its order and with its distances")
{
    if (!available())
    {
        return;
    }

    OriginalImage& image = original().image;
    Comparison compare("ground query");
    Random random;
    OriginalMap memory(image);

    // The kinds' flags, here and in the original's table (bit 15 for the sign-extended compare).
    static reborn::data::ObjectKindTable kinds{};

    for (uint16_t k = 1; k < 40; ++k)
    {
        kinds[k].flags = static_cast<uint16_t>(random.next() & 0x800F);
        std::memcpy(image.bytesAt(kOriginalKinds + 0x12 * k + 0xA), &kinds[k].flags, 2);
    }

    // The cells of 3 x 3 sub-blocks around (0x100, 0x200), each with up to 14 entries added (a list grows by 8),
    // some of them freed again.
    static MapCells cells;

    cells.reset(nullptr, &kinds, 3);

    constexpr uint16_t kLowZ = 0xFC;
    constexpr uint16_t kLowX = 0x1FC;

    for (uint16_t bz = kLowZ; bz < kLowZ + 12; ++bz)
    {
        for (uint16_t bx = kLowX; bx < kLowX + 12; ++bx)
        {
            CellList& list = *cells.cell(bz, bx, true);
            const int32_t count = random.range(0, 14);

            for (int32_t i = 0; i < count; ++i)
            {
                cells.add(list, static_cast<uint16_t>(random.range(1, 39)),
                          static_cast<int16_t>(random.range(-0x2000, 0x1FFF)),
                          static_cast<int16_t>(random.range(-0x2000, 0x1FFF)),
                          static_cast<int16_t>(random.range(0, 600)), static_cast<int16_t>(random.next()));

                const int32_t freed = random.range(0, list.capacity - 1);

                if (random.range(0, 4) == 0 && cells.entry(list, freed).kind != 0)
                {
                    cells.remove(list, freed); // (an entry in use: freeing a free one would spoil the count)
                }
            }
        }
    }

    // The same lists in the original's cache, each entry's object a distinct address (never read without a filter).
    std::map<const CellEntry*, uint32_t> objectOf;
    uint32_t nextObject = 0x10000000;

    for (uint16_t sz = kLowZ; sz < kLowZ + 12; sz = static_cast<uint16_t>(sz + 4))
    {
        for (uint16_t sx = kLowX; sx < kLowX + 12; sx = static_cast<uint16_t>(sx + 4))
        {
            std::array<uint32_t, MapSubBlock::kCells> lists{};

            for (size_t c = 0; c < MapSubBlock::kCells; ++c)
            {
                const uint16_t bz = static_cast<uint16_t>(sz + (c & 3));
                const uint16_t bx = static_cast<uint16_t>(sx + (c >> 2));
                const CellList& list = *cells.cell(bz, bx, false);

                if (list.capacity == 0)
                {
                    continue;
                }

                std::vector<uint32_t> objects;

                for (int32_t i = 0; i < list.capacity; ++i)
                {
                    objects.push_back(nextObject);
                    objectOf[&cells.entry(list, i)] = nextObject;
                    nextObject += 0x10;
                }

                lists[c] = memory.cellObjects(list, cells, objects);
            }

            memory.subBlockObjects(sz, sx, lists);
        }
    }

    constexpr uint16_t kFlags[] = {0, 1, 8, 9, 0x8000, 0x8008};
    size_t found = 0;

    for (int q = 0; q < 3000; ++q)
    {
        const int32_t low = (0x100 << 17) - 0x8000;
        const reborn::core::fixed::Vector3i centre{random.range((0x200 << 17) - 0x8000, (0x204 << 17) + 0x8000),
                                                   random.range(-1000, 80000),
                                                   random.range(low, (0x104 << 17) + 0x8000)};
        const int32_t radius = random.range(1, 0x28000);
        const uint16_t flags = kFlags[q % 6];
        std::array<uint32_t, 10> query{};
        const int32_t point[3] = {centre.x, centre.y, centre.z};
        const uint32_t args[3] = {address(point), static_cast<uint32_t>(radius), flags};

        image.callThis(kGroundQueryInit, address(query.data()), args, 3);

        GroundQuery ours(cells, kinds, centre, radius, flags);

        for (int guard = 0; guard < 4096; ++guard)
        {
            const OriginalResult r = image.callThis(kGroundQueryNext, address(query.data()));
            const bool more = ours.next();

            compare.same(r.exception == 0 && (r.eax != 0) == more, "found or not");

            if (r.eax == 0 || !more)
            {
                break;
            }

            ++found;

            int32_t distance = 0;

            std::memcpy(&distance, reinterpret_cast<const uint8_t*>(query.data()) + 0x24, 4);
            compare.same(objectOf[&ours.entry()] == r.eax, "the entry");
            compare.same(distance == ours.distance(), "the distance");
        }
    }

    MESSAGE("ground query: " << found << " entries found");
    CHECK(found > 1000);
    compare.check();
}

namespace
{
int16_t originalBoxHit(const TerrainPoint& min, const TerrainPoint& max, const TerrainPoint& from,
                       const TerrainPoint& to)
{
    const uint32_t args[5] = {address(min.data()), address(max.data()), address(from.data()), address(to.data()), 0};
    const OriginalResult r = original().image.callStack(kSegmentHitsBox, args, 5);

    return r.exception != 0 ? int16_t{0x5A5A} : static_cast<int16_t>(r.eax);
}

int16_t originalMeshHit(uint8_t* mesh, const TerrainPoint& from, const TerrainPoint& to, int16_t limit)
{
    const uint32_t args[4] = {address(from.data()), address(to.data()),
                              static_cast<uint32_t>(static_cast<uint16_t>(limit)), 0};
    const OriginalResult r = original().image.callThis(kMeshHitSegment, address(mesh), args, 4);

    return r.exception != 0 ? int16_t{0x5A5A} : static_cast<int16_t>(r.eax);
}

int16_t randomShort(Random& random)
{
    const uint32_t pick = random.next() % 8;

    return pick == 0 ? int16_t{0} : (pick == 1 ? int16_t{-32768} : static_cast<int16_t>(random.next()));
}

// A point near the mesh: by its vertices or in its box with a margin, at a height around its box's.
TerrainPoint segmentEnd(Random& random, const TerrainMesh& mesh)
{
    int16_t z = 0;
    int16_t x = 0;

    pointNear(random, mesh, z, x);

    const TerrainMeshRecord& head = mesh.head();
    const int32_t y = random.range(head.boxMin[2] - 200, head.boxMax[2] + 200);

    return {z, x, static_cast<int16_t>(std::clamp(y, -32768, 32767))};
}
} // namespace

TEST_CASE("original: a segment against boxes made here")
{
    if (!available())
    {
        return;
    }

    Comparison compare("segment hits box");
    Random random;
    size_t hits = 0;

    for (int n = 0; n < 2000000; ++n)
    {
        TerrainPoint min{};
        TerrainPoint max{};
        TerrainPoint from{};
        TerrainPoint to{};
        const int32_t spread = n % 3 == 0 ? 100 : (n % 3 == 1 ? 5000 : 32767);

        for (size_t i = 0; i < 3; ++i)
        {
            const int32_t a = random.range(-spread, spread);
            const int32_t b = random.range(-spread, spread);

            min[i] = static_cast<int16_t>(std::min(a, b));
            max[i] = static_cast<int16_t>(n % 50 == 0 ? std::min(a, b) - 1 : std::max(a, b));
            from[i] = n % 20 == 0 ? randomShort(random) : static_cast<int16_t>(random.range(-spread, spread));
            to[i] = n % 20 == 1 ? randomShort(random) : static_cast<int16_t>(random.range(-spread, spread));
        }

        const int16_t theirs = originalBoxHit(min, max, from, to);
        const int16_t ours = segmentHitsBox(min, max, from, to);

        hits += ours > 0 ? 1 : 0;
        compare.same(theirs == ours, theirs == ours ? "" : describe("box", from[0], to[0], theirs, ours).c_str());
    }

    MESSAGE(hits << " entered past their start");
    CHECK(hits > 100000);
    compare.check();
}

TEST_CASE("original: every mesh of both maps against segments near it, and meshes made here")
{
    if (!available())
    {
        return;
    }

    Comparison compare("mesh hit segment");
    Random random;
    size_t met = 0;

    const auto compareMesh = [&](const TerrainMesh& mesh, uint8_t* kept, int count, const char* name)
    {
        for (int n = 0; n < count; ++n)
        {
            const TerrainPoint from = segmentEnd(random, mesh);
            const TerrainPoint to = segmentEnd(random, mesh);
            const int16_t limit = n % 4 == 0 ? static_cast<int16_t>(random.range(0, 0x7FFF)) : int16_t{0x7FFF};
            const int16_t theirs = originalMeshHit(kept, from, to, limit);
            const int16_t ours = meshHitSegment(mesh, from, to, limit);

            met += ours < limit ? 1 : 0;
            compare.same(theirs == ours, theirs == ours ? "" : describe(name, from[0], from[1], theirs, ours).c_str());
        }
    };

    for (const std::string_view libraryName : {kMapLibraryName, kDemoMapLibraryName})
    {
        OriginalMap memory(original().image);
        TestMapFiles files;

        REQUIRE(files.open(reborn::test::gameFolder() + "/" + std::string(libraryName)));

        const Library& library = files.library();

        for (uint16_t i = 0; i < library.count(); ++i)
        {
            const std::string name(library.entry(i).nameView());

            if (name.size() != 11)
            {
                continue;
            }

            MapSubBlock block;

            REQUIRE(block.open(files.mapFile(name)) == MapError::None);

            TerrainItemCursor items = block.tile().items();
            TerrainItem item;

            while (items.next(item))
            {
                if (item.classId == MapClass::Mesh)
                {
                    compareMesh(item.mesh(), memory.mesh(item.bytes), 1000, name.c_str());
                }
            }
        }
    }

    // Meshes of any values (the faces' normals, the face radius and the vertices anywhere).
    OriginalMap memory(original().image);
    static MapBytes bytes;

    for (int m = 0; m < 3000; ++m)
    {
        SampleMesh sample;
        const int32_t spread = m % 3 == 0 ? 40 : (m % 3 == 1 ? 3000 : 32767);
        const int32_t centreZ = random.range(-32768 + spread, 32767 - spread);
        const int32_t centreX = random.range(-32768 + spread, 32767 - spread);

        sample.vertexCount = 0;

        const size_t vertices = static_cast<size_t>(random.range(3, 12));

        for (size_t v = 0; v < vertices; ++v)
        {
            sample.vertex(static_cast<int16_t>(centreZ + random.range(-spread, spread)),
                          static_cast<int16_t>(centreX + random.range(-spread, spread)),
                          static_cast<int16_t>(random.range(-spread, spread)));
        }

        const size_t faces = static_cast<size_t>(random.range(1, 12));

        for (size_t f = 0; f < faces; ++f)
        {
            SampleFace face;

            for (int16_t& n : face.normal)
            {
                n = m % 2 == 0 ? randomShort(random) : static_cast<int16_t>(random.range(-0x4000, 0x4000));
            }

            face.count = static_cast<uint8_t>(random.range(3, 8));

            const int16_t first = f > 0 && random.next() % 2 == 0
                                      ? sample.faces[f - 1].corners[0]
                                      : static_cast<int16_t>(random.range(0, static_cast<int32_t>(vertices) - 1));

            face.corners[0] = first;

            for (uint8_t k = 1; k < face.count; ++k)
            {
                face.corners[k] = static_cast<int16_t>(random.range(0, static_cast<int32_t>(vertices) - 1));
            }

            sample.faces[sample.faceCount++] = face;
        }

        sample.faceEndFar = static_cast<int16_t>(random.range(0, static_cast<int32_t>(faces) - 1));
        sample.faceEndLow = sample.faceEndFar;
        sample.faceRadius = random.next() % 4 == 0 ? static_cast<int16_t>(random.next())
                                                   : static_cast<int16_t>(random.range(0, std::min(spread * 2, 32767)));
        bytes.clear();
        bytes.mesh(sample);

        const std::span<const uint8_t> item = bytes.bytes().subspan(2);
        TerrainMesh mesh;

        REQUIRE(mesh.open(item) == MapError::None);
        compareMesh(mesh, memory.mesh(item), 300, "made");
    }

    MESSAGE(met << " met");
    CHECK(met > 100000);
    compare.check();
}

TEST_CASE("original: the line of sight over both maps")
{
    if (!available())
    {
        return;
    }

    Comparison compare("line of sight");
    Comparison hits("segment hit");
    Random random;
    size_t blocked = 0;

    for (const std::string_view libraryName : {kMapLibraryName, kDemoMapLibraryName})
    {
        OriginalMap memory(original().image);
        auto map = std::make_unique<LoadedMap>();

        REQUIRE(loadMap(libraryName, *map, memory));

        auto ground = std::make_unique<Ground>(map->files);
        int32_t lowZ = 0x7FFFFFFF, highZ = -0x7FFFFFFF - 1, lowX = 0x7FFFFFFF, highX = -0x7FFFFFFF - 1;

        for (const auto& [z, x] : map->regions)
        {
            lowZ = std::min(lowZ, static_cast<int32_t>(static_cast<int16_t>(z)));
            highZ = std::max(highZ, static_cast<int32_t>(static_cast<int16_t>(z)));
            lowX = std::min(lowX, static_cast<int32_t>(static_cast<int16_t>(x)));
            highX = std::max(highX, static_cast<int32_t>(static_cast<int16_t>(x)));
        }

        // The ends within the blocks put into the original's cache (the regions and one around them).
        const int32_t minZ = (lowZ - 16) * 0x20000;
        const int32_t maxZ = (highZ + 32) * 0x20000 - 1;
        const int32_t minX = (lowX - 16) * 0x20000;
        const int32_t maxX = (highX + 32) * 0x20000 - 1;

        for (int n = 0; n < 300000; ++n)
        {
            // Short (within a sub-block), a few kilometres, or across the map; the heights near the ground's.
            const int32_t reach = n % 3 == 0 ? 0x40000 : (n % 3 == 1 ? 0x400000 : 0x4000000);

            // The start in one of the map's regions (most of the map's square is the sea), the end anywhere near.
            const auto& [regionZ, regionX] = map->regions[random.next() % map->regions.size()];
            const int32_t fromZ = static_cast<int16_t>(regionZ) * 0x20000 + random.range(0, 16 * 0x20000 - 1);
            const int32_t fromX = static_cast<int16_t>(regionX) * 0x20000 + random.range(0, 16 * 0x20000 - 1);
            const int32_t toZ = std::clamp(fromZ + random.range(-reach, reach), minZ, maxZ);
            const int32_t toX = std::clamp(fromX + random.range(-reach, reach), minX, maxX);
            const int32_t fromY = ground->height(fromZ, fromX).height + random.range(-20 * 32, 300 * 32);
            const int32_t toY = n % 5 == 0 ? random.range(0, 300000)
                                           : ground->height(toZ, toX).height + random.range(-20 * 32, 300 * 32);
            const int32_t from[3] = {fromX, fromY, fromZ};
            const int32_t to[3] = {toX, toY, toZ};
            int32_t theirHit[3] = {0x5A5A5A5A, 0x5A5A5A5A, 0x5A5A5A5A};
            const uint32_t args[3] = {address(from), address(to), address(theirHit)};
            const OriginalResult r = original().image.callStack(kLineOfSight, args, 3);
            Vector3i ourHit{0x5A5A5A5A, 0x5A5A5A5A, 0x5A5A5A5A};
            const bool ours = ground->lineOfSight(fromX, fromY, fromZ, toX, toY, toZ, &ourHit);
            const bool same = r.exception == 0 && ((r.eax & 0xFFFF) != 0) == ours &&
                              (ours || (theirHit[0] == ourHit.x && theirHit[1] == ourHit.y && theirHit[2] == ourHit.z));

            // The segment's hit: the relief's point or the sea level's.
            int32_t theirPoint[3] = {0x5A5A5A5A, 0x5A5A5A5A, 0x5A5A5A5A};
            const uint32_t hitArgs[3] = {address(from), address(to), address(theirPoint)};
            const OriginalResult h = original().image.callStack(kSegmentHit, hitArgs, 3);
            Vector3i ourPoint{0x5A5A5A5A, 0x5A5A5A5A, 0x5A5A5A5A};
            const int16_t fraction = ground->segmentHit({fromX, fromY, fromZ}, {toX, toY, toZ}, ourPoint);
            const bool sameHit = h.exception == 0 && static_cast<int16_t>(h.eax) == fraction &&
                                 theirPoint[0] == ourPoint.x && theirPoint[1] == ourPoint.y &&
                                 theirPoint[2] == ourPoint.z;

            hits.same(sameHit, sameHit ? ""
                                       : describe("segment hit", fromZ, fromX,
                                                  h.exception != 0 ? -2 : static_cast<int16_t>(h.eax), fraction)
                                             .c_str());
            blocked += ours ? 0 : 1;
            compare.same(same, same ? ""
                                    : describe(std::string(libraryName).c_str(), fromZ, fromX,
                                               r.exception != 0 ? -1 : static_cast<int64_t>(r.eax & 0xFFFF), ours)
                                          .c_str());
        }

        CHECK(ground->error() == MapError::None);
    }

    MESSAGE(blocked << " met by the ground");
    CHECK(blocked > 15000);
    compare.check();
    hits.check();
}
