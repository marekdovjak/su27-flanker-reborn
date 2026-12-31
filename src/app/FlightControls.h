// The joysticks and gamepads in a window's flight (.claude/docs/controls.md "The devices in a flight"): each device's
// controls made the functions assigned to them, its axes put together as the one joystick the simulation reads.
// Without the platform: it is given the devices' states. Tested alone.
#pragma once

#include "app/ControlKeys.h"
#include "data/Controls.h"
#include "sim/Joystick.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace reborn::app
{

// A device given by a script (`--device-script control@picture[=percent][+pictures]`, for tests): one joystick of four
// axes, sixteen buttons and a hat.
struct DeviceEntry
{
    data::DeviceControl control;
    int32_t percent = 100; // an axis's place
    int64_t picture = 0;
    int64_t held = 2;
};

// The script's entries; false with the wrong one in `wrong`.
bool readDeviceScript(const std::string& script, std::vector<DeviceEntry>& entries, std::string& wrong);
data::DeviceState scriptedDevice(std::span<const DeviceEntry> entries, int64_t picture);

class FlightControls
{
public:
    // The first repeat of a function held on a device, and each next one.
    static constexpr uint64_t kAgainFirstUs = 300000;
    static constexpr uint64_t kAgainUs = 80000;

    FlightControls(const data::Controls& controls, const data::UsualAxes& axes) : controls_(controls), axes_(axes) {}

    // The devices as they are now, at every refresh: what was pressed and let go since the last one into `keys`.
    // `listens`: false while the controls are somebody else's (a page over the flight): nothing new is pressed.
    // `joysticks`: false when the joysticks are not to be read, only gamepads.
    void refresh(std::span<const data::DeviceState> devices, uint64_t us, bool listens, bool joysticks,
                 ControlKeys& keys);

    // The window was left: what the devices hold is let go in the game now (the system tells of no button's letting go
    // there), and does nothing until it is pressed anew.
    void letGo(ControlKeys& keys);

    // The assignments are others: what is held is let go at the next refresh, and the devices are met anew.
    void changed()
    {
        fresh_ = true;
    }

    // The axes are somebody else's (the page that assigns them): the stick and the rudder in their middle, the
    // throttle as it was.
    void setAside(bool aside)
    {
        aside_ = aside;
    }

    // The flight's joystick as the devices give it: which axes there are, their readings.
    const sim::JoystickDevice& device() const
    {
        return device_;
    }

    const sim::JoystickReading& reading() const
    {
        return reading_;
    }

    bool anyAxis() const
    {
        return device_.present || device_.throttle || device_.rudder;
    }

    // A joystick gives the stick: the flight has a real joystick. A gamepad's assigned stick alone is none: it lies
    // over the pad's own virtual joystick, as pedals or a lever alone do (gamepad.md).
    bool stick() const
    {
        return stick_;
    }

    // Of `device()`, the axes a gamepad gives now: they stay the flight's while the pad's own layout flies in a
    // joystick's place.
    const sim::JoystickDevice& padDevice() const
    {
        return padDevice_;
    }

    // A button, a hat or an axis of a joystick was moved by a hand at the last refresh.
    bool moved() const
    {
        return moved_;
    }

    // Of the first gamepad: what is assigned, so no more its layout's (gamepad.md): bits of the buttons, of the axes.
    uint32_t padButtons() const
    {
        return padButtons_;
    }

    uint32_t padAxes() const
    {
        return padAxes_;
    }

    // One line a device, for the log, when the devices changed at the last refresh.
    std::vector<std::string> takeNews();

private:
    struct Known
    {
        data::DeviceId id;
        std::array<bool, data::DeviceProfile::kMostBindings> held{};
        std::array<uint64_t, data::DeviceProfile::kMostBindings> next{};
        std::array<int16_t, data::DeviceProfile::kMostBindings> last{};
    };

    void meet(std::span<const data::DeviceState> devices, ControlKeys& keys);
    void readAxes(std::span<const data::DeviceState> devices, bool joysticks);

    const data::Controls& controls_;
    data::UsualAxes axes_;
    std::vector<data::DeviceProfile> profiles_;
    std::vector<Known> known_;

    struct Source
    {
        size_t device = 0;
        size_t binding = 0;
        bool any = false;
    };

    std::array<Source, data::kAxisFunctions> sources_{}; // the one moved last of each axis
    sim::JoystickDevice device_;
    sim::JoystickDevice padDevice_;
    sim::JoystickReading reading_;
    bool stick_ = false;
    bool moved_ = false;
    bool fresh_ = false;
    bool aside_ = false;
    // What an axis without a device reads: at first nothing; once it had one, the middle, the throttle's last place.
    std::array<int16_t, data::kAxisFunctions> rest_{data::kJoystickReadingCentre, data::kJoystickReadingCentre, 0, 0};
    uint32_t padButtons_ = 0;
    uint32_t padAxes_ = 0;
    std::vector<std::string> news_;
};

} // namespace reborn::app
