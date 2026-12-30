// The player's controls (.claude/docs/controls.md): what can be assigned (the functions of a flight), the keys and the
// controls of joysticks and gamepads assigned to them, how an axis is tuned, and the file that keeps it (controls.ini
// in the user's folder). A key is its place on the keyboard: the PC keyboard's scan code (set 1), 0x100 added for an
// extended key. Nothing here knows a window, a device or the simulation. Portable.
#pragma once

#include "core/Types.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace reborn::data
{

inline constexpr char kControlsName[] = "controls.ini";

// ---- the functions

enum class ControlGroup : uint8_t
{
    Axes,
    Flight,
    Weapons,
    Sensors,
    Wingmen,
    Views,
    Program,
};
inline constexpr size_t kControlGroups = 7;

enum KeyModifierBit : uint8_t
{
    kWithCtrl = 1,
    kWithShift = 2,
    kWithAlt = 4,
};

// A key with what is held beside it; place 0: none.
struct KeyChord
{
    uint16_t place = 0;
    uint8_t with = 0; // KeyModifierBit

    bool operator==(const KeyChord&) const = default;
};

inline constexpr size_t kKeysEach = 3; // the keys a function may have at once
using FunctionKeys = std::array<KeyChord, kKeysEach>;

struct ControlFunction
{
    std::string_view id;   // in the file
    std::string_view name; // on the page
    ControlGroup group = ControlGroup::Flight;
    // The original's own key (or this program's), which the function is to everything after the assignments.
    KeyChord gives;
    FunctionKeys usual;   // the keys it has until the player changes them
    bool held = false;    // it acts as long as it is held (told only of those given with Ctrl)
    bool repeats = false; // a button held goes on as a key held does by the keyboard's repeat
};

// The four axes come first, by these numbers.
enum AxisFunction : uint8_t
{
    kAxisRoll,
    kAxisPitch,
    kAxisRudder,
    kAxisThrottle,
};
inline constexpr size_t kAxisFunctions = 4;
inline constexpr size_t kControlFunctions = 93;
inline constexpr uint8_t kNoFunction = 0xFF;

std::span<const ControlFunction, kControlFunctions> controlFunctions();
// By its id in the file; kNoFunction for none.
uint8_t controlFunctionOf(std::string_view id);

// A key's name in the file (US keyboard, `0x..` for one without a name) and back; 0 for no name of a key. `scratch`
// holds a name that is made.
std::string_view keyPlaceName(uint16_t place, std::array<char, 8>& scratch);
uint16_t keyPlaceOf(std::string_view name);
// Ctrl, Shift or Alt themselves.
bool isModifierPlace(uint16_t place);

// ---- the devices

// A joystick or a gamepad as it is known again when it is plugged in: its maker's and its product's numbers and which
// one of several alike.
struct DeviceId
{
    uint16_t vendor = 0;
    uint16_t product = 0;
    uint8_t ordinal = 0; // 0 the first of its kind
    bool gamepad = false;

    bool operator==(const DeviceId&) const = default;
};

// The hat's sides, bits of DeviceState::hats.
enum HatSide : uint8_t
{
    kHatUp = 1,
    kHatRight = 2,
    kHatDown = 4,
    kHatLeft = 8,
};

// A device as it is now. A gamepad's axes and buttons are in their standard order, whatever the pad: the left stick
// across and along, the right stick, the left and the right trigger (0 to 32767); the buttons as kPadButtonNames.
struct DeviceState
{
    static constexpr size_t kMostAxes = 16;
    static constexpr size_t kMostHats = 4;
    static constexpr size_t kMostButtons = 64;
    DeviceId id;
    std::string_view name;
    uint32_t axisCount = 0;
    uint32_t buttonCount = 0;
    uint32_t hatCount = 0;
    std::array<int16_t, kMostAxes> axes{};
    std::array<uint8_t, kMostHats> hats{};
    uint64_t pressed = 0; // bit i: button i
};
inline constexpr std::array<std::string_view, 14> kPadButtonNames{
    "A", "B", "X", "Y", "LB", "RB", "L STICK", "R STICK", "UP", "DOWN", "LEFT", "RIGHT", "VIEW", "MENU"};
inline constexpr std::array<std::string_view, 6> kPadAxisNames{"LEFT X", "LEFT Y", "RIGHT X", "RIGHT Y", "LT", "RT"};

// A part of a device that can be assigned.
struct DeviceControl
{
    enum class Kind : uint8_t
    {
        None,
        Button,
        Hat,      // one side of it
        Axis,     // the whole, for an axis function
        AxisLow,  // pushed to its low end, as a button
        AxisHigh, // to its high end
    };
    Kind kind = Kind::None;
    uint8_t number = 0; // from 0
    uint8_t side = 0;   // HatSide

    bool operator==(const DeviceControl&) const = default;
};
// Its name in the file (`button1`, `hat1-up`, `axis3`, `axis6+`), numbers from 1; and back, Kind::None for no name.
std::string_view deviceControlName(const DeviceControl& control, std::array<char, 16>& scratch);
DeviceControl deviceControlOf(std::string_view name);
// Whether it is pressed: an axis past three fifths of its way.
bool deviceControlHeld(const DeviceState& device, const DeviceControl& control);
// Whether the device has it.
bool deviceHas(const DeviceState& device, const DeviceControl& control);

// How an axis reaches the flight. As it stands here: exactly as the device gives it.
struct AxisTuning
{
    static constexpr uint8_t kMostDeadZone = 50;
    static constexpr int8_t kMostCurve = 100;
    static constexpr uint8_t kLeastRange = 10;
    uint8_t deadZone = 0;    // %, of the way from the middle (the throttle: from idle), that gives nothing
    int8_t curve = 0;        // -100 (quick about the middle) to 100 (gentle there)
    uint8_t range = 100;     // %, of the way that already gives the whole
    uint8_t output = 100;    // %, of the whole that the end gives
    bool reversed = false;
    // The simulation squares the stick's and the rudder's deflection after all this, as the original; true: it does
    // not. Nothing for the throttle, which is never squared.
    bool linear = false;

    bool operator==(const AxisTuning&) const = default;
};
// An axis's deflection 0..1 as tuned (without the reverse), for the way 0..1.
double tunedDeflection(const AxisTuning& tuning, double way);
// The axis -32768..32767 as the simulation's joystick reads it (0..0x3FFF, its middle 0x2000). `lever`: the throttle,
// which has no middle: idle at the high end, full at the low one.
int16_t tunedReading(const AxisTuning& tuning, int16_t raw, bool lever);
// What the flight makes of it in the end, for the page: 0..1 from one end to the other, the middle 0.5 (`lever`: from
// idle to full), the simulation's square in it.
double flownPlace(const AxisTuning& tuning, int16_t raw, bool lever);

// ---- the assignments

struct DeviceBinding
{
    DeviceControl control;
    uint8_t function = kNoFunction;
    AxisTuning tuning; // an axis function's

    bool operator==(const DeviceBinding&) const = default;
};

// What one device's controls do. A control does one thing; a function may have several controls.
struct DeviceProfile
{
    static constexpr size_t kMostBindings = 96;
    static constexpr size_t kMostName = 48;
    DeviceId id;
    std::array<char, kMostName> name{}; // as the device called itself, for the page while it is unplugged; 0 ends it
    size_t count = 0;
    std::array<DeviceBinding, kMostBindings> bindings{};

    std::string_view nameText() const;
    void setName(std::string_view text);
    std::span<const DeviceBinding> all() const
    {
        return {bindings.data(), count};
    }
    const DeviceBinding* find(const DeviceControl& control) const;
    // The function's first control; null for none.
    const DeviceBinding* findFunction(uint8_t function) const;
    // The control's function now (whatever it was before); false when there is no room.
    bool bind(const DeviceControl& control, uint8_t function, const AxisTuning& tuning = {});
    void unbind(const DeviceControl& control);
    void unbindFunction(uint8_t function);
};

// The axes of a joystick nobody assigned yet, as reborn.ini has them: which of its axes are the stick across and along,
// the throttle and the rudder (-1: none; `usual`: the file says nothing, so a device known here gets its own), and
// which are turned round.
struct UsualAxes
{
    bool usual = true;
    std::array<int8_t, 4> axes{0, 1, 2, 3};
    std::array<bool, 4> reversed{};
};

struct Controls
{
    static constexpr size_t kMostDevices = 8;

    Controls();
    std::array<FunctionKeys, kControlFunctions> keys;
    // The devices the player changed something of; the others have what usualProfile gives.
    size_t deviceCount = 0;
    std::array<DeviceProfile, kMostDevices> devices{};

    const DeviceProfile* device(const DeviceId& id) const;
    // The device's profile taken in, in place of the one there is; false when there is no room.
    bool keep(const DeviceProfile& profile);

    // The function that has this key now; kNoFunction for none.
    uint8_t keyFunction(const KeyChord& chord) const;
    // The key given to the function, taken from the one that has it (given back; kNoFunction: nobody had it). `add`:
    // beside the function's keys (the oldest goes when there are more than kKeysEach), else in their place.
    uint8_t setKey(uint8_t function, const KeyChord& chord, bool add);
    void clearKeys(uint8_t function);
    // Its keys as they were at the start, taken from whoever has them.
    void usualKeys(uint8_t function);
};

// What a joystick does until the player assigns something: its axes fly, its first four buttons are the trigger, the
// next weapon, the gun and the air brake (as the original has them), its first hat looks round. A gamepad's is empty:
// it has its layout (gamepad.md).
DeviceProfile usualProfile(const DeviceState& device, const UsualAxes& axes);

// The profiles of the devices that are there, in their order: the player's own; else the usual one for the first
// joystick, when no other device flies; else an empty one. Their count.
size_t connectedProfiles(const Controls& controls, std::span<const DeviceState> devices, const UsualAxes& axes,
                         std::span<DeviceProfile> profiles);

// ---- the file

struct ControlsProblem
{
    uint32_t line = 0;
    std::string_view reason;
};
// The assignments of a file's text over the usual ones. What does not read is left out and told in `problems` (up to
// problems.size(); all of them counted).
size_t readControls(std::string_view text, Controls& controls, std::span<ControlsProblem> problems);
// The file's text: the keys that are not the usual ones, and every device the player changed whole. 0: no room.
inline constexpr size_t kMaxControlsText = 65536;
size_t writeControls(const Controls& controls, std::span<char> out);

} // namespace reborn::data
