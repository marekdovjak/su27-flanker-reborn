#include "sim/Keys.h"

#include "sim/World.h"

namespace reborn::sim
{

namespace
{
constexpr uint8_t released(uint8_t key)
{
    return static_cast<uint8_t>(key | kKeyReleased);
}

// A view modifier let go: with none held any more, the trim keys held are dropped (the top two bits stay).
void releaseModifiers(World& world, uint16_t keep)
{
    world.keys.modifiers = static_cast<uint16_t>(world.keys.modifiers & keep);

    if (world.keys.modifiers == 0)
    {
        world.input.heldTrims = static_cast<uint8_t>(world.input.heldTrims & ~kTrimKeys);
    }
}

// 1. The view modifiers. True when the key is one.
bool modifierKey(World& world, uint8_t key)
{
    KeyState& keys = world.keys;

    switch (key)
    {
    case kKeyCtrl:
    case kKeyAlt:
        keys.modifiers = static_cast<uint16_t>(keys.modifiers | kModCtrl);
        return true;

    case kKeyLeftShift:
        keys.modifiers = static_cast<uint16_t>(keys.modifiers | kModLeftShift);
        return true;

    case kKeyRightShift:
        keys.modifiers = static_cast<uint16_t>(keys.modifiers | kModRightShift);
        return true;

    case kKeyExtended6A:
    case kKeyExtended75:
        keys.modifiers = static_cast<uint16_t>(keys.modifiers | kModExtra);
        return true;

    case released(kKeyCtrl):
    case released(kKeyAlt):
        releaseModifiers(world, static_cast<uint16_t>(~kModCtrl));
        return true;

    case released(kKeyLeftShift):
        keys.modifiers = static_cast<uint16_t>(keys.modifiers & ~kModLeftShift);
        return true;

    case released(kKeyRightShift):
        // The right Shift let go: the next key let go is swallowed.
        if ((keys.modifiers & kModRightShift) != 0)
        {
            keys.modifiers = static_cast<uint16_t>((keys.modifiers & ~kModRightShift) | kModSwallow);
        }

        return true;

    case released(kKeyExtended6A):
    case released(kKeyExtended75):
        releaseModifiers(world, static_cast<uint16_t>(~kModExtra));
        return true;

    default:
        return false;
    }
}

void holdTrim(World& world, uint8_t bit, bool held)
{
    PlayerInput& input = world.input;

    input.heldTrims = static_cast<uint8_t>(held ? input.heldTrims | bit : input.heldTrims & ~bit);
}

// 2. With Ctrl or Alt: the game's commands. False for a key it does not know (on to the keys that always act).
bool commandKey(World& world, uint8_t key, bool mayCommand)
{
    PlayerAircraft& player = world.player;

    switch (key)
    {
    case kKeyQ: // the end of the flight
        world.keys.modifiers = 0;
        world.flightEnd = kFlightQuit;

        return true;

    case kKeyW: // the stores reloaded on the ground after a jettison, jettisoned in the air
        if (mayCommand)
        {
            player.storesKey(world);
        }

        return true;

    case kKeyE:
        if (mayCommand)
        {
            player.eject(world);
        }

        return true;

    case kKeyT:
        world.input.resetTrims();
        return true;

    case kKeyI:
        // The radar's cursor in the middle, its contacts cleared.
        if (mayCommand)
        {
            player.fireControl.centreCursor(world);
        }

        return true;

    case kKeyA: // the time accelerated: the clock's (only its advances change), not the steps'
        if (!world.timeShared() && world.frameClock.speed < FrameClock::kAccelerateBelowSpeed)
        {
            world.frameClock.accelerate();
        }

        return true;

    case kKeyS: // the sound key: its cycle is the sound's (audio), in the steps' order of its requests
        world.sounds.soundKey();
        return true;

    case kKeyJ: // the controls' indicator shown
        return true;

    case kKeyF: // the flaps, only up with a modifier
        if (mayCommand && (player.switches.on & Switches::kFlaps) != 0)
        {
            player.command(world, key);
        }

        return true;

    case kKeyB: // the air brake, only in
        if (mayCommand && (player.switches.on & Switches::kAirbrake) != 0)
        {
            player.command(world, key);
        }

        return true;

    case kKeyC: // the joystick centred, the trims 0
        world.input.centreJoystick();
        return true;

    case kKeyV:
        if (mayCommand)
        {
            player.command(world, key);
        }

        return true;

    case kKeyM: // the radio's messages shown or not
        player.cockpit = static_cast<uint16_t>(player.cockpit ^ kCockpitMessages);
        return true;

    case kKeySemicolon:
        holdTrim(world, kTrimPitchPlus, true);
        return true;

    case kKeyPeriod:
        holdTrim(world, kTrimPitchMinus, true);
        return true;

    case kKeyComma:
        holdTrim(world, kTrimRollPlus, true);
        return true;

    case kKeySlash:
        holdTrim(world, kTrimRollMinus, true);
        return true;

    case kKeyZ:
        holdTrim(world, kTrimRudderPlus, true);
        return true;

    case kKeyX:
        holdTrim(world, kTrimRudderMinus, true);
        return true;

    case released(kKeySemicolon):
        holdTrim(world, kTrimPitchPlus, false);
        return true;

    case released(kKeyPeriod):
        holdTrim(world, kTrimPitchMinus, false);
        return true;

    case released(kKeyComma):
        holdTrim(world, kTrimRollPlus, false);
        return true;

    case released(kKeySlash):
        holdTrim(world, kTrimRollMinus, false);
        return true;

    case released(kKeyZ):
        holdTrim(world, kTrimRudderPlus, false);
        return true;

    case released(kKeyX):
        holdTrim(world, kTrimRudderMinus, false);
        return true;

    default:
        return false;
    }
}

void setButton(World& world, uint16_t bit, bool held)
{
    PlayerInput& input = world.input;

    input.buttons = static_cast<uint16_t>(held ? input.buttons | bit : input.buttons & ~bit);
}

void holdControl(World& world, uint8_t bit, bool held)
{
    PlayerInput& input = world.input;

    input.heldControls = static_cast<uint8_t>(held ? input.heldControls | bit : input.heldControls & ~bit);
}

// A cursor key let go (not while a Shift is held).
void releaseCursor(World& world, uint16_t bit)
{
    if ((world.keys.modifiers & kModShift) == 0)
    {
        setButton(world, bit, false);
    }
}

void throttleDetentUp(PlayerInput& input)
{
    for (const int16_t detent : PlayerInput::kThrottleDetents)
    {
        if (input.throttle < detent)
        {
            input.throttle = detent;
            return;
        }
    }

    input.throttle = PlayerInput::kFullDeflection;
}

void throttleDetentDown(PlayerInput& input)
{
    for (size_t i = PlayerInput::kThrottleDetents.size(); i-- > 0;)
    {
        if (input.throttle > PlayerInput::kThrottleDetents[i])
        {
            input.throttle = PlayerInput::kThrottleDetents[i];
            return;
        }
    }

    input.throttle = 0;
}

// 3. Without Ctrl or Alt, while the player may command: the cockpit's keys and the aircraft's commands.
void cockpitKey(World& world, uint8_t key)
{
    KeyState& keys = world.keys;
    PlayerAircraft& player = world.player;

    // The radar's zoom, or in the ground mode while the radar searches the ground radar's step.
    FireControl& fireControl = player.fireControl;
    const bool groundRadar =
        keys.masterMode == kMasterGround && (fireControl.flags & FireControl::kRadarSearching) != 0;

    switch (key)
    {
    case kKeyEscape: // the end of the flight
        keys.modifiers = 0;
        world.flightEnd = kFlightQuit;
        break;

    case kKey1:
    case kKey1 + 1:
    case kKey1 + 2:
    case kKey1 + 3:
    case kKey1 + 4:
    case kKey6: // the master modes
        setButton(world, kButtonMasterMode, true);
        keys.masterMode = static_cast<int16_t>(key - kKey1);
        break;

    case kKey0:
    case kKeyBackspace:
    case kKeyCapsLock:
        setButton(world, kButtonNext, true);
        break;

    case released(kKey0):
    case released(kKeyBackspace):
    case released(kKeyCapsLock):
        setButton(world, kButtonNext, false);
        break;

    case kKeyMinus:
        if (groundRadar)
        {
            fireControl.groundStep = static_cast<int16_t>(fireControl.groundStep + 1);
        }
        else
        {
            keys.radarZoom = static_cast<int16_t>(keys.radarZoom + 1);
        }

        break;

    case kKeyEquals:
        if (groundRadar)
        {
            fireControl.groundStep = static_cast<int16_t>(fireControl.groundStep - 1);
        }
        else
        {
            keys.radarZoom = static_cast<int16_t>(keys.radarZoom - 1);
        }

        break;

    case kKeyTab:
        setButton(world, kButtonLock, true);
        break;

    case released(kKeyTab):
        setButton(world, kButtonLock, false);
        break;

    case kKeyF: // with a Shift only while the flaps are up
        if ((keys.modifiers & kModShift) == 0 || (player.switches.on & Switches::kFlaps) == 0)
        {
            player.command(world, key);
        }

        break;

    case kKeyB: // with a Shift only while the air brake is in
        if ((keys.modifiers & kModShift) == 0 || (player.switches.on & Switches::kAirbrake) == 0)
        {
            player.command(world, key);
        }

        break;

    case kKeyQ:
    case kKeyW:
    case kKeyE:
    case kKeyI:
    case kKeyO:
    case kKeyP:
    case kKeyLeftBracket:
    case kKeyRightBracket:
    case kKeyA:
    case kKeyG:
    case kKeyH:
    case kKeyK:
    case kKeyL:
    case kKeyC:
    case kKeyHome:
    case kKeyEnd:
    case kKeyInsert:
    case kKeyDelete:
    case released(kKeyW):
    case released(kKeyL):
        player.command(world, key);
        break;

    case kKeySemicolon:
        setButton(world, kButtonCursorUp, true);
        break;

    case kKeyPeriod:
        setButton(world, kButtonCursorDown, true);
        break;

    case kKeyComma:
        setButton(world, kButtonCursorLeft, true);
        break;

    case kKeySlash:
        setButton(world, kButtonCursorRight, true);
        break;

    case released(kKeySemicolon):
        releaseCursor(world, kButtonCursorUp);
        break;

    case released(kKeyPeriod):
        releaseCursor(world, kButtonCursorDown);
        break;

    case released(kKeyComma):
        releaseCursor(world, kButtonCursorLeft);
        break;

    case released(kKeySlash):
        releaseCursor(world, kButtonCursorRight);
        break;

    case kKeyApostrophe:
        setButton(world, kButtonCursors, false);
        break;

    case kKeyGrave:
        setButton(world, kButtonContact, true);
        break;

    case released(kKeyGrave):
        setButton(world, kButtonContact, false);
        break;

    case kKeySpace:
        setButton(world, kButtonFire, true);
        break;

    case released(kKeySpace):
        setButton(world, kButtonFire, false);
        break;

    case kKeyM: // the warnings cleared
        world.player.warnings.clear();
        break;

    case kKeyZ:
        holdControl(world, kHeldRudderLeft, true);
        break;

    case kKeyX:
        holdControl(world, kHeldRudderRight, true);
        break;

    case kKeyNumPlus:
        holdControl(world, kHeldThrottleUp, true);
        break;

    case kKeyNumMinus:
        holdControl(world, kHeldThrottleDown, true);
        break;

    case kKeyUp:
        holdControl(world, kHeldUp, true);
        break;

    case kKeyDown:
        holdControl(world, kHeldDown, true);
        break;

    case kKeyLeft:
        holdControl(world, kHeldLeft, true);
        break;

    case kKeyRight:
        holdControl(world, kHeldRight, true);
        break;

    case released(kKeyZ):
        holdControl(world, kHeldRudderLeft, false);
        break;

    case released(kKeyX):
        holdControl(world, kHeldRudderRight, false);
        break;

    case released(kKeyNumPlus):
        holdControl(world, kHeldThrottleUp, false);
        break;

    case released(kKeyNumMinus):
        holdControl(world, kHeldThrottleDown, false);
        break;

    case released(kKeyUp):
        holdControl(world, kHeldUp, false);
        break;

    case released(kKeyDown):
        holdControl(world, kHeldDown, false);
        break;

    case released(kKeyLeft):
        holdControl(world, kHeldLeft, false);
        break;

    case released(kKeyRight):
        holdControl(world, kHeldRight, false);
        break;

    case kKeyPageUp:
        throttleDetentUp(world.input);
        break;

    case kKeyPageDown:
        throttleDetentDown(world.input);
        break;

    default:
        break;
    }

    fireControl.limitGroundStep(keys.masterMode);
}
} // namespace

void handleKey(World& world, uint8_t key)
{
    const PlayerAircraft& player = world.player;
    const bool mayCommand = world.playerPlaced && (player.cockpit & kCockpitEjected) == 0 && player.health > 0;

    if (modifierKey(world, key))
    {
        return;
    }

    if ((world.keys.modifiers & kModSwallow) != 0 && (key & kKeyReleased) != 0)
    {
        world.keys.modifiers = static_cast<uint16_t>(world.keys.modifiers & ~kModSwallow);
        return;
    }

    if ((world.keys.modifiers & kModCommand) != 0)
    {
        if (commandKey(world, key, mayCommand))
        {
            return;
        }
    }
    else if (mayCommand)
    {
        cockpitKey(world, key);
    }

    // 4. The keys that always act: the smoke trails (T: the player's two, on or off, sim.md "Trails"), the pause (S:
    // the clock's speed, stopped or the normal speed again; only its advances change), the views (the picture's).
    if (key == kKeyT)
    {
        toggleSmoke(world);
    }

    if (key == kKeyS && !world.timeShared())
    {
        world.frameClock.togglePause();
    }

    if (world.viewKeys != nullptr && isViewKey(key, (world.viewKeysAllowed & 1) != 0))
    {
        world.viewKeys->viewKey(world, key);
    }
}

bool isTrackViewKey(uint8_t key)
{
    if (key >= kKeyF1 && key <= kKeyF10)
    {
        return true;
    }

    switch (key)
    {
    case kKeyNumStar:
    case kKeyNumLock:
    case kKeyNum7:
    case kKeyNum8:
    case kKeyNum9:
    case kKeyNum4:
    case kKeyNum5:
    case kKeyNum6:
    case kKeyNum1:
    case kKeyNum2:
    case kKeyNum3:
    case kKeyNum0:
    case kKeyNumPeriod:
    case kKeyNumSlash:
    case kKeyNum0 | kKeyReleased:
        return true;
    default:
        return false;
    }
}

bool isViewKey(uint8_t key, bool viewKeysAllowed)
{
    switch (key)
    {
    case kKeyNumStar:
    case kKeyF9:
    case kKeyNumLock:
    case kKeyNum7:
    case kKeyNum8:
    case kKeyNum9:
    case kKeyNum4:
    case kKeyNum5:
    case kKeyNum6:
    case kKeyNum1:
    case kKeyNum2:
    case kKeyNum3:
    case kKeyNumPeriod:
    case kKeyNumSlash:
    case kKeyNum0:
    case kKeyNum0 | kKeyReleased:
        return true;
    default:
        return viewKeysAllowed && ((key >= kKeyF1 && key <= kKeyF10 && key != kKeyF9) || key == kKeyF11);
    }
}

// ---- the window's keys

namespace
{
constexpr uint16_t kScanLeftShift = 0x2A;
constexpr uint16_t kScanRightShift = 0x36;
constexpr uint16_t kScanAlt = 0x38;
constexpr uint16_t kScanF10 = 0x44;
constexpr uint16_t kScanRightCtrl = WindowKeys::kExtended | 0x1D;
constexpr uint16_t kScanNumLock = WindowKeys::kExtended | 0x45;
constexpr uint16_t kScanNumSlash = WindowKeys::kExtended | 0x35;

// A key's code as the original's key messages make it: the scan code's 7 bits; the right Ctrl the code of Alt,
// NumLock (extended) the code of Pause, the numpad's / 0x74; any other extended key its code with 0x20 set.
uint8_t windowKeyCode(uint16_t scanCode)
{
    const uint16_t key = scanCode & (WindowKeys::kExtended | 0x7F);

    if (key == kScanRightCtrl)
    {
        return kKeyAlt;
    }

    if (key == kScanNumLock)
    {
        return kKeyNumLock;
    }

    if (key == kScanNumSlash)
    {
        return kKeyNumSlash;
    }

    if ((key & WindowKeys::kExtended) != 0)
    {
        return static_cast<uint8_t>((key & 0x7F) | 0x20);
    }

    return static_cast<uint8_t>(key);
}

bool isAlt(uint16_t scanCode)
{
    return (scanCode & 0x7F) == kScanAlt;
}

uint8_t shiftBit(uint16_t scanCode)
{
    return scanCode == kScanLeftShift ? 1 : (scanCode == kScanRightShift ? 2 : 0);
}
} // namespace

size_t WindowKeys::pressed(uint16_t scanCode, std::array<uint8_t, 2>& codes)
{
    // The Alts are the system's keys, and so is every key while one is held (the window's own: Alt+B): none reaches
    // the key queue.
    if (isAlt(scanCode))
    {
        altsHeld_ = static_cast<uint8_t>(altsHeld_ | ((scanCode & kExtended) != 0 ? 2 : 1));
        return 0;
    }

    shiftsHeld_ = static_cast<uint8_t>(shiftsHeld_ | shiftBit(scanCode));

    if (altsHeld_ != 0)
    {
        return 0;
    }

    const uint8_t code = windowKeyCode(scanCode);

    if (code == kKeyLeftShift || code == kKeyRightShift)
    {
        shiftsQueued_ = static_cast<uint8_t>(shiftsQueued_ | (code == kKeyLeftShift ? 1 : 2));
    }

    codes[0] = code;

    return 1;
}

size_t WindowKeys::released(uint16_t scanCode, std::array<uint8_t, 2>& codes)
{
    if (isAlt(scanCode))
    {
        altsHeld_ = static_cast<uint8_t>(altsHeld_ & ((scanCode & kExtended) != 0 ? ~2 : ~1));
        return 0;
    }

    shiftsHeld_ = static_cast<uint8_t>(shiftsHeld_ & ~shiftBit(scanCode));

    // F10 and every key let go while an Alt is held are the system's.
    if (altsHeld_ != 0 || scanCode == kScanF10)
    {
        return 0;
    }

    const uint8_t code = windowKeyCode(scanCode);

    if (code != kKeyLeftShift && code != kKeyRightShift)
    {
        codes[0] = static_cast<uint8_t>(code | kKeyReleased);
        return 1;
    }

    // A Shift let go: with no Shift held any more both queued Shifts let go, else only its own.
    size_t count = 0;
    const uint8_t own = code == kKeyLeftShift ? 1 : 2;
    const uint8_t letGo = shiftsHeld_ == 0 ? shiftsQueued_ : static_cast<uint8_t>(shiftsQueued_ & own);

    if ((letGo & 1) != 0)
    {
        codes[count++] = static_cast<uint8_t>(kKeyLeftShift | kKeyReleased);
    }

    if ((letGo & 2) != 0)
    {
        codes[count++] = static_cast<uint8_t>(kKeyRightShift | kKeyReleased);
    }

    shiftsQueued_ = static_cast<uint8_t>(shiftsQueued_ & ~letGo);

    return count;
}

uint16_t windowScanCode(uint8_t code)
{
    if (code == kKeyAlt)
    {
        return kScanRightCtrl;
    }

    if (code == kKeyNumSlash)
    {
        return kScanNumSlash;
    }

    if (code >= kKeyHome && code <= kKeyDelete)
    {
        return static_cast<uint16_t>(WindowKeys::kExtended | (code - 0x20));
    }

    return code;
}

} // namespace reborn::sim
