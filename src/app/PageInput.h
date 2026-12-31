// The window's events and the gamepad as the input of the elements (ui::Ui), the same for the menu's window and for a
// page laid over a flight (.claude/docs/ui.md "The input").
#pragma once

#include "platform/Platform.h"
#include "ui/Ui.h"

#include <cstdint>
#include <functional>
#include <optional>
#include <string_view>

namespace reborn::app
{

class PageInput
{
public:
    // What an event of the mouse, the fingers or the keyboard is to a page; nothing for what is no page's (typed text
    // and the editing commands are the caller's). One finger is the pointer, the others are not looked at. `typing`:
    // a field of text has the keyboard. Moves in a row are the caller's to make one.
    std::optional<ui::Input> read(const platform::Event& event, bool typing);
    std::optional<ui::Input> key(platform::Key key, uint16_t scan, bool repeat, bool typing) const;

    // Where a key lies, by its name in a script; nothing for a name that is none.
    struct Place
    {
        platform::Key key = platform::Key::Unknown;
        uint16_t scan = 0;
    };

    static std::optional<Place> placeNamed(std::string_view name);

    // The finger that was the pointer is somebody else's.
    void forgetFinger()
    {
        finger_.reset();
    }

    // The gamepad as it is now: what its buttons and its left stick do on a page. A direction held goes on. A button
    // held since before startGamepad presses nothing.
    void startGamepad(const platform::GamepadState& pad)
    {
        pressedBefore_ = pad.pressed;
    }

    void gamepad(const platform::GamepadState& pad, uint64_t milliseconds,
                 const std::function<void(const ui::Input&)>& feed);

private:
    bool shift_ = false;
    std::optional<uint64_t> finger_;
    uint32_t pressedBefore_ = 0;
    int way_ = 0; // the direction held, and when it goes on
    uint64_t wayNext_ = 0;
};

} // namespace reborn::app
