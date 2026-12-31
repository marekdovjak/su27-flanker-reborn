// scene's 2D overlay on values worked out by hand; every platform: the texts as the original's C library makes them,
// the heading tape's label, the turn of the aircraft symbol, the overlay list and its drawing state, the HUD's box,
// render/classic's drawing of the list. Against the original's own routines: tests/unit/fsimcode/HudOriginalTests.cpp
// (Windows x86, with the game); against the reference frames: OverlayFramesGameTests.cpp (.claude/docs/scene.md
// "Tests").
#include "core/FixedMath.h"
#include "data/OverlayTables.h"
#include "render/classic/OverlayDraw.h"
#include "render/classic/Rasteriser.h"
#include "scene/Hud.h"
#include "scene/Overlay.h"
#include "scene/TextFormat.h"

#include "unit/Test.h"

#include <array>
#include <cstdint>
#include <string_view>

using namespace reborn;
using namespace reborn::scene;

namespace
{
// The text a format makes, as a view of the buffer.
struct Made
{
    std::array<char, 100> buffer{};
    size_t length = 0;

    std::string_view view() const
    {
        return {buffer.data(), length};
    }
};

Made made(std::string_view format, std::initializer_list<FormatArg> args)
{
    Made m;

    m.length = formatText(m.buffer, format, std::span<const FormatArg>(args.begin(), args.size()));

    return m;
}

// Straight lines in place of the original's sine and arctangent tables (as core's tests make them).
constexpr std::array<uint16_t, core::fixed::TrigTables::kSineEntries> linearSine()
{
    std::array<uint16_t, core::fixed::TrigTables::kSineEntries> table{};

    for (size_t i = 0; i < table.size(); ++i)
    {
        table[i] = static_cast<uint16_t>(i < 256 ? i * 64 : 0x4000);
    }

    return table;
}

constexpr std::array<uint16_t, core::fixed::TrigTables::kArctangentEntries> linearArctangent()
{
    std::array<uint16_t, core::fixed::TrigTables::kArctangentEntries> table{};

    for (size_t i = 0; i < table.size(); ++i)
    {
        table[i] = static_cast<uint16_t>(i * 8);
    }

    return table;
}

constexpr std::array<uint16_t, core::fixed::TrigTables::kSineEntries> kSine = linearSine();
constexpr std::array<uint16_t, core::fixed::TrigTables::kArctangentEntries> kArctangent = linearArctangent();
constexpr core::fixed::TrigTables kTrig{kSine, kArctangent};
} // namespace

TEST_CASE("overlay: the texts of the HUD's and the status line's formats")
{
    CHECK(made("%4d", {870}).view() == " 870");
    CHECK(made("%4d", {0}).view() == "   0");
    CHECK(made("%4d", {12345}).view() == "12345");
    CHECK(made("%3dp", {476}).view() == "476p");
    CHECK(made("%3dp", {0}).view() == "  0p");
    CHECK(made("%2.2d", {5}).view() == "05");
    CHECK(made("%2.2d", {36}).view() == "36");
    CHECK(made("%2d", {0}).view() == " 0");
    CHECK(made("%2d", {-7}).view() == "-7");
    CHECK(made("%3d.%1d", {12, 4}).view() == " 12.4");
    CHECK(made("%-5d|", {-12}).view() == "-12  |");
    CHECK(made("%-5ld|", {1990}).view() == "1990 |");
    CHECK(made("%-4d|", {107}).view() == "107 |");
    CHECK(made("%05d", {-42}).view() == "-0042");
    CHECK(made("%.0d|", {0}).view() == "|");
    CHECK(made("%d", {-2147483647 - 1}).view() == "-2147483648");
    CHECK(made("%-8.8s|", {std::string_view("Outside")}).view() == "Outside |");
    CHECK(made("%-8.8s|", {std::string_view("Winchester")}).view() == "Winchest|");
    CHECK(made("%-10.10s|", {std::string_view()}).view() == "          |");
    CHECK(made("%6s|", {std::string_view("Me")}).view() == "    Me|");
    CHECK(made("100%%", {}).view() == "100%");

    // An argument missing writes nothing for its conversion.
    CHECK(made("a%db", {}).view() == "ab");

    // The status line as the original's format makes it.
    const Made line = made(
        "%-8.8s %-10.10s %-6.6s  Spd: %-5d Hdg: %-4d Alt: %-5ld Clm: %-4d %2.2d:%2.2d:%2.2d",
        {std::string_view("Outside"), std::string_view(), std::string_view("Me    "), 1170, 107, 1990, 0, 12, 50, 50});

    CHECK(line.view() == "Outside             Me      Spd: 1170  Hdg: 107  Alt: 1990  Clm: 0    12:50:50");

    // Cut at the buffer's size.
    std::array<char, 3> small{};
    const FormatArg args[] = {123456};

    CHECK(formatText(small, "%d", args) == 3);
    CHECK(small[2] == '3');
}

TEST_CASE("overlay: the heading tape's labels")
{
    std::array<char, 8> out{};

    CHECK(headingLabel(out, "%2.2d", -2500) == 2);
    CHECK(std::string_view(out.data(), 2) == "11"); // -25 + 36
    headingLabel(out, "%2.2d", 0);
    CHECK(std::string_view(out.data(), 2) == "00");
    headingLabel(out, "%2.2d", -3600);
    CHECK(std::string_view(out.data(), 2) == "00");
    headingLabel(out, "%2.2d", 3600);
    CHECK(std::string_view(out.data(), 2) == "36"); // the original's slip: 36 kept
    headingLabel(out, "%2.2d", 3700);
    CHECK(std::string_view(out.data(), 2) == "01");
    headingLabel(out, "%2.2d", -50);
    CHECK(std::string_view(out.data(), 2) == "00"); // the tens truncated towards 0
}

TEST_CASE("overlay: the aircraft symbol's turn")
{
    const std::array<int16_t, 4> in = {100, 0, 0, -50};
    std::array<int16_t, 4> out{};

    // Below 0x2D either way: a copy (also of a count's low 30 bits).
    rotatePoints(out, in, 2, 0x2C, 100, 100, kTrig);
    CHECK(out == in);
    out = {};
    rotatePoints(out, in, 2, -0x2C, 100, 100, kTrig);
    CHECK(out == in);

    // A quarter turn: x' = -y, y' = x.
    rotatePoints(out, in, 2, 0x1000, 100, 100, kTrig);
    CHECK(out[0] == 0);
    CHECK(out[1] == 100);
    CHECK(out[2] == 50);
    CHECK(out[3] == 0);

    // The screen's aspect scales the sine: across by a / b, down by b / a.
    rotatePoints(out, in, 2, 0x1000, 200, 100, kTrig);
    CHECK(out[1] == 50);
    CHECK(out[2] == 100);

    // Nothing for a count of 0.
    out = {7, 7, 7, 7};
    rotatePoints(out, in, 0, 0x1000, 100, 100, kTrig);
    CHECK(out[0] == 7);
}

TEST_CASE("overlay: the list keeps each call's drawing state")
{
    // On the heap: the list is larger than a Symbian thread's stack allows beside the case (build.md "Traps").
    OverlayList* const owned = new OverlayList;
    OverlayList& list = *owned;
    OverlayState start;

    start.centreX = 99;
    start.colour2 = 5;
    start.fill = 3;
    start.pattern[0] = 0xAA;
    list.begin(start);
    CHECK(list.state().centreX == 0);
    CHECK(list.state().clip.x2 == 639);
    CHECK(list.state().clip.y2 == 479);
    CHECK(list.state().colour2 == 5);

    list.setColour(7);
    list.setFillMode(0);
    list.rectangle(0, 463, 639, 480);
    REQUIRE(list.count() == 1);

    const OverlayItem& bar = list.item(0);

    CHECK(bar.kind == OverlayKind::Polygon);
    CHECK(bar.state.colour == 17); // the engine's colour + the base
    CHECK(bar.state.colour2 == 5);
    CHECK(bar.state.fill == 0);
    CHECK(bar.state.pattern[0] == 0xAA);
    CHECK(bar.cornerCount == 4);
    CHECK(bar.corners[1].x == 639);
    CHECK(bar.corners[2].y == 480);
    CHECK(bar.corners[3].x == 0);

    // The clip narrowed around the centre, empty when nothing is left.
    list.setCentre(319, 88);
    CHECK(list.narrowClip(-60, -138, 60, 138));
    CHECK(list.state().clip.x1 == 259);
    CHECK(list.state().clip.y1 == 0);
    CHECK(list.state().clip.x2 == 379);
    CHECK(list.state().clip.y2 == 226);
    CHECK_FALSE(list.narrowClip(200, 0, 300, 10));

    // A thick line: beside it a pixel down when flat, right when steep; three wide on both sides.
    list.begin(start);
    list.thickLine(0, 0, 10, 2, 1);
    CHECK(list.count() == 1);
    list.thickLine(0, 0, 10, 2, 3);
    REQUIRE(list.count() == 4);
    CHECK(list.item(2).y1 == 1);
    CHECK(list.item(3).y2 == 1);
    list.thickLine(0, 0, 2, 10, 2);
    REQUIRE(list.count() == 6);
    CHECK(list.item(5).x1 == 1);
    CHECK(list.item(5).x2 == 3);

    // The first of its lines has the whole's width and its middle, the others none (a line alone 1).
    CHECK(list.item(0).thick == 1);
    CHECK(list.item(1).thick == 3);
    CHECK(list.item(1).fy1 == 0.0f);
    CHECK(list.item(2).thick == 0);
    CHECK(list.item(3).thick == 0);
    CHECK(list.item(4).thick == 2);
    CHECK(list.item(4).fx1 == 0.5f);
    CHECK(list.item(4).fx2 == 2.5f);
    CHECK(list.item(4).fy2 == 10.0f);
    CHECK(list.item(5).thick == 0);

    // A text keeps its count and its characters.
    const char mode[5] = {'\x8D', '\x80', '\x82', ' ', 0};

    list.text(-111, 100, mode, 5);
    REQUIRE(list.count() == 7);
    CHECK(list.item(6).count == 5);
    CHECK(list.item(6).text[0] == '\x8D');
    CHECK(list.item(6).text[4] == 0);

    // Items past the list's room are counted.
    list.begin(start);

    for (size_t i = 0; i < OverlayList::kMaxItems + 3; ++i)
    {
        list.line(0, 0, 1, 1);
    }

    CHECK(list.count() == OverlayList::kMaxItems);
    CHECK(list.dropped() == 3);
    delete owned;
}

TEST_CASE("overlay: the HUD's box against the clip")
{
    const OverlayClip frame{};

    CHECK(hudInView(0, 0, frame));

    // Looking down at the panel the HUD's box still reaches the frame's top rows.
    CHECK(hudInView(0, -240, frame));

    // Its box's bottom 0x74 below its centre 0xB0: gone once the centre is 0x124 above the frame.
    CHECK(hudInView(0, -0x124, frame));
    CHECK_FALSE(hudInView(0, -0x125, frame));

    // Across: the box 0x7F either side of 0x13F.
    CHECK(hudInView(-0x1BE, 0, frame));
    CHECK_FALSE(hudInView(-0x1BF, 0, frame));
    CHECK_FALSE(hudInView(0x202, 0, frame));
}

TEST_CASE("overlay: drawn by the rasteriser with each item's state")
{
    std::array<uint8_t, 64 * 48> pixels{};
    render::classic::Rasteriser raster;

    raster.setTarget({pixels.data(), static_cast<uint32_t>(pixels.size()), 64});
    raster.setClipRect({0, 0, 63, 47});

    // On the heap: the list is larger than a Symbian thread's stack allows beside the case (build.md "Traps").
    OverlayList* const owned = new OverlayList;
    OverlayList& list = *owned;

    list.begin(OverlayState{});
    list.setColour(0); // frame index 10
    list.line(0, 40, 63, 40);
    list.setColour(7); // 17
    list.setFillMode(0);
    list.rectangle(0, 41, 63, 47);

    // A line clipped to a narrowed clip around a moved centre.
    list.setCentre(10, 10);
    list.narrowClip(0, 0, 5, 5);
    list.setColour(1);
    list.line(-10, 0, 20, 0);
    render::classic::drawOverlay(raster, list);

    CHECK(pixels[40 * 64 + 0] == 10);
    CHECK(pixels[40 * 64 + 63] == 10);
    CHECK(pixels[41 * 64 + 5] == 17);
    CHECK(pixels[47 * 64 + 63] == 17);
    CHECK(pixels[10 * 64 + 9] == 0);
    CHECK(pixels[10 * 64 + 10] == 11);
    CHECK(pixels[10 * 64 + 15] == 11);
    CHECK(pixels[10 * 64 + 16] == 0);
    CHECK(pixels[39 * 64 + 5] == 0);
    delete owned;
}

TEST_CASE("overlay: the tables refused from a file that is no PE file")
{
    const std::array<uint8_t, 16> bytes{};

    CHECK_FALSE(data::readOverlayTables(bytes).has_value());
}
