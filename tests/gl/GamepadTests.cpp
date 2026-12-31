// The platform's gamepad and joystick (platform.md "The gamepad") by virtual devices of SDL's: a gamepad's sticks,
// triggers and buttons by their places, connected and taken away; what is no gamepad stays the joystick; without the
// gamepads asked for a pad is a joystick. Nothing to check while a real device is connected.
#include "platform/Platform.h"

#include <SDL3/SDL.h>
#include <doctest/doctest.h>

#include <array>
#include <string_view>

namespace platform = reborn::platform;

namespace
{
SDL_JoystickID attach(SDL_JoystickType type, const char* name)
{
    SDL_VirtualJoystickDesc desc;

    SDL_INIT_INTERFACE(&desc);
    desc.type = static_cast<Uint16>(type);
    desc.naxes = type == SDL_JOYSTICK_TYPE_GAMEPAD ? SDL_GAMEPAD_AXIS_COUNT : 4;
    desc.nbuttons = type == SDL_JOYSTICK_TYPE_GAMEPAD ? SDL_GAMEPAD_BUTTON_COUNT : 6;
    desc.name = name;

    return SDL_AttachVirtualJoystick(&desc);
}

// The first of the devices that is a joystick and no gamepad; false without one.
bool firstJoystick(platform::DeviceState& joystick)
{
    std::array<platform::DeviceState, platform::kMaxDevices> states;
    const size_t count = platform::deviceStates(states);

    for (size_t i = 0; i < count; ++i)
    {
        if (!states[i].gamepad)
        {
            joystick = states[i];
            return true;
        }
    }

    return false;
}

bool anyDevice()
{
    int count = 0;

    SDL_free(SDL_GetJoysticks(&count));

    return count != 0;
}
} // namespace

TEST_CASE("gamepad: the pad by its places, beside a joystick that is none")
{
    // The tests' window has no keyboard: SDL would keep the buttons from a program behind another.
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    REQUIRE(platform::startJoysticks(true));

    if (anyDevice())
    {
        platform::stopJoysticks();
        MESSAGE("a real device is connected: not checked");

        return;
    }

    platform::GamepadState pad;
    platform::DeviceState joystick;

    platform::gamepadState(pad);
    CHECK_FALSE(pad.connected);
    CHECK_FALSE(firstJoystick(joystick));

    const SDL_JoystickID padId = attach(SDL_JOYSTICK_TYPE_GAMEPAD, "Pad of the test");

    REQUIRE(padId != 0);
    platform::gamepadState(pad);
    CHECK(pad.connected);
    CHECK(std::string_view(pad.name) == "Pad of the test");
    CHECK_FALSE(firstJoystick(joystick));

    const SDL_JoystickID stickId = attach(SDL_JOYSTICK_TYPE_FLIGHT_STICK, "Stick of the test");

    REQUIRE(stickId != 0);
    REQUIRE(firstJoystick(joystick));
    CHECK(joystick.axisCount == 4);
    CHECK(std::string_view(joystick.name) == "Stick of the test");

    // Its own instance, opened here too, to move it.
    SDL_Joystick* const device = SDL_OpenJoystick(padId);

    REQUIRE(device != nullptr);
    CHECK(SDL_SetJoystickVirtualAxis(device, SDL_GAMEPAD_AXIS_LEFTX, 32767));
    CHECK(SDL_SetJoystickVirtualAxis(device, SDL_GAMEPAD_AXIS_LEFTY, -32768));
    CHECK(SDL_SetJoystickVirtualAxis(device, SDL_GAMEPAD_AXIS_RIGHTX, 16000));
    CHECK(SDL_SetJoystickVirtualAxis(device, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, -32768));
    CHECK(SDL_SetJoystickVirtualAxis(device, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 32767));
    CHECK(SDL_SetJoystickVirtualButton(device, SDL_GAMEPAD_BUTTON_WEST, true));
    CHECK(SDL_SetJoystickVirtualButton(device, SDL_GAMEPAD_BUTTON_DPAD_LEFT, true));
    CHECK(SDL_SetJoystickVirtualButton(device, SDL_GAMEPAD_BUTTON_START, true));
    platform::gamepadState(pad);
    CHECK(pad.leftX == 32767);
    CHECK(pad.leftY == -32768);
    CHECK(pad.rightX == 16000);
    CHECK(pad.rightY == 0);
    CHECK(pad.leftTrigger == 0);
    CHECK(pad.rightTrigger == 32767);
    CHECK(pad.pressed ==
          (platform::GamepadState::kWest | platform::GamepadState::kLeft | platform::GamepadState::kStart));
    SDL_CloseJoystick(device);

    // Taken away in the flight, another one put in.
    CHECK(SDL_DetachVirtualJoystick(padId));
    platform::gamepadState(pad);
    CHECK_FALSE(pad.connected);
    CHECK(pad.pressed == 0);

    const SDL_JoystickID again = attach(SDL_JOYSTICK_TYPE_GAMEPAD, "Pad of the test");

    platform::gamepadState(pad);
    CHECK(pad.connected);
    CHECK(SDL_DetachVirtualJoystick(again));
    CHECK(SDL_DetachVirtualJoystick(stickId));
    platform::stopJoysticks();
    SDL_ResetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS);
}

TEST_CASE("gamepad: a joystick like any other when the gamepads are not asked for")
{
    REQUIRE(platform::startJoysticks());

    if (!anyDevice())
    {
        const SDL_JoystickID padId = attach(SDL_JOYSTICK_TYPE_GAMEPAD, "Pad of the test");

        REQUIRE(padId != 0);

        platform::GamepadState pad;
        platform::DeviceState joystick;

        platform::gamepadState(pad);
        CHECK_FALSE(pad.connected);
        REQUIRE(firstJoystick(joystick));
        CHECK(joystick.axisCount == SDL_GAMEPAD_AXIS_COUNT);
        CHECK(SDL_DetachVirtualJoystick(padId));
    }

    platform::stopJoysticks();
}
