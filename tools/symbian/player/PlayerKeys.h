// The phone's keyboard as the game's keys (.claude/docs/player.md "The keyboard"): the window server's key events (a
// key's scan code down and up, the character it gives) turned into the game's keys by their places on a PC's keyboard
// (sim::WindowKeys'). The letters are the game's own; what a phone's own keyboard lacks (Tab, `, the F-keys, the
// numpad) is on other keys, and where it is there (a whole keyboard by USB or Bluetooth) it is itself. Portable: the
// codes are Symbian's numbers (e32keys.h), checked against it in PlayerSymbian.cpp.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace reborn::player
{

// Symbian's codes used here.
inline constexpr int32_t kScanBackspace = 0x01;
inline constexpr int32_t kScanTab = 0x02;
inline constexpr int32_t kScanEnter = 0x03;
inline constexpr int32_t kScanEscape = 0x04;
inline constexpr int32_t kScanSpace = 0x05;
inline constexpr int32_t kScanHome = 0x08;
inline constexpr int32_t kScanEnd = 0x09;
inline constexpr int32_t kScanPageUp = 0x0A;
inline constexpr int32_t kScanPageDown = 0x0B;
inline constexpr int32_t kScanInsert = 0x0C;
inline constexpr int32_t kScanDelete = 0x0D;
inline constexpr int32_t kScanLeft = 0x0E;
inline constexpr int32_t kScanRight = 0x0F;
inline constexpr int32_t kScanUp = 0x10;
inline constexpr int32_t kScanDown = 0x11;
inline constexpr int32_t kScanNumLock = 0x1B;
inline constexpr int32_t kScanF1 = 0x60; // F2 and the others follow
inline constexpr int32_t kScanF11 = 0x6A;
inline constexpr int32_t kScanGrave = 0x78;    // left of the 1
inline constexpr int32_t kScanNumSlash = 0x84; // the numpad's: /, *, -, +, Enter, 1 to 9, 0, .
inline constexpr int32_t kScanNumEnter = 0x88;
inline constexpr int32_t kScanNumPeriod = 0x93;
inline constexpr int32_t kScanBack = 0xA5;         // the right soft key
inline constexpr int32_t kScanMiddle = 0xA7;       // the middle of the four arrows (the E6)
inline constexpr uint32_t kModifierCtrls = 0xE0;   // the left, the right, a single Ctrl
inline constexpr uint32_t kModifierShifts = 0x700; // the same of Shift

// A key of the game pressed or let go: its place (sim::WindowKeys'), and whether a Ctrl is held with it.
struct GameKey
{
    uint16_t place = 0;
    bool pressed = false;
    bool ctrl = false;

    bool operator==(const GameKey&) const = default;
};

// What a key asks of the views, whose key depends on the view shown now.
enum class ViewWish : uint8_t
{
    None,
    Outside, // the outside view, from it the cockpit
    Map,     // the map, from it the cockpit
};

class PlayerKeys
{
public:
    // The most keys one event gives.
    static constexpr size_t kMost = 1;

    // A key down (its scan code and modifiers), the character it gives (repeated while it is held) and the key up: the
    // game's keys of it into `keys`, their count. The keys that give no character of their own (the arrows, Enter, the
    // F-keys, the numpad, ...) act by their scan codes; every other key by its character, which comes after its key
    // down: the digits and signs of a phone's keyboard are characters of its letters' keys, and which they are depends
    // on the layout.
    size_t down(int32_t scan, uint32_t modifiers, std::span<GameKey, kMost> keys);
    size_t character(int32_t scan, uint32_t code, uint32_t modifiers, bool repeated, std::span<GameKey, kMost> keys);
    size_t up(int32_t scan, std::span<GameKey, kMost> keys);
    // The view's key asked for since the last call.
    ViewWish wish();
    // The keys held forgotten (the window left): the caller lets go of them all.
    void clear();

private:
    struct Held
    {
        int32_t scan = 0;
        GameKey key;
        bool used = false;
    };

    size_t press(int32_t scan, uint16_t place, bool ctrl, std::span<GameKey, kMost> keys);
    const Held* held(int32_t scan) const;

    std::array<Held, 12> held_{};
    ViewWish wish_ = ViewWish::None;
};

} // namespace reborn::player
