// data's picture tables and time of day's tables read from a PE file written here (two sections where SCE 1.5's
// FSIM.LBB has them), the time of day's choices of keys and flags, a key's file, the HUD's layout written here, whole
// and damaged; every platform. The player's own files: PictureDataGameTests.cpp (the desktop, with the game).
#include "data/HudLayout.h"
#include "data/MirrorFile.h"
#include "data/PictureTables.h"
#include "data/Settings.h"
#include "data/TimeOfDay.h"

#include "unit/Test.h"

#include <array>
#include <cstdint>
#include <span>

using namespace reborn::data;

namespace
{
constexpr uint32_t kBase = 0x400000;
constexpr size_t kPe = 0x80;

struct Section
{
    uint32_t address; // of the image
    uint32_t size;
    uint32_t offset; // in the file
};

constexpr std::array<Section, 2> kSections{{
    {0x462000, 0x4000, 0x400},
    {0x47B000, 0x1000, 0x4400},
}};
constexpr size_t kFileSize = 0x5400;

using File = std::array<uint8_t, kFileSize>;

// Static: too large for a phone's stack.
File gFile{};

void put8(uint32_t offset, uint32_t value)
{
    gFile[offset] = static_cast<uint8_t>(value);
}

void put16(uint32_t offset, uint32_t value)
{
    put8(offset, value & 0xFF);
    put8(offset + 1, (value >> 8) & 0xFF);
}

void put32(uint32_t offset, uint32_t value)
{
    put16(offset, value & 0xFFFF);
    put16(offset + 2, value >> 16);
}

uint32_t at(uint32_t address)
{
    for (const Section& section : kSections)
    {
        if (address >= section.address && address < section.address + section.size)
        {
            return section.offset + (address - section.address);
        }
    }

    return 0;
}

constexpr uint32_t kBands = 0x465500;
constexpr uint32_t kGroundStylesAt = 0x465600;
constexpr uint32_t kMeshStylesAt = 0x465700;
constexpr uint32_t kRamps = 0x4647E0;
constexpr uint32_t kSymbols = 0x465900;

// A PE file with every table: 2 sky bands and 3 ground bands, styles and patterns numbered by their place, 8 dots'
// symbols of 1..3 pixels square, 19 keys every 100 steps named "kNN.bin", 3 windows.
void makeFile()
{
    gFile = File{};
    put16(0, 0x5A4D);
    put32(0x3C, kPe);
    put32(kPe, 0x4550);
    put16(kPe + 4, 0x14C);
    put16(kPe + 6, static_cast<uint32_t>(kSections.size()));
    put16(kPe + 20, 0xE0);

    const uint32_t optional = kPe + 24;

    put16(optional, 0x10B);
    put32(optional + 28, kBase);

    for (size_t i = 0; i < kSections.size(); ++i)
    {
        const uint32_t header = optional + 0xE0 + static_cast<uint32_t>(i * 40);

        put32(header + 8, kSections[i].size);
        put32(header + 12, kSections[i].address - kBase);
        put32(header + 16, kSections[i].size);
        put32(header + 20, kSections[i].offset);
    }

    put32(at(kColourTablesAddress + kSkyBandsSlot), kBands);
    put32(at(kColourTablesAddress + kGroundStylesSlot), kGroundStylesAt);
    put32(at(kColourTablesAddress + kMeshStylesSlot), kMeshStylesAt);
    put16(at(kBands), 2);
    put16(at(kBands + 2), 3);

    for (uint32_t i = 0; i < 5; ++i)
    {
        const uint32_t band = at(kBands + 4 + 5 * i);

        put16(band, 0x4000 - 0x1000 * i);
        put8(band + 2, 0xA0 + i);
        put8(band + 3, i);
        put8(band + 4, 0x10);
    }

    for (uint32_t i = 0; i < kGroundStyles; ++i)
    {
        const uint32_t style = at(kGroundStylesAt + 7 * i);

        put8(style, i % 3);
        put8(style + 1, 0xBA + i);
        put8(style + 3, i == 0 ? 0xFF : i);
        put16(style + 5, 0x7FF0 + i);
    }

    for (uint32_t i = 0; i < kMeshStyles; ++i)
    {
        const uint32_t style = at(kMeshStylesAt + 4 * i);

        put8(style, 0xC4 + i);
        put16(style + 2, 0x10);
    }

    put32(at(kColourRampsAddress), kRamps);

    for (uint32_t i = 0; i < kColourRamps; ++i)
    {
        put8(at(kRamps + i), i & 0xF);
    }

    for (uint32_t i = 0; i < kDefaultColours; ++i)
    {
        put16(at(kDefaultBrightnessAddress + 2 * i), i < 8 ? 0xA7 : 0xFF);
        put8(at(kDefaultRampsAddress + i), i == 7 ? 0xF : i & 7);
    }

    for (uint32_t i = 0; i < kDotSymbols; ++i)
    {
        const uint32_t symbol = kSymbols + 16 * i;

        put32(at(kDotSymbolsAddress + 4 * i), symbol);

        const uint32_t size = 1 + i % 3;

        put16(at(symbol), size);
        put16(at(symbol + 2), size);
        put16(at(symbol + 4), size / 2);
        put16(at(symbol + 6), size / 2);
        put16(at(symbol + 8), 1);

        for (uint32_t row = 0; row < size; ++row)
        {
            put8(at(symbol + 10 + row), 0xE0);
        }

        put8(at(symbol + 10 + size), 0x55); // after the symbol: not its own
    }

    for (uint32_t i = 0; i < kFillPatterns * 8; ++i)
    {
        put8(at(kFillPatternsAddress + i), i / 8);
    }

    for (uint32_t i = 0; i < kModelColourSlots; ++i)
    {
        put16(at(kDefaultModelColoursAddress + 2 * i), 0x100 + i);
    }

    for (uint32_t i = 0; i < kGroundDotPoints * 2; ++i)
    {
        put16(at(kGroundDotPointsAddress + 2 * i), 0x10000 - 100 * (i + 1));
    }

    for (uint32_t i = 0; i < kTileLevels; ++i)
    {
        put16(at(kTileRadiiAddress + 2 * i), 6000 >> i);
    }

    for (uint32_t i = 0; i < kSceneSlots; ++i)
    {
        put16(at(kSceneSlotsAddress + 2 * i), 0x8000 + i);
    }

    put8(at(kModelLodShiftAddress), 2);
    put32(at(kDrawSeedAddress), 0x12345678);
    put32(at(kObjectDetailAddress), 6);

    for (uint32_t i = 0; i < kTimeKeys; ++i)
    {
        const uint32_t entry = at(kTimeKeysAddress + 16 * i);

        put32(entry, 100 * i);
        put8(entry + 4, 'k');
        put8(entry + 5, '0' + i / 10);
        put8(entry + 6, '0' + i % 10);
        put8(entry + 7, '.');
        put8(entry + 8, 'b');
        put8(entry + 9, 'i');
        put8(entry + 10, 'n');
    }

    const std::array<std::array<uint32_t, 3>, 3> windows{{{0, 99, 1}, {50, 150, 2}, {140, 140, 4}}};

    for (uint32_t i = 0; i < windows.size(); ++i)
    {
        const uint32_t window = at(kTimeWindowsAddress + 10 * i);

        put32(window, windows[i][0]);
        put32(window + 4, windows[i][1]);
        put16(window + 8, windows[i][2]);
    }

    for (uint32_t i = 0; i < 4; ++i)
    {
        put32(at(kCockpitLightTimesAddress + 4 * i), 17100 + 1000 * i);
    }
}

std::span<const uint8_t> file()
{
    return std::span<const uint8_t>(gFile.data(), gFile.size());
}
} // namespace

TEST_CASE("picture tables: read from a PE file at their places")
{
    makeFile();

    const std::optional<PictureTables> tables = readPictureTables(file());

    REQUIRE(tables.has_value());
    CHECK(tables->skyBandsHead.groundFirst == 2);
    CHECK(tables->skyBandsHead.groundCount == 3);
    REQUIRE(tables->skyBandCount() == 5);
    CHECK(tables->skyBands[4].level == 0);
    CHECK(tables->skyBands[1].level == 0x3000);
    CHECK(tables->skyBands[3].colour == 0xA3);
    CHECK(tables->skyBands[3].colour2 == 3);
    CHECK(tables->skyBands[3].pattern == 0x10);
    CHECK(tables->groundStyles[0].outlineColour == 0xFF);
    CHECK(tables->groundStyles[9].fillMode == 0);
    CHECK(tables->groundStyles[9].colour == 0xC3);
    CHECK(tables->groundStyles[9].depth == 0x7FF9);
    CHECK(tables->meshStyles[16].colour == 0xD4);
    CHECK(tables->meshStyles[16].pattern == 0x10);
    CHECK(tables->colourRamps[17] == 1);
    CHECK(tables->defaultBrightness[8] == 0xFF);
    CHECK(tables->defaultRamps[7] == 0xF);

    for (size_t i = 0; i < kDotSymbols; ++i)
    {
        const Symbol symbol = tables->dotSymbols[i].symbol();
        const int32_t size = 1 + static_cast<int32_t>(i % 3);

        CHECK(symbol.head().width == size);
        CHECK(symbol.rows() == size);
        CHECK(symbol.pixel(size - 1, size - 1));

        // Only the symbol's own bytes are copied.
        CHECK(tables->dotSymbols[i].bytes[10 + static_cast<size_t>(size)] == 0);
    }

    CHECK(tables->fillPatterns[16][7] == 16);
    CHECK(size_t{tables->fillPatterns[kShadowPattern][0]} == kShadowPattern);
    CHECK(kShadowPattern == 8);
    CHECK(tables->defaultModelColours[63] == 0x13F);
    CHECK(tables->groundDotPoints[0][0] == -100);
    CHECK(tables->groundDotPoints[23][1] == -4800);
    CHECK(tables->tileRadii[0] == 6000);
    CHECK(tables->tileRadii[6] == 93);
    CHECK(tables->sceneSlots[0] == -0x8000);
    CHECK(tables->sceneSlots[61] == -0x8000 + 61);
    CHECK(tables->sceneSlots[62] == 0x5678); // the last two slots are the drawing's seed
    CHECK(tables->sceneSlots[63] == 0x1234);
    CHECK(tables->modelLodShift == 2);
    CHECK(tables->drawSeed == 0x12345678);
    CHECK(tables->objectDetail == 2); // 6 & 3
}

TEST_CASE("picture tables: damaged places refused")
{
    makeFile();
    put16(at(kBands + 2), 70); // more bands than the room
    CHECK_FALSE(readPictureTables(file()).has_value());
    makeFile();
    put16(at(kBands), 0xFFFF); // below 0
    CHECK_FALSE(readPictureTables(file()).has_value());
    makeFile();
    put32(at(kColourTablesAddress + kGroundStylesSlot), 0x500000); // outside the image
    CHECK_FALSE(readPictureTables(file()).has_value());
    makeFile();
    put32(at(kColourTablesAddress + kMeshStylesSlot), 0x465FF0); // its 17 styles run past the section
    CHECK_FALSE(readPictureTables(file()).has_value());
    makeFile();
    put32(at(kColourRampsAddress), 0x10);
    CHECK_FALSE(readPictureTables(file()).has_value());
    makeFile();
    put16(at(kSymbols + 2), 7); // 7 rows: more than its room
    CHECK_FALSE(readPictureTables(file()).has_value());
    makeFile();
    put16(at(kSymbols), 9); // 9 pixels in a byte's row
    CHECK_FALSE(readPictureTables(file()).has_value());
    makeFile();
    put32(at(kDotSymbolsAddress + 4), 0x465FFC); // its head past the section
    CHECK_FALSE(readPictureTables(file()).has_value());

    // Not a PE file.
    makeFile();
    put16(0, 0);
    CHECK_FALSE(readPictureTables(file()).has_value());
}

TEST_CASE("time of day: its tables, the keys around a time, the flags, a key's file")
{
    makeFile();

    const std::optional<TimeOfDayTables> tables = readTimeOfDayTables(file());

    REQUIRE(tables.has_value());
    CHECK(timeKeyName(tables->keys[0]) == "k00.bin");
    CHECK(timeKeyName(tables->keys[18]) == "k18.bin");
    CHECK(tables->keys[18].time == 1800);
    REQUIRE(tables->windowCount == 3);
    CHECK(tables->windows[1].from == 50);
    CHECK(tables->windows[2].flags == 4);
    CHECK(tables->cockpitLightTimes[3] == 20100);

    // The key after is the first from the second on whose time is not below the time.
    auto pair = [&](int32_t time)
    {
        const TimeKeyPair keys = timeKeysAround(*tables, time);

        return std::array<size_t, 2>{keys.before, keys.after};
    };

    CHECK(pair(-5) == std::array<size_t, 2>{0, 1});
    CHECK(pair(0) == std::array<size_t, 2>{0, 1});
    CHECK(pair(100) == std::array<size_t, 2>{0, 1});
    CHECK(pair(101) == std::array<size_t, 2>{1, 2});
    CHECK(pair(200) == std::array<size_t, 2>{1, 2});
    CHECK(pair(1750) == std::array<size_t, 2>{17, 18});
    CHECK(pair(5000) == std::array<size_t, 2>{17, 18}); // the search stops at the last entry

    CHECK(timeFlags(*tables, -1) == 0);
    CHECK(timeFlags(*tables, 0) == 1);
    CHECK(timeFlags(*tables, 50) == 3);
    CHECK(timeFlags(*tables, 99) == 3);
    CHECK(timeFlags(*tables, 100) == 2);
    CHECK(timeFlags(*tables, 140) == 6);
    CHECK(timeFlags(*tables, 151) == 0);

    // A key's file.
    std::array<uint8_t, kTimeKeyFileSize + 1> key{};

    key[0] = 5;
    key[2] = 0x2B;
    key[3] = 0x31;
    key[6] = 0x88;
    key[7] = 0x18;
    key[8] = 0xFF;
    key[9] = 0xFF;
    key[0xA] = 0x11;
    key[kTimeKeyFileSize - 1] = 0x22;

    const std::optional<TimeKeyRecord> record = readTimeKey(std::span<const uint8_t>(key.data(), kTimeKeyFileSize));

    REQUIRE(record.has_value());
    CHECK(record->head == 5);
    CHECK(record->sunLight == 12587);
    CHECK(record->sunAzimuth == 6280);
    CHECK(record->sunElevation == -1);
    CHECK(record->colours[0] == 0x11);
    CHECK(record->colours[3 * kDayColours - 1] == 0x22);
    CHECK_FALSE(readTimeKey(std::span<const uint8_t>(key.data(), kTimeKeyFileSize - 1)).has_value());
    CHECK_FALSE(readTimeKey(key).has_value());
    CHECK(kDayColoursFirst + kDayColours == 236);
}

TEST_CASE("time of day: damaged tables refused")
{
    makeFile();

    for (uint32_t i = 0; i < kTimeWindowsMax; ++i)
    {
        put16(at(kTimeWindowsAddress + 10 * i + 8), 1); // no window of flags 0
    }

    CHECK_FALSE(readTimeOfDayTables(file()).has_value());
    makeFile();

    for (uint32_t k = 4; k < 16; ++k)
    {
        put8(at(kTimeKeysAddress + 16 * 3 + k), 'x'); // a name without its end
    }

    CHECK_FALSE(readTimeOfDayTables(file()).has_value());
    makeFile();
    put16(0, 0);
    CHECK_FALSE(readTimeOfDayTables(file()).has_value());
}

namespace
{
// A HUD layout: the head, the aircraft symbol (2 points), glyphs A (3 x 2) and B (9 x 1).
std::array<uint8_t, 0x100> g_hud{};
size_t g_hudSize = 0;
constexpr size_t kShapeAt = 0x9E;
constexpr size_t kGlyphA = kShapeAt + 4 + 2 * 4;
constexpr size_t kGlyphB = kGlyphA + 10 + 2;

void hud16(size_t at, uint32_t value)
{
    g_hud[at] = static_cast<uint8_t>(value);
    g_hud[at + 1] = static_cast<uint8_t>(value >> 8);
}

void makeHud()
{
    g_hud.fill(0);
    hud16(2 * kHudGlyphBoresight, kGlyphA + kHudOffsetBase);
    hud16(2 * kHudGlyphCircle, kGlyphB + kHudOffsetBase);
    hud16(2 * 0x10, kShapeAt + kHudOffsetBase);
    hud16(2 * 0x11, static_cast<uint16_t>(-106));
    hud16(2 * 0x12, static_cast<uint16_t>(-100));
    hud16(2 * 0x23, static_cast<uint16_t>(-60));
    hud16(2 * 0x27, static_cast<uint16_t>(-3600));
    hud16(2 * 0x2C, kGlyphA + kHudOffsetBase); // the tape's frame
    hud16(2 * 0x2D, kGlyphB + kHudOffsetBase); // its ticks
    hud16(2 * 0x35, static_cast<uint16_t>(-60));
    hud16(2 * 0x41, kGlyphB + kHudOffsetBase); // the range scale's
    hud16(2 * 0x42, kGlyphA + kHudOffsetBase);
    hud16(2 * 0x4C, 30);

    // The aircraft symbol: 2 points, width 1.
    hud16(kShapeAt, 2);
    hud16(kShapeAt + 2, 1);
    hud16(kShapeAt + 4, static_cast<uint16_t>(-13));
    hud16(kShapeAt + 10, 42);

    // Glyph A: 3 x 2, its hot spot (1, 1); glyph B: 9 x 1, 2 bytes a row.
    hud16(kGlyphA, 3);
    hud16(kGlyphA + 2, 2);
    hud16(kGlyphA + 4, 1);
    hud16(kGlyphA + 6, 1);
    hud16(kGlyphA + 8, 1);
    g_hud[kGlyphA + 10] = 0xA0;
    g_hud[kGlyphA + 11] = 0x40;
    hud16(kGlyphB, 9);
    hud16(kGlyphB + 2, 1);
    hud16(kGlyphB + 8, 2);
    g_hud[kGlyphB + 10] = 0x00;
    g_hud[kGlyphB + 11] = 0x80;
    g_hudSize = kGlyphB + 12;
}

std::span<const uint8_t> hud()
{
    return std::span<const uint8_t>(g_hud.data(), g_hudSize);
}
} // namespace

TEST_CASE("HUD layout: its places, tapes, symbol and glyphs read whole")
{
    makeHud();

    HudLayout layout;

    REQUIRE(layout.open(hud()) == HudLayoutError::None);

    const HudLayoutRecord& head = layout.head();

    CHECK(head.speed.x == -106);
    CHECK(head.speed.y == -100);
    CHECK(head.headingTapeLayout.clipLeft == -60);
    CHECK(head.headingTapeLayout.scale == -3600);
    CHECK(head.pitchLine.left == -60);
    CHECK(head.aspectArrowLength == 30);
    CHECK(head.glyphs[kHudGlyphFixedLines] == 0);
    REQUIRE(layout.aircraftSymbolHead().count == 2);
    CHECK(layout.aircraftSymbolHead().width == 1);
    CHECK(layout.aircraftSymbolPoint(0).x == -13);
    CHECK(layout.aircraftSymbolPoint(1).y == 42);

    const Symbol a = layout.glyph(head.glyphs[kHudGlyphBoresight]);

    CHECK(a.head().width == 3);
    CHECK(a.head().hotX == 1);
    CHECK(a.pixel(0, 0));
    CHECK_FALSE(a.pixel(1, 0));
    CHECK(a.pixel(2, 0));
    CHECK(a.pixel(1, 1));

    const Symbol b = layout.glyph(head.headingTapeLayout.ticksGlyph);

    CHECK(b.head().width == 9);
    CHECK(b.pixel(8, 0));
    CHECK_FALSE(b.pixel(7, 0));
}

TEST_CASE("HUD layout: a damaged layout is refused with its reason and place")
{
    HudLayout layout;

    makeHud();
    CHECK(layout.open(hud().first(0x9D)) == HudLayoutError::CutShort);

    // A glyph's offset before the file, past it, its rows cut short; the word naming it is the place.
    auto glyphError = [&](size_t word, uint32_t value)
    {
        makeHud();
        hud16(word, value);

        return layout.open(hud());
    };

    CHECK(glyphError(2 * kHudGlyphBoresight, 3) == HudLayoutError::Glyph);
    CHECK(layout.badOffset() == 0);
    CHECK(glyphError(2 * kHudGlyphBoresight, static_cast<uint32_t>(g_hudSize + kHudOffsetBase + 1)) ==
          HudLayoutError::Glyph);
    CHECK(glyphError(2 * kHudGlyphStations, static_cast<uint32_t>(g_hudSize + kHudOffsetBase - 11)) ==
          HudLayoutError::Glyph);
    CHECK(layout.badOffset() == 2 * kHudGlyphStations);
    CHECK(glyphError(2 * 0x2C, 1) == HudLayoutError::Glyph);
    CHECK(layout.badOffset() == 2 * 0x2C);
    CHECK(glyphError(2 * 0x2D, 1) == HudLayoutError::Glyph);
    CHECK(glyphError(2 * 0x41, 1) == HudLayoutError::Glyph);
    CHECK(glyphError(2 * 0x42, 1) == HudLayoutError::Glyph);
    CHECK(glyphError(2 * 0x48, 1) == HudLayoutError::Glyph);
    CHECK(layout.badOffset() == 2 * 0x48);
    CHECK(glyphError(2 * 0x49, 1) == HudLayoutError::Glyph);
    CHECK(glyphError(kGlyphB + 2, 2) == HudLayoutError::Glyph); // glyph B's second row past the file
    CHECK(layout.badOffset() == 2 * kHudGlyphCircle);

    // The aircraft symbol: before the file, past it, a count below 0 or past the file.
    CHECK(glyphError(2 * 0x10, 3) == HudLayoutError::Shape);
    CHECK(layout.badOffset() == 2 * 0x10);
    CHECK(glyphError(2 * 0x10, static_cast<uint32_t>(g_hudSize + kHudOffsetBase - 3)) == HudLayoutError::Shape);
    CHECK(glyphError(kShapeAt, 0xFFFF) == HudLayoutError::Shape);
    CHECK(layout.badOffset() == kShapeAt);
    CHECK(glyphError(kShapeAt, 20) == HudLayoutError::Shape);
    CHECK(glyphError(2 * 0x10, 0) == HudLayoutError::None); // no symbol
    CHECK(layout.aircraftSymbolHead().count == 0);

    for (uint8_t e = 0; e <= static_cast<uint8_t>(HudLayoutError::Shape); ++e)
    {
        CHECK(hudLayoutErrorText(static_cast<HudLayoutError>(e)) != "an unknown error");
    }
}

TEST_CASE("settings: su27.ini's object detail, only with its head, version and network settings whole")
{
    std::array<uint8_t, 8 + kSettingsBlock + kSettingsNetwork + 5> file{};

    const auto put32 = [&file](size_t at, uint32_t v)
    {
        for (size_t i = 0; i < 4; ++i)
        {
            file[at + i] = static_cast<uint8_t>(v >> (8 * i));
        }
    };

    put32(0, kSettingsMagic);
    put32(4, kSettingsVersion);
    file[8 + kSettingsObjectDetail] = 0x06;

    Settings s = readSettings(file);

    CHECK(s.read);
    CHECK(s.objectDetail == 2);
    CHECK_FALSE(s.mirrors);
    file[8 + kSettingsMirrors] = 1;
    CHECK(readSettings(file).mirrors);
    file[8 + kSettingsMirrors] = 0;

    // The sides' colours are not needed; the network settings are.
    CHECK(readSettings(std::span<const uint8_t>(file.data(), 8 + kSettingsBlock + kSettingsNetwork)).read);
    CHECK_FALSE(readSettings(std::span<const uint8_t>(file.data(), 8 + kSettingsBlock + kSettingsNetwork - 1)).read);
    put32(4, kSettingsVersion + 1);
    CHECK_FALSE(readSettings(file).read);
    put32(4, kSettingsVersion);
    file[0] = 's';
    CHECK_FALSE(readSettings(file).read);
    CHECK_FALSE(readSettings({}).read);
}

TEST_CASE("settings: the player's callsign, the file's as far as it goes, else the original's Remote")
{
    std::array<uint8_t, 8 + kSettingsBlock + kSettingsNetwork> file{};

    const auto put32 = [&file](size_t at, uint32_t v)
    {
        for (size_t i = 0; i < 4; ++i)
        {
            file[at + i] = static_cast<uint8_t>(v >> (8 * i));
        }
    };

    const std::array<uint8_t, kCallsignSize> remote{'R', 'e', 'm', 'o', 't', 'e'};

    CHECK(readSettings({}).callsign == remote);
    put32(0, kSettingsMagic);
    put32(4, kSettingsVersion);

    constexpr size_t at = 8 + kSettingsBlock + kSettingsCallsign;

    for (size_t i = 0; i < kCallsignSize; ++i)
    {
        file[at + i] = static_cast<uint8_t>('A' + i);
    }

    Settings s = readSettings(file);

    CHECK(s.read);

    for (size_t i = 0; i < kCallsignSize; ++i)
    {
        CHECK(s.callsign[i] == 'A' + i);
    }

    // Cut inside it: its first bytes the file's, the rest Remote's; not read for the rest of the settings.
    s = readSettings(std::span<const uint8_t>(file.data(), at + 3));
    CHECK_FALSE(s.read);
    CHECK(s.callsign[0] == 'A');
    CHECK(s.callsign[2] == 'C');
    CHECK(s.callsign[3] == 'o');
    CHECK(s.callsign[6] == 0);

    // A wrong version: the original's own.
    put32(4, kSettingsVersion + 1);
    CHECK(readSettings(file).callsign == remote);
}

TEST_CASE("mirror file: the head and the spans, refused when short or empty")
{
    // A mirror of 10 x 3 pixels at (5, -7) with two spans, its eye at (100, -20, 3) turned by 0x40 and -0x80.
    const std::array<int16_t, 13 + 6> words{5, -7, 10, 3, 2, 100, -20, 3, 0x40, -0x80, 77, 5000, 1, 0, 2, 7, 1, 0, 9};
    std::array<uint8_t, words.size() * 2> file{};

    for (size_t i = 0; i < words.size(); ++i)
    {
        file[2 * i] = static_cast<uint8_t>(words[i]);
        file[2 * i + 1] = static_cast<uint8_t>(static_cast<uint16_t>(words[i]) >> 8);
    }

    const std::optional<MirrorFile> mirror = readMirrorFile(file);

    REQUIRE(mirror.has_value());
    CHECK(mirror->head.x == 5);
    CHECK(mirror->head.y == -7);
    CHECK(mirror->head.width == 10);
    CHECK(mirror->head.height == 3);
    CHECK(mirror->head.eyeX == 100);
    CHECK(mirror->head.eyeY == -20);
    CHECK(mirror->head.eyeZ == 3);
    CHECK(mirror->head.pitch == 0x40);
    CHECK(mirror->head.heading == -0x80);
    CHECK(mirror->head.halfSize == 5000);
    CHECK(mirror->head.showsPlayer == 1);
    CHECK(mirror->spanCount == 2);
    CHECK(mirror->spans[0].y == 0);
    CHECK(mirror->spans[0].x1 == 2);
    CHECK(mirror->spans[0].x2 == 7);
    CHECK(mirror->spans[1].y == 1);
    CHECK(mirror->spans[1].x2 == 9);
    CHECK(mirror->stride() == 12);

    // One byte short of its spans, of its head, a width of 0, or more spans than kept.
    CHECK_FALSE(readMirrorFile(std::span<const uint8_t>(file.data(), file.size() - 1)).has_value());
    CHECK_FALSE(readMirrorFile(std::span<const uint8_t>(file.data(), kMirrorSpansAt - 1)).has_value());

    std::array<uint8_t, file.size()> wrong = file;

    wrong[4] = 0;
    CHECK_FALSE(readMirrorFile(wrong).has_value());
    wrong = file;
    wrong[8] = 0x01;
    wrong[9] = 0x02; // 513 spans
    CHECK_FALSE(readMirrorFile(wrong).has_value());
}
