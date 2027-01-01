// A hand for the checks (.claude/docs/player.md "A script's hand"): fingers, keys and pictures of the screen by the
// clock, read from a file beside the player's (hand.txt), given to the menu and the flights as the window's own are.
// So every page and every gesture is tried on a real phone without anybody touching it. Portable, built-in types and
// allow-list headers.
#pragma once

#include "PlayerBridge.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace reborn::player
{

class HandScript
{
public:
    static constexpr size_t kMost = 128; // commands
    static constexpr size_t kMostName = 32;

    enum class Given
    {
        Nothing,
        Event,   // `input`
        Picture, // of the screen: name()
        Away,    // another window in front for `input.code` ms
    };

    // The file's text (a command a line, `#` starts a comment); it stays the caller's while the script runs. 0: read;
    // else the number of the line that cannot be.
    uint32_t open(std::string_view text);

    size_t count() const
    {
        return count_;
    }

    // The next of what is due at `ms` of the wall clock, `hands` being whose the fingers are now; asked until it gives
    // nothing.
    Given next(Hands hands, uint32_t ms, Input& input);

    std::string_view name() const
    {
        return name_;
    }

private:
    struct Command
    {
        enum class Kind
        {
            Menu,   // what follows counts its time from the menu's being there
            Flight, // from a flight's
            Finger,
            Key,
            Picture,
            Leave,
            Away,
        };
        Kind kind = Kind::Finger;
        uint32_t at = 0;
        uint32_t during = 0;
        int finger = 0;
        int x = 0;
        int y = 0;
        int toX = 0;
        int toY = 0;
        int scan = 0;
        uint32_t code = 0;
        uint32_t modifiers = 0;
        std::string_view name;
        uint8_t done = 0;  // 0: not begun
        uint32_t last = 0; // the latest move's time
    };

    bool read(std::string_view line);
    Given give(Command& command, uint32_t since, Input& input);

    std::array<Command, kMost> commands_{};
    size_t count_ = 0;
    size_t from_ = 0; // the first command of those counted from `startMs_`
    bool started_ = false;
    uint32_t startMs_ = 0;
    std::string_view name_;
};

} // namespace reborn::player
