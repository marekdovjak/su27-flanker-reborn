// The HUD's parts of the master modes with the fire control (scene's HudModes.cpp, .claude/docs/scene.md "The HUD") on
// a HUD layout the test writes, against values worked by hand: a pixel for each unit of the HUD's angle scale. Every
// platform.
#include "core/FixedMath.h"
#include "data/HudLayout.h"
#include "scene/Hud.h"
#include "scene/Overlay.h"
#include "scene/OverlayData.h"

#include "unit/Test.h"

#include <array>
#include <cstdint>
#include <string_view>

using namespace reborn;
using namespace reborn::scene;

namespace
{
constexpr std::array<uint16_t, core::fixed::TrigTables::kSineEntries> sineTable()
{
    std::array<uint16_t, core::fixed::TrigTables::kSineEntries> table{};
    for (size_t i = 0; i < table.size(); ++i)
    {
        table[i] = static_cast<uint16_t>(i < 256 ? i * 64 : 0x4000);
    }
    return table;
}
constexpr std::array<uint16_t, core::fixed::TrigTables::kSineEntries> kSine = sineTable();
constexpr std::array<uint16_t, core::fixed::TrigTables::kArctangentEntries> kArctangent{};
constexpr core::fixed::TrigTables kTrig{kSine, kArctangent};

constexpr int16_t kPixel = 0x472; // the angle of 1 pixel across, 2 up here

void setText(data::OverlayText& text, std::string_view value)
{
    for (size_t i = 0; i < value.size(); ++i)
    {
        text.bytes[i] = value[i];
    }
    text.length = static_cast<uint8_t>(value.size());
}

// A layout whose glyph n is a symbol of n + 1 pixels across, one row: an item says which glyph it is by its width.
// The helmet's glyph and the range rings are made the same way.
struct Layout
{
    static constexpr size_t kHead = sizeof(data::HudLayoutRecord);
    static constexpr size_t kGlyph = 10 + 8; // up to 64 pixels in a row
    static constexpr size_t kGlyphs = 24;
    static constexpr uint16_t kRangeBar = 20; // the layout's glyphs outside the list of 16
    static constexpr uint16_t kRangeMark = 21;

    std::array<uint8_t, kHead + kGlyphs * kGlyph + 4> bytes{};
    OverlayData* data = new OverlayData();

    Layout(const Layout&) = delete;
    Layout& operator=(const Layout&) = delete;
    Layout()
    {
        const auto offset = [](size_t n) { return static_cast<uint16_t>(kHead + n * kGlyph + data::kHudOffsetBase); };
        data::HudLayoutRecord head{};
        for (size_t n = 0; n < head.glyphs.size(); ++n)
        {
            head.glyphs[n] = offset(n);
        }
        head.glyphs[data::kHudGlyphPitchNumber] = 0;
        head.glyphs[data::kHudGlyphStations] = 0;
        head.aircraftSymbol = offset(kGlyphs); // no points
        head.targetSpeed = {-70, 50};
        head.targetAltitude = {60, 50};
        head.weapon = {40, 90};
        head.range = {-60, 90};
        head.rangeScale = {-100, 40};
        head.rangeLabel = {-110, -50};
        head.rangeScaleLayout = {0, 0x4000, -80, offset(kRangeBar)};
        head.rangeMarkGlyph = offset(kRangeMark);
        head.aspectArrow = {80, 70};
        head.aspectArrowLength = 16;
        head.pitchLine = data::HudPitchLineRecord{-40, 40, 70, 44, -4};
        const uint8_t* headBytes = reinterpret_cast<const uint8_t*>(&head);
        for (size_t i = 0; i < kHead; ++i)
        {
            bytes[i] = headBytes[i];
        }
        for (size_t n = 0; n < kGlyphs; ++n)
        {
            bytes[kHead + n * kGlyph] = static_cast<uint8_t>(n + 1);
            bytes[kHead + n * kGlyph + 2] = 1;
            bytes[kHead + n * kGlyph + 8] = 8;
        }
        data->hudBytes = bytes;
        data->loaded = data->hud.open(bytes) == data::HudLayoutError::None;
        data->tables.hudAngleScaleX = 1;
        data->tables.hudAngleScaleY = 2;
        data->tables.hudColour = 3;
        for (data::OverlayText& format : data->tables.hudFormats)
        {
            setText(format, "%d");
        }
        setText(data->tables.hudFormats[data::kHudLetterSensor], "A");
        setText(data->tables.hudFormats[data::kHudFormatFlightTime], "%2d.%d");
        setText(data->tables.hudFormats[data::kHudFormatStationRounds], "%2d %s");
    }
    ~Layout()
    {
        delete data;
    }
};

// The HUD drawn into a list of its own.
struct Drawn
{
    OverlayList* list = new OverlayList();

    Drawn(const Drawn&) = delete;
    Drawn& operator=(const Drawn&) = delete;
    Drawn(const Layout& layout, const HudInputs& in)
    {
        list->begin(OverlayState{});
        drawHud(*list, *layout.data, in, kTrig);
    }
    ~Drawn()
    {
        delete list;
    }
    // The nth symbol that is the glyph; null without one.
    const OverlayItem* glyph(size_t which, size_t nth = 0) const
    {
        for (size_t i = 0; i < list->count(); ++i)
        {
            const OverlayItem& item = list->item(i);
            if (item.kind == OverlayKind::Symbol && item.symbol[0] == which + 1 && nth-- == 0)
            {
                return &item;
            }
        }
        return nullptr;
    }
    bool glyphAt(size_t which, int32_t x, int32_t y, size_t nth = 0) const
    {
        const OverlayItem* item = glyph(which, nth);
        return item != nullptr && item->x1 == x && item->y1 == y;
    }
    bool textAt(int32_t x, int32_t y, std::string_view text) const
    {
        for (size_t i = 0; i < list->count(); ++i)
        {
            const OverlayItem& item = list->item(i);
            if (item.kind == OverlayKind::Text && item.x1 == x && item.y1 == y &&
                std::string_view(item.text.data(), static_cast<size_t>(item.count)) == text)
            {
                return true;
            }
        }
        return false;
    }
    bool anyTextAt(int32_t x, int32_t y) const
    {
        for (size_t i = 0; i < list->count(); ++i)
        {
            const OverlayItem& item = list->item(i);
            if (item.kind == OverlayKind::Text && item.x1 == x && item.y1 == y)
            {
                return true;
            }
        }
        return false;
    }
    bool line(int32_t x1, int32_t y1, int32_t x2, int32_t y2) const
    {
        for (size_t i = 0; i < list->count(); ++i)
        {
            const OverlayItem& item = list->item(i);
            if (item.kind == OverlayKind::Line && item.x1 == x1 && item.y1 == y1 && item.x2 == x2 && item.y2 == y2)
            {
                return true;
            }
        }
        return false;
    }
    size_t lines() const
    {
        size_t n = 0;
        for (size_t i = 0; i < list->count(); ++i)
        {
            n += list->item(i).kind == OverlayKind::Line ? 1u : 0u;
        }
        return n;
    }
};

HudInputs groundMode()
{
    HudInputs in;
    in.masterMode = kHudModeGround;
    in.fire.distance = 0x27100; // the scale's 5 km at its end
    return in;
}
} // namespace

TEST_CASE("HUD modes: the ground mode's aim mark and the ground radar's point")
{
    const Layout layout;
    REQUIRE(layout.data->loaded);
    HudInputs in = groundMode();
    in.fire.mark = {static_cast<int16_t>(-3 * kPixel), 4 * kPixel};
    {
        const Drawn drawn(layout, in);
        CHECK(drawn.glyphAt(data::kHudGlyphGroundAim, -3, -8));
        CHECK(drawn.glyph(data::kHudGlyphGroundPoint) == nullptr);
        CHECK(drawn.glyphAt(data::kHudGlyphBoresight, 0, 0));
        CHECK(drawn.glyphAt(data::kHudGlyphFixedLines, 0, 0));
    }
    // The radar searching: its point's elevation is turned over once, within 500 either way.
    in.fire.radarSearching = true;
    in.fire.point = {500, -500};
    layout.data->tables.hudAngleScaleX = kPixel;
    layout.data->tables.hudAngleScaleY = kPixel;
    {
        const Drawn drawn(layout, in);
        CHECK(drawn.glyphAt(data::kHudGlyphGroundPoint, 500, 500));
        CHECK(drawn.glyph(data::kHudGlyphGroundPointOff) == nullptr);
    }
    in.fire.point = {-501, 20};
    {
        const Drawn drawn(layout, in);
        CHECK(drawn.glyph(data::kHudGlyphGroundPoint) == nullptr);
        CHECK(drawn.glyphAt(data::kHudGlyphGroundPointOff, -500, -20));
    }
    in.fire.point = {7, 3000};
    {
        const Drawn drawn(layout, in);
        CHECK(drawn.glyphAt(data::kHudGlyphGroundPointOff, 7, -500));
    }
}

TEST_CASE("HUD modes: the range scale's length by the distance, the target's and the launch's marks")
{
    const Layout layout;
    struct Case
    {
        int32_t distance;
        std::string_view km;
        int32_t y; // the target's mark: 40 - 80 x its part of the scale
    };
    const Case cases[] = {
        {0x27100, "5", -40},   {0x27200, "10", 0},     {0x4E2FF, "10", -40},   {0xC3500, "25", -40},
        {0x186AFF, "50", -40}, {0x30D400, "100", -40}, {0x30D500, "150", -13}, {0x7FFF00, "150", -40},
    };
    for (const Case& c : cases)
    {
        HudInputs in = groundMode();
        in.fire.distance = c.distance;
        const Drawn drawn(layout, in);
        CHECK(drawn.glyphAt(Layout::kRangeBar, -100, 40));
        CHECK(drawn.glyphAt(Layout::kRangeMark, -100, c.y));
        CHECK(drawn.textAt(-110, -50, c.km));
        CHECK(drawn.glyph(data::kHudGlyphLaunchMark) == nullptr);
    }
    // The zone's marks: half and the whole of the scale's 625.
    HudInputs in = groundMode();
    in.fire.minRange = 312;
    in.fire.maxRange = 625;
    {
        const Drawn drawn(layout, in);
        CHECK(drawn.glyphAt(data::kHudGlyphLaunchMark, -100, 1));
        CHECK(drawn.glyphAt(data::kHudGlyphLaunchMark, -100, -40, 1));
    }
    // Beyond the scale: the least at its end, the most not shown (the original's slip).
    in.fire.minRange = 700;
    in.fire.maxRange = 700;
    {
        const Drawn drawn(layout, in);
        CHECK(drawn.glyphAt(data::kHudGlyphLaunchMark, -100, -40));
        CHECK(drawn.glyph(data::kHudGlyphLaunchMark, 1) == nullptr);
    }
    // While ПР blinks: 50 km, no target's mark.
    in.hudSymbols = kHudLaunchBlink;
    {
        const Drawn drawn(layout, in);
        CHECK(drawn.textAt(-110, -50, "50"));
        CHECK(drawn.glyph(Layout::kRangeMark) == nullptr);
    }
}

TEST_CASE("HUD modes: the weapon chosen and the time of flight")
{
    const Layout layout;
    HudInputs in = groundMode();
    in.fire.rounds = 6;
    in.fire.station = 3;
    in.fire.label = {'B', '5'};
    in.fire.labelLength = 2;
    CHECK(!Drawn(layout, in).anyTextAt(28, 90)); // no station selected
    in.fire.selectedStations = 0x18;
    {
        const Drawn drawn(layout, in);
        CHECK(drawn.textAt(28, 90, " 6 B5"));
        CHECK(drawn.lines() == 1); // the pitch line
    }
    in.fire.ripple = true;
    {
        const Drawn drawn(layout, in); // the frame round 5 characters
        CHECK(drawn.lines() == 5);
        CHECK(drawn.line(26, 88, 70, 88));
        CHECK(drawn.line(26, 88, 26, 99));
        CHECK(drawn.line(70, 99, 26, 99));
        CHECK(drawn.line(70, 99, 70, 88));
    }
    in.fire.station = 0;
    CHECK(!Drawn(layout, in).anyTextAt(28, 90));
    in.fire.gun = true;
    CHECK(Drawn(layout, in).textAt(40, 90, "6"));

    in.fire.flightTime = 0x5C; // 5.75 s
    CHECK(!Drawn(layout, in).anyTextAt(-60, 90));
    in.hudSymbols = kHudRangeReadout;
    CHECK(Drawn(layout, in).textAt(-60, 90, " 5.7"));
    in.hudSymbols = kHudRangeReadout | kHudLaunchBlink;
    CHECK(!Drawn(layout, in).anyTextAt(-60, 90));
}
