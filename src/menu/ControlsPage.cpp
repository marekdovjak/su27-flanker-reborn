#include "menu/ControlsPage.h"

namespace reborn::menu
{

using data::DeviceControl;
using Kind = data::DeviceControl::Kind;
using ui::Align;
using ui::Box;
using ui::ButtonKind;
using ui::ButtonLook;
using ui::Weight;

namespace
{
constexpr float kRow = 48.0f;
constexpr float kCell = 40.0f;

// What a gamepad's own layout has for a function (gamepad.md), by its controls' names in the file.
struct PadUsual
{
    std::string_view function;
    std::string_view control;
};

constexpr std::array<PadUsual, 19> kPadUsual{{{"roll", "axis1"},
                                              {"pitch", "axis2"},
                                              {"fire", "button1"},
                                              {"decoys", "button2"},
                                              {"lock", "button3"},
                                              {"next-weapon", "button4"},
                                              {"rudder-left", "button5"},
                                              {"rudder-right", "button6"},
                                              {"gun", "button7"},
                                              {"look-ahead", "button8"},
                                              {"mode-navigation", "button10"},
                                              {"next-target", "button11"},
                                              {"menu", "button14"},
                                              {"throttle-down", "axis5+"},
                                              {"throttle-up", "axis6+"},
                                              {"look-up", "axis4-"},
                                              {"look-down", "axis4+"},
                                              {"look-left", "axis3-"},
                                              {"look-right", "axis3+"}}};

std::string_view nameOf(uint8_t function)
{
    return data::controlFunctions()[function].name;
}

int32_t apart(int32_t a, int32_t b)
{
    return a > b ? a - b : b - a;
}
} // namespace

void ControlsPage::setControls(const data::Controls& controls)
{
    controls_ = controls;
    resolve();
}

void ControlsPage::setUsualAxes(const data::UsualAxes& axes)
{
    axes_ = axes;
    resolve();
}

bool ControlsPage::takeChanged()
{
    const bool was = changed_;

    changed_ = false;

    return was;
}

void ControlsPage::changed()
{
    changed_ = true;
}

void ControlsPage::resolve()
{
    std::array<data::DeviceState, kMostDevices> states;

    for (size_t i = 0; i < deviceCount_; ++i)
    {
        states[i] = devices_[i].state;
    }

    data::connectedProfiles(controls_, {states.data(), deviceCount_}, axes_, profiles_);
}

void ControlsPage::defaults()
{
    controls_ = data::Controls();
    told_.clear();
    resolve();
    changed();
}

bool ControlsPage::setDevices(std::span<const data::DeviceState> devices)
{
    // A move of less is not worth a picture.
    constexpr int32_t kSeen = 256;
    const size_t count = devices.size() < kMostDevices ? devices.size() : kMostDevices;
    bool another = count != deviceCount_;

    for (size_t i = 0; i < count && !another; ++i)
    {
        another = !(devices[i].id == devices_[i].state.id);
    }

    bool anew = another || group_ == kNoGroup;

    group_ = group_ != kNoGroup ? group_ : count != 0 ? 0 : 1; // the axes first where there are some
    deviceCount_ = count;

    for (size_t i = 0; i < count; ++i)
    {
        Device& device = devices_[i];
        const data::DeviceState& now = devices[i];

        if (another)
        {
            device = {};
            device.state = now;
            device.from = now.axes;
            device.before = now.pressed;
            device.hatsBefore = now.hats;

            const size_t length = now.name.size() < device.name.size() ? now.name.size() : device.name.size();

            for (size_t c = 0; c < length; ++c)
            {
                device.name[c] = now.name[c];
            }

            device.state.name = {device.name.data(), length};

            continue;
        }

        anew = anew || now.pressed != device.state.pressed || now.hats != device.state.hats;
        device.state.pressed = now.pressed;
        device.state.hats = now.hats;

        for (size_t a = 0; a < now.axes.size(); ++a)
        {
            if (apart(now.axes[a], device.state.axes[a]) >= kSeen)
            {
                device.state.axes[a] = now.axes[a];
                anew = true;
            }
        }
    }

    if (another)
    {
        resolve();
        return true;
    }

    if (open_ != Open::Device)
    {
        return anew;
    }

    // The first control moved is the one.
    const bool axis = function_ < data::kAxisFunctions;

    for (size_t i = 0; i < count; ++i)
    {
        Device& device = devices_[i];
        const data::DeviceState& now = device.state;
        const uint64_t pressed = now.pressed & ~device.before;

        device.before &= now.pressed;

        for (uint8_t b = 0; !axis && b < now.buttonCount && b < data::DeviceState::kMostButtons; ++b)
        {
            if ((pressed >> b & 1) != 0)
            {
                take(i, {Kind::Button, b, 0});
                return true;
            }
        }

        for (uint8_t h = 0; !axis && h < now.hatCount && h < data::DeviceState::kMostHats; ++h)
        {
            const uint8_t sides = static_cast<uint8_t>(now.hats[h] & ~device.hatsBefore[h]);

            device.hatsBefore[h] = static_cast<uint8_t>(device.hatsBefore[h] & now.hats[h]);

            for (uint8_t side = data::kHatUp; side <= data::kHatLeft; side = static_cast<uint8_t>(side << 1))
            {
                if ((sides & side) != 0)
                {
                    take(i, {Kind::Hat, h, side});
                    return true;
                }
            }
        }

        // A pad's triggers go only one way from their rest: no axis for the flight.
        const uint32_t axes = axis && now.id.gamepad && now.axisCount > 4 ? 4 : now.axisCount;

        for (uint8_t a = 0; a < axes && a < data::DeviceState::kMostAxes; ++a)
        {
            constexpr int32_t kMoved = 20000;

            if (apart(now.axes[a], device.from[a]) < kMoved)
            {
                continue;
            }

            const DeviceControl control{axis                           ? Kind::Axis
                                        : now.axes[a] > device.from[a] ? Kind::AxisHigh
                                                                       : Kind::AxisLow,
                                        a, 0};

            if (axis || data::deviceControlHeld(now, control))
            {
                take(i, control);
                return true;
            }
        }
    }

    return anew;
}

void ControlsPage::openAt(Open what, uint8_t function)
{
    open_ = what;
    opened_ = true;
    add_ = false;
    function_ = function;
    with_ = 0;
    tunedAt_ = 0;
    told_.clear();

    for (Device& device : devices_)
    {
        device.from = device.state.axes;
        device.before = device.state.pressed;
        device.hatsBefore = device.state.hats;
    }
}

void ControlsPage::key(uint16_t place, bool pressed, bool repeat)
{
    constexpr uint16_t kEscape = 0x01;
    constexpr uint16_t kLeftSystem = 0x15B;
    constexpr uint16_t kMenuKey = 0x15D;

    if (open_ != Open::Key || place == 0 || (place >= kLeftSystem && place <= kMenuKey))
    {
        return;
    }

    if (data::isModifierPlace(place))
    {
        const uint8_t bit = (place & 0xFF) == 0x1D   ? data::kWithCtrl
                            : (place & 0xFF) == 0x38 ? data::kWithAlt
                                                     : data::kWithShift;

        with_ = static_cast<uint8_t>(pressed ? with_ | bit : with_ & ~bit);

        return;
    }

    if (!pressed || repeat)
    {
        return;
    }

    if (place == kEscape)
    {
        close();
        return;
    }

    const data::KeyChord chord{place, with_};
    const uint8_t from = controls_.setKey(function_, chord, add_);

    told_.clear();
    sayKey(told_, chord);
    told_.add(" is now ").add(nameOf(function_));

    if (from != data::kNoFunction && from != function_)
    {
        told_.add("; taken from ").add(nameOf(from));
    }

    changed();
    close();
}

void ControlsPage::keepDevice(size_t device)
{
    // A joystick's usual axes stay its own even when another one has some now.
    bool room = true;

    for (size_t i = 0; i < deviceCount_; ++i)
    {
        if (i == device || !profiles_[i].id.gamepad)
        {
            profiles_[i].id = devices_[i].state.id;
            profiles_[i].setName(devices_[i].state.name);
            room = controls_.keep(profiles_[i]) && room;
        }
    }

    if (!room)
    {
        told_.clear();
        told_.add("No room for one more device: back to the defaults makes some");
    }

    resolve();
    changed();
}

void ControlsPage::unbind(uint8_t function)
{
    for (size_t i = 0; i < deviceCount_; ++i)
    {
        if (profiles_[i].findFunction(function) != nullptr)
        {
            profiles_[i].unbindFunction(function);
            keepDevice(i);
        }
    }
}

void ControlsPage::take(size_t device, const DeviceControl& control)
{
    const data::DeviceBinding* const had = profiles_[device].find(control);
    const uint8_t from = had != nullptr ? had->function : data::kNoFunction;
    const data::AxisTuning tuning = had != nullptr && from == function_ ? had->tuning : data::AxisTuning();

    if (!add_)
    {
        unbind(function_);
    }

    const bool room = profiles_[device].bind(control, function_, tuning);

    told_.clear();

    if (room)
    {
        sayControl(told_, device, control, true);
        told_.add(" is now ").add(nameOf(function_));

        if (from != data::kNoFunction && from != function_)
        {
            told_.add("; taken from ").add(nameOf(from));
        }
    }
    else
    {
        told_.add("No room for one more control of this device");
    }

    keepDevice(device);
    close();
}

void ControlsPage::usualDevices(uint8_t function)
{
    std::array<data::DeviceState, kMostDevices> states;

    for (size_t i = 0; i < deviceCount_; ++i)
    {
        states[i] = devices_[i].state;
    }

    std::array<data::DeviceProfile, kMostDevices> usual{};

    data::connectedProfiles(untouched_, {states.data(), deviceCount_}, axes_, usual);
    unbind(function);

    for (size_t i = 0; i < deviceCount_; ++i)
    {
        bool any = false;

        for (const data::DeviceBinding& binding : usual[i].all())
        {
            if (binding.function == function)
            {
                any = profiles_[i].bind(binding.control, function, binding.tuning) || any;
            }
        }

        if (any)
        {
            keepDevice(i);
        }
    }
}

template <size_t Size>
void ControlsPage::sayKey(Words<Size>& words, const data::KeyChord& chord) const
{
    words.add((chord.with & data::kWithCtrl) != 0 ? "Ctrl + " : "");
    words.add((chord.with & data::kWithShift) != 0 ? "Shift + " : "");
    words.add((chord.with & data::kWithAlt) != 0 ? "Alt + " : "");

    std::array<char, 8> scratch{};
    const std::string_view name = data::keyPlaceName(chord.place, scratch);
    const bool digit = name.size() == 1 && name[0] >= '0' && name[0] <= '9';

    if (chord.place < kPlaces && !digit && letters_[chord.place][0] != '\0')
    {
        std::string_view letter(letters_[chord.place].data());

        words.add(letter);

        return;
    }

    constexpr std::string_view kPad = "Num";

    if (name.size() > kPad.size() && name.substr(0, kPad.size()) == kPad && name != "NumLock")
    {
        const std::string_view rest = name.substr(kPad.size());

        words.add("Num ");
        words.add(rest == "Plus"     ? "+"
                  : rest == "Minus"  ? "-"
                  : rest == "Star"   ? "*"
                  : rest == "Slash"  ? "/"
                  : rest == "Period" ? "."
                                     : rest);

        return;
    }

    words.add(name);
}

template <size_t Size>
void ControlsPage::sayControl(Words<Size>& words, size_t device, const DeviceControl& control, bool whole) const
{
    const data::DeviceState& state = devices_[device].state;

    if (deviceCount_ > 1 || whole)
    {
        // One gamepad beside joysticks is the pad; joysticks go by their numbers in the line under the table.
        size_t pads = 0;

        for (size_t i = 0; i < deviceCount_; ++i)
        {
            pads += devices_[i].state.id.gamepad;
        }

        if (state.id.gamepad && pads == 1)
        {
            words.add("Pad ");
        }
        else if (deviceCount_ > 1)
        {
            words.number(static_cast<uint32_t>(device + 1)).add(": ");
        }
    }

    const bool axis = control.kind == Kind::Axis || control.kind == Kind::AxisLow || control.kind == Kind::AxisHigh;

    if (state.id.gamepad && axis && control.number < data::kPadAxisNames.size())
    {
        const bool trigger = control.number >= 4;

        words.add(data::kPadAxisNames[control.number]);
        words.add(trigger ? "" : control.kind == Kind::AxisLow ? " -" : control.kind == Kind::AxisHigh ? " +" : "");

        return;
    }

    if (state.id.gamepad && control.kind == Kind::Button && control.number < data::kPadButtonNames.size())
    {
        words.add(data::kPadButtonNames[control.number]);
        return;
    }

    switch (control.kind)
    {
    case Kind::Button:
        words.add("Button ").number(control.number + 1u);
        break;

    case Kind::Hat:
        words.add("Hat ");

        if (state.hatCount > 1)
        {
            words.number(control.number + 1u).add(" ");
        }

        words.add(control.side == data::kHatUp      ? "up"
                  : control.side == data::kHatRight ? "right"
                  : control.side == data::kHatDown  ? "down"
                                                    : "left");
        break;

    case Kind::Axis:
    case Kind::AxisLow:
    case Kind::AxisHigh:
        words.add("Axis ").number(control.number + 1u);
        words.add(control.kind == Kind::AxisLow ? " -" : control.kind == Kind::AxisHigh ? " +" : "");
        break;

    case Kind::None:
        break;
    }
}

Words<96> ControlsPage::keysOf(uint8_t function) const
{
    Words<96> words;

    for (const data::KeyChord& chord : controls_.keys[function])
    {
        if (chord.place != 0)
        {
            words.add(words.empty() ? "" : ",  ");
            sayKey(words, chord);
        }
    }

    return words;
}

Words<96> ControlsPage::controlsOf(uint8_t function, bool& usual) const
{
    Words<96> words;

    usual = false;

    for (size_t i = 0; i < deviceCount_; ++i)
    {
        for (const data::DeviceBinding& binding : profiles_[i].all())
        {
            if (binding.function == function && data::deviceHas(devices_[i].state, binding.control))
            {
                words.add(words.empty() ? "" : ",  ");
                sayControl(words, i, binding.control, false);
            }
        }
    }

    if (!words.empty() || !padLayout_)
    {
        return words;
    }

    for (size_t i = 0; i < deviceCount_; ++i)
    {
        if (!devices_[i].state.id.gamepad)
        {
            continue;
        }

        for (const PadUsual& each : kPadUsual)
        {
            const DeviceControl control = data::deviceControlOf(each.control);

            if (each.function == data::controlFunctions()[function].id && profiles_[i].find(control) == nullptr)
            {
                sayControl(words, i, control, false);
                usual = true;
            }
        }

        return words;
    }

    return words;
}

bool ControlsPage::held(uint8_t function) const
{
    for (size_t i = 0; i < deviceCount_; ++i)
    {
        for (const data::DeviceBinding& binding : profiles_[i].all())
        {
            if (binding.function == function && binding.control.kind != Kind::Axis &&
                data::deviceControlHeld(devices_[i].state, binding.control))
            {
                return true;
            }
        }
    }

    return false;
}

size_t ControlsPage::axisSources(uint8_t function) const
{
    size_t count = 0;

    for (size_t i = 0; i < deviceCount_; ++i)
    {
        for (const data::DeviceBinding& binding : profiles_[i].all())
        {
            count += binding.function == function && data::deviceHas(devices_[i].state, binding.control);
        }
    }

    return count;
}

float ControlsPage::placeOf(uint8_t function) const
{
    for (size_t i = 0; i < deviceCount_; ++i)
    {
        for (const data::DeviceBinding& binding : profiles_[i].all())
        {
            if (binding.function == function && data::deviceHas(devices_[i].state, binding.control))
            {
                return static_cast<float>(data::flownPlace(
                    binding.tuning, devices_[i].state.axes[binding.control.number], function == data::kAxisThrottle));
            }
        }
    }

    return -1.0f;
}

size_t ControlsPage::build(ui::Ui& ui, const Box& box, Box& rest)
{
    constexpr std::array<std::string_view, data::kControlGroups + 1> kGroups{"AXES",    "FLIGHT", "WEAPONS", "SENSORS",
                                                                             "WINGMEN", "VIEWS",  "PROGRAM", "OPTIONS"};
    constexpr std::array<std::string_view, data::kControlGroups + 1> kGroupNames{
        "group-axes",    "group-flight", "group-weapons", "group-sensors",
        "group-wingmen", "group-views",  "group-program", "group-options"};
    const size_t group = group_ == kNoGroup ? 1 : group_;
    const float part = (box.w - 6.0f * static_cast<float>(kGroups.size() - 1)) / static_cast<float>(kGroups.size());

    for (size_t i = 0; i < kGroups.size(); ++i)
    {
        ButtonLook look;

        look.size = 14.0f;
        look.kind = i == group ? ButtonKind::On : ButtonKind::Plain;

        if (ui.button(kGroupNames[i], {box.x + (part + 6.0f) * static_cast<float>(i), box.y, part, 44.0f}, kGroups[i],
                      look))
        {
            group_ = i;
            told_.clear();
            ui.toStart("control-rows");
        }
    }

    rest = {box.x, box.y + 58.0f, box.w, box.h - 58.0f};

    if (group == kOptions)
    {
        return group;
    }

    const std::span<const data::ControlFunction> functions = data::controlFunctions();
    const bool axes = group == 0;
    const float key = box.x + box.w * 0.36f;
    const float device = box.x + box.w * 0.62f;
    float y = rest.y + 15.0f;

    ui.label(box.x + 4.0f, y, "FUNCTION", 13.0f, Weight::Strong, 0.75f);
    ui.label(key + 4.0f, y, axes ? "AS THE FLIGHT READS IT" : "KEYBOARD", 13.0f, Weight::Strong, 0.75f);
    ui.label(device + 4.0f, y, axes ? "AXIS" : "JOYSTICK OR GAMEPAD", 13.0f, Weight::Strong, 0.75f);
    ui.line(box.x, y + 9.0f, box.right());

    // Under the table: what was taken from whom, and the devices by their numbers.
    constexpr float kUnder = 50.0f;
    Words<200> named;

    for (size_t i = 0; i < deviceCount_; ++i)
    {
        named.add(i == 0 ? "" : "     ");

        if (deviceCount_ > 1)
        {
            named.number(static_cast<uint32_t>(i + 1)).add(": ");
        }

        named.add(devices_[i].state.name);
    }

    ui.label(box.x + 4.0f, box.bottom() - 6.0f,
             deviceCount_ != 0 ? named.text()
             : devicesOff_     ? "The joystick is off: OPTIONS turns it on"
                               : "No joystick or gamepad is connected; one plugged in is seen at once",
             14.0f, Weight::Regular, 0.75f, Align::Left, box.w - 8.0f);
    ui.label(box.x + 4.0f, box.bottom() - 28.0f,
             told_.empty() ? "Press a cell to change it. A control held now is lit." : told_.text(), 14.0f,
             told_.empty() ? Weight::Regular : Weight::Strong, told_.empty() ? 0.75f : 1.0f, Align::Left, box.w - 8.0f);

    const Box view{box.x, y + 11.0f, box.w, box.bottom() - kUnder - y - 11.0f};
    size_t count = 0;

    for (const data::ControlFunction& function : functions)
    {
        count += function.group == static_cast<data::ControlGroup>(group);
    }

    const float each = axes ? 68.0f : kRow;

    y = ui.beginElements("control-rows", view, static_cast<float>(count) * each + 4.0f, each);

    for (size_t i = 0; i < functions.size(); ++i)
    {
        if (functions[i].group != static_cast<data::ControlGroup>(group))
        {
            continue;
        }

        const Box line{box.x, y, box.w - 14.0f, each};

        axes ? axisRow(ui, line, static_cast<uint8_t>(i), key, device)
             : row(ui, line, static_cast<uint8_t>(i), key, device);
        y += each;
    }

    ui.endScroll();

    return group;
}

void ControlsPage::row(ui::Ui& ui, const Box& box, uint8_t function, float key, float device)
{
    const data::ControlFunction& what = data::controlFunctions()[function];
    const float top = box.y + (box.h - kCell) / 2.0f;

    ui.label(box.x + 4.0f, box.y + box.h / 2.0f + 6.0f, what.name, 17.0f, Weight::Strong, 1.0f, Align::Left,
             key - box.x - 16.0f);

    ButtonLook look;

    look.size = 15.0f;
    look.align = Align::Left;

    const Words<96> keys = keysOf(function);

    look.opacity = keys.empty() ? 0.5f : 1.0f;

    Words<40> name;

    if (ui.button(name.add("key-").add(what.id).text(), {key, top, device - key - 10.0f, kCell},
                  keys.empty() ? "\u2013" : keys.text(), look))
    {
        openAt(Open::Key, function);
    }

    bool usual = false;
    const Words<96> controls = controlsOf(function, usual);

    look.opacity = controls.empty() || usual ? 0.5f : 1.0f;
    look.kind = held(function) ? ButtonKind::On : ButtonKind::Plain;
    name.clear();

    if (ui.button(name.add("joy-").add(what.id).text(), {device, top, box.right() - device, kCell},
                  controls.empty() ? "\u2013" : controls.text(), look))
    {
        openAt(Open::Device, function);
    }

    ui.line(box.x, box.bottom() - 0.5f, box.right());
}

void ControlsPage::axisRow(ui::Ui& ui, const Box& box, uint8_t function, float key, float device)
{
    const data::ControlFunction& what = data::controlFunctions()[function];
    const float top = box.y + (box.h - kCell) / 2.0f;
    constexpr std::array<std::array<std::string_view, 2>, data::kAxisFunctions> kEnds{
        {{"left", "right"}, {"nose down", "nose up"}, {"left", "right"}, {"idle", "full"}}};

    // Where it is now, as the flight has it.
    const float place = placeOf(function);
    const bool later = place >= 0.0f && (flightAxes_ >> function & 1) == 0;

    ui.label(box.x + 4.0f, box.y + box.h / 2.0f + (later ? -3.0f : 6.0f), what.name, 17.0f, Weight::Strong, 1.0f,
             Align::Left, key - box.x - 16.0f);

    if (later)
    {
        ui.label(box.x + 4.0f, box.y + box.h / 2.0f + 17.0f, "from the next flight on", 14.0f, Weight::Regular, 0.75f,
                 Align::Left, key - box.x - 16.0f);
    }

    const Box bar{key + 4.0f, box.y + box.h / 2.0f - 12.0f, device - key - 24.0f, 10.0f};

    ui.canvas().box(bar, ui::kWell, 5.0f, ui::kLight.with(0.35f), 1.0f);

    if (place >= 0.0f)
    {
        const float x = bar.x + 5.0f + (bar.w - 10.0f) * place;

        ui.canvas().box({x - 7.0f, bar.y - 4.0f, 14.0f, 18.0f}, ui::kGreen, 7.0f, ui::kLight, 1.5f);
    }

    ui.label(bar.x, bar.y + 28.0f, kEnds[function][0], 13.0f, Weight::Regular, 0.75f);
    ui.label(bar.right(), bar.y + 28.0f, kEnds[function][1], 13.0f, Weight::Regular, 0.75f, Align::Right);

    constexpr float kTune = 84.0f;
    ButtonLook look;

    look.size = 15.0f;
    look.align = Align::Left;

    bool usual = false;
    const Words<96> controls = controlsOf(function, usual);

    look.opacity = controls.empty() || usual ? 0.5f : 1.0f;

    Words<40> name;

    if (ui.button(name.add("joy-").add(what.id).text(), {device, top, box.right() - device - kTune - 8.0f, kCell},
                  controls.empty() ? "\u2013" : controls.text(), look))
    {
        openAt(Open::Device, function);
    }

    ButtonLook tuneLook;

    tuneLook.size = 14.0f;
    tuneLook.kind = place >= 0.0f ? ButtonKind::Plain : ButtonKind::Dim;
    name.clear();

    if (ui.button(name.add("tune-").add(what.id).text(), {box.right() - kTune, top, kTune, kCell}, "TUNE", tuneLook) &&
        place >= 0.0f)
    {
        openAt(Open::Tune, function);
    }

    ui.line(box.x, box.bottom() - 0.5f, box.right());
}

void ControlsPage::buildOpen(ui::Ui& ui)
{
    ui.canvas().box(ui.window(), ui::kInk.with(0.55f));

    if (open_ == Open::Tune)
    {
        tune(ui);
        return;
    }

    const bool keys = open_ == Open::Key;
    constexpr float kWide = 660.0f;
    constexpr float kHigh = 330.0f;
    const Box box{(ui.width() - kWide) / 2.0f, (ui.height() - kHigh) / 2.0f, kWide, kHigh};

    ui.panel(box, 1.0f, 18.0f);

    const float x = box.x + 36.0f;
    const float wide = box.w - 72.0f;
    const bool axis = function_ < data::kAxisFunctions;

    ui.label(x, box.y + 50.0f, nameOf(function_), 26.0f, Weight::Bold, 1.0f, Align::Left, wide);

    bool usual = false;
    const Words<96> now = keys ? keysOf(function_) : controlsOf(function_, usual);
    Words<140> said;

    said.add("Now: ").add(now.empty() ? "nothing" : now.text()).add(usual ? " (the gamepad's own layout)" : "");
    ui.label(x, box.y + 80.0f, said.text(), 16.0f, Weight::Regular, 0.8f, Align::Left, wide);

    const Box well{x, box.y + 100.0f, wide, 76.0f};

    ui.canvas().box(well, ui::kWell, 10.0f, ui::kGreen, 2.0f);

    Words<40> held;

    held.add((with_ & data::kWithCtrl) != 0 ? "Ctrl + " : "");
    held.add((with_ & data::kWithShift) != 0 ? "Shift + " : "");
    held.add((with_ & data::kWithAlt) != 0 ? "Alt + " : "");
    held.add("...");
    ui.label(well.x + well.w / 2.0f, well.y + 34.0f,
             keys && with_ != 0  ? held.text()
             : keys              ? "Press a key"
             : deviceCount_ == 0 ? "Connect a joystick or a gamepad"
             : axis              ? "Move the axis from one end to the other"
                                 : "Press a button, the hat, or push an axis",
             20.0f, Weight::Strong, 1.0f, Align::Middle, wide - 20.0f);
    ui.label(well.x + well.w / 2.0f, well.y + 58.0f,
             keys ? "with Ctrl, Shift or Alt too; Escape leaves it as it is"
                  : "of any device connected; Escape leaves it as it is",
             14.0f, Weight::Regular, 0.75f, Align::Middle, wide - 20.0f);
    ui.label(x, box.y + 214.0f, "Beside what it has, not in its place", 16.0f);
    ui.toggle("assign-add", {x, box.y + 190.0f, wide, 40.0f}, add_);

    ButtonLook look;

    look.size = 15.0f;

    const float each = (wide - 24.0f) / 3.0f;
    const Box button{x, box.bottom() - 76.0f, each, 48.0f};

    if (ui.button("assign-nothing", button, "NOTHING", look))
    {
        keys ? controls_.clearKeys(function_) : unbind(function_);
        changed();
        close();
    }

    if (ui.button("assign-usual", {button.x + each + 12.0f, button.y, each, button.h}, "THE USUAL", look))
    {
        keys ? controls_.usualKeys(function_) : usualDevices(function_);
        changed();
        close();
    }

    look.kind = ButtonKind::On;

    const bool leave =
        ui.button("assign-cancel", {button.x + (each + 12.0f) * 2.0f, button.y, each, button.h}, "CANCEL", look);

    if (opened_)
    {
        ui.focus("assign-cancel");
        opened_ = false;
    }

    if (ui.back() || leave)
    {
        close();
    }
}

data::DeviceBinding* ControlsPage::tuned()
{
    size_t at = 0;

    for (size_t i = 0; i < deviceCount_; ++i)
    {
        for (size_t b = 0; b < profiles_[i].count; ++b)
        {
            data::DeviceBinding& binding = profiles_[i].bindings[b];

            if (binding.function == function_ && data::deviceHas(devices_[i].state, binding.control) &&
                at++ == tunedAt_)
            {
                return &binding;
            }
        }
    }

    return nullptr;
}

void ControlsPage::tune(ui::Ui& ui)
{
    data::DeviceBinding* const binding = tuned();

    if (binding == nullptr)
    {
        close(); // it was unplugged
        return;
    }

    size_t device = 0;

    while (device + 1 < deviceCount_ && (binding < profiles_[device].bindings.data() ||
                                         binding >= profiles_[device].bindings.data() + profiles_[device].count))
    {
        ++device;
    }

    const bool lever = function_ == data::kAxisThrottle;
    constexpr float kWide = 900.0f;
    constexpr float kHigh = 540.0f;
    const Box box{(ui.width() - kWide) / 2.0f, (ui.height() - kHigh) / 2.0f, kWide, kHigh};

    ui.panel(box, 1.0f, 18.0f);

    const float x = box.x + 36.0f;

    ui.label(x, box.y + 50.0f, nameOf(function_), 26.0f, Weight::Bold, 1.0f, Align::Left, 440.0f);

    Words<96> of;

    sayControl(of, device, binding->control, false);
    of.add(" of ").add(devices_[device].state.name);
    ui.label(x, box.y + 78.0f, of.text(), 15.0f, Weight::Regular, 0.8f, Align::Left, 440.0f);

    data::AxisTuning& tuning = binding->tuning;
    bool now = false;
    float y = box.y + 98.0f;

    const auto percent = [&](std::string_view name, std::string_view title, int32_t value, int32_t least,
                             int32_t most) -> int32_t
    {
        const float high = 62.0f;
        Words<16> number;

        number.add(value < 0 ? "-" : "").number(static_cast<uint32_t>(value < 0 ? -value : value)).add(" %");
        ui.label(x, y + 20.0f, title, 16.0f, Weight::Strong, 1.0f, Align::Left, 360.0f);
        ui.label(x + 430.0f, y + 20.0f, number.text(), 16.0f, Weight::Strong, 1.0f, Align::Right);

        const float span = static_cast<float>(most - least);
        float at = static_cast<float>(value - least) / span;

        if (ui.slider(name, {x, y + 24.0f, 430.0f, 34.0f}, at, 1.0f / span))
        {
            value = least + static_cast<int32_t>(at * span + 0.5f);
            now = true;
        }

        y += high;

        return value;
    };

    tuning.deadZone =
        static_cast<uint8_t>(percent("tune-dead-zone", lever ? "Dead zone at idle" : "Dead zone in the middle",
                                     tuning.deadZone, 0, data::AxisTuning::kMostDeadZone));
    tuning.curve =
        static_cast<int8_t>(percent("tune-curve", lever ? "Curve: gentler near idle" : "Curve: gentler in the middle",
                                    tuning.curve, -data::AxisTuning::kMostCurve, data::AxisTuning::kMostCurve));
    tuning.range = static_cast<uint8_t>(
        percent("tune-range", "Range: the way that gives the whole", tuning.range, data::AxisTuning::kLeastRange, 100));
    tuning.output = static_cast<uint8_t>(
        percent("tune-output", "Most the end gives", tuning.output, data::AxisTuning::kLeastRange, 100));
    ui.label(x, y + 27.0f, "Reversed", 16.0f, Weight::Strong);
    now = ui.toggle("tune-reversed", {x, y, 430.0f, 40.0f}, tuning.reversed) || now;

    if (!lever)
    {
        y += 44.0f;
        ui.label(x, y + 27.0f, "Squared, as the original does", 16.0f, Weight::Strong);

        bool squared = !tuning.linear;

        if (ui.toggle("tune-squared", {x, y, 430.0f, 40.0f}, squared))
        {
            tuning.linear = !squared;
            now = true;
        }
    }

    // The curve: across the way of the axis, up what the simulation has in the end, and where both are now.
    const Box graph{box.right() - 36.0f - 330.0f, box.y + 40.0f, 330.0f, 330.0f};
    ui::Canvas& canvas = ui.canvas();

    canvas.box(graph, ui::kWell, 6.0f, ui::kLight.with(0.35f), 1.0f);

    for (int i = 1; i < 4; ++i)
    {
        const float part = static_cast<float>(i) / 4.0f;
        const ui::Colour colour = ui::kLight.with(i == 2 ? 0.3f : 0.12f);

        canvas.line(graph.x + graph.w * part, graph.y, graph.x + graph.w * part, graph.bottom(), 1.0f, colour);
        canvas.line(graph.x, graph.y + graph.h * part, graph.right(), graph.y + graph.h * part, 1.0f, colour);
    }

    const auto given = [&](int32_t raw)
    {
        return graph.bottom() -
               graph.h * static_cast<float>(data::flownPlace(tuning, static_cast<int16_t>(raw), lever));
    };

    const auto across = [&](int32_t raw)
    {
        const float way = static_cast<float>(raw + 32768) / 65535.0f;

        return graph.x + graph.w * (lever ? 1.0f - way : way);
    };

    constexpr int32_t kParts = 48;

    for (int32_t i = 0; i < kParts; ++i)
    {
        const int32_t a = -32768 + 65535 * i / kParts;
        const int32_t b = -32768 + 65535 * (i + 1) / kParts;

        canvas.line(across(a), given(a), across(b), given(b), 2.5f, ui::kGreen);
    }

    const int32_t raw = devices_[device].state.axes[binding->control.number];

    canvas.box({across(raw) - 7.0f, given(raw) - 7.0f, 14.0f, 14.0f}, ui::kLight, 7.0f, ui::kGreen, 2.0f);
    ui.label(graph.x, graph.bottom() + 20.0f,
             lever ? "Across: the lever from idle; up: the throttle" : "Across: the axis; up: what the flight gets",
             13.0f, Weight::Regular, 0.75f, Align::Left, graph.w);

    ButtonLook look;

    look.size = 15.0f;

    const Box button{x, box.bottom() - 68.0f, 200.0f, 48.0f};
    bool straight = false;

    if (ui.button("tune-straight", button, "NO TUNING", look))
    {
        tuning = {};
        now = true;
        straight = true;
    }

    const size_t sources = axisSources(function_);

    if (sources > 1 &&
        ui.button("tune-next", {button.right() + 14.0f, button.y, 180.0f, button.h}, "THE OTHER AXIS", look))
    {
        tunedAt_ = (tunedAt_ + 1) % sources;
    }

    look.kind = ButtonKind::On;

    const bool leave = ui.button("tune-done", {box.right() - 36.0f - 200.0f, button.y, 200.0f, button.h}, "DONE", look);

    if (opened_)
    {
        ui.focus("tune-dead-zone");
        opened_ = false;
    }

    if (now || straight)
    {
        keepDevice(device);
    }

    if (ui.back() || leave)
    {
        close();
    }
}

} // namespace reborn::menu
