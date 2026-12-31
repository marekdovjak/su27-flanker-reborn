// The numpad by Alt (app.md "Without a numpad"): what each key stands for, a key that stays what it was when pressed,
// and what the game's key queue gets of it through the window's own rule of the Alts (sim::WindowKeys).
#include "app/NumpadByAlt.h"

#include "sim/Keys.h"

#include <doctest/doctest.h>

#include <array>
#include <cstdint>
#include <vector>

using namespace reborn;
using app::NumpadByAlt;

namespace
{
constexpr uint16_t e = sim::WindowKeys::kExtended;
constexpr uint16_t kLeftAlt = 0x38;
constexpr uint16_t kRightAlt = e | 0x38;

// The window's keys as the flight gives them: the codes that reach the game's queue.
struct Window
{
    NumpadByAlt numpad;
    sim::WindowKeys keys;
    sim::WindowKeys pastAlt;
    std::vector<int> queue;

    void event(uint16_t place, bool down)
    {
        const NumpadByAlt::Given given = down ? numpad.pressed(place) : numpad.released(place);
        sim::WindowKeys& to = given.pastAlt ? pastAlt : keys;
        std::array<uint8_t, 2> codes{};
        const size_t count = down ? to.pressed(given.place, codes) : to.released(given.place, codes);

        for (size_t i = 0; i < count; ++i)
        {
            queue.push_back(codes[i]);
        }
    }

    std::vector<int> take()
    {
        std::vector<int> taken;

        taken.swap(queue);

        return taken;
    }
};

using Codes = std::vector<int>;

constexpr int up(int code)
{
    return code | sim::kKeyReleased;
}
} // namespace

TEST_CASE("numpad by Alt: the keys and what they stand for")
{
    struct Pair
    {
        uint16_t place;
        int code;
    };

    const Pair pairs[] = {
        {0x02, sim::kKeyNum1},     {0x03, sim::kKeyNum2},     {0x04, sim::kKeyNum3},      {0x05, sim::kKeyNum4},
        {0x06, sim::kKeyNum5},     {0x07, sim::kKeyNum6},     {0x08, sim::kKeyNum7},      {0x09, sim::kKeyNum8},
        {0x0A, sim::kKeyNum9},     {0x0B, sim::kKeyNum0},     {e | 0x48, sim::kKeyNum8},  {e | 0x50, sim::kKeyNum2},
        {e | 0x4B, sim::kKeyNum4}, {e | 0x4D, sim::kKeyNum6}, {0x0D, sim::kKeyNumPlus},   {0x0C, sim::kKeyNumMinus},
        {0x35, sim::kKeyNumSlash}, {0x19, sim::kKeyNumStar},  {0x34, sim::kKeyNumPeriod},
    };

    for (const uint16_t alt : {kLeftAlt, kRightAlt})
    {
        Window window;

        window.event(alt, true);

        for (const Pair& pair : pairs)
        {
            CAPTURE(pair.place);
            window.event(pair.place, true);
            window.event(pair.place, true); // the keyboard's repeat
            window.event(pair.place, false);
            CHECK(window.take() == Codes{pair.code, pair.code, up(pair.code)});
        }

        window.event(alt, false);
        CHECK(window.take().empty());
        window.event(0x02, true); // without the Alt the key itself
        window.event(0x02, false);
        CHECK(window.take() == Codes{sim::kKey1, up(sim::kKey1)});
    }
}

TEST_CASE("numpad by Alt: R and D are the throttle without an Alt")
{
    Window window;

    window.event(0x13, true);
    window.event(0x13, true); // the keyboard's repeat
    window.event(0x13, false);
    window.event(0x20, true);
    window.event(kLeftAlt, true); // an Alt pressed since: still the throttle, let go as itself
    window.event(0x20, false);
    window.event(0x13, true); // with an Alt the system's
    window.event(0x13, false);
    CHECK(window.take() ==
          Codes{sim::kKeyNumPlus, sim::kKeyNumPlus, up(sim::kKeyNumPlus), sim::kKeyNumMinus, up(sim::kKeyNumMinus)});
}

TEST_CASE("numpad by Alt: any other key with an Alt is the system's")
{
    Window window;

    window.event(kLeftAlt, true);

    for (const uint16_t place : {uint16_t{0x3E}, uint16_t{0x0F}, uint16_t{0x30}, uint16_t{0x39}, uint16_t{0x2A}})
    {
        window.event(place, true); // F4, Tab, B, Space, the left Shift
        window.event(place, false);
    }

    CHECK(window.take().empty());
    CHECK(NumpadByAlt::numpadPlace(0x4B) == 0); // the numpad's own keys are no stand-ins
}

TEST_CASE("numpad by Alt: a key held stays what it was when pressed")
{
    Window window;

    // The stick held to the left, then the throttle by Alt: the stick let go meanwhile reaches the game.
    window.event(e | 0x4B, true);
    window.event(kLeftAlt, true);
    window.event(e | 0x4B, true); // its repeat: still the stick
    window.event(0x0D, true);
    window.event(e | 0x4B, false);
    CHECK(window.take() == Codes{sim::kKeyLeft, sim::kKeyLeft, sim::kKeyNumPlus, up(sim::kKeyLeft)});

    // The Alt let go first: the numpad's key goes on and is let go as itself.
    window.event(kLeftAlt, false);
    window.event(0x0D, true);
    window.event(0x0D, false);
    CHECK(window.take() == Codes{sim::kKeyNumPlus, up(sim::kKeyNumPlus)});
    window.event(0x0D, true);
    window.event(0x0D, false);
    CHECK(window.take() == Codes{sim::kKeyEquals, up(sim::kKeyEquals)});

    // Ctrl let go while an Alt is held.
    window.event(0x1D, true);
    window.event(kRightAlt, true);
    window.event(0x1D, false);
    window.event(kRightAlt, false);
    CHECK(window.take() == Codes{sim::kKeyCtrl, up(sim::kKeyCtrl)});
}

TEST_CASE("numpad by Alt: the window left with keys held, and more keys than it follows")
{
    Window window;

    window.event(kLeftAlt, true);
    window.event(0x02, true);
    window.take();
    window.numpad.clear();
    window.keys = {};
    window.event(0x02, true);
    CHECK(window.take() == Codes{sim::kKey1});

    NumpadByAlt many;

    for (uint16_t place = 0x3B; place < 0x3B + NumpadByAlt::kKeys; ++place) // F1 and on
    {
        CHECK(many.pressed(place).place == place);
    }

    many.pressed(kLeftAlt);
    CHECK(many.pressed(0x02).place == 0x02); // no room: the system's, as without this
    CHECK_FALSE(many.pressed(0x02).pastAlt);
}
