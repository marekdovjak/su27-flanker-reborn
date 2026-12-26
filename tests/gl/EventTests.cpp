// The window's events as the backend gives them (platform.md "The interface"), from events handed to SDL here:
// the end of the program told from a window closed, the Mac's Command.
#include "platform/Platform.h"
#include "platform/sdl/CommandKeys.h"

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

TEST_CASE("events: the keys a MacBook has not, by Command")
{
    using platform::keyByCommand;
    const auto by = [](SDL_Scancode key) { return keyByCommand(key, SDL_KMOD_LGUI); };
    CHECK(by(SDL_SCANCODE_1) == SDL_SCANCODE_F1);
    CHECK(by(SDL_SCANCODE_9) == SDL_SCANCODE_F9);
    CHECK(by(SDL_SCANCODE_0) == SDL_SCANCODE_F10);
    CHECK(by(SDL_SCANCODE_MINUS) == SDL_SCANCODE_F11);
    CHECK(by(SDL_SCANCODE_EQUALS) == SDL_SCANCODE_F12);
    CHECK(by(SDL_SCANCODE_UP) == SDL_SCANCODE_PAGEUP);
    CHECK(by(SDL_SCANCODE_DOWN) == SDL_SCANCODE_PAGEDOWN);
    CHECK(by(SDL_SCANCODE_Q) == SDL_SCANCODE_UNKNOWN);
    CHECK(keyByCommand(SDL_SCANCODE_EQUALS, SDL_KMOD_RGUI | SDL_KMOD_LSHIFT) == SDL_SCANCODE_F12);
    CHECK(keyByCommand(SDL_SCANCODE_1, SDL_KMOD_LGUI | SDL_KMOD_LALT) == SDL_SCANCODE_UNKNOWN);
    CHECK(keyByCommand(SDL_SCANCODE_1, SDL_KMOD_LGUI | SDL_KMOD_LCTRL) == SDL_SCANCODE_UNKNOWN);
    CHECK(keyByCommand(SDL_SCANCODE_1, SDL_KMOD_NONE) == SDL_SCANCODE_UNKNOWN);
#if defined(__APPLE__)
    waiting();
    pushKey(true, SDL_SCANCODE_EQUALS, SDL_KMOD_LGUI);
    // Its letting go is among the next events asked for: the loop's next frame at the latest.
    std::vector<platform::Event> events = waiting();
    const std::vector<platform::Event> next = waiting();
    events.insert(events.end(), next.begin(), next.end());
    REQUIRE(events.size() == 2);
    CHECK(events[0].type == platform::EventType::KeyDown);
    CHECK(events[0].key == platform::Key::F12);
    CHECK(events[1].type == platform::EventType::KeyUp);
    CHECK(events[1].key == platform::Key::F12);
#endif
}

TEST_CASE("events: Android's back is a key of its own and none of the game's")
{
    waiting();
    pushKey(true, SDL_SCANCODE_AC_BACK, SDL_KMOD_NONE);
    pushKey(false, SDL_SCANCODE_AC_BACK, SDL_KMOD_NONE);
    const std::vector<platform::Event> events = waiting();
    REQUIRE(events.size() == 2);
    CHECK(events[0].type == platform::EventType::KeyDown);
    CHECK(events[0].key == platform::Key::Back);
    CHECK(events[0].scanCode == 0);
    CHECK(events[1].type == platform::EventType::KeyUp);
    CHECK_FALSE(platform::quitAsked());
}

TEST_CASE("events: a context the system took is told once")
{
    waiting();
    platform::Window none;
    CHECK_FALSE(none.contextRenewed());
    push(SDL_EVENT_RENDER_DEVICE_RESET);
    CHECK(waiting().empty());
    CHECK(none.contextRenewed());
    CHECK_FALSE(none.contextRenewed());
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
