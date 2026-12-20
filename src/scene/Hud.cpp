#include "scene/Hud.h"

#include "core/X86.h"
#include "scene/OverlayData.h"
#include "scene/TextFormat.h"
#include "scene/Views.h"

namespace reborn::scene
{

namespace
{
using core::x86::add;
using core::x86::idiv;
using core::x86::mul;
using core::x86::neg;
using core::x86::sar;
using core::x86::sub;

// The HUD's elements (the original's set by the master mode; the caret's bit is set by no mode, so never drawn).
enum HudElement : uint32_t
{
    kElementRangeScale = 0x8,
    kElementCaret = 0x20,
    kElementPitchLine = 0x200,
    kElementAircraft = 0x400,
    kElementFixedLines = 0x800,
    kElementBoresight = 0x1000,
    kElementDistance = 0x4000,
};

// The HUD's letters among the formats (kHudFormat*'s neighbours, 4 bytes apart).
enum HudLetter : uint8_t
{
    kLetterSensor = 8,
    kLetterRadarSearch = 9,
    kLetterEosSearch = 10,
    kLetterS = 11,
    kLetterLaunch = 12,
    kLetterLaunchBlink = 13,
    kLetterBreakAway = 14,
    kFormatFlightTime = 20,
};

constexpr int32_t kAngleUnit = 0x472;    // the angle the HUD's scale gives its pixels for (6.25 degrees)
constexpr int32_t kCrossAngle = 0x16C;   // the cross near the ground, and the landing cross's reach
constexpr int32_t kLeastPressure = 0x1E; // the least speed in the air: that of this dynamic pressure

// a * b / c: the product's low 32 bits divided (the original's MulDivInt and its inline sums).
int32_t mulDivInt(int32_t a, int32_t b, int32_t c)
{
    return idiv(static_cast<int64_t>(mul(a, b)), c).quotient;
}

// a / b (cdq, idiv: truncated toward 0).
int32_t divide(int32_t a, int32_t b)
{
    return idiv(static_cast<int64_t>(a), b).quotient;
}

int32_t remainder(int32_t a, int32_t b)
{
    return idiv(static_cast<int64_t>(a), b).remainder;
}

void glyphAt(OverlayList& list, const OverlayData& data, uint16_t offset, int32_t x, int32_t y)
{
    const std::span<uint8_t> bytes = data.glyph(offset);
    if (!bytes.empty())
    {
        list.symbol(bytes, x, y);
    }
}

class HudDraw
{
public:
    HudDraw(OverlayList& list, const OverlayData& data, const HudInputs& in, const core::fixed::TrigTables& trig)
        : list_(list), data_(data), in_(in), trig_(trig), head_(data.hud.head())
    {
    }

    void draw();

private:
    int32_t toPixelsX(int32_t angle) const
    {
        return mulDivInt(angle, data_.tables.hudAngleScaleX, kAngleUnit);
    }
    int32_t toPixelsY(int32_t angle) const
    {
        return mulDivInt(angle, data_.tables.hudAngleScaleY, kAngleUnit);
    }
    void glyph(uint16_t offset, int32_t x, int32_t y)
    {
        const std::span<uint8_t> bytes = data_.glyph(offset);
        if (!bytes.empty())
        {
            list_.symbol(bytes, x, y);
        }
    }
    void text(const data::HudPlace& place, std::span<const char> chars, size_t count)
    {
        list_.text(place.x, place.y, chars, static_cast<int32_t>(count));
    }
    void letter(uint8_t which, int32_t x, int32_t y, int32_t count)
    {
        const data::OverlayText& t = data_.tables.hudFormats[which];
        list_.text(x, y, std::span<const char>(t.bytes.data(), t.bytes.size()), count);
    }
    size_t format(std::span<char> out, uint8_t which, std::initializer_list<FormatArg> args)
    {
        return formatText(out, data_.tables.hudFormats[which].view(),
                          std::span<const FormatArg>(args.begin(), args.size()));
    }
    void scaleMark(const data::HudScaleRecord& scale, uint16_t mark, int32_t x, int32_t y, int32_t value);

    void navigation();
    void groundCross();
    void speedAndAltitude();
    void tapeAndFixed();
    void letters();
    void pitchLine();
    void flightTime();
    void distanceAndName();

    OverlayList& list_;
    const OverlayData& data_;
    const HudInputs& in_;
    const core::fixed::TrigTables& trig_;
    const data::HudLayoutRecord& head_;
    uint32_t elements_ = 0;
    std::span<const char> modeName_;
};

void HudDraw::draw()
{
    if (!data_.loaded || (in_.failures & kHudFailure) != 0)
    {
        return;
    }
    // The view box: the centre moved to the HUD's, the clip set to its box and narrowed to the clip as it was.
    const OverlayState saved = list_.state();
    const int16_t cx = add(saved.centreX, kHudCentreX);
    const int16_t cy = add(saved.centreY, kHudCentreY);
    list_.setCentre(cx, cy);
    OverlayClip box{add(kHudBoxLeft, cx), add(kHudBoxTop, cy), add(kHudBoxRight, cx), add(kHudBoxBottom, cy)};
    box.x1 = saved.clip.x1 > box.x1 ? saved.clip.x1 : box.x1;
    box.y1 = saved.clip.y1 > box.y1 ? saved.clip.y1 : box.y1;
    box.x2 = saved.clip.x2 < box.x2 ? saved.clip.x2 : box.x2;
    box.y2 = saved.clip.y2 < box.y2 ? saved.clip.y2 : box.y2;
    list_.setClip(box);
    list_.setBitmapMode(0);
    list_.setColour(data_.tables.hudColour);
    // The record of what is drawn (the modern renderer draws the world-bound parts again from it).
    list_.hud().drawn = true;
    list_.hud().inputs = in_;
    list_.hud().centreX = cx;
    list_.hud().centreY = cy;
    list_.setPart(OverlayPart::Hud);

    const size_t master = in_.masterMode >= 0 && static_cast<size_t>(in_.masterMode) < data::kMasterModes
                              ? static_cast<size_t>(in_.masterMode)
                              : 0;
    modeName_ = data_.tables.masterModeNames[master];
    if (in_.masterMode == 0)
    {
        navigation();
    }
    groundCross();
    speedAndAltitude();
    tapeAndFixed();
    letters();
    pitchLine();
    flightTime();
    distanceAndName();

    list_.setCentre(saved.centreX, saved.centreY);
    list_.setClip(saved.clip);
    list_.setPart(saved.part);
}

void HudDraw::scaleMark(const data::HudScaleRecord& scale, uint16_t mark, int32_t x, int32_t y, int32_t value)
{
    int32_t v = sub(value, int32_t{scale.minimum});
    const int32_t range = sub(int32_t{scale.maximum}, int32_t{scale.minimum});
    if (v < 0)
    {
        v = 0;
    }
    else if (range < v)
    {
        v = range;
    }
    glyph(mark, x, add(y, mulDivInt(v, scale.length, range)));
}

void HudDraw::navigation()
{
    const size_t mode =
        in_.navMode >= 0 && static_cast<size_t>(in_.navMode) < data::kNavModes ? static_cast<size_t>(in_.navMode) : 0;
    modeName_ = data_.tables.navModeNames[mode];
    if (in_.navMode == kNavLanding)
    {
        const data::HudScaleRecord& scale = head_.landingScaleLayout;
        glyph(scale.glyph, head_.landingScale.x, head_.landingScale.y);
        scaleMark(scale, head_.landingMarkGlyph, head_.landingScale.x, head_.landingScale.y, in_.sinkRate);
    }
    elements_ = kElementAircraft | kElementFixedLines | kElementBoresight;
    if (in_.navMode != kNavNone)
    {
        elements_ |= kElementDistance;
    }
    const int16_t x = static_cast<int16_t>(sar(toPixelsX(in_.directorBank), 4));
    const int16_t y = static_cast<int16_t>(sar(toPixelsY(in_.directorPitch), 4));
    if ((in_.hudSymbols & kHudWaypoint) != 0)
    {
        list_.beginHudPart(OverlayPart::HudWaypoint);
        glyph(head_.glyphs[data::kHudGlyphCircle], x, neg(int32_t{y}));
        list_.setPart(OverlayPart::Hud);
    }
    if ((in_.hudSymbols & kHudRouteData) != 0)
    {
        char buffer[OverlayItem::kMaxText];
        const int16_t speed = static_cast<int16_t>(divide(add(mul(in_.wantedSpeed, 9), 0x2D), 5));
        size_t n = format(buffer, data::kHudFormatRouteSpeed, {sub(int32_t{speed}, remainder(speed, 10))});
        text(head_.targetSpeed, buffer, n);
        const int16_t altitude = in_.wantedAltitude;
        n = format(buffer, data::kHudFormatRouteAltitude, {sub(int32_t{altitude}, remainder(altitude, 10))});
        text(head_.targetAltitude, buffer, n);
    }
    if (in_.landingPhase != 2)
    {
        elements_ |= kElementPitchLine;
        return;
    }
    // The landing cross: the localizer and the glide path, each within +-kCrossAngle.
    const auto clamp = [](int32_t v) { return v < -kCrossAngle ? -kCrossAngle : v >= kCrossAngle ? kCrossAngle : v; };
    const int16_t lx = static_cast<int16_t>(mulDivInt(data_.tables.hudAngleScaleX, clamp(in_.localizer), kAngleUnit));
    const int16_t ly = static_cast<int16_t>(mulDivInt(data_.tables.hudAngleScaleY, clamp(in_.glidePath), kAngleUnit));
    int16_t across = static_cast<int16_t>(divide(int32_t{data_.tables.hudAngleScaleX} << 3, 0x19));
    int16_t up = static_cast<int16_t>(divide(int32_t{data_.tables.hudAngleScaleY} << 3, 0x19));
    list_.line(lx, -up, lx, up);
    list_.line(across, ly, -across, ly);
    across = static_cast<int16_t>(across >> 1);
    for (int16_t i = -2; i < 3; ++i)
    {
        list_.line(across * i, ly + 3, across * i, ly - 3);
    }
    up = static_cast<int16_t>(up >> 1);
    for (int16_t i = -2; i < 3; ++i)
    {
        list_.line(lx + 3, up * i, lx - 3, up * i);
    }
}

void HudDraw::groundCross()
{
    if ((in_.cockpitFlags & kHudNearGround) == 0)
    {
        return;
    }
    const int16_t x = static_cast<int16_t>(mulDivInt(data_.tables.hudAngleScaleX, kCrossAngle, kAngleUnit));
    const int16_t y = static_cast<int16_t>(mulDivInt(data_.tables.hudAngleScaleY, kCrossAngle, kAngleUnit));
    list_.line(-x, -y, x, y);
    list_.line(-x, y, x, -y);
}

void HudDraw::speedAndAltitude()
{
    char buffer[OverlayItem::kMaxText];
    int16_t speed = static_cast<int16_t>(in_.speed);
    if (!in_.onWheels)
    {
        // The speed of the least dynamic pressure at the air's density.
        const int32_t pressure = divide(kLeastPressure << 18, in_.airDensity);
        const int16_t least = static_cast<int16_t>(core::fixed::squareRoot(static_cast<uint32_t>(pressure)));
        if (speed <= least)
        {
            speed = least;
        }
    }
    list_.setFont(OverlayFont::Font8x16, data_.font8x16);
    speed = static_cast<int16_t>(divide(mul(int32_t{speed}, 9), 5));
    speed = static_cast<int16_t>(sub(int32_t{speed}, remainder(speed, 10)));
    size_t n = format(buffer, data::kHudFormatSpeed, {int32_t{speed}});
    text(head_.speed, buffer, n);
    if (in_.heightAboveGround < 600)
    {
        int32_t height = sub(in_.heightAboveGround, sar(in_.contactHeight, 5));
        if (height <= 0)
        {
            height = 0;
        }
        n = format(buffer, data::kHudFormatHeight, {int32_t{static_cast<int16_t>(height)}});
    }
    else
    {
        const int16_t altitude = static_cast<int16_t>(in_.smoothedAltitude);
        n = format(buffer, data::kHudFormatAltitude, {sub(int32_t{altitude}, remainder(altitude, 10))});
    }
    text(head_.altitude, buffer, n);
}

void HudDraw::tapeAndFixed()
{
    list_.setFont(OverlayFont::Font8x8, data_.font8x8);
    list_.beginHudPart(OverlayPart::HudTape);
    drawTape(list_, data_, head_.headingTape, head_.headingTapeLayout, in_.heading);
    list_.setPart(OverlayPart::Hud);
    if ((elements_ & kElementBoresight) != 0)
    {
        glyph(head_.glyphs[data::kHudGlyphBoresight], 0, 0);
    }
    if ((elements_ & kElementFixedLines) != 0)
    {
        glyph(head_.glyphs[data::kHudGlyphFixedLines], 0, 0);
    }
    if ((elements_ & kElementAircraft) != 0)
    {
        // The aircraft symbol: its points turned by the bank, a thick line from each point to the next.
        list_.beginHudPart(OverlayPart::HudAircraft);
        const data::HudShapeHead shape = data_.hud.aircraftSymbolHead();
        constexpr int32_t kMaxPoints = 64;
        std::array<int16_t, 2 * kMaxPoints> points{};
        std::array<int16_t, 2 * kMaxPoints> turned{};
        const int32_t count = shape.count < kMaxPoints ? shape.count : kMaxPoints;
        for (int32_t i = 0; i < count; ++i)
        {
            const data::HudPlace p = data_.hud.aircraftSymbolPoint(i);
            points[static_cast<size_t>(2 * i)] = p.x;
            points[static_cast<size_t>(2 * i + 1)] = p.y;
        }
        rotatePoints(turned, points, count, in_.bank, data_.screenAspect[0], data_.screenAspect[1], trig_);
        if (count > 0)
        {
            size_t at = 0;
            for (uint32_t lines = static_cast<uint32_t>(count + 1) >> 1; lines != 0; --lines)
            {
                list_.thickLine(turned[at], turned[at + 1], turned[at + 2], turned[at + 3], shape.width);
                at += 4;
            }
        }
        list_.setPart(OverlayPart::Hud);
    }
}

void HudDraw::letters()
{
    list_.setFont(OverlayFont::Font8x16, data_.font8x16);
    const int32_t sensor = in_.sensorOn ? (in_.lockHeld ? 2 : 1) : 0;
    if (sensor != 0 && ((sensor & 1) != 0 || (in_.simClock & 4) != 0))
    {
        letter(kLetterSensor, -0x72, -0x1E, 1);
    }
    if (in_.radarSearching)
    {
        letter(kLetterRadarSearch, -0x72, -4, 1);
    }
    else if (in_.eosSearching)
    {
        letter(kLetterEosSearch, -0x72, -4, 1);
    }
    if ((in_.hudSymbols & kHudLetterS) != 0)
    {
        letter(kLetterS, -0x72, 0x16, 1);
    }
    if ((in_.hudSymbols & kHudLaunchBlink) != 0)
    {
        if (!in_.searchBlocked && in_.canFire && (in_.simClock & 4) != 0)
        {
            letter(kLetterLaunchBlink, -8, 0x34, 2);
        }
    }
    else
    {
        if ((in_.hudSymbols & kHudLaunch) != 0)
        {
            letter(kLetterLaunch, -8, 0x34, 2);
        }
        if ((in_.hudSymbols & kHudBreakAway) != 0)
        {
            letter(kLetterBreakAway, -0xC, 0x44, 3);
        }
    }
}

void HudDraw::pitchLine()
{
    list_.setFont(OverlayFont::Font8x8, data_.font8x8);
    if ((elements_ & kElementPitchLine) == 0 || head_.glyphs[data::kHudGlyphPitchNumber] != 0)
    {
        // (A pitch glyph in the layout draws a clipped line and the glyph instead: hsu27hud.dat has none.)
        return;
    }
    list_.beginHudPart(OverlayPart::HudPitch);
    const data::HudPitchLineRecord& line = head_.pitchLine;
    const int16_t pitch = static_cast<int16_t>(static_cast<int16_t>(in_.pitch) >> 5);
    const int16_t y = static_cast<int16_t>(sar(mul(int32_t{line.scale}, int32_t{pitch}), 7));
    list_.line(line.left, y, line.right, y);
    const int16_t magnitude = pitch < 0 ? neg(pitch) : pitch;
    char buffer[OverlayItem::kMaxText];
    const size_t n = format(buffer, data::kHudFormatPitch, {sar(mul(int32_t{magnitude}, 0x5A), 7)});
    list_.text(line.labelX, add(int32_t{line.labelY}, int32_t{y}), buffer, static_cast<int32_t>(n));
    list_.setPart(OverlayPart::Hud);
}

void HudDraw::flightTime()
{
    if ((in_.hudSymbols & kHudLaunchBlink) != 0 || (in_.hudSymbols & kHudRangeReadout) == 0)
    {
        return;
    }
    char buffer[OverlayItem::kMaxText];
    const int16_t time = in_.flightTime;
    const size_t n = format(buffer, kFormatFlightTime, {int32_t{time} >> 4, ((time & 0xF) * 10) >> 4});
    text(head_.range, buffer, n);
}

void HudDraw::distanceAndName()
{
    if ((elements_ & kElementDistance) != 0)
    {
        char buffer[OverlayItem::kMaxText];
        const int16_t tenths = static_cast<int16_t>(divide(in_.waypointDistance, 0xC80));
        const size_t n =
            format(buffer, data::kHudFormatWaypointDistance, {int32_t{tenths} / 10, remainder(tenths, 10)});
        text(head_.waypointDistance, buffer, n);
    }
    list_.text(head_.modeName.x, head_.modeName.y, modeName_, static_cast<int32_t>(data::kModeNameBytes));
}
} // namespace

void drawTape(OverlayList& list, const OverlayData& data, const data::HudPlace& place, const data::HudTapeRecord& tape,
              int32_t value)
{
    const OverlayState saved = list.state();
    list.setCentre(add(saved.centreX, place.x), add(saved.centreY, place.y));
    if (list.narrowClip(tape.clipLeft, tape.clipTop, tape.clipRight, tape.clipBottom))
    {
        if (tape.frameGlyph != 0)
        {
            glyphAt(list, data, tape.frameGlyph, 0, 0);
        }
        int32_t v = value;
        if (tape.unit != 0)
        {
            v = mulDivInt(v, tape.scale, tape.unit);
        }
        if (v < tape.minimum)
        {
            v = tape.minimum;
        }
        else if (v > tape.maximum)
        {
            v = tape.maximum;
        }
        const int32_t part = remainder(v, tape.labelStep);
        v = sub(v, part);
        int32_t offset = neg(mulDivInt(part, tape.labelSpacing, tape.labelStep));
        if (tape.ticksGlyph != 0)
        {
            glyphAt(list, data, tape.ticksGlyph, offset, 0);
        }
        // The heading tape's labels: the original puts its label's routine into the layout as it loads it.
        char buffer[OverlayItem::kMaxText];
        const std::string_view labelFormat = data.tables.hudFormats[data::kHudFormatHeadingLabel].view();
        offset = add(offset, int32_t{tape.labelX});
        const int32_t nextValue = add(int32_t{tape.labelStep}, v);
        const int32_t nextOffset = add(int32_t{tape.labelSpacing}, offset);
        for (int32_t n = tape.labelsLeft + 1; n > 0; --n)
        {
            const size_t length = headingLabel(buffer, labelFormat, v);
            list.text(offset, tape.labelY, buffer, static_cast<int32_t>(length));
            v = sub(v, int32_t{tape.labelStep});
            if (v < tape.minimum)
            {
                break;
            }
            offset = sub(offset, int32_t{tape.labelSpacing});
        }
        v = nextValue;
        offset = nextOffset;
        for (int32_t n = tape.labelsRight; n > 0; --n)
        {
            const size_t length = headingLabel(buffer, labelFormat, v);
            list.text(offset, tape.labelY, buffer, static_cast<int32_t>(length));
            v = add(v, int32_t{tape.labelStep});
            if (v > tape.maximum)
            {
                break;
            }
            offset = add(offset, int32_t{tape.labelSpacing});
        }
    }
    list.setClip(saved.clip);
    list.setCentre(saved.centreX, saved.centreY);
}

void drawHud(OverlayList& list, const OverlayData& data, const HudInputs& in, const core::fixed::TrigTables& trig)
{
    HudDraw(list, data, in, trig).draw();
}

bool hudInView(int16_t centreX, int16_t centreY, const OverlayClip& clip)
{
    const int32_t left = static_cast<int16_t>(add(kHudCentreX, centreX));
    if (clip.x2 < kHudBoxLeft + left || kHudBoxRight + left < clip.x1)
    {
        return false;
    }
    const int32_t top = static_cast<int16_t>(add(kHudCentreY, centreY));
    return !(clip.y2 < kHudBoxTop + top || kHudBoxBottom + top < clip.y1);
}

void rotatePoints(std::span<int16_t> out, std::span<const int16_t> in, int32_t count, int32_t angle, int16_t aspectA,
                  int16_t aspectB, const core::fixed::TrigTables& trig)
{
    // |angle| as the original's cdq, xor, sub: the most negative angle stays negative and is turned.
    const int32_t sign = sar(angle, 31);
    if (sub(static_cast<int32_t>(static_cast<uint32_t>(angle) ^ static_cast<uint32_t>(sign)), sign) < 0x2D)
    {
        const size_t words = 2 * static_cast<size_t>(static_cast<uint32_t>(count) & 0x3FFFFFFFu);
        for (size_t i = 0; i < words && i < out.size() && i < in.size(); ++i)
        {
            out[i] = in[i];
        }
        return;
    }
    const int32_t c = core::fixed::cosine(trig, angle);
    const int32_t s = core::fixed::sine(trig, angle);
    const int32_t sinA = divide(mul(s, int32_t{aspectA}), aspectB);
    const int32_t sinB = divide(mul(s, int32_t{aspectB}), aspectA);
    size_t at = 0;
    for (; count > 0 && at + 1 < out.size() && at + 1 < in.size(); --count, at += 2)
    {
        const int32_t x = in[at];
        const int32_t y = in[at + 1];
        out[at] = sub(static_cast<int16_t>(sar(mul(x, c), 14)), static_cast<int16_t>(sar(mul(y, sinA), 14)));
        out[at + 1] = add(static_cast<int16_t>(sar(mul(x, sinB), 14)), static_cast<int16_t>(sar(mul(y, c), 14)));
    }
}

namespace
{
constexpr float kTurn = 16384.0f; // a 14-bit angle's turn
constexpr float kPi = 3.14159265358979f;

// The sine and the cosine of a 14-bit angle in floats (the series after the angle is brought within an eighth of a
// turn; no <cmath> in the portable code).
void sineCosine(float angle, float& sine, float& cosine)
{
    // Within a turn, then the quadrant.
    float a = angle / kTurn;
    const float whole = static_cast<float>(static_cast<int32_t>(a < 0.0f ? a - 1.0f : a));
    a -= whole; // 0 .. 1
    const int32_t quadrant = static_cast<int32_t>(a * 4.0f) & 3;
    const float x = (a * 4.0f - static_cast<float>(static_cast<int32_t>(a * 4.0f))) * (kPi / 2.0f); // 0 .. pi/2
    const float x2 = x * x;
    float s = x;
    float c = 1.0f;
    float sTerm = x;
    float cTerm = 1.0f;
    for (int32_t n = 1; n < 8; ++n)
    {
        sTerm *= -x2 / static_cast<float>((2 * n) * (2 * n + 1));
        cTerm *= -x2 / static_cast<float>((2 * n - 1) * (2 * n));
        s += sTerm;
        c += cTerm;
    }
    switch (quadrant)
    {
    case 0:
        sine = s;
        cosine = c;
        break;
    case 1:
        sine = c;
        cosine = -s;
        break;
    case 2:
        sine = -s;
        cosine = -c;
        break;
    default:
        sine = -c;
        cosine = s;
        break;
    }
}

// The value's whole label steps (truncated toward 0, as the original's remainder leaves its part).
int32_t truncated(float v)
{
    if (!(v > -2.0e9f) || !(v < 2.0e9f))
    {
        return 0;
    }
    return static_cast<int32_t>(v);
}

void tapeAt(OverlayList& list, const OverlayData& data, const data::HudPlace& place, const data::HudTapeRecord& tape,
            float value)
{
    const OverlayState saved = list.state();
    list.setCentre(add(saved.centreX, place.x), add(saved.centreY, place.y));
    if (list.narrowClip(tape.clipLeft, tape.clipTop, tape.clipRight, tape.clipBottom) && tape.labelStep != 0)
    {
        if (tape.frameGlyph != 0)
        {
            const std::span<uint8_t> frame = data.glyph(tape.frameGlyph);
            if (!frame.empty())
            {
                list.symbol(frame, 0, 0);
            }
        }
        float v = value;
        if (tape.unit != 0)
        {
            v = v * static_cast<float>(tape.scale) / static_cast<float>(tape.unit);
        }
        if (v < static_cast<float>(tape.minimum))
        {
            v = static_cast<float>(tape.minimum);
        }
        else if (v > static_cast<float>(tape.maximum))
        {
            v = static_cast<float>(tape.maximum);
        }
        const int32_t step = tape.labelStep;
        int32_t base = truncated(v / static_cast<float>(step)) * step;
        const float part = v - static_cast<float>(base);
        float offset = -part * static_cast<float>(tape.labelSpacing) / static_cast<float>(step);
        if (tape.ticksGlyph != 0)
        {
            const std::span<uint8_t> ticks = data.glyph(tape.ticksGlyph);
            if (!ticks.empty())
            {
                list.symbolAt(ticks, offset, 0.0f);
            }
        }
        char buffer[OverlayItem::kMaxText];
        const std::string_view labelFormat = data.tables.hudFormats[data::kHudFormatHeadingLabel].view();
        offset += static_cast<float>(tape.labelX);
        const int32_t nextValue = base + step;
        const float nextOffset = offset + static_cast<float>(tape.labelSpacing);
        for (int32_t n = tape.labelsLeft + 1; n > 0; --n)
        {
            const size_t length = headingLabel(buffer, labelFormat, base);
            list.textAt(offset, static_cast<float>(tape.labelY), buffer, static_cast<int32_t>(length));
            base -= step;
            if (base < tape.minimum)
            {
                break;
            }
            offset -= static_cast<float>(tape.labelSpacing);
        }
        base = nextValue;
        offset = nextOffset;
        for (int32_t n = tape.labelsRight; n > 0; --n)
        {
            const size_t length = headingLabel(buffer, labelFormat, base);
            list.textAt(offset, static_cast<float>(tape.labelY), buffer, static_cast<int32_t>(length));
            base += step;
            if (base > tape.maximum)
            {
                break;
            }
            offset += static_cast<float>(tape.labelSpacing);
        }
    }
    list.setClip(saved.clip);
    list.setCentre(saved.centreX, saved.centreY);
}
} // namespace

HudAttitude hudAttitude(const HudInputs& in)
{
    HudAttitude a;
    a.heading = static_cast<float>(in.heading);
    a.pitch = static_cast<float>(in.pitch);
    a.bank = static_cast<float>(in.bank);
    a.directorBank = static_cast<float>(in.directorBank);
    a.directorPitch = static_cast<float>(in.directorPitch);
    return a;
}

void drawHudWorld(OverlayList& out, const OverlayData& data, const HudRecord& hud, const HudAttitude& attitude)
{
    if (!hud.drawn || !data.loaded)
    {
        return;
    }
    const data::HudLayoutRecord& head = data.hud.head();
    const OverlayState saved = out.state();
    const auto begin = [&](OverlayPart part)
    {
        const size_t index = static_cast<size_t>(part);
        if (!hud.parts[index])
        {
            return false;
        }
        out.state() = hud.state[index];
        return true;
    };

    if (begin(OverlayPart::HudWaypoint))
    {
        const std::span<uint8_t> circle = data.glyph(head.glyphs[data::kHudGlyphCircle]);
        if (!circle.empty())
        {
            const float x = attitude.directorBank * static_cast<float>(data.tables.hudAngleScaleX) /
                            static_cast<float>(kAngleUnit) / 16.0f;
            const float y = attitude.directorPitch * static_cast<float>(data.tables.hudAngleScaleY) /
                            static_cast<float>(kAngleUnit) / 16.0f;
            out.symbolAt(circle, x, -y);
        }
    }
    if (begin(OverlayPart::HudTape))
    {
        tapeAt(out, data, head.headingTape, head.headingTapeLayout, attitude.heading);
    }
    if (begin(OverlayPart::HudAircraft))
    {
        // The points turned by the bank with the screen's aspect, a line of the symbol's width per pair; the
        // original's second line a pixel down (or right when steeper) puts a line of width 2 half a pixel off.
        const data::HudShapeHead shape = data.hud.aircraftSymbolHead();
        constexpr int32_t kMaxPoints = 64;
        std::array<float, 2 * kMaxPoints + 4> turned{};
        const int32_t count = shape.count < kMaxPoints ? shape.count : kMaxPoints;
        float sine = 0.0f;
        float cosine = 1.0f;
        sineCosine(attitude.bank, sine, cosine);
        const float a = static_cast<float>(data.screenAspect[0]);
        const float b = static_cast<float>(data.screenAspect[1]);
        const float sinA = b != 0.0f ? sine * a / b : sine;
        const float sinB = a != 0.0f ? sine * b / a : sine;
        for (int32_t i = 0; i < count; ++i)
        {
            const data::HudPlace p = data.hud.aircraftSymbolPoint(i);
            const float x = static_cast<float>(p.x);
            const float y = static_cast<float>(p.y);
            turned[static_cast<size_t>(2 * i)] = x * cosine - y * sinA;
            turned[static_cast<size_t>(2 * i + 1)] = x * sinB + y * cosine;
        }
        const float width = shape.width >= 3 ? 3.0f : shape.width == 2 ? 2.0f : 1.0f;
        size_t at = 0;
        for (int32_t lines = (count + 1) >> 1; count > 0 && lines > 0; --lines, at += 4)
        {
            const float x1 = turned[at];
            const float y1 = turned[at + 1];
            const float x2 = turned[at + 2];
            const float y2 = turned[at + 3];
            const float dx = x2 > x1 ? x2 - x1 : x1 - x2;
            const float dy = y2 > y1 ? y2 - y1 : y1 - y2;
            const float shift = width == 2.0f ? 0.5f : 0.0f;
            const float ox = dy < dx ? 0.0f : shift;
            const float oy = dy < dx ? shift : 0.0f;
            out.lineAt(x1 + ox, y1 + oy, x2 + ox, y2 + oy, width);
        }
    }
    if (begin(OverlayPart::HudPitch))
    {
        // The line at the attitude's pitch; its number the step's.
        const data::HudPitchLineRecord& line = head.pitchLine;
        const float y = static_cast<float>(line.scale) * (attitude.pitch / 32.0f) / 128.0f;
        out.lineAt(static_cast<float>(line.left), y, static_cast<float>(line.right), y, 1.0f);
        const int16_t pitch = static_cast<int16_t>(static_cast<int16_t>(hud.inputs.pitch) >> 5);
        const int16_t magnitude = pitch < 0 ? neg(pitch) : pitch;
        char buffer[OverlayItem::kMaxText];
        const FormatArg args[] = {sar(mul(int32_t{magnitude}, 0x5A), 7)};
        const size_t n = formatText(buffer, data.tables.hudFormats[data::kHudFormatPitch].view(), args);
        out.textAt(static_cast<float>(line.labelX), static_cast<float>(line.labelY) + y, buffer,
                   static_cast<int32_t>(n));
    }
    out.state() = saved;
}

size_t headingLabel(std::span<char> out, std::string_view format, int32_t value)
{
    int32_t tens = divide(value, 100);
    while (tens < 0)
    {
        tens += 36;
    }
    while (tens > 36)
    {
        tens -= 36;
    }
    const FormatArg args[] = {tens};
    return formatText(out, format, args);
}

} // namespace reborn::scene
