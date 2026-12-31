#include "app/PageInput.h"

#include <array>

namespace reborn::app
{

using ui::Direction;
using ui::Input;

namespace
{
constexpr uint16_t kScanBackspace = 0x0E;
constexpr uint16_t kScanTab = 0x0F;
constexpr uint16_t kScanEnter = 0x1C;
constexpr uint16_t kScanLeftShift = 0x2A;
constexpr uint16_t kScanRightShift = 0x36;
constexpr uint16_t kScanSpace = 0x39;
constexpr uint16_t kScanNumpadEnter = platform::kScanCodeExtended | 0x1C;
constexpr uint16_t kScanUp = platform::kScanCodeExtended | 0x48;
constexpr uint16_t kScanDown = platform::kScanCodeExtended | 0x50;
constexpr uint16_t kScanDelete = platform::kScanCodeExtended | 0x53;
// A direction held on the gamepad goes on, first after a while, then faster.
constexpr uint64_t kFirstAgainMs = 420;
constexpr uint64_t kAgainMs = 110;
} // namespace

std::optional<Input> PageInput::read(const platform::Event& event, bool typing)
{
    const auto pointer = [&event](Input::Kind kind, bool finger)
    {
        Input input;

        input.kind = kind;
        input.x = event.x;
        input.y = event.y;
        input.finger = finger;

        return input;
    };

    switch (event.type)
    {
    case platform::EventType::MouseMotion:
        return pointer(Input::Kind::Move, false);

    case platform::EventType::MouseDown:
    case platform::EventType::MouseUp:
        if (event.button == platform::MouseButton::Left)
        {
            return pointer(event.type == platform::EventType::MouseDown ? Input::Kind::Down : Input::Kind::Up, false);
        }

        return std::nullopt;

    case platform::EventType::MouseWheel:
    {
        Input input = pointer(Input::Kind::Wheel, false);

        input.amount = event.wheel;
        input.scroll = event.wheelTurned ? -event.wheel : event.wheel;

        return input;
    }

    case platform::EventType::FingerDown:
        if (finger_)
        {
            return std::nullopt;
        }

        finger_ = event.finger;

        return pointer(Input::Kind::Down, true);

    case platform::EventType::FingerMotion:
        return finger_ == event.finger ? std::optional<Input>(pointer(Input::Kind::Move, true)) : std::nullopt;

    case platform::EventType::FingerUp:
        if (finger_ != event.finger)
        {
            return std::nullopt;
        }

        finger_.reset();

        return pointer(Input::Kind::Up, true);

    case platform::EventType::FocusLost:
    {
        shift_ = false;

        Input input;

        input.kind = Input::Kind::Cancel;

        return input;
    }

    case platform::EventType::KeyDown:
    case platform::EventType::KeyUp:
        if (event.scanCode == kScanLeftShift || event.scanCode == kScanRightShift)
        {
            shift_ = event.type == platform::EventType::KeyDown;
            return std::nullopt;
        }

        return event.type == platform::EventType::KeyDown ? key(event.key, event.scanCode, event.repeat, typing)
                                                          : std::nullopt;

    default:
        return std::nullopt;
    }
}

std::optional<Input> PageInput::key(platform::Key key, uint16_t scan, bool repeat, bool typing) const
{
    using Kind = Input::Kind;
    Input input;

    input.shift = shift_;

    const auto way = [&input](Direction direction)
    {
        input.kind = Kind::Go;
        input.direction = direction;
    };

    switch (key)
    {
    case platform::Key::Escape:
    case platform::Key::Back: // Android's
        input.kind = repeat ? Kind::None : Kind::Back;
        break;

    case platform::Key::Left:
        way(Direction::Left);
        break;

    case platform::Key::Right:
        way(Direction::Right);
        break;

    case platform::Key::PageUp:
        input.kind = Kind::PageUp;
        break;

    case platform::Key::PageDown:
        input.kind = Kind::PageDown;
        break;

    case platform::Key::Home:
        input.kind = Kind::Home;
        break;

    case platform::Key::End:
        input.kind = Kind::End;
        break;

    default:
        switch (scan)
        {
        case kScanUp:
            way(Direction::Up);
            break;
        case kScanDown:
            way(Direction::Down);
            break;
        case kScanTab:
            input.kind = shift_ ? Kind::Previous : Kind::Next;
            break;
        case kScanSpace: // a letter of a field's text
            input.kind = repeat || typing ? Kind::None : Kind::Press;
            break;
        case kScanEnter:
        case kScanNumpadEnter:
            input.kind = repeat ? Kind::None : Kind::Press;
            break;
        case kScanBackspace:
            input.kind = Kind::Erase;
            break;
        case kScanDelete:
            input.kind = Kind::Delete;
            break;
        default:
            break;
        }
    }

    return input.kind == Kind::None ? std::nullopt : std::optional<Input>(input);
}

std::optional<PageInput::Place> PageInput::placeNamed(std::string_view name)
{
    using platform::Key;

    struct Named
    {
        std::string_view name;
        Place place;
    };

    constexpr uint16_t kExtended = platform::kScanCodeExtended;
    constexpr std::array<Named, 15> kKeys{{{"escape", {Key::Escape, 0x01}},
                                           {"enter", {Key::Unknown, kScanEnter}},
                                           {"space", {Key::Unknown, kScanSpace}},
                                           {"tab", {Key::Unknown, kScanTab}},
                                           {"backspace", {Key::Unknown, kScanBackspace}},
                                           {"up", {Key::Unknown, kScanUp}},
                                           {"down", {Key::Unknown, kScanDown}},
                                           {"left", {Key::Left, kExtended | 0x4B}},
                                           {"right", {Key::Right, kExtended | 0x4D}},
                                           {"home", {Key::Home, kExtended | 0x47}},
                                           {"end", {Key::End, kExtended | 0x4F}},
                                           {"pageup", {Key::PageUp, kExtended | 0x49}},
                                           {"pagedown", {Key::PageDown, kExtended | 0x51}},
                                           {"f12", {Key::F12, 0x58}},
                                           {"u", {Key::Unknown, 0x16}}}};

    for (const Named& named : kKeys)
    {
        if (named.name == name)
        {
            return named.place;
        }
    }

    return std::nullopt;
}

void PageInput::gamepad(const platform::GamepadState& pad, uint64_t milliseconds,
                        const std::function<void(const Input&)>& feed)
{
    using Pad = platform::GamepadState;
    constexpr int16_t kPushed = 20000;
    const auto way = [&](uint32_t button, bool stick) { return (pad.pressed & button) != 0 || stick; };
    const int held = !pad.connected                          ? 0
                     : way(Pad::kUp, pad.leftY < -kPushed)   ? 1
                     : way(Pad::kDown, pad.leftY > kPushed)  ? 2
                     : way(Pad::kLeft, pad.leftX < -kPushed) ? 3
                     : way(Pad::kRight, pad.leftX > kPushed) ? 4
                                                             : 0;
    const bool another = held != way_;

    if (held != 0 && (another || milliseconds >= wayNext_))
    {
        constexpr std::array<Direction, 5> kWays{Direction::Up, Direction::Up, Direction::Down, Direction::Left,
                                                 Direction::Right};
        Input input;

        input.kind = Input::Kind::Go;
        input.direction = kWays[static_cast<size_t>(held)];
        feed(input);
        wayNext_ = milliseconds + (another ? kFirstAgainMs : kAgainMs);
    }

    way_ = held;

    const uint32_t pressed = pad.pressed & ~pressedBefore_;

    pressedBefore_ = pad.pressed;

    struct Does
    {
        uint32_t button;
        Input::Kind kind;
    };

    constexpr std::array<Does, 4> kDoes{{{Pad::kSouth, Input::Kind::Press},
                                         {Pad::kEast, Input::Kind::Back},
                                         {Pad::kLeftShoulder, Input::Kind::PageUp},
                                         {Pad::kRightShoulder, Input::Kind::PageDown}}};

    for (const Does& does : kDoes)
    {
        if ((pressed & does.button) != 0)
        {
            Input input;

            input.kind = does.kind;
            feed(input);
        }
    }
}

} // namespace reborn::app
