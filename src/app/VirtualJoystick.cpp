#include "app/VirtualJoystick.h"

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

    if (real != nullptr)
    {
        r.x = realHas.present ? real->x : r.x;
        r.y = realHas.present ? real->y : r.y;
        r.buttons = real->buttons;
        r.rudder = realHas.rudder ? real->rudder : r.rudder;
        r.throttle = realHas.throttle ? real->throttle : r.throttle;

        // The virtual joystick's own axes are always squared, as the original's.
        const int32_t given = (realHas.present ? data::kJoystickAxisX | data::kJoystickAxisY : 0) |
                              (realHas.rudder ? data::kJoystickAxisRudder : 0);

        r.linear = static_cast<uint8_t>(real->linear & given);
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

} // namespace reborn::app
