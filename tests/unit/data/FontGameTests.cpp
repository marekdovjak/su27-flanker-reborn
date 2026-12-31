// The game's own fonts (the desktop, with the game folder given to CMake as REBORN_GAME_DIR; without it the cases say
// so and pass): every *.fnt of the libraries converts, and no other file reads as a font
// (.claude/docs/pictures.md "Tests").
#define _CRT_SECURE_NO_WARNINGS // std::fopen, as the other platforms have it
#include "data/FileLookup.h"
#include "data/Font.h"
#include "data/Library.h"

#include <doctest/doctest.h>

#include <cstdio>
#include <iterator>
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

struct Expected
{
    std::string_view name;
    FontForm form;
    uint16_t width;
    uint16_t height;
};

// The five fonts of FS.LBB as they are (pictures.md "The fonts").
constexpr Expected kFonts[] = {
    {"fint8x16.fnt", FontForm::Glyphs, 8, 16}, {"fint8x8.fnt", FontForm::Glyphs, 8, 8},
    {"font6x8.fnt", FontForm::Glyphs, 6, 8},   {"font8x16.fnt", FontForm::Rows, 8, 16},
    {"font8x8.fnt", FontForm::Rows, 8, 8},
};

bool glyphHasPixels(std::span<const uint8_t> drawing, const Font& font, uint8_t glyph)
{
    for (uint32_t y = 0; y < font.height(); ++y)
    {
        for (uint32_t x = 0; x < font.width(); ++x)
        {
            if (fontPixel(drawing, glyph, x, y))
            {
                return true;
            }
        }
    }

    return false;
}

// A converted font's glyphs: the space empty, the letters and digits drawn, no bit set past the width.
void checkGlyphs(const std::string& name, const Font& font, std::span<const uint8_t> drawing)
{
    CHECK_MESSAGE(!glyphHasPixels(drawing, font, ' '), name << ": the space has pixels");

    for (const char* range : {"AZ", "az", "09"})
    {
        for (int glyph = range[0]; glyph <= range[1]; ++glyph)
        {
            CHECK_MESSAGE(glyphHasPixels(drawing, font, static_cast<uint8_t>(glyph)),
                          name << ": glyph " << glyph << " has no pixels");
        }
    }

    size_t pastWidth = 0;
    const size_t rowBytes = font.rowBytes();
    const uint32_t lastBits = font.width() % 8;

    for (size_t row = 0; row < Font::kGlyphs * font.height() && lastBits != 0; ++row)
    {
        const uint8_t last = drawing[Font::kHeadSize + row * rowBytes + rowBytes - 1];

        pastWidth += (last >> lastBits) != 0 ? 1 : 0;
    }

    CHECK_MESSAGE(pastWidth == 0, name << ": " << pastWidth << " rows with bits past the width");
}
} // namespace

TEST_CASE("fonts game: every font of the libraries converts")
{
    if (kGameDir == nullptr)
    {
        MESSAGE("skipped: no game folder (REBORN_GAME_DIR)");
        return;
    }

    size_t fonts = 0;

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

            const std::string_view entryName = entry.nameView();
            const std::string name = std::string(libraryName) + "/" + std::string(entryName);
            const bool fnt = entryName.size() > 4 && entryName.substr(entryName.size() - 4) == ".fnt";
            Font font;
            const FontError error = font.open(file);

            if (!fnt)
            {
                CHECK_MESSAGE(error != FontError::None, name << ": reads as a font");
                continue;
            }

            ++fonts;
            REQUIRE_MESSAGE(error == FontError::None, name << ": " << fontErrorText(error));
            CHECK(libraryName == kFsLibraryName);

            const Expected* expected = nullptr;

            for (const Expected& known : kFonts)
            {
                expected = known.name == entryName ? &known : expected;
            }

            REQUIRE_MESSAGE(expected != nullptr, name << ": a font not known");
            CHECK(font.form() == expected->form);
            CHECK(font.width() == expected->width);
            CHECK(font.height() == expected->height);

            std::vector<uint8_t> drawing(font.convertedSize());

            REQUIRE(font.convert(drawing) == FontError::None);
            MESSAGE(name << ": " << std::string(font.form() == FontForm::Rows ? "the older form" : "the drawing form")
                         << ", " << font.width() << " x " << font.height());
            checkGlyphs(name, font, drawing);
        }
    }

    CHECK(fonts == std::size(kFonts));
}

TEST_CASE("fonts game: the fonts the original loads are found in FS.LBB")
{
    if (kGameDir == nullptr)
    {
        MESSAGE("skipped: no game folder (REBORN_GAME_DIR)");
        return;
    }

    const std::optional<std::vector<uint8_t>> map = readGameFile(kMapLibraryName);
    const std::optional<std::vector<uint8_t>> fs = readGameFile(kFsLibraryName);

    REQUIRE((map.has_value() && fs.has_value()));

    Library mapLibrary;
    Library fsLibrary;

    REQUIRE(mapLibrary.open(*map) == LibraryError::None);
    REQUIRE(fsLibrary.open(*fs) == LibraryError::None);

    FileLookup lookup;

    lookup.setSlot(FileLookup::kMapSlot, &mapLibrary);
    lookup.setSlot(FileLookup::kFsSlot, &fsLibrary);

    for (const std::string_view name : {kWesternFontName, kFont8x8Name, kFont8x16Name})
    {
        const FileLookup::Found found = lookup.find(name);

        CHECK_MESSAGE(found.library == &fsLibrary, name << ": not in FS.LBB");
    }
}
