#include "app/VirtualJoystick.h"

#include "data/JoystickCalibration.h"
#include "sim/Keys.h"

namespace reborn::app
{

namespace
{
constexpr uint16_t kExtended = sim::WindowKeys::kExtended;

// The keyboard's keys that fly, by their places.
bool flyingKeyOf(uint16_t place, scene::TouchKey& key)
{
    switch (place)
    {
    case kExtended | 0x48:
        key = scene::TouchKey::StickUp;
        return true;
    case kExtended | 0x50:
        key = scene::TouchKey::StickDown;
        return true;
    case kExtended | 0x4B:
        key = scene::TouchKey::StickLeft;
        return true;
    case kExtended | 0x4D:
        key = scene::TouchKey::StickRight;
        return true;
    case sim::kKeyZ:
        key = scene::TouchKey::RudderLeft;
        return true;
    case sim::kKeyX:
        key = scene::TouchKey::RudderRight;
        return true;
    case sim::kKeyNumPlus:
        key = scene::TouchKey::ThrottleUp;
        return true;
    case sim::kKeyNumMinus:
        key = scene::TouchKey::ThrottleDown;
        return true;
    default:
        return false;
    }
}
} // namespace

sim::JoystickDevice virtualJoystick()
{
    sim::JoystickDevice all;
    all.present = true;
    all.throttle = true;
    all.rudder = true;
    return all;
}

sim::JoystickReading virtualReading(const scene::VirtualStick& stick, const sim::JoystickReading* real,
                                    const sim::JoystickDevice& realHas)
{
    const scene::TouchReading own = stick.reading();
    sim::JoystickReading r;
    r.x = own.x;
    r.y = own.y;
    r.rudder = own.rudder;
    r.throttle = own.throttle;
    if (real != nullptr && realHas.present)
    {
        r.x = real->x;
        r.y = real->y;
        r.buttons = real->buttons;
        r.rudder = realHas.rudder ? real->rudder : r.rudder;
        r.throttle = realHas.throttle ? real->throttle : r.throttle;
    }
    return r;
}

bool virtualJoystickKey(scene::VirtualStick& stick, uint16_t place, bool pressed, bool ctrl)
{
    scene::TouchKey axis{};
    if (flyingKeyOf(place, axis))
    {
        // With Ctrl they are the trims. A key let go goes on to the game too, whatever it was when it was pressed.
        if (!pressed || !ctrl)
        {
            stick.key(axis, pressed);
        }
        return pressed && !ctrl;
    }
    if (pressed && (place == (kExtended | 0x49) || place == (kExtended | 0x51)))
    {
        stick.throttleDetent(place == (kExtended | 0x49));
        return true;
    }
    return false;
}

bool JoystickWatch::moved(const sim::JoystickReading& now)
{
    if (!seen_)
    {
        seen_ = true;
        last_ = now;
        return false;
    }
    // A hand's move, not the device's tremble.
    constexpr int32_t kMoved = data::kJoystickReadingMost / 16;
    const auto far = [](int16_t a, int16_t b) { return a - b > kMoved || b - a > kMoved; };
    const bool moved = far(now.x, last_.x) || far(now.y, last_.y) || far(now.rudder, last_.rudder) ||
                       far(now.throttle, last_.throttle) || (now.buttons & ~last_.buttons) != 0;
    if (moved)
    {
        last_ = now;
    }
    last_.buttons = now.buttons;
    return moved;
}

} // namespace reborn::app
