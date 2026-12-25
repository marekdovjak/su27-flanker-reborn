#include "scene/GamepadControls.h"

#include "sim/Input.h"
#include "sim/Keys.h"

namespace reborn::scene
{

namespace
{
double clampTo(double v, double low, double high)
{
    return v < low ? low : v > high ? high : v;
}

double absolute(double v)
{
    return v < 0.0 ? -v : v;
}

// A deflection without its quiet part about the middle, the rest up to `whole` stretched to the whole.
double past(double v, double quiet, double whole)
{
    const double left = clampTo((absolute(v) - quiet) / (whole - quiet), 0.0, 1.0);
    return v < 0.0 ? -left : left;
}

// A stick's axes: without the quiet middle of each; and since its way is a circle, which into a corner gives both of its
// axes only in part, the circle made a square, so a corner gives both whole.
void stickAxes(double& x, double& y)
{
    x = past(x, GamepadControls::kStickQuiet, GamepadControls::kStickWhole);
    y = past(y, GamepadControls::kStickQuiet, GamepadControls::kStickWhole);
    const double ax = absolute(x);
    const double ay = absolute(y);
    const double most = ax > ay ? ax : ay;
    const double least = ax > ay ? ay : ax;
    if (most <= 0.0)
    {
        return;
    }
    // The length over the larger part, sqrt(1 + (least / most)^2), by Newton's steps (no <cmath> here).
    const double ratio = least / most;
    const double square = 1.0 + ratio * ratio;
    double root = 1.0 + 0.5 * ratio * ratio;
    for (int32_t i = 0; i < 3; ++i)
    {
        root = 0.5 * (root + square / root);
    }
    x = clampTo(x * root, -1.0, 1.0);
    y = clampTo(y * root, -1.0, 1.0);
}

// The views whose camera goes round an object: a step to the numpad's 4 turns the view to the right, 2 up.
bool roundObject(ViewKind view)
{
    return view == ViewKind::Outside || view == ViewKind::Ground || view == ViewKind::OutsidePlus ||
           view == ViewKind::Ship || view == ViewKind::Chase || view == ViewKind::ChasePlus;
}

// A hand's move, not a stick's tremble.
constexpr double kMoved = 0.15;

constexpr uint16_t kExtended = 0x100;
// The keyboard's flying keys by their places, in TouchKey's order.
constexpr std::array<uint16_t, static_cast<size_t>(TouchKey::Count)> kFlyingKeys{
    kExtended | 0x4B, kExtended | 0x4D, kExtended | 0x48, kExtended | 0x50,
    sim::kKeyZ,       sim::kKeyX,       sim::kKeyNumPlus, sim::kKeyNumMinus};
} // namespace

void GamepadControls::act(TouchAction::Kind kind, uint16_t place)
{
    if (actionCount_ < kActions)
    {
        actions_[actionCount_++] = {kind, place};
    }
}

size_t GamepadControls::take(std::span<TouchAction> actions)
{
    const size_t count = actionCount_ < actions.size() ? actionCount_ : actions.size();
    for (size_t i = 0; i < count; ++i)
    {
        actions[i] = actions_[i];
    }
    for (size_t i = count; i < actionCount_; ++i)
    {
        actions_[i - count] = actions_[i];
    }
    actionCount_ -= count;
    return count;
}

void GamepadControls::hold(uint32_t pressed, uint32_t released, GamepadButton button, uint16_t place)
{
    if ((pressed & gamepadBit(button)) != 0)
    {
        act(TouchAction::Kind::Press, place);
    }
    if ((released & gamepadBit(button)) != 0)
    {
        act(TouchAction::Kind::Release, place);
    }
}

void GamepadControls::throttle(double seconds, VirtualStick& stick)
{
    const double before = stick.lever();
    const double lever = before + throttleBy_ * seconds / VirtualStick::kThrottleWay;
    if (throttleBy_ <= 0.0 || before > VirtualStick::kStopAt || lever <= VirtualStick::kStopAt)
    {
        stopHeld_ = 0.0;
        stick.setLever(lever);
        return;
    }
    // Against the stop: a trigger pulled deep and held there passes it.
    stopHeld_ = throttleBy_ >= kStopDepth ? stopHeld_ + seconds : 0.0;
    stick.setLever(stopHeld_ >= kStopHeld ? lever : VirtualStick::kStopAt);
}

void GamepadControls::step(Head& head, double by, double seconds, uint16_t less, uint16_t more)
{
    const double size = absolute(by);
    const int32_t side = size < kHeadFrom ? 0 : by < 0.0 ? -1 : 1;
    if (side != head.side)
    {
        head.side = side;
        head.wait = 0.0;
    }
    if (side == 0)
    {
        return;
    }
    head.wait -= seconds;
    if (head.wait <= 0.0)
    {
        act(TouchAction::Kind::Tap, side < 0 ? less : more);
        head.wait = kHeadSlow + (kHeadFast - kHeadSlow) * (size - kHeadFrom) / (1.0 - kHeadFrom);
    }
}

void GamepadControls::look(double x, double y, const GamepadFlight& flight, double seconds)
{
    turnX_ = 0.0;
    turnY_ = 0.0;
    if (flight.turnsLook)
    {
        across_ = {};
        up_ = {};
        turnX_ = x * absolute(x) * kLookPace * seconds;
        turnY_ = y * absolute(y) * kLookPace * seconds;
        return;
    }
    const bool round = roundObject(flight.view);
    step(across_, x, seconds, round ? sim::kKeyNum6 : sim::kKeyNum4, round ? sim::kKeyNum4 : sim::kKeyNum6);
    step(up_, y, seconds, round ? sim::kKeyNum2 : sim::kKeyNum8, round ? sim::kKeyNum8 : sim::kKeyNum2);
}

void GamepadControls::refresh(const GamepadState& given, const GamepadFlight& flight, double us, VirtualStick& stick)
{
    const GamepadState pad = given.connected ? given : GamepadState{};
    const double seconds = clampTo(us, 0.0, 1000000.0) / 1000000.0;
    const uint32_t pressed = pad.buttons & ~buttons_;
    const uint32_t released = buttons_ & ~pad.buttons;
    buttons_ = pad.buttons;
    const auto down = [&pad](GamepadButton button) { return (pad.buttons & gamepadBit(button)) != 0; };
    const auto now = [pressed](GamepadButton button) { return (pressed & gamepadBit(button)) != 0; };

    // Whether a hand moved it; one let go or taken away is not used.
    const std::array<double, 6> axes{pad.leftX, pad.leftY, pad.leftTrigger, pad.rightTrigger, pad.rightX, pad.rightY};
    moved_ = pressed != 0;
    movedFlight_ = now(GamepadButton::LeftShoulder) || now(GamepadButton::RightShoulder);
    for (size_t i = 0; i < axes.size(); ++i)
    {
        if (absolute(axes[i] - seen_[i]) > kMoved)
        {
            const bool away = absolute(axes[i]) > kMoved;
            moved_ = moved_ || away;
            movedFlight_ = movedFlight_ || (away && i < 4);
            seen_[i] = axes[i];
        }
    }

    turnReset_ = now(GamepadButton::RightStick);
    if (turnReset_)
    {
        act(TouchAction::Kind::Tap, sim::kKeyNum5);
    }
    double x = pad.rightX;
    double y = pad.rightY;
    stickAxes(x, y);
    look(x, y, flight, seconds);

    if (now(GamepadButton::Back))
    {
        act(TouchAction::Kind::Tap, flight.view == ViewKind::Cockpit ? sim::kKeyF2 : sim::kKeyF1);
    }
    if (now(GamepadButton::Start))
    {
        // From a faster time the key first brings the usual one back.
        if (flight.speed > 1)
        {
            act(TouchAction::Kind::Tap, sim::kKeyS);
        }
        act(TouchAction::Kind::Tap, sim::kKeyS);
    }
    if (!flight.flies)
    {
        throttleBy_ = 0.0;
        stick.setGamepad(0.0, 0.0, 0.0);
        return;
    }

    x = pad.leftX;
    y = pad.leftY;
    stickAxes(x, y);
    rudder_ =
        VirtualStick::follow(rudder_, down(GamepadButton::LeftShoulder), down(GamepadButton::RightShoulder), seconds);
    stick.setGamepad(x, y, rudder_);
    throttleBy_ = past(pad.rightTrigger, kTriggerQuiet, 1.0) - past(pad.leftTrigger, kTriggerQuiet, 1.0);
    throttle(seconds, stick);

    hold(pressed, released, GamepadButton::A, sim::kKeySpace);
    hold(pressed, released, GamepadButton::X, sim::kKeyTab);
    hold(pressed, released, GamepadButton::Y, sim::kKeyBackspace);
    hold(pressed, released, GamepadButton::Left, sim::kKeyGrave);
    if (now(GamepadButton::B))
    {
        act(TouchAction::Kind::Tap, sim::kKeyQ);
    }
    if (now(GamepadButton::LeftStick))
    {
        act(TouchAction::Kind::Tap, sim::kKeyC);
    }
    if (now(GamepadButton::Up))
    {
        // The fighting modes round (Down is the navigation's).
        const int32_t next = flight.masterMode < 1 || flight.masterMode >= 5 ? 1 : flight.masterMode + 1;
        act(TouchAction::Kind::Tap, static_cast<uint16_t>(sim::kKey1 + next));
    }
    if (now(GamepadButton::Down))
    {
        act(TouchAction::Kind::Tap, sim::kKey1);
    }
    if (now(GamepadButton::Right))
    {
        // The close combat and the helmet's sight search by the EOS, the others by the radar.
        const bool eos = flight.masterMode == 2 || flight.masterMode == 5;
        act(TouchAction::Kind::Tap, eos ? sim::kKeyO : sim::kKeyI);
    }
}

size_t GamepadByKeys::frame(const sim::PlayerInput& input, double throttleBy, VirtualStick& stick,
                            std::span<TouchAction, static_cast<size_t>(TouchKey::Count)> actions)
{
    std::array<bool, static_cast<size_t>(TouchKey::Count)> wanted{};
    const auto want = [&wanted](TouchKey key, bool on) { wanted[static_cast<size_t>(key)] = on; };
    // From here on a key's axis is held to its side.
    constexpr double kHeld = 0.4;
    want(TouchKey::StickLeft, stick.x() < -kHeld);
    want(TouchKey::StickRight, stick.x() > kHeld);
    want(TouchKey::RudderLeft, stick.rudder() < -kHeld);
    want(TouchKey::RudderRight, stick.rudder() > kHeld);

    // The pitch where a joystick at the same deflection puts it (the square of it, the stick back the pitch below 0);
    // each key's hold moves it by a growing step, so it is let go while the next one would pass.
    const double y = stick.y();
    pitching_ = pitching_ || y != 0.0;
    if (pitching_)
    {
        const double target = -y * absolute(y) * sim::PlayerInput::kFullDeflection;
        const double left = target - input.pitch;
        const double near = input.pitchStep > 24 ? 1.5 * input.pitchStep : 24.0;
        want(TouchKey::StickUp, left > near);
        want(TouchKey::StickDown, left < -near);
        pitching_ = y != 0.0 || absolute(left) > 24.0;
    }

    // The throttle after the lever, which never runs far ahead of it and rests where the throttle is.
    if (throttleBy == 0.0)
    {
        stick.setThrottle(input.throttle);
    }
    else
    {
        constexpr int32_t kAhead = 0x100; // more than from the military power to the afterburner
        constexpr int32_t kStep = 0x20;   // the key's
        const int32_t ahead = stick.throttle() - input.throttle;
        want(TouchKey::ThrottleUp, throttleBy > 0.0 && ahead > kStep);
        want(TouchKey::ThrottleDown, throttleBy < 0.0 && ahead < -kStep);
        if (ahead > kAhead || ahead < -kAhead)
        {
            stick.setThrottle(input.throttle + (ahead > 0 ? kAhead : -kAhead));
        }
    }

    size_t count = 0;
    for (size_t i = 0; i < wanted.size(); ++i)
    {
        if (wanted[i] != held_[i])
        {
            held_[i] = wanted[i];
            actions[count++] = {wanted[i] ? TouchAction::Kind::Press : TouchAction::Kind::Release, kFlyingKeys[i]};
        }
    }
    return count;
}

} // namespace reborn::scene
