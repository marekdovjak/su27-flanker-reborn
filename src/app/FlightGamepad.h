// A window's flight by a gamepad (.claude/docs/gamepad.md): scene's gamepad controls given the platform's pad, or a
// script's, at every refresh; its axes taken to the flight as the virtual joystick's or, in a flight that no joystick
// reads, as the keyboard's flying keys; its buttons as the game's keys.
#pragma once

#include "scene/GamepadControls.h"
#include "sim/Joystick.h"
#include "sim/World.h"

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace reborn::app
{

// A part of the script's pad (`--gamepad-script control@picture[=values][+pictures]`): from that picture on for so
// many.
struct GamepadEntry
{
    enum class Kind : uint8_t
    {
        Button,
        Stick, // the left one
        Look,  // the right one
        LeftTrigger,
        RightTrigger,
        Away, // not connected
    };
    Kind kind = Kind::Button;
    uint32_t button = 0; // its bit
    double x = 0.0;
    double y = 0.0;
    int64_t picture = 0;
    int64_t held = 2;
};

// The script's entries; false with the wrong one logged.
bool readGamepadScript(const std::string& script, std::vector<GamepadEntry>& entries);

class FlightGamepad
{
public:
    // The pad read for this flight: the platform's, or the script's when it has entries. `shared`: the touch controls'
    // virtual stick, moved instead of the pad's own.
    void start(bool flies, bool inAir, std::vector<GamepadEntry> script, scene::VirtualStick* shared);

    bool on() const
    {
        return on_;
    }

    // Whether a pad is there, as last read.
    bool connected() const
    {
        return connected_;
    }

    // The flight's joystick is the pad's own virtual one, which the keyboard's flying keys then move too.
    void flyAlone()
    {
        alone_ = true;
    }

    bool alone() const
    {
        return alone_;
    }

    // The pad flies in a real joystick's place: it was the last of the two a hand moved.
    bool overJoystick() const
    {
        return over_;
    }

    void joystickMoved()
    {
        over_ = false;
    }

    sim::JoystickReading reading(const sim::JoystickReading* real, const sim::JoystickDevice& realHas) const;

    // A key of the keyboard: true when it moves an axis of the pad's own virtual joystick and the game gets none of it.
    bool key(uint16_t place, bool pressed, bool ctrl);
    void windowLeft();

    // The pad is a page's over the picture: to the flight it lies there untouched. A button still held when it comes
    // back does nothing until it is let go.
    void setAside(bool aside)
    {
        held_ = aside_ && !aside ? ~0u : held_;
        aside_ = aside;
    }

    // Its buttons and axes that are assigned to a function (controls.md): bits by their numbers there. They are no more
    // the layout's.
    void setAssigned(uint32_t buttons, uint32_t axes)
    {
        assignedButtons_ = buttons;
        assignedAxes_ = axes;
    }

    // At every refresh: the pad as it is before that picture, what the flight shows, the time that went by; whether a
    // real joystick is there beside it.
    void refresh(int64_t picture, const sim::World& world, scene::ViewKind view, bool turnsLook, double us,
                 bool joystick);
    // Before a frame: the keys for it; `byKeys`: no joystick reads the flight's controls, so the axes are keys too.
    void giveKeys(const sim::World& world, bool byKeys, const std::function<void(uint16_t, bool)>& give);

    // What the last refresh told: a hand on it, the outside camera's turn.
    const scene::GamepadControls& controls() const
    {
        return controls_;
    }

    // The log's line at the flight's end.
    std::string summary() const;

private:
    scene::GamepadState read(int64_t picture);

    scene::VirtualStick& stick()
    {
        return shared_ != nullptr ? *shared_ : own_;
    }

    bool on_ = false;
    bool flies_ = true;
    bool alone_ = false;
    bool over_ = false;
    bool connected_ = false;
    bool scripted_ = false;
    bool aside_ = false;
    uint32_t held_ = 0; // the buttons held since it was a page's
    uint32_t assignedButtons_ = 0;
    uint32_t assignedAxes_ = 0;
    std::vector<GamepadEntry> script_;
    scene::GamepadControls controls_;
    scene::GamepadByKeys byKeys_;
    scene::TouchKeys keys_;
    scene::VirtualStick own_;
    scene::VirtualStick* shared_ = nullptr;
    uint64_t keysGiven_ = 0;
};

} // namespace reborn::app
