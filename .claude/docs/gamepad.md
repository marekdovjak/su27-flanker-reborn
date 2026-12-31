# The flight by a gamepad

## Overview

The flight with a standard pad (Xbox, PlayStation, MFi), on every platform the window runs on. It reaches the game only
by its own ways: the sticks, the triggers and the shoulders as a joystick's readings, the buttons as the game's keys.
The simulation knows nothing of it, so a flight by a pad is recorded and replayed as any other.

On Windows, the Mac and Linux any of its controls can be given to another function; it then leaves this layout
(`controls.md`).

Built; tried by a script's pad, by SDL's virtual one on Windows and by two that Android's emulator has in its system
(an Xbox One's, a DualSense). No real pad has flown it yet: how a stick feels,
the paces of the throttle and the head and each system's button names wait for one.

## Scope

Owns: what each part of the pad does, its quiet middles, the throttle's stop by a trigger, the pad connected in the
flight, the script's pad. Does not own: the setting and the command line's options (`app.md`), the pad's state from the
system (`platform.md` "The gamepad"), the virtual joystick and the keys' times (`touch.md`), the joystick's way into the
simulation (`sim.md` "The joystick"), the keys' meaning (`sim.md` "The keys"), the outside view's look (`scene.md`).

## Key Files

- `src/scene/GamepadControls.h`, `src/scene/GamepadControls.cpp` — the pad's state made axes, keys and the camera's
  turn (`GamepadControls`); its axes as the keyboard's flying keys (`GamepadByKeys`). Portable.
- `src/scene/VirtualStick.h`, `src/scene/VirtualStick.cpp` — the virtual joystick, the touch controls' too.
- `src/app/FlightGamepad.h`, `src/app/FlightGamepad.cpp` — the pad in a window's flight, the script.
- `src/app/VirtualJoystick.h`, `src/app/VirtualJoystick.cpp` — the virtual joystick as the flight's: its readings under
  a real one's, the keyboard's keys that move it; shared with the touch controls.
- `tests/unit/scene/GamepadControlsTests.cpp`, `tests/gl/GamepadTests.cpp` — the tests.
- `tools/android/pad.py` — a pad in Android's emulator by a script of steps.

## The layout

The names are an Xbox pad's; another pad has the same places.

| Part | What it does |
|---|---|
| Left stick | pitch and roll; down is the stick pulled, the nose up |
| LB, RB | the rudder to the left, to the right, while held |
| RT, LT | the throttle faster, slower while held, by how deep; let go, it stays |
| Right stick | the head in the cockpit; in an outside view the camera |
| Right stick's press | the head forward, the camera back in its place |
| A | fire, while held |
| B | decoys |
| X | lock |
| Y | the next weapon |
| Left stick's press | the gun |
| Up | the next fighting mode, round from the last to the first |
| Down | the navigation |
| Left | the target: the next contact |
| Right | the sensor on and off: the EOS in the close combat and the helmet's mode, the radar in the others |
| Back / View | the outside view, and from any view the cockpit |
| Start / Menu | the pause's menu: the settings, the flight's end (`menu.md` "The pause's menu"); again: back to the flight |

The gear, the flaps, the brakes, the autopilot, the ejection and the rest have no button here: the keyboard's, the touch
controls', or an assigned one (`controls.md`). A track played (`--play`) takes the right stick, Back and Start.

While a page is open over the flight (`menu.md` "The settings in a flight") the pad is the page's and to the flight lies
untouched (`FlightGamepad::setAside`); a button still held at its closing does nothing until it is let go.

**The sticks.** A part about each axis's middle gives nothing, and the whole comes a little before the stick's end. A
stick's way is a circle, made a square, so a corner gives both axes whole. No curve is laid over them: the
simulation's joystick already takes the square of the deflection (`sim.md` "The joystick"), which is gentle about the
middle; a second one would leave the middle dead.

**The throttle's stop.** The throttle halts at the military power. A trigger pulled deep and held against the stop for
a moment passes it to the afterburner; one pulled lightly never does. Back down nothing stops it.

**The head** turns by the numpad's steps, one at once and then at a pace by how far the stick is. An outside view whose
look the mouse turns (`scene.md` "The outside view by the mouse and touch") is turned smoothly by the stick through the
same look; with that setting off, by the numpad's steps. In both the picture moves the way the stick is pushed.

## How it flies

| The flight begins with | What the pad moves |
|---|---|
| the touch controls on | their virtual joystick; the pad in use hides them (`touch.md`) |
| a pad, no joystick | a virtual joystick of its own, chosen as the flight's; the keyboard's flying keys move it too |
| a real joystick | whichever of the two a hand moved last flies; the readings go through the joystick's calibration |
| none of them | the keyboard's flying keys (`GamepadByKeys`) |

The controls' reader, the joystick's or the keyboard's, is chosen at the flight's load and stays (`sim.md` "The pilot's
controls"). So a pad connected later in a flight that the keyboard reads presses the keyboard's keys: the pitch and the
throttle follow the stick and the lever by presses as long as needed; the roll and the rudder are held to a side or not
at all, so they are coarse. While the pad rests it gives no key. The next flight has the pad from its start.

Taken away, its stick goes to the middle, its buttons are let go and the throttle stays; back again, it flies on.
The setting `joystick` = `off` turns the pad off too; `game` counts as `on` for it.

With no pad nothing of this is in the flight: the pictures and the traces are the same byte for byte.

## A script's pad

`--gamepad-script <entry>[,<entry>...]`: the pad's state by picture, each entry for two pictures or for `+<pictures>`:
`<button>@<picture>` (`a`, `b`, `x`, `y`, `lb`, `rb`, `ls`, `rs`, `up`, `down`, `left`, `right`, `back`, `start`),
`stick@<picture>=<x>/<y>` and `look@<picture>=<x>/<y>` (-100 to 100, right and down positive), `lt@<picture>=<percent>`,
`rt@<picture>=<percent>`, `away@<picture>` (not connected; without it the pad is there from the start). The flight's
end logs the keys given.

## The tests

- `reborn_unit_tests`, "gamepad ...": the quiet middle, the deflection the simulation makes, the corners, the throttle
  and its stop, every button's key, the head and the camera, a pad taken away, and the keyboard's keys against the
  simulation's own keyboard. Every platform.
- `reborn_gl_tests`, "gamepad: ...": the platform's pad and joystick by SDL's virtual devices.
- `app-window-gamepad`: `T_FTOFF.MIS` taken off by a script's pad, every part of it used, taken away and back;
  `app-window-gamepad-later`: a pad connected in a flight of the keyboard;
  `app-window-independence-gamepad`, `app-window-independence-gamepad-touch`: over `T_FREEF.MIS`, alone and with the
  touch controls on. Each trace replayed headless the same.
- `tools/android/app.sh check-gamepad`: the first of these flights in Android's emulator, then `T_FREEF.MIS` by an Xbox
  One's pad and a DualSense that the system itself has (`tools/android/pad.py`), so through Android's own layouts of the
  pads and SDL's (`build.md` "The application on Android").
