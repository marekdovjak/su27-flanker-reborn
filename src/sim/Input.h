// The pilot's controls as given: the stick, the pedals and the throttle as the keys or a track set them, the trims,
// the buttons, the keys held, the look angles (.claude/docs/sim.md "The pilot's controls"). The flight model reads them
// through the controls it makes of them (Controls_update: the flight model's).
#pragma once

#include "core/Types.h"
#include "sim/Joystick.h"

#include <array>

namespace reborn::sim
{

// The buttons (PlayerInput::buttons, and keys: those pressed since the last step).
enum InputButton : uint16_t
{
    kButtonFire = 0x1,
    kButtonNext = 0x2,
    kButtonLock = 0x10,
    kButtonContact = 0x20,
    kButtonMasterMode = 0x40,
    kButtonGun = 0x100,      // the joystick's (a track records it): the key C's command
    kButtonAirbrake = 0x200, // the joystick's: the key B's command
    kButtonCursorLeft = 0x1000,
    kButtonCursorRight = 0x2000,
    kButtonCursorUp = 0x4000,
    kButtonCursorDown = 0x8000,
    kButtonCursors = 0xF000,
};

// The stick keys held (PlayerInput::heldControls).
enum HeldControl : uint8_t
{
    kHeldLeft = 0x1,
    kHeldRight = 0x2,
    kHeldUp = 0x4,
    kHeldDown = 0x8,
    kHeldThrottleUp = 0x10,
    kHeldThrottleDown = 0x20,
    kHeldRudderLeft = 0x40,
    kHeldRudderRight = 0x80,
};

// The trim keys held (PlayerInput::heldTrims; its top two bits are not known and kept).
enum HeldTrim : uint8_t
{
    kTrimRollPlus = 0x1,
    kTrimRollMinus = 0x2,
    kTrimPitchPlus = 0x4,
    kTrimPitchMinus = 0x8,
    kTrimRudderPlus = 0x10,
    kTrimRudderMinus = 0x20,
    kTrimKeys = 0x3F,
};

struct PlayerInput
{
    static constexpr int16_t kFullDeflection = 0x1000;
    static constexpr int16_t kTrimLimit = 0x800;
    // The keyboard's pitch step and its growth before any key was read: the original's initial values (verified
    // 2026-12-19: a track's trace keeps the step 4 throughout).
    static constexpr int16_t kInitialPitchStep = 4;
    // The throttle's detents: Page Up and Page Down go to the next.
    static constexpr std::array<int16_t, 3> kThrottleDetents{0x333, 0xDE8, 0xEA6};

    // The six a track records, in its order (data::TrackControl).
    uint16_t keys = 0;    // the buttons pressed since the last step (each reader clears the bit it handled)
    uint16_t buttons = 0; // the buttons held
    int16_t pitch = 0;    // -0x1000..0x1000
    int16_t roll = 0;
    int16_t rudder = 0;
    int16_t throttle = 0; // 0..0x1000
    // The pilot's trims, added to the stick by the keyboard's controls.
    int16_t trimPitch = 0;
    int16_t trimRoll = 0;
    int16_t trimRudder = 0;
    uint8_t heldControls = 0;
    uint8_t heldTrims = 0;
    int16_t pitchStep = kInitialPitchStep;
    int16_t pitchGrowth = kInitialPitchStep;
    uint16_t buttonsCopied = 0; // the buttons last copied into keys
    // The look angles (the fire control reads them, M6c).
    int16_t lookAzimuth = 0;
    int16_t lookElevation = 0;

    // The joystick (sim.md "The joystick"): its readings as the step sees them (the flight's run sets them before
    // each step), whether it reads the controls (the reader chosen when the player's aircraft is placed), the device,
    // the calibration as the reader keeps it, the control buttons last read from it.
    JoystickReading joystick;
    bool joystickReads = false;
    JoystickDevice joystickDevice;
    uint8_t joystickAxes = 0; // data::JoystickAxisBit: the axes the calibration reads
    std::array<uint16_t, data::JoystickCalibration::kButtonCombinations> joystickButtonTable{};
    JoystickAxis joystickX;
    JoystickAxis joystickY;
    JoystickAxis joystickRudder;
    int16_t throttlePairs = 0;
    std::array<int16_t, 2 * data::JoystickCalibration::kMaxThrottlePairs> throttleTable{};
    uint16_t joystickButtons = 0;

    // PlayerAircraft_init's part: the six, the trims and the keys held 0 (the pitch step and the look kept).
    void clear();
    // The trims 0 (Ctrl+T, the joystick centred).
    void resetTrims();
    // The controls' reader chosen (when the player's aircraft is placed): the joystick's with the setup's
    // calibration, centred, when the setup selects it; else the keyboard's.
    void selectReader(const JoystickSetup& setup);
    // Ctrl+C: the joystick's centres where its stick and rudder are now (with the joystick's reader only), the trims 0.
    void centreJoystick();
    // The six as a track gives them, in its order.
    void setRecorded(const std::array<int16_t, 6>& controls);
    // Each step of a flight not played from a track, while the player lives: the trim keys move the trims, the
    // controls are read (by the keyboard or the joystick), the buttons that changed copied into keys.
    void updateTrims();
    // The joystick's controls: its buttons by the calibration's table, the stick around the trims, the rudder and the
    // throttle by the joystick when the calibration reads them, else by their keys.
    void readJoystick();
    // The keyboard's controls: the pitch keys by a growing step, the roll keys around the trim, then the rudder and
    // throttle keys.
    void readKeyboard();
    void rudderKeys();
    void throttleKeys();
};

} // namespace reborn::sim
