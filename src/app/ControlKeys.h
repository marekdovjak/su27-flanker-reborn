// The player's assignments before the game's keys (.claude/docs/controls.md "Before the game"): a key of the keyboard,
// or a function a device's button asks for, made the function's own key with its Ctrl, as if the player had pressed
// that. A key assigned as it always was passes as it is. Without the platform: tested alone.
#pragma once

#include "data/Controls.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>

namespace reborn::app
{

class ControlKeys
{
public:
    // A key given on: its place, pressed or let go, the keyboard's repeat.
    using Give = std::function<void(uint16_t place, bool pressed, bool repeat)>;

    ControlKeys(const data::Controls& controls, Give give) : controls_(controls), give_(std::move(give)) {}

    // The keyboard's event.
    void key(uint16_t place, bool pressed, bool repeat);
    // The function the key pressed now would do; kNoFunction for one that passes or does nothing.
    uint8_t functionOf(uint16_t place) const;
    // A device's button: the function pressed, let go, and once more while it is held.
    void press(uint8_t function);
    void release(uint8_t function);
    void again(uint8_t function);
    // The window was left: nothing is held any more. Nothing is given on.
    void clear();

private:
    enum class Does : uint8_t
    {
        Pass,
        Function,
        Nothing, // a key taken from its function and given to none
    };

    struct Held
    {
        uint16_t place = 0;
        Does does = Does::Pass;
        uint8_t function = data::kNoFunction;
    };

    // Ctrl, Shift and Alt, the left and the right one of each.
    static constexpr std::array<uint16_t, 6> kModifiers{0x1D, 0x11D, 0x2A, 0x36, 0x38, 0x138};
    static constexpr size_t kMostHeld = 32;

    Held whatDoes(uint16_t place, bool& shiftToo) const;
    uint8_t with() const;
    void start(uint8_t function, bool keepShift);
    void stop(uint8_t function);
    // The modifiers as the player holds them but these (KeyModifierBit), which are as `on` says.
    void modifiers(uint8_t which, uint8_t on);
    // As the player holds them, with the Ctrl of the functions held with it.
    void settle();
    void give(uint16_t place, bool pressed, bool repeat = false);

    const data::Controls& controls_;
    Give give_;
    std::array<bool, 6> physical_{};
    std::array<bool, 6> given_{};
    std::array<Held, kMostHeld> held_{};
    size_t heldCount_ = 0;
    std::array<uint8_t, data::kControlFunctions> pressed_{}; // how many keys and buttons hold it
    std::array<uint8_t, 8> withCtrl_{};                      // the functions held with Ctrl
    size_t withCtrlCount_ = 0;
    bool withCtrlGiven_ = false;
};

} // namespace reborn::app
