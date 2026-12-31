// The picture's data of the player's game (the desktop, with the game folder given to CMake as REBORN_GAME_DIR;
// without it the cases say so and pass): every model of SHPLIB.LBB and every kind's model, the picture's and the time
// of day's tables of FSIM.LBB, every key file of FS.LBB, the HUD's layout, which cells' objects the original keeps
// (.claude/docs/models.md "Tests").
#define _CRT_SECURE_NO_WARNINGS // std::fopen, as the other platforms have it
#include "data/FileLookup.h"
#include "data/HudLayout.h"
#include "data/Library.h"
#include "data/Map.h"
#include "data/MapTables.h"
#include "data/MirrorFile.h"
#include "data/Model.h"
#include "data/ObjectKinds.h"
#include "data/PictureTables.h"
#include "data/Symbol.h"
#include "data/TimeOfDay.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdio>
#include <map>
#include <optional>
#include <set>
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

// A library of the game and its files' bytes by name.
struct GameLibrary
{
    std::vector<uint8_t> bytes;
    Library library;
    std::map<std::string, std::vector<uint8_t>> files;
};

bool openLibrary(std::string_view name, GameLibrary& out)
{
    std::optional<std::vector<uint8_t>> bytes = readGameFile(name);

    if (!bytes)
    {
        return false;
    }

    out.bytes = std::move(*bytes);

    if (out.library.open(out.bytes) != LibraryError::None)
    {
        return false;
    }

    for (uint16_t i = 0; i < out.library.count(); ++i)
    {
        const LibraryEntry entry = out.library.entry(i);
        std::vector<uint8_t> file(entry.size);

        if (out.library.read(entry, file) != LibraryRead::Ok)
        {
            return false;
        }

        out.files.emplace(std::string(entry.nameView()), std::move(file));
    }

    return true;
}

// The models of SHPLIB.LBB as the kinds' lookup finds them.
class LibraryShapes final : public ShapeLookup
{
public:
    explicit LibraryShapes(const GameLibrary& library) : library_(library) {}

    Result find(std::string_view fileName, uint8_t& byte7) override
    {
        std::string name(fileName);

        std::transform(name.begin(), name.end(), name.begin(),
                       [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; });

        const auto found = library_.files.find(name);

        if (found == library_.files.end())
        {
            return Result::Missing;
        }

        byte7 = found->second.size() > 7 ? found->second[7] : 0;

        return Result::Found;
    }

private:
    const GameLibrary& library_;
};

// The deepest nesting of a checked model's parts.
int32_t deepest(const ModelShape& shape, int32_t depth)
{
    int32_t most = depth;

    for (int32_t i = 0; i < shape.faceCount(); ++i)
    {
        const ModelFace face = shape.face(i);

        if (face.kind() == ModelFaceKind::PartModel && face.part().reference != 0)
        {
            most = std::max(most, deepest(shape.nested(face.part().reference), depth + 1));
        }
    }

    return most;
}
} // namespace

TEST_CASE("picture data game: every model of SHPLIB.LBB and every kind's model reads")
{
    if (kGameDir == nullptr)
    {
        MESSAGE("skipped: no game folder (REBORN_GAME_DIR)");
        return;
    }

    GameLibrary shapes;

    REQUIRE(openLibrary(kShapeLibraryName, shapes));

    size_t models = 0;
    int32_t mostVisits = 0;
    int32_t deepestNesting = 0;
    std::map<int, size_t> kinds;

    for (const auto& [name, bytes] : shapes.files)
    {
        if (name.size() < 4 || name.substr(name.size() - 4) != ".ssh")
        {
            continue;
        }

        INFO(name);

        Model model;
        const ModelError error = model.open(bytes);

        CHECK_MESSAGE(error == ModelError::None, modelErrorText(error), " at byte ", model.badOffset());

        if (error != ModelError::None)
        {
            continue;
        }

        ++models;
        mostVisits = std::max(mostVisits, model.nestedVisits());
        deepestNesting = std::max(deepestNesting, deepest(model.root(), 0));
        CHECK(model.root().head().tag == 0x2E);

        for (int32_t i = 0; i < model.root().faceCount(); ++i)
        {
            ++kinds[static_cast<int>(model.root().face(i).kind())];
        }
    }

    // SCE 1.5 (verified 2026-12-19): 364 models, the deepest nesting 6, at most 394 nested models drawn in one.
    CHECK(models == 364);
    CHECK(deepestNesting == 6);
    CHECK(mostVisits == 394);
    MESSAGE(models, " models; the deepest nesting ", deepestNesting, ", the most nested models in one ", mostVisits);

    // The kinds' models: each found is one of these and reads; its byte 7 is the kind's.
    const auto list = shapes.files.find(std::string(kShapeListName));

    REQUIRE(list != shapes.files.end());

    LibraryShapes lookup(shapes);
    static ObjectKindTable table{};
    const ObjectKindsResult result = readObjectKinds(list->second, lookup, table);

    REQUIRE(result.error == ObjectKindsError::None);
    CHECK(result.kept == 361);

    // No model in the game folder: every model is SHPLIB.LBB's.
    for (const auto& [name, bytes] : shapes.files)
    {
        if (name.size() > 4 && name.substr(name.size() - 4) == ".ssh")
        {
            CHECK_FALSE(readGameFile(name).has_value());
        }
    }
}

TEST_CASE("picture data game: the picture's tables of FSIM.LBB")
{
    const std::optional<std::vector<uint8_t>> fsim = readGameFile("FSIM.LBB");

    if (!fsim)
    {
        MESSAGE("skipped: no game folder (REBORN_GAME_DIR)");
        return;
    }

    const std::optional<PictureTables> tables = readPictureTables(*fsim);

    REQUIRE(tables.has_value());

    // SCE 1.5 (verified 2026-12-19): 13 bands of the sky and 13 of the ground, the last below every level; the
    // ground's style 5 never drawn, the others in the game's colours from 0xBA on; the meshes' from 0xC4; the ramps
    // in use the identity of 16 twice; the dots' symbols from 1 x 1 to 3 x 3; the patterns from clear to solid.
    CHECK(tables->skyBandsHead.groundFirst == 13);
    CHECK(tables->skyBandsHead.groundCount == 13);
    CHECK(tables->skyBands[25].level == static_cast<int16_t>(0x8000));

    for (size_t i = 1; i < tables->skyBandCount(); ++i)
    {
        CHECK(tables->skyBands[i].level < tables->skyBands[i - 1].level);
    }

    for (size_t i = 0; i < kGroundStyles; ++i)
    {
        CHECK(tables->groundStyles[i].colour == 0xBA + i);
        CHECK(tables->groundStyles[i].depth >= 0x7FF5);
    }

    for (size_t i = 0; i < kMeshStyles; ++i)
    {
        CHECK(tables->meshStyles[i].colour == 0xC4 + i);
    }

    for (size_t i = 0; i < kColourRamps; ++i)
    {
        CHECK(tables->colourRamps[i] == (i & 0xF));
    }

    CHECK(tables->defaultBrightness[1] == 0xA7);
    CHECK(tables->defaultRamps[14] == 0xE);

    const Symbol first = tables->dotSymbols[0].symbol();

    CHECK(first.head().width == 1);
    CHECK(first.rows() == 1);
    CHECK(first.pixel(0, 0));

    const Symbol last = tables->dotSymbols[kDotSymbols - 1].symbol();

    CHECK(last.head().width == 3);
    CHECK(last.rows() == 3);

    for (size_t i = 0; i < 8; ++i)
    {
        CHECK(tables->fillPatterns[0][i] == 0);
        CHECK(tables->fillPatterns[kFillPatterns - 1][i] == 0xFF);
    }

    for (const uint16_t colour : tables->defaultModelColours)
    {
        CHECK(colour == 0);
    }

    // The ground's dots lie ahead and below in the tile's frame; the tiles' spheres shrink by the level.
    for (const auto& point : tables->groundDotPoints)
    {
        CHECK(point[0] < 0);
        CHECK(point[1] < 0);
    }

    CHECK(tables->tileRadii[0] == 5800);
    CHECK(tables->tileRadii[6] == 275);
}

TEST_CASE("picture data game: the map's and the clock's tables of FSIM.LBB")
{
    const std::optional<std::vector<uint8_t>> fsim = readGameFile("FSIM.LBB");

    if (!fsim)
    {
        MESSAGE("skipped: no game folder (REBORN_GAME_DIR)");
        return;
    }

    const std::optional<MapTables> map = readMapTables(*fsim);

    REQUIRE(map.has_value());

    // SCE 1.5 (verified 2026-12-22, the references' map and clock frames' palettes and pictures): the fixed palette's
    // first colours black, dark blue; the face 104 x 72; the marks 8 x 8, the digits 8 x 14; the label's formats.
    CHECK(map->fixedColours[0] == Rgb{0, 0, 0});
    CHECK(map->fixedColours[1] == Rgb{0, 0, 0xA8});
    CHECK(map->stampWidth == 104);
    CHECK(map->stampHeight == 72);

    Symbol symbol;

    REQUIRE(symbol.open(map->symbols[kMapSymbolCursor]) == SymbolError::None);
    CHECK(symbol.head().width == 8);
    REQUIRE(symbol.open(map->digits[0]) == SymbolError::None);
    CHECK(symbol.rows() == 14);
    CHECK(map->labelHeading.view() == " Hdg: %d");
    CHECK(map->labelAltitude.view() == " Alt: %ld");
}

TEST_CASE("picture data game: the time of day's tables and every key file")
{
    const std::optional<std::vector<uint8_t>> fsim = readGameFile("FSIM.LBB");
    GameLibrary fs;

    if (!fsim || !openLibrary(kFsLibraryName, fs))
    {
        MESSAGE("skipped: no game folder (REBORN_GAME_DIR)");
        return;
    }

    const std::optional<TimeOfDayTables> tables = readTimeOfDayTables(*fsim);

    REQUIRE(tables.has_value());

    // SCE 1.5 (verified 2026-12-19): 19 keys, the first two c0000.bin at 0:00 and 3:00, the last two past the day;
    // 15 windows; the cockpit's light from 4:45 to 5:45 and from 19:50 to 21:30.
    CHECK(timeKeyName(tables->keys[0]) == "c0000.bin");
    CHECK(tables->keys[1].time == 3 * 3600 * 16);
    CHECK(timeKeyName(tables->keys[1]) == "c0000.bin");
    CHECK(tables->keys[17].time > kTimeStepsPerDay);
    CHECK(tables->keys[18].time == kTimeStepsPerDay - 1);

    for (size_t i = 2; i < kTimeKeys - 1; ++i)
    {
        CHECK(tables->keys[i].time > tables->keys[i - 1].time);
    }

    CHECK(tables->windowCount == 15);
    CHECK(tables->cockpitLightTimes == std::array<int32_t, 4>{17100, 20700, 71400, 77400});

    // The flags by day and by night (the camera's 1: the day, 2: the sun).
    CHECK((timeFlags(*tables, 12 * 3600 * 16) & 3) == 3);
    CHECK((timeFlags(*tables, 1 * 3600 * 16) & 3) == 0);

    // Every key the table names is in FS.LBB (found by the lookup), reads, and every c*.bin of FS.LBB is named.
    FileLookup lookup;

    lookup.setSlot(FileLookup::kFsSlot, &fs.library);

    std::set<std::string> named;

    for (const TimeKeyEntryRecord& entry : tables->keys)
    {
        const std::string name(timeKeyName(entry));

        INFO(name);
        named.insert(name);

        const FileLookup::Found found = lookup.find(name);

        REQUIRE(found.library == &fs.library);

        const std::optional<TimeKeyRecord> key = readTimeKey(fs.files.at(name));

        REQUIRE(key.has_value());
        CHECK(key->head == 5);
        CHECK(key->sunLight > 0);
        CHECK(key->ambient > 0);
        CHECK(key->sunElevation >= 0);
    }

    size_t keyFiles = 0;

    for (const auto& [name, bytes] : fs.files)
    {
        if (name.size() == 9 && name[0] == 'c' && name.substr(5) == ".bin")
        {
            ++keyFiles;
            CHECK(named.count(name) == 1);
        }
    }

    CHECK(keyFiles == 16);
    CHECK(named.size() == 16);
}

TEST_CASE("picture data game: the rear-view mirrors' names and files")
{
    const std::optional<std::vector<uint8_t>> fsim = readGameFile("FSIM.LBB");
    GameLibrary fs;

    if (!fsim || !openLibrary(kFsLibraryName, fs))
    {
        MESSAGE("skipped: no game folder (REBORN_GAME_DIR)");
        return;
    }

    const auto names = readMirrorNames(*fsim);

    REQUIRE(names.has_value());

    // SCE 1.5 (verified 2026-12-24): mirror1.bin above the panel, 338 x 73 in 82 spans, without the player's own
    // aircraft; mirror2.bin and mirror3.bin at the sides, 131 x 297 and 130 x 296, a span a row, with it.
    std::array<MirrorFile, kMirrors> mirrors{};

    for (size_t i = 0; i < kMirrors; ++i)
    {
        CHECK((*names)[i].view() == "mirror" + std::to_string(i + 1) + ".bin");

        const auto file = fs.files.find(std::string((*names)[i].view()));

        REQUIRE(file != fs.files.end());

        const std::optional<MirrorFile> mirror = readMirrorFile(file->second);

        REQUIRE(mirror.has_value());
        mirrors[i] = *mirror;

        // Every span within the mirror's box, the rows in order.
        for (size_t s = 0; s < mirror->spanCount; ++s)
        {
            const MirrorSpan& span = mirror->spans[s];

            CHECK(span.y >= 0);
            CHECK(span.y < mirror->head.height);
            CHECK(span.x1 >= 0);
            CHECK(span.x1 <= span.x2);
            CHECK(span.x2 < mirror->head.width);

            if (s > 0)
            {
                CHECK(span.y >= mirror->spans[s - 1].y);
            }
        }
    }

    CHECK(mirrors[0].head.x == 152);
    CHECK(mirrors[0].head.y == -77);
    CHECK(mirrors[0].head.width == 338);
    CHECK(mirrors[0].head.height == 73);
    CHECK(mirrors[0].spanCount == 82);
    CHECK(mirrors[0].head.showsPlayer == 0);
    CHECK(mirrors[1].head.width == 131);
    CHECK(mirrors[1].head.height == 297);
    CHECK(mirrors[1].spanCount == 297);
    CHECK(mirrors[1].head.showsPlayer == 1);
    CHECK(mirrors[2].head.width == 130);
    CHECK(mirrors[2].head.height == 296);
    CHECK(mirrors[2].spanCount == 296);
    CHECK(mirrors[2].head.heading == -mirrors[1].head.heading);
}

TEST_CASE("picture data game: the HUD's layout")
{
    GameLibrary fs;

    if (!openLibrary(kFsLibraryName, fs))
    {
        MESSAGE("skipped: no game folder (REBORN_GAME_DIR)");
        return;
    }

    const auto file = fs.files.find(std::string(kHudLayoutName));

    REQUIRE(file != fs.files.end());

    HudLayout layout;

    REQUIRE(layout.open(file->second) == HudLayoutError::None);

    const HudLayoutRecord& head = layout.head();

    // SCE 1.5 (verified 2026-12-19): 2,652 bytes; the places and glyphs the HUD draws.
    CHECK(file->second.size() == 2652);
    CHECK(head.speed.x == -106);
    CHECK(head.speed.y == -100);
    CHECK(head.altitude.x == 70);
    CHECK(head.headingTape.y == -88);
    CHECK(head.headingTapeLayout.scale == -3600);
    CHECK(head.headingTapeLayout.unit == 0x4000);
    CHECK(head.headingTapeLayout.labelFormat == 0);
    CHECK(head.pitchLine.right == 82);
    CHECK(head.rangeScaleLayout.length == -146);
    CHECK(head.landingScaleLayout.maximum == 160);
    CHECK(head.glyphs[kHudGlyphPitchNumber] == 0);
    CHECK(head.glyphs[kHudGlyphStations] == 0);
    CHECK(head.stationGlyphPlaces == 0);
    CHECK(head.stationNumberPlaces == 0);
    CHECK(layout.aircraftSymbolHead().count == 10);
    CHECK(layout.aircraftSymbolHead().width == 1);

    const Symbol boresight = layout.glyph(head.glyphs[kHudGlyphBoresight]);

    CHECK(boresight.head().width == 17);
    CHECK(boresight.rows() == 17);
    CHECK(boresight.head().hotX == 8);

    // A cross with a gap at its centre, the file's high bit first.
    CHECK(boresight.pixel(8, 0));
    CHECK(boresight.pixel(0, 8));
    CHECK_FALSE(boresight.pixel(8, 8));
    CHECK_FALSE(boresight.pixel(7, 7));

    const Symbol ticks = layout.glyph(head.headingTapeLayout.ticksGlyph);

    CHECK(ticks.head().width == 394);

    // The last glyph ends at the file's end.
    const Symbol contact = layout.glyph(head.glyphs[kHudGlyphContactFrame]);

    CHECK(head.glyphs[kHudGlyphContactFrame] - kHudOffsetBase + contact.size() == file->second.size());
}

TEST_CASE("picture data game: the cells' objects the original keeps")
{
    GameLibrary shapes;
    GameLibrary map;

    if (!openLibrary(kShapeLibraryName, shapes) || !openLibrary(kMapLibraryName, map))
    {
        MESSAGE("skipped: no game folder (REBORN_GAME_DIR)");
        return;
    }

    LibraryShapes lookup(shapes);
    static ObjectKindTable kinds{};

    REQUIRE(readObjectKinds(shapes.files.at(std::string(kShapeListName)), lookup, kinds).error ==
            ObjectKindsError::None);

    std::array<size_t, 4> kept{};
    size_t objects = 0;

    for (const auto& [name, bytes] : map.files)
    {
        if (name.size() != 11)
        {
            continue;
        }

        MapSubBlock block;

        REQUIRE(block.open(bytes) == MapError::None);

        for (size_t c = 0; c < MapSubBlock::kCells; ++c)
        {
            if (!block.cell(c).hasObjects)
            {
                continue;
            }

            const CellObjectList list = block.cell(c).objectList();

            for (int32_t k = 0; k < list.count(); ++k)
            {
                ++objects;

                for (int32_t detail = 0; detail < 4; ++detail)
                {
                    kept[static_cast<size_t>(detail)] += cellObjectKept(list.entry(k), kinds, detail) ? 1 : 0;
                }
            }
        }
    }

    // More detail keeps more; at 3 (FSIM.LBB's own) every object of MAP.LBB (verified 2026-12-19).
    CHECK(objects == 83459);
    CHECK(kept == std::array<size_t, 4>{5487, 6789, 24590, 83459});
    MESSAGE("MAP.LBB: ", objects, " cells' objects; kept by the detail 0..3: ", kept[0], ", ", kept[1], ", ", kept[2],
            ", ", kept[3]);
}
