// The Mac's Command as the way to the keys a MacBook has not (.claude/docs/platform.md "The Mac's Command").
#pragma once

#include <SDL3/SDL_keyboard.h>

namespace reborn::platform
{

// The key that a key pressed with Command stands for: the top row's F1 to F12, the arrows up and down Page Up and Page
// Down. SDL_SCANCODE_UNKNOWN: none, the system's (Command+Q, Command+H), as every key with Ctrl or Option held too.
constexpr SDL_Scancode keyByCommand(SDL_Scancode pressed, SDL_Keymod held)
{
    if ((held & SDL_KMOD_GUI) == 0 || (held & (SDL_KMOD_CTRL | SDL_KMOD_ALT)) != 0)
    {
        return SDL_SCANCODE_UNKNOWN;
    }

    if (pressed >= SDL_SCANCODE_1 && pressed <= SDL_SCANCODE_0) // 1 to 9, then 0: F1 to F10
    {
        return static_cast<SDL_Scancode>(SDL_SCANCODE_F1 + (pressed - SDL_SCANCODE_1));
    }

    switch (pressed)
    {
    case SDL_SCANCODE_MINUS:
        return SDL_SCANCODE_F11;
    case SDL_SCANCODE_EQUALS:
        return SDL_SCANCODE_F12;
    case SDL_SCANCODE_UP:
        return SDL_SCANCODE_PAGEUP;
    case SDL_SCANCODE_DOWN:
        return SDL_SCANCODE_PAGEDOWN;
    default:
        return SDL_SCANCODE_UNKNOWN;
    }
}

} // namespace reborn::platform
