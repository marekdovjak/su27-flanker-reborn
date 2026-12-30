#include "data/Controls.h"

namespace reborn::data
{

namespace
{
constexpr uint16_t kExt = 0x100;
constexpr uint8_t kCtrl = kWithCtrl;
constexpr uint8_t kShift = kWithShift;

constexpr ControlFunction axis(std::string_view id, std::string_view name)
{
    ControlFunction f;
    f.id = id;
    f.name = name;
    f.group = ControlGroup::Axes;
    return f;
}

// A function whose key is the original's own.
constexpr ControlFunction key(ControlGroup group, std::string_view id, std::string_view name, uint16_t place,
                              uint8_t with = 0, KeyChord second = {}, KeyChord third = {})
{
    ControlFunction f;
    f.id = id;
    f.name = name;
    f.group = group;
    f.gives = {place, with};
    f.usual = {KeyChord{place, with}, second, third};
    return f;
}
constexpr ControlFunction held(ControlFunction f)
{
    f.held = true;
    return f;
}
constexpr ControlFunction repeats(ControlFunction f)
{
    f.repeats = true;
    return f;
}

using enum ControlGroup;
constexpr std::array<ControlFunction, kControlFunctions> kFunctions{
    axis("roll", "Roll: stick left and right"),
    axis("pitch", "Pitch: stick forward and back"),
    axis("rudder", "Rudder"),
    axis("throttle", "Throttle"),

    key(Flight, "stick-left", "Stick left", kExt | 0x4B),
    key(Flight, "stick-right", "Stick right", kExt | 0x4D),
    key(Flight, "stick-forward", "Stick forward, nose down", kExt | 0x48),
    key(Flight, "stick-back", "Stick back, nose up", kExt | 0x50),
    key(Flight, "rudder-left", "Rudder left", 0x2C),
    key(Flight, "rudder-right", "Rudder right", 0x2D),
    key(Flight, "throttle-up", "Throttle, more", 0x4E, 0, {0x13, 0}),
    key(Flight, "throttle-down", "Throttle, less", 0x4A, 0, {0x20, 0}),
    key(Flight, "throttle-next", "Throttle to its next step", kExt | 0x49),
    key(Flight, "throttle-previous", "Throttle to the step before", kExt | 0x51),
    key(Flight, "gear", "Landing gear", 0x22),
    key(Flight, "flaps", "Flaps", 0x21),
    key(Flight, "air-brake", "Air brake", 0x30),
    key(Flight, "wheel-brakes", "Wheel brakes, held", 0x11),
    key(Flight, "drag-chute", "Drag chute", 0x19),
    key(Flight, "fuel", "Refuel, dump fuel, held", 0x26),
    key(Flight, "autopilot-attitude", "Autopilot: bank and pitch", 0x1E),
    key(Flight, "autopilot-altitude", "Autopilot: altitude", 0x23),
    key(Flight, "cobra", "Cobra", 0x25),
    held(key(Flight, "trim-forward", "Trim nose down", 0x27, kCtrl)),
    held(key(Flight, "trim-back", "Trim nose up", 0x34, kCtrl)),
    held(key(Flight, "trim-left", "Trim left", 0x33, kCtrl)),
    held(key(Flight, "trim-right", "Trim right", 0x35, kCtrl)),
    held(key(Flight, "trim-rudder-left", "Trim rudder left", 0x2C, kCtrl)),
    held(key(Flight, "trim-rudder-right", "Trim rudder right", 0x2D, kCtrl)),
    key(Flight, "trim-none", "Trims back to the middle", 0x14, kCtrl),
    key(Flight, "stick-centre", "Joystick's middle is here", 0x2E, kCtrl),
    key(Flight, "eject", "Eject", 0x12, kCtrl),

    key(Weapons, "fire", "Trigger", 0x39),
    key(Weapons, "next-weapon", "Next weapon, next mode", 0x0E, 0, {0x0B, 0}, {0x3A, 0}),
    key(Weapons, "gun", "Gun", 0x2E),
    key(Weapons, "lock", "Lock", 0x0F),
    key(Weapons, "ripple", "Ripple", 0x2F),
    key(Weapons, "jettison", "Drop the stores; on the ground: reload", 0x11, kCtrl),
    key(Weapons, "decoys", "Decoys", 0x10),
    key(Weapons, "jammer", "Jammer", 0x12),
    key(Weapons, "clear-warnings", "Clear the warnings", 0x32),

    key(Sensors, "mode-navigation", "Mode: navigation", 0x02),
    key(Sensors, "mode-long-range", "Mode: beyond visual range", 0x03),
    key(Sensors, "mode-close-combat", "Mode: close combat", 0x04),
    key(Sensors, "mode-ground", "Mode: air to ground", 0x05),
    key(Sensors, "mode-boresight", "Mode: along the axis", 0x06),
    key(Sensors, "mode-helmet", "Mode: helmet sight", 0x07),
    key(Sensors, "radar", "Radar", 0x17),
    key(Sensors, "eos", "EOS, the infrared sensor", 0x18),
    key(Sensors, "next-target", "Next target of the sensor", 0x29),
    key(Sensors, "cursor-up", "Cursor up", 0x27),
    key(Sensors, "cursor-down", "Cursor down", 0x34),
    key(Sensors, "cursor-left", "Cursor left", 0x33),
    key(Sensors, "cursor-right", "Cursor right", 0x35),
    key(Sensors, "cursor-stop", "Cursor stopped", 0x28),
    key(Sensors, "cursor-centre", "Cursor to the middle", 0x17, kCtrl),
    repeats(key(Sensors, "zoom-out", "Radar's scale, larger", 0x0C)),
    repeats(key(Sensors, "zoom-in", "Radar's scale, smaller", 0x0D)),

    key(Wingmen, "attack-ahead", "Attack: the one locked, or ahead", 0x1A),
    key(Wingmen, "attack-behind", "Attack: the one behind", 0x1B),
    key(Wingmen, "rejoin", "Rejoin the formation", kExt | 0x47),
    key(Wingmen, "let-go", "Break off, fight freely", kExt | 0x4F),
    key(Wingmen, "formation", "Close or open the formation", kExt | 0x52),
    key(Wingmen, "back-on-route", "Back on the route", kExt | 0x53),
    key(Wingmen, "radio-messages", "Radio messages shown", 0x32, kCtrl),

    key(Views, "view-cockpit", "Cockpit", 0x3B),
    key(Views, "view-outside", "Aircraft from outside", 0x3C),
    key(Views, "view-tower", "Tower", 0x3D),
    key(Views, "view-ground", "Ground units", 0x3E),
    key(Views, "view-weapon", "Weapon, from outside", 0x3F),
    key(Views, "view-chase", "Chase view", 0x40),
    key(Views, "view-weapon-chase", "Weapon, chase view", 0x41),
    key(Views, "view-ships", "Ships", 0x42),
    key(Views, "view-next-target", "Next target in the view", 0x43),
    key(Views, "view-map", "Map", 0x44),
    key(Views, "view-clock", "Clock", 0x57),
    repeats(key(Views, "look-up", "Look up", 0x48)),
    repeats(key(Views, "look-down", "Look down", 0x50)),
    repeats(key(Views, "look-left", "Look left", 0x4B)),
    repeats(key(Views, "look-right", "Look right", 0x4D)),
    key(Views, "look-ahead", "Look ahead", 0x4C),
    key(Views, "look-panel", "Look at the panel, held", 0x52),
    repeats(key(Views, "view-nearer", "Nearer; in the cockpit: padlock", 0x37)),
    repeats(key(Views, "view-farther", "Farther; in the cockpit: no padlock", kExt | 0x35)),

    key(Program, "pause", "Pause", 0x1F),
    key(Program, "faster-time", "Faster time", 0x1E, kCtrl),
    key(Program, "sound", "Sound: engine, without it, off", 0x1F, kCtrl),
    key(Program, "smoke", "Smoke trails", 0x14),
    key(Program, "menu", "Pause with the menu", 0x01),
    key(Program, "end", "End of the flight at once", 0x10, kCtrl),
    key(Program, "picture", "Picture: modern, original, OpenGL", 0x58),
    key(Program, "graphics", "Graphics' settings in flight", 0x16),
    key(Program, "report", "Report: pictures of this moment", kExt | 0x37, 0, {0x58, kShift}),
};
static_assert(!kFunctions[kControlFunctions - 1].id.empty());

// The keys' names, the file's. None holds a comma, a plus, an equals sign or a space.
struct PlaceName
{
    uint16_t place;
    std::string_view name;
};
constexpr PlaceName kPlaces[] = {
    {0x01, "Escape"},        {0x02, "1"},
    {0x03, "2"},             {0x04, "3"},
    {0x05, "4"},             {0x06, "5"},
    {0x07, "6"},             {0x08, "7"},
    {0x09, "8"},             {0x0A, "9"},
    {0x0B, "0"},             {0x0C, "Minus"},
    {0x0D, "Equals"},        {0x0E, "Backspace"},
    {0x0F, "Tab"},           {0x10, "Q"},
    {0x11, "W"},             {0x12, "E"},
    {0x13, "R"},             {0x14, "T"},
    {0x15, "Y"},             {0x16, "U"},
    {0x17, "I"},             {0x18, "O"},
    {0x19, "P"},             {0x1A, "LeftBracket"},
    {0x1B, "RightBracket"},  {0x1C, "Enter"},
    {0x1D, "Ctrl"},          {0x1E, "A"},
    {0x1F, "S"},             {0x20, "D"},
    {0x21, "F"},             {0x22, "G"},
    {0x23, "H"},             {0x24, "J"},
    {0x25, "K"},             {0x26, "L"},
    {0x27, "Semicolon"},     {0x28, "Apostrophe"},
    {0x29, "Grave"},         {0x2A, "Shift"},
    {0x2B, "Backslash"},     {0x2C, "Z"},
    {0x2D, "X"},             {0x2E, "C"},
    {0x2F, "V"},             {0x30, "B"},
    {0x31, "N"},             {0x32, "M"},
    {0x33, "Comma"},         {0x34, "Period"},
    {0x35, "Slash"},         {0x36, "RightShift"},
    {0x37, "NumStar"},       {0x38, "Alt"},
    {0x39, "Space"},         {0x3A, "CapsLock"},
    {0x3B, "F1"},            {0x3C, "F2"},
    {0x3D, "F3"},            {0x3E, "F4"},
    {0x3F, "F5"},            {0x40, "F6"},
    {0x41, "F7"},            {0x42, "F8"},
    {0x43, "F9"},            {0x44, "F10"},
    {0x45, "Pause"},         {0x46, "ScrollLock"},
    {0x47, "Num7"},          {0x48, "Num8"},
    {0x49, "Num9"},          {0x4A, "NumMinus"},
    {0x4B, "Num4"},          {0x4C, "Num5"},
    {0x4D, "Num6"},          {0x4E, "NumPlus"},
    {0x4F, "Num1"},          {0x50, "Num2"},
    {0x51, "Num3"},          {0x52, "Num0"},
    {0x53, "NumPeriod"},     {0x56, "Angle"},
    {0x57, "F11"},           {0x58, "F12"},
    {kExt | 0x1C, "NumEnter"}, {kExt | 0x1D, "RightCtrl"},
    {kExt | 0x35, "NumSlash"}, {kExt | 0x37, "PrintScreen"},
    {kExt | 0x38, "RightAlt"}, {kExt | 0x45, "NumLock"},
    {kExt | 0x47, "Home"},   {kExt | 0x48, "Up"},
    {kExt | 0x49, "PageUp"}, {kExt | 0x4B, "Left"},
    {kExt | 0x4D, "Right"},  {kExt | 0x4F, "End"},
    {kExt | 0x50, "Down"},   {kExt | 0x51, "PageDown"},
    {kExt | 0x52, "Insert"}, {kExt | 0x53, "Delete"},
    {kExt | 0x5D, "Menu"},
};

char lower(char c)
{
    return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
}

bool same(std::string_view a, std::string_view b)
{
    if (a.size() != b.size())
    {
        return false;
    }
    for (size_t i = 0; i < a.size(); ++i)
    {
        if (lower(a[i]) != lower(b[i]))
        {
            return false;
        }
    }
    return true;
}

std::string_view trimmed(std::string_view text)
{
    const auto space = [](char c) { return c == ' ' || c == '\t' || c == '\r'; };
    while (!text.empty() && space(text.front()))
    {
        text.remove_prefix(1);
    }
    while (!text.empty() && space(text.back()))
    {
        text.remove_suffix(1);
    }
    return text;
}

// The text up to `end` taken off its front, trimmed.
std::string_view takeTo(std::string_view& text, char end)
{
    const size_t at = text.find(end);
    const std::string_view part = trimmed(text.substr(0, at));
    text = at == std::string_view::npos ? std::string_view() : text.substr(at + 1);
    return part;
}

bool readNumber(std::string_view text, int32_t& value, int32_t base = 10)
{
    const bool minus = !text.empty() && text.front() == '-' && base == 10;
    text.remove_prefix(minus ? 1 : 0);
    if (text.empty() || text.size() > 6)
    {
        return false;
    }
    value = 0;
    for (const char c : text)
    {
        const char l = lower(c);
        const int32_t digit = c >= '0' && c <= '9' ? c - '0' : l >= 'a' && l <= 'f' ? l - 'a' + 10 : 99;
        if (digit >= base)
        {
            return false;
        }
        value = value * base + digit;
    }
    value = minus ? -value : value;
    return true;
}

bool starts(std::string_view text, std::string_view with)
{
    return text.size() >= with.size() && same(text.substr(0, with.size()), with);
}

struct Text
{
    std::span<char> out;
    size_t length = 0;
    bool ok = true;

    Text& add(std::string_view text)
    {
        ok = ok && text.size() <= out.size() - length;
        for (size_t i = 0; ok && i < text.size(); ++i)
        {
            out[length++] = text[i];
        }
        return *this;
    }
    Text& number(int32_t value)
    {
        std::array<char, 12> digits{};
        size_t count = 0;
        int32_t left = value < 0 ? -value : value;
        do
        {
            digits[count++] = static_cast<char>('0' + left % 10);
            left /= 10;
        } while (left != 0);
        add(value < 0 ? "-" : "");
        while (count > 0)
        {
            add({&digits[--count], 1});
        }
        return *this;
    }
    Text& hex(uint32_t value, int32_t digits)
    {
        for (int32_t i = digits - 1; i >= 0; --i)
        {
            const uint32_t digit = value >> (4 * i) & 0xF;
            const char c = static_cast<char>(digit < 10 ? '0' + digit : 'a' + (digit - 10));
            add({&c, 1});
        }
        return *this;
    }
};

constexpr std::array<std::string_view, 4> kSides{"up", "right", "down", "left"};
} // namespace

std::span<const ControlFunction, kControlFunctions> controlFunctions()
{
    return kFunctions;
}

uint8_t controlFunctionOf(std::string_view id)
{
    for (size_t i = 0; i < kFunctions.size(); ++i)
    {
        if (same(kFunctions[i].id, id))
        {
            return static_cast<uint8_t>(i);
        }
    }
    return kNoFunction;
}

std::string_view keyPlaceName(uint16_t place, std::array<char, 8>& scratch)
{
    for (const PlaceName& known : kPlaces)
    {
        if (known.place == place)
        {
            return known.name;
        }
    }
    Text text{scratch};
    text.add("0x").hex(place, 3);
    return {scratch.data(), text.length};
}

uint16_t keyPlaceOf(std::string_view name)
{
    for (const PlaceName& known : kPlaces)
    {
        if (same(known.name, name))
        {
            return known.place;
        }
    }
    int32_t value = 0;
    if (starts(name, "0x") && readNumber(name.substr(2), value, 16) && value > 0 && value < 0x200)
    {
        return static_cast<uint16_t>(value);
    }
    return 0;
}

bool isModifierPlace(uint16_t place)
{
    const uint16_t key = place & 0xFF;
    return key == 0x1D || key == 0x38 || place == 0x2A || place == 0x36;
}

// ---- the devices

std::string_view deviceControlName(const DeviceControl& control, std::array<char, 16>& scratch)
{
    using Kind = DeviceControl::Kind;
    Text text{scratch};
    switch (control.kind)
    {
    case Kind::None:
        return {};
    case Kind::Button:
        text.add("button").number(control.number + 1);
        break;
    case Kind::Hat:
        text.add("hat").number(control.number + 1).add("-");
        for (size_t i = 0; i < kSides.size(); ++i)
        {
            text.add(control.side == 1u << i ? kSides[i] : std::string_view());
        }
        break;
    case Kind::Axis:
    case Kind::AxisLow:
    case Kind::AxisHigh:
        text.add("axis").number(control.number + 1);
        text.add(control.kind == Kind::AxisLow ? "-" : control.kind == Kind::AxisHigh ? "+" : "");
        break;
    }
    return {scratch.data(), text.length};
}

DeviceControl deviceControlOf(std::string_view name)
{
    using Kind = DeviceControl::Kind;
    DeviceControl control;
    int32_t number = 0;
    if (starts(name, "button"))
    {
        if (readNumber(name.substr(6), number) && number >= 1 &&
            number <= static_cast<int32_t>(DeviceState::kMostButtons))
        {
            control.kind = Kind::Button;
        }
    }
    else if (starts(name, "hat"))
    {
        name.remove_prefix(3);
        const std::string_view which = takeTo(name, '-');
        for (size_t i = 0; i < kSides.size(); ++i)
        {
            control.side = same(name, kSides[i]) ? static_cast<uint8_t>(1u << i) : control.side;
        }
        if (control.side != 0 && readNumber(which, number) && number >= 1 &&
            number <= static_cast<int32_t>(DeviceState::kMostHats))
        {
            control.kind = Kind::Hat;
        }
        else
        {
            control.side = 0;
        }
    }
    else if (starts(name, "axis"))
    {
        name.remove_prefix(4);
        Kind kind = Kind::Axis;
        if (!name.empty() && (name.back() == '-' || name.back() == '+'))
        {
            kind = name.back() == '-' ? Kind::AxisLow : Kind::AxisHigh;
            name.remove_suffix(1);
        }
        if (readNumber(name, number) && number >= 1 && number <= static_cast<int32_t>(DeviceState::kMostAxes))
        {
            control.kind = kind;
        }
    }
    control.number = control.kind == Kind::None ? uint8_t{0} : static_cast<uint8_t>(number - 1);
    return control;
}

bool deviceHas(const DeviceState& device, const DeviceControl& control)
{
    using Kind = DeviceControl::Kind;
    switch (control.kind)
    {
    case Kind::None:
        return false;
    case Kind::Button:
        return control.number < device.buttonCount && control.number < DeviceState::kMostButtons;
    case Kind::Hat:
        return control.number < device.hatCount && control.number < DeviceState::kMostHats;
    case Kind::Axis:
    case Kind::AxisLow:
    case Kind::AxisHigh:
        return control.number < device.axisCount && control.number < DeviceState::kMostAxes;
    }
    return false;
}

bool deviceControlHeld(const DeviceState& device, const DeviceControl& control)
{
    using Kind = DeviceControl::Kind;
    constexpr int32_t kPast = 32768 * 3 / 5;
    if (!deviceHas(device, control))
    {
        return false;
    }
    switch (control.kind)
    {
    case Kind::Button:
        return (device.pressed >> control.number & 1) != 0;
    case Kind::Hat:
        return (device.hats[control.number] & control.side) != 0;
    case Kind::AxisLow:
        return device.axes[control.number] < -kPast;
    case Kind::AxisHigh:
        return device.axes[control.number] > kPast;
    case Kind::Axis:
    case Kind::None:
        break;
    }
    return false;
}

double tunedDeflection(const AxisTuning& tuning, double way)
{
    const double dead = tuning.deadZone / 100.0;
    const double whole = tuning.range / 100.0;
    const double room = whole - dead > 0.01 ? whole - dead : 0.01;
    double x = (way - dead) / room;
    x = x < 0.0 ? 0.0 : x > 1.0 ? 1.0 : x;
    // Mixed with the cube of the way, or, below 0, with the cube seen from the other end.
    const double much = (tuning.curve < 0 ? -tuning.curve : tuning.curve) / 100.0;
    const double left = 1.0 - x;
    const double bent = tuning.curve < 0 ? 1.0 - left * left * left : x * x * x;
    return ((1.0 - much) * x + much * bent) * tuning.output / 100.0;
}

int16_t tunedReading(const AxisTuning& tuning, int16_t raw, bool lever)
{
    constexpr int32_t kMost = 0x3FFF;
    constexpr int32_t kMiddle = 0x2000;
    const int32_t plain = (raw + 0x8000) >> 2;
    const int32_t turned = tuning.reversed ? kMost - plain : plain;
    AxisTuning straight;
    straight.reversed = tuning.reversed;
    straight.linear = tuning.linear; // the simulation's part
    if (tuning == straight)
    {
        return static_cast<int16_t>(turned);
    }
    if (lever)
    {
        const double out = tunedDeflection(tuning, static_cast<double>(kMost - turned) / kMost);
        return static_cast<int16_t>(kMost - static_cast<int32_t>(out * kMost + 0.5));
    }
    const bool low = turned < kMiddle;
    const int32_t half = low ? kMiddle : kMost - kMiddle;
    const int32_t from = low ? kMiddle - turned : turned - kMiddle;
    const int32_t out = static_cast<int32_t>(tunedDeflection(tuning, static_cast<double>(from) / half) * half + 0.5);
    return static_cast<int16_t>(low ? kMiddle - out : kMiddle + out);
}

double flownPlace(const AxisTuning& tuning, int16_t raw, bool lever)
{
    constexpr double kMost = 0x3FFF;
    constexpr double kMiddle = 0x2000;
    const double reading = tunedReading(tuning, raw, lever);
    if (lever)
    {
        return 1.0 - reading / kMost;
    }
    const double way = reading < kMiddle ? (reading - kMiddle) / kMiddle : (reading - kMiddle) / (kMost - kMiddle);
    const double flown = tuning.linear ? way : way < 0.0 ? -way * way : way * way;
    return 0.5 + flown / 2.0;
}

// ---- the assignments

std::string_view DeviceProfile::nameText() const
{
    size_t length = 0;
    while (length < name.size() && name[length] != '\0')
    {
        ++length;
    }
    return {name.data(), length};
}

void DeviceProfile::setName(std::string_view text)
{
    name = {};
    size_t length = 0;
    for (const char c : text)
    {
        // A letter cut in its middle is left out: UTF-8's later bytes go only after their first one.
        if (length + 4 >= name.size() && (static_cast<uint8_t>(c) & 0xC0) != 0x80)
        {
            break;
        }
        if (length + 1 >= name.size())
        {
            break;
        }
        name[length++] = c == ']' || c == '\n' || c == '\r' ? ' ' : c;
    }
}

const DeviceBinding* DeviceProfile::find(const DeviceControl& control) const
{
    for (const DeviceBinding& binding : all())
    {
        if (binding.control == control)
        {
            return &binding;
        }
    }
    return nullptr;
}

const DeviceBinding* DeviceProfile::findFunction(uint8_t function) const
{
    for (const DeviceBinding& binding : all())
    {
        if (binding.function == function)
        {
            return &binding;
        }
    }
    return nullptr;
}

bool DeviceProfile::bind(const DeviceControl& control, uint8_t function, const AxisTuning& tuning)
{
    unbind(control);
    if (count == bindings.size())
    {
        return false;
    }
    bindings[count++] = {control, function, tuning};
    return true;
}

void DeviceProfile::unbind(const DeviceControl& control)
{
    size_t kept = 0;
    for (size_t i = 0; i < count; ++i)
    {
        if (bindings[i].control != control)
        {
            bindings[kept++] = bindings[i];
        }
    }
    count = kept;
}

void DeviceProfile::unbindFunction(uint8_t function)
{
    size_t kept = 0;
    for (size_t i = 0; i < count; ++i)
    {
        if (bindings[i].function != function)
        {
            bindings[kept++] = bindings[i];
        }
    }
    count = kept;
}

Controls::Controls()
{
    for (size_t i = 0; i < kFunctions.size(); ++i)
    {
        keys[i] = kFunctions[i].usual;
    }
}

const DeviceProfile* Controls::device(const DeviceId& id) const
{
    for (size_t i = 0; i < deviceCount; ++i)
    {
        if (devices[i].id == id)
        {
            return &devices[i];
        }
    }
    return nullptr;
}

bool Controls::keep(const DeviceProfile& profile)
{
    for (size_t i = 0; i < deviceCount; ++i)
    {
        if (devices[i].id == profile.id)
        {
            devices[i] = profile;
            return true;
        }
    }
    if (deviceCount == devices.size())
    {
        return false;
    }
    devices[deviceCount++] = profile;
    return true;
}

uint8_t Controls::keyFunction(const KeyChord& chord) const
{
    for (size_t i = 0; chord.place != 0 && i < keys.size(); ++i)
    {
        for (const KeyChord& own : keys[i])
        {
            if (own == chord)
            {
                return static_cast<uint8_t>(i);
            }
        }
    }
    return kNoFunction;
}

uint8_t Controls::setKey(uint8_t function, const KeyChord& chord, bool add)
{
    const uint8_t before = keyFunction(chord);
    if (before != kNoFunction)
    {
        FunctionKeys left{};
        size_t count = 0;
        for (const KeyChord& own : keys[before])
        {
            if (own.place != 0 && own != chord)
            {
                left[count++] = own;
            }
        }
        keys[before] = left;
    }
    FunctionKeys now{};
    size_t count = 0;
    if (add)
    {
        for (const KeyChord& own : keys[function])
        {
            if (own.place != 0)
            {
                now[count++] = own;
            }
        }
        if (count == now.size())
        {
            for (size_t i = 1; i < now.size(); ++i)
            {
                now[i - 1] = now[i];
            }
            --count;
        }
    }
    now[count] = chord;
    keys[function] = now;
    return before == function ? kNoFunction : before;
}

void Controls::clearKeys(uint8_t function)
{
    keys[function] = {};
}

void Controls::usualKeys(uint8_t function)
{
    clearKeys(function);
    for (const KeyChord& usual : kFunctions[function].usual)
    {
        if (usual.place != 0)
        {
            setKey(function, usual, true);
        }
    }
}

DeviceProfile usualProfile(const DeviceState& device, const UsualAxes& given)
{
    using Kind = DeviceControl::Kind;
    DeviceProfile profile;
    profile.id = device.id;
    profile.setName(device.name);
    if (device.id.gamepad)
    {
        return profile;
    }
    std::array<int8_t, 4> axes = given.axes;
    if (given.usual && device.id.vendor == 0x044F && device.id.product == 0xB10A)
    {
        axes = {0, 1, 3, 2}; // the T.16000M: the stick's twist comes before its lever
    }
    constexpr std::array<uint8_t, 4> kWhich{kAxisRoll, kAxisPitch, kAxisThrottle, kAxisRudder};
    for (size_t i = 0; i < axes.size(); ++i)
    {
        const DeviceControl control{Kind::Axis, static_cast<uint8_t>(axes[i] < 0 ? 0 : axes[i]), 0};
        if (axes[i] >= 0 && deviceHas(device, control))
        {
            AxisTuning tuning;
            tuning.reversed = given.reversed[i];
            profile.bind(control, kWhich[i], tuning);
        }
    }
    constexpr std::array<std::string_view, 4> kButtons{"fire", "next-weapon", "gun", "air-brake"};
    for (size_t i = 0; i < kButtons.size() && i < device.buttonCount; ++i)
    {
        profile.bind({Kind::Button, static_cast<uint8_t>(i), 0}, controlFunctionOf(kButtons[i]));
    }
    constexpr std::array<std::string_view, 4> kLook{"look-up", "look-right", "look-down", "look-left"};
    for (size_t i = 0; i < kLook.size() && device.hatCount != 0; ++i)
    {
        profile.bind({Kind::Hat, 0, static_cast<uint8_t>(1u << i)}, controlFunctionOf(kLook[i]));
    }
    return profile;
}

size_t connectedProfiles(const Controls& controls, std::span<const DeviceState> devices, const UsualAxes& axes,
                         std::span<DeviceProfile> profiles)
{
    const size_t count = devices.size() < profiles.size() ? devices.size() : profiles.size();
    bool flown = false;
    for (size_t i = 0; i < count; ++i)
    {
        const DeviceProfile* const own = controls.device(devices[i].id);
        flown = flown || (own != nullptr && !devices[i].id.gamepad &&
                          (own->findFunction(kAxisRoll) != nullptr || own->findFunction(kAxisPitch) != nullptr));
    }
    for (size_t i = 0; i < count; ++i)
    {
        const DeviceProfile* const own = controls.device(devices[i].id);
        if (own != nullptr)
        {
            profiles[i] = *own;
            continue;
        }
        if (!devices[i].id.gamepad && !flown)
        {
            profiles[i] = usualProfile(devices[i], axes);
            flown = true;
            continue;
        }
        profiles[i] = {};
        profiles[i].id = devices[i].id;
        profiles[i].setName(devices[i].name);
    }
    return count;
}

// ---- the file

namespace
{
bool readChord(std::string_view text, KeyChord& chord)
{
    chord = {};
    while (text.find('+') != std::string_view::npos)
    {
        const std::string_view with = takeTo(text, '+');
        const uint8_t bit = same(with, "Ctrl")    ? kWithCtrl
                            : same(with, "Shift") ? kWithShift
                            : same(with, "Alt")   ? kWithAlt
                                                  : 0;
        if (bit == 0)
        {
            return false;
        }
        chord.with = static_cast<uint8_t>(chord.with | bit);
    }
    chord.place = keyPlaceOf(trimmed(text));
    return chord.place != 0 && !isModifierPlace(chord.place);
}

// `axis1 reverse linear dead-zone 5 curve 20 range 90 output 100`
bool readBinding(std::string_view text, bool axisFunction, DeviceBinding& binding)
{
    binding.control = deviceControlOf(takeTo(text, ' '));
    if (binding.control.kind == DeviceControl::Kind::None ||
        (binding.control.kind == DeviceControl::Kind::Axis) != axisFunction)
    {
        return false;
    }
    binding.tuning = {};
    AxisTuning& tuning = binding.tuning;
    for (text = trimmed(text); !text.empty(); text = trimmed(text))
    {
        const std::string_view word = takeTo(text, ' ');
        if (same(word, "reverse"))
        {
            tuning.reversed = true;
            continue;
        }
        if (same(word, "linear"))
        {
            tuning.linear = true;
            continue;
        }
        text = trimmed(text);
        int32_t value = 0;
        if (!readNumber(takeTo(text, ' '), value))
        {
            return false;
        }
        const auto within = [value](int32_t least, int32_t most) { return value >= least && value <= most; };
        if (same(word, "dead-zone") && within(0, AxisTuning::kMostDeadZone))
        {
            tuning.deadZone = static_cast<uint8_t>(value);
        }
        else if (same(word, "curve") && within(-AxisTuning::kMostCurve, AxisTuning::kMostCurve))
        {
            tuning.curve = static_cast<int8_t>(value);
        }
        else if (same(word, "range") && within(AxisTuning::kLeastRange, 100))
        {
            tuning.range = static_cast<uint8_t>(value);
        }
        else if (same(word, "output") && within(AxisTuning::kLeastRange, 100))
        {
            tuning.output = static_cast<uint8_t>(value);
        }
        else
        {
            return false;
        }
    }
    return axisFunction || tuning == AxisTuning{};
}

// `joystick 044f:b10a#2 Its name`
bool readSection(std::string_view text, DeviceProfile& profile)
{
    const std::string_view kind = takeTo(text, ' ');
    profile.id.gamepad = same(kind, "gamepad");
    if (!profile.id.gamepad && !same(kind, "joystick"))
    {
        return false;
    }
    text = trimmed(text);
    std::string_view numbers = takeTo(text, ' ');
    std::string_view ordinal = numbers;
    numbers = takeTo(ordinal, '#');
    const std::string_view vendor = takeTo(numbers, ':');
    int32_t value = 0;
    if (!readNumber(vendor, value, 16) || value > 0xFFFF)
    {
        return false;
    }
    profile.id.vendor = static_cast<uint16_t>(value);
    if (!readNumber(numbers, value, 16) || value > 0xFFFF)
    {
        return false;
    }
    profile.id.product = static_cast<uint16_t>(value);
    if (!ordinal.empty())
    {
        if (!readNumber(ordinal, value) || value < 1 || value > 99)
        {
            return false;
        }
        profile.id.ordinal = static_cast<uint8_t>(value - 1);
    }
    profile.setName(trimmed(text));
    return true;
}
} // namespace

size_t readControls(std::string_view text, Controls& controls, std::span<ControlsProblem> problems)
{
    enum class Part : uint8_t
    {
        None,
        Keyboard,
        Device,
    };
    controls = Controls();
    size_t wrong = 0;
    uint32_t line = 0;
    const auto tell = [&](std::string_view reason)
    {
        if (wrong < problems.size())
        {
            problems[wrong] = {line, reason};
        }
        ++wrong;
    };
    if (text.size() >= 3 && text.substr(0, 3) == "\xEF\xBB\xBF")
    {
        text.remove_prefix(3);
    }
    Part part = Part::None;
    DeviceProfile* device = nullptr;
    while (!text.empty())
    {
        ++line;
        std::string_view whole = takeTo(text, '\n');
        if (whole.empty() || whole.front() == '#')
        {
            continue;
        }
        if (whole.front() == '[')
        {
            part = Part::None;
            whole.remove_prefix(1);
            const std::string_view section = takeTo(whole, ']');
            if (same(section, "keyboard"))
            {
                part = Part::Keyboard;
                continue;
            }
            DeviceProfile read;
            if (!readSection(section, read))
            {
                tell("no [keyboard], [joystick vendor:product name] or [gamepad vendor:product name]");
            }
            else if (!controls.keep(read))
            {
                tell("too many devices");
            }
            else
            {
                part = Part::Device;
                for (size_t i = 0; i < controls.deviceCount; ++i)
                {
                    device = controls.devices[i].id == read.id ? &controls.devices[i] : device;
                }
            }
            continue;
        }
        const size_t equals = whole.find('=');
        if (part == Part::None || equals == std::string_view::npos)
        {
            // The lines of a section that did not read are not told one by one.
            if (part != Part::None)
            {
                tell("no function = key");
            }
            continue;
        }
        const uint8_t function = controlFunctionOf(trimmed(whole.substr(0, equals)));
        std::string_view values = trimmed(whole.substr(equals + 1));
        if (function == kNoFunction)
        {
            tell("no such function");
            continue;
        }
        const bool none = values.empty() || same(values, "none");
        if (part == Part::Keyboard)
        {
            if (function < kAxisFunctions)
            {
                tell("an axis has no key");
                continue;
            }
            controls.clearKeys(function);
            while (!none && !values.empty())
            {
                KeyChord chord;
                if (readChord(takeTo(values, ','), chord))
                {
                    controls.setKey(function, chord, true);
                }
                else
                {
                    tell("no such key");
                }
            }
            continue;
        }
        while (!none && !values.empty())
        {
            DeviceBinding binding;
            if (!readBinding(takeTo(values, ','), function < kAxisFunctions, binding))
            {
                tell("no such button, hat or axis for this");
            }
            else if (!device->bind(binding.control, function, binding.tuning))
            {
                tell("too many controls");
            }
        }
    }
    return wrong;
}

size_t writeControls(const Controls& controls, std::span<char> out)
{
    Text text{out};
    text.add(
        "# Su-27 Flanker Reborn: the keys, joysticks and gamepads as assigned in SETTINGS, CONTROLS.\n"
        "# [keyboard] has only what differs from the usual keys: function = key, or none. A key is named by its\n"
        "# place on a US keyboard, with Ctrl+, Shift+ or Alt+ before it; several keys with a comma between them.\n"
        "# A device has all that it does: button3, hat1-up, axis2 (an axis as a button: axis3+ or axis3-). After an\n"
        "# axis: reverse, dead-zone 0..50, curve -100..100, range 10..100, output 10..100; linear: without the\n"
        "# square the original takes of the stick's and the rudder's deflection.\n"
        "# Without this file everything is as it was at the start.\n");
    bool any = false;
    for (size_t i = kAxisFunctions; i < kFunctions.size(); ++i)
    {
        if (controls.keys[i] == kFunctions[i].usual)
        {
            continue;
        }
        text.add(any ? "" : "\n[keyboard]\n").add(kFunctions[i].id).add(" = ");
        any = true;
        bool first = true;
        for (const KeyChord& chord : controls.keys[i])
        {
            if (chord.place == 0)
            {
                continue;
            }
            std::array<char, 8> scratch{};
            text.add(first ? "" : ", ");
            text.add((chord.with & kWithCtrl) != 0 ? "Ctrl+" : "");
            text.add((chord.with & kWithShift) != 0 ? "Shift+" : "");
            text.add((chord.with & kWithAlt) != 0 ? "Alt+" : "");
            text.add(keyPlaceName(chord.place, scratch));
            first = false;
        }
        text.add(first ? "none\n" : "\n");
    }
    for (size_t d = 0; d < controls.deviceCount; ++d)
    {
        const DeviceProfile& device = controls.devices[d];
        text.add(device.id.gamepad ? "\n[gamepad " : "\n[joystick ");
        text.hex(device.id.vendor, 4).add(":").hex(device.id.product, 4);
        if (device.id.ordinal != 0)
        {
            text.add("#").number(device.id.ordinal + 1);
        }
        text.add(device.nameText().empty() ? "" : " ").add(device.nameText()).add("]\n");
        for (size_t i = 0; i < kFunctions.size(); ++i)
        {
            bool first = true;
            for (const DeviceBinding& binding : device.all())
            {
                if (binding.function != i)
                {
                    continue;
                }
                std::array<char, 16> scratch{};
                text.add(first ? kFunctions[i].id : std::string_view(", ")).add(first ? " = " : "");
                text.add(deviceControlName(binding.control, scratch));
                const AxisTuning& tuning = binding.tuning;
                const AxisTuning plain;
                text.add(tuning.reversed ? " reverse" : "");
                text.add(tuning.linear ? " linear" : "");
                if (tuning.deadZone != plain.deadZone)
                {
                    text.add(" dead-zone ").number(tuning.deadZone);
                }
                if (tuning.curve != plain.curve)
                {
                    text.add(" curve ").number(tuning.curve);
                }
                if (tuning.range != plain.range)
                {
                    text.add(" range ").number(tuning.range);
                }
                if (tuning.output != plain.output)
                {
                    text.add(" output ").number(tuning.output);
                }
                first = false;
            }
            text.add(first ? "" : "\n");
        }
    }
    return text.ok ? text.length : 0;
}

} // namespace reborn::data
