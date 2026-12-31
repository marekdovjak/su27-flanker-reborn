// render/classic's cut of the map's polygons into convex pieces (ConvexCut) against the original's own routine, run
// from the player's FSIM.LBB (Windows x86, with the game folder given to CMake as REBORN_GAME_DIR; without it the cases
// say so and pass): every polygon of every tile of both maps, as the original's tile reader hands them over under its
// OpenGL driver, and random polygons of every shape the map has (convex and not, either way round, corners in a
// line); the same pieces with the same corners in the same order (.claude/docs/render-classic.md "Classic smooth: the
// map's polygons cut convex").
#include "data/FileLookup.h"
#include "data/Library.h"
#include "data/Map.h"
#include "render/classic/ConvexTiles.h"
#include "unit/fsimcode/OriginalImage.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <optional>
#include <string>
#include <vector>

using namespace reborn;
using reborn::render::classic::ConvexCut;
using reborn::render::classic::ConvexTiles;
using reborn::render::classic::CutPoint;
using reborn::test::OriginalImage;

namespace
{
// The routine and the C library's imports it calls, in SCE 1.5's FSIM.LBB.
constexpr uint32_t kConvexDecompose = 0x45B3D0; // cdecl (points, (z, x) doubles*, corners, indices*, pieces** out)
constexpr uint32_t kCallocImport = 0x51C46C;
constexpr uint32_t kReallocImport = 0x51C47C;
constexpr uint32_t kMallocImport = 0x51C480;
constexpr uint32_t kFreeImport = 0x51C484;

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

uint32_t addressOf(const void* p)
{
    return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p));
}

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
    uint32_t state_ = 0x2545F491u;
};

using Pieces = std::vector<std::vector<uint16_t>>;

// The C library's memory for the original's routine, every block with room after it, all zeros: the routine reads one
// entry past its list of reflex corners (render-classic.md: what lies there is the heap's leftover, taken here as no
// corner), and zeros there are no corner for it either.
constexpr size_t kSlack = 64;

void* __cdecl zeroedMalloc(size_t size)
{
    return std::calloc(size + kSlack, 1);
}

void* __cdecl zeroedCalloc(size_t count, size_t size)
{
    return std::calloc(count * size + kSlack, 1);
}

void* __cdecl zeroedRealloc(void* block, size_t size)
{
    uint8_t* grown = static_cast<uint8_t*>(std::realloc(block, size + kSlack));

    if (grown != nullptr)
    {
        std::memset(grown + size, 0, kSlack);
    }

    return grown;
}

// The original's image with the C library's imports of the routine pointed at this program's own.
OriginalImage* original()
{
    static std::unique_ptr<OriginalImage> image;
    static bool tried = false;

    if (!tried)
    {
        tried = true;

        const std::string folder = reborn::test::gameFolder();

        if (folder.empty())
        {
            return nullptr;
        }

        image = std::make_unique<OriginalImage>();

        if (!image->load(folder + "/FSIM.LBB"))
        {
            image.reset();
            return nullptr;
        }

        const auto put = [&](uint32_t place, const void* routine)
        {
            const uint32_t value = addressOf(routine);

            std::memcpy(image->bytesAt(place), &value, 4);
        };

        using Free = void(__cdecl*)(void*);

        put(kMallocImport, reinterpret_cast<const void*>(&zeroedMalloc));
        put(kCallocImport, reinterpret_cast<const void*>(&zeroedCalloc));
        put(kReallocImport, reinterpret_cast<const void*>(&zeroedRealloc));
        put(kFreeImport, reinterpret_cast<const void*>(static_cast<Free>(&std::free)));
    }

    return image.get();
}

// The original's pieces of the polygon (none when it stays as it is).
Pieces originalPieces(const OriginalImage& image, const std::vector<CutPoint>& points)
{
    const int32_t n = static_cast<int32_t>(points.size());
    std::vector<double> corners(2 * points.size());
    std::vector<int32_t> indices(points.size());

    for (size_t i = 0; i < points.size(); ++i)
    {
        corners[2 * i] = points[i].z;
        corners[2 * i + 1] = points[i].x;
        indices[i] = static_cast<int32_t>(i);
    }

    uint32_t out = 0;
    const uint32_t args[] = {static_cast<uint32_t>(n), addressOf(corners.data()), static_cast<uint32_t>(n),
                             addressOf(indices.data()), addressOf(&out)};
    const test::OriginalResult result = image.callStack(kConvexDecompose, args, 5);

    REQUIRE(result.exception == 0);

    const int32_t made = static_cast<int32_t>(result.eax);
    Pieces pieces;

    if (made <= 0)
    {
        return pieces;
    }

    struct Piece
    {
        int32_t count;
        uint32_t corners;
    };

    const Piece* list = reinterpret_cast<const Piece*>(static_cast<uintptr_t>(out));

    for (int32_t p = 0; p < made; ++p)
    {
        const int32_t* c = reinterpret_cast<const int32_t*>(static_cast<uintptr_t>(list[p].corners));
        std::vector<uint16_t> piece;

        for (int32_t j = 0; j < list[p].count; ++j)
        {
            piece.push_back(static_cast<uint16_t>(c[j]));
        }

        pieces.push_back(std::move(piece));
    }

    // The pieces are two blocks: their records and their corners (the list of pointers before them the original
    // never frees).
    std::free(reinterpret_cast<void*>(static_cast<uintptr_t>(list[0].corners)));
    std::free(const_cast<Piece*>(list));

    return pieces;
}

Pieces ourPieces(ConvexCut& cut, const std::vector<CutPoint>& points)
{
    Pieces pieces;
    const int32_t made = cut.cut(points);

    for (int32_t p = 0; p < made; ++p)
    {
        const std::span<const uint16_t> piece = cut.piece(p);

        pieces.emplace_back(piece.begin(), piece.end());
    }

    return pieces;
}

std::string describe(const std::vector<CutPoint>& points, const Pieces& theirs, const Pieces& ours)
{
    std::string text = std::to_string(points.size()) + " corners:";

    for (const CutPoint& p : points)
    {
        text +=
            " (" + std::to_string(static_cast<int32_t>(p.z)) + "," + std::to_string(static_cast<int32_t>(p.x)) + ")";
    }

    const auto list = [](const Pieces& pieces)
    {
        std::string s = std::to_string(pieces.size()) + " pieces";

        for (const std::vector<uint16_t>& piece : pieces)
        {
            s += " [";

            for (const uint16_t c : piece)
            {
                s += " " + std::to_string(c);
            }

            s += " ]";
        }

        return s;
    };

    return text + "; the original " + list(theirs) + ", ours " + list(ours);
}

struct Comparison
{
    size_t polygons = 0;
    size_t cut = 0;
    size_t pieces = 0;
    size_t differences = 0;
    size_t fewest = 0;
    std::string first;

    void compare(const OriginalImage& image, ConvexCut& cutter, const std::vector<CutPoint>& points)
    {
        const Pieces theirs = originalPieces(image, points);
        const Pieces ours = ourPieces(cutter, points);

        ++polygons;

        if (!theirs.empty())
        {
            ++cut;
            pieces += theirs.size();
        }

        if (theirs != ours)
        {
            if (++differences == 1 || points.size() < fewest)
            {
                fewest = points.size();
                first = describe(points, theirs, ours);
            }
        }
    }
};

// The corners the original's tile reader hands the cut (render-classic.md: the polygon of 202 corners without its
// corners 101 to 111).
std::vector<CutPoint> cutCorners(const data::TerrainPolygon& polygon)
{
    std::vector<CutPoint> points;
    const int32_t count = polygon.head().count;

    for (int32_t i = 0; i < count; ++i)
    {
        if (count == 202 && i >= 101 && i < 112)
        {
            continue;
        }

        const data::MapPointRecord p = polygon.point(i);

        points.push_back(CutPoint{static_cast<double>(p.z), static_cast<double>(p.x)});
    }

    return points;
}

// Every tile of a map library's blocks (their bytes kept while the tiles are: the tiles made are kept by their place).
template <typename Visit>
void forEachTile(const std::string& path, std::vector<std::vector<uint8_t>>& files, Visit&& visit)
{
    const std::optional<std::vector<uint8_t>> bytes = readFile(path);

    REQUIRE(bytes.has_value());

    data::Library library;

    REQUIRE(library.open(*bytes) == data::LibraryError::None);
    files.reserve(files.size() + library.count());

    for (uint16_t i = 0; i < library.count(); ++i)
    {
        const data::LibraryEntry entry = library.entry(i);
        std::vector<uint8_t>& file = files.emplace_back(entry.size);

        REQUIRE(library.read(entry, file) == data::LibraryRead::Ok);

        data::MapSubBlock block;

        if (block.open(file) == data::MapError::None)
        {
            visit(block.tile());

            for (size_t c = 0; c < data::MapSubBlock::kCells; ++c)
            {
                visit(block.cell(c).tile);
            }

            continue;
        }

        data::MapRegion region;

        if (region.open(file) == data::MapError::None)
        {
            visit(region.tile());
        }
    }
}

} // namespace

TEST_CASE("convex original: every polygon of both maps cut as the original's routine cuts it")
{
    const OriginalImage* image = original();

    if (image == nullptr)
    {
        MESSAGE("skipped: no game folder (REBORN_GAME_DIR)");
        return;
    }

    auto cut = std::make_unique<ConvexCut>();
    auto tiles = std::make_unique<ConvexTiles>();
    std::vector<uint8_t> tileBytes(size_t{1} << 22);
    std::vector<ConvexTiles::Entry> table(size_t{1} << 16);

    for (const std::string_view name : {data::kMapLibraryName, data::kDemoMapLibraryName})
    {
        Comparison comparison;
        size_t tilesSeen = 0;
        size_t tilesCut = 0;
        size_t pieceItems = 0;
        size_t largest = 0;
        size_t mostCorners = 0;

        tiles->setStorage(tileBytes, table);

        std::vector<std::vector<uint8_t>> files;

        forEachTile(reborn::test::gameFolder() + "/" + std::string(name), files,
                    [&](const data::TerrainTile& tile)
                    {
                        if (!tile.present())
                        {
                            return;
                        }
                        ++tilesSeen;
                        data::TerrainItemCursor items = tile.items();
                        data::TerrainItem item;
                        int32_t expected = 0;
                        while (items.next(item))
                        {
                            if (item.classId != data::MapClass::Polygon)
                            {
                                ++expected;
                                continue;
                            }
                            const std::vector<CutPoint> points = cutCorners(item.polygon());
                            mostCorners = std::max(mostCorners, points.size());
                            const size_t piecesBefore = comparison.pieces;
                            const size_t cutBefore = comparison.cut;
                            comparison.compare(*image, *cut, points);
                            expected += comparison.cut != cutBefore
                                            ? static_cast<int32_t>(comparison.pieces - piecesBefore)
                                            : 1;
                        }
                        // The tile made of the pieces: as many items as the cut gives.
                        const data::TerrainTile made = tiles->tile(tile);
                        CHECK(made.count() == expected);
                        if (made.itemBytes().data() != tile.itemBytes().data())
                        {
                            ++tilesCut;
                            pieceItems += static_cast<size_t>(made.count());
                            largest = std::max(largest, made.itemBytes().size());
                        }
                    });

        MESSAGE(std::string(name) << ": " << comparison.polygons << " polygons (at most " << mostCorners
                                  << " corners), " << comparison.cut << " cut into " << comparison.pieces << " pieces; "
                                  << tilesSeen << " tiles, " << tilesCut << " of them made anew (" << pieceItems
                                  << " items, the largest " << largest << " bytes)");
        CHECK(comparison.polygons > 0);
        CHECK(comparison.cut > 0);
        CHECK_MESSAGE(comparison.differences == 0, comparison.first);
    }
}

TEST_CASE("convex original: random polygons of the map's shapes cut as the original's routine cuts them")
{
    const OriginalImage* image = original();

    if (image == nullptr)
    {
        MESSAGE("skipped: no game folder (REBORN_GAME_DIR)");
        return;
    }

    auto cut = std::make_unique<ConvexCut>();
    Random random;
    Comparison comparison;

    for (int i = 0; i < 40000; ++i)
    {
        // A star round a centre: its corners by angle, each at its own distance; some on a grid (corners in a line),
        // some the other way round, some with a few corners only.
        const int32_t n = i % 10 == 0 ? random.range(3, 6) : random.range(4, i % 7 == 0 ? 120 : 30);
        const int32_t radius = random.range(20, 3000);
        const int32_t grid = i % 5 == 0 ? random.range(2, 64) : 1;
        std::vector<double> angles;

        for (int32_t k = 0; k < n; ++k)
        {
            angles.push_back(static_cast<double>(random.next() % 100000) * (6.283185307179586 / 100000.0));
        }

        std::sort(angles.begin(), angles.end());

        std::vector<CutPoint> points;

        for (int32_t k = 0; k < n; ++k)
        {
            const double r = static_cast<double>(random.range(radius / 8, radius));
            int32_t z = static_cast<int32_t>(std::lround(r * std::cos(angles[static_cast<size_t>(k)])));
            int32_t x = static_cast<int32_t>(std::lround(r * std::sin(angles[static_cast<size_t>(k)])));

            z = z / grid * grid;
            x = x / grid * grid;

            if (!points.empty() && points.back().z == z && points.back().x == x)
            {
                continue; // no corner twice in a row
            }

            points.push_back(CutPoint{static_cast<double>(z), static_cast<double>(x)});
        }

        while (points.size() > 1 && points.back().z == points.front().z && points.back().x == points.front().x)
        {
            points.pop_back();
        }

        bool twice = false;

        for (size_t a = 0; a < points.size() && !twice; ++a)
        {
            for (size_t b = a + 1; b < points.size(); ++b)
            {
                twice = twice || (points[a].z == points[b].z && points[a].x == points[b].x);
            }
        }

        if (twice)
        {
            continue; // a corner twice: no polygon of the map has one
        }

        if (i % 2 == 1)
        {
            std::reverse(points.begin(), points.end());
        }

        comparison.compare(*image, *cut, points);
    }

    MESSAGE("random: " << comparison.polygons << " polygons, " << comparison.cut << " cut into " << comparison.pieces
                       << " pieces; " << comparison.differences << " different");
    CHECK(comparison.cut > 1000);
    CHECK_MESSAGE(comparison.differences == 0, comparison.first);
}
