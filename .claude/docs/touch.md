# The flight by fingers

## Overview

The controls drawn over the picture for a device without a keyboard, the iPad first and the iPhone after it: a stick
that appears under the right thumb, a throttle, a rudder, the weapons' and the systems' buttons, the master modes, the
views and a menu. They reach the game only by its own ways: the stick, the throttle and the rudder as a joystick's
readings, every button as the game's key. The simulation knows nothing of them, so a flight by fingers is recorded and
replayed as any other. On every platform with `--touch on` (the mouse's left button is a finger too).

Built for tablets and phones; flown by hand on an iPad, otherwise tried by scripted fingers on Windows and in the
simulators. Turning the device as the stick is not built: `FlightTouch::reading` is where its axes would come in.

## Scope

Owns: the controls' layout, what each finger does, the keys and the readings they give and when, their picture, the
script's fingers. Does not own: the setting and the command line's options (`app.md`), the joystick's way into the
simulation (`sim.md` "The joystick"), the keys' meaning (`sim.md` "The keys"), the outside view's and the map's fingers
(`scene.md`), the window's scale and safe edges and the platform's fingers (`platform.md`), the GL layer (`render-gl.md`).

## Key Files

- `src/scene/TouchControls.h`, `src/scene/TouchControls.cpp` — the controls: which finger holds what, the lists, the
  actions (`TouchControls`), the keys' times (`TouchKeys`). Portable, without GL.
- `src/scene/VirtualStick.h`, `src/scene/VirtualStick.cpp` — the virtual joystick's axes, the throttle's stop, its
  readings; the gamepad's too (`gamepad.md`).
- `src/scene/TouchLayout.cpp` — where each control lies (`TouchLayout`).
- `src/scene/TouchPicture.cpp` — the shapes drawn, back to front, and the labels' words.
- `src/scene/TouchShapes.h` — boxes and words made into the painter's shapes (the notices over a flight too,
  `network.md` "Who is there", `app.md` "A flight that comes later").
- `src/scene/TouchLettering.h`, `src/scene/TouchLettering.cpp` — the labels' own lettering.
- `src/render/touch/` — the painter: the shapes drawn by GL over the picture; over classic flat on Symbian the player's own
  `tools/symbian/player/TouchLayer.cpp`, by the processor (`player.md`).
- `src/app/FlightTouch.h`, `src/app/FlightTouch.cpp` — the controls in a window's flight: the window's area, the
  flight's state, the keyboard and a real joystick beside them, the script; `src/app/VirtualJoystick.h`,
  `src/app/VirtualJoystick.cpp` — its readings, the keyboard's keys that move it (shared with `gamepad.md`).
- `tests/unit/scene/TouchControlsTests.cpp`, `tests/gl/TouchPainterTests.cpp` — the tests.

## When they are there

The setting `touch` and `--touch` (`app.md`): `auto` where the platform's own device is flown by touch
(`platform::touchDevice`), `on` everywhere, `off` nowhere. A scripted flight, a hidden window and `--video` have them
only with the command line's `--touch on`. With them off nothing of them is made: the picture and the trace are the
same byte for byte.

Another device in use hides them, all but the menu's button: a keyboard at its first key, a joystick or a gamepad when
one of its axes moves by a hand's measure or a button is pressed. A finger put anywhere but on the menu brings them
back. A real joystick wins: the stick is its own, and the throttle and the rudder when it has them; the axes it lacks
stay the touch controls'.

The setting `joystick` = `game` counts as `on` then: the virtual joystick has to be read whatever `su27.ini` says.

A track played (`--play`, a recording from the menu) has only the view's button, the pause and the menu without the aircraft's entries.

## The layout

Everything is measured in points (a finger's size is the same on every display): the window's pixels by the display's
scale, within the safe edges the system keeps. A window whose shorter side has fewer than 600 points has the phone's
layout, any other the tablet's; a window smaller than the layout was drawn for gets everything smaller by one factor,
and so does one whose edges at the top and the bottom leave too little for the left side's column (the menu, the
systems, the throttle). The log names the layout, the points, the unit and the edges at the flight's start and when
they change.
A hidden window (the tests') has one pixel a point, so a script finds the same layout on every machine.

| Part | Tablet | Phone |
|---|---|---|
| Top row | the menu, the six master modes, the view, the pause | the menu, one button that opens the master modes, the view, the pause |
| Right hand | the stick alone | the same, smaller |
| Left hand | the throttle, FIRE, GUN, WPN (the next weapon), DECOY, LOCK, TARGET, the rudder | the same, smaller |
| The systems, over the throttle | a block of GEAR, AIR BRAKE, FLAPS, WHEELS (held), RADAR, EOS and AUTOPILOT, which HIDE makes one button | GEAR, FLAPS and AIR BRAKE; the others in the menu, its second column |

**The right thumb is never free while the aircraft is flown**, a take-off and a turn away from a missile included, so
nothing the pilot needs then lies on the right: only the view and the pause are there. What is needed the soonest lies
the nearest to the left thumb (the gear and the air brake are the block's lowest row).

RADAR, EOS and TARGET are there because LOCK alone locks nothing: a master mode begins with its sensor silent, the
radar is switched on by its own key and the contact chosen by another (`avionics.md`).

**The master modes over the HUD**: a tap on the HUD's glass opens the six of them as large buttons over it, the one in
force green; a tap on one chooses it, a touch beside them closes them. Only with the HUD in its place (the pilot looks
ahead, `TouchFlight::hudAhead` from the 2D list's `HudRecord`): with the head turned the same tap is the first of the two
that bring it forward. While they are open the tablet's top row has none of them. The phone's button opens the same.

**The small phone's layout** (`TouchArea::pocket`, which only the Symbian player sets: `player.md` "Flying"): 640 x 360
on four inches with the 4:3 picture in the middle, so the controls are fewer and larger and those not held in the fight
lie in the black bars of 80 pixels beside it. The left bar: the menu, GEAR, GUN, the throttle; the right one: the view,
the pause, the master modes' button; the left hand over the picture: FIRE, WPN, DECOY, LOCK, TARGET, the rudder; the
right hand: the stick alone. On the E6 (640 x 480, no bars) the same columns lie over the picture and what is at the bottom
stays at the bottom. The menu holds the rest in three columns (END FLIGHT, SOUND, TIME, JAMMER, EJECT; FLAPS, AIR
BRAKE, WHEELS; AUTOPILOT, RADAR, EOS) and neither PICTURE nor GRAPHICS, which that player has not.
`TouchLayout::firstInMenu` says from which of the systems on a phone's layout has them in its menu.

## What the fingers do

| Finger | What happens |
|---|---|
| On the stick's ring, or just beside it | the stick stands in its place: the finger's way from the ring's middle is the deflection, from the moment it is put; let go, the stick is in its middle again. The whole deflection is at the ring itself (`TouchLayout::stickWay`), so the knob's middle stays in the ring and the knob goes half over it; on the small phone, whose ring lies at the screen's edge, at 0.68 of its radius. The deflection grows with the way evenly, past a quiet 5 % in the middle; the game then squares it, as it does a real joystick's (`sim.md` "The joystick"), so the last tenth of the way gives a fifth of the whole. Across and along are cut apart, so a corner gives both whole; down is the stick pulled, the nose up |
| On the throttle | the lever moves with the finger, wherever the finger was put, and stays where it is left. Below the stop the throttle goes from none to the military power; a finger has to push on past it to reach the afterburner; back down nothing stops it. The lever starts where the game puts the throttle: military in the air, idle on the ground |
| On the rudder | aside from where it was put; back in the middle when let go |
| On FIRE, WPN, LOCK, TARGET, WHEELS | the key is held as long as the finger is down, wherever it slides |
| On any other button | the key when the finger is let go on it; slid away, nothing |
| On the view's button | a tap: the cockpit, or from it the outside view; held: the list of the views, the map and the clock, chosen by sliding onto one or by a tap |
| In the upper half of the cockpit's view, on no button | dragged, the head turns by the numpad's steps, the picture going with the finger; two quick taps bring it forward (numpad 5); with the pilot looking ahead already, a tap on the HUD opens the master modes over it |
| In an outside view or on the map, on nothing of the controls | the view's own, one finger's drag and two fingers' pinch, close beside the stick too and wherever they slide after (`scene.md` "The outside view by the mouse and touch", "The map and the clock"). Over the map and the clock only the top row is shown |

**The pause's button**, as a keyboard's Escape and a pad's Start, opens the pause's menu (`menu.md`) in the controls'
place: RESUME, the settings, END FLIGHT. A flight paused by a keyboard's S goes on by the same button. The small phone
has no such menu: its button gives the game's own pause.

Android's "back" opens the menu and closes whichever list is open; it never ends the flight. The menu: END FLIGHT, PICTURE (F12's next), GRAPHICS (the page of the graphics
over the picture in the controls' place, `menu.md` "The settings in a flight"; the menu closes), SOUND, TIME (faster up to 8 times, then the usual speed), JAMMER, EJECT
(held two seconds; its bar fills). An open list lies on a panel, over whatever controls are under it: a touch between
its buttons does nothing, one beside it closes it. A button whose switch is on is green. From a faster time the small phone's pause gives its key
twice, since the key first brings the usual speed back.

**The radar's cursor** has no finger. The game's cursor keys move it by one coarse step and turn the cockpit's view by
one step at the same time (`scene.md` "The views"), so a cross dragged on the radar's screen would pull the screen away
from under the finger.

## The keys and their times

A button gives the keys of `sim.md` "The keys", through the window's key way (`sim::WindowKeys`) and past its rule of
the Alts. Most act when the key handler meets them; the pilot's buttons (fire, lock, target, next weapon) and the wheel
brakes count only when they are held as a step runs. A tap can be shorter than a step, so `TouchKeys` lets go of
those only after a step ran since the press (the lock's after enough of them: the radar's search takes a lock only
at every 16th step), and a second press of the same key waits for that. While the time stands
(the pause) it does not wait: a shot tapped in the pause is not kept for later.

## The virtual joystick

`FlightSetup::windowJoystick` with all its axes and the readings of `VirtualStick::reading` before each frame: the
way of a real joystick (`app.md` "The joystick"), so its readings are in the trace's controls and a replay
(`--controls-from`) is the same flight. A joystick in the original takes the flight's keys away (`sim.md` "The
pilot's controls"), so a keyboard used beside the touch controls would not fly: its arrows, Z and X, the numpad's + and
- and Page Up and Page Down (and what stands for them, `app.md` "Without a numpad") move the virtual joystick's axes
instead. With Ctrl the arrows are the trims, the game's own. The keyboard's other keys go to the game as ever.

## The picture

Drawn over the finished picture of any renderer, at the window's resolution, after the report key's picture is read
back (a report shows the game's picture alone). `TouchControls::shapes` gives boxes with rounded corners, circles and
strokes with a fill and a border; the painter's shader finds each pixel's distance to the edge, whose fraction is the
pixel's share: smooth edges without multisampling and without a texture, in OpenGL ES 2.0 and GL 3.3. The painter leaves
blending and the attribute arrays off, as the renderers do.

The shapes go in a few draws of so many each, in their order. Each draw's shapes stay in a buffer of its own and are sent again
only when one of them or the area is another (`TouchPainter::Kept`): most of the controls stand still from picture to
picture, and a small chip's driver waits at every sending (`player.md` "What the E7's and the X7's driver wants").

### The labels

Capitals, digits and signs (those of a callsign among them) as strokes, drawn for this project: sharp at any size, and nothing of the game's fonts
is needed.

## A script's fingers

`--mouse touch@<picture>=<control>[/<dx>/<dy>][+<pictures>]` puts a finger at a control's middle before that picture,
moves it by so many layout units (points, in a window large enough) before the next one and lets it go so many pictures
after it was put (2 without it). The names: `throttle`, `rudder`, `stick`, `fire`, `gun`, `weapon`, `lock`, `target`,
`decoys`, `menu`, `modes`, `navigation`, `longrange`, `closecombat`, `ground`, `boresight`, `helmet`, `view`, `pause`,
`systems`, `gear`, `flaps`, `airbrake`, `wheelbrakes`, `autopilot`, `radar`, `eos`, `hidesystems`, `endflight`,
`picture`, `graphics`, `sound`, `time`, `jammer`, `eject`, `view-cockpit`, `view-outside`, `view-tower`, `view-ground`,
`view-weapon`, `view-chase`, `view-chaseweapon`, `view-ships`, `view-map`, `view-clock`, `head` (on the HUD, looking
ahead). A control not shown then is logged and gets no finger. The flight's end logs the fingers taken and the keys
given. `--capture` with the controls on writes the window's whole picture with them, in every mode.

## The tests

- `reborn_unit_tests`, "touch ...": the layout on thirteen windows, the small phone's and Android's tablets and phones
  with their edges among them (inside the safe edges, nothing over anything, a finger's
  size, no button at the right hand's side), every finger's effect, the throttle by the default calibration, the keys'
  times, the lettering. Every platform.
- `reborn_gl_tests`, "touch painter ...": the shapes' places, colours and areas, in GL 3.3 and OpenGL ES 2.0, and the
  frame presenter's picture the same after them.
- `tools/android/app.sh check-touch`: that flight in Android's emulator, on its own layout (`build.md` "The application
  on Android"). Verified 2026-12-26 on the virtual tablet (1280 x 800 points) and the virtual phone (914 x 411): the
  trace replayed headless on Windows the same at every one of its 909 steps.
- `app-window-touch`: `T_FTOFF.MIS` taken off by fingers (the throttle past its stop, the stick pulled, the gear, the
  views, the picture's modes), the trace replayed headless the same; `app-window-independence-touch`: the same over
  `T_FREEF.MIS`. `app-window-graphics-touch`: GRAPHICS of the menu (`menu.md` "The settings in a flight").
