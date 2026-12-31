// The cockpit's instruments (scene's Instruments.cpp, .claude/docs/scene.md "The instruments") on tables and an HSI's
// file the test writes, against values worked by hand: which show by the pan and the padlock, the needles, the bars,
// the lamps, the counters, the slip balls, the attitude ball, the HSI, the compass, the readouts. Every platform.
#include "core/FixedMath.h"
#include "data/InstrumentTables.h"
#include "data/Palette.h"
#include "scene/Instruments.h"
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
// A sine straight up to its quarter: exact at the quarters.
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
constexpr int16_t kQuarter = core::fixed::kQuarterTurn;

void setText(data::OverlayText& text, std::string_view value)
{
    for (size_t i = 0; i < value.size(); ++i)
    {
        text.bytes[i] = value[i];
    }

    text.length = static_cast<uint8_t>(value.size());
}

// A glyph is a symbol of one row, n + 1 pixels across: an item says which it is by its width.
constexpr size_t kGlyph = 10 + 8;
constexpr size_t kNumber = 6; // the HSI's: 0..5 the card's ticks, then the numbers 0..11
constexpr size_t kCompassGlyph = 30;
constexpr size_t kReadoutsGlyph = 31;
constexpr size_t kSlipGlyph = 32;
constexpr size_t kAttitudeSlipGlyph = 33;
constexpr size_t kScaleGlyph = 34;

struct Panel
{
    static constexpr size_t kGlyphs = kNumber + 12;
    static constexpr size_t kShape = sizeof(data::HsiRecord) + kGlyphs * kGlyph;
    static constexpr size_t kLengths = kShape + 12;

    std::array<uint8_t, kLengths + 32> hsi{};
    std::array<std::array<uint8_t, kGlyph>, 5> glyphs{};
    std::array<uint8_t, 4> tape{};
    OverlayData* data = new OverlayData();
    OverlayList* list = new OverlayList();
    InstrumentState state;

    Panel(const Panel&) = delete;
    Panel& operator=(const Panel&) = delete;

    Panel()
    {
        const auto word = [this](size_t place, size_t value)
        {
            hsi[place] = static_cast<uint8_t>(value & 0xFF);
            hsi[place + 1] = static_cast<uint8_t>(value >> 8);
        };

        const auto offset = [](size_t place) { return place + data::kHsiOffsetBase; };
        const auto glyphOffset = [&](size_t n) { return offset(sizeof(data::HsiRecord) + n * kGlyph); };
        const size_t head[] = {
            10, 12, 20, 6, 8, offset(kLengths), offset(kLengths + 16), offset(kShape), offset(kShape), offset(kShape)};

        for (size_t i = 0; i < std::size(head); ++i)
        {
            word(2 * i, head[i]);
        }

        for (size_t i = 0; i < 6; ++i)
        {
            word(2 * (10 + i), glyphOffset(i));
        }

        for (size_t i = 0; i < 48; ++i)
        {
            word(2 * (16 + i), glyphOffset(kNumber + i % 12));
        }

        for (size_t n = 0; n < kGlyphs; ++n)
        {
            glyphInto(&hsi[sizeof(data::HsiRecord) + n * kGlyph], n);
        }

        // Every shape a line from the middle to 25 to the right.
        word(kShape, 2);
        word(kShape + 2, 1);
        word(kShape + 8, 25);

        for (size_t i = 0; i < 16; ++i)
        {
            hsi[kLengths + i] = static_cast<uint8_t>(20 + i);
            hsi[kLengths + 16 + i] = static_cast<uint8_t>(40 + i);
        }

        for (size_t i = 0; i < glyphs.size(); ++i)
        {
            glyphInto(glyphs[i].data(), kCompassGlyph + i);
        }

        data->hsiBytes = hsi;
        data->loaded = data->hsi.open(hsi);
        data->compassGlyph = glyphs[0];
        data->readoutsGlyph = glyphs[1];
        data->slipBall = glyphs[2];
        data->attitudeSlipBall = glyphs[3];
        data->attitudeScale = glyphs[4];
        data->tables.hudColour = 60;

        data::InstrumentTables& t = data->instruments;

        for (size_t i = 0; i < t.colours.size(); ++i)
        {
            t.colours[i] = {static_cast<uint8_t>(20 + i), static_cast<uint8_t>(20 + i)};
        }

        t.colours[2].background = 5; // the decoys' counter cleared before it is written
        t.airspeed.fill({1000, kQuarter});
        t.airspeed[0] = {0, 0};
        t.warningLamps[0] = {7, 12, 1, 2, 30, 40};
        t.warningLamps[2] = {8, 13, 5, 6, 7, 8};

        for (size_t i = 0; i < t.slipRows.size(); ++i)
        {
            t.slipRows[i] = static_cast<uint8_t>(100 + i);
        }

        for (size_t i = 0; i < t.attitudeSlipRows.size(); ++i)
        {
            t.attitudeSlipRows[i] = static_cast<uint8_t>(100 + i);
        }

        t.bankDirector = {0, -20};
        t.attitudePoints[1] = {10, 0};
        t.attitudeLines[0] = {0, 1};
        setText(t.decoysFormat, "%2d");
        setText(t.rangeFormat, "%3d");
        setText(t.hsiDistanceFormat, "%d km");
        setText(t.readoutPitch, "P%d");
        setText(t.readoutSpeed, "V%d");
        setText(t.readoutHeight, "R%d");
        setText(t.readoutAltitude, "H%d");
        setText(t.readoutRpm[0], "L%d");
        setText(t.readoutRpm[1], "E%d");
    }

    ~Panel()
    {
        delete list;
        delete data;
    }

    // One instrument drawn at the view centre (0, 0), the others not.
    void draw(Instrument which, const InstrumentInputs& in, bool lookAway = false, SlipBalls balls = SlipBalls::Move)
    {
        state.shown = {};
        state.shown[static_cast<size_t>(which)] = true;
        list->begin(OverlayState{});
        drawInstruments(*list, *data, tape, in, lookAway, kTrig, balls, state);
    }

    bool line(size_t i, int32_t x1, int32_t y1, int32_t x2, int32_t y2) const
    {
        const OverlayItem& item = list->item(i);

        return i < list->count() && item.kind == OverlayKind::Line && item.x1 == x1 && item.y1 == y1 && item.x2 == x2 &&
               item.y2 == y2;
    }

    bool box(size_t i, int32_t x1, int32_t y1, int32_t x2, int32_t y2) const
    {
        const OverlayItem& item = list->item(i);

        return i < list->count() && item.kind == OverlayKind::Polygon && item.corners[0].x == x1 &&
               item.corners[0].y == y1 && item.corners[2].x == x2 && item.corners[2].y == y2;
    }

    bool glyph(size_t which, int32_t x, int32_t y) const
    {
        for (size_t i = 0; i < list->count(); ++i)
        {
            const OverlayItem& item = list->item(i);

            if (item.kind == OverlayKind::Symbol && item.symbol[0] == which + 1 && item.x1 == x && item.y1 == y)
            {
                return true;
            }
        }

        return false;
    }

    bool text(int32_t x, int32_t y, std::string_view characters) const
    {
        for (size_t i = 0; i < list->count(); ++i)
        {
            const OverlayItem& item = list->item(i);

            if (item.kind == OverlayKind::Text && item.x1 == x && item.y1 == y &&
                std::string_view(item.text.data(), static_cast<size_t>(item.count)) == characters)
            {
                return true;
            }
        }

        return false;
    }

    bool colourOf(size_t i, uint8_t engineColour) const
    {
        return list->item(i).state.colour == engineColour + data::kGameColourBase;
    }

private:
    static void glyphInto(uint8_t* at, size_t which)
    {
        at[0] = static_cast<uint8_t>(which + 1);
        at[2] = 1;
        at[8] = 8;
    }
};

InstrumentState chosen(int16_t centreX, int16_t centreY, bool padlock)
{
    OverlayList* list = new OverlayList();

    list->begin(OverlayState{});
    list->setCentre(centreX, centreY);

    InstrumentState state;

    state.decoysLength = 2;
    state.machLength = 4;
    chooseInstruments(list->state(), padlock, state);
    delete list;

    return state;
}

bool shows(const InstrumentState& state, Instrument which)
{
    return state.shown[static_cast<size_t>(which)];
}
} // namespace

TEST_CASE("instruments: which show by the pan and the padlock")
{
    using enum Instrument;

    // The cockpit's picture at the frame's corner: the panel's upper part in the frame's 480 rows.
    const InstrumentState front = chosen(0, 0, false);

    CHECK(shows(front, Readouts));
    CHECK(shows(front, Compass));
    CHECK(shows(front, AlphaAndLoad)); // from row 0x1AB - 0x21
    CHECK(shows(front, Rpm));
    CHECK_FALSE(shows(front, RadarAltimeter)); // from row 0x210 - 0x21 = 495
    CHECK_FALSE(shows(front, Hsi));            // from row 0x21D - 0x34 = 489
    CHECK_FALSE(shows(front, Decoys));         // from row 0x1F1 = 497
    CHECK(shows(front, WarningLamps));         // the lamps always
    CHECK(shows(front, GroundRightLamp));
    CHECK(front.decoysLength == 0); // chosen anew: its text forgotten
    CHECK(front.machLength == 4);   // not the Mach number's

    // A box shows from its last row on: the HSI's top at the clip's last row, 479.
    CHECK(shows(chosen(0, -10, false), Hsi));
    CHECK_FALSE(shows(chosen(0, -9, false), Hsi));

    // The compass's foot, 0x44 + 6, at the clip's first row.
    CHECK(shows(chosen(0, -0x4A, false), Compass));
    CHECK_FALSE(shows(chosen(0, -0x4B, false), Compass));

    // Down to the panel, and far to the right.
    const InstrumentState down = chosen(0, -0xF0, false);

    CHECK(shows(down, Hsi));
    CHECK(shows(down, FuelLow));
    CHECK(shows(down, LeadingEdge));
    CHECK(shows(down, Range));

    const InstrumentState right = chosen(-0x500, -0xF0, false);

    CHECK_FALSE(shows(right, Hsi));
    CHECK_FALSE(shows(right, FuelLow));
    CHECK(shows(right, RadarWarningLamps));

    // With a padlock the readouts and the compass only; the counters keep their texts.
    const InstrumentState padlock = chosen(0, 0, true);

    CHECK(shows(padlock, Readouts));
    CHECK(shows(padlock, Compass));

    for (size_t i = 2; i < kInstruments; ++i)
    {
        CHECK_FALSE(padlock.shown[i]);
    }

    CHECK(padlock.decoysLength == 2);
}

TEST_CASE("instruments: a dial's needle, the Mach number on the airspeed's")
{
    Panel p;

    REQUIRE(p.data->loaded);

    InstrumentInputs in;

    in.mach = 3482; // 0.85
    p.draw(Instrument::Airspeed, in);
    REQUIRE(p.list->count() == 3);
    CHECK(p.text(-14, 7, "0.85"));
    CHECK(p.list->item(0).state.centreX == 0xA5);
    CHECK(p.list->item(0).state.centreY == 0x1AB);

    // Along the x axis: 2 lines, the second a pixel down.
    CHECK(p.line(1, 5, 0, 0x21, 0));
    CHECK(p.line(2, 5, 1, 0x21, 1));
    CHECK(p.colourOf(1, 20));
    CHECK(p.list->item(1).thick == 2);
    CHECK(p.list->item(2).thick == 0);
    CHECK(p.list->item(1).fx2 == 33.0f);
    CHECK(p.list->item(1).state.part == OverlayPart::Instrument);
    CHECK(p.list->state().centreX == 0); // set back

    // The curve's end, a quarter on: down, the second line to the right. Past it the needle stays.
    in.indicatedSpeed = 1000;
    p.draw(Instrument::Airspeed, in);
    CHECK(p.line(1, 0, 5, 0, 0x21));
    CHECK(p.line(2, 1, 5, 1, 0x21));
    in.indicatedSpeed = 2000;
    p.draw(Instrument::Airspeed, in);
    CHECK(p.line(1, 0, 5, 0, 0x21));
    CHECK(p.state.machLength == 4);
}

TEST_CASE("instruments: the altimeter's metres and kilometres")
{
    Panel p;
    InstrumentInputs in;

    in.smoothedAltitude = 15500; // half of 1,000 m and just over half of 30 km
    p.draw(Instrument::Altimeter, in);
    CHECK(p.line(0, 0, 5, 0, 0x21));
    CHECK(p.list->item(0).thick == 1);
    in.smoothedAltitude = 15000;
    p.draw(Instrument::Altimeter, in);
    REQUIRE(p.list->count() == 3);
    CHECK(p.line(0, 0, -5, 0, -0x21)); // 0 is up
    CHECK(p.line(1, 0, 5, 0, 0x12));
    CHECK(p.line(2, 1, 5, 1, 0x12));
}

TEST_CASE("instruments: the bars of the fuel and the leading edge")
{
    Panel p;
    InstrumentInputs in;

    in.fuel = 2900 * 1024; // half of the low bar's 5,800 kg
    p.draw(Instrument::FuelLow, in);
    REQUIRE(p.list->count() == 1);
    CHECK(p.box(0, 0, 0, 2, -40)); // 41 rows up
    CHECK(p.list->item(0).state.centreX == 0x206);
    CHECK(p.list->item(0).state.centreY == 0x265);
    CHECK(p.colourOf(0, 24));
    in.fuel = 9000 * 1024;
    p.draw(Instrument::FuelLow, in);
    CHECK(p.box(0, 0, 0, 2, -81));
    in.fuel = 0;
    p.draw(Instrument::FuelLow, in);
    CHECK(p.list->count() == 0);

    // The high bar from 5,000 kg.
    in.fuel = 5000 * 1024;
    p.draw(Instrument::FuelHigh, in);
    CHECK(p.list->count() == 0);
    in.fuel = 7300 * 1024; // half of its way to 9,600
    p.draw(Instrument::FuelHigh, in);
    CHECK(p.box(0, 0, 0, 2, -32));
    in.leadingEdge = 0x222;
    p.draw(Instrument::LeadingEdge, in);
    CHECK(p.box(0, 0, 0, 7, 0x22)); // down
}

TEST_CASE("instruments: a lamp recolours its box's unlit colour")
{
    Panel p;
    InstrumentInputs in;

    in.warningLamps = 0x7; // the second lamp of the table is none (its colours the same)
    p.draw(Instrument::WarningLamps, in);
    REQUIRE(p.list->count() == 2);
    CHECK(p.box(0, 1, 2, 30, 40));
    CHECK(p.colourOf(0, 12));
    CHECK(p.list->item(0).state.colour2 == 7 + data::kGameColourBase);
    CHECK(p.list->item(0).state.fill == 3);
    CHECK(p.list->item(0).state.part == OverlayPart::Lamp);
    CHECK(p.box(1, 5, 6, 7, 8));
    CHECK(p.list->state().fill == 0);
    in.warningLamps = 0;
    p.draw(Instrument::WarningLamps, in);
    CHECK(p.list->count() == 0);
}

TEST_CASE("instruments: the counters, the old text cleared")
{
    Panel p;
    InstrumentInputs in;

    in.decoys = 64;
    p.draw(Instrument::Decoys, in);
    REQUIRE(p.list->count() == 1); // nothing to clear yet
    CHECK(p.text(0x22D, 0x1F1, "64"));
    CHECK(p.state.decoysLength == 2);
    in.decoys = 5;
    p.draw(Instrument::Decoys, in);
    REQUIRE(p.list->count() == 2);
    CHECK(p.box(0, 0x22D, 0x1F1, 0x22D + 16, 0x1F1 + 7));
    CHECK(p.colourOf(0, 5));
    CHECK(p.text(0x22D, 0x1F1, " 5"));
    CHECK(p.colourOf(1, 22));

    // The range by the fuel: a kilometre for 2 kg, 999 at most.
    in.fuel = 1500 * 1024;
    p.draw(Instrument::Range, in);
    CHECK(p.text(0x1FC, 0x204, "750"));
    in.fuel = 9000 * 1024;
    p.draw(Instrument::Range, in);
    REQUIRE(p.list->count() == 1); // its background is its colour: not cleared
    CHECK(p.text(0x1FC, 0x204, "999"));
}

TEST_CASE("instruments: the slip balls' way to the slip")
{
    CHECK(nextClimbSlip(0, 0x222) == 34); // a sixteenth of 546
    CHECK(nextClimbSlip(0, 5000) == 34);  // at most 546
    CHECK(nextClimbSlip(0, -5000) == -35);
    CHECK(nextClimbSlip(531, 0x222) == 531); // its last 15 not made
    CHECK(nextClimbSlip(10, 0) == 9);
    CHECK(nextAttitudeSlip(0, 0x222) == 34);
    CHECK(nextAttitudeSlip(531, 0x222) == 531);
    CHECK(nextAttitudeSlip(10, 0) == 0); // from above at once
    CHECK(nextAttitudeSlip(17, 0) == 15);

    Panel p;
    InstrumentInputs in;

    in.slip = 0x222;
    p.state.climbSlip = 0x222;
    p.draw(Instrument::Climb, in);
    CHECK(p.glyph(kSlipGlyph, -14, 114));
    in.slip = 0;
    p.draw(Instrument::Climb, in, false, SlipBalls::Stay);
    CHECK(p.state.climbSlip == 0x222);
    p.draw(Instrument::Climb, in);
    CHECK(p.state.climbSlip == 511);
}

TEST_CASE("instruments: the attitude ball with the director")
{
    Panel p;
    InstrumentInputs in;

    in.pitch = kQuarter;
    in.height = 0x1900;
    p.draw(Instrument::Attitude, in);
    REQUIRE(p.list->count() == 15);

    // The tape 180 rows on for a quarter, within the ball's window.
    CHECK(p.list->item(0).kind == OverlayKind::Picture);
    CHECK(p.list->item(0).y1 == 180);
    CHECK(p.list->item(0).fy1 == 180.0f);
    CHECK(p.list->item(0).state.clip.x1 == 0x106 - 14);
    CHECK(p.list->item(0).state.clip.y2 == 0x1A4 + 28);
    CHECK(p.list->item(1).state.clip.x1 == 0);

    // No navigation: the pitch's bar at the foot, the bank's pointer up, the course in the middle; 200 m too high.
    CHECK(p.line(1, -14, 28, 14, 28));
    CHECK(p.glyph(kScaleGlyph, 0, 0));
    CHECK(p.line(3, 0, 0, 10, 0));
    CHECK(p.line(11, 0, 28, 0, 8));
    CHECK(p.line(12, 0, -0x27, 0, -0x20));
    CHECK(p.line(13, -0x25, 0x10, -0x20, 0x10));
    CHECK(p.glyph(kAttitudeSlipGlyph, 0, 100)); // the last
}

TEST_CASE("instruments: the HSI's card, courses, bars and distance")
{
    Panel p;
    InstrumentInputs in;

    in.distance = 123456 * 32;
    p.draw(Instrument::Hsi, in);

    // North: the ticks' first glyph, the four numbers at the card's quarters from the top on, clockwise.
    CHECK(p.glyph(0, 0, 0));
    CHECK(p.glyph(kNumber + 0, 0, -20));
    CHECK(p.glyph(kNumber + 3, 20, 0));
    CHECK(p.glyph(kNumber + 6, 0, 20));
    CHECK(p.glyph(kNumber + 9, -20, 0));
    CHECK(p.text(10, 12, "123 km"));

    // Off the approach the bars stand a pixel off the middle.
    REQUIRE(p.list->count() == 11);
    CHECK(p.line(5, 0, 0, 0, -25)); // the leg's course: up
    CHECK(p.colourOf(6, 21));
    CHECK(p.line(7, 0, 0, 25, 0)); // the drift: none
    CHECK(p.line(8, -1, -21, -1, 21));
    CHECK(p.line(9, -41, 1, 41, 1));

    // On the approach by the localizer and the glide path, both at most at their scales.
    in.landingPhase = 2;
    in.localizer = 5000;
    in.glidePath = -0x111;
    in.distance = 2000000 * 32;
    p.draw(Instrument::Hsi, in);
    CHECK(p.line(8, 6, -26, 6, 26));
    CHECK(p.line(9, -48, -8, 48, -8));
    CHECK(p.text(10, 12, "999 km"));

    // East: the number 3 the first drawn, 5 degrees' ticks the first again.
    in.heading = kQuarter;
    p.draw(Instrument::Hsi, in);
    CHECK(p.list->item(0).symbol[0] == 1);
    CHECK(p.list->item(1).symbol[0] == kNumber + 3 + 1);
    CHECK(p.list->item(4).symbol[0] == kNumber + 0 + 1);
}

TEST_CASE("instruments: the compass's card and the readouts")
{
    Panel p;
    InstrumentInputs in;

    in.heading = 0x4000 - 0x44; // a whole turn with the card's own offset: its 120 columns
    p.draw(Instrument::Compass, in);
    REQUIRE(p.list->count() == 2);
    CHECK(p.box(0, -100, -100, 100, 100));
    CHECK(p.list->item(0).state.clip.x1 == 0x23F - 18);
    CHECK(p.list->item(0).state.clip.y2 == 0x44 + 6);
    CHECK(p.glyph(kCompassGlyph, -120, 6));
    CHECK(p.list->state().clip.x1 == 0);

    // The readouts only when asked for.
    in.speed = 251; // 451.8 km/h
    in.pitch = -0x400;
    in.heightAboveGround = 100;
    in.contactHeight = 64;
    in.smoothedAltitude = 1239;
    in.rpm = {0x1000, 0x800};
    p.draw(Instrument::Readouts, in);
    CHECK(p.list->count() == 0);
    p.draw(Instrument::Readouts, in, true);
    CHECK(p.list->item(0).state.centreX == 0x140);
    CHECK(p.list->item(0).state.centreY == 0xF0);
    CHECK(p.colourOf(0, 60));
    CHECK(p.glyph(kReadoutsGlyph, 0, 0));
    CHECK(p.text(0x2C, -21, "P22")); // a quarter's 90 degrees at 128: 32 of them up to 22.5
    CHECK(p.text(-0x3C, -0x3C, "V450"));
    CHECK(p.text(0x14, -0x3C, "R98"));
    CHECK(p.text(-0x3C, 0x32, "L100"));
    CHECK(p.text(0x24, 0x32, "E50"));
    in.heightAboveGround = 600;
    p.draw(Instrument::Readouts, in, true);
    CHECK(p.text(0x14, -0x3C, "H1230"));
}
