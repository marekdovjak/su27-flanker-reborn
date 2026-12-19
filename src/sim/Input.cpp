#include "sim/Input.h"

namespace reborn::sim
{

namespace
{
constexpr int16_t kKeyRollStep = 0x80;
constexpr int16_t kThrottleKeyStep = 0x20;
constexpr int16_t kTrimStep = 0x10;
constexpr int16_t kMaxPitchStep = 0xFA;
constexpr int16_t kReleasedPitchStep = 8;

// The original keeps these as 16-bit values: a sum stored wraps as a short does.
int16_t wrap16(int32_t value)
{
    return static_cast<int16_t>(static_cast<uint16_t>(static_cast<uint32_t>(value)));
}

int16_t clampControl(int16_t control)
{
    if (control < -PlayerInput::kFullDeflection)
    {
        return -PlayerInput::kFullDeflection;
    }
    return control >= PlayerInput::kFullDeflection ? PlayerInput::kFullDeflection : control;
}

// A control its two keys move by 0x80 a step around its trim, held to ±0x1000.
int16_t moveByKeys(int16_t control, int16_t trim, bool up, bool down)
{
    control = wrap16(control - trim);
    if (up)
    {
        control = wrap16(control + kKeyRollStep);
    }
    if (down)
    {
        control = wrap16(control - kKeyRollStep);
    }
    return clampControl(wrap16(control + trim));
}

// A control whose keys are let go, back towards its trim by 0x1000 at once (onto it when nearer), held to ±0x1000.
int16_t releaseTowardsTrim(int16_t control, int16_t trim)
{
    control = wrap16(control - trim);
    if (control > PlayerInput::kFullDeflection)
    {
        control = wrap16(control - PlayerInput::kFullDeflection);
    }
    else if (control < -PlayerInput::kFullDeflection)
    {
        control = wrap16(control + PlayerInput::kFullDeflection);
    }
    else
    {
        control = 0;
    }
    return clampControl(wrap16(control + trim));
}

int16_t clampTrim(int16_t trim)
{
    if (trim < -PlayerInput::kTrimLimit)
    {
        return -PlayerInput::kTrimLimit;
    }
    return trim >= PlayerInput::kTrimLimit ? PlayerInput::kTrimLimit : trim;
}
} // namespace

void PlayerInput::clear()
{
    keys = 0;
    buttons = 0;
    pitch = 0;
    roll = 0;
    rudder = 0;
    throttle = 0;
    trimPitch = 0;
    trimRoll = 0;
    trimRudder = 0;
    heldControls = 0;
    heldTrims = 0;
}

void PlayerInput::resetTrims()
{
    trimPitch = 0;
    trimRoll = 0;
    trimRudder = 0;
}

void PlayerInput::setRecorded(const std::array<int16_t, 6>& controls)
{
    keys = static_cast<uint16_t>(controls[0]);
    buttons = static_cast<uint16_t>(controls[1]);
    pitch = controls[2];
    roll = controls[3];
    rudder = controls[4];
    throttle = controls[5];
}

void PlayerInput::updateTrims()
{
    if ((heldTrims & kTrimKeys) != 0)
    {
        if ((heldTrims & kTrimPitchPlus) != 0)
        {
            trimPitch = wrap16(trimPitch + kTrimStep);
        }
        if ((heldTrims & kTrimPitchMinus) != 0)
        {
            trimPitch = wrap16(trimPitch - kTrimStep);
        }
        if ((heldTrims & kTrimRollPlus) != 0)
        {
            trimRoll = wrap16(trimRoll + kTrimStep);
        }
        if ((heldTrims & kTrimRollMinus) != 0)
        {
            trimRoll = wrap16(trimRoll - kTrimStep);
        }
        if ((heldTrims & kTrimRudderPlus) != 0)
        {
            trimRudder = wrap16(trimRudder + kTrimStep);
        }
        if ((heldTrims & kTrimRudderMinus) != 0)
        {
            trimRudder = wrap16(trimRudder - kTrimStep);
        }
        trimPitch = clampTrim(trimPitch);
        trimRoll = clampTrim(trimRoll);
        trimRudder = clampTrim(trimRudder);
    }
    readKeyboard();
    const uint16_t changed = static_cast<uint16_t>(buttons ^ buttonsCopied);
    if (changed != 0)
    {
        buttonsCopied = buttons;
        keys = static_cast<uint16_t>(keys & ~changed);
        keys = static_cast<uint16_t>(keys | (buttons & changed));
    }
}

void PlayerInput::readKeyboard()
{
    if ((heldControls & (kHeldUp | kHeldDown)) != 0)
    {
        trimPitch = 0;
        int16_t step = pitchStep;
        if ((heldControls & kHeldUp) != 0)
        {
            const int32_t moved = int32_t{step} + pitch;
            pitch = moved >= kFullDeflection ? kFullDeflection : static_cast<int16_t>(moved);
        }
        if ((heldControls & kHeldDown) != 0)
        {
            const int32_t moved = int32_t{pitch} - step;
            pitch = moved <= -kFullDeflection ? static_cast<int16_t>(-kFullDeflection) : static_cast<int16_t>(moved);
        }
        pitchGrowth = wrap16(pitchGrowth + 1);
        step = wrap16(step + pitchGrowth);
        pitchStep = step >= kMaxPitchStep ? kMaxPitchStep : step;
    }
    else
    {
        pitchStep = kReleasedPitchStep;
        pitchGrowth = 0;
    }
    if ((heldControls & (kHeldLeft | kHeldRight)) != 0)
    {
        roll = moveByKeys(roll, trimRoll, (heldControls & kHeldLeft) != 0, (heldControls & kHeldRight) != 0);
    }
    else if (roll != trimRoll)
    {
        roll = releaseTowardsTrim(roll, trimRoll);
    }
    rudderKeys();
    throttleKeys();
}

void PlayerInput::rudderKeys()
{
    if ((heldControls & (kHeldRudderLeft | kHeldRudderRight)) != 0)
    {
        rudder = moveByKeys(rudder, trimRudder, (heldControls & kHeldRudderLeft) != 0,
                            (heldControls & kHeldRudderRight) != 0);
    }
    else if (rudder != trimRudder)
    {
        rudder = releaseTowardsTrim(rudder, trimRudder);
    }
}

void PlayerInput::throttleKeys()
{
    if ((heldControls & kHeldThrottleUp) != 0)
    {
        const int32_t moved = int32_t{throttle} + kThrottleKeyStep;
        throttle = moved >= kFullDeflection ? kFullDeflection : static_cast<int16_t>(moved);
    }
    if ((heldControls & kHeldThrottleDown) != 0)
    {
        const int32_t moved = int32_t{throttle} - kThrottleKeyStep;
        throttle = moved <= 0 ? int16_t{0} : static_cast<int16_t>(moved);
    }
}

} // namespace reborn::sim
