#include "scene/VirtualStick.h"

#include "data/JoystickCalibration.h"

namespace reborn::scene
{

namespace
{
// The keyboard's stick: the whole way and back, in seconds.
constexpr double kKeyOut = 0.45;
constexpr double kKeyBack = 0.2;
// A little past the afterburner's least: a joystick's reading is coarser than the throttle's value.
constexpr int32_t kLeastBurning = VirtualStick::kThrottleAfterburner + 2;

double clampTo(double v, double low, double high)
{
    return v < low ? low : v > high ? high : v;
}

int16_t readingOf(double axis)
{
    const double at = data::kJoystickReadingCentre * (1.0 + clampTo(axis, -1.0, 1.0));
    const int32_t reading = static_cast<int32_t>(at + 0.5);

    return static_cast<int16_t>(reading > data::kJoystickReadingMost ? data::kJoystickReadingMost : reading);
}
} // namespace

void VirtualStick::startThrottle(bool military)
{
    lever_ = military ? kStopAt : 0.0;
}

void VirtualStick::setLever(double lever)
{
    lever_ = clampTo(lever, 0.0, 1.0);
}

void VirtualStick::setThrottle(int32_t throttle)
{
    if (throttle < kLeastBurning)
    {
        setLever(throttle >= kThrottleMilitary ? kStopAt : kStopAt * throttle / kThrottleMilitary);
        return;
    }

    // Never back on the stop itself: the afterburner stays lit.
    const double burning = static_cast<double>(throttle - kLeastBurning) / (kThrottleFull - kLeastBurning);

    setLever(kStopAt + (1.0 - kStopAt) * clampTo(burning, 0.0001, 1.0));
}

void VirtualStick::setFinger(double x, double y)
{
    fingerX_ = x;
    fingerY_ = y;
    axes();
}

void VirtualStick::setFingerRudder(double rudder)
{
    fingerRudder_ = rudder;
    axes();
}

void VirtualStick::setGamepad(double x, double y, double rudder)
{
    gamepadX_ = x;
    gamepadY_ = y;
    gamepadRudder_ = rudder;
    axes();
}

void VirtualStick::key(TouchKey key, bool pressed)
{
    keys_[static_cast<size_t>(key)] = pressed;
}

void VirtualStick::throttleDetent(bool up)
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

void VirtualStick::clear()
{
    keys_ = {};
    fingerX_ = 0.0;
    fingerY_ = 0.0;
    fingerRudder_ = 0.0;
    keyX_ = 0.0;
    keyY_ = 0.0;
    keyRudder_ = 0.0;
    axes();
}

double VirtualStick::follow(double axis, bool less, bool more, double seconds)
{
    const double target = (more ? 1.0 : 0.0) - (less ? 1.0 : 0.0);
    const double step = seconds / (target == 0.0 ? kKeyBack : kKeyOut);

    return axis < target ? clampTo(axis + step, -1.0, target) : clampTo(axis - step, target, 1.0);
}

void VirtualStick::advance(double us)
{
    const double seconds = us / 1000000.0;
    const auto held = [this](TouchKey key) { return keys_[static_cast<size_t>(key)]; };

    keyX_ = follow(keyX_, held(TouchKey::StickLeft), held(TouchKey::StickRight), seconds);
    keyY_ = follow(keyY_, held(TouchKey::StickUp), held(TouchKey::StickDown), seconds);
    keyRudder_ = follow(keyRudder_, held(TouchKey::RudderLeft), held(TouchKey::RudderRight), seconds);

    const double throttle = (held(TouchKey::ThrottleUp) ? 1.0 : 0.0) - (held(TouchKey::ThrottleDown) ? 1.0 : 0.0);

    lever_ = clampTo(lever_ + throttle * seconds / kThrottleWay, 0.0, 1.0);
    axes();
}

void VirtualStick::axes()
{
    x_ = clampTo(fingerX_ + gamepadX_ + keyX_, -1.0, 1.0);
    y_ = clampTo(fingerY_ + gamepadY_ + keyY_, -1.0, 1.0);
    rudder_ = clampTo(fingerRudder_ + gamepadRudder_ + keyRudder_, -1.0, 1.0);
}

int32_t VirtualStick::throttle() const
{
    if (lever_ <= kStopAt)
    {
        return static_cast<int32_t>(lever_ / kStopAt * kThrottleMilitary + 0.5);
    }

    const double burning = (lever_ - kStopAt) / (1.0 - kStopAt);

    return kLeastBurning + static_cast<int32_t>(burning * (kThrottleFull - kLeastBurning) + 0.5);
}

TouchReading VirtualStick::reading() const
{
    TouchReading r;

    r.x = readingOf(x_);
    r.y = readingOf(y_);
    r.rudder = readingOf(rudder_);

    // The slider forward reads low: 0 the whole throttle, the most none (the default calibration's).
    r.throttle = static_cast<int16_t>(((kThrottleFull - throttle()) * data::kJoystickReadingMost + kThrottleFull / 2) /
                                      kThrottleFull);

    return r;
}

} // namespace reborn::scene
