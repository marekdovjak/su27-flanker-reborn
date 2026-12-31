// data's tables of the cockpit's instruments read from a PE file written here (one section where SCE 1.5's FSIM.LBB
// has them), whole and damaged, a needle's curve, the HSI's file written here, whole and damaged; every platform. The
// player's own files: PictureDataGameTests.cpp (the desktop, with the game).
#include "data/InstrumentTables.h"

#include "unit/Test.h"

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

using namespace reborn::data;

namespace
{
constexpr uint32_t kBase = 0x400000;
constexpr uint32_t kSection = 0x462000;
constexpr uint32_t kSectionSize = 0x4000;
constexpr uint32_t kSectionOffset = 0x400;
constexpr uint32_t kPe = 0x80;

// Static: too large for a phone's stack.
std::array<uint8_t, kSectionOffset + kSectionSize> gFile{};
std::array<uint8_t, 0x200> gHsi{};

void put16(std::span<uint8_t> bytes, uint32_t offset, uint32_t value)
{
    bytes[offset] = static_cast<uint8_t>(value & 0xFF);
    bytes[offset + 1] = static_cast<uint8_t>((value >> 8) & 0xFF);
}

void put32(uint32_t offset, uint32_t value)
{
    put16(gFile, offset, value & 0xFFFF);
    put16(gFile, offset + 2, value >> 16);
}

uint32_t at(uint32_t address)
{
    return address - kSection + kSectionOffset;
}

void putText(uint32_t address, std::string_view text)
{
    for (size_t i = 0; i < text.size(); ++i)
    {
        gFile[at(address) + i] = static_cast<uint8_t>(text[i]);
    }
}

void makeFile()
{
    gFile = {};
    put16(gFile, 0, 0x5A4D);
    put32(0x3C, kPe);
    put32(kPe, 0x4550);
    put16(gFile, kPe + 4, 0x14C);
    put16(gFile, kPe + 6, 1);
    put16(gFile, kPe + 20, 0xE0);
    put16(gFile, kPe + 24, 0x10B);
    put32(kPe + 24 + 28, kBase);

    const uint32_t header = kPe + 24 + 0xE0;

    put32(header + 8, kSectionSize);
    put32(header + 12, kSection - kBase);
    put32(header + 16, kSectionSize);
    put32(header + 20, kSectionOffset);

    put16(gFile, at(kInstrumentColoursAddress + 2 * 5), 0x0907);
    put16(gFile, at(kWarningLampsAddress + 10 * 14), 0x2B1A); // the last lamp
    put16(gFile, at(kWarningLampsAddress + 10 * 14 + 2), 0xFFFE);
    put16(gFile, at(kWarningLampsAddress + 10 * 14 + 8), 300);
    put16(gFile, at(kAirspeedCurveAddress + 4 * 13), 900);
    put16(gFile, at(kAirspeedCurveAddress + 4 * 13 + 2), 0xF000);
    put16(gFile, at(kAttitudeLinesAddress + 4 * 7), 9);
    put16(gFile, at(kReadoutsShapeAddress), 2);
    put16(gFile, at(kReadoutsShapeAddress + 2), 1);
    put16(gFile, at(kReadoutsShapeAddress + 4 + 4), 11);
    put16(gFile, at(kReadoutsShapeAddress + 4 + 6), 0xFFF4);
    putText(kHsiNameAddress, "hsi.dat");
    putText(kReadoutRightRpmFormatAddress, "R%d");
}

constexpr uint32_t kGlyphAt = 0x80;
constexpr uint32_t kShapeAt = 0xA0;
constexpr uint32_t kLengthsAt = 0xC0;

// The HSI's file: every glyph the same symbol, every shape the same line, both bars' lengths one table.
void makeHsi()
{
    gHsi = {};

    const auto offset = [](uint32_t place) { return place + kHsiOffsetBase; };

    put16(gHsi, 4, 20); // the card's radius
    put16(gHsi, 2 * 5, offset(kLengthsAt));
    put16(gHsi, 2 * 6, offset(kLengthsAt));

    for (uint32_t i = 7; i < 10; ++i)
    {
        put16(gHsi, 2 * i, offset(kShapeAt));
    }

    for (uint32_t i = 10; i < 64; ++i)
    {
        put16(gHsi, 2 * i, offset(kGlyphAt));
    }

    put16(gHsi, kGlyphAt, 3);
    put16(gHsi, kGlyphAt + 2, 2);
    put16(gHsi, kGlyphAt + 8, 8);
    put16(gHsi, kShapeAt, 2);
    put16(gHsi, kShapeAt + 2, 1);
    put16(gHsi, kShapeAt + 4 + 6, 25);
    gHsi[kLengthsAt + 3] = 17;
}
} // namespace

TEST_CASE("instrument tables: read from a PE file at their places")
{
    makeFile();

    const std::optional<InstrumentTables> t = readInstrumentTables(gFile);

    REQUIRE(t.has_value());
    CHECK(t->colours[5].colour == 7);
    CHECK(t->colours[5].background == 9);
    CHECK(t->warningLamps[14].unlit == 0x1A);
    CHECK(t->warningLamps[14].lit == 0x2B);
    CHECK(t->warningLamps[14].left == -2);
    CHECK(t->warningLamps[14].bottom == 300);
    CHECK(t->airspeed[13].value == 900);
    CHECK(t->airspeed[13].angle == -0x1000);
    CHECK(t->attitudeLines[7][0] == 9);
    CHECK(t->readoutsAircraft.count == 2);
    CHECK(t->readoutsAircraft.width == 1);
    CHECK(t->readoutsAircraft.points[1].x == 11);
    CHECK(t->readoutsAircraft.points[1].y == -12);
    CHECK(t->hsiName.view() == "hsi.dat");
    CHECK(t->readoutRpm[1].view() == "R%d");
    CHECK(t->decoysFormat.view().empty());
}

TEST_CASE("instrument tables: damaged places refused")
{
    // A line of the attitude ball from a point it has not.
    makeFile();
    put16(gFile, at(kAttitudeLinesAddress), 10);
    CHECK_FALSE(readInstrumentTables(gFile).has_value());
    makeFile();
    put16(gFile, at(kAttitudeLinesAddress + 2), 0xFFFF);
    CHECK_FALSE(readInstrumentTables(gFile).has_value());

    // More points than the room, fewer than none.
    makeFile();
    put16(gFile, at(kReadoutsShapeAddress), InstrumentShape::kMaxPoints + 1);
    CHECK_FALSE(readInstrumentTables(gFile).has_value());
    makeFile();
    put16(gFile, at(kReadoutsShapeAddress), 0xFFFF);
    CHECK_FALSE(readInstrumentTables(gFile).has_value());

    // A text without its end.
    makeFile();

    for (uint32_t i = 0; i < OverlayText::kMaxText; ++i)
    {
        gFile[at(kReadoutRightRpmFormatAddress) + i] = 'x';
    }

    CHECK_FALSE(readInstrumentTables(gFile).has_value());

    // The section shorter than the tables; no PE file.
    makeFile();
    put32(kPe + 24 + 0xE0 + 16, 0x3000);
    CHECK_FALSE(readInstrumentTables(gFile).has_value());
    CHECK_FALSE(readInstrumentTables({}).has_value());
}

TEST_CASE("instrument tables: a needle's angle along its curve")
{
    constexpr Curve<3> curve{{{0, -0x1000}, {100, 0}, {300, 0x1001}}};

    CHECK(curveAngle(curve, -5) == -0x1000);
    CHECK(curveAngle(curve, 0) == -0x1000);
    CHECK(curveAngle(curve, 25) == -0xC00);
    CHECK(curveAngle(curve, 100) == 0);
    CHECK(curveAngle(curve, 101) == 20); // 4097 / 200 cut
    CHECK(curveAngle(curve, 299) == 4076);
    CHECK(curveAngle(curve, 300) == 0x1001);
    CHECK(curveAngle(curve, 32767) == 0x1001);

    // Down: cut towards 0 from the point before.
    constexpr Curve<2> down{{{0, 10}, {3, 0}}};

    CHECK(curveAngle(down, 1) == 7);
    CHECK(curveAngle(down, 2) == 4);
    CHECK(curveAngle({}, 5) == 0);
}

TEST_CASE("instrument tables: the HSI's file, whole and damaged")
{
    makeHsi();

    HsiLayout hsi;

    REQUIRE(hsi.open(gHsi));
    CHECK(hsi.head().cardRadius == 20);
    CHECK(hsi.head().numberGlyphs[3][11] == kGlyphAt + kHsiOffsetBase);
    CHECK(hsi.legCourse().count == 2);
    CHECK(hsi.drift().points[1].y == 25);
    CHECK(hsi.length(hsi.head().glidePathLengths, 3) == 17);
    CHECK(hsi.length(hsi.head().glidePathLengths, 4) == 0);
    CHECK(hsi.length(hsi.head().glidePathLengths, -1) == 0);
    CHECK(hsi.length(hsi.head().glidePathLengths, 0x7FFF) == 0); // past the file

    CHECK_FALSE(hsi.open(std::span<const uint8_t>(gHsi).first(0x7F)));
    CHECK(hsi.head().cardRadius == 0);

    for (const uint32_t place : {5u, 7u, 9u, 10u, 63u}) // a table, shapes, glyphs: before the file and past its end
    {
        makeHsi();
        put16(gHsi, 2 * place, kHsiOffsetBase - 1);
        CHECK_FALSE(hsi.open(gHsi));
        put16(gHsi, 2 * place, 0x200 + kHsiOffsetBase);
        CHECK_FALSE(hsi.open(gHsi));
    }

    makeHsi();
    put16(gHsi, kShapeAt, 65);
    CHECK_FALSE(hsi.open(gHsi));
    makeHsi();
    put16(gHsi, 2 * 9, 0x1FC + kHsiOffsetBase); // its points past the end
    put16(gHsi, 0x1FC, 1);
    CHECK_FALSE(hsi.open(gHsi));
}
