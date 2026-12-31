#include "app/FlightGamepad.h"

#include "app/VirtualJoystick.h"
#include "platform/Platform.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <string_view>
#include <utility>

namespace reborn::app
{

namespace
{
using scene::GamepadButton;

struct ButtonName
{
    std::string_view name; // in a script
    GamepadButton button;
    uint32_t platform; // platform::GamepadState::Button
};

constexpr ButtonName kButtons[] = {
    {"a", GamepadButton::A, platform::GamepadState::kSouth},
    {"b", GamepadButton::B, platform::GamepadState::kEast},
    {"x", GamepadButton::X, platform::GamepadState::kWest},
    {"y", GamepadButton::Y, platform::GamepadState::kNorth},
    {"lb", GamepadButton::LeftShoulder, platform::GamepadState::kLeftShoulder},
    {"rb", GamepadButton::RightShoulder, platform::GamepadState::kRightShoulder},
    {"ls", GamepadButton::LeftStick, platform::GamepadState::kLeftStick},
    {"rs", GamepadButton::RightStick, platform::GamepadState::kRightStick},
    {"up", GamepadButton::Up, platform::GamepadState::kUp},
    {"down", GamepadButton::Down, platform::GamepadState::kDown},
    {"left", GamepadButton::Left, platform::GamepadState::kLeft},
    {"right", GamepadButton::Right, platform::GamepadState::kRight},
    {"back", GamepadButton::Back, platform::GamepadState::kBack},
    {"start", GamepadButton::Start, platform::GamepadState::kStart},
};

bool readWhole(std::string_view text, int32_t least, int32_t most, int32_t& out)
{
    const char* const end = text.data() + text.size();
    const auto [at, wrong] = std::from_chars(text.data(), end, out);

    return !text.empty() && wrong == std::errc() && at == end && out >= least && out <= most;
}

bool readEntry(std::string_view text, GamepadEntry& entry)
{
    int32_t number = 0;

    if (const size_t plus = text.find('+'); plus != std::string_view::npos)
    {
        if (!readWhole(text.substr(plus + 1), 1, 100000000, number))
        {
            return false;
        }

        entry.held = number;
        text = text.substr(0, plus);
    }

    const size_t equals = text.find('=');
    const std::string_view values = equals == std::string_view::npos ? std::string_view() : text.substr(equals + 1);

    text = text.substr(0, equals);

    const size_t at = text.find('@');

    if (at == std::string_view::npos || !readWhole(text.substr(at + 1), 0, 100000000, number))
    {
        return false;
    }

    entry.picture = number;

    const std::string_view name = text.substr(0, at);

    if (name == "stick" || name == "look")
    {
        entry.kind = name == "stick" ? GamepadEntry::Kind::Stick : GamepadEntry::Kind::Look;

        const size_t slash = values.find('/');
        int32_t x = 0;
        int32_t y = 0;

        if (slash == std::string_view::npos || !readWhole(values.substr(0, slash), -100, 100, x) ||
            !readWhole(values.substr(slash + 1), -100, 100, y))
        {
            return false;
        }

        entry.x = x / 100.0;
        entry.y = y / 100.0;

        return true;
    }

    if (name == "lt" || name == "rt")
    {
        entry.kind = name == "lt" ? GamepadEntry::Kind::LeftTrigger : GamepadEntry::Kind::RightTrigger;

        if (!readWhole(values, 0, 100, number))
        {
            return false;
        }

        entry.x = number / 100.0;

        return true;
    }

    if (equals != std::string_view::npos)
    {
        return false;
    }

    if (name == "away")
    {
        entry.kind = GamepadEntry::Kind::Away;
        return true;
    }

    for (const ButtonName& button : kButtons)
    {
        if (name == button.name)
        {
            entry.button = scene::gamepadBit(button.button);
            return true;
        }
    }

    return false;
}
} // namespace

bool readGamepadScript(const std::string& script, std::vector<GamepadEntry>& entries)
{
    for (size_t start = 0; start < script.size();)
    {
        const size_t comma = std::min(script.find(',', start), script.size());
        const std::string text = script.substr(start, comma - start);

        start = comma + 1;

        GamepadEntry entry;

        if (!readEntry(text, entry))
        {
            platform::log(
                ("--gamepad-script: '" + text +
                 "' is no button@picture[+pictures], stick@picture=x/y[+pictures], look@picture=x/y[+pictures], "
                 "lt@picture=percent[+pictures], rt@picture=percent[+pictures] or away@picture[+pictures]")
                    .c_str());

            return false;
        }

        entries.push_back(entry);
    }

    return true;
}

scene::GamepadState FlightGamepad::read(int64_t picture)
{
    scene::GamepadState pad;

    if (scripted_)
    {
        pad.connected = true;

        for (const GamepadEntry& entry : script_)
        {
            if (picture < entry.picture || picture >= entry.picture + entry.held)
            {
                continue;
            }

            switch (entry.kind)
            {
            case GamepadEntry::Kind::Button:
                pad.buttons |= entry.button;
                break;

            case GamepadEntry::Kind::Stick:
                pad.leftX = entry.x;
                pad.leftY = entry.y;
                break;

            case GamepadEntry::Kind::Look:
                pad.rightX = entry.x;
                pad.rightY = entry.y;
                break;

            case GamepadEntry::Kind::LeftTrigger:
                pad.leftTrigger = entry.x;
                break;

            case GamepadEntry::Kind::RightTrigger:
                pad.rightTrigger = entry.x;
                break;

            case GamepadEntry::Kind::Away:
                pad.connected = false;
                break;
            }
        }
    }
    else
    {
        platform::GamepadState now;

        platform::gamepadState(now);

        constexpr double kWhole = 32767.0;

        pad.connected = now.connected;
        pad.leftX = now.leftX / kWhole;
        pad.leftY = now.leftY / kWhole;
        pad.rightX = now.rightX / kWhole;
        pad.rightY = now.rightY / kWhole;
        pad.leftTrigger = now.leftTrigger / kWhole;
        pad.rightTrigger = now.rightTrigger / kWhole;

        for (const ButtonName& button : kButtons)
        {
            pad.buttons |= (now.pressed & button.platform) != 0 ? scene::gamepadBit(button.button) : 0u;
        }

        if (pad.connected && !connected_)
        {
            platform::log((std::string("The gamepad: ") + now.name).c_str());
        }
    }

    if (connected_ && !pad.connected)
    {
        platform::log("The gamepad was taken away");
    }

    connected_ = pad.connected;

    for (const ButtonName& button : kButtons)
    {
        pad.buttons &= (assignedButtons_ & button.platform) != 0 ? ~scene::gamepadBit(button.button) : ~0u;
    }

    double* const axes[] = {&pad.leftX, &pad.leftY, &pad.rightX, &pad.rightY, &pad.leftTrigger, &pad.rightTrigger};

    for (size_t i = 0; i < std::size(axes); ++i)
    {
        *axes[i] = (assignedAxes_ >> i & 1) != 0 ? 0.0 : *axes[i];
    }

    held_ &= pad.buttons;
    pad.buttons &= ~held_;

    if (aside_)
    {
        pad = {};
        pad.connected = connected_;
    }

    return pad;
}

void FlightGamepad::start(bool flies, bool inAir, std::vector<GamepadEntry> script, scene::VirtualStick* shared)
{
    on_ = true;
    flies_ = flies;
    script_ = std::move(script);
    scripted_ = !script_.empty();
    shared_ = shared;
    own_.startThrottle(inAir);
    read(0);
}

sim::JoystickReading FlightGamepad::reading(const sim::JoystickReading* real, const sim::JoystickDevice& realHas) const
{
    return virtualReading(shared_ != nullptr ? *shared_ : own_, real, realHas);
}

bool FlightGamepad::key(uint16_t place, bool pressed, bool ctrl)
{
    return alone_ && virtualJoystickKey(own_, place, pressed, ctrl);
}

void FlightGamepad::windowLeft()
{
    own_.clear();
}

void FlightGamepad::refresh(int64_t picture, const sim::World& world, scene::ViewKind view, bool turnsLook, double us,
                            bool joystick)
{
    scene::GamepadFlight flight;

    flight.flies = flies_;
    flight.view = view;
    flight.masterMode = world.keys.masterMode;
    flight.turnsLook = turnsLook;
    controls_.refresh(read(picture), flight, us, stick());

    if (alone_)
    {
        own_.advance(us);
    }

    if (joystick && controls_.movedFlight() && !over_)
    {
        // Taken over from the joystick: the throttle goes on from where that one left it.
        over_ = true;
        stick().setThrottle(world.input.throttle);
    }

    std::array<scene::TouchAction, scene::GamepadControls::kActions> actions{};
    const size_t count = controls_.take(actions);

    for (size_t i = 0; i < count; ++i)
    {
        keys_.add(actions[i]);
    }
}

void FlightGamepad::giveKeys(const sim::World& world, bool byKeys, const std::function<void(uint16_t, bool)>& give)
{
    if (byKeys && flies_)
    {
        std::array<scene::TouchAction, static_cast<size_t>(scene::TouchKey::Count)> actions{};
        const size_t count = byKeys_.frame(world.input, controls_.throttleBy(), stick(), actions);

        for (size_t i = 0; i < count; ++i)
        {
            keys_.add(actions[i]);
        }
    }

    std::array<scene::TouchKeys::Given, scene::TouchKeys::kPending> given{};
    const size_t count = keys_.take(world.clock, world.frameClock.speed == 0, given);

    for (size_t i = 0; i < count; ++i)
    {
        give(given[i].place, given[i].pressed);
        keysGiven_ += given[i].pressed ? 1 : 0;
    }
}

std::string FlightGamepad::summary() const
{
    return "The gamepad: " + std::to_string(keysGiven_) + " keys given";
}

} // namespace reborn::app
