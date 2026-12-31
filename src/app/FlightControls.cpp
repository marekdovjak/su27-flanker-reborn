#include "app/FlightControls.h"

#include <algorithm>
#include <charconv>
#include <string_view>
#include <utility>

namespace reborn::app
{

using Kind = data::DeviceControl::Kind;

namespace
{
bool readWhole(std::string_view text, int64_t least, int64_t most, int64_t& out)
{
    const char* const end = text.data() + text.size();
    const auto [at, wrong] = std::from_chars(text.data(), end, out);

    return !text.empty() && wrong == std::errc() && at == end && out >= least && out <= most;
}

bool readEntry(std::string_view text, DeviceEntry& entry)
{
    int64_t number = 0;
    const size_t at = text.find('@');

    if (at == std::string_view::npos)
    {
        return false;
    }

    entry.control = data::deviceControlOf(text.substr(0, at));
    text = text.substr(at + 1);

    if (const size_t plus = text.find('+'); plus != std::string_view::npos)
    {
        if (!readWhole(text.substr(plus + 1), 1, 100000000, number))
        {
            return false;
        }

        entry.held = number;
        text = text.substr(0, plus);
    }

    if (const size_t equals = text.find('='); equals != std::string_view::npos)
    {
        if (entry.control.kind != Kind::Axis || !readWhole(text.substr(equals + 1), -100, 100, number))
        {
            return false;
        }

        entry.percent = static_cast<int32_t>(number);
        text = text.substr(0, equals);
    }

    if (entry.control.kind == Kind::None || !readWhole(text, 0, 100000000, number))
    {
        return false;
    }

    entry.picture = number;

    return data::deviceHas(scriptedDevice({}, 0), entry.control);
}
} // namespace

bool readDeviceScript(const std::string& script, std::vector<DeviceEntry>& entries, std::string& wrong)
{
    for (size_t start = 0; start < script.size();)
    {
        const size_t comma = std::min(script.find(',', start), script.size());
        const std::string text = script.substr(start, comma - start);

        start = comma + 1;

        DeviceEntry entry;

        if (!readEntry(text, entry))
        {
            wrong = text;
            return false;
        }

        entries.push_back(entry);
    }

    return true;
}

data::DeviceState scriptedDevice(std::span<const DeviceEntry> entries, int64_t picture)
{
    data::DeviceState device;

    device.name = "The script's joystick";
    device.axisCount = 4;
    device.buttonCount = 16;
    device.hatCount = 1;

    for (const DeviceEntry& entry : entries)
    {
        if (picture < entry.picture || picture >= entry.picture + entry.held)
        {
            continue;
        }

        const size_t number = entry.control.number;

        switch (entry.control.kind)
        {
        case Kind::Button:
            device.pressed |= uint64_t{1} << number;
            break;
        case Kind::Hat:
            device.hats[number] = static_cast<uint8_t>(device.hats[number] | entry.control.side);
            break;
        case Kind::Axis:
            device.axes[number] = static_cast<int16_t>(entry.percent * 32767 / 100);
            break;
        case Kind::AxisLow:
            device.axes[number] = -32767;
            break;
        case Kind::AxisHigh:
            device.axes[number] = 32767;
            break;
        case Kind::None:
            break;
        }
    }

    return device;
}

std::vector<std::string> FlightControls::takeNews()
{
    return std::exchange(news_, {});
}

void FlightControls::meet(std::span<const data::DeviceState> devices, ControlKeys& keys)
{
    const auto same = [](const Known& known, const data::DeviceState& device) { return known.id == device.id; };

    if (!std::exchange(fresh_, false) && std::equal(known_.begin(), known_.end(), devices.begin(), devices.end(), same))
    {
        return;
    }

    // Whatever a device held is let go: another one may lie in its place now.
    for (size_t d = 0; d < known_.size(); ++d)
    {
        for (size_t b = 0; b < profiles_[d].count; ++b)
        {
            if (known_[d].held[b])
            {
                keys.release(profiles_[d].bindings[b].function);
            }
        }

        const bool stays = std::any_of(devices.begin(), devices.end(),
                                       [&](const data::DeviceState& device) { return device.id == known_[d].id; });

        if (!stays)
        {
            news_.push_back("Taken away: " + std::string(profiles_[d].nameText()));
        }
    }

    const std::vector<Known> before = std::move(known_);

    known_.assign(devices.size(), {});
    profiles_.assign(devices.size(), {});
    data::connectedProfiles(controls_, devices, axes_, profiles_);
    sources_ = {};
    padButtons_ = 0;
    padAxes_ = 0;

    bool pad = false;

    for (size_t d = 0; d < devices.size(); ++d)
    {
        known_[d].id = devices[d].id;

        const data::DeviceProfile& profile = profiles_[d];
        const bool firstPad = devices[d].id.gamepad && !pad;

        pad = pad || firstPad;

        for (size_t b = 0; b < profile.count; ++b)
        {
            const data::DeviceControl& control = profile.bindings[b].control;
            const bool axis =
                control.kind == Kind::Axis || control.kind == Kind::AxisLow || control.kind == Kind::AxisHigh;

            known_[d].last[b] =
                axis && data::deviceHas(devices[d], control) ? devices[d].axes[control.number] : int16_t{0};

            // One held as it comes (since the menu) does nothing until it is pressed anew.
            known_[d].held[b] = false;
            known_[d].next[b] = data::deviceControlHeld(devices[d], control) ? UINT64_MAX : 0;

            if (firstPad && control.number < 32)
            {
                (axis ? padAxes_ : padButtons_) |= 1u << control.number;
            }
        }

        const bool was =
            std::any_of(before.begin(), before.end(), [&](const Known& k) { return k.id == devices[d].id; });

        if (!was)
        {
            news_.push_back((devices[d].id.gamepad ? "The gamepad: " : "The joystick: ") +
                            std::string(devices[d].name) + ", " + std::to_string(devices[d].axisCount) + " axes, " +
                            std::to_string(devices[d].buttonCount) + " buttons, " +
                            std::to_string(devices[d].hatCount) + (devices[d].hatCount == 1 ? " hat, " : " hats, ") +
                            std::to_string(profile.count) + " controls assigned");
        }
    }
}

void FlightControls::letGo(ControlKeys& keys)
{
    for (size_t d = 0; d < known_.size(); ++d)
    {
        for (size_t b = 0; b < profiles_[d].count; ++b)
        {
            if (known_[d].held[b])
            {
                known_[d].held[b] = false;
                known_[d].next[b] = UINT64_MAX;
                keys.release(profiles_[d].bindings[b].function);
            }
        }
    }
}

void FlightControls::readAxes(std::span<const data::DeviceState> devices, bool joysticks)
{
    // A hand's move, not the device's tremble.
    constexpr int32_t kMoved = 65536 / 16;

    device_ = {};
    padDevice_ = {};
    reading_ = {};
    stick_ = false;

    std::array<bool, data::kAxisFunctions> has{};
    std::array<bool, data::kAxisFunctions> byPad{};
    std::array<int16_t, data::kAxisFunctions> readings = rest_;

    for (size_t function = 0; function < data::kAxisFunctions; ++function)
    {
        Source& source = sources_[function];

        for (size_t d = 0; d < devices.size(); ++d)
        {
            for (size_t b = 0; b < profiles_[d].count; ++b)
            {
                const data::DeviceBinding& binding = profiles_[d].bindings[b];

                if (binding.function != function || !data::deviceHas(devices[d], binding.control) ||
                    (!joysticks && !devices[d].id.gamepad))
                {
                    continue;
                }

                stick_ =
                    stick_ || (!devices[d].id.gamepad && (function == data::kAxisRoll || function == data::kAxisPitch));

                const int16_t now = devices[d].axes[binding.control.number];
                int16_t& last = known_[d].last[b];
                const bool hand = now - last > kMoved || last - now > kMoved;

                last = hand ? now : last;
                moved_ = moved_ || (hand && !aside_ && !devices[d].id.gamepad);

                if (hand || !source.any)
                {
                    source = {d, b, true};
                }
            }
        }

        if (source.any)
        {
            const data::DeviceBinding& binding = profiles_[source.device].bindings[source.binding];

            has[function] = true;
            byPad[function] = devices[source.device].id.gamepad;

            const bool lever = function == data::kAxisThrottle;

            if (!aside_)
            {
                readings[function] =
                    data::tunedReading(binding.tuning, devices[source.device].axes[binding.control.number], lever);
                rest_[function] = lever ? readings[function] : data::kJoystickReadingCentre;
            }
        }
    }

    device_.present = has[data::kAxisRoll] || has[data::kAxisPitch];
    device_.rudder = has[data::kAxisRudder];
    device_.throttle = has[data::kAxisThrottle];
    padDevice_.present = byPad[data::kAxisRoll] || byPad[data::kAxisPitch];
    padDevice_.rudder = byPad[data::kAxisRudder];
    padDevice_.throttle = byPad[data::kAxisThrottle];
    reading_.x = readings[data::kAxisRoll];
    reading_.y = readings[data::kAxisPitch];
    reading_.rudder = readings[data::kAxisRudder];
    reading_.throttle = readings[data::kAxisThrottle];

    const auto linear = [&](size_t function, data::JoystickAxisBit axis)
    {
        const Source& source = sources_[function];
        const bool is = source.any && profiles_[source.device].bindings[source.binding].tuning.linear;

        return static_cast<uint8_t>(is ? axis : 0);
    };

    reading_.linear = static_cast<uint8_t>(linear(data::kAxisRoll, data::kJoystickAxisX) |
                                           linear(data::kAxisPitch, data::kJoystickAxisY) |
                                           linear(data::kAxisRudder, data::kJoystickAxisRudder));
}

void FlightControls::refresh(std::span<const data::DeviceState> devices, uint64_t us, bool listens, bool joysticks,
                             ControlKeys& keys)
{
    moved_ = false;
    meet(devices, keys);
    readAxes(devices, joysticks);

    for (size_t d = 0; d < devices.size(); ++d)
    {
        Known& known = known_[d];

        for (size_t b = 0; b < profiles_[d].count; ++b)
        {
            const data::DeviceBinding& binding = profiles_[d].bindings[b];

            if (binding.control.kind == Kind::Axis)
            {
                continue;
            }

            const bool now = data::deviceControlHeld(devices[d], binding.control);

            if (!now)
            {
                known.next[b] = 0;

                if (known.held[b])
                {
                    known.held[b] = false;
                    keys.release(binding.function);
                }

                continue;
            }

            if (known.held[b])
            {
                if (listens && us >= known.next[b] && data::controlFunctions()[binding.function].repeats)
                {
                    keys.again(binding.function);
                    known.next[b] = us + kAgainUs;
                }

                continue;
            }

            if (known.next[b] == UINT64_MAX)
            {
                continue;
            }

            if (!listens || (!joysticks && !devices[d].id.gamepad))
            {
                known.next[b] = UINT64_MAX; // pressed for somebody else: nothing until it is pressed anew
                continue;
            }

            known.held[b] = true;
            known.next[b] = us + kAgainFirstUs;
            moved_ = moved_ || !devices[d].id.gamepad;
            keys.press(binding.function);
        }
    }
}

} // namespace reborn::app
