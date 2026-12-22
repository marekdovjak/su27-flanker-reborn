// The key handler's part of the simulation: what a key does in a flight (.claude/docs/sim.md "The keys"). A key is the
// code the original's key queue holds: the PC keyboard's scan code, an extended key's code + 0x20, + 0x80 when let go
// (trace.md "CTRL"). The view and sound keys are left to the picture.
#pragma once

#include "core/Types.h"

#include <array>

namespace reborn::sim
{

class SimObject;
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
    kKeyNumStar = 0x37,
    kKeyF1 = 0x3B,
    kKeyF2 = 0x3C,
    kKeyF3 = 0x3D,
    kKeyF4 = 0x3E,
    kKeyF5 = 0x3F,
    kKeyF6 = 0x40,
    kKeyF7 = 0x41,
    kKeyF8 = 0x42,
    kKeyF9 = 0x43,
    kKeyF10 = 0x44,
    kKeyNumLock = 0x45, // also Pause
    kKeyNum7 = 0x47,
    kKeyNum8 = 0x48,
    kKeyNum9 = 0x49,
    kKeyNumMinus = 0x4A,
    kKeyNum4 = 0x4B,
    kKeyNum5 = 0x4C,
    kKeyNum6 = 0x4D,
    kKeyNumPlus = 0x4E,
    kKeyNum1 = 0x4F,
    kKeyNum2 = 0x50,
    kKeyNum3 = 0x51,
    kKeyNum0 = 0x52,
    kKeyNumPeriod = 0x53,
    kKeyF11 = 0x57,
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
    kKeyNumSlash = 0x74,   // the numpad's / as the window queues it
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

// What the keys set beside the pilot's controls (PlayerInput) and the aircraft (PlayerAircraft::command).
struct KeyState
{
    uint16_t modifiers = 0;
    int16_t masterMode = kMasterNavigation;
    int16_t radarZoom = 0;
};

// The picture's part of the key handler: the views' keys (F1..F8, F10, F11 a view, its key again the next object;
// the numpad, numpad * and /, NumLock and F9 the current view's command; numpad 0 pressed and let go the peek), handed
// on as the key handler meets them, so in the step whose track records hold them (scene.md "The views").
class ViewKeys
{
public:
    // A view's F-key (only while the mission allows the view keys), a command's key or the peek's.
    virtual void viewKey(World& world, uint8_t key) = 0;
    // A numpad key straight to the current view's command (the player's step turns the cursor buttons into them).
    virtual void viewCommand(World& world, uint8_t key) = 0;

    // What else the original tells its views in a step (no state of the simulation depends on any of them):
    // a body released from an aircraft's station (a view that follows weapons takes it when it watches the shooter),
    virtual void weaponReleased(World&, const SimObject& /*shooter*/, SimObject& /*weapon*/) {}
    // an ejection seat or its parachute come from `from` (the views go on with it when they watched that one),
    virtual void seatMade(World&, const SimObject& /*from*/, SimObject& /*seat*/) {}
    // and the player's flight over: the outside view at once.
    virtual void flightOver(World&) {}

protected:
    ~ViewKeys() = default;
};

// True for a key the key handler hands to the views (with `viewKeysAllowed` the F-keys too).
bool isViewKey(uint8_t key, bool viewKeysAllowed);

// The view keys of a played track: F1..F10, the numpad but its - and +, numpad * and /, NumLock, numpad 0 let go. One
// of them from the window (the key queue) while a track plays drops the track's own from then on.
bool isTrackViewKey(uint8_t key);

// A key through the key handler, as the original's HandleKey: the view modifiers; with Ctrl or Alt the game's
// commands; without them, while the player may command, the cockpit's keys and the aircraft's commands; then the keys
// that always act (the smoke trails, sim/Trail.h; the pause and the views: the clock's and the picture's).
void handleKey(World& world, uint8_t key);

// The window's key messages as the original turns them into its key queue's codes (sim.md "The window's keys"). A key
// comes by its place on the keyboard: the PC keyboard's scan code (set 1), kExtended added for an extended key (its
// 0xE0 prefix), whatever the layout. The keyboard's repeat of a key held comes as that key pressed again.
class WindowKeys
{
public:
    static constexpr uint16_t kExtended = 0x100;

    // A key pressed (or repeated), a key let go: the codes for the key queue (none, one, or two when the last Shift
    // let go lets go of both) into `codes`, their count.
    size_t pressed(uint16_t scanCode, std::array<uint8_t, 2>& codes);
    size_t released(uint16_t scanCode, std::array<uint8_t, 2>& codes);

private:
    uint8_t altsHeld_ = 0;     // bit 0 the left Alt, bit 1 the right Alt
    uint8_t shiftsHeld_ = 0;   // bit 0 the left Shift, bit 1 the right Shift
    uint8_t shiftsQueued_ = 0; // the Shifts whose press the key queue holds and whose let go it does not yet
};

// The place of a key queue's code (a script's key given as the window's key): the scan code WindowKeys turns into it,
// the right Ctrl for the code of Alt (the Alts are the system's keys).
uint16_t windowScanCode(uint8_t code);

} // namespace reborn::sim
