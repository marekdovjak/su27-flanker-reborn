// A window's flight by fingers (.claude/docs/touch.md): scene's touch controls given the window's area, its fingers and
// what the flight shows; the virtual joystick's readings and the game's keys taken to the flight as a joystick's and
// the keyboard's; the controls drawn over the picture; a script's fingers.
#pragma once

#include "app/CommandLine.h"
#include "data/ProgramSettings.h"
#include "platform/Platform.h"
#include "render/gl/Gl.h"
#include "render/touch/TouchPainter.h"
#include "scene/Overlay.h"
#include "scene/TouchControls.h"
#include "sim/Joystick.h"
#include "sim/World.h"

#include <array>
#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace reborn::app
{

// A finger of the script (`--mouse touch@picture=control[/dx/dy][+pictures]`): put at a control's middle before that
// picture, moved by so many layout units before the next one, let go `held` pictures after it was put.
struct TouchEntry
{
    int64_t picture = 0;
    int64_t held = 2;
    scene::TouchControl control = scene::TouchControl::None;
    int32_t dx = 0;
    int32_t dy = 0;
};

// The entry's values ("fire+20", "stick/0/40+100"); false when they are none.
bool readTouchEntry(std::string_view values, TouchEntry& entry);

// Whether a flight has the controls: the setting (auto: the device is flown by touch), a scripted flight or a hidden
// window only by the command line's own `--touch on`.
bool touchWanted(const Options& options, const data::ProgramSettings& settings, bool scripted);

// Whether the flight file's player starts in the air: the virtual throttle then stands where the game puts its own.
bool playerStartsInAir(std::span<const uint8_t> mission);
// The same of the player's own flight group.
bool startsInAir(const data::MissionFlightGroup& group);

// The window's area for what is drawn over the picture: its size, a point's pixels, the edges the system keeps.
// `hidden`: it lies on no display, a pixel a point and no edges.
scene::TouchArea touchArea(const platform::Window& window, bool hidden);

class FlightTouch
{
public:
    // The controls on for this flight: one flown (its throttle at the start) or a track played. A hidden window lies on
    // no display: a pixel a point, no edges kept, so a script finds the same layout on every machine.
    void start(bool flies, bool inAir, bool hidden, std::vector<TouchEntry> script);

    bool on() const
    {
        return on_;
    }

    // Where the controls lie; null without them.
    const scene::TouchLayout* layout() const
    {
        return on_ ? &controls_.layout() : nullptr;
    }

    // The virtual joystick the fingers move, and its readings under a real one's.
    scene::VirtualStick& stick()
    {
        return controls_.stick();
    }

    sim::JoystickReading reading(const sim::JoystickReading* real, const sim::JoystickDevice& realHas) const;
    // Another device in use (a joystick, a gamepad): it hides the controls.
    void hide();
    // Android's "back": the menu opens and closes; nothing without the controls.
    void back();

    bool makePainter(const render::gl::Functions& gl);
    void destroyPainter();

    // The window's mouse and fingers: true when the controls took the event.
    bool pointer(const platform::Event& event);
    // A key of the keyboard (its place as NumpadByAlt gives it): it hides the controls; true when it moves an axis of
    // the virtual joystick and the game gets none of it.
    bool key(uint16_t place, bool pressed, bool ctrl);
    void windowLeft();

    // At every refresh: the window's area, the flight's state, the time that went by.
    // `overlay`: the latest picture's 2D list (null: none yet), for where its HUD is.
    void refresh(const platform::Window& window, const sim::World& world, scene::ViewKind view,
                 const scene::OverlayList* overlay, double us);
    // Before a frame: the script's fingers of this picture; then the keys for it.
    void script(int64_t picture);
    void giveKeys(const sim::World& world, const std::function<void(uint16_t, bool)>& give);
    // The picture's button pressed since the last call (F12's).
    uint32_t pictureSwitches();

    // GRAPHICS pressed in the menu since the last call.
    bool graphicsAsked()
    {
        return std::exchange(graphics_, false);
    }

    // The pause's button pressed since the last call.
    bool pauseAsked()
    {
        return std::exchange(pause_, false);
    }

    void draw(int32_t width, int32_t height);
    // The log's line at the flight's end.
    std::string summary() const;

private:
    struct Moving
    {
        TouchEntry entry;
        double x = 0.0;
        double y = 0.0;
        uint64_t finger = 0;
        bool down = false;
        bool moved = false;
        bool done = false;
    };

    bool down(uint64_t finger, double x, double y);
    void takeActions();

    bool on_ = false;
    bool flies_ = true;
    bool hidden_ = false;
    scene::TouchControls controls_;
    scene::TouchKeys keys_;
    render::touch::TouchPainter painter_;
    std::vector<scene::TouchShape> shapes_;
    std::vector<Moving> script_;
    uint32_t switches_ = 0;
    bool graphics_ = false;
    bool pause_ = false;
    uint64_t touches_ = 0;
    uint64_t keysGiven_ = 0;
};

} // namespace reborn::app
