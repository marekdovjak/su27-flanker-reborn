// The numpad on a keyboard without one (.claude/docs/app.md "Without a numpad"; the program's own, on every platform):
// with an Alt held (the Mac's Option) the top row's digits are the numpad's, the arrows its 4 6 8 2, = and - its + and
// -, / its /, the full stop its own, P its *; without one R and D are its + and - (the throttle). In the original a key
// pressed while an Alt is held is the system's and never reaches the game (sim::WindowKeys), and R and D do nothing, so
// none of the game's keys is lost. Without the platform: tested alone.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace reborn::app
{

class NumpadByAlt
{
public:
    static constexpr size_t kKeys = 16; // held at once

    // A key event of the window as the game is given it. The places are the PC keyboard's scan codes (set 1, 0x100
    // added for an extended key).
    struct Given
    {
        uint16_t place = 0;
        // Given past the window's rule of the Alts, which would drop it: a numpad's key made here, or a key let go
        // that was pressed before the Alt (dropped, the game would hold it: the stick to one side).
        bool pastAlt = false;
    };

    // A key pressed (or repeated) and let go. A key held stays what it was when pressed, whatever the Alts do since.
    Given pressed(uint16_t place);
    Given released(uint16_t place);
    void clear();

    // The numpad's key that a key stands for with an Alt held (0: none, the system's) and without one (0: itself).
    static uint16_t numpadPlace(uint16_t place);
    static uint16_t throttlePlace(uint16_t place);

private:
    struct Held
    {
        uint16_t place = 0;
        uint16_t given = 0;
    };

    std::array<Held, kKeys> held_{};
    size_t count_ = 0;
    uint8_t alts_ = 0; // bit 0 the left one, bit 1 the right one
};

} // namespace reborn::app
