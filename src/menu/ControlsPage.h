// The table of the controls on the settings' page CONTROLS (.claude/docs/controls.md "The page"): every function with
// its keys and what of the joysticks and gamepads does it, a key or a control assigned by pressing it, an axis tuned.
// It changes a copy of the assignments; the application gives it the devices and the keys, and writes the file.
// Portable.
#pragma once

#include "data/Controls.h"
#include "menu/Words.h"
#include "ui/Ui.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace reborn::menu
{

class ControlsPage
{
public:
    static constexpr size_t kPlaces = 0x60; // the keys that may write a letter
    static constexpr uint32_t kEveryAxis = (1u << data::kAxisFunctions) - 1;
    using Letters = std::array<std::array<char, 16>, kPlaces>;

    // The assignments as the file has them, and the axes reborn.ini says a joystick nobody assigned has.
    void setControls(const data::Controls& controls);
    void setUsualAxes(const data::UsualAxes& axes);

    const data::Controls& controls() const
    {
        return controls_;
    }

    // Whether something was assigned since the last call.
    bool takeChanged();

    // What the keyboard's layout writes with each key alone; empty: the key goes by its own name.
    void setLetters(const Letters& letters)
    {
        letters_ = letters;
    }

    // Gamepads fly by their own layout (gamepad.md): shown, dimmed, where nothing is assigned over it.
    void setPadLayout(bool on)
    {
        padLayout_ = on;
    }

    // The setting `joystick` is off: said where no device is seen.
    void setDevicesOff(bool off)
    {
        devicesOff_ = off;
    }

    // Over a flight: the axes its joystick has, a bit each (data::kAxisRoll...); another one assigned is the next's.
    void setFlightAxes(uint32_t axes)
    {
        flightAxes_ = axes;
    }

    // The devices as they are now; true: the page is to be drawn anew. One waited for is assigned.
    bool setDevices(std::span<const data::DeviceState> devices);

    // Whether the keyboard, or a device, belongs to the page now: a key or a control is waited for.
    bool waitsForKey() const
    {
        return open_ == Open::Key;
    }

    bool waitsForDevice() const
    {
        return open_ == Open::Device;
    }

    // A key pressed or let go while it is waited for.
    void key(uint16_t place, bool pressed, bool repeat);

    // The table in the box: the group chosen (kOptions: none of them, the page's own rows are the caller's, in the
    // box given back) and its functions.
    static constexpr size_t kOptions = data::kControlGroups;
    size_t build(ui::Ui& ui, const ui::Box& box, ui::Box& rest);

    bool showsOptions() const
    {
        return group_ == kOptions;
    }

    // Something is asked over the page: a key, a control, an axis's tuning.
    bool isOpen() const
    {
        return open_ != Open::Nothing;
    }

    void buildOpen(ui::Ui& ui);
    // Where the axis function's bar stands now by the device that has it: 0 its left end (the throttle's idle) to 1 its
    // right one (full); below 0: none has it.
    float placeOf(uint8_t function) const;

    void close()
    {
        open_ = Open::Nothing;
    }

    // Everything as it was at the start.
    void defaults();

private:
    enum class Open : uint8_t
    {
        Nothing,
        Key,
        Device,
        Tune,
    };

    struct Device
    {
        data::DeviceState state;
        std::array<char, 64> name{};
        std::array<int16_t, data::DeviceState::kMostAxes> from{}; // its axes as the waiting began
        uint64_t before = 0;                                      // its buttons and hats held then, or since
        std::array<uint8_t, data::DeviceState::kMostHats> hatsBefore{};
    };

    static constexpr size_t kMostDevices = data::Controls::kMostDevices;

    void resolve();
    void changed();
    void openAt(Open what, uint8_t function);
    void row(ui::Ui& ui, const ui::Box& box, uint8_t function, float key, float device);
    void axisRow(ui::Ui& ui, const ui::Box& box, uint8_t function, float key, float device);
    void tune(ui::Ui& ui);
    void take(size_t device, const data::DeviceControl& control);
    void keepDevice(size_t device);
    void unbind(uint8_t function);
    void usualDevices(uint8_t function);
    bool held(uint8_t function) const;
    template <size_t Size>
    void sayKey(Words<Size>& words, const data::KeyChord& chord) const;
    template <size_t Size>
    void sayControl(Words<Size>& words, size_t device, const data::DeviceControl& control, bool whole) const;
    Words<96> keysOf(uint8_t function) const;
    // The controls that do it; `usual`: only its gamepad's own layout does.
    Words<96> controlsOf(uint8_t function, bool& usual) const;
    // The binding of the function that is tuned; null when it is gone.
    data::DeviceBinding* tuned();
    size_t axisSources(uint8_t function) const;

    data::Controls controls_;
    data::Controls untouched_; // nobody assigned anything
    data::UsualAxes axes_;
    Letters letters_{};
    bool padLayout_ = true;
    bool devicesOff_ = false;
    uint32_t flightAxes_ = kEveryAxis;
    bool changed_ = false;
    size_t deviceCount_ = 0;
    std::array<Device, kMostDevices> devices_{};
    std::array<data::DeviceProfile, kMostDevices> profiles_{}; // what each does now

    size_t group_ = kNoGroup;
    static constexpr size_t kNoGroup = 99;
    Open open_ = Open::Nothing;
    bool opened_ = false; // just now
    bool add_ = false;
    uint8_t function_ = 0;
    uint8_t with_ = 0;   // Ctrl, Shift and Alt held while a key is waited for
    size_t tunedAt_ = 0; // which of the axes that do the function
    Words<160> told_;    // what the last assignment took from another function
};

} // namespace reborn::menu
