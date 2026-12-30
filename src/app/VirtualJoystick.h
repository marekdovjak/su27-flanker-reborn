// scene's virtual stick (.claude/docs/touch.md "The virtual joystick") as the flight's joystick: its device and
// readings, a real joystick's over them, the keyboard's keys that move it. Shared by the touch controls (FlightTouch)
// and the gamepad (FlightGamepad).
#pragma once

#include "scene/VirtualStick.h"
#include "sim/Joystick.h"

#include <cstdint>

namespace reborn::app
{

// The virtual joystick has all its axes.
sim::JoystickDevice virtualJoystick();
// Its readings under a real one's: an axis that one has is its own (the stick's two together), and so are the buttons.
sim::JoystickReading virtualReading(const scene::VirtualStick& stick, const sim::JoystickReading* real,
                                    const sim::JoystickDevice& realHas);
// A key of the keyboard (its place as NumpadByAlt gives it): true when it moves an axis of the virtual joystick and the
// game gets none of it.
bool virtualJoystickKey(scene::VirtualStick& stick, uint16_t place, bool pressed, bool ctrl);

} // namespace reborn::app
