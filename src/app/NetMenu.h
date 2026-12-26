// The start's simple screen of a network game (.claude/docs/app.md "The start"): fly alone, host a game, or join one at
// an address typed here. Its state and its picture (640 x 480 frame indices), without the window: NetScreen shows it.
#pragma once

#include "data/Font.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace reborn::app
{

enum class NetChoice : uint8_t
{
    Alone, // a mission or a track, without the network
    Host,  // a mission hosted
    Join,  // the host at address()
    Quit,
};

class NetMenu
{
public:
    static constexpr int32_t kWidth = 640;
    static constexpr int32_t kHeight = 480;
    static constexpr size_t kMostAddress = 21; // "255.255.255.255:65535"

    // `address`: the one joined last, `own`: this computer's, shown for the others. Without `quits` nothing ends the
    // program (the iPad, the iPhone: an ended one leaves a black screen).
    NetMenu(std::string_view address, std::string_view own, bool quits = true);

    // A key pressed, by its scan code: the digits, the point (a comma too), the colon by Shift, Backspace; Enter joins
    // when an address is there, else flies alone; Escape ends. H hosts.
    void key(uint16_t scanCode, bool shift);
    // The mouse or a finger pressed at the picture's pixel.
    void press(int32_t x, int32_t y);

    // What was chosen; none yet.
    std::optional<NetChoice> choice() const
    {
        return choice_;
    }
    const std::string& address() const
    {
        return address_;
    }
    // Whether the text is an address: four numbers up to 255, with or without a port.
    static bool isAddress(std::string_view text);

    // The picture with a font's drawing form (data::Font::convert) of `width` x `height` glyphs.
    void draw(std::span<uint8_t> picture, std::span<const uint8_t> font, int32_t width, int32_t height) const;

private:
    struct Button
    {
        int32_t x = 0;
        int32_t y = 0;
        int32_t width = 0;
        int32_t height = 0;
        std::string_view label;
        char does = 0; // A alone, H host, J join, Q quit, < the last character away, else the character typed
    };
    static std::span<const Button> buttons();

    void act(char does);

    std::string address_;
    std::string own_;
    bool quits_ = true;
    std::optional<NetChoice> choice_;
};

} // namespace reborn::app
