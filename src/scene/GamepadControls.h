// The flight by a standard gamepad (.claude/docs/gamepad.md): its sticks, triggers and buttons made the virtual
// joystick's axes (VirtualStick), the game's keys and the outside camera's turn; the same by the keyboard's flying keys
// alone in a flight that no joystick reads. No platform: the program hands it the pad's state at every refresh.
#pragma once

#include "scene/TouchControls.h"
#include "scene/Views.h"
#include "scene/VirtualStick.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace reborn::sim
{
struct PlayerInput;
}

namespace reborn::scene
{

// The pad's buttons by their places (the face buttons as an Xbox pad names them), bits of GamepadState::buttons.
enum class GamepadButton : uint8_t
{
    A, // below
    B, // right
    X, // left
    Y, // above
    LeftShoulder,
    RightShoulder,
    LeftStick, // its press
    RightStick,
    Up,
    Down,
    Left,
    Right,
    Back,
    Start,
    Count
};

constexpr uint32_t gamepadBit(GamepadButton button)
{
    return 1u << static_cast<uint32_t>(button);
}

// The pad as it is: the sticks -1..1 to the right and down (back), the triggers 0..1.
struct GamepadState
{
    bool connected = false;
    double leftX = 0.0;
    double leftY = 0.0;
    double rightX = 0.0;
    double rightY = 0.0;
    double leftTrigger = 0.0;
    double rightTrigger = 0.0;
    uint32_t buttons = 0;
};

// What the pad's controls read of the flight.
struct GamepadFlight
{
    bool flies = true; // false: a track played, only its picture is the player's
    ViewKind view = ViewKind::Cockpit;
    int32_t masterMode = 0;
    bool turnsLook = false; // the outside camera is turned by the look (OutsideLookControl), not by the numpad's steps
};

class GamepadControls
{
public:
    static constexpr size_t kActions = 32;

    // The sticks' part about the middle that gives nothing, the way that is the whole; the triggers' part.
    static constexpr double kStickQuiet = 0.12;
    static constexpr double kStickWhole = 0.95;
    static constexpr double kTriggerQuiet = 0.08;
    // The throttle's stop: passed when the trigger, pulled past this, was held against it so long (seconds).
    static constexpr double kStopDepth = 0.5;
    static constexpr double kStopHeld = 0.4;
    // The head's steps: from this deflection on, the time to the next one at it and at the whole (seconds).
    static constexpr double kHeadFrom = 0.35;
    static constexpr double kHeadSlow = 0.4;
    static constexpr double kHeadFast = 0.13;
    // The outside camera's turn: the window's heights a second at the whole deflection.
    static constexpr double kLookPace = 0.7;

    // The pad at a refresh, so many microseconds after the last: its axes into the stick, its buttons into the actions.
    // One not connected is one let go: the stick in its middle, the throttle where it is.
    void refresh(const GamepadState& pad, const GamepadFlight& flight, double us, VirtualStick& stick);
    // The actions since the last call, in their order.
    size_t take(std::span<TouchAction> actions);

    // The outside camera's drag of the last refresh, in the window's heights; whether it is to be put back.
    double turnX() const
    {
        return turnX_;
    }

    double turnY() const
    {
        return turnY_;
    }

    bool turnReset() const
    {
        return turnReset_;
    }

    // A hand moved it at the last refresh: a button pressed, a stick or a trigger moved.
    bool moved() const
    {
        return moved_;
    }

    // One that flies, the stick, the triggers or the shoulders, moved.
    bool movedFlight() const
    {
        return movedFlight_;
    }

    // The triggers as they move the throttle (-1..1, faster positive).
    // The pause's button pressed at this refresh.
    bool pauseAsked() const
    {
        return pauseAsked_;
    }

    double throttleBy() const
    {
        return throttleBy_;
    }

private:
    struct Head
    {
        int32_t side = 0;
        double wait = 0.0;
    };

    void act(TouchAction::Kind kind, uint16_t place);
    void hold(uint32_t pressed, uint32_t released, GamepadButton button, uint16_t place);
    void throttle(double seconds, VirtualStick& stick);
    void look(double x, double y, const GamepadFlight& flight, double seconds);
    void step(Head& head, double by, double seconds, uint16_t less, uint16_t more);

    std::array<TouchAction, kActions> actions_{};
    size_t actionCount_ = 0;
    uint32_t buttons_ = 0;
    std::array<double, 6> seen_{}; // the axes at the last hand's move
    double rudder_ = 0.0;
    double throttleBy_ = 0.0;
    double stopHeld_ = 0.0;
    Head across_;
    Head up_;
    double turnX_ = 0.0;
    double turnY_ = 0.0;
    bool turnReset_ = false;
    bool pauseAsked_ = false;
    bool moved_ = false;
    bool movedFlight_ = false;
};

// The pad in a flight whose controls the keyboard reads (one begun without a pad or a joystick): the virtual stick
// followed by the keyboard's flying keys. The pitch and the throttle, which stay where their keys leave them, follow
// the stick and the lever; the roll and the rudder are held to a side or not. Nothing is given while the pad's own
// controls rest, so the keyboard flies as ever.
class GamepadByKeys
{
public:
    // Before a frame: the keys pressed and let go for it, into `actions`; their count.
    size_t frame(const sim::PlayerInput& input, double throttleBy, VirtualStick& stick,
                 std::span<TouchAction, static_cast<size_t>(TouchKey::Count)> actions);

private:
    std::array<bool, static_cast<size_t>(TouchKey::Count)> held_{};
    bool pitching_ = false;
};

} // namespace reborn::scene
