// The HUD's drawing, shared by its two files (.claude/docs/scene.md "The HUD"): Hud.cpp draws what every master mode
// shows and the navigation mode's part, HudModes.cpp the other modes' parts and what the fire control fills (the range
// scale, the target's data, the weapon). Not for others: Hud.h is the library's.
#pragma once

#include "core/X86.h"
#include "scene/Hud.h"
#include "scene/OverlayData.h"
#include "scene/TextFormat.h"

#include <initializer_list>
#include <span>

namespace reborn::scene::hud
{

// The HUD's elements (the original's set by the master mode; the caret's bit is set by no mode, so never drawn).
enum Element : uint32_t
{
    kElementRangeScale = 0x8,
    kElementCaret = 0x20,
    kElementWeapon = 0x40,
    kElementFlightTime = 0x80,
    kElementPitchLine = 0x200,
    kElementAircraft = 0x400,
    kElementFixedLines = 0x800,
    kElementBoresight = 0x1000,
    kElementAspect = 0x2000,
    kElementDistance = 0x4000,
    kElementTargetData = 0x8000,
};

inline constexpr int32_t kAngleUnit = 0x472; // the angle the HUD's scale gives its pixels for (25 degrees)

// a * b / c: the product's low 32 bits divided (the original's MulDivInt and its inline sums).
inline int32_t mulDivInt(int32_t a, int32_t b, int32_t c)
{
    return core::x86::idiv(static_cast<int64_t>(core::x86::mul(a, b)), c).quotient;
}

// a / b (cdq, idiv: truncated toward 0).
inline int32_t divide(int32_t a, int32_t b)
{
    return core::x86::idiv(static_cast<int64_t>(a), b).quotient;
}

inline int32_t remainder(int32_t a, int32_t b)
{
    return core::x86::idiv(static_cast<int64_t>(a), b).remainder;
}

class HudDraw
{
public:
    HudDraw(OverlayList& list, const OverlayData& data, const HudInputs& in, const core::fixed::TrigTables& trig)
        : list_(list), data_(data), in_(in), fire_(in.fire), trig_(trig), head_(data.hud.head())
    {
    }

    void draw();

private:
    // The А's state: no sensor, one on, or the lock button held while the search looks (it blinks).
    enum class Sensor : uint8_t
    {
        Off,
        On,
        LockKey,
    };

    int32_t toPixelsX(int32_t angle) const
    {
        return mulDivInt(angle, data_.tables.hudAngleScaleX, kAngleUnit);
    }

    int32_t toPixelsY(int32_t angle) const
    {
        return mulDivInt(angle, data_.tables.hudAngleScaleY, kAngleUnit);
    }

    // The HUD's pixels of the scan zone's edge (0x4000).
    int16_t zoneScaleX() const
    {
        return static_cast<int16_t>(divide(int32_t{data_.tables.hudAngleScaleX} << 3, 0x19));
    }

    int16_t zoneScaleY() const
    {
        return static_cast<int16_t>(divide(int32_t{data_.tables.hudAngleScaleY} << 3, 0x19));
    }

    void glyph(uint16_t offset, int32_t x, int32_t y)
    {
        const std::span<uint8_t> bytes = data_.glyph(offset);

        if (!bytes.empty())
        {
            list_.symbol(bytes, x, y);
        }
    }

    void glyph(data::HudGlyph which, int32_t x, int32_t y)
    {
        glyph(head_.glyphs[which], x, y);
    }

    void text(const data::HudPlace& place, std::span<const char> chars, size_t count)
    {
        list_.text(place.x, place.y, chars, static_cast<int32_t>(count));
    }

    void letter(data::HudFormat which, int32_t x, int32_t y, int32_t count)
    {
        const data::OverlayText& t = data_.tables.hudFormats[which];

        list_.text(x, y, std::span<const char>(t.bytes.data(), t.bytes.size()), count);
    }

    size_t format(std::span<char> out, data::HudFormat which, std::initializer_list<FormatArg> args)
    {
        return formatText(out, data_.tables.hudFormats[which].view(),
                          std::span<const FormatArg>(args.begin(), args.size()));
    }

    // A mark on a scale at the value, kept within its range.
    void scaleMark(const data::HudScaleRecord& scale, uint16_t mark, int32_t x, int32_t y, int32_t value);

    // Hud.cpp.
    void navigation();
    void groundCross();
    void speedAndAltitude();
    void tapeAndFixed();
    void letters();
    void pitchLine();
    void distanceAndName();

    // HudModes.cpp.
    void masterMode();
    void longRange();
    void closeCombat();
    void ground();
    void boresight();
    void airToAir();
    void funnel();
    void lock();
    void gunLock();
    void circleAt(int32_t x, int32_t up);
    void rangeRing(int32_t x, int32_t up, int16_t range);
    void rangeScale();
    void rangeMark(uint16_t mark, int16_t value, int16_t full);
    void targetData();
    void aspectArrow();
    void weapon();

    OverlayList& list_;
    const OverlayData& data_;
    const HudInputs& in_;
    const HudFireControl& fire_;
    const core::fixed::TrigTables& trig_;
    const data::HudLayoutRecord& head_;
    uint32_t elements_ = 0;
    Sensor sensor_ = Sensor::Off;
    int16_t scaleKm_ = 0; // the range scale's length (0: chosen by the target's distance)
    std::span<const char> modeName_;
};

} // namespace reborn::scene::hud
