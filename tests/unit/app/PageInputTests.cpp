// The window's events and the gamepad as a page's input (src/app/PageInput.h).
#include "app/PageInput.h"

#include <doctest/doctest.h>

#include <optional>
#include <string_view>
#include <vector>

namespace platform = reborn::platform;
using reborn::app::PageInput;
using reborn::ui::Direction;
using reborn::ui::Input;
using Kind = Input::Kind;
using Type = platform::EventType;

namespace
{
platform::Event finger(Type type, uint64_t which, float x)
{
    platform::Event event;

    event.type = type;
    event.finger = which;
    event.x = x;

    return event;
}

platform::Event wheel(float notches, bool turned)
{
    platform::Event event;

    event.type = Type::MouseWheel;
    event.wheel = notches;
    event.wheelTurned = turned;

    return event;
}

platform::Event key(std::string_view name, Type type = Type::KeyDown, bool repeat = false)
{
    const std::optional<PageInput::Place> place = PageInput::placeNamed(name);

    REQUIRE(place);

    platform::Event event;

    event.type = type;
    event.key = place->key;
    event.scanCode = place->scan;
    event.repeat = repeat;

    return event;
}
} // namespace

TEST_CASE("page input: the first finger is the pointer, the left button too")
{
    PageInput input;
    const std::optional<Input> down = input.read(finger(Type::FingerDown, 3, 10.0f), false);

    REQUIRE(down);
    CHECK(down->kind == Kind::Down);
    CHECK(down->finger);
    CHECK_FALSE(input.read(finger(Type::FingerDown, 4, 90.0f), false));
    CHECK_FALSE(input.read(finger(Type::FingerMotion, 4, 91.0f), false));
    CHECK_FALSE(input.read(finger(Type::FingerUp, 4, 91.0f), false));
    CHECK(input.read(finger(Type::FingerMotion, 3, 12.0f), false)->x == 12.0f);
    CHECK(input.read(finger(Type::FingerUp, 3, 12.0f), false)->kind == Kind::Up);
    CHECK(input.read(finger(Type::FingerDown, 4, 90.0f), false)->kind == Kind::Down);

    platform::Event mouse;

    mouse.type = Type::MouseDown;
    mouse.button = platform::MouseButton::Right;
    CHECK_FALSE(input.read(mouse, false));
    mouse.button = platform::MouseButton::Left;
    CHECK(input.read(mouse, false)->kind == Kind::Down);
}

TEST_CASE("page input: the wheel's notches, and for a list the way the system scrolls")
{
    PageInput page;

    // A wheel as it is: both the same.
    std::optional<Input> input = page.read(wheel(2.0f, false), false);

    REQUIRE(input);
    CHECK(input->kind == Kind::Wheel);
    CHECK(input->amount == 2.0f);
    CHECK(input->scroll == 2.0f);

    // Natural scrolling (the Mac's default): the notches are the device's, a list moves the other way.
    input = page.read(wheel(2.0f, true), false);
    REQUIRE(input);
    CHECK(input->amount == 2.0f);
    CHECK(input->scroll == -2.0f);
}

TEST_CASE("page input: the keys")
{
    PageInput input;

    CHECK(input.read(key("escape"), false)->kind == Kind::Back);
    CHECK(input.read(key("down"), false)->direction == Direction::Down);
    CHECK(input.read(key("left"), false)->direction == Direction::Left);
    CHECK_FALSE(input.read(key("left", Type::KeyUp), false));
    CHECK_FALSE(PageInput::placeNamed("nothing"));

    platform::Event shift;

    shift.type = Type::KeyDown;
    shift.scanCode = 0x2A;
    CHECK_FALSE(input.read(shift, false));
    CHECK(input.read(key("left"), false)->shift);

    platform::Event left;

    left.type = Type::FocusLost;
    CHECK(input.read(left, false)->kind == Kind::Cancel);
    CHECK_FALSE(input.read(key("left"), false)->shift);
}

TEST_CASE("page input: a gamepad's direction held goes on, a button held since before presses nothing")
{
    PageInput input;
    std::vector<Input> given;
    const auto feed = [&given](const Input& in) { given.push_back(in); };
    platform::GamepadState pad;

    pad.connected = true;
    pad.pressed = platform::GamepadState::kEast;
    input.startGamepad(pad);
    input.gamepad(pad, 1000, feed);
    CHECK(given.empty());
    pad.pressed = 0;
    input.gamepad(pad, 1010, feed);
    pad.pressed = platform::GamepadState::kEast;
    input.gamepad(pad, 1020, feed);
    REQUIRE(given.size() == 1);
    CHECK(given[0].kind == Kind::Back);

    given.clear();
    pad.pressed = platform::GamepadState::kDown;

    for (uint64_t now = 2000; now <= 2700; now += 10)
    {
        input.gamepad(pad, now, feed);
    }

    REQUIRE(given.size() == 4); // at once, after 420 ms, then every 110
    CHECK(given[3].direction == Direction::Down);
}
