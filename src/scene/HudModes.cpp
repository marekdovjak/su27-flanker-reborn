// The HUD's parts of the master modes with the fire control (.claude/docs/scene.md "The HUD"): each mode's own symbols
// and its set of elements, the range scale with the target's and the launch's marks, the target's data, the weapon;
// and the helmet's sight.
#include "core/X86.h"
#include "scene/HudDraw.h"
#include "scene/Views.h"

#include <array>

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

constexpr int16_t kPointEdge = 500; // the ground radar's point and the gun's target are shown within this angle
constexpr int16_t kScaleEnd = 0x4000;
constexpr int16_t kCloseCombatKm = 25; // the range scale's length in the close combat

// The funnel: six ranges in metres, a shell's speed over them (metres per second, for a time in 1/16 s), the
// acceleration of gravity << 11, the target's half width.
constexpr int32_t kFunnelRanges = 6;
constexpr int32_t kFunnelNearest = 200;
constexpr int32_t kFunnelStep = 100;
constexpr int32_t kShellSpeed = 0x6B8;
constexpr int32_t kGravity = 0x4E7A;
constexpr int32_t kTargetHalfWidth = 15;

// The gun's range ring: shown below this distance (1,400 m), its arc none to 200 m, whole 1,200 m further.
constexpr int32_t kGunMarkFarthest = 0xAF00;
constexpr int32_t kRingNearest = 200;
constexpr int32_t kRingLength = 0x4B0;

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
    // The search's own parts give way to the air-to-air sight with a target held or in the gun mode.
    const bool searching = sensor_ == Sensor::Off && !fire_.gunMode;

    switch (in_.masterMode)
    {
    case kHudModeNavigation:
        navigation();
        return;

    case kHudModeGround:
        ground();
        return;

    case kHudModeLongRange:
        if (searching)
        {
            longRange();
            return;
        }

        break;

    case kHudModeCloseCombat:
    case kHudModeHelmet:
        if (searching)
        {
            closeCombat();
            return;
        }

        break;

    case kHudModeBoresight:
        if (!fire_.gunMode)
        {
            boresight();
            return;
        }

        break;

    default:
        break;
    }

    airToAir();
}

void HudDraw::circleAt(int32_t x, int32_t up)
{
    glyph(data::kHudGlyphCircle, short16(x), neg(int32_t{short16(up)}));
}

void HudDraw::longRange()
{
    sensor_ = fire_.lockKey ? Sensor::LockKey : Sensor::Off;
    elements_ = kElementRangeScale | kElementWeapon;
    scaleKm_ = kScaleLongest.km;

    const int32_t count =
        fire_.contactCount < HudFireControl::kMaxContacts ? fire_.contactCount : HudFireControl::kMaxContacts;

    for (int32_t i = 0; i < count; ++i)
    {
        const HudContact& contact = fire_.contacts[static_cast<size_t>(i)];
        const int16_t x = short16(mulShift14(zoneScaleX(), contact.across));
        const int16_t range = onScale(contact.range, kScaleLongest.full);
        const auto mark = [&](data::HudGlyph which)
        { scaleMark(head_.rangeScaleLayout, head_.glyphs[which], x, head_.rangeScale.y, range); };

        mark(data::kHudGlyphBlip);

        if (i == fire_.currentContact)
        {
            mark(fire_.radarSearching ? data::kHudGlyphLockedFrame : data::kHudGlyphContactFrame);
        }
    }
}

void HudDraw::closeCombat()
{
    sensor_ = fire_.lockKey ? Sensor::LockKey : Sensor::Off;
    elements_ = kElementRangeScale | kElementsAim;
    scaleKm_ = kCloseCombatKm;

    if (fire_.readyStations != 0)
    {
        circleAt(toPixelsX(fire_.mark.azimuth), toPixelsY(fire_.mark.elevation));
    }
}

void HudDraw::boresight()
{
    elements_ = kElementsAim;

    if (!fire_.seekerAim)
    {
        return;
    }

    if (fire_.readyStations == 0)
    {
        glyph(data::kHudGlyphBigCircle, 0, 0);
    }
    else
    {
        circleAt(toPixelsX(fire_.mark.azimuth), toPixelsY(fire_.mark.elevation));
    }
}

void HudDraw::airToAir()
{
    if (sensor_ == Sensor::Off)
    {
        funnel();
    }
    else if (!fire_.gunMode)
    {
        lock();
    }
    else
    {
        gunLock();
    }
}

void HudDraw::funnel()
{
    elements_ = kElementWeapon | kElementPitchLine;

    // At each range where a shell fired now would pass, turning as we turn, and half a target's width either side.
    struct Station
    {
        int16_t right;
        int16_t left;
        int16_t y;
    };

    std::array<Station, kFunnelRanges> stations{};
    const int16_t side = short16(sub(mul(int32_t{in_.sideAccel}, 4), int32_t{in_.pathUpZ} >> 5));
    const int16_t lift = short16(sub(mul(int32_t{in_.liftAccel}, 4), int32_t{in_.flightUpY} >> 5));

    for (int32_t i = 0; i < kFunnelRanges; ++i)
    {
        const int32_t range = kFunnelNearest + i * kFunnelStep;
        const int16_t time = short16(divide(range << 4, kShellSpeed));
        const int16_t fall = short16(sar(mul(int32_t{time}, kGravity), 9));
        const int16_t across =
            short16(core::fixed::arctangent(trig_, neg(int32_t{short16(mulShift14(side, fall))}), in_.speed));
        const int16_t up = short16(core::fixed::arctangent(trig_, short16(mulShift14(lift, fall)), in_.speed));
        const int16_t half = short16(core::fixed::arctangent(trig_, kTargetHalfWidth, range));

        stations[static_cast<size_t>(i)] = {short16(toPixelsX(across + half)), short16(toPixelsX(across - half)),
                                            short16(toPixelsY(up))};
    }

    for (size_t i = 0; i + 1 < stations.size(); ++i)
    {
        const Station& a = stations[i];
        const Station& b = stations[i + 1];

        list_.line(a.right, a.y, b.right, b.y);
        list_.line(a.left, a.y, b.left, b.y);
    }
}

void HudDraw::lock()
{
    elements_ = kElementRangeScale | kElementWeapon | kElementPitchLine | kElementAircraft | kElementBoresight |
                kElementAspect | kElementTargetData;
    circleAt(mulShift14(zoneScaleX(), fire_.mark.azimuth), mulShift14(zoneScaleY(), fire_.mark.elevation));
    glyph(data::kHudGlyphBlip, short16(mulShift14(zoneScaleX(), fire_.zone.azimuth)),
          neg(int32_t{short16(mulShift14(zoneScaleY(), fire_.zone.elevation))}));
}

void HudDraw::gunLock()
{
    circleAt(toPixelsX(within(fire_.direction.azimuth, kPointEdge)),
             toPixelsY(within(fire_.direction.elevation, kPointEdge)));
    elements_ = kElementWeapon | kElementTargetData;

    if (fire_.distance >= kGunMarkFarthest)
    {
        elements_ |= kElementRangeScale | kElementFlightTime | kElementAspect;
        return;
    }

    const int16_t beyond = short16(sub(int32_t{short16(sar(fire_.distance, 5))}, kRingNearest));

    rangeRing(toPixelsX(fire_.gunMark.azimuth), toPixelsY(fire_.gunMark.elevation),
              beyond > 0 ? onScale(beyond, kRingLength) : int16_t{0});
}

void HudDraw::rangeRing(int32_t x, int32_t up, int16_t range)
{
    // The ring's arc grows with the range: one glyph of thirteen.
    constexpr int32_t kLast = static_cast<int32_t>(data::kRangeRings) - 1;
    int32_t index = mulShift14(range, static_cast<int32_t>(data::kRangeRings));

    index = index < 0 ? 0 : index > kLast ? kLast : index;

    const std::span<uint8_t> bytes = data_.rangeRing(static_cast<size_t>(index));

    if (!bytes.empty())
    {
        list_.symbol(bytes, x, neg(up));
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

namespace reborn::scene
{

void drawHelmetSight(OverlayList& list, const OverlayData& data, const HudInputs& in)
{
    const HudFireControl& fire = in.fire;

    if (!data.loaded || in.masterMode != kHudModeHelmet || fire.gunMode || (in.failures & kHelmetFailure) != 0)
    {
        return;
    }

    // The look's angles in the cockpit picture's pixels, as the pan's.
    constexpr int32_t kAcross = 0x500;
    constexpr int32_t kAcrossAngle = 0x1555;
    constexpr int32_t kUp = 0x30C;
    constexpr int32_t kUpAngle = 0xE8F;
    const int32_t x = hud::mulDivInt(fire.look.azimuth, kAcross, kAcrossAngle) + kHelmetCentreX;
    const int32_t y = kHudCentreY - hud::mulDivInt(fire.look.elevation, kUp, kUpAngle);
    const bool dark = (in.simClock & 4) != 0;
    const OverlayPart before = list.state().part;

    // Not a part of the HUD: the camera is turned by the same angles, so it stays at its place of the screen.
    list.setPart(OverlayPart::None);
    list.setColour(static_cast<uint8_t>(data.tables.hudColour + 1));

    if (!fire.canFire || !dark)
    {
        list.symbol(data.helmetGlyph, x, y);
    }

    if (fire.sensorOn() && ((in.hudSymbols & kHudLaunchBlink) == 0 || !dark))
    {
        // A cross of lines two pixels wide outside the glyph.
        constexpr int32_t kFrom = 0x1C;
        constexpr int32_t kTo = 0x48;

        for (const int32_t row : {y, y - 1})
        {
            list.line(x + kFrom, row, x + kTo, row);
            list.line(x - kFrom, row, x - kTo, row);
        }

        for (const int32_t column : {x, x - 1})
        {
            list.line(column, y + kFrom, column, y + kTo);
            list.line(column, y - kFrom, column, y - kTo);
        }
    }

    list.setPart(before);
}

} // namespace reborn::scene
