// The game's own maps (the desktop, with the game folder given to CMake as REBORN_GAME_DIR; without it the cases say
// so and pass): every block of MAP.LBB and MAP0.LBB reads by its name's level, every name is the one its coordinates
// give, and what the blocks hold (.claude/docs/map.md "Tests").
#define _CRT_SECURE_NO_WARNINGS // std::fopen, as the other platforms have it
#include "data/FileLookup.h"
#include "data/Library.h"
#include "data/Map.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <span>
#include <string>
#include <vector>

using namespace reborn::data;

namespace
{
#if defined(REBORN_GAME_DIR_STRING)
const char* const kGameDir = REBORN_GAME_DIR_STRING;
#else
const char* kGameDir = nullptr; // not const: MSVC 14.44 (VS 2022) warns C4127 on a constant test
#endif

std::optional<std::vector<uint8_t>> readGameFile(std::string_view name)
{
    if (kGameDir == nullptr)
    {
        return std::nullopt;
    }

    const std::string path = std::string(kGameDir) + "/" + std::string(name);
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

    const bool failed = std::ferror(file) != 0;

    std::fclose(file);

    if (failed)
    {
        return std::nullopt;
    }

    return bytes;
}

uint16_t hexValue(std::string_view digits)
{
    uint16_t value = 0;

    for (const char c : digits)
    {
        value = static_cast<uint16_t>(value * 16 + (c <= '9' ? c - '0' : c - 'a' + 10));
    }

    return value;
}

struct MapCounts
{
    size_t regions = 0;
    size_t withHeights = 0;
    size_t subBlocks = 0;
    size_t polygons = 0;
    size_t meshes = 0;
    size_t points = 0;
    size_t cellObjects = 0;
    size_t objects = 0;
    int32_t mostInCell = 0;
    int32_t farthest = 0; // the largest |z| or |x| of a cell's object
    uint16_t highestKind = 0;
    size_t meshesOutsideSubBlockTile = 0;
    size_t boxNotVertices = 0;
    size_t nearVertical = 0;
};

void countTile(const TerrainTile& tile, bool subBlockTile, MapCounts& counts)
{
    TerrainItemCursor items = tile.items();
    TerrainItem item;

    while (items.next(item))
    {
        switch (item.classId)
        {
        case MapClass::Polygon:
            ++counts.polygons;
            break;

        case MapClass::Points:
            ++counts.points;
            break;

        case MapClass::Mesh:
        {
            ++counts.meshes;
            counts.meshesOutsideSubBlockTile += subBlockTile ? 0 : 1;

            const TerrainMesh mesh = item.mesh();
            const TerrainMeshRecord& head = mesh.head();
            std::array<int16_t, 3> low{0x7FFF, 0x7FFF, 0x7FFF};
            std::array<int16_t, 3> high{-0x8000, -0x8000, -0x8000};

            for (int32_t v = 0; v < head.vertexCount; ++v)
            {
                const MapVertexRecord vertex = mesh.vertex(v);
                const std::array<int16_t, 3> p{vertex.z, vertex.x, vertex.y};

                for (size_t k = 0; k < 3; ++k)
                {
                    low[k] = std::min(low[k], p[k]);
                    high[k] = std::max(high[k], p[k]);
                }
            }

            counts.boxNotVertices += (low != head.boxMin || high != head.boxMax) ? 1 : 0;

            for (int32_t f = head.faceEndFar; f < head.faceEnd; ++f)
            {
                counts.nearVertical += mesh.face(f).normal[2] == 0 ? 1 : 0;
            }

            break;
        }

        default:
            break;
        }
    }
}
} // namespace

TEST_CASE("map game: every block of both maps reads, named by its coordinates")
{
    if (kGameDir == nullptr)
    {
        MESSAGE("skipped: no game folder (REBORN_GAME_DIR)");
        return;
    }

    for (const std::string_view libraryName : {kMapLibraryName, kDemoMapLibraryName})
    {
        INFO(std::string(libraryName));

        std::optional<std::vector<uint8_t>> bytes = readGameFile(libraryName);

        REQUIRE(bytes.has_value());

        Library library;

        REQUIRE(library.open(*bytes) == LibraryError::None);

        MapCounts counts;
        std::vector<uint8_t> buffer(0x10000);

        for (uint16_t i = 0; i < library.count(); ++i)
        {
            const LibraryEntry entry = library.entry(i);
            const std::string name(entry.nameView());

            INFO(name);
            REQUIRE(library.read(entry, buffer) == LibraryRead::Ok);

            const std::span<const uint8_t> file(buffer.data(), entry.size);

            REQUIRE((name.size() == 10 || name.size() == 11));

            const uint16_t z = static_cast<uint16_t>(hexValue(std::string_view(name).substr(0, 3)) << 4);
            const uint16_t x = static_cast<uint16_t>(hexValue(std::string_view(name).substr(3, 3)) << 4);

            if (name.size() == 10)
            {
                CHECK(mapFileName(z, x, MapLevel::Region).view() == name);

                MapRegion region;
                const MapError error = region.open(file);

                CHECK_MESSAGE(error == MapError::None, mapErrorText(error), " at byte ", region.badOffset());
                ++counts.regions;
                counts.withHeights += region.hasHeights() ? 1 : 0;
                countTile(region.tile(), false, counts);
            }
            else
            {
                const uint16_t sub = hexValue(std::string_view(name).substr(6, 1));
                const uint16_t subZ = static_cast<uint16_t>(z | ((sub & 3) << 2));
                const uint16_t subX = static_cast<uint16_t>(x | (sub & 0xC));

                CHECK(mapFileName(subZ, subX, MapLevel::SubBlock).view() == name);

                MapSubBlock block;
                const MapError error = block.open(file);

                CHECK_MESSAGE(error == MapError::None, mapErrorText(error), " at byte ", block.badOffset());
                ++counts.subBlocks;
                countTile(block.tile(), true, counts);

                for (size_t c = 0; c < MapSubBlock::kCells; ++c)
                {
                    countTile(block.cell(c).tile, false, counts);
                    counts.cellObjects += block.cell(c).hasObjects ? 1 : 0;

                    if (block.cell(c).hasObjects)
                    {
                        const CellObjectList list = block.cell(c).objectList();

                        counts.objects += static_cast<size_t>(list.count());
                        counts.mostInCell = std::max<int32_t>(counts.mostInCell, list.count());

                        for (int32_t k = 0; k < list.count(); ++k)
                        {
                            const CellObjectRecord object = list.entry(k);

                            counts.farthest =
                                std::max({counts.farthest, std::abs(int32_t{object.z}), std::abs(int32_t{object.x})});
                            counts.highestKind = std::max(counts.highestKind, object.kind);
                        }
                    }
                }
            }
        }

        // SCE 1.5's maps (verified 2026-12-19): the same names in both, 9 regions with heights each.
        CHECK(counts.regions == 152);
        CHECK(counts.subBlocks == 525);
        CHECK(counts.withHeights == 9);
        CHECK(counts.meshes > 0);
        CHECK(counts.meshesOutsideSubBlockTile == 0); // the meshes lie only in the sub-blocks' own tiles
        CHECK(counts.boxNotVertices == 0);            // a mesh's box is its vertices' bounds
        CHECK(counts.nearVertical == 0);              // no near face divides by 0

        // The cells' objects (verified 2026-12-19): within half a cell of its centre (8,192 << 3 units), no kind
        // with high bits, at most 378 in a cell.
        const bool demo = libraryName == kDemoMapLibraryName;

        CHECK(counts.cellObjects == (demo ? 1773u : 1782u));
        CHECK(counts.objects == (demo ? 82882u : 83459u));
        CHECK(counts.mostInCell == 378);
        CHECK(counts.farthest == 8192);
        CHECK(counts.highestKind == 328);
        MESSAGE(std::string(libraryName), ": ", counts.regions, " regions (", counts.withHeights, " with heights), ",
                counts.subBlocks, " sub-blocks; ", counts.polygons, " polygons, ", counts.meshes, " meshes, ",
                counts.points, " points; ", counts.cellObjects, " cells with ", counts.objects, " objects");
    }
}
