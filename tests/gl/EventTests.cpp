// The window's events as the backend gives them (platform.md "The interface"), from events handed to SDL here:
// the end of the program told from a window closed, the Mac's Command.
#include "platform/Platform.h"

#include <SDL3/SDL.h>
#include <doctest/doctest.h>

#include <vector>

namespace platform = reborn::platform;

namespace
{
void push(SDL_EventType type)
{
    SDL_Event event{};
    event.type = type;
    REQUIRE(SDL_PushEvent(&event));
}

void pushKey(bool pressed, SDL_Scancode scancode, SDL_Keymod held)
{
    SDL_Event event{};
    event.type = pressed ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    event.key.scancode = scancode;
    event.key.mod = held;
    event.key.down = pressed;
    REQUIRE(SDL_PushEvent(&event));
}

// Every key and quit waiting (the window's own events, its focus and its place, left out).
std::vector<platform::Event> waiting()
{
    std::vector<platform::Event> events;
    platform::Event event;
    while (platform::pollEvent(event))
    {
        if (event.type == platform::EventType::Quit || event.type == platform::EventType::KeyDown ||
            event.type == platform::EventType::KeyUp)
        {
            events.push_back(event);
        }
    }
    return events;
}
} // namespace

TEST_CASE("events: a key pressed with Command is the Mac's own, its letting go is given")
{
    waiting();
    pushKey(true, SDL_SCANCODE_A, SDL_KMOD_LGUI);
    pushKey(false, SDL_SCANCODE_A, SDL_KMOD_LGUI);
    pushKey(true, SDL_SCANCODE_A, SDL_KMOD_LCTRL);
    const std::vector<platform::Event> events = waiting();
#if defined(__APPLE__)
    REQUIRE(events.size() == 2);
#else
    REQUIRE(events.size() == 3);
    CHECK(events[0].type == platform::EventType::KeyDown);
#endif
    CHECK(events[events.size() - 2].type == platform::EventType::KeyUp);
    CHECK(events.back().type == platform::EventType::KeyDown);
    CHECK(events.back().scanCode == 0x1E);
}

TEST_CASE("events: a window closed ends no program, a quit without it does")
{
    waiting();
    CHECK_FALSE(platform::quitAsked());
    // As SDL hands on the close of the last window.
    push(SDL_EVENT_WINDOW_CLOSE_REQUESTED);
    push(SDL_EVENT_QUIT);
    std::vector<platform::Event> events = waiting();
    REQUIRE(events.size() == 1);
    CHECK(events[0].type == platform::EventType::Quit);
    CHECK_FALSE(platform::quitAsked());
    // Command+Q on the Mac.
    push(SDL_EVENT_QUIT);
    events = waiting();
    REQUIRE(events.size() == 1);
    CHECK(events[0].type == platform::EventType::Quit);
    CHECK(platform::quitAsked());
}
