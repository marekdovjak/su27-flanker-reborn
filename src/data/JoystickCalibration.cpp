#include "data/JoystickCalibration.h"

namespace reborn::data
{

namespace
{
// The file's places.
constexpr size_t kAxesAt = 1;
constexpr size_t kButtonsAt = 2;
constexpr size_t kXAt = 0x22;
constexpr size_t kYAt = 0x2A;
constexpr size_t kRudderAt = 0x32;
constexpr size_t kUnknownAt = 0x3A;
constexpr size_t kThrottlePairsAt = 0x3C;
constexpr size_t kThrottleAt = 0x3E;

uint16_t read16(std::span<const uint8_t> bytes, size_t at)
{
    return static_cast<uint16_t>(bytes[at] | bytes[at + 1] << 8);
}

void write16(std::span<uint8_t> bytes, size_t at, uint16_t value)
{
    bytes[at] = static_cast<uint8_t>(value);
    bytes[at + 1] = static_cast<uint8_t>(value >> 8);
}

JoystickAxisCalibration readAxis(std::span<const uint8_t> bytes, size_t at)
{
    return {static_cast<int16_t>(read16(bytes, at)), static_cast<int16_t>(read16(bytes, at + 2)),
            static_cast<int16_t>(read16(bytes, at + 4)), static_cast<int16_t>(read16(bytes, at + 6))};
}

void writeAxis(std::span<uint8_t> bytes, size_t at, const JoystickAxisCalibration& axis)
{
    write16(bytes, at, static_cast<uint16_t>(axis.centre));
    write16(bytes, at + 2, static_cast<uint16_t>(axis.deadZone));
    write16(bytes, at + 4, static_cast<uint16_t>(axis.lowest));
    write16(bytes, at + 6, static_cast<uint16_t>(axis.highest));
}

// The control buttons of the joystick's four (sim's InputButton): the trigger, "next", the gun mode, the air brake.
constexpr std::array<uint16_t, 4> kButtonControls{0x1, 0x2, 0x100, 0x200};
} // namespace

std::optional<JoystickCalibration> readJoystickCalibration(std::span<const uint8_t> file)
{
    if (file.size() != kJoystickCalibrationSize)
    {
        return std::nullopt;
    }

    JoystickCalibration calibration;

    calibration.first = file[0];
    calibration.axes = file[kAxesAt];

    for (size_t i = 0; i < calibration.buttons.size(); ++i)
    {
        calibration.buttons[i] = read16(file, kButtonsAt + 2 * i);
    }

    calibration.x = readAxis(file, kXAt);
    calibration.y = readAxis(file, kYAt);
    calibration.rudder = readAxis(file, kRudderAt);
    calibration.unknown = read16(file, kUnknownAt);
    calibration.throttlePairs = static_cast<int16_t>(read16(file, kThrottlePairsAt));

    for (size_t i = 0; i < calibration.throttle.size(); ++i)
    {
        calibration.throttle[i] = static_cast<int16_t>(read16(file, kThrottleAt + 2 * i));
    }

    return calibration;
}

std::array<uint8_t, kJoystickCalibrationSize> joystickCalibrationBytes(const JoystickCalibration& calibration)
{
    std::array<uint8_t, kJoystickCalibrationSize> bytes{};

    bytes[0] = calibration.first;
    bytes[kAxesAt] = calibration.axes;

    for (size_t i = 0; i < calibration.buttons.size(); ++i)
    {
        write16(bytes, kButtonsAt + 2 * i, calibration.buttons[i]);
    }

    writeAxis(bytes, kXAt, calibration.x);
    writeAxis(bytes, kYAt, calibration.y);
    writeAxis(bytes, kRudderAt, calibration.rudder);
    write16(bytes, kUnknownAt, calibration.unknown);
    write16(bytes, kThrottlePairsAt, static_cast<uint16_t>(calibration.throttlePairs));

    for (size_t i = 0; i < calibration.throttle.size(); ++i)
    {
        write16(bytes, kThrottleAt + 2 * i, static_cast<uint16_t>(calibration.throttle[i]));
    }

    return bytes;
}

JoystickCalibration defaultJoystickCalibration()
{
    JoystickCalibration calibration;

    calibration.axes = kJoystickAxisX | kJoystickAxisY | kJoystickAxisRudder | kJoystickAxisThrottle;

    for (size_t combination = 0; combination < calibration.buttons.size(); ++combination)
    {
        uint16_t controls = 0;

        for (size_t button = 0; button < kButtonControls.size(); ++button)
        {
            controls =
                static_cast<uint16_t>(controls | ((combination >> button & 1) != 0 ? kButtonControls[button] : 0));
        }

        calibration.buttons[combination] = controls;
    }

    const JoystickAxisCalibration whole{kJoystickReadingCentre, 0, 0, kJoystickReadingMost};

    calibration.x = whole;
    calibration.y = whole;
    calibration.rudder = whole;
    calibration.throttlePairs = 2;
    calibration.throttle[0] = 0;
    calibration.throttle[1] = 0x1000;
    calibration.throttle[2] = kJoystickReadingMost;
    calibration.throttle[3] = 0;

    return calibration;
}

} // namespace reborn::data
