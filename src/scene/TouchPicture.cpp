// What is drawn of the touch controls (.claude/docs/touch.md "The picture"): boxes, circles and strokes, back to front.
#include "scene/TouchControls.h"
#include "scene/TouchLettering.h"

#include <string_view>

namespace reborn::scene
{

namespace
{
using Colour = std::array<float, 4>;

constexpr Colour kNone{0.0f, 0.0f, 0.0f, 0.0f};
constexpr Colour kFill{0.03f, 0.06f, 0.08f, 0.40f};
constexpr Colour kLine{1.0f, 1.0f, 1.0f, 0.55f};
constexpr Colour kFaintLine{1.0f, 1.0f, 1.0f, 0.22f};
constexpr Colour kFaintFill{1.0f, 1.0f, 1.0f, 0.05f};
constexpr Colour kHeldFill{1.0f, 1.0f, 1.0f, 0.38f};
constexpr Colour kLitFill{0.10f, 0.52f, 0.46f, 0.72f};
constexpr Colour kLitLine{0.62f, 1.0f, 0.90f, 0.85f};
constexpr Colour kFireFill{0.70f, 0.14f, 0.10f, 0.50f};
constexpr Colour kFireHeld{1.0f, 0.35f, 0.25f, 0.80f};
constexpr Colour kKnob{0.92f, 0.95f, 0.96f, 0.60f};
constexpr Colour kBurning{0.95f, 0.55f, 0.15f, 0.34f};
constexpr Colour kList{1.0f, 1.0f, 1.0f, 0.07f};
constexpr Colour kPanel{0.03f, 0.06f, 0.08f, 0.88f};
constexpr Colour kText{1.0f, 1.0f, 1.0f, 0.95f};
constexpr Colour kDarkText{0.04f, 0.07f, 0.09f, 0.95f};

struct Label
{
    TouchControl control;
    std::string_view text;
};

constexpr std::string_view kMenuSign("\x01", 1);
constexpr std::string_view kPauseSign("\x02", 1);
constexpr std::string_view kPlaySign("\x04", 1);

constexpr Label kLabels[] = {
    {TouchControl::Fire, "FIRE"},
    {TouchControl::Gun, "GUN"},
    {TouchControl::Weapon, "WPN >"},
    {TouchControl::Lock, "LOCK"},
    {TouchControl::Target, "TARGET"},
    {TouchControl::Decoys, "DECOY"},
    {TouchControl::Menu, kMenuSign},
    {TouchControl::Navigation, "NAV"},
    {TouchControl::LongRange, "LONG"},
    {TouchControl::CloseCombat, "CLOSE"},
    {TouchControl::Ground, "GROUND"},
    {TouchControl::Boresight, "BORE"},
    {TouchControl::Helmet, "HELMET"},
    {TouchControl::View, "VIEW"},
    {TouchControl::Systems, "SYSTEMS"},
    {TouchControl::Gear, "GEAR"},
    {TouchControl::Flaps, "FLAPS"},
    {TouchControl::AirBrake, "AIR BRAKE"},
    {TouchControl::WheelBrakes, "WHEELS"},
    {TouchControl::Autopilot, "AUTOPILOT"},
    {TouchControl::Radar, "RADAR"},
    {TouchControl::Eos, "EOS"},
    {TouchControl::HideSystems, "HIDE"},
    {TouchControl::EndFlight, "END FLIGHT"},
    {TouchControl::Picture, "PICTURE"},
    {TouchControl::Sound, "SOUND"},
    {TouchControl::Jammer, "JAMMER"},
    {TouchControl::Eject, "HOLD: EJECT"},
    {TouchControl::ViewCockpit, "COCKPIT"},
    {TouchControl::ViewOutside, "OUTSIDE"},
    {TouchControl::ViewTower, "TOWER"},
    {TouchControl::ViewGround, "GROUND"},
    {TouchControl::ViewWeapon, "WEAPON"},
    {TouchControl::ViewChase, "CHASE"},
    {TouchControl::ViewChaseWeapon, "CHASE W"},
    {TouchControl::ViewShips, "SHIPS"},
    {TouchControl::ViewMap, "MAP"},
    {TouchControl::ViewClock, "CLOCK"},
};

// A whole number's digits into `out`; the text.
std::string_view digits(uint32_t v, std::span<char> out)
{
    size_t at = out.size();
    do
    {
        out[--at] = static_cast<char>('0' + v % 10);
        v /= 10;
    } while (v != 0 && at != 0);
    return {out.data() + at, out.size() - at};
}

class Shapes
{
public:
    Shapes(std::span<TouchShape> out, double unit) : out_(out), unit_(unit) {}

    void box(const TouchBox& b, const Colour& fill, const Colour& line, double border)
    {
        TouchShape s;
        s.x = static_cast<float>(b.x);
        s.y = static_cast<float>(b.y);
        s.halfLong = static_cast<float>(b.halfWide);
        s.halfThick = static_cast<float>(b.halfHigh);
        s.corner = static_cast<float>(b.corner);
        s.border = static_cast<float>(border * unit_);
        s.fill = fill;
        s.line = line;
        add(s);
    }

    // A text about (x, y), its capitals `high` units, made smaller to fit `most` pixels (0: any width).
    void text(std::string_view words, double x, double y, double high, double most, const Colour& colour)
    {
        std::array<TouchStroke, 160> strokes{};
        const size_t count = touchText(words, strokes);
        double size = high * unit_;
        const double wide = static_cast<double>(touchTextWidth(words)) * size;
        if (most > 0.0 && wide > most)
        {
            size *= most / wide;
        }
        const float half = static_cast<float>(size * 0.075 < 0.5 ? 0.5 : size * 0.075);
        for (size_t i = 0; i < count; ++i)
        {
            const float x0 = static_cast<float>(x + static_cast<double>(strokes[i].x0) * size);
            const float y0 = static_cast<float>(y + static_cast<double>(strokes[i].y0) * size);
            const float dx = static_cast<float>(static_cast<double>(strokes[i].x1 - strokes[i].x0) * size);
            const float dy = static_cast<float>(static_cast<double>(strokes[i].y1 - strokes[i].y0) * size);
            const float along = lengthOf(dx, dy);
            TouchShape s;
            s.x = x0 + dx / 2.0f;
            s.y = y0 + dy / 2.0f;
            s.alongX = along > 0.0f ? dx / along : 1.0f;
            s.alongY = along > 0.0f ? dy / along : 0.0f;
            s.halfLong = along / 2.0f + half;
            s.halfThick = half;
            s.corner = half;
            s.fill = colour;
            add(s);
        }
    }

    size_t count() const
    {
        return count_;
    }

private:
    static float lengthOf(float x, float y)
    {
        // Newton's root from an estimate that is never too small.
        const float square = x * x + y * y;
        if (square <= 0.0f)
        {
            return 0.0f;
        }
        float root = (x < 0.0f ? -x : x) + (y < 0.0f ? -y : y);
        for (int32_t i = 0; i < 6; ++i)
        {
            root = (root + square / root) / 2.0f;
        }
        return root;
    }
    void add(const TouchShape& s)
    {
        if (count_ < out_.size())
        {
            out_[count_++] = s;
        }
    }

    std::span<TouchShape> out_;
    double unit_;
    size_t count_ = 0;
};

bool roundButton(TouchControl control)
{
    return control == TouchControl::Fire || control == TouchControl::Gun || control == TouchControl::Weapon ||
           control == TouchControl::Lock || control == TouchControl::Target || control == TouchControl::Decoys;
}
} // namespace

size_t TouchControls::shapes(std::span<TouchShape> out) const
{
    const double unit = layout_.unit();
    const bool small = layout_.phone();
    Shapes s(out, unit);

    const auto button = [&](TouchControl control)
    {
        if (!shown(control))
        {
            return;
        }
        const TouchBox& b = box(control);
        const bool on = lit(control);
        const bool down = held(control);
        const bool fire = control == TouchControl::Fire;
        s.box(b,
              down              ? (fire ? kFireHeld : kHeldFill)
              : on              ? kLitFill
              : fire            ? kFireFill
              : ofList(control) ? kList
                                : kFill,
              on ? kLitLine : kLine, 1.5);

        if (control == TouchControl::Eject)
        {
            // How long it was held, filling from the left.
            const Finger* finger = holding(control);
            const double share = finger == nullptr ? 0.0 : finger->heldUs / kEjectUs;
            if (share > 0.03)
            {
                TouchBox filled = b;
                filled.halfWide = b.halfWide * (share > 1.0 ? 1.0 : share);
                filled.x = b.x - b.halfWide + filled.halfWide;
                filled.corner = b.corner < filled.halfWide ? b.corner : filled.halfWide;
                s.box(filled, kFireHeld, kNone, 0.0);
            }
        }

        const double high = roundButton(control) ? (small  ? (fire ? 13.0 : 9.0)
                                                    : fire ? 19.0
                                                           : 13.0)
                            : control == TouchControl::Menu || control == TouchControl::Pause ? (small ? 16.0 : 21.0)
                            : small                                                           ? 12.0
                            : popup_ == Popup::Modes && ofList(control)                       ? 17.0
                                                                                              : 13.0;
        const double most = b.halfWide * 2.0 - (roundButton(control) ? 14.0 : 16.0) * unit;
        if (control == TouchControl::Pause)
        {
            s.text(flight_.speed == 0 ? kPlaySign : kPauseSign, b.x, b.y, high, most, kText);
            return;
        }
        if (control == TouchControl::Time)
        {
            std::array<char, 12> number{};
            std::array<char, 20> words{};
            size_t length = 0;
            const auto append = [&](std::string_view text)
            {
                for (const char c : text)
                {
                    words[length++] = c;
                }
            };
            append("TIME X");
            append(digits(flight_.speed, number));
            s.text({words.data(), length}, b.x, b.y, high, most, kText);
            return;
        }
        if (control == TouchControl::Modes)
        {
            const bool narrow = layout_.area().pocket; // no room for the list's sign beside the word
            for (const Label& label : kLabels)
            {
                if (label.control >= TouchControl::Navigation && label.control <= TouchControl::Helmet &&
                    lit(label.control))
                {
                    s.text(label.text, narrow ? b.x : b.x - 10.0 * unit, b.y, high, most, kText);
                }
            }
            if (!narrow)
            {
                s.text("\x03", b.x + b.halfWide - 18.0 * unit, b.y, 9.0, 0.0, kText);
            }
            return;
        }
        for (const Label& label : kLabels)
        {
            if (label.control == control)
            {
                s.text(label.text, b.x, b.y, high, most, kText);
            }
        }
    };

    if (shown(TouchControl::Throttle))
    {
        const TouchBox& b = box(TouchControl::Throttle);
        s.box(b, kFill, kLine, 1.5);
        const double thumbHalf = kThumbHalf * unit;
        const double way = b.halfHigh - thumbHalf;
        const double stop = b.y + way - 2.0 * way * kStopAt;
        // The afterburner's part above the stop, the stop's line.
        TouchBox burning = b;
        const double burningBottom = stop - thumbHalf;
        burning.halfHigh = (burningBottom - (b.y - b.halfHigh)) / 2.0;
        burning.y = b.y - b.halfHigh + burning.halfHigh;
        burning.corner = b.corner < burning.halfHigh ? b.corner : burning.halfHigh;
        s.box(burning, kBurning, kNone, 0.0);
        TouchBox line = b;
        line.y = burningBottom;
        line.halfHigh = 1.5 * unit;
        line.corner = 1.0 * unit;
        s.box(line, kText, kNone, 0.0);
        TouchBox thumb = b;
        thumb.y = b.y + way - 2.0 * way * stick_.lever();
        thumb.halfWide = b.halfWide + 6.0 * unit;
        thumb.halfHigh = thumbHalf;
        thumb.corner = 9.0 * unit;
        s.box(thumb, held(TouchControl::Throttle) ? kText : Colour{0.92f, 0.95f, 0.96f, 0.82f}, kLine, 1.0);
        std::array<char, 12> number{};
        constexpr int32_t kMilitary = VirtualStick::kThrottleMilitary;
        const int32_t throttle = stick_.throttle();
        const bool afterburner = throttle >= VirtualStick::kThrottleAfterburner;
        const uint32_t percent = static_cast<uint32_t>((throttle * 100 + kMilitary / 2) / kMilitary);
        s.text(afterburner ? std::string_view("AB") : digits(percent, number), thumb.x, thumb.y, small ? 11.0 : 14.0,
               0.0, kDarkText);
        if (!small)
        {
            s.text("THROTTLE", b.x + 4.0 * unit, b.y + b.halfHigh + 17.0 * unit, 10.0, 0.0, kText);
        }
    }
    if (shown(TouchControl::Rudder))
    {
        const TouchBox& b = box(TouchControl::Rudder);
        s.box(b, kFill, kLine, 1.5);
        TouchBox mark = b;
        mark.halfWide = 1.0 * unit;
        mark.halfHigh = b.halfHigh * 0.6;
        mark.corner = 1.0 * unit;
        s.box(mark, kLine, kNone, 0.0);
        TouchBox knob = b;
        const double radius = b.halfHigh - 3.0 * unit;
        knob.x = b.x + stick_.rudder() * (b.halfWide - b.halfHigh);
        knob.halfWide = knob.halfHigh = knob.corner = radius;
        s.box(knob, held(TouchControl::Rudder) ? kText : kKnob, kLine, 1.0);
        if (!small)
        {
            s.text("RUDDER", b.x, b.y + b.halfHigh + 15.0 * unit, 10.0, 0.0, kText);
        }
    }
    if (shown(TouchControl::Stick))
    {
        const TouchBox& ring = box(TouchControl::Stick);
        const Finger* finger = holding(TouchControl::Stick);
        const double way = ring.halfWide * kStickWay;
        double x = stick_.x();
        double y = stick_.y();
        // The knob stays within the ring in its corners too.
        const double square = x * x + y * y;
        if (square > 1.0)
        {
            double root = square;
            for (int32_t i = 0; i < 8; ++i)
            {
                root = (root + square / root) / 2.0;
            }
            x /= root;
            y /= root;
        }
        s.box(ring, finger != nullptr ? kFill : kFaintFill, finger != nullptr ? kLine : kFaintLine, 2.0);
        TouchBox knob = ring;
        knob.x = ring.x + x * way;
        knob.y = ring.y + y * way;
        knob.halfWide = knob.halfHigh = knob.corner = ring.halfWide * 0.32;
        s.box(knob, finger != nullptr ? kKnob : Colour{1.0f, 1.0f, 1.0f, 0.14f}, finger != nullptr ? kLine : kFaintLine,
              1.5);
    }

    // The buttons, then the open list over them.
    for (const bool lists : {false, true})
    {
        if (const TouchBox under = panel(); lists && under.made())
        {
            s.box(under, kPanel, kFaintLine, 1.0);
        }
        for (size_t i = static_cast<size_t>(TouchControl::Fire); i < static_cast<size_t>(TouchControl::Head); ++i)
        {
            const TouchControl control = static_cast<TouchControl>(i);
            if (ofList(control) == lists)
            {
                button(control);
            }
        }
    }
    return s.count();
}

} // namespace reborn::scene
