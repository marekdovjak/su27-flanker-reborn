// The Symbian player's keyboard (tools/symbian/player/PlayerKeys): the phone's key events as the game's keys.
#include "PlayerKeys.h"

#include "unit/Test.h"

#include "sim/Keys.h"

using namespace reborn;
using namespace reborn::player;

namespace
{
constexpr uint16_t kExtended = sim::WindowKeys::kExtended;
constexpr uint32_t kShift = 0x500; // the left Shift and the single Shift's bit
constexpr uint32_t kCtrl = 0xA0;

struct Keyboard
{
    PlayerKeys keys;
    std::array<GameKey, PlayerKeys::kMost> given{};

    // What one event gave: its key, or one with no place.
    GameKey down(int32_t scan, uint32_t modifiers = 0)
    {
        return keys.down(scan, modifiers, given) == 0 ? GameKey{} : given[0];
    }
    GameKey character(int32_t scan, uint32_t code, uint32_t modifiers = 0, bool repeated = false)
    {
        return keys.character(scan, code, modifiers, repeated, given) == 0 ? GameKey{} : given[0];
    }
    GameKey up(int32_t scan)
    {
        return keys.up(scan, given) == 0 ? GameKey{} : given[0];
    }
};
} // namespace

TEST_CASE("player keys: the arrows are the arrows, with Shift the numpad's that turn the view")
{
    Keyboard k;
    CHECK(k.down(kScanLeft) == GameKey{kExtended | 0x4B, true, false});
    CHECK(k.character(kScanLeft, 63495) == GameKey{});
    CHECK(k.character(kScanLeft, 63495, 0, true) == GameKey{});
    CHECK(k.up(kScanLeft) == GameKey{kExtended | 0x4B, false, false});
    CHECK(k.up(kScanLeft) == GameKey{});

    CHECK(k.down(kScanUp, kShift) == GameKey{sim::kKeyNum8, true, false});
    CHECK(k.character(kScanUp, 63497, kShift, false) == GameKey{});
    CHECK(k.character(kScanUp, 63497, kShift, true) == GameKey{sim::kKeyNum8, true, false}); // the turn goes on
    CHECK(k.up(kScanUp) == GameKey{sim::kKeyNum8, false, false}); // Shift let go before it: the same key
    CHECK(k.down(kScanSpace, kShift) == GameKey{sim::kKeyNum5, true, false});
}

TEST_CASE("player keys: the keys by the thumbs fire, take the next weapon, lock")
{
    Keyboard k;
    CHECK(k.down(kScanSpace) == GameKey{sim::kKeySpace, true, false});
    CHECK(k.down(kScanLeft) == GameKey{kExtended | 0x4B, true, false}); // two at once
    CHECK(k.character(kScanSpace, ' ') == GameKey{});
    CHECK(k.up(kScanSpace) == GameKey{sim::kKeySpace, false, false});
    CHECK(k.down(kScanBackspace) == GameKey{sim::kKeyBackspace, true, false});
    CHECK(k.character(kScanBackspace, 8) == GameKey{});
    CHECK(k.down(kScanEnter) == GameKey{sim::kKeyTab, true, false});
    CHECK(k.character(kScanEnter, 13) == GameKey{});
}

TEST_CASE("player keys: a letter by its character, a digit on a letter's key by its own")
{
    Keyboard k;
    CHECK(k.down('G') == GameKey{});
    CHECK(k.character('G', 'g') == GameKey{sim::kKeyG, true, false});
    CHECK(k.character('G', 'g', 0, true) == GameKey{});
    CHECK(k.up('G') == GameKey{sim::kKeyG, false, false});
    CHECK(k.character('G', 'G', kShift) == GameKey{sim::kKeyG, true, false}); // Shift or Caps: the same
    k.up('G');
    CHECK(k.character('Q', '1') == GameKey{sim::kKey1, true, false}); // Fn + Q
    CHECK(k.up('Q') == GameKey{sim::kKey1, false, false});
    CHECK(k.character('R', 'r') == GameKey{sim::kKeyNumPlus, true, false});
    CHECK(k.character('D', 'd') == GameKey{sim::kKeyNumMinus, true, false});
    CHECK(k.character('N', 'n') == GameKey{sim::kKeyGrave, true, false});
    CHECK(k.character('9', '9') == GameKey{}); // nothing in the game
    CHECK(k.character('8', 0x20AC) == GameKey{});
}

TEST_CASE("player keys: Ctrl with a letter")
{
    Keyboard k;
    CHECK(k.character('E', 5, kCtrl) == GameKey{sim::kKeyE, true, true});
    CHECK(k.up('E') == GameKey{sim::kKeyE, false, true});
    CHECK(k.character('Q', 'q', kCtrl) == GameKey{sim::kKeyQ, true, true});
}

TEST_CASE("player keys: U and Y ask for a view, once")
{
    Keyboard k;
    CHECK(k.character('U', 'u') == GameKey{});
    CHECK(k.keys.wish() == ViewWish::Outside);
    CHECK(k.keys.wish() == ViewWish::None);
    CHECK(k.character('Y', 'y') == GameKey{});
    CHECK(k.keys.wish() == ViewWish::Map);
    CHECK(k.character('Y', 'y', 0, true) == GameKey{});
    CHECK(k.keys.wish() == ViewWish::None);
}

TEST_CASE("player keys: more keys than it keeps are not taken, the forgotten ones are free again")
{
    Keyboard k;
    size_t taken = 0;
    for (int32_t scan = 100; scan < 120; ++scan)
    {
        taken += k.character(scan, 'g').place != 0 ? 1u : 0u;
    }
    CHECK(taken == 12);
    k.keys.clear();
    CHECK(k.up(100) == GameKey{});
    CHECK(k.character(100, 'g') == GameKey{sim::kKeyG, true, false});
}
