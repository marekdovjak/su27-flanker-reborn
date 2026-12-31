// The window's events as the backend gives them (platform.md "The interface"), from events handed to SDL here:
// the end of the program told from a window closed, the Mac's Command, typed text.
#include "gl/GlTestContext.h"
#include "platform/Platform.h"
#include "platform/sdl/CommandKeys.h"
#include "platform/sdl/TypedText.h"

#include <SDL3/SDL.h>
#include <doctest/doctest.h>

#include <string>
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

namespace
{
#if defined(__APPLE__)
constexpr SDL_Keymod kEditKey = SDL_KMOD_LGUI;
#else
constexpr SDL_Keymod kEditKey = SDL_KMOD_LCTRL;
#endif

SDL_WindowID windowId()
{
    int count = 0;
    SDL_Window** windows = SDL_GetWindows(&count);
    const SDL_WindowID id = count > 0 ? SDL_GetWindowID(windows[0]) : 0;

    SDL_free(windows);

    return id;
}

// As the system hands on typed text; `text` must live until the event is read.
void pushText(const char* text)
{
    SDL_Event event{};

    event.type = SDL_EVENT_TEXT_INPUT;
    event.text.windowID = windowId();
    event.text.text = text;
    REQUIRE(SDL_PushEvent(&event));
}

void pushLetter(bool pressed, SDL_Scancode place, SDL_Keycode letter, SDL_Keymod held)
{
    SDL_Event event{};

    event.type = pressed ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    event.key.windowID = windowId();
    event.key.scancode = place;
    event.key.key = letter;
    event.key.mod = held;
    event.key.down = pressed;
    REQUIRE(SDL_PushEvent(&event));
}

// Every key, text and edit waiting.
std::vector<platform::Event> typed()
{
    std::vector<platform::Event> events;
    platform::Event event;

    while (platform::pollEvent(event))
    {
        if (event.type == platform::EventType::KeyDown || event.type == platform::EventType::KeyUp ||
            event.type == platform::EventType::Text || event.type == platform::EventType::Edit)
        {
            events.push_back(event);
        }
    }

    return events;
}

std::string textOf(const std::vector<platform::Event>& events)
{
    std::string text;

    for (const platform::Event& event : events)
    {
        CHECK(event.type == platform::EventType::Text);
        text += event.text.data();
    }

    return text;
}
} // namespace

TEST_CASE("typed text: given while a field is open, nothing without one")
{
    platform::Window* window = glTestWindow();

    REQUIRE(window != nullptr);
    typed();
    CHECK_FALSE(window->textStarted());
    pushText("a");
    CHECK(typed().empty());

    REQUIRE(window->startText({platform::TextKind::Line, 10.0f, 20.0f, 200.0f, 30.0f, 5.0f}));
    CHECK(window->textStarted());

    // Letters of one, two, three and four bytes.
    pushText("Bridge");
    pushText("\xC4\xBE\xE2\x82\xAC\xF0\x9F\x9B\xA9");

    std::vector<platform::Event> events = typed();

    REQUIRE(events.size() == 2);
    CHECK(textOf(events) == "Bridge\xC4\xBE\xE2\x82\xAC\xF0\x9F\x9B\xA9");

    // A long text in parts of whole letters, before what came after it.
    std::string longer = "x";

    for (int i = 0; i < 60; ++i)
    {
        longer += "\xC5\xBE";
    }

    pushText(longer.c_str());
    pushText("end");
    events = typed();
    CHECK(events.size() == 5); // 31, 30, 30 and 30 bytes, then the other
    CHECK(textOf(events) == longer + "end");

    for (const platform::Event& event : events)
    {
        CHECK((static_cast<unsigned char>(event.text[0]) & 0xC0) != 0x80);
    }

    // The field moved and another of its kind; many lines.
    CHECK(window->startText({platform::TextKind::Line, 10.0f, 80.0f, 200.0f, 30.0f, 0.0f}));
    CHECK(window->startText({platform::TextKind::Lines, 10.0f, 80.0f, 200.0f, 90.0f, 0.0f}));
    CHECK(window->textStarted());

    // What of a long text was not read yet goes with the field.
    pushText(longer.c_str());

    platform::Event first;

    while (platform::pollEvent(first) && first.type != platform::EventType::Text)
    {
    }

    window->stopText();
    CHECK_FALSE(window->textStarted());
    CHECK(typed().empty());
    pushText("b");
    CHECK(typed().empty());
}

TEST_CASE("typed text: the keys that edit it, only while a field is open")
{
    platform::Window* window = glTestWindow();

    REQUIRE(window != nullptr);
    typed();

#if !defined(__APPLE__)
    // Without a field the key as ever, a flight's.
    pushLetter(true, SDL_SCANCODE_C, SDLK_C, kEditKey);

    std::vector<platform::Event> without = typed();

    REQUIRE(without.size() == 1);
    CHECK(without[0].type == platform::EventType::KeyDown);
    CHECK(without[0].scanCode == 0x2E);
#endif

    REQUIRE(window->startText({}));

    // By the letter: a Slovak keyboard's Z lies where the English one has Y.
    pushLetter(true, SDL_SCANCODE_Y, SDLK_Z, kEditKey);
    pushLetter(false, SDL_SCANCODE_Y, SDLK_Z, kEditKey);
    pushLetter(true, SDL_SCANCODE_BACKSPACE, SDLK_BACKSPACE, SDL_KMOD_NONE);

    const std::vector<platform::Event> events = typed();

    window->stopText();
    REQUIRE(events.size() == 3);
    CHECK(events[0].type == platform::EventType::Edit);
    CHECK(events[0].edit == platform::EditCommand::Undo);
    CHECK(events[1].type == platform::EventType::KeyUp);
    CHECK(events[2].type == platform::EventType::KeyDown);
    CHECK(events[2].scanCode == 0x0E);
}

TEST_CASE("typed text: which keys edit it, whole letters, a clipboard's line ends")
{
    using platform::EditCommand;
    using platform::editCommandOf;
    constexpr SDL_Keymod kCtrl = SDL_KMOD_CTRL;

    CHECK(editCommandOf(SDLK_C, SDL_KMOD_LCTRL, kCtrl) == EditCommand::Copy);
    CHECK(editCommandOf(SDLK_X, SDL_KMOD_RCTRL, kCtrl) == EditCommand::Cut);
    CHECK(editCommandOf(SDLK_V, SDL_KMOD_LCTRL | SDL_KMOD_CAPS, kCtrl) == EditCommand::Paste);
    CHECK(editCommandOf(SDLK_A, SDL_KMOD_LCTRL, kCtrl) == EditCommand::SelectAll);
    CHECK(editCommandOf(SDLK_Z, SDL_KMOD_LCTRL | SDL_KMOD_LSHIFT, kCtrl) == EditCommand::Redo);
    CHECK(editCommandOf(SDLK_Y, SDL_KMOD_LCTRL, kCtrl) == EditCommand::Redo);
    CHECK(editCommandOf(SDLK_Z, SDL_KMOD_LGUI, SDL_KMOD_GUI) == EditCommand::Undo);

    // AltGr writes letters (Slovak: AltGr+V an @); no Ctrl; Ctrl on a Mac; another key.
    CHECK(editCommandOf(SDLK_V, SDL_KMOD_LCTRL | SDL_KMOD_RALT, kCtrl) == EditCommand::None);
    CHECK(editCommandOf(SDLK_C, SDL_KMOD_NONE, kCtrl) == EditCommand::None);
    CHECK(editCommandOf(SDLK_C, SDL_KMOD_LCTRL, SDL_KMOD_GUI) == EditCommand::None);
    CHECK(editCommandOf(SDLK_B, SDL_KMOD_LCTRL, kCtrl) == EditCommand::None);

    using platform::wholeLetters;

    CHECK(wholeLetters("abc", 3) == 3);
    CHECK(wholeLetters("abc", 2) == 2);
    CHECK(wholeLetters("a\xC5\xBE", 2) == 1);
    CHECK(wholeLetters("\xE2\x82\xAC\xE2\x82\xAC", 5) == 3);
    CHECK(wholeLetters("\x80\x80\x80", 2) == 2);

    CHECK(platform::withPlainLineEnds("a\r\nb\nc\rd\r") == "a\nb\nc\nd\n");
    CHECK(platform::withPlainLineEnds("").empty());
}
