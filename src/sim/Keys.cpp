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
    case kKeyW:
        // The stores reloaded on the ground after a jettison, jettisoned in the air: with the weapons (M6c).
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
        // The radar's cursor or its contacts cleared: the fire control's (M6c).
        return true;
    case kKeyA: // the time accelerated: the clock's (only its advances change), not the steps'
        if (world.frameClock.speed < FrameClock::kAccelerateBelowSpeed)
        {
            world.frameClock.accelerate();
        }
        return true;
    case kKeyS: // the sound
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
    case kKeyC: // the joystick centred (the platform's input), the trims 0
        world.input.resetTrims();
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
    const bool groundRadar =
        keys.masterMode == kMasterGround && (keys.fireControlFlags & KeyState::kRadarSearching) != 0;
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
            keys.groundRadarStep = static_cast<int16_t>(keys.groundRadarStep + 1);
        }
        else
        {
            keys.radarZoom = static_cast<int16_t>(keys.radarZoom + 1);
        }
        break;
    case kKeyEquals:
        if (groundRadar)
        {
            keys.groundRadarStep = static_cast<int16_t>(keys.groundRadarStep - 1);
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
    case kKeyM:
        // The warnings cleared: the avionics' (M6c).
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
    if (keys.groundRadarStep < 0)
    {
        keys.groundRadarStep = 0;
    }
    else if (keys.groundRadarStep >= 2)
    {
        keys.groundRadarStep = 2;
    }
    if (keys.masterMode == kMasterGround && keys.groundRadarStep == 2)
    {
        keys.cursorX = 0;
    }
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
    // 4. The keys that always act: the smoke trails (T: objects of the effects, M6), the pause (S: the clock's speed,
    // stopped or the normal speed again; only its advances change), the views (the picture's).
    if (key == kKeyS)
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

} // namespace reborn::sim
