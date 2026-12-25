// The flight by fingers (.claude/docs/touch.md): where the controls lie in a window, which finger holds which, what
// they give (the virtual joystick's axes, the game's keys pressed and let go) and what is drawn of them. No GL, no
// platform: the program hands it the window's area, the fingers in the window's pixels and what the flight shows, and
// takes the keys and the axes to the simulation's own ways.
#pragma once

#include "scene/Views.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace reborn::scene
{

// The window the controls lie in, in its pixels: its size, the pixels a point (the display's scale) and what the
// system keeps for itself at each edge (the safe area's distances).
struct TouchArea
{
    double width = 0.0;
    double height = 0.0;
    double scale = 1.0;
    double left = 0.0;
    double top = 0.0;
    double right = 0.0;
    double bottom = 0.0;

    bool operator==(const TouchArea&) const = default;
};

enum class TouchControl : uint8_t
{
    None,
    // The flight's own.
    Throttle,
    Rudder,
    Stick,
    Fire,
    Gun,
    Weapon,
    Lock,
    Target,
    Decoys,
    // The top row.
    Menu,
    Modes, // the phone's: opens the master modes over the HUD
    Navigation,
    LongRange,
    CloseCombat,
    Ground,
    Boresight,
    Helmet,
    View,
    Pause,
    // The aircraft's systems: a block that can be hidden; on the phone some of them in the menu.
    Systems, // the button that shows the block
    Gear,
    Flaps,
    AirBrake,
    WheelBrakes,
    Autopilot,
    Radar,
    Eos,
    HideSystems,
    // The menu.
    EndFlight,
    Picture,
    Sound,
    Time,
    Jammer,
    Eject,
    // The views' list.
    ViewCockpit,
    ViewOutside,
    ViewTower,
    ViewGround,
    ViewWeapon,
    ViewChase,
    ViewChaseWeapon,
    ViewShips,
    ViewMap,
    ViewClock,
    // Not a control: a finger that turns the head.
    Head,
    Count
};

inline constexpr size_t kTouchControls = static_cast<size_t>(TouchControl::Count);

// A control by its name in a script (`--mouse touch@...`), as "fire" or "airbrake"; None for any other text.
TouchControl touchControlNamed(const char* name, size_t length);

// A rectangle with rounded corners about its middle, in pixels; a circle when the corner is the half of both.
struct TouchBox
{
    double x = 0.0;
    double y = 0.0;
    double halfWide = 0.0;
    double halfHigh = 0.0;
    double corner = 0.0;

    bool made() const
    {
        return halfWide > 0.0;
    }
    bool contains(double px, double py, double margin) const;
};

// The places of the controls in a window. A tablet's or a phone's by the window's shorter side in points; everything
// in layout units, which are points made smaller where the window is too small for the layout.
class TouchLayout
{
public:
    void set(const TouchArea& area);
    const TouchArea& area() const
    {
        return area_;
    }
    bool phone() const
    {
        return phone_;
    }
    // The pixels of a layout unit.
    double unit() const
    {
        return unit_;
    }
    // A control's place; not made() when this layout has none.
    const TouchBox& box(TouchControl control) const
    {
        return boxes_[static_cast<size_t>(control)];
    }
    // A master mode's place (the first is 0) in the choice of them over the HUD.
    static constexpr size_t kModes = 6;
    const TouchBox& modeOverHud(size_t mode) const
    {
        return modes_[mode];
    }
    // The part of the picture where a finger makes the stick; the HUD's glass with the pilot looking ahead.
    bool inStickPart(double x, double y) const;
    bool onHud(double x, double y) const;

private:
    void place(TouchControl control, double x, double y, double halfWide, double halfHigh, double corner);
    void column(const TouchControl* controls, size_t count, double x, double top, double wide, double high,
                double pitch);
    void overHud(double wide, double high, double pitchAcross, double pitchDown);
    void tablet(double wide, double high);
    void handheld(double wide, double high);

    TouchArea area_;
    bool phone_ = false;
    double unit_ = 1.0;
    std::array<TouchBox, kTouchControls> boxes_{};
    std::array<TouchBox, kModes> modes_{};
    TouchBox hud_;
};

// What the controls read of the flight at each picture.
struct TouchFlight
{
    bool flies = true; // false: a track played, only its picture is the player's
    ViewKind view = ViewKind::Cockpit;
    bool hudAhead = false; // the HUD is drawn, in its place with the pilot looking ahead
    int32_t masterMode = 0;
    uint32_t speed = 1; // the clock's: 0 paused
    bool gear = false;
    bool flaps = false;
    bool airBrake = false;
    bool wheelBrakes = false;
    bool autopilot = false;
    bool radar = false;
    bool eos = false;
    bool gun = false;
    bool jammer = false;
};

// Something the controls ask of the program: a key of the game pressed, let go, or both at once (`place`: the scan
// code, 0x100 an extended key's; with Ctrl held around it), or the picture's next mode (F12's).
struct TouchAction
{
    enum class Kind : uint8_t
    {
        Press,
        Release,
        Tap,
        CtrlTap,
        NextPicture,
    };
    Kind kind = Kind::Tap;
    uint16_t place = 0;

    bool operator==(const TouchAction&) const = default;
};

// The virtual joystick's readings, as sim::JoystickReading's axes.
struct TouchReading
{
    int16_t x = 0;
    int16_t y = 0;
    int16_t rudder = 0;
    int16_t throttle = 0;
};

// The keyboard's keys that fly, for a flight whose controls the virtual joystick reads.
enum class TouchKey : uint8_t
{
    StickLeft,
    StickRight,
    StickUp, // the nose down
    StickDown,
    RudderLeft,
    RudderRight,
    ThrottleUp,
    ThrottleDown,
    Count
};

// A shape to draw: a box with rounded corners, turned by (alongX, alongY), its border inside its edge, in pixels.
struct TouchShape
{
    float x = 0.0f;
    float y = 0.0f;
    float alongX = 1.0f;
    float alongY = 0.0f;
    float halfLong = 0.0f;
    float halfThick = 0.0f;
    float corner = 0.0f;
    float border = 0.0f;
    std::array<float, 4> fill{}; // red, green, blue, alpha (not multiplied)
    std::array<float, 4> line{};
};

class TouchControls
{
public:
    static constexpr size_t kFingers = 10;
    static constexpr size_t kActions = 32;
    static constexpr size_t kMostShapes = 2048;
    // The throttle's values, as the simulation's: the most without the afterburner, the least with it, the whole.
    static constexpr int32_t kThrottleMilitary = 0xDE8;
    static constexpr int32_t kThrottleAfterburner = 0xEA6;
    static constexpr int32_t kThrottleFull = 0x1000;

    // The throttle's stop on its lever's way, the lever's thumb (half its height, layout units), the stick's knob's way
    // to the whole deflection (of the ring's radius), the time the ejection is held (microseconds).
    static constexpr double kStopAt = 0.8;
    static constexpr double kThumbHalf = 17.0;
    static constexpr double kStickWay = 0.68;
    static constexpr double kEjectUs = 2000000.0;

    void setArea(const TouchArea& area);
    const TouchLayout& layout() const
    {
        return layout_;
    }
    // A control's place now: the layout's, a master mode's over the HUD while their choice is open.
    const TouchBox& box(TouchControl control) const;
    void setFlight(const TouchFlight& flight);
    // The throttle's lever at the military power (a start in the air) or idle (on the ground).
    void startThrottle(bool military);

    // A finger put down, moved, let go, in pixels. True: the finger is the controls'; false: it is the picture's.
    bool down(uint64_t finger, double x, double y);
    bool move(uint64_t finger, double x, double y);
    bool up(uint64_t finger);
    // Every finger and key let go at once with nothing chosen (the window left).
    void clear();
    // The time that went by, in microseconds: the buttons held, the keyboard's stick.
    void advance(double us);

    // The first control a script's finger can be put at: the middle of its place, the stick's own in the middle of
    // where it rests. False when it is not shown.
    bool middle(TouchControl control, double& x, double& y) const;

    // The actions since the last call, in their order; at most kActions are kept.
    size_t take(std::span<TouchAction> actions);

    // The axes: -1..1 (right, the stick back, the rudder right), the throttle in the simulation's 0..0x1000.
    double stickX() const
    {
        return stickX_;
    }
    double stickY() const
    {
        return stickY_;
    }
    double rudder() const
    {
        return rudder_;
    }
    int32_t throttle() const;
    TouchReading reading() const;

    // Another device flies (a keyboard's first key, a joystick moved): only the menu's button stays, until the next
    // finger that is not on it.
    void hide();
    bool hidden() const
    {
        return hidden_;
    }
    // A key of the keyboard that moves an axis, and the throttle's detents (Page Up, Page Down).
    void key(TouchKey key, bool pressed);
    void throttleDetent(bool up);

    bool shown(TouchControl control) const;
    // Drawn as on (the switch it moves is on), drawn as held.
    bool lit(TouchControl control) const;
    bool held(TouchControl control) const;

    // The shapes to draw, back to front; their count.
    size_t shapes(std::span<TouchShape> out) const;

private:
    enum class Popup : uint8_t
    {
        None,
        Menu,
        Modes,
        Views,
    };
    struct Finger
    {
        bool used = false;
        bool inside = false; // on its button still
        bool moved = false;
        TouchControl control = TouchControl::None;
        uint64_t id = 0;
        double startX = 0.0;
        double startY = 0.0;
        double x = 0.0;
        double y = 0.0;
        double heldUs = 0.0;
    };

    static Popup popupOf(TouchControl control);
    bool inMenu(TouchControl control) const;
    // Of a list that opens (whichever is open), and the panel under the open one (not made() without).
    bool ofList(TouchControl control) const;
    TouchBox panel() const;
    bool flightShown() const;
    TouchControl at(double x, double y) const;
    Finger* find(uint64_t finger);
    const Finger* holding(TouchControl control) const;
    void act(TouchAction::Kind kind, uint16_t place);
    void pressed(TouchControl control);
    void released(TouchControl control);
    void chosen(TouchControl control);
    void dropFinger(Finger& finger);
    void moveThrottle(double by);
    void moveHead(Finger& finger);
    void axes();

    TouchLayout layout_;
    TouchFlight flight_;
    std::array<Finger, kFingers> fingers_{};
    std::array<TouchAction, kActions> actions_{};
    size_t actionCount_ = 0;
    Popup popup_ = Popup::None;
    bool hidden_ = false;
    bool systemsShown_ = true;
    double lever_ = 0.0;   // the throttle's lever, 0..1 of its way
    double pushed_ = 0.0;  // how far the finger pushed against the stop (units)
    double fingerX_ = 0.0; // the stick by the finger
    double fingerY_ = 0.0;
    double fingerRudder_ = 0.0;
    double keyX_ = 0.0; // by the keys
    double keyY_ = 0.0;
    double keyRudder_ = 0.0;
    double stickX_ = 0.0;
    double stickY_ = 0.0;
    double rudder_ = 0.0;
    std::array<bool, static_cast<size_t>(TouchKey::Count)> keys_{};
    double sinceTapUs_ = 1e12; // since the head's last tap
    double tapX_ = 0.0;
    double tapY_ = 0.0;
};

// The controls' keys on their way to the game. A button of the pilot's (fire, lock, target, next weapon, the wheel
// brakes) counts in the game only when it is held as a step runs, so its letting go waits until one ran since its
// press; while the time stands still it does not wait.
class TouchKeys
{
public:
    struct Given
    {
        uint16_t place = 0;
        bool pressed = false;

        bool operator==(const Given&) const = default;
    };
    static constexpr size_t kPending = 64;

    void add(const TouchAction& action);
    // The keys to give before this frame, in their order: `step` the steps run so far, `still` the time stands.
    size_t take(uint32_t step, bool still, std::span<Given> given);
    // Every key held let go at the next take, what was not given yet dropped.
    void clear();

private:
    struct Held
    {
        uint16_t place = 0;
        uint32_t step = 0;
        bool used = false;
    };
    void push(uint16_t place, bool pressed);

    std::array<Given, kPending> pending_{};
    size_t pendingCount_ = 0;
    std::array<Held, 16> held_{};
};

} // namespace reborn::scene
