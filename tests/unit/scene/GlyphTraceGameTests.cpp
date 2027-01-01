// The game's own glyphs traced (scene's GlyphTrace, .claude/docs/pictures.md "The glyphs traced", "Tests"): every
// glyph of the five fonts of FS.LBB and every glyph of the HUD's layout hsu27hud.dat traced, each outline within a
// pixel of its bitmap, the HUD's with their strokes taken out as lines too. The desktop, with the game folder given to
// CMake as REBORN_GAME_DIR (without it the cases say so and pass).
#define _CRT_SECURE_NO_WARNINGS // std::fopen, as the other platforms have it
#include "data/FileLookup.h"
#include "data/Font.h"
#include "data/HudLayout.h"
#include "data/Library.h"
#include "data/Symbol.h"
#include "scene/GlyphTrace.h"

#include "unit/scene/GlyphFit.h"

#include <doctest/doctest.h>

#include <cmath>
#include <cstdio>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

using namespace reborn;

namespace
{
#if defined(REBORN_GAME_DIR_STRING)
const char* const kGameDir = REBORN_GAME_DIR_STRING;
#else
const char* kGameDir = nullptr; // not const: MSVC 14.44 (VS 2022) warns C4127 on a constant test
#endif

std::optional<std::vector<uint8_t>> readGameFile(const std::string& name)
{
    if (kGameDir == nullptr)
    {
        return std::nullopt;
    }

    std::FILE* file = std::fopen((std::string(kGameDir) + "/" + name).c_str(), "rb");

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

// A file of FS.LBB.
std::optional<std::vector<uint8_t>> fsFile(std::string_view name)
{
    static std::optional<std::vector<uint8_t>> fs = readGameFile(std::string(data::kFsLibraryName));

    if (!fs)
    {
        return std::nullopt;
    }

    data::Library library;

    if (library.open(*fs) != data::LibraryError::None)
    {
        return std::nullopt;
    }

    for (uint16_t i = 0; i < library.count(); ++i)
    {
        const data::LibraryEntry entry = library.entry(i);

        if (entry.nameView() == name)
        {
            std::vector<uint8_t> file(entry.size);

            if (library.read(entry, file) != data::LibraryRead::Ok)
            {
                return std::nullopt;
            }

            return file;
        }
    }

    return std::nullopt;
}

struct Worst
{
    float shapeToBitmap = 0.0f;
    float bitmapToShape = 0.0f;
    std::string where;
};

void checkGlyph(scene::GlyphTracer& tracer, const scene::GlyphBitmap& glyph, const std::string& name, Worst& worst)
{
    REQUIRE_MESSAGE(tracer.trace(glyph), name << ": not traced (its outline larger than the tracer holds)");

    const tests::GlyphFit fit = tests::glyphFit(glyph, tracer.triangles());

    CHECK_MESSAGE(fit.shapeToBitmap <= 1.0f, name << ": the outline " << fit.shapeToBitmap << " pixels off its bitmap");
    CHECK_MESSAGE(fit.bitmapToShape <= 1.0f, name << ": a pixel " << fit.bitmapToShape << " pixels off the outline");

    if (fit.shapeToBitmap > worst.shapeToBitmap || fit.bitmapToShape > worst.bitmapToShape)
    {
        worst.where = name;
    }

    worst.shapeToBitmap = fit.shapeToBitmap > worst.shapeToBitmap ? fit.shapeToBitmap : worst.shapeToBitmap;
    worst.bitmapToShape = fit.bitmapToShape > worst.bitmapToShape ? fit.bitmapToShape : worst.bitmapToShape;
}
} // namespace

TEST_CASE("glyph trace game: every glyph of the five fonts within a pixel of its bitmap")
{
    if (kGameDir == nullptr)
    {
        MESSAGE("skipped: no game folder (REBORN_GAME_DIR)");
        return;
    }

    const auto tracer = std::make_unique<scene::GlyphTracer>();
    const auto glyph = std::make_unique<scene::GlyphBitmap>();

    for (const char* name : {"fint8x16.fnt", "fint8x8.fnt", "font6x8.fnt", "font8x16.fnt", "font8x8.fnt"})
    {
        const std::optional<std::vector<uint8_t>> file = fsFile(name);

        REQUIRE_MESSAGE(file.has_value(), name << ": not in FS.LBB");

        data::Font font;

        REQUIRE(font.open(*file) == data::FontError::None);

        std::vector<uint8_t> drawing(font.convertedSize());

        REQUIRE(font.convert(drawing) == data::FontError::None);

        Worst worst;
        size_t triangles = 0;

        for (int c = 0; c < 256; ++c)
        {
            REQUIRE(scene::fontGlyph(drawing, static_cast<uint8_t>(c), *glyph));
            checkGlyph(*tracer, *glyph, std::string(name) + " glyph " + std::to_string(c), worst);
            triangles += tracer->triangleCount();
        }

        MESSAGE(name << ": 256 glyphs traced, " << triangles << " triangles; the farthest outline "
                     << worst.shapeToBitmap << " px, the farthest pixel " << worst.bitmapToShape << " px ("
                     << worst.where << ")");
    }
}

TEST_CASE("glyph trace game: every glyph of the HUD's layout within a pixel of its bitmap")
{
    if (kGameDir == nullptr)
    {
        MESSAGE("skipped: no game folder (REBORN_GAME_DIR)");
        return;
    }

    const std::optional<std::vector<uint8_t>> file = fsFile(data::kHudLayoutName);

    REQUIRE(file.has_value());

    data::HudLayout layout;

    REQUIRE(layout.open(*file) == data::HudLayoutError::None);

    const data::HudLayoutRecord& head = layout.head();
    std::set<uint16_t> offsets;

    for (const uint16_t offset : head.glyphs)
    {
        offsets.insert(offset);
    }

    for (const uint16_t offset :
         {head.headingTapeLayout.frameGlyph, head.headingTapeLayout.ticksGlyph, head.rangeScaleLayout.glyph,
          head.rangeMarkGlyph, head.landingScaleLayout.glyph, head.landingMarkGlyph})
    {
        offsets.insert(offset);
    }

    offsets.erase(0);

    const auto tracer = std::make_unique<scene::GlyphTracer>();
    const auto glyph = std::make_unique<scene::GlyphBitmap>();
    const auto whole = std::make_unique<scene::GlyphBitmap>();
    std::map<uint16_t, size_t> strokesOf;
    std::map<uint16_t, size_t> left; // the triangles of what the strokes leave
    Worst worst;

    for (const uint16_t offset : offsets)
    {
        const std::span<const uint8_t> bytes =
            std::span<const uint8_t>(*file).subspan(static_cast<size_t>(offset - data::kHudOffsetBase));
        int32_t hotX = 0;
        int32_t hotY = 0;
        data::Symbol symbol;

        REQUIRE(symbol.open(bytes) == data::SymbolError::None);
        REQUIRE_MESSAGE(scene::symbolGlyph(bytes, *glyph, hotX, hotY),
                        "the HUD's glyph at " << offset << ": " << symbol.head().width << " x " << symbol.rows());
        checkGlyph(*tracer, *glyph, "the HUD's glyph at " + std::to_string(offset), worst);
        MESSAGE("the HUD's glyph at " << offset << ": " << glyph->width << " x " << glyph->height << ", "
                                      << tracer->triangleCount() << " triangles");

        // Its strokes as lines a pixel wide, half a pixel past their ends, and what is left traced: the same shape.
        *whole = *glyph;
        tracer->takeStrokes(*glyph);

        const std::vector<scene::GlyphTracer::Edge> strokes(tracer->strokes().begin(), tracer->strokes().end());

        REQUIRE(tracer->trace(*glyph));

        std::vector<float> shape(tracer->triangles().begin(), tracer->triangles().end());

        for (const scene::GlyphTracer::Edge& s : strokes)
        {
            const float length = std::hypot(s.b.x - s.a.x, s.b.y - s.a.y);
            const float dx = (s.b.x - s.a.x) / length * 0.5f;
            const float dy = (s.b.y - s.a.y) / length * 0.5f;

            for (const auto& [end, side] : {std::pair{0, -1}, std::pair{1, -1}, std::pair{1, 1}, std::pair{0, -1},
                                            std::pair{1, 1}, std::pair{0, 1}})
            {
                const float along = end == 0 ? -1.0f : 1.0f;
                const scene::GlyphTracer::Point& p = end == 0 ? s.a : s.b;
                const float across = static_cast<float>(side);

                shape.push_back(p.x + along * dx - across * dy);
                shape.push_back(p.y + along * dy + across * dx);
            }
        }

        const tests::GlyphFit fit = tests::glyphFit(*whole, shape);

        CHECK_MESSAGE(fit.shapeToBitmap <= 1.0f, offset << ": the strokes " << fit.shapeToBitmap << " pixels off");
        CHECK_MESSAGE(fit.bitmapToShape <= 1.0f, offset << ": a pixel " << fit.bitmapToShape << " pixels off");
        strokesOf[offset] = strokes.size();
        left[offset] = tracer->triangleCount();
    }

    // The large ones: the vertical scale, the heading tape's line and the marks below the boresight are strokes alone,
    // the landing's scale strokes and its numbers.
    for (const uint16_t offset : {head.rangeScaleLayout.glyph, head.headingTapeLayout.ticksGlyph,
                                  head.glyphs[data::kHudGlyphFixedLines], head.glyphs[data::kHudGlyphBoresight]})
    {
        CAPTURE(offset);
        CHECK(strokesOf[offset] >= 4);
        CHECK(left[offset] == 0);
    }

    CHECK(strokesOf[head.landingScaleLayout.glyph] >= 4);
    CHECK(left[head.landingScaleLayout.glyph] > 0);

    MESSAGE(offsets.size() << " glyphs of the HUD traced; the farthest outline " << worst.shapeToBitmap
                           << " px, the farthest pixel " << worst.bitmapToShape << " px (" << worst.where << ")");
}
