// The HUD's parts of the master modes with the fire control (.claude/docs/scene.md "The HUD"): each mode's own symbols
// and its set of elements, the range scale with the target's and the launch's marks, the target's data, the weapon.
#include "core/X86.h"
#include "scene/HudDraw.h"

namespace reborn::scene::hud
{

using core::fixed::divShift14Wide;
using core::fixed::mulShift14;
using core::x86::add;
using core::x86::mul;
using core::x86::neg;
using core::x86::sar;
using core::x86::sub;

namespace
{
// The elements every mode with an aim mark shows.
constexpr uint32_t kElementsAim =
    kElementWeapon | kElementPitchLine | kElementAircraft | kElementFixedLines | kElementBoresight;

constexpr int16_t kPointEdge = 500; // the ground radar's point is shown within this angle
constexpr int16_t kScaleEnd = 0x4000;

// The range scale's lengths: the distance >> 8 at its end and its km.
struct ScaleLength
{
    int16_t full;
    int16_t km;
};
constexpr ScaleLength kScaleLengths[] = {{0x271, 5}, {0x4E2, 10}, {0xC35, 25}, {0x186A, 50}, {0x30D4, 100}};
constexpr ScaleLength kScaleLongest{0x493E, 150};
constexpr ScaleLength kScaleLaunchBlink{0x186A, 50};

int16_t short16(int32_t v)
{
    return static_cast<int16_t>(v);
}

// |v| of a 16-bit value, read back as 16 bits (-32768 stays).
int16_t magnitude16(int16_t v)
{
    return short16(v < 0 ? neg(int32_t{v}) : int32_t{v});
}

int16_t within(int16_t v, int16_t most)
{
    return v < -most ? static_cast<int16_t>(-most) : v >= most ? most : v;
}

// A value on a scale of `full`: 0x4000 at its end.
int16_t onScale(int32_t value, int32_t full)
{
    return short16(core::fixed::divShift14Wide(value, full).value);
}
} // namespace

void HudDraw::masterMode()
{
    switch (in_.masterMode)
    {
    case kHudModeNavigation:
        navigation();
        break;
    case kHudModeGround:
        ground();
        break;
    default:
        break;
    }
}

void HudDraw::ground()
{
    elements_ = kElementRangeScale | kElementsAim;
    glyph(data::kHudGlyphGroundAim, short16(toPixelsX(fire_.mark.azimuth)),
          neg(int32_t{short16(toPixelsY(fire_.mark.elevation))}));
    if (!fire_.radarSearching)
    {
        return;
    }
    // The ground radar's point, crossed at the edge when it lies beyond.
    int16_t across = fire_.point.azimuth;
    int16_t down = neg(fire_.point.elevation);
    data::HudGlyph mark = data::kHudGlyphGroundPoint;
    if (magnitude16(across) > kPointEdge || magnitude16(down) > kPointEdge)
    {
        mark = data::kHudGlyphGroundPointOff;
        across = within(across, kPointEdge);
        down = within(down, kPointEdge);
    }
    glyph(mark, toPixelsX(across), toPixelsY(down));
}

void HudDraw::rangeMark(uint16_t mark, int16_t value, int16_t full)
{
    scaleMark(head_.rangeScaleLayout, mark, head_.rangeScale.x, head_.rangeScale.y, onScale(value, full));
}

void HudDraw::rangeScale()
{
    if ((elements_ & kElementRangeScale) == 0)
    {
        return;
    }
    glyph(head_.rangeScaleLayout.glyph, head_.rangeScale.x, head_.rangeScale.y);
    int16_t km = scaleKm_;
    if (km == 0)
    {
        ScaleLength length = kScaleLaunchBlink;
        if ((in_.hudSymbols & kHudLaunchBlink) == 0)
        {
            const int16_t distance = short16(sar(fire_.distance, 8));
            length = kScaleLongest;
            for (const ScaleLength& candidate : kScaleLengths)
            {
                if (distance <= candidate.full)
                {
                    length = candidate;
                    break;
                }
            }
            rangeMark(head_.rangeMarkGlyph, distance, length.full);
        }
        km = length.km;
        // The weapon's zone. A least range beyond the scale is shown at its end, a most range beyond it not at all
        // (the original's slip: it meant the same for both).
        const uint16_t launchMark = head_.glyphs[data::kHudGlyphLaunchMark];
        if (fire_.minRange > length.full)
        {
            scaleMark(head_.rangeScaleLayout, launchMark, head_.rangeScale.x, head_.rangeScale.y, kScaleEnd);
        }
        else if (fire_.minRange > 0)
        {
            rangeMark(launchMark, fire_.minRange, length.full);
        }
        if (fire_.maxRange > 0 && fire_.maxRange <= length.full)
        {
            rangeMark(launchMark, fire_.maxRange, length.full);
        }
    }
    char buffer[OverlayItem::kMaxText];
    const size_t n = format(buffer, data::kHudFormatRangeScale, {int32_t{km}});
    text(head_.rangeLabel, buffer, n);
}

void HudDraw::aspectArrow()
{
    // From its place along the target's aspect, the screen's aspect on its height; its head's two lines back.
    const int32_t length = head_.aspectArrowLength;
    int16_t dx = short16(mulShift14(core::fixed::sine(trig_, fire_.aspect), length));
    int16_t dy = short16(mulShift14(core::fixed::cosine(trig_, fire_.aspect), length));
    dy = short16(mulDivInt(dy, data_.screenAspect[1], data_.screenAspect[0]));
    const int16_t x = add(head_.aspectArrow.x, dx);
    const int16_t y = add(head_.aspectArrow.y, dy);
    dx = static_cast<int16_t>(dx >> 2);
    dy = static_cast<int16_t>(dy >> 2);
    list_.line(head_.aspectArrow.x, head_.aspectArrow.y, x, y);
    list_.line(x, y, x - dx - (dy >> 1), y - dy + (dx >> 1));
    list_.line(x, y, x - dx + (dy >> 1), y - dy - (dx >> 1));
}

void HudDraw::targetData()
{
    if ((in_.hudSymbols & kHudLaunchBlink) != 0)
    {
        return;
    }
    if ((elements_ & kElementAspect) != 0)
    {
        aspectArrow();
    }
    char buffer[OverlayItem::kMaxText];
    if ((elements_ & kElementTargetData) != 0)
    {
        const int16_t speed = short16(divide(mul(fire_.targetSpeed, 9), 5));
        size_t n = format(buffer, data::kHudFormatTargetSpeed, {sub(int32_t{speed}, remainder(speed, 10))});
        text(head_.targetSpeed, buffer, n);
        n = format(buffer, data::kHudFormatTargetAltitude, {divide(fire_.targetHeight, 0x140)});
        text(head_.targetAltitude, buffer, n);
    }
    if ((elements_ & kElementFlightTime) != 0 || (in_.hudSymbols & kHudRangeReadout) != 0)
    {
        const int16_t time = fire_.flightTime;
        const size_t n = format(buffer, data::kHudFormatFlightTime, {int32_t{time} >> 4, ((time & 0xF) * 10) >> 4});
        text(head_.range, buffer, n);
    }
}

void HudDraw::weapon()
{
    if ((elements_ & kElementWeapon) == 0 || fire_.selectedStations == 0)
    {
        return;
    }
    char buffer[OverlayItem::kMaxText];
    if (fire_.gun)
    {
        const size_t n = format(buffer, data::kHudFormatGunRounds, {int32_t{fire_.rounds}});
        text(head_.weapon, buffer, n);
        return;
    }
    if (fire_.station == 0)
    {
        return;
    }
    constexpr int16_t kLabelLeft = 12; // the text begins this far left of the weapon's place
    const int16_t x = sub(head_.weapon.x, kLabelLeft);
    const int16_t y = head_.weapon.y;
    const size_t n = format(buffer, data::kHudFormatStationRounds, {int32_t{fire_.rounds}, fire_.labelText()});
    list_.text(x, y, buffer, static_cast<int32_t>(n));
    if (fire_.ripple)
    {
        // A frame round the text.
        const int32_t left = x - 2;
        const int32_t top = y - 2;
        const int32_t right = x + static_cast<int32_t>(n) * 8 + 2;
        const int32_t bottom = y + 9;
        list_.line(left, top, right, top);
        list_.line(left, top, left, bottom);
        list_.line(right, bottom, left, bottom);
        list_.line(right, bottom, right, top);
    }
}

} // namespace reborn::scene::hud
