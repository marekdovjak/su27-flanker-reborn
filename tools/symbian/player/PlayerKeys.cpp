#include "PlayerKeys.h"

#include "scene/OutsideLook.h"
#include "sim/Keys.h"

#include <iterator>

namespace reborn::player
{

namespace
{
constexpr uint16_t kExtended = sim::WindowKeys::kExtended;

struct Arrow
{
    int32_t scan;
    uint16_t place;  // the arrow's own
    uint16_t numpad; // with Shift: the view turned
};

constexpr Arrow kArrows[] = {
    {kScanLeft, kExtended | 0x4B, sim::kKeyNum4},
    {kScanRight, kExtended | 0x4D, sim::kKeyNum6},
    {kScanUp, kExtended | 0x48, sim::kKeyNum8},
    {kScanDown, kExtended | 0x50, sim::kKeyNum2},
};

struct Place
{
    int32_t scan;
    uint16_t place;
};

// A whole keyboard's keys that are the game's by their places, as on a PC (F1 to F11 and the numpad: placeOf).
constexpr Place kPlaces[] = {
    {kScanTab, sim::kKeyTab},        {kScanHome, kExtended | 0x47},     {kScanEnd, kExtended | 0x4F},
    {kScanPageUp, kExtended | 0x49}, {kScanPageDown, kExtended | 0x51}, {kScanInsert, kExtended | 0x52},
    {kScanDelete, kExtended | 0x53}, {kScanNumLock, kExtended | 0x45},  {kScanGrave, sim::kKeyGrave},
    {kScanMiddle, sim::kKeySpace},
};
// The numpad's from kScanNumSlash on.
constexpr uint16_t kNumpad[] = {
    kExtended | 0x35, sim::kKeyNumStar, sim::kKeyNumMinus, sim::kKeyNumPlus,   kExtended | 0x1C, sim::kKeyNum1,
    sim::kKeyNum2,    sim::kKeyNum3,    sim::kKeyNum4,     sim::kKeyNum5,      sim::kKeyNum6,    sim::kKeyNum7,
    sim::kKeyNum8,    sim::kKeyNum9,    sim::kKeyNum0,     sim::kKeyNumPeriod,
};
static_assert(std::size(kNumpad) == kScanNumPeriod - kScanNumSlash + 1);

uint16_t placeOf(int32_t scan)
{
    if (scan >= kScanF1 && scan <= kScanF11)
    {
        return scan == kScanF11 ? uint16_t{sim::kKeyF11} : static_cast<uint16_t>(sim::kKeyF1 + (scan - kScanF1));
    }

    if (scan >= kScanNumSlash && scan <= kScanNumPeriod)
    {
        return kNumpad[scan - kScanNumSlash];
    }

    for (const Place& p : kPlaces)
    {
        if (p.scan == scan)
        {
            return p.place;
        }
    }

    return 0;
}

struct Character
{
    char character;
    uint16_t place;
};

// The game's own keys by their characters, then those that stand for keys a phone has not.
constexpr Character kCharacters[] = {
    {'Q', sim::kKeyQ},
    {'W', sim::kKeyW},
    {'E', sim::kKeyE},
    {'T', sim::kKeyT},
    {'I', sim::kKeyI},
    {'O', sim::kKeyO},
    {'P', sim::kKeyP},
    {'A', sim::kKeyA},
    {'S', sim::kKeyS},
    {'F', sim::kKeyF},
    {'G', sim::kKeyG},
    {'H', sim::kKeyH},
    {'J', sim::kKeyJ},
    {'K', sim::kKeyK},
    {'L', sim::kKeyL},
    {'Z', sim::kKeyZ},
    {'X', sim::kKeyX},
    {'C', sim::kKeyC},
    {'V', sim::kKeyV},
    {'B', sim::kKeyB},
    {'M', sim::kKeyM},
    {'1', sim::kKey1},
    {'2', sim::kKey1 + 1},
    {'3', sim::kKey1 + 2},
    {'4', sim::kKey1 + 3},
    {'5', sim::kKey1 + 4},
    {'6', sim::kKey6},
    {'0', sim::kKey0},
    {'-', sim::kKeyMinus},
    {'=', sim::kKeyEquals},
    {'+', sim::kKeyEquals},
    {'[', sim::kKeyLeftBracket},
    {']', sim::kKeyRightBracket},
    {'(', sim::kKeyLeftBracket},
    {')', sim::kKeyRightBracket},
    {';', sim::kKeySemicolon},
    {'\'', sim::kKeyApostrophe},
    {'`', sim::kKeyGrave},
    {',', sim::kKeyComma},
    {'.', sim::kKeyPeriod},
    {'/', sim::kKeySlash},
    // The throttle as the program has it on a keyboard without a numpad (app.md), the target by N.
    {'R', sim::kKeyNumPlus},
    {'D', sim::kKeyNumMinus},
    {'N', sim::kKeyGrave},
};

uint16_t placeOfCharacter(char character)
{
    for (const Character& c : kCharacters)
    {
        if (c.character == character)
        {
            return c.place;
        }
    }

    return 0;
}
} // namespace

const PlayerKeys::Held* PlayerKeys::held(int32_t scan) const
{
    for (const Held& h : held_)
    {
        if (h.used && h.scan == scan)
        {
            return &h;
        }
    }

    return nullptr;
}

size_t PlayerKeys::press(int32_t scan, uint16_t place, bool ctrl, std::span<GameKey, kMost> keys)
{
    if (held(scan) != nullptr)
    {
        return 0; // pressed already: a character of a key that acted when it went down
    }

    for (Held& h : held_)
    {
        if (!h.used)
        {
            h = {scan, {place, true, ctrl}, true};
            keys[0] = h.key;

            return 1;
        }
    }

    return 0;
}

size_t PlayerKeys::down(int32_t scan, uint32_t modifiers, std::span<GameKey, kMost> keys)
{
    const bool ctrl = (modifiers & kModifierCtrls) != 0;
    const bool shift = (modifiers & kModifierShifts) != 0;

    for (const Arrow& arrow : kArrows)
    {
        if (arrow.scan == scan)
        {
            return press(scan, shift ? arrow.numpad : arrow.place, ctrl && !shift, keys);
        }
    }

    switch (scan)
    {
    case kScanSpace:
        return press(scan, shift ? sim::kKeyNum5 : sim::kKeySpace, false, keys); // with Shift the look ahead

    case kScanEnter:
        return press(scan, sim::kKeyTab, false, keys); // the lock

    case kScanBackspace:
        return press(scan, sim::kKeyBackspace, false, keys);

    default:
    {
        const uint16_t place = placeOf(scan);

        return place == 0 ? 0 : press(scan, place, ctrl, keys);
    }
    }
}

size_t PlayerKeys::character(int32_t scan, uint32_t code, uint32_t modifiers, bool repeated,
                             std::span<GameKey, kMost> keys)
{
    if (repeated)
    {
        // Of a key held only the view's turn goes on, as the keyboard's repeat of the numpad does on a PC.
        const Held* const h = held(scan);

        if (h != nullptr && scene::CameraKeysHeld::cameraKey(h->key.place))
        {
            keys[0] = h->key;
            return 1;
        }

        return 0;
    }

    if (scan == kScanBackspace || scan == kScanEnter || scan == kScanSpace || placeOf(scan) != 0 ||
        held(scan) != nullptr)
    {
        return 0;
    }

    const bool ctrl = (modifiers & kModifierCtrls) != 0;
    char character = 0;

    if (code >= 'a' && code <= 'z')
    {
        character = static_cast<char>(code - 'a' + 'A');
    }
    else if (ctrl && code >= 1 && code <= 26)
    {
        character = static_cast<char>(code - 1 + 'A'); // a letter with Ctrl comes as its control character
    }
    else if (code > ' ' && code < 0x7F)
    {
        character = static_cast<char>(code);
    }

    if (!ctrl && (character == 'U' || character == 'Y'))
    {
        wish_ = character == 'U' ? ViewWish::Outside : ViewWish::Map;
        return 0;
    }

    const uint16_t place = placeOfCharacter(character);

    return place == 0 ? 0 : press(scan, place, ctrl, keys);
}

size_t PlayerKeys::up(int32_t scan, std::span<GameKey, kMost> keys)
{
    for (Held& h : held_)
    {
        if (h.used && h.scan == scan)
        {
            h.used = false;
            keys[0] = {h.key.place, false, h.key.ctrl};

            return 1;
        }
    }

    return 0;
}

ViewWish PlayerKeys::wish()
{
    const ViewWish asked = wish_;

    wish_ = ViewWish::None;

    return asked;
}

void PlayerKeys::clear()
{
    held_ = {};
    wish_ = ViewWish::None;
}

} // namespace reborn::player
