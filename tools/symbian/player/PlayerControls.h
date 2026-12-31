// A flight flown on the phone (.claude/docs/player.md "Flying"): the window's fingers and keys, handed over by the
// Symbian part, taken by scene's touch controls and PlayerKeys, and given to the flight before each frame the way
// reborn's window gives them: the stick, the rudder and the throttle as a joystick's readings, everything else as the
// window's keys. So a flight's trace holds its controls and replays on a PC.
#pragma once

#include "PlayerBridge.h"
#include "PlayerKeys.h"

#include "scene/OutsideLook.h"
#include "scene/TouchControls.h"
#include "sim/HeadlessFlight.h"
#include "sim/Keys.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace reborn::scene
{
class OverlayList;
}

namespace reborn::player
{

class PlayerControls
{
public:
    // The controls of a flight: its throttle at the military power in the air, idle on the ground. Of a recording
    // watched (not `flies`): the view's, the pause's and the menu's.
    // `height`: the rows of the picture they lie on, screenHeight() or fewer in the screen's middle.
    void start(bool inAir, bool flies, int height);
    // The flight's joystick set up: the virtual one, always read.
    void setUp(sim::FlightSetup& setup) const;

    // A finger or a key of the window, in its order.
    void take(const Input& input);
    // Before a frame: what the flight shows now and the ms since the last frame, then the keys and the stick given.
    // `placed`: the view is one whose camera turns round an object (its snapshot's camera.outside.placed).
    void frame(sim::FlightRun& run, scene::ViewKind view, bool placed, const scene::OverlayList* overlay, uint32_t ms);

    // The outside view by the fingers the controls did not take and by the held keys (scene.md "The outside view by the
    // mouse and touch"), as reborn's window turns it. `even`: the modern look's camera follows the numpad's steps, so
    // a held key's come by the clock and not by the keyboard's repeat.
    void setLook(const scene::OutsideLookSettings& settings, bool even)
    {
        look_.setSettings(settings);
        evenKeys_ = even && settings.easeMs != 0;
    }

    scene::OutsideLookControl& look()
    {
        return look_;
    }

    // What is drawn of the controls, back to front.
    std::span<const scene::TouchShape> shapes();

    // For the log.
    uint32_t fingers() const
    {
        return fingers_;
    }

    uint32_t fingersAtOnce() const
    {
        return atOnce_;
    }

    uint32_t keysPressed() const
    {
        return keysPressed_;
    }

    uint32_t keysGiven() const
    {
        return keysGiven_;
    }

    const scene::TouchControls& touch() const
    {
        return controls_;
    }

private:
    void key(const GameKey& key);
    void press(uint16_t place, bool pressed);
    void tap(uint16_t place);
    void chooseView(scene::ViewKind shown);
    void moveFinger(uint64_t finger, double x, double y);
    void takeActions();

    scene::TouchControls controls_;
    scene::TouchKeys keys_;
    PlayerKeys phone_;
    sim::WindowKeys window_;
    int height_ = 360;
    bool flies_ = true;
    std::array<bool, scene::TouchControls::kFingers> down_{};
    scene::TouchGestures free_; // the fingers the controls did not take
    scene::OutsideLookControl look_;
    scene::CameraKeysHeld cameraKeys_;
    bool evenKeys_ = false;
    bool turns_ = false;  // the view shown has a camera round an object
    uint64_t heldUs_ = 0; // the held keys' clock
    std::array<scene::TouchShape, scene::TouchControls::kMostShapes> shapes_{};
    uint32_t fingers_ = 0;
    uint32_t atOnce_ = 0;
    uint32_t keysPressed_ = 0;
    uint32_t keysGiven_ = 0;
};

// Whether the mission's player starts in the air (the virtual throttle then stands where the game puts its own).
bool startsInAir(std::span<const uint8_t> mission);

} // namespace reborn::player
