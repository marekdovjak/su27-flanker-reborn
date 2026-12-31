#include "scene/Instruments.h"

#include "core/X86.h"
#include "scene/Hud.h"
#include "scene/HudDraw.h"
#include "scene/RadarScreen.h"
#include "scene/TextFormat.h"
#include "sim/World.h"

namespace reborn::scene
{

namespace
{
using core::x86::add;
using core::x86::mul;
using core::x86::neg;
using core::x86::sar;
using core::x86::shl;
using core::x86::sub;
using hud::divide;
using hud::mulDivInt;
using hud::remainder;

// The slip the balls show at most (either way).
constexpr int32_t kMostSlip = 0x222;
// The bars of the landing's deviation, the course's and the altitude's at most.
constexpr int32_t kMostDeviation = 0x111;
constexpr int32_t kMostCourseError = 0xE3;
constexpr int32_t kMostBankError = 0x555;
constexpr int32_t kMostAltitudeError = 0x1900; // 200 m
// The attitude ball's tape: its rows for a quarter turn of pitch.
constexpr int32_t kTapeRows = 0xB4;
constexpr int32_t kQuarter = core::fixed::kQuarterTurn;

// The instruments' colours by their use (InstrumentTables::colours).
enum Colour : uint8_t
{
    kColourLight = 0,
    kColourMark = 1, // the wanted course and the director's bars, the turn needle, the g-meter's marks
    kColourDecoys = 2,
    kColourMach = 3,
    kColourBar = 4,
    kColourRange = 5,
};
constexpr uint8_t kBlack = 0;

// An instrument's place from the cockpit picture's offset, and its box around that.
struct Place
{
    int16_t x;
    int16_t y;
    int16_t left;
    int16_t top;
    int16_t right;
    int16_t bottom;
};

constexpr int16_t kDial = 0x21; // a dial's half side
constexpr Place kAlphaAndLoad{0x47, 0x1AB, -kDial, -kDial, kDial, kDial};
constexpr Place kRadarAltimeter{0x47, 0x210, -kDial, -kDial, kDial, kDial};
constexpr Place kAirspeed{0xA5, 0x1AB, -kDial, -kDial, kDial, kDial};
constexpr Place kAltimeter{0xA5, 0x20F, -kDial, -0x22, kDial, 0x22};
constexpr Place kRpm{0x1AC, 0x1B6, -kDial, -kDial, kDial, kDial};
constexpr Place kLeftTemperature{0x178, 0x212, -0x19, -0x19, 0x19, 0x12};
constexpr Place kRightTemperature{0x1BC, 0x212, -0x19, -0x19, 0x19, 0x12};
constexpr Place kAttitude{0x106, 0x1A4, -0x27, -0x27, 0x1E, 0x3A};
constexpr Place kClimb{0x15D, 0x1A2, -0x18, -0x11, 0x18, 0x11};
constexpr Place kHsi{0x111, 0x21D, -0x32, -0x34, 0x2A, 0x2A};
constexpr Place kCompass{0x23F, 0x44, -0x12, -6, 0x12, 6};
constexpr Place kRadarScreen{0x223, 0x193, -0x42, -0x40, 0x42, 0x40};
constexpr int32_t kCompassCardWidth = 0x78; // the columns of a whole turn

// A bar growing up (a height below 0) or down from its place by a value within from..from + range.
struct BarPlace
{
    int16_t x;
    int16_t y;
    int16_t width;
    int16_t height;
    int16_t from;
    int16_t range;
};

constexpr BarPlace kFuelLow{0x206, 0x265, 2, -0x52, 0, 0x16A8};            // kg
constexpr BarPlace kFuelHigh{0x20D, 0x255, 2, -0x42, 5000, 0x2580 - 5000}; // to 9,600 kg
constexpr BarPlace kLeadingEdge{-1, 0x217, 7, 0x23, 0, 0x222};

// A counter's place; it shows within 0x28 columns and 10 rows of it.
constexpr data::HudPlace kDecoysText{0x22D, 0x1F1};
constexpr data::HudPlace kRangeText{0x1FC, 0x204};
constexpr data::HudPlace kMachText{-0xE, 7}; // on the airspeed's dial
constexpr int32_t kTextWidth = 0x28;
constexpr int32_t kTextHeight = 10;

// A needle: from `start` to `length` along its angle, from the dial's middle moved by (dx, dy).
struct NeedleShape
{
    int16_t dx;
    int16_t dy;
    int16_t length;
    int16_t start;
    int16_t width;
    Colour colour;
};

constexpr NeedleShape kDialNeedle{0, 0, 0x21, 5, 2, kColourLight};
constexpr NeedleShape kAlphaNeedle{0, 0, 0x21, 0x11, 2, kColourLight};
constexpr NeedleShape kLoadMark{0, 0, 0x24, 0x1D, 2, kColourMark};
constexpr NeedleShape kHeightNeedle{0, 0, 0x21, 0x10, 2, kColourLight};
constexpr NeedleShape kMetresNeedle{0, 0, 0x21, 5, 1, kColourLight};
constexpr NeedleShape kKilometresNeedle{0, 0, 0x12, 5, 2, kColourLight};
constexpr NeedleShape kTemperatureNeedle{0, 0, 0x19, 3, 1, kColourLight};
constexpr NeedleShape kFineTemperatureNeedle{0, 0x11, 8, 0, 1, kColourLight};
constexpr NeedleShape kTurnNeedle{0, 0x1A, 0x28, 0, 2, kColourMark};
constexpr NeedleShape kClimbNeedle{0, 0, 0x18, 2, 1, kColourLight};

int32_t within(int32_t value, int32_t most)
{
    return value < neg(most) ? neg(most) : value >= most ? most : value;
}

bool inView(const OverlayState& state, int16_t x, int16_t y, int32_t left, int32_t top, int32_t right, int32_t bottom)
{
    const int32_t cx = add(x, state.centreX);
    const int32_t cy = add(y, state.centreY);
    const OverlayClip& clip = state.clip;

    return !(clip.x2 < left + cx || right + cx < clip.x1 || clip.y2 < top + cy || bottom + cy < clip.y1);
}

bool inView(const OverlayState& state, const Place& p)
{
    return inView(state, p.x, p.y, p.left, p.top, p.right, p.bottom);
}

bool inView(const OverlayState& state, const BarPlace& p)
{
    return p.height < 0 ? inView(state, p.x, p.y, 0, p.height, p.width, 0)
                        : inView(state, p.x, p.y, 0, 0, p.width, p.height);
}

bool inView(const OverlayState& state, const data::HudPlace& p)
{
    const int32_t x = int32_t{state.centreX} + p.x;
    const int32_t y = int32_t{state.centreY} + p.y;
    const OverlayClip& clip = state.clip;

    return !(clip.x2 < x || clip.y2 < y || x + kTextWidth < clip.x1 || y + kTextHeight < clip.y1);
}

class InstrumentDraw
{
public:
    InstrumentDraw(OverlayList& list, const OverlayData& data, std::span<const uint8_t> tape,
                   const InstrumentInputs& in, const core::fixed::TrigTables& trig, SlipBalls balls,
                   InstrumentState& state)
        : list_(list), data_(data), t_(data.instruments), tape_(tape), in_(in), trig_(trig), balls_(balls), kept_(state)
    {
    }

    void draw(bool lookAway);

private:
    bool shown(Instrument which) const
    {
        return kept_.shown[static_cast<size_t>(which)];
    }

    void colour(Colour which)
    {
        list_.setColour(t_.colours[which].colour);
    }

    // The view centre moved to the instrument's place (the caller sets it back).
    void moveTo(int16_t x, int16_t y)
    {
        list_.setCentre(add(list_.state().centreX, x), add(list_.state().centreY, y));
    }

    template <typename Draw>
    void at(Instrument which, const Place& place, Draw draw)
    {
        if (!shown(which))
        {
            return;
        }

        const int16_t x = list_.state().centreX;
        const int16_t y = list_.state().centreY;

        moveTo(place.x, place.y);
        draw();
        list_.setCentre(x, y);
    }

    void symbol(std::span<uint8_t> bytes, int32_t x, int32_t y)
    {
        if (!bytes.empty())
        {
            list_.symbol(bytes, x, y);
        }
    }

    void text(const data::OverlayText& format, int32_t x, int32_t y, int32_t value)
    {
        char buffer[OverlayItem::kMaxText];
        const FormatArg args[] = {value};
        const size_t n = formatText(buffer, format.view(), args);

        list_.text(x, y, buffer, static_cast<int32_t>(n));
    }

    // A shape turned by an angle: a thick line for each pair of its points.
    void shape(const data::InstrumentShape& s, int32_t angle);
    // A point turned as rotatePoints does, before its rounding: for a finer picture.
    std::array<float, 2> fineTurned(int16_t x, int16_t y, int32_t angle) const;
    void needle(const NeedleShape& s, int16_t angle);

    void needle(const NeedleShape& s, std::span<const data::CurvePoint> curve, int32_t value)
    {
        needle(s, data::curveAngle(curve, static_cast<int16_t>(value)));
    }

    // A counter: its old text cleared when it has a background of its own, the new one drawn.
    void counter(const data::HudPlace& place, Colour which, std::span<const char> characters, size_t count,
                 int32_t& length);
    void bar(Instrument which, const BarPlace& place, int32_t value);
    void lamps(Instrument which, std::span<const data::Lamp> lamps, uint32_t word);

    void readouts();
    void compass();
    void radarScreen();
    void attitude();
    void climb();
    void hsi();
    void temperature(int32_t value);
    void mach();
    void decoys();
    void range();

    OverlayList& list_;
    const OverlayData& data_;
    const data::InstrumentTables& t_;
    std::span<const uint8_t> tape_;
    const InstrumentInputs& in_;
    const core::fixed::TrigTables& trig_;
    SlipBalls balls_;
    InstrumentState& kept_;
};

std::array<float, 2> InstrumentDraw::fineTurned(int16_t x, int16_t y, int32_t angle) const
{
    const float c = static_cast<float>(core::fixed::cosine(trig_, angle)) / 16384.0f;
    const float sine = static_cast<float>(core::fixed::sine(trig_, angle)) / 16384.0f;
    const float a = data_.screenAspect[0];
    const float b = data_.screenAspect[1];
    const float aspect = a != 0.0f && b != 0.0f ? a / b : 1.0f;

    return {static_cast<float>(x) * c - static_cast<float>(y) * sine * aspect,
            static_cast<float>(x) * sine / aspect + static_cast<float>(y) * c};
}

void InstrumentDraw::shape(const data::InstrumentShape& s, int32_t angle)
{
    // The original turns a last odd point with whatever its buffer holds after it: 0 here (no shape of the files has
    // an odd count).
    constexpr size_t kWords = 2 * data::InstrumentShape::kMaxPoints + 4;
    std::array<int16_t, kWords> points{};
    std::array<int16_t, kWords> turned{};
    const size_t count = static_cast<size_t>(s.count);

    for (size_t i = 0; i < count; ++i)
    {
        points[2 * i] = s.points[i].x;
        points[2 * i + 1] = s.points[i].y;
    }

    const int16_t a = data_.screenAspect[0];
    const int16_t b = data_.screenAspect[1];

    rotatePoints(turned, points, s.count, angle, a, b, trig_);

    for (size_t at = 0; at < 2 * count; at += 4)
    {
        const std::array<float, 2> from = fineTurned(points[at], points[at + 1], angle);
        const std::array<float, 2> to = fineTurned(points[at + 2], points[at + 3], angle);

        list_.thickLine(turned[at], turned[at + 1], turned[at + 2], turned[at + 3], s.width,
                        {from[0], from[1], to[0], to[1]});
    }
}

void InstrumentDraw::needle(const NeedleShape& s, int16_t angle)
{
    const int32_t c = core::fixed::cosine(trig_, angle);
    const int32_t sine =
        divide(mul(int32_t{data_.screenAspect[0]}, core::fixed::sine(trig_, angle)), int32_t{data_.screenAspect[1]});

    list_.setBitmapMode(0);
    colour(s.colour);

    const auto placeX = [&](int32_t along) { return add(sar(mul(c, along), 14), int32_t{s.dx}); };
    const auto placeY = [&](int32_t along) { return add(sar(mul(sine, along), 14), int32_t{s.dy}); };
    const auto fine = [](int32_t part, int32_t along, int32_t off)
    { return static_cast<float>(part) * static_cast<float>(along) / 16384.0f + static_cast<float>(off); };

    list_.thickLine(
        placeX(s.start), placeY(s.start), placeX(s.length), placeY(s.length), s.width,
        {fine(c, s.start, s.dx), fine(sine, s.start, s.dy), fine(c, s.length, s.dx), fine(sine, s.length, s.dy)});
}

void InstrumentDraw::counter(const data::HudPlace& place, Colour which, std::span<const char> characters, size_t count,
                             int32_t& length)
{
    const data::InstrumentColour& c = t_.colours[which];

    list_.setBitmapMode(0);
    list_.setFont(OverlayFont::Font8x8, data_.font8x8);

    if (c.background != c.colour && length > 0)
    {
        list_.setFillMode(0);
        list_.setColour(c.background);
        list_.rectangle(place.x, place.y, place.x + length * 8, place.y + 7);
    }

    length = static_cast<int32_t>(count);

    if (length != 0)
    {
        list_.setColour(c.colour);
        list_.text(place.x, place.y, characters, length);
    }
}

void InstrumentDraw::bar(Instrument which, const BarPlace& p, int32_t value)
{
    if (!shown(which))
    {
        return;
    }

    int32_t v = sub(value, int32_t{p.from});

    v = v < 0 ? 0 : v >= p.range ? int32_t{p.range} : v;

    const int32_t length = divide(mul(int32_t{p.height}, v), int32_t{p.range});
    const int16_t x = list_.state().centreX;
    const int16_t y = list_.state().centreY;

    list_.setFillMode(0);
    moveTo(p.x, p.y);
    colour(kColourBar);

    if (length != 0)
    {
        list_.rectangle(0, 0, p.width, length < 0 ? length + 1 : length - 1);
    }

    list_.setCentre(x, y);
}

void InstrumentDraw::lamps(Instrument which, std::span<const data::Lamp> lamps, uint32_t word)
{
    if (!shown(which))
    {
        return;
    }

    // Fill mode 3: in the lamp's box the pixels of its unlit colour take the lit one.
    list_.setPart(OverlayPart::Lamp);
    list_.setFillMode(3);

    for (size_t i = 0; i < lamps.size(); ++i)
    {
        const data::Lamp& lamp = lamps[i];

        if ((word >> i & 1) != 0 && lamp.lit != lamp.unlit)
        {
            list_.setColour(lamp.lit);
            list_.setColour2(lamp.unlit);
            list_.rectangle(lamp.left, lamp.top, lamp.right, lamp.bottom);
        }
    }

    list_.setFillMode(0);
    list_.setPart(OverlayPart::Instrument);
}

void InstrumentDraw::readouts()
{
    const int16_t x = list_.state().centreX;
    const int16_t y = list_.state().centreY;

    list_.setCentre(static_cast<int16_t>(mulDivInt(0xD0, x, 0x500) + 0x140),
                    static_cast<int16_t>(mulDivInt(0x82, y, 0x30C) + 0xF0));
    list_.setBitmapMode(0);
    list_.setFont(OverlayFont::Font8x8, data_.font8x8);
    list_.setColour(data_.tables.hudColour);
    symbol(data_.readoutsGlyph, 0, 0);
    shape(t_.readoutsAircraft, in_.bank);

    const int32_t pitch = sar(in_.pitch, 5);
    const int32_t line = sar(mul(pitch, int32_t{0x2C}), 7);

    list_.line(-0x2C, line, 0x3C, line);
    text(t_.readoutPitch, 0x2C, line - 10, sar(mul(pitch < 0 ? neg(pitch) : pitch, int32_t{0x5A}), 7));

    const int32_t speed = divide(mul(in_.speed, int32_t{9}), 5);

    text(t_.readoutSpeed, -0x3C, -0x3C, sub(speed, remainder(speed, 10)));

    if (in_.heightAboveGround < 600)
    {
        const int32_t height = sub(in_.heightAboveGround, sar(in_.contactHeight, 5));

        text(t_.readoutHeight, 0x14, -0x3C, height < 1 ? 0 : height);
    }
    else
    {
        text(t_.readoutAltitude, 0x14, -0x3C, sub(in_.smoothedAltitude, remainder(in_.smoothedAltitude, 10)));
    }

    text(t_.readoutRpm[0], -0x3C, 0x32, sar(mul(int32_t{100}, in_.rpm[0]), 12));
    text(t_.readoutRpm[1], 0x24, 0x32, sar(mul(int32_t{100}, in_.rpm[1]), 12));
    list_.setCentre(x, y);
}

void InstrumentDraw::compass()
{
    const OverlayState before = list_.state();

    moveTo(kCompass.x, kCompass.y);
    list_.narrowClip(kCompass.left, kCompass.top, kCompass.right, kCompass.bottom);
    list_.setBitmapMode(0);
    list_.setFillMode(0);
    list_.setColour(kBlack);
    list_.rectangle(-100, -100, 100, 100);
    colour(kColourLight);

    const int32_t turn = add(in_.heading & 0x3FFF, 0x44);

    symbol(data_.compassGlyph, neg(mulDivInt(turn, kCompassCardWidth, 0x4000)), kCompass.bottom);
    list_.setCentre(before.centreX, before.centreY);
    list_.setClip(before.clip);
}

// The radar screen among the instruments: at its place, within its box, then the centre and the clip back.
void InstrumentDraw::radarScreen()
{
    const OverlayState before = list_.state();

    moveTo(kRadarScreen.x, kRadarScreen.y);
    list_.narrowClip(kRadarScreen.left, kRadarScreen.top, kRadarScreen.right, kRadarScreen.bottom);
    drawRadarScreen(list_, data_, in_.screen, kept_.screen, trig_);
    list_.setCentre(before.centreX, before.centreY);
    list_.setClip(before.clip);
}

void InstrumentDraw::attitude()
{
    const OverlayClip clip = list_.state().clip;

    if (list_.narrowClip(-14, -28, 14, 28) && !tape_.empty())
    {
        list_.pictureAt(tape_, 0, mulDivInt(in_.pitch, kTapeRows, kQuarter), 0.0f,
                        static_cast<float>(in_.pitch) * static_cast<float>(kTapeRows) / static_cast<float>(kQuarter));
    }

    list_.setClip(clip);
    list_.setBitmapMode(0);

    // The director's: the course, the bank and the pitch; without a navigation mode the pitch's bar at the foot.
    int32_t course = 0;
    int32_t bankError = 0;
    int32_t pitchBar = 0x1C;

    if (in_.navMode != 0)
    {
        course = mulDivInt(within(neg(in_.courseError), kMostCourseError), 0xE, kMostCourseError);
        bankError = within(mul(sub(in_.targetBank, in_.bank), int32_t{2}), kMostBankError);
        pitchBar = within(sar(neg(mulDivInt(in_.directorPitch, kTapeRows, kQuarter)), 2), 0x1C);
    }

    int32_t altitudeBar = 0;

    if (in_.altitudeHeld || in_.masterMode == 0)
    {
        const int32_t error = sub(in_.height, in_.altitudeHeld ? in_.heldAltitude : in_.wantedAltitude);

        altitudeBar = mulDivInt(within(error, kMostAltitudeError), 0x10, kMostAltitudeError);
    }

    colour(kColourMark);
    list_.line(-14, pitchBar, 14, pitchBar);

    std::array<int16_t, 2 * std::tuple_size_v<decltype(t_.attitudePoints)>> points{};
    std::array<int16_t, 2 * std::tuple_size_v<decltype(t_.attitudePoints)>> turned{};

    for (size_t i = 0; i < t_.attitudePoints.size(); ++i)
    {
        points[2 * i] = t_.attitudePoints[i].x;
        points[2 * i + 1] = t_.attitudePoints[i].y;
    }

    const int16_t a = data_.screenAspect[0];
    const int16_t b = data_.screenAspect[1];

    rotatePoints(turned, points, static_cast<int32_t>(t_.attitudePoints.size()), in_.bank, a, b, trig_);
    colour(kColourLight);
    symbol(data_.attitudeScale, 0, 0);

    for (const std::array<int16_t, 2>& line : t_.attitudeLines)
    {
        const size_t from = 2 * static_cast<size_t>(line[0]);
        const size_t to = 2 * static_cast<size_t>(line[1]);
        const std::array<float, 2> a1 = fineTurned(points[from], points[from + 1], in_.bank);
        const std::array<float, 2> a2 = fineTurned(points[to], points[to + 1], in_.bank);

        list_.thickLine(turned[from], turned[from + 1], turned[to], turned[to + 1], 1, {a1[0], a1[1], a2[0], a2[1]});
    }

    colour(kColourMark);

    const std::array<int16_t, 2> director = {t_.bankDirector.x, t_.bankDirector.y};
    std::array<int16_t, 2> end{};

    rotatePoints(end, director, 1, bankError, a, b, trig_);

    const std::array<float, 2> fine = fineTurned(director[0], director[1], bankError);

    list_.thickLine(0, 0x1C, end[0], end[1] + 0x1C, 1, {0.0f, 28.0f, fine[0], fine[1] + 28.0f});
    list_.line(course, -0x27, course, -0x20);
    list_.line(-0x25, altitudeBar, -0x20, altitudeBar);

    if (balls_ == SlipBalls::Move)
    {
        kept_.attitudeSlip = nextAttitudeSlip(kept_.attitudeSlip, in_.slip);
    }

    const int32_t x = mulDivInt(kept_.attitudeSlip, -0x19, kMostSlip);

    list_.setColour(kBlack);
    symbol(data_.attitudeSlipBall, x, t_.attitudeSlipRows[static_cast<size_t>(x < 0 ? -x : x)]);
}

void InstrumentDraw::climb()
{
    list_.setBitmapMode(0);

    if (balls_ == SlipBalls::Move)
    {
        kept_.climbSlip = nextClimbSlip(kept_.climbSlip, in_.slip);
    }

    const int32_t x = mulDivInt(kept_.climbSlip, -0xE, kMostSlip);

    list_.setColour(kBlack);
    symbol(data_.slipBall, x, t_.slipRows[static_cast<size_t>(x < 0 ? -x : x)]);
    needle(kTurnNeedle, t_.turn, in_.turnRate);
    needle(kClimbNeedle, t_.climb, in_.climb);
}

void InstrumentDraw::hsi()
{
    const data::HsiRecord& head = data_.hsi.head();
    const auto glyph = [&](uint16_t offset, int32_t x, int32_t y) { symbol(data_.hsiGlyph(offset), x, y); };

    list_.setBitmapMode(0);

    // The card turned in steps of 0x71 (2.5 degrees): its ticks by the step's half within 30 degrees, its numbers
    // (four a quarter apart) each by its 30 degrees.
    constexpr int32_t kStep = 0x71;
    constexpr int32_t kThirty = 0x555;
    const int32_t step = divide(add(in_.heading, 0x38), kStep);
    const int32_t turned = mul(step, kStep);

    colour(kColourLight);

    const int32_t ticks = remainder(divide(step, 2), 6);

    if (ticks >= 0)
    {
        glyph(head.cardGlyphs[static_cast<size_t>(ticks)], 0, 0);
    }

    int32_t number = remainder(divide(add(turned, 0x2AA), kThirty), 12);

    number = number < 0 ? number + 12 : number;

    int32_t angle = sub(turned, kQuarter);

    for (size_t quarter = 0; quarter < head.numberGlyphs.size(); ++quarter)
    {
        number = number > 11 ? number - 12 : number;

        const int16_t cut = static_cast<int16_t>(angle);
        const int32_t radius = head.cardRadius;
        const int32_t x = sar(mul(radius, core::fixed::cosine(trig_, cut)), 14);
        const int32_t sine = mulDivInt(core::fixed::sine(trig_, cut), data_.screenAspect[0], data_.screenAspect[1]);

        glyph(head.numberGlyphs[quarter][static_cast<size_t>(number)], x, sar(mul(radius, sine), 14));
        number += 3;
        angle = add(angle, kQuarter);
    }

    const int32_t card = sub(turned, kQuarter);

    shape(data_.hsi.legCourse(), add(int32_t{static_cast<int16_t>(in_.legCourse)}, card));
    colour(kColourMark);
    shape(data_.hsi.wantedCourse(), sub(card, int32_t{static_cast<int16_t>(in_.wantedCourse)}));
    colour(kColourLight);
    shape(data_.hsi.drift(), in_.drift);

    // The localizer's and the glide path's bars, on the approach only.
    int32_t across = -1;
    int32_t down = 1;

    if (in_.masterMode == 0 && in_.landingPhase == 2)
    {
        across = mulDivInt(within(in_.localizer, kMostDeviation), head.localizerScale, kMostDeviation);
        down = mulDivInt(within(in_.glidePath, kMostDeviation), head.glidePathScale, kMostDeviation);
    }

    const int32_t rows = data_.hsi.length(head.localizerLengths, across < 0 ? -across : across);

    list_.line(across, -rows, across, rows);

    const int32_t columns = data_.hsi.length(head.glidePathLengths, down < 0 ? -down : down);

    list_.line(-columns, down, columns, down);

    const int32_t km = sar(divide(in_.distance, 1000), 5);

    text(t_.hsiDistanceFormat, head.distanceX, head.distanceY, km > 999 ? 999 : km);
}

void InstrumentDraw::temperature(int32_t value)
{
    needle(kTemperatureNeedle, t_.temperature, value);

    const int32_t v = static_cast<int16_t>(value);

    needle(kFineTemperatureNeedle, static_cast<int16_t>(divide(shl(remainder(v, 100), 14), 100) - kQuarter));
}

void InstrumentDraw::mach()
{
    const int32_t hundredths = sar(mul(in_.mach, int32_t{100}), 12);
    const int32_t rest = remainder(hundredths, 100);
    const char characters[] = {static_cast<char>(divide(hundredths, 100) + '0'), '.',
                               static_cast<char>(divide(rest, 10) + '0'), static_cast<char>(remainder(rest, 10) + '0')};

    counter(kMachText, kColourMach, characters, sizeof characters, kept_.machLength);
}

void InstrumentDraw::decoys()
{
    char buffer[OverlayItem::kMaxText];
    const FormatArg args[] = {in_.decoys};
    const size_t n = formatText(buffer, t_.decoysFormat.view(), args);

    counter(kDecoysText, kColourDecoys, buffer, n, kept_.decoysLength);
}

void InstrumentDraw::range()
{
    char buffer[OverlayItem::kMaxText];
    const int32_t value = sar(in_.fuel, 11);
    const FormatArg args[] = {value > 999 ? 999 : value};
    const size_t n = formatText(buffer, t_.rangeFormat.view(), args);

    counter(kRangeText, kColourRange, buffer, n, kept_.rangeLength);
}

void InstrumentDraw::draw(bool lookAway)
{
    using enum Instrument;

    list_.setPart(OverlayPart::Instrument);

    if (shown(Readouts) && lookAway)
    {
        readouts();
    }

    if (shown(Compass))
    {
        compass();
    }

    // The mirrors after the compass, each at its place within its box (the original's ViewBox), its picture there.
    for (size_t i = 0; i < kept_.mirrors.size(); ++i)
    {
        const MirrorChoice& mirror = kept_.mirrors[i];

        if (!mirror.shown)
        {
            continue;
        }

        const OverlayState before = list_.state();

        moveTo(mirror.x, mirror.y);
        list_.narrowClip(0, 0, mirror.width, mirror.height);
        list_.mirror(i);
        list_.setCentre(before.centreX, before.centreY);
        list_.setClip(before.clip);
    }

    if (shown(RadarScreen))
    {
        radarScreen();
    }

    at(AlphaAndLoad, kAlphaAndLoad,
       [&]
       {
           needle(kAlphaNeedle, t_.alpha, in_.alpha);
           needle(kLoadMark, t_.load, in_.leastLoad);
           needle(kLoadMark, t_.load, in_.mostLoad);
           needle(kAlphaNeedle, t_.load, in_.load);
       });

    at(RadarAltimeter, kRadarAltimeter, [&] { needle(kHeightNeedle, t_.height, in_.heightAboveGround); });
    lamps(WarningLamps, t_.warningLamps, in_.warningLamps);
    lamps(SelectedStationLamps, t_.selectedStationLamps, in_.selectedStations);
    lamps(ReadyStationLamps, t_.readyStationLamps, in_.readyStations);
    at(Attitude, kAttitude, [&] { attitude(); });
    at(Climb, kClimb, [&] { climb(); });

    if (shown(Decoys))
    {
        decoys();
    }

    at(Airspeed, kAirspeed,
       [&]
       {
           mach();
           needle(kDialNeedle, t_.airspeed, in_.indicatedSpeed);
       });

    at(Rpm, kRpm,
       [&]
       {
           needle(kDialNeedle, t_.rpm, in_.rpm[0]);
           needle(kDialNeedle, t_.rpm, in_.rpm[1]);
       });

    at(Altimeter, kAltimeter,
       [&]
       {
           const int32_t h = in_.smoothedAltitude;
           const auto turn = [&](int32_t part, int32_t whole)
           { return static_cast<int16_t>(static_cast<int16_t>(divide(shl(part, 14), whole)) - kQuarter); };
           needle(kMetresNeedle, turn(remainder(h, 1000), 1000));
           needle(kKilometresNeedle, turn(h, 30000));
       });

    at(Hsi, kHsi, [&] { hsi(); });
    at(LeftTemperature, kLeftTemperature, [&] { temperature(in_.temperature[0]); });
    at(RightTemperature, kRightTemperature, [&] { temperature(in_.temperature[1]); });
    lamps(SwitchLamps, t_.switchLamps, in_.switchLamps);
    lamps(RightFlapLamps, t_.rightFlapLamps, in_.switchLamps);
    lamps(RadarWarningLamps, t_.radarWarningLamps, in_.radarWarningLamps);
    bar(FuelLow, kFuelLow, sar(in_.fuel, 10));
    bar(FuelHigh, kFuelHigh, sar(in_.fuel, 10));
    bar(LeadingEdge, kLeadingEdge, static_cast<int16_t>(in_.leadingEdge));

    if (shown(Range))
    {
        range();
    }

    lamps(FlagLamps, t_.flagLamps, in_.cockpitFlags);
    lamps(GroundRightLamp, t_.groundRightLamp, in_.cockpitFlags);
    list_.setPart(OverlayPart::None);
}
} // namespace

int32_t driftAngle(const core::fixed::Axes& axes, const core::fixed::Vector3s& step,
                   const core::fixed::TrigTables& trig)
{
    const core::fixed::Vector3s along = core::fixed::toInner(axes, step);

    return along.x < 0x15 ? 0 : core::fixed::arctangent(trig, along.z, along.x);
}

InstrumentInputs instrumentInputs(const sim::World& world, const OverlayData& data)
{
    const sim::PlayerAircraft& p = world.player;
    InstrumentInputs in;

    in.alpha = p.alpha;
    in.load = p.accel.y;
    in.leastLoad = p.leastLoad;
    in.mostLoad = p.mostLoad;
    in.indicatedSpeed = p.indicatedSpeed;
    in.speed = p.speed;
    in.mach = p.mach;
    in.heightAboveGround = p.heightAboveGround;
    in.contactHeight = world.game.tables.gearContact.contactHeight;
    in.smoothedAltitude = p.smoothedAltitude;
    in.height = p.pose.position.y;
    in.climb = p.velocity.y;
    in.turnRate = static_cast<int16_t>(core::fixed::dot14(p.rates, p.bodyAxes.axis[1]));
    in.slip = p.slip;
    in.heading = p.heading;
    in.bank = p.bank;
    in.pitch = p.pitch;
    in.drift = driftAngle(p.pose.axes, p.fmStep, world.game.trigTables());
    in.rpm = p.engines.rpm;
    in.temperature = p.engines.temperature;
    in.fuel = p.engines.fuel;
    in.leadingEdge = p.leadingEdge;
    in.decoys = p.decoys.count;
    in.masterMode = world.keys.masterMode;

    const sim::Navigation& n = p.navigation;

    in.navMode = n.mode;
    in.landingPhase = n.landingPhase;
    in.courseError = n.courseError;
    in.directorPitch = n.directorPitch;
    in.targetBank = p.autopilot.targetBank;
    in.wantedAltitude = n.wantedAltitude;
    in.heldAltitude = p.autopilot.targetAltitude;
    in.altitudeHeld = (p.lamps & sim::kLampAltitudeHold) != 0;
    in.legCourse = n.legCourse;
    in.wantedCourse = n.wantedCourse;
    in.distance = n.distance;
    in.localizer = n.localizer;
    in.glidePath = n.glidePath;
    in.switchLamps = p.switchLamps;
    in.warningLamps = p.warningLamps;
    in.radarWarningLamps = p.radarWarning.lamps;
    in.selectedStations = p.fireControl.selectedStations;
    in.readyStations = p.fireControl.readyStations;
    in.cockpitFlags = p.cockpit;
    in.screen = radarScreenInputs(world, data);

    return in;
}

void chooseInstruments(const OverlayState& state, bool padlock, InstrumentState& instruments)
{
    using enum Instrument;

    instruments.shown = {};

    const auto show = [&](Instrument which, bool shown) { instruments.shown[static_cast<size_t>(which)] = shown; };

    show(Readouts, true);
    show(Compass, inView(state, kCompass));

    if (padlock)
    {
        return;
    }

    for (const Instrument lamps : {WarningLamps, SelectedStationLamps, ReadyStationLamps, SwitchLamps, RightFlapLamps,
                                   RadarWarningLamps, FlagLamps, GroundRightLamp})
    {
        show(lamps, true);
    }

    show(RadarScreen, inView(state, kRadarScreen));
    show(AlphaAndLoad, inView(state, kAlphaAndLoad));
    show(RadarAltimeter, inView(state, kRadarAltimeter));
    show(Attitude, inView(state, kAttitude));
    show(Climb, inView(state, kClimb));
    show(Airspeed, inView(state, kAirspeed));
    show(Rpm, inView(state, kRpm));
    show(Altimeter, inView(state, kAltimeter));
    show(Hsi, inView(state, kHsi));
    show(LeftTemperature, inView(state, kLeftTemperature));
    show(RightTemperature, inView(state, kRightTemperature));
    show(FuelLow, inView(state, kFuelLow));
    show(FuelHigh, inView(state, kFuelHigh));
    show(LeadingEdge, inView(state, kLeadingEdge));

    // A counter asked for forgets its text (the Mach number's on its dial does not).
    show(Decoys, inView(state, kDecoysText));
    show(Range, inView(state, kRangeText));
    instruments.decoysLength = 0;
    instruments.rangeLength = 0;
}

void chooseMirrors(const OverlayState& state, const sim::World& world, InstrumentState& instruments)
{
    for (size_t i = 0; i < instruments.mirrors.size(); ++i)
    {
        MirrorChoice& choice = instruments.mirrors[i];

        choice = MirrorChoice{};

        const std::optional<data::MirrorFile>& file = world.game.mirrors[i];

        if (!world.mirrors || !file)
        {
            continue;
        }

        const data::MirrorHead& head = file->head;

        choice.x = head.x;
        choice.y = head.y;
        choice.width = head.width;
        choice.height = head.height;
        choice.shown = inView(state, head.x, head.y, 0, 0, head.width, head.height);

        // Mirror_syncCamera: the view camera's as it is now.
        const sim::TimeOfDayState& t = world.timeOfDay.state;

        choice.cameraFlags = t.cameraFlags;
        choice.sunDirection = t.sunDirection;
        choice.sunLight = t.sunLight;
        choice.ambient = t.ambient;
    }
}

void showMirrorsIn(const OverlayState& state, InstrumentState& instruments)
{
    for (MirrorChoice& choice : instruments.mirrors)
    {
        choice.shown = choice.width > 0 && choice.height > 0 &&
                       inView(state, choice.x, choice.y, 0, 0, choice.width, choice.height);
    }
}

void drawInstruments(OverlayList& list, const OverlayData& data, std::span<const uint8_t> tape,
                     const InstrumentInputs& in, bool lookAway, const core::fixed::TrigTables& trig, SlipBalls balls,
                     InstrumentState& instruments)
{
    InstrumentDraw(list, data, tape, in, trig, balls, instruments).draw(lookAway);
}

int32_t nextClimbSlip(int32_t place, int32_t slip)
{
    return add(place, sar(sub(within(slip, kMostSlip), place), 4));
}

int32_t nextAttitudeSlip(int32_t place, int32_t slip)
{
    const int32_t wanted = within(slip, kMostSlip);
    const int32_t part = sar(sub(wanted, place), 4);

    return part == -1 ? wanted : add(place, part);
}

} // namespace reborn::scene
