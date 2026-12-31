// The game's own palette and pictures (the desktop, with the game folder given to CMake as REBORN_GAME_DIR; without
// it the cases say so and pass): the palette from FSIM.LBB, SU27.PCX, every *.IMG of the game folder and every picture
// in the libraries convert (.claude/docs/pictures.md "Tests").
#define _CRT_SECURE_NO_WARNINGS // std::fopen, as the other platforms have it
#include "data/FileLookup.h"
#include "data/Library.h"
#include "data/Palette.h"
#include "data/Pcx.h"
#include "data/Picture.h"

#include <doctest/doctest.h>

#include <array>
#include <cstdio>
#include <optional>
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

std::optional<GamePalette> gamePalette()
{
    const std::optional<std::vector<uint8_t>> fsim = readGameFile("FSIM.LBB");

    if (!fsim)
    {
        return std::nullopt;
    }

    return readGamePalette(*fsim);
}

// A picture converted: opened, its size the file's, mapped to the game's palette, expanded; every mapped index one
// the nearest colour gives (10 .. 10 + nearestCount - 1), or 0 for an index no colour names.
void convertPicture(const std::string& name, std::vector<uint8_t> bytes, const GamePalette& palette)
{
    Picture picture;
    const PictureError error = picture.open(bytes);

    REQUIRE_MESSAGE(error == PictureError::None, name << ": " << pictureErrorText(error));
    CHECK_MESSAGE(picture.size() == bytes.size(),
                  name << ": " << picture.size() << " bytes by its head, " << bytes.size() << " in the file");
    picture.remap(palette, {});

    std::vector<uint8_t> pixels(static_cast<size_t>(picture.width()) * picture.height());
    std::vector<uint8_t> drawn(pixels.size());

    REQUIRE(picture.expand(pixels, drawn));

    size_t outside = 0;
    size_t shown = 0;
    const int32_t last = kGameColourBase + palette.nearestCount - 1;

    for (size_t i = 0; i < pixels.size(); ++i)
    {
        if (drawn[i] != 0)
        {
            ++shown;
            outside += pixels[i] < kGameColourBase || pixels[i] > last ? 1 : 0;
        }
    }

    MESSAGE(name << ": form " << static_cast<int>(picture.form()) << ", " << picture.width() << " x "
                 << picture.height() << ", hot spot " << picture.hotX() << ", " << picture.hotY() << ", "
                 << picture.colourCount() << " colours, " << shown << " pixels shown");
    CHECK_MESSAGE(outside == 0, name << ": " << outside << " pixels outside the nearest colours");
}
} // namespace

TEST_CASE("pictures game: the palette from FSIM.LBB")
{
    if (kGameDir == nullptr)
    {
        MESSAGE("skipped: no game folder (REBORN_GAME_DIR)");
        return;
    }

    const std::optional<GamePalette> palette = gamePalette();

    REQUIRE(palette.has_value());

    // The nearest colour looks only at the colours before the day's.
    CHECK(palette->nearestCount == static_cast<int32_t>(GamePalette::kFirstDayColour));
    CHECK(palette->colours[0] == Rgb{0, 0, 0});
    CHECK(palette->frameColour(10) == Rgb{0, 0, 0});

    for (const KeptColour& kept : palette->kept)
    {
        CHECK(kept.index < GamePalette::kColours);
    }
}

TEST_CASE("pictures game: SU27.PCX")
{
    if (kGameDir == nullptr)
    {
        MESSAGE("skipped: no game folder (REBORN_GAME_DIR)");
        return;
    }

    const std::optional<std::vector<uint8_t>> file = readGameFile("SU27.PCX");

    REQUIRE(file.has_value());

    PcxPicture picture;

    REQUIRE(picture.open(*file) == PcxError::None);
    CHECK(picture.width() == 640);
    CHECK(picture.height() == 480);

    std::vector<uint8_t> pixels(static_cast<size_t>(picture.width()) * picture.height());
    std::array<Rgb, 256> palette{};
    const PcxError error = picture.decode(pixels, palette);

    REQUIRE_MESSAGE(error == PcxError::None, pcxErrorText(error));

    // Every pixel one of the colours the original shows (0..235: the frame's 10..245).
    uint8_t highest = 0;

    for (const uint8_t pixel : pixels)
    {
        highest = pixel > highest ? pixel : highest;
    }

    MESSAGE("SU27.PCX: the highest pixel " << static_cast<int>(highest));
    CHECK(highest < GamePalette::kColours);
}

TEST_CASE("pictures game: every picture of the game folder and of the libraries converts")
{
    if (kGameDir == nullptr)
    {
        MESSAGE("skipped: no game folder (REBORN_GAME_DIR)");
        return;
    }

    const std::optional<GamePalette> palette = gamePalette();

    REQUIRE(palette.has_value());

    for (int i = 0; i < 8; ++i)
    {
        const std::string name = "SW0" + std::to_string(i) + ".IMG";
        const std::optional<std::vector<uint8_t>> bytes = readGameFile(name);

        REQUIRE_MESSAGE(bytes.has_value(), name << ": cannot be read");
        convertPicture(name, *bytes, *palette);
    }

    // In the libraries: every *.img, and any other file that reads as a picture (none in SCE 1.5).
    size_t pictures = 0;

    for (const std::string_view libraryName : {kMapLibraryName, kDemoMapLibraryName, kFsLibraryName, kShapeLibraryName})
    {
        const std::optional<std::vector<uint8_t>> bytes = readGameFile(libraryName);

        REQUIRE(bytes.has_value());

        Library library;

        REQUIRE(library.open(*bytes) == LibraryError::None);

        for (uint16_t i = 0; i < library.count(); ++i)
        {
            const LibraryEntry entry = library.entry(i);
            std::vector<uint8_t> file(entry.size);

            REQUIRE(library.read(entry, file) == LibraryRead::Ok);

            const std::string name = std::string(libraryName) + "/" + std::string(entry.nameView());
            const bool img = name.size() > 4 && name.substr(name.size() - 4) == ".img";
            Picture probe;
            std::vector<uint8_t> copy = file;
            const bool reads = probe.open(copy) == PictureError::None && probe.size() == file.size();

            CHECK_MESSAGE(reads == img, name << (img ? ": does not read as a picture" : ": reads as a picture"));

            if (img)
            {
                ++pictures;
                convertPicture(name, file, *palette);
            }
        }
    }

    CHECK(pictures == 2); // htan.img and sun.img in FS.LBB
}
