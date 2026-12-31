// The HUD's world-bound parts drawn again at an attitude (scene's drawHudWorld, .claude/docs/scene.md "The HUD") on a
// HUD layout the test writes: the record the HUD leaves in its list, the parts at the step's attitude where the list
// put them (within the original's rounding), at sub-pixel places between, the tape's labels following the heading.
// Every platform.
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
constexpr std::array<uint16_t, core::fixed::TrigTables::kSineEntries> flatSine()
{
    std::array<uint16_t, core::fixed::TrigTables::kSineEntries> table{};

    for (size_t i = 0; i < table.size(); ++i)
    {
        table[i] = static_cast<uint16_t>(i < 256 ? i * 64 : 0x4000);
    }

    return table;
}

constexpr std::array<uint16_t, core::fixed::TrigTables::kArctangentEntries> flatArctangent()
{
    return {};
}

constexpr std::array<uint16_t, core::fixed::TrigTables::kSineEntries> kSine = flatSine();
constexpr std::array<uint16_t, core::fixed::TrigTables::kArctangentEntries> kArctangent = flatArctangent();
constexpr core::fixed::TrigTables kTrig{kSine, kArctangent};

void setText(data::OverlayText& text, std::string_view value)
{
    for (size_t i = 0; i < value.size(); ++i)
    {
        text.bytes[i] = value[i];
    }

    text.length = static_cast<uint8_t>(value.size());
}

float magnitude(float v)
{
    return v < 0.0f ? -v : v;
}

// A HUD layout: its head, a box glyph (the circle, the tape's frame and ticks) and a symbol of four points.
struct Layout
{
    static constexpr size_t kHead = sizeof(data::HudLayoutRecord);
    static constexpr size_t kGlyph = 10 + 8; // 8 x 8, a byte a row
    std::array<uint8_t, kHead + kGlyph + 4 + 4 * 4> bytes{};
    OverlayData* data = new OverlayData();

    Layout(const Layout&) = delete;
    Layout& operator=(const Layout&) = delete;

    Layout()
    {
        data::HudLayoutRecord head{};
        const uint16_t glyph = static_cast<uint16_t>(kHead + data::kHudOffsetBase);

        head.glyphs[data::kHudGlyphCircle] = glyph;
        head.aircraftSymbol = static_cast<uint16_t>(kHead + kGlyph + data::kHudOffsetBase);
        head.headingTape = data::HudPlace{0, -100};

        data::HudTapeRecord& tape = head.headingTapeLayout;

        tape.clipLeft = -60;
        tape.clipTop = -8;
        tape.clipRight = 60;
        tape.clipBottom = 8;
        tape.scale = -3600;
        tape.unit = 0x4000;
        tape.labelStep = 100;
        tape.minimum = -3600;
        tape.maximum = 3600;
        tape.frameGlyph = glyph;
        tape.ticksGlyph = glyph;
        tape.labelSpacing = 40;
        tape.labelsLeft = 2;
        tape.labelsRight = 2;
        tape.labelX = -8;
        tape.labelY = -12;
        head.pitchLine = data::HudPitchLineRecord{-40, 40, 70, 44, -4};

        const uint8_t* headBytes = reinterpret_cast<const uint8_t*>(&head);

        for (size_t i = 0; i < kHead; ++i)
        {
            bytes[i] = headBytes[i];
        }

        // The glyph: 8 x 8, its hot spot (4, 4), a frame.
        const std::array<uint8_t, 10> glyphHead = {8, 0, 8, 0, 4, 0, 4, 0, 1, 0};

        for (size_t i = 0; i < glyphHead.size(); ++i)
        {
            bytes[kHead + i] = glyphHead[i];
        }

        for (size_t row = 0; row < 8; ++row)
        {
            bytes[kHead + 10 + row] = row == 0 || row == 7 ? 0xFF : 0x81;
        }

        // The aircraft symbol: 4 points, a width of 2.
        const std::array<int16_t, 10> shape = {4, 2, -30, 0, -10, 0, 10, 0, 30, 0};

        for (size_t i = 0; i < shape.size(); ++i)
        {
            bytes[kHead + kGlyph + 2 * i] = static_cast<uint8_t>(shape[i] & 0xFF);
            bytes[kHead + kGlyph + 2 * i + 1] = static_cast<uint8_t>((shape[i] >> 8) & 0xFF);
        }

        data->hudBytes = bytes;
        data->loaded = data->hud.open(bytes) == data::HudLayoutError::None;
        data->tables.hudAngleScaleX = 16; // a pixel for 0x472 of angle
        data->tables.hudAngleScaleY = 16;
        data->tables.hudColour = 3;
        setText(data->tables.hudFormats[data::kHudFormatHeadingLabel], "%2.2d");
        setText(data->tables.hudFormats[data::kHudFormatPitch], "%2d");
    }

    ~Layout()
    {
        delete data;
    }
};

// The items of a part, in order.
struct Part
{
    std::array<const OverlayItem*, 32> items{};
    size_t count = 0;
};

Part itemsOf(const OverlayList& list, OverlayPart part)
{
    Part p;

    for (size_t i = 0; i < list.count() && p.count < p.items.size(); ++i)
    {
        if (list.item(i).state.part == part)
        {
            p.items[p.count++] = &list.item(i);
        }
    }

    return p;
}

std::string_view textOf(const OverlayItem& item)
{
    return std::string_view(item.text.data(), static_cast<size_t>(item.count));
}

HudInputs inputs()
{
    HudInputs in;

    in.heading = 0x1000;
    in.pitch = 0x200;
    in.bank = 0;
    in.hudSymbols = kHudWaypoint;
    in.directorBank = 0x472 * 3; // 3 pixels across, 2 up
    in.directorPitch = 0x472 * 2;

    return in;
}
} // namespace

TEST_CASE("HUD world: the HUD's list records its world-bound parts")
{
    Layout layout;

    REQUIRE(layout.data->loaded);

    OverlayList* list = new OverlayList();

    list->begin(OverlayState{});
    drawHud(*list, *layout.data, inputs(), kTrig);

    const HudRecord& hud = list->hud();

    CHECK(hud.drawn);
    CHECK(hud.inputs.pitch == 0x200);

    for (const OverlayPart part :
         {OverlayPart::HudWaypoint, OverlayPart::HudTape, OverlayPart::HudAircraft, OverlayPart::HudPitch})
    {
        const size_t index = static_cast<size_t>(part);

        CHECK(hud.parts[index]);

        const Part items = itemsOf(*list, part);

        REQUIRE(items.count > 0);

        // The part's first item where the record says it begins.
        CHECK(&list->item(hud.start[index]) == items.items[0]);
        CHECK(worldBound(part));
    }

    CHECK(!worldBound(OverlayPart::Hud));
    CHECK(itemsOf(*list, OverlayPart::Hud).count > 0);

    // The list's state after the HUD is the state before it.
    CHECK(list->state().part == OverlayPart::None);

    // A list begun again has no HUD.
    list->begin(OverlayState{});
    CHECK(!list->hud().drawn);
    delete list;
}

TEST_CASE("HUD world: at the step's attitude the parts lie where the list put them")
{
    Layout layout;
    OverlayList* list = new OverlayList();
    OverlayList* world = new OverlayList();

    list->begin(OverlayState{});
    drawHud(*list, *layout.data, inputs(), kTrig);
    world->begin(OverlayState{});
    drawHudWorld(*world, *layout.data, list->hud(), hudAttitude(list->hud().inputs));

    // The waypoint's circle: the same place.
    const Part circle = itemsOf(*list, OverlayPart::HudWaypoint);
    const Part circleAgain = itemsOf(*world, OverlayPart::HudWaypoint);

    REQUIRE(circleAgain.count == 1);
    CHECK(circleAgain.items[0]->fx1 == circle.items[0]->fx1);
    CHECK(circleAgain.items[0]->fy1 == circle.items[0]->fy1);
    CHECK(circleAgain.items[0]->fx1 == 3.0f);
    CHECK(circleAgain.items[0]->fy1 == -2.0f);

    // The tape: its frame, ticks and labels; the same texts, places within a pixel, the same clip.
    const Part tape = itemsOf(*list, OverlayPart::HudTape);
    const Part tapeAgain = itemsOf(*world, OverlayPart::HudTape);

    REQUIRE(tapeAgain.count == tape.count);

    for (size_t i = 0; i < tape.count; ++i)
    {
        CHECK(tapeAgain.items[i]->kind == tape.items[i]->kind);
        CHECK(magnitude(tapeAgain.items[i]->fx1 - tape.items[i]->fx1) < 1.0f);
        CHECK(tapeAgain.items[i]->fy1 == tape.items[i]->fy1);
        CHECK(tapeAgain.items[i]->count == tape.items[i]->count);
        CHECK(textOf(*tapeAgain.items[i]) == textOf(*tape.items[i]));
        CHECK(tapeAgain.items[i]->state.clip.x1 == tape.items[i]->state.clip.x1);
        CHECK(tapeAgain.items[i]->state.clip.x2 == tape.items[i]->state.clip.x2);
        CHECK(tapeAgain.items[i]->state.centreY == tape.items[i]->state.centreY);
    }

    // The aircraft symbol: two lines of width 2 (the list's four), half a pixel below the list's first.
    const Part aircraft = itemsOf(*list, OverlayPart::HudAircraft);
    const Part aircraftAgain = itemsOf(*world, OverlayPart::HudAircraft);

    REQUIRE(aircraft.count == 4);
    REQUIRE(aircraftAgain.count == 2);
    CHECK(aircraftAgain.items[0]->width == 2.0f);
    CHECK(aircraftAgain.items[0]->fx1 == -30.0f);
    CHECK(aircraftAgain.items[0]->fy1 == 0.5f);
    CHECK(aircraftAgain.items[1]->fx2 == 30.0f);

    // The pitch line: 0x200 of pitch is 16 of the line's units, 70 / 128 of a pixel each.
    const Part pitch = itemsOf(*list, OverlayPart::HudPitch);
    const Part pitchAgain = itemsOf(*world, OverlayPart::HudPitch);

    REQUIRE(pitchAgain.count == 2);
    CHECK(pitch.items[0]->y1 == 8);
    CHECK(pitchAgain.items[0]->fy1 == 8.75f);
    CHECK(pitchAgain.items[0]->fy2 == 8.75f);
    CHECK(pitchAgain.items[1]->kind == OverlayKind::Text);
    CHECK(textOf(*pitchAgain.items[1]) == textOf(*pitch.items[1]));
    CHECK(pitchAgain.items[1]->fy1 == -4.0f + 8.75f);
    delete list;
    delete world;
}

TEST_CASE("HUD world: between the steps the parts move by sub-pixels")
{
    Layout layout;
    OverlayList* list = new OverlayList();
    OverlayList* world = new OverlayList();

    list->begin(OverlayState{});
    drawHud(*list, *layout.data, inputs(), kTrig);

    HudAttitude a = hudAttitude(list->hud().inputs);

    // Half of a line's unit more pitch: the line 35 / 128 of a pixel lower; its number still the step's.
    a.pitch += 16.0f;
    world->begin(OverlayState{});
    drawHudWorld(*world, *layout.data, list->hud(), a);

    const Part pitch = itemsOf(*world, OverlayPart::HudPitch);

    REQUIRE(pitch.count == 2);
    CHECK(magnitude(pitch.items[0]->fy1 - (8.75f + 70.0f * 0.5f / 128.0f)) < 0.0001f);
    CHECK(textOf(*pitch.items[1]) == textOf(*itemsOf(*list, OverlayPart::HudPitch).items[1]));

    // The heading from 90 degrees (the tape's value -900) to 95.5 (-955): the ticks and the labels 22 pixels right,
    // the labels the same (the first 27 at -900).
    a = hudAttitude(list->hud().inputs);
    a.heading = 955.0f * 16384.0f / 3600.0f;
    world->begin(OverlayState{});
    drawHudWorld(*world, *layout.data, list->hud(), a);

    const Part tape = itemsOf(*world, OverlayPart::HudTape);

    REQUIRE(tape.count >= 3);
    CHECK(tape.items[0]->kind == OverlayKind::Symbol); // the frame
    CHECK(tape.items[1]->kind == OverlayKind::Symbol); // the ticks
    CHECK(magnitude(tape.items[1]->fx1 - 22.0f) < 0.01f);
    CHECK(tape.items[2]->kind == OverlayKind::Text);
    CHECK(std::string_view(tape.items[2]->text.data(), 2) == "27");
    CHECK(magnitude(tape.items[2]->fx1 - (22.0f - 8.0f)) < 0.01f);

    // The bank a quarter turn: the symbol upright.
    a = hudAttitude(list->hud().inputs);
    a.bank = 0x1000;
    world->begin(OverlayState{});
    drawHudWorld(*world, *layout.data, list->hud(), a);

    const Part aircraft = itemsOf(*world, OverlayPart::HudAircraft);

    REQUIRE(aircraft.count == 2);
    CHECK(magnitude(aircraft.items[0]->fy1 - -30.0f) < 0.001f);
    CHECK(magnitude(aircraft.items[0]->fx1 - 0.5f) < 0.001f); // steep: the width's half pixel to the right
    delete list;
    delete world;
}
