#include "sim/Joystick.h"

#include "core/X86.h"

namespace reborn::sim
{

namespace
{
constexpr int16_t kFullDeflection = 0x1000;

int16_t wrap16(int32_t value)
{
    return static_cast<int16_t>(static_cast<uint16_t>(static_cast<uint32_t>(value)));
}

// A distance past the dead zone over the distance to the end, doubled and squared: 0..0x1000 for 0..the end. A
// distance the 16 bits made negative divides by a distance of 0 or less: the original faults there (a calibration no
// editor writes); here 0. `linear`: the share itself, 0..0x1000 too.
int16_t shareOf(int16_t distance, int16_t end, bool linear)
{
    const core::x86::Division<int32_t> share = core::x86::idiv<int32_t>(int32_t{distance} << 12, int32_t{end});

    if (share.faulted())
    {
        return 0;
    }

    if (linear)
    {
        return static_cast<int16_t>(share.quotient);
    }

    const int32_t doubled = wrap16(int32_t{static_cast<int16_t>(share.quotient)} * 2);

    return wrap16(core::x86::mul(doubled, doubled) >> 14);
}
} // namespace

JoystickAxis joystickAxis(const data::JoystickAxisCalibration& calibration)
{
    return {calibration.centre, calibration.deadZone, wrap16(calibration.centre - calibration.lowest),
            wrap16(calibration.highest - calibration.centre)};
}

int16_t joystickDeflection(const JoystickAxis& axis, int16_t reading, bool linear)
{
    const int16_t offset = wrap16(reading - axis.centre);

    if (int32_t{offset} - axis.deadZone > 0)
    {
        const int16_t distance = wrap16(offset - axis.deadZone);

        if (axis.above < distance)
        {
            return kFullDeflection;
        }

        return shareOf(distance, axis.above, linear);
    }

    if (int32_t{axis.deadZone} + offset > -1)
    {
        return 0;
    }

    const int16_t distance = wrap16(-(int32_t{offset} + axis.deadZone));

    if (axis.below < distance)
    {
        return -kFullDeflection;
    }

    return wrap16(-shareOf(distance, axis.below, linear));
}

data::JoystickCalibration joystickCalibrationFor(const JoystickDevice& device)
{
    data::JoystickCalibration calibration = data::defaultJoystickCalibration();
    const int32_t lacks =
        (device.rudder ? 0 : data::kJoystickAxisRudder) | (device.throttle ? 0 : data::kJoystickAxisThrottle);

    calibration.axes = static_cast<uint8_t>(calibration.axes & ~lacks);

    return calibration;
}

JoystickReading joystickRead(const JoystickDevice& device, const JoystickReading& reading)
{
    if (!device.present)
    {
        return {};
    }

    JoystickReading read = reading;

    read.rudder = device.rudder ? reading.rudder : int16_t{0};
    read.throttle = device.throttle ? reading.throttle : int16_t{0};
    read.buttons = static_cast<uint8_t>(reading.buttons & 0xF);

    return read;
}

namespace
{
bool hasAxis(uint32_t axisCount, int8_t axis)
{
    return axis >= 0 && static_cast<uint32_t>(axis) < axisCount;
}

int16_t readingOf(std::span<const int16_t> axes, int8_t axis, bool inverted)
{
    if (axis < 0 || static_cast<size_t>(axis) >= axes.size())
    {
        return 0;
    }

    const int16_t reading = static_cast<int16_t>((int32_t{axes[static_cast<size_t>(axis)]} + 0x8000) >> 2);

    return inverted ? static_cast<int16_t>(data::kJoystickReadingMost - reading) : reading;
}
} // namespace

JoystickDevice joystickDeviceOf(uint32_t axisCount, const JoystickAxisMap& map)
{
    JoystickDevice device;

    device.present = hasAxis(axisCount, map.x) && hasAxis(axisCount, map.y);
    device.throttle = device.present && hasAxis(axisCount, map.throttle);
    device.rudder = device.present && hasAxis(axisCount, map.rudder);

    return device;
}

JoystickReading joystickReadingOf(std::span<const int16_t> axes, uint32_t pressed, const JoystickAxisMap& map)
{
    return {readingOf(axes, map.x, map.invertX), readingOf(axes, map.y, map.invertY),
            readingOf(axes, map.rudder, map.invertRudder), readingOf(axes, map.throttle, map.invertThrottle),
            static_cast<uint8_t>(pressed & 0xF)};
}

} // namespace reborn::sim
