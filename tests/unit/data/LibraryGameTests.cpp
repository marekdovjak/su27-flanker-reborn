// The game's own libraries (the desktop, with the game folder given to CMake as REBORN_GAME_DIR; without it the
// cases say so and pass): all four open, every file's CRC matches, every name is found; the CRC-16 table and the
// count of library slots equal the original's in FSIM.LBB (.claude/docs/lbb.md "Tests").
#define _CRT_SECURE_NO_WARNINGS // std::fopen, as the other platforms have it
#include "data/Crc16.h"
#include "data/FileLookup.h"
#include "data/Library.h"
#include "data/PeImage.h"

#include <doctest/doctest.h>

#include <cstdio>
#include <optional>
#include <string>
#include <vector>

using namespace reborn::data;

namespace
{
// Where SCE 1.5's FSIM.LBB keeps them: addresses of its loaded image.
constexpr uint32_t kCrcTableAddress = 0x4621D8;     // the CRC-16 table, 256 entries of 16 bits
constexpr uint32_t kLibrarySlotsAddress = 0x462D08; // the count of library slots the loader asks, 32 bits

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

// A library of the game folder with its bytes.
struct GameLibrary
{
    std::vector<uint8_t> bytes;
    Library library;
};

bool openGameLibrary(std::string_view name, GameLibrary& game)
{
    std::optional<std::vector<uint8_t>> bytes = readGameFile(name);

    REQUIRE_MESSAGE(bytes.has_value(), std::string(name) << ": cannot be read");
    game.bytes = std::move(*bytes);

    const LibraryError error = game.library.open(game.bytes);

    CHECK_MESSAGE(error == LibraryError::None,
                  std::string(name) << ": " << libraryErrorText(error) << " (entry " << game.library.badEntry() << ")");

    return error == LibraryError::None;
}
} // namespace

TEST_CASE("lbb game: every library opens, every file's CRC matches, every name is found")
{
    if (kGameDir == nullptr)
    {
        MESSAGE("skipped: no game folder (REBORN_GAME_DIR)");
        return;
    }

    for (const std::string_view name : {kMapLibraryName, kDemoMapLibraryName, kFsLibraryName, kShapeLibraryName})
    {
        GameLibrary game;

        if (!openGameLibrary(name, game))
        {
            continue;
        }

        const Library& library = game.library;

        CHECK(library.version() == LibraryVersion::V200);

        size_t wrong = 0;
        size_t missed = 0;
        size_t bytes = 0;
        std::vector<uint8_t> buffer(0x10000);

        for (uint16_t i = 0; i < library.count(); ++i)
        {
            const LibraryEntry entry = library.entry(i);

            if (library.read(entry, buffer) != LibraryRead::Ok)
            {
                ++wrong;
            }

            bytes += entry.size;

            std::string upper(entry.nameView());

            for (char& c : upper)
            {
                c = c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c;
            }

            const std::optional<LibraryEntry> found = library.find(upper);

            if (!found || found->index != i)
            {
                ++missed;
            }
        }

        MESSAGE(std::string(name) << ": " << library.count() << " files, " << bytes << " bytes");
        CHECK_MESSAGE(wrong == 0, std::string(name) << ": " << wrong << " files with a wrong CRC");
        CHECK_MESSAGE(missed == 0, std::string(name) << ": " << missed << " names not found");
    }
}

TEST_CASE("lbb game: the lookup over the slots as the original fills them")
{
    if (kGameDir == nullptr)
    {
        MESSAGE("skipped: no game folder (REBORN_GAME_DIR)");
        return;
    }

    GameLibrary map;
    GameLibrary fs;
    GameLibrary shapes;

    REQUIRE(openGameLibrary(kMapLibraryName, map));
    REQUIRE(openGameLibrary(kFsLibraryName, fs));
    REQUIRE(openGameLibrary(kShapeLibraryName, shapes));

    FileLookup lookup;

    lookup.setSlot(FileLookup::kMapSlot, &map.library);
    lookup.setSlot(FileLookup::kFsSlot, &fs.library);
    CHECK(lookup.find("fint8x16.fnt").library == &fs.library);
    CHECK(lookup.find("HSU27HUD.DAT").library == &fs.library);
    CHECK(lookup.find("0000000.map").library == &map.library);
    CHECK(lookup.find("su27.pcx").library == nullptr); // the game folder's
    CHECK(lookup.find("shplib.bin").library == nullptr);
    lookup.setSlot(FileLookup::kMapSlot, &shapes.library); // while the object kinds load
    CHECK(lookup.find("shplib.bin").library == &shapes.library);
}

TEST_CASE("lbb game: the CRC-16 table and the library slots equal the original's")
{
    if (kGameDir == nullptr)
    {
        MESSAGE("skipped: no game folder (REBORN_GAME_DIR)");
        return;
    }

    const std::optional<std::vector<uint8_t>> fsim = readGameFile("FSIM.LBB");

    REQUIRE(fsim.has_value());

    const std::optional<PeImage> image = PeImage::parse(*fsim);

    REQUIRE(image.has_value());

    const auto table = image->bytesAt(kCrcTableAddress, 512);

    REQUIRE(table.has_value());

    size_t differences = 0;

    for (size_t i = 0; i < 512; ++i)
    {
        differences += (*table)[i] != crc16TableByte(i) ? 1 : 0;
    }

    CHECK(differences == 0);

    const auto slots = image->bytesAt(kLibrarySlotsAddress, 4);

    REQUIRE(slots.has_value());

    const uint32_t count =
        (*slots)[0] | (*slots)[1] << 8 | (*slots)[2] << 16 | static_cast<uint32_t>((*slots)[3]) << 24;

    CHECK(count == FileLookup::kSlots);
}
