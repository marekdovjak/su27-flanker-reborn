// The key handler's part of the simulation: what a key does in a flight (.claude/docs/sim.md "The keys"). A key is the
// code the original's key queue holds: the PC keyboard's scan code, an extended key's code + 0x20, + 0x80 when let go
// (trace.md "CTRL"). The view and sound keys are left to the picture.
#pragma once

#include "core/Types.h"

namespace reborn::sim
{

class World;

// The key codes the handler names.
enum Key : uint8_t
{
    kKeyEscape = 0x01,
    kKey1 = 0x02,
    kKey6 = 0x07,
    kKey0 = 0x0B,
    kKeyMinus = 0x0C,
    kKeyEquals = 0x0D,
    kKeyBackspace = 0x0E,
    kKeyTab = 0x0F,
    kKeyQ = 0x10,
    kKeyW = 0x11,
    kKeyE = 0x12,
    kKeyT = 0x14,
    kKeyI = 0x17,
    kKeyO = 0x18,
    kKeyP = 0x19,
    kKeyLeftBracket = 0x1A,
    kKeyRightBracket = 0x1B,
    kKeyCtrl = 0x1D,
    kKeyA = 0x1E,
    kKeyS = 0x1F,
    kKeyF = 0x21,
    kKeyG = 0x22,
    kKeyH = 0x23,
    kKeyJ = 0x24,
    kKeyK = 0x25,
    kKeyL = 0x26,
    kKeySemicolon = 0x27,
    kKeyApostrophe = 0x28,
    kKeyGrave = 0x29,
    kKeyLeftShift = 0x2A,
    kKeyZ = 0x2C,
    kKeyX = 0x2D,
    kKeyC = 0x2E,
    kKeyV = 0x2F,
    kKeyB = 0x30,
    kKeyM = 0x32,
    kKeyComma = 0x33,
    kKeyPeriod = 0x34,
    kKeySlash = 0x35,
    kKeyRightShift = 0x36,
    kKeyAlt = 0x38, // also the right Ctrl
    kKeySpace = 0x39,
    kKeyCapsLock = 0x3A,
    kKeyNumMinus = 0x4A,
    kKeyNumPlus = 0x4E,
    kKeyHome = 0x67,
    kKeyUp = 0x68,
    kKeyPageUp = 0x69,
    kKeyExtended6A = 0x6A, // a view modifier (which key is not known)
    kKeyLeft = 0x6B,
    kKeyRight = 0x6D,
    kKeyEnd = 0x6F,
    kKeyDown = 0x70,
    kKeyPageDown = 0x71,
    kKeyInsert = 0x72,
    kKeyDelete = 0x73,
    kKeyExtended75 = 0x75, // a view modifier (which key is not known)
    kKeyReleased = 0x80,   // the key let go
};

// The view modifiers held (bits of KeyState::modifiers).
enum KeyModifier : uint16_t
{
    kModLeftShift = 0x1,
    kModRightShift = 0x2,
    kModShift = 0x3,
    kModCtrl = 0x10,      // Ctrl, Alt, the right Ctrl
    kModExtra = 0x20,     // the keys 0x6A and 0x75
    kModCommand = 0x30,   // with Ctrl or Alt: the game's commands
    kModSwallow = 0x1000, // the right Shift let go: the next key let go is swallowed
};

// The master modes (KeyState::masterMode).
enum MasterMode : int16_t
{
    kMasterNavigation = 0,
    kMasterLongRange = 1,
    kMasterCloseCombat = 2,
    kMasterGround = 3,
    kMasterBoresight = 4,
    kMasterHelmet = 5,
};

// What the keys set beside the pilot's controls (PlayerInput) and the aircraft (PlayerAircraft::command). The fire
// control's part is kept here until the fire control comes (M6c), which reads it.
struct KeyState
{
    static constexpr uint16_t kRadarSearching = 0x10; // fireControlFlags: the radar searches

    uint16_t modifiers = 0;
    int16_t masterMode = kMasterNavigation;
    int16_t radarZoom = 0;
    int16_t groundRadarStep = 0;
    int16_t cursorX = 0;
    uint16_t fireControlFlags = 0; // the fire control's flags: set by the fire control (M6c), read by - and =
};

// A key through the key handler, as the original's HandleKey: the view modifiers; with Ctrl or Alt the game's
// commands; without them, while the player may command, the cockpit's keys and the aircraft's commands; then the keys
// that always act (the smoke trails: planned with the effects; the pause and the views: the clock's and the picture's).
void handleKey(World& world, uint8_t key);

} // namespace reborn::sim
