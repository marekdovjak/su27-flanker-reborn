#include "scene/TouchControls.h"

#include "data/JoystickCalibration.h"
#include "sim/Keys.h"

#include <string_view>

namespace reborn::scene
{

namespace
{
double clampTo(double v, double low, double high)
{
    return v < low ? low : v > high ? high : v;
}
double absolute(double v)
{
    return v < 0.0 ? -v : v;
}

// In layout units: how far beside a button a finger still takes it, and still holds it.
constexpr double kReach = 5.0;
constexpr double kHoldReach = 18.0;
// The stick's and the rudder's part about their middle that gives nothing.
constexpr double kStickQuiet = 0.05;
constexpr double kRudderQuiet = 0.08;
// How far a finger pushes against the throttle's stop to pass it.
constexpr double kStopPush = 30.0;
// Turning the head: a step of the view so many units of the finger's way; a double tap.
constexpr double kHeadStep = 70.0;
constexpr double kTapWithin = 12.0;
constexpr double kTapsWithin = 45.0;
constexpr double kTapUs = 300000.0;
constexpr double kDoubleTapUs = 350000.0;
// The view's list after the button is held so long.
constexpr double kListUs = 400000.0;
// The keyboard's stick: the whole way and back, the throttle's way, in seconds.
constexpr double kKeyOut = 0.45;
constexpr double kKeyBack = 0.2;
constexpr double kKeyThrottle = 2.0;
// The clock's speed from which the time button goes back to the usual one.
constexpr uint32_t kFastest = 8;

struct ControlKey
{
    TouchControl control;
    uint16_t place;
    bool held; // pressed while the finger holds it; else given at once when it is let go
    const char* name;
};

// The game's keys (sim.md "The keys").
constexpr ControlKey kKeys[] = {
    {TouchControl::Fire, sim::kKeySpace, true, "fire"},
    {TouchControl::Gun, sim::kKeyC, false, "gun"},
    {TouchControl::Weapon, sim::kKeyBackspace, true, "weapon"},
    {TouchControl::Lock, sim::kKeyTab, true, "lock"},
    {TouchControl::Target, sim::kKeyGrave, true, "target"},
    {TouchControl::Decoys, sim::kKeyQ, false, "decoys"},
    {TouchControl::Navigation, sim::kKey1, false, "navigation"},
    {TouchControl::LongRange, sim::kKey1 + 1, false, "longrange"},
    {TouchControl::CloseCombat, sim::kKey1 + 2, false, "closecombat"},
    {TouchControl::Ground, sim::kKey1 + 3, false, "ground"},
    {TouchControl::Boresight, sim::kKey1 + 4, false, "boresight"},
    {TouchControl::Helmet, sim::kKey6, false, "helmet"},
    {TouchControl::Gear, sim::kKeyG, false, "gear"},
    {TouchControl::Flaps, sim::kKeyF, false, "flaps"},
    {TouchControl::AirBrake, sim::kKeyB, false, "airbrake"},
    {TouchControl::WheelBrakes, sim::kKeyW, true, "wheelbrakes"},
    {TouchControl::Autopilot, sim::kKeyA, false, "autopilot"},
    {TouchControl::Radar, sim::kKeyI, false, "radar"},
    {TouchControl::Eos, sim::kKeyO, false, "eos"},
    {TouchControl::Jammer, sim::kKeyE, false, "jammer"},
    {TouchControl::ViewCockpit, sim::kKeyF1, false, "view-cockpit"},
    {TouchControl::ViewOutside, sim::kKeyF2, false, "view-outside"},
    {TouchControl::ViewTower, sim::kKeyF3, false, "view-tower"},
    {TouchControl::ViewGround, sim::kKeyF4, false, "view-ground"},
    {TouchControl::ViewWeapon, sim::kKeyF5, false, "view-weapon"},
    {TouchControl::ViewChase, sim::kKeyF6, false, "view-chase"},
    {TouchControl::ViewChaseWeapon, sim::kKeyF7, false, "view-chaseweapon"},
    {TouchControl::ViewShips, sim::kKeyF8, false, "view-ships"},
    {TouchControl::ViewMap, sim::kKeyF10, false, "view-map"},
    {TouchControl::ViewClock, sim::kKeyF11, false, "view-clock"},
    // Those without a key of their own.
    {TouchControl::Throttle, 0, false, "throttle"},
    {TouchControl::Rudder, 0, false, "rudder"},
    {TouchControl::Stick, 0, false, "stick"},
    {TouchControl::Menu, 0, false, "menu"},
    {TouchControl::Modes, 0, false, "modes"},
    {TouchControl::View, 0, false, "view"},
    {TouchControl::Pause, 0, false, "pause"},
    {TouchControl::Systems, 0, false, "systems"},
    {TouchControl::HideSystems, 0, false, "hidesystems"},
    {TouchControl::EndFlight, 0, false, "endflight"},
    {TouchControl::Picture, 0, false, "picture"},
    {TouchControl::Sound, 0, false, "sound"},
    {TouchControl::Time, 0, false, "time"},
    {TouchControl::Eject, 0, false, "eject"},
    {TouchControl::Head, 0, false, "head"},
};

const ControlKey* keyOf(TouchControl control)
{
    for (const ControlKey& key : kKeys)
    {
        if (key.control == control && key.place != 0)
        {
            return &key;
        }
    }
    return nullptr;
}

bool between(TouchControl control, TouchControl first, TouchControl last)
{
    return control >= first && control <= last;
}

// A deflection without its quiet part about the middle, the rest stretched to the whole.
double past(double v, double quiet)
{
    const double size = absolute(v);
    if (size <= quiet)
    {
        return 0.0;
    }
    const double left = clampTo((size - quiet) / (1.0 - quiet), 0.0, 1.0);
    return v < 0.0 ? -left : left;
}

int16_t readingOf(double axis)
{
    const double at = data::kJoystickReadingCentre * (1.0 + clampTo(axis, -1.0, 1.0));
    const int32_t reading = static_cast<int32_t>(at + 0.5);
    return static_cast<int16_t>(reading > data::kJoystickReadingMost ? data::kJoystickReadingMost : reading);
}
} // namespace

TouchControl touchControlNamed(const char* name, size_t length)
{
    const std::string_view given(name, length);
    for (const ControlKey& key : kKeys)
    {
        if (given == key.name)
        {
            return key.control;
        }
    }
    return TouchControl::None;
}

void TouchControls::setArea(const TouchArea& area)
{
    if (area == layout_.area())
    {
        return;
    }
    clear();
    layout_.set(area);
}

void TouchControls::setFlight(const TouchFlight& flight)
{
    const bool before = flightShown();
    flight_ = flight;
    if (before && !flightShown())
    {
        // The map or the clock over the controls: what they held is let go.
        for (Finger& finger : fingers_)
        {
            if (finger.used && finger.control != TouchControl::None && !shown(finger.control))
            {
                dropFinger(finger);
            }
        }
    }
}

void TouchControls::startThrottle(bool military)
{
    lever_ = military ? kStopAt : 0.0;
}

TouchControls::Popup TouchControls::popupOf(TouchControl control)
{
    return between(control, TouchControl::EndFlight, TouchControl::Eject)         ? Popup::Menu
           : between(control, TouchControl::ViewCockpit, TouchControl::ViewClock) ? Popup::Views
                                                                                  : Popup::None;
}

bool TouchControls::inMenu(TouchControl control) const
{
    return popupOf(control) == Popup::Menu ||
           (layout_.phone() && between(control, TouchControl::WheelBrakes, TouchControl::Eos));
}

bool TouchControls::ofList(TouchControl control) const
{
    return popupOf(control) != Popup::None || inMenu(control) ||
           (popup_ == Popup::Modes && between(control, TouchControl::Navigation, TouchControl::Helmet));
}

const TouchBox& TouchControls::box(TouchControl control) const
{
    if (popup_ == Popup::Modes && between(control, TouchControl::Navigation, TouchControl::Helmet))
    {
        return layout_.modeOverHud(static_cast<size_t>(control) - static_cast<size_t>(TouchControl::Navigation));
    }
    return layout_.box(control);
}

TouchBox TouchControls::panel() const
{
    TouchBox all;
    if (popup_ == Popup::None)
    {
        return all;
    }
    double left = 0.0;
    double right = 0.0;
    double top = 0.0;
    double bottom = 0.0;
    bool any = false;
    for (size_t i = 1; i < kTouchControls; ++i)
    {
        const TouchControl control = static_cast<TouchControl>(i);
        if (!ofList(control) || !shown(control))
        {
            continue;
        }
        const TouchBox& of = box(control);
        left = any && left < of.x - of.halfWide ? left : of.x - of.halfWide;
        right = any && right > of.x + of.halfWide ? right : of.x + of.halfWide;
        top = any && top < of.y - of.halfHigh ? top : of.y - of.halfHigh;
        bottom = any && bottom > of.y + of.halfHigh ? bottom : of.y + of.halfHigh;
        any = true;
    }
    if (!any)
    {
        return all;
    }
    const double margin = 6.0 * layout_.unit();
    all.x = (left + right) / 2.0;
    all.y = (top + bottom) / 2.0;
    all.halfWide = (right - left) / 2.0 + margin;
    all.halfHigh = (bottom - top) / 2.0 + margin;
    all.corner = 12.0 * layout_.unit();
    return all;
}

bool TouchControls::flightShown() const
{
    return !hidden_ && flight_.flies && flight_.view != ViewKind::Map && flight_.view != ViewKind::Clock;
}

bool TouchControls::shown(TouchControl control) const
{
    if (!box(control).made())
    {
        return false;
    }
    if (control == TouchControl::Menu)
    {
        return true;
    }
    if (inMenu(control))
    {
        const bool flying = control != TouchControl::EndFlight && control != TouchControl::Picture &&
                            control != TouchControl::Sound && control != TouchControl::Time;
        return popup_ == Popup::Menu && (flight_.flies || !flying);
    }
    if (popupOf(control) == Popup::Views)
    {
        return popup_ == Popup::Views;
    }
    if (hidden_)
    {
        return false;
    }
    if (control == TouchControl::View || control == TouchControl::Pause)
    {
        return true;
    }
    if (!flight_.flies)
    {
        return false;
    }
    if (control == TouchControl::Modes || between(control, TouchControl::Navigation, TouchControl::Helmet))
    {
        return true;
    }
    if (!flightShown())
    {
        return false;
    }
    if (between(control, TouchControl::Gear, TouchControl::HideSystems))
    {
        return systemsShown_;
    }
    if (control == TouchControl::Systems)
    {
        return !systemsShown_;
    }
    return true;
}

bool TouchControls::lit(TouchControl control) const
{
    switch (control)
    {
    case TouchControl::Navigation:
    case TouchControl::LongRange:
    case TouchControl::CloseCombat:
    case TouchControl::Ground:
    case TouchControl::Boresight:
    case TouchControl::Helmet:
        return flight_.masterMode == static_cast<int32_t>(control) - static_cast<int32_t>(TouchControl::Navigation);
    case TouchControl::Pause:
        return flight_.speed == 0;
    case TouchControl::Gear:
        return flight_.gear;
    case TouchControl::Flaps:
        return flight_.flaps;
    case TouchControl::AirBrake:
        return flight_.airBrake;
    case TouchControl::WheelBrakes:
        return flight_.wheelBrakes;
    case TouchControl::Autopilot:
        return flight_.autopilot;
    case TouchControl::Radar:
        return flight_.radar;
    case TouchControl::Eos:
        return flight_.eos;
    case TouchControl::Gun:
        return flight_.gun;
    case TouchControl::Jammer:
        return flight_.jammer;
    case TouchControl::Time:
        return flight_.speed > 1;
    case TouchControl::Menu:
        return popup_ == Popup::Menu;
    case TouchControl::Modes:
        return popup_ == Popup::Modes;
    case TouchControl::View:
        return popup_ == Popup::Views;
    case TouchControl::ViewCockpit:
    case TouchControl::ViewOutside:
    case TouchControl::ViewTower:
    case TouchControl::ViewGround:
    case TouchControl::ViewWeapon:
    case TouchControl::ViewChase:
    case TouchControl::ViewChaseWeapon:
    case TouchControl::ViewShips:
        return static_cast<int32_t>(flight_.view) ==
               static_cast<int32_t>(control) - static_cast<int32_t>(TouchControl::ViewCockpit) + 1;
    case TouchControl::ViewMap:
        return flight_.view == ViewKind::Map;
    case TouchControl::ViewClock:
        return flight_.view == ViewKind::Clock;
    default:
        return false;
    }
}

const TouchControls::Finger* TouchControls::holding(TouchControl control) const
{
    for (const Finger& finger : fingers_)
    {
        if (finger.used && finger.control == control)
        {
            return &finger;
        }
    }
    return nullptr;
}

bool TouchControls::held(TouchControl control) const
{
    const Finger* finger = control == TouchControl::None ? nullptr : holding(control);
    return finger != nullptr && finger->inside;
}

TouchControls::Finger* TouchControls::find(uint64_t finger)
{
    for (Finger& f : fingers_)
    {
        if (f.used && f.id == finger)
        {
            return &f;
        }
    }
    return nullptr;
}

TouchControl TouchControls::at(double x, double y) const
{
    // The open list lies over the others.
    for (const bool lists : {true, false})
    {
        for (size_t i = 1; i < kTouchControls; ++i)
        {
            const TouchControl control = static_cast<TouchControl>(i);
            if (ofList(control) == lists && control != TouchControl::Stick && shown(control) &&
                box(control).contains(x, y, (lists ? 2.0 : kReach) * layout_.unit()))
            {
                return control;
            }
        }
        if (lists && panel().contains(x, y, 0.0))
        {
            return TouchControl::None;
        }
    }
    return TouchControl::None;
}

void TouchControls::act(TouchAction::Kind kind, uint16_t place)
{
    if (actionCount_ < kActions)
    {
        actions_[actionCount_++] = {kind, place};
    }
}

size_t TouchControls::take(std::span<TouchAction> actions)
{
    const size_t count = actionCount_ < actions.size() ? actionCount_ : actions.size();
    for (size_t i = 0; i < count; ++i)
    {
        actions[i] = actions_[i];
    }
    for (size_t i = count; i < actionCount_; ++i)
    {
        actions_[i - count] = actions_[i];
    }
    actionCount_ -= count;
    return count;
}

void TouchControls::pressed(TouchControl control)
{
    const ControlKey* key = keyOf(control);
    if (key != nullptr && key->held)
    {
        act(TouchAction::Kind::Press, key->place);
    }
}

void TouchControls::released(TouchControl control)
{
    const ControlKey* key = keyOf(control);
    if (key != nullptr && key->held)
    {
        act(TouchAction::Kind::Release, key->place);
    }
    else if (control == TouchControl::Stick)
    {
        fingerX_ = 0.0;
        fingerY_ = 0.0;
        axes();
    }
    else if (control == TouchControl::Rudder)
    {
        fingerRudder_ = 0.0;
        axes();
    }
    else if (control == TouchControl::Throttle)
    {
        pushed_ = 0.0;
    }
}

void TouchControls::chosen(TouchControl control)
{
    const Popup opened = popup_;
    // A list with one choice closes with it; the menu stays for the next one.
    if (popup_ == Popup::Modes || popup_ == Popup::Views)
    {
        popup_ = Popup::None;
    }
    if (const ControlKey* key = keyOf(control))
    {
        if (!key->held)
        {
            act(TouchAction::Kind::Tap, key->place);
        }
        return;
    }
    switch (control)
    {
    case TouchControl::Menu:
        popup_ = opened == Popup::Menu ? Popup::None : Popup::Menu;
        break;
    case TouchControl::Modes:
        popup_ = opened == Popup::Modes ? Popup::None : Popup::Modes;
        break;
    case TouchControl::View:
        if (opened != Popup::Views)
        {
            act(TouchAction::Kind::Tap, flight_.view == ViewKind::Cockpit ? sim::kKeyF2 : sim::kKeyF1);
        }
        break;
    case TouchControl::Pause:
        // The key turns the usual speed over with the pause; from a faster time it first goes back to the usual one.
        if (flight_.speed > 1)
        {
            act(TouchAction::Kind::Tap, sim::kKeyS);
        }
        act(TouchAction::Kind::Tap, sim::kKeyS);
        break;
    case TouchControl::Systems:
        systemsShown_ = true;
        break;
    case TouchControl::HideSystems:
        systemsShown_ = false;
        break;
    case TouchControl::EndFlight:
        popup_ = Popup::None;
        act(TouchAction::Kind::CtrlTap, sim::kKeyQ);
        break;
    case TouchControl::Picture:
        act(TouchAction::Kind::NextPicture, 0);
        break;
    case TouchControl::Sound:
        act(TouchAction::Kind::CtrlTap, sim::kKeyS);
        break;
    case TouchControl::Time:
        if (flight_.speed == 0 || flight_.speed >= kFastest)
        {
            act(TouchAction::Kind::Tap, sim::kKeyS);
        }
        else
        {
            act(TouchAction::Kind::CtrlTap, sim::kKeyA);
        }
        break;
    default:
        break;
    }
}

bool TouchControls::down(uint64_t id, double x, double y)
{
    if (Finger* known = find(id))
    {
        dropFinger(*known); // its letting go was never told
    }
    TouchControl control = at(x, y);
    if (hidden_ && !inMenu(control) && control != TouchControl::Menu)
    {
        hidden_ = false;
        control = at(x, y);
    }
    bool swallowed = false; // the controls' finger that does nothing more
    if (popup_ != Popup::None && control != TouchControl::Menu && control != TouchControl::Modes &&
        control != TouchControl::View)
    {
        if (control == TouchControl::None && panel().contains(x, y, 0.0))
        {
            swallowed = true; // between the list's buttons
        }
        else if (!ofList(control))
        {
            popup_ = Popup::None;
            if (control == TouchControl::None && !(flightShown() && layout_.inStickPart(x, y)))
            {
                swallowed = true; // the touch beside the list only closes it
            }
        }
    }
    if (control == TouchControl::None && flightShown() && !swallowed)
    {
        if (layout_.inStickPart(x, y) && holding(TouchControl::Stick) == nullptr)
        {
            control = TouchControl::Stick;
        }
        else if (flight_.view == ViewKind::Cockpit && y < layout_.area().height / 2.0)
        {
            control = TouchControl::Head;
        }
    }
    if (control == TouchControl::None && !swallowed)
    {
        return false;
    }
    if (control != TouchControl::Head && !swallowed && holding(control) != nullptr)
    {
        control = TouchControl::None; // a second finger on the same control
    }
    for (Finger& finger : fingers_)
    {
        if (!finger.used)
        {
            finger = {};
            finger.used = true;
            finger.inside = true;
            finger.control = control;
            finger.id = id;
            finger.startX = finger.x = x;
            finger.startY = finger.y = y;
            pressed(control);
            return true;
        }
    }
    return true;
}

void TouchControls::moveThrottle(double by)
{
    // The lever's way in units; at the stop a push further has to be earned.
    const double way = (box(TouchControl::Throttle).halfHigh / layout_.unit() - kThumbHalf) * 2.0;
    if (way <= 0.0)
    {
        return;
    }
    if (by > 0.0 && lever_ <= kStopAt)
    {
        const double toStop = (kStopAt - lever_) * way;
        if (by <= toStop)
        {
            lever_ += by / way;
            return;
        }
        lever_ = kStopAt;
        pushed_ += by - toStop;
        if (pushed_ <= kStopPush)
        {
            return;
        }
        by = pushed_ - kStopPush;
        pushed_ = 0.0;
    }
    else if (pushed_ > 0.0 && by < 0.0)
    {
        // Back from the push first.
        pushed_ += by;
        if (pushed_ >= 0.0)
        {
            return;
        }
        by = pushed_;
        pushed_ = 0.0;
    }
    lever_ = clampTo(lever_ + by / way, 0.0, 1.0);
}

void TouchControls::moveHead(Finger& finger)
{
    const double step = kHeadStep * layout_.unit();
    // The picture goes with the finger: to the right the head turns left.
    for (; finger.x - finger.startX >= step; finger.startX += step)
    {
        act(TouchAction::Kind::Tap, sim::kKeyNum4);
    }
    for (; finger.x - finger.startX <= -step; finger.startX -= step)
    {
        act(TouchAction::Kind::Tap, sim::kKeyNum6);
    }
    for (; finger.y - finger.startY >= step; finger.startY += step)
    {
        act(TouchAction::Kind::Tap, sim::kKeyNum8);
    }
    for (; finger.y - finger.startY <= -step; finger.startY -= step)
    {
        act(TouchAction::Kind::Tap, sim::kKeyNum2);
    }
}

bool TouchControls::move(uint64_t id, double x, double y)
{
    Finger* finger = find(id);
    if (finger == nullptr)
    {
        return false;
    }
    const double unit = layout_.unit();
    const double byY = y - finger->y;
    finger->x = x;
    finger->y = y;
    if (absolute(x - finger->startX) > kTapWithin * unit || absolute(y - finger->startY) > kTapWithin * unit)
    {
        finger->moved = true;
    }
    switch (finger->control)
    {
    case TouchControl::Throttle:
        moveThrottle(-byY / unit);
        break;
    case TouchControl::Rudder:
    {
        const TouchBox& bar = box(TouchControl::Rudder);
        const double way = bar.halfWide - bar.halfHigh;
        fingerRudder_ = way > 0.0 ? clampTo((x - finger->startX) / way, -1.0, 1.0) : 0.0;
        axes();
        break;
    }
    case TouchControl::Stick:
    {
        const double way = box(TouchControl::Stick).halfWide * kStickWay;
        fingerX_ = way > 0.0 ? clampTo((x - finger->startX) / way, -1.0, 1.0) : 0.0;
        fingerY_ = way > 0.0 ? clampTo((y - finger->startY) / way, -1.0, 1.0) : 0.0;
        axes();
        break;
    }
    case TouchControl::Head:
        moveHead(*finger);
        break;
    default:
    {
        // From the view's button (held until its list opened) or along a list: the item under the finger.
        if (popup_ != Popup::None)
        {
            const TouchControl under = at(x, y);
            const bool fromList = finger->control == TouchControl::View || finger->control == TouchControl::Modes ||
                                  popupOf(finger->control) == Popup::Views;
            if (ofList(under) && fromList && popup_ != Popup::Menu && under != finger->control &&
                holding(under) == nullptr)
            {
                finger->control = under;
                finger->startX = x;
                finger->startY = y;
                finger->heldUs = 0.0;
            }
        }
        // Fire and the others held stay held wherever the finger slides; a choice slid away from is given up.
        const ControlKey* key = keyOf(finger->control);
        finger->inside = (key != nullptr && key->held) || box(finger->control).contains(x, y, kHoldReach * unit);
        break;
    }
    }
    return true;
}

void TouchControls::dropFinger(Finger& finger)
{
    const TouchControl control = finger.control;
    finger = {};
    released(control);
}

bool TouchControls::up(uint64_t id)
{
    Finger* finger = find(id);
    if (finger == nullptr)
    {
        return false;
    }
    const Finger was = *finger;
    dropFinger(*finger);
    if (was.control == TouchControl::Head)
    {
        if (was.moved || was.heldUs > kTapUs)
        {
            sinceTapUs_ = 1e12;
            return true;
        }
        if (flight_.hudAhead && layout_.onHud(was.x, was.y))
        {
            popup_ = Popup::Modes; // looking ahead already: two taps have nothing to do here
            sinceTapUs_ = 1e12;
            return true;
        }
        const double near = kTapsWithin * layout_.unit();
        if (sinceTapUs_ <= kDoubleTapUs && absolute(was.x - tapX_) <= near && absolute(was.y - tapY_) <= near)
        {
            act(TouchAction::Kind::Tap, sim::kKeyNum5);
            sinceTapUs_ = 1e12;
        }
        else
        {
            sinceTapUs_ = 0.0;
            tapX_ = was.x;
            tapY_ = was.y;
        }
        return true;
    }
    if (was.control == TouchControl::View && was.heldUs >= kListUs)
    {
        return true; // its list opened under the finger and stays
    }
    if (was.inside && shown(was.control))
    {
        chosen(was.control);
    }
    return true;
}

void TouchControls::clear()
{
    for (Finger& finger : fingers_)
    {
        if (finger.used)
        {
            dropFinger(finger);
        }
    }
    keys_ = {};
    keyX_ = 0.0;
    keyY_ = 0.0;
    keyRudder_ = 0.0;
    popup_ = Popup::None;
    sinceTapUs_ = 1e12;
    axes();
}

void TouchControls::advance(double us)
{
    us = clampTo(us, 0.0, 1000000.0);
    sinceTapUs_ += us;
    for (Finger& finger : fingers_)
    {
        if (!finger.used)
        {
            continue;
        }
        finger.heldUs += us;
        if (finger.control == TouchControl::View && popup_ != Popup::Views && finger.inside && finger.heldUs >= kListUs)
        {
            popup_ = Popup::Views;
        }
        if (finger.control == TouchControl::Eject && finger.inside && finger.heldUs >= kEjectUs)
        {
            dropFinger(finger);
            popup_ = Popup::None;
            act(TouchAction::Kind::CtrlTap, sim::kKeyE);
        }
    }

    // The keyboard's stick and rudder: towards the side held, back to the middle when let go.
    const double seconds = us / 1000000.0;
    const auto held = [this](TouchKey key) { return keys_[static_cast<size_t>(key)]; };
    const auto follow = [seconds](double& axis, bool less, bool more)
    {
        const double target = (more ? 1.0 : 0.0) - (less ? 1.0 : 0.0);
        const double step = seconds / (target == 0.0 ? kKeyBack : kKeyOut);
        axis = axis < target ? clampTo(axis + step, -1.0, target) : clampTo(axis - step, target, 1.0);
    };
    follow(keyX_, held(TouchKey::StickLeft), held(TouchKey::StickRight));
    follow(keyY_, held(TouchKey::StickUp), held(TouchKey::StickDown));
    follow(keyRudder_, held(TouchKey::RudderLeft), held(TouchKey::RudderRight));
    const double throttle = (held(TouchKey::ThrottleUp) ? 1.0 : 0.0) - (held(TouchKey::ThrottleDown) ? 1.0 : 0.0);
    lever_ = clampTo(lever_ + throttle * seconds / kKeyThrottle, 0.0, 1.0);
    axes();
}

void TouchControls::axes()
{
    stickX_ = clampTo(past(fingerX_, kStickQuiet) + keyX_, -1.0, 1.0);
    stickY_ = clampTo(past(fingerY_, kStickQuiet) + keyY_, -1.0, 1.0);
    rudder_ = clampTo(past(fingerRudder_, kRudderQuiet) + keyRudder_, -1.0, 1.0);
}

bool TouchControls::middle(TouchControl control, double& x, double& y) const
{
    if (control == TouchControl::Head)
    {
        // Free of every control: a little above the picture's middle.
        x = layout_.area().width / 2.0;
        y = layout_.area().height * 0.4;
        return flightShown() && flight_.view == ViewKind::Cockpit;
    }
    if (control == TouchControl::None || !shown(control))
    {
        return false;
    }
    const TouchBox& of = box(control);
    x = of.x;
    y = of.y;
    return true;
}

int32_t TouchControls::throttle() const
{
    if (lever_ <= kStopAt)
    {
        return static_cast<int32_t>(lever_ / kStopAt * kThrottleMilitary + 0.5);
    }
    const double burning = (lever_ - kStopAt) / (1.0 - kStopAt);
    // A little past the least: a joystick's reading is coarser than the throttle's value.
    constexpr int32_t kLeast = kThrottleAfterburner + 2;
    return kLeast + static_cast<int32_t>(burning * (kThrottleFull - kLeast) + 0.5);
}

TouchReading TouchControls::reading() const
{
    TouchReading r;
    r.x = readingOf(stickX_);
    r.y = readingOf(stickY_);
    r.rudder = readingOf(rudder_);
    // The slider forward reads low: 0 the whole throttle, the most none (the default calibration's).
    r.throttle = static_cast<int16_t>(((kThrottleFull - throttle()) * data::kJoystickReadingMost + kThrottleFull / 2) /
                                      kThrottleFull);
    return r;
}

void TouchControls::hide()
{
    if (hidden_)
    {
        return;
    }
    for (Finger& finger : fingers_)
    {
        if (finger.used && finger.control != TouchControl::Menu && !inMenu(finger.control))
        {
            dropFinger(finger);
        }
    }
    if (popup_ != Popup::Menu)
    {
        popup_ = Popup::None;
    }
    hidden_ = true;
}

void TouchControls::key(TouchKey key, bool pressed)
{
    keys_[static_cast<size_t>(key)] = pressed;
}

void TouchControls::throttleDetent(bool up)
{
    // The game's own detents: idle, the military power, the afterburner's least, the whole.
    constexpr double kIdle = kStopAt * 0x333 / kThrottleMilitary;
    constexpr double kDetents[] = {0.0, kIdle, kStopAt, kStopAt + 0.005, 1.0};
    constexpr double kSame = 0.001;
    if (up)
    {
        for (const double detent : kDetents)
        {
            if (detent > lever_ + kSame)
            {
                lever_ = detent;
                return;
            }
        }
        return;
    }
    for (size_t i = sizeof(kDetents) / sizeof(kDetents[0]); i-- > 0;)
    {
        if (kDetents[i] < lever_ - kSame)
        {
            lever_ = kDetents[i];
            return;
        }
    }
}

// ---- the keys' times

void TouchKeys::push(uint16_t place, bool pressed)
{
    if (pendingCount_ < kPending)
    {
        pending_[pendingCount_++] = {place, pressed};
    }
}

void TouchKeys::add(const TouchAction& action)
{
    switch (action.kind)
    {
    case TouchAction::Kind::Press:
        push(action.place, true);
        break;
    case TouchAction::Kind::Release:
        push(action.place, false);
        break;
    case TouchAction::Kind::Tap:
        push(action.place, true);
        push(action.place, false);
        break;
    case TouchAction::Kind::CtrlTap:
        push(sim::kKeyCtrl, true);
        push(action.place, true);
        push(action.place, false);
        push(sim::kKeyCtrl, false);
        break;
    case TouchAction::Kind::NextPicture:
        break;
    }
}

namespace
{
// The keys whose buttons the game copies once a step (sim.md "The pilot's controls").
bool countsInAStep(uint16_t place)
{
    return place == sim::kKeySpace || place == sim::kKeyTab || place == sim::kKeyGrave || place == sim::kKeyBackspace ||
           place == sim::kKeyW;
}
} // namespace

size_t TouchKeys::take(uint32_t step, bool still, std::span<Given> given)
{
    size_t count = 0;
    size_t kept = 0;
    std::array<uint16_t, 16> waiting{}; // the keys whose next ones wait with them
    size_t waitingCount = 0;
    for (size_t i = 0; i < pendingCount_; ++i)
    {
        const Given event = pending_[i];
        Held* held = nullptr;
        for (Held& h : held_)
        {
            if (h.used && h.place == event.place)
            {
                held = &h;
            }
        }
        bool wait = count == given.size();
        for (size_t w = 0; w < waitingCount; ++w)
        {
            wait = wait || waiting[w] == event.place;
        }
        if (!wait && !event.pressed)
        {
            if (held == nullptr)
            {
                continue; // its press was dropped
            }
            wait = !still && countsInAStep(event.place) && held->step == step;
        }
        if (wait)
        {
            pending_[kept++] = event;
            if (waitingCount < waiting.size())
            {
                waiting[waitingCount++] = event.place;
            }
            continue;
        }
        if (event.pressed)
        {
            for (Held& h : held_)
            {
                if (held == nullptr && !h.used)
                {
                    held = &h;
                }
            }
            if (held == nullptr)
            {
                continue;
            }
            *held = {event.place, step, true};
        }
        else
        {
            held->used = false;
        }
        given[count++] = event;
    }
    pendingCount_ = kept;
    return count;
}

void TouchKeys::clear()
{
    pendingCount_ = 0;
    for (const Held& h : held_)
    {
        if (h.used)
        {
            push(h.place, false);
        }
    }
}

} // namespace reborn::scene
