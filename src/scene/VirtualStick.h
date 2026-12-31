// The virtual joystick of the controls that are no joystick (.claude/docs/touch.md "The virtual joystick"): the
// fingers, a gamepad and the keyboard's flying keys beside them move one stick, one rudder and one throttle's lever,
// which reach the simulation as a joystick's readings. No platform.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace reborn::scene
{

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

class VirtualStick
{
public:
    // The throttle's values, as the simulation's: the most without the afterburner, the least with it, the whole.
    static constexpr int32_t kThrottleMilitary = 0xDE8;
    static constexpr int32_t kThrottleAfterburner = 0xEA6;
    static constexpr int32_t kThrottleFull = 0x1000;
    // The throttle's stop on its lever's way.
    static constexpr double kStopAt = 0.8;
    // The throttle's whole way by a key or by a gamepad's trigger pulled whole, in seconds.
    static constexpr double kThrottleWay = 2.0;

    // The throttle's lever at the military power (a start in the air) or idle (on the ground).
    void startThrottle(bool military);

    // The lever, 0..1 of its way.
    double lever() const
    {
        return lever_;
    }

    void setLever(double lever);
    // The lever where the simulation's throttle stands (between the military power and the afterburner: the stop).
    void setThrottle(int32_t throttle);

    // The stick and the rudder by the fingers and by the gamepad, each -1..1 (right, back, right); they add up.
    void setFinger(double x, double y);
    void setFingerRudder(double rudder);
    void setGamepad(double x, double y, double rudder);

    // A key of the keyboard that moves an axis, and the throttle's detents (Page Up, Page Down).
    void key(TouchKey key, bool pressed);
    void throttleDetent(bool up);
    // The fingers' and the keys' axes let go at once.
    void clear();
    // The time that went by: the keyboard's stick and lever.
    void advance(double us);

    double x() const
    {
        return x_;
    }

    double y() const
    {
        return y_;
    }

    double rudder() const
    {
        return rudder_;
    }

    // In the simulation's 0..0x1000.
    int32_t throttle() const;
    TouchReading reading() const;

    // An axis of a switch (a key, a button) on by so many seconds: to the side held, back to the middle without one.
    static double follow(double axis, bool less, bool more, double seconds);

private:
    void axes();

    double lever_ = 0.0;
    double fingerX_ = 0.0;
    double fingerY_ = 0.0;
    double fingerRudder_ = 0.0;
    double gamepadX_ = 0.0;
    double gamepadY_ = 0.0;
    double gamepadRudder_ = 0.0;
    double keyX_ = 0.0;
    double keyY_ = 0.0;
    double keyRudder_ = 0.0;
    double x_ = 0.0;
    double y_ = 0.0;
    double rudder_ = 0.0;
    std::array<bool, static_cast<size_t>(TouchKey::Count)> keys_{};
};

} // namespace reborn::scene
