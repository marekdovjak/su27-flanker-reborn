# The controls assigned by the player

## Overview

On Windows, the Mac and Linux every function of a flight can be given to a key, a button of a joystick or a gamepad, a side of
a hat, or an axis, in SETTINGS, CONTROLS. An axis has its dead zone, curve, range, output and reverse, and the
original's square can be taken off it. Any number of
joysticks (up to eight devices) fly together. Built 2026-12-30; tried with a T.16000M and by scripts' devices.

The assignments lie before the game: what the player presses is made the function's own key of the original, or the
joystick's reading. The simulation, the traces and the tracks know nothing of them, but for the square ("The square").
With nothing assigned every key passes as it is.

Touch devices have no table: their page CONTROLS has its few rows (`menu.md` "The settings"), and `controls.ini` is read
there too, but made by nobody. Symbian has neither the page nor the file.

## Scope

Owns: the list of functions, the assignments and their file, the tuning of an axis, how keys and devices are made the
game's, the table on the page CONTROLS, the script's joystick. Does not own: the devices' states from the system
(`platform.md` "Every device"), what each key of the original does (`sim.md` "The keys"), the reader of the joystick in
the simulation and its calibration (`sim.md` "The joystick"), a gamepad's own layout (`gamepad.md`), the settings
`joystick`, `gamepad`, `joystick-axes`, `joystick-invert` (`app.md`), the elements (`ui.md`).

## Key Files

- `src/data/Controls.h`, `src/data/Controls.cpp` — the functions, the keys' names, the devices' controls, an axis's
  tuning, the assignments, the file's text read and written. Portable.
- `src/app/ControlKeys.h`, `src/app/ControlKeys.cpp` — a key or a function made the game's keys.
- `src/app/FlightControls.h`, `src/app/FlightControls.cpp` — the devices in a flight; the script's joystick.
- `src/app/ControlsFile.h`, `src/app/ControlsFile.cpp` — `controls.ini` in the user's folder; the platform's devices as
  `data` knows them.
- `src/menu/ControlsPage.h`, `src/menu/ControlsPage.cpp` — the table and its panels. Portable.
- `tests/unit/data/ControlsTests.cpp`, `tests/unit/app/FlightControlsTests.cpp`,
  `tests/unit/menu/ControlsPageTests.cpp` — the tests.

## The functions

`data::controlFunctions()`: 93 in seven groups. The four axes come first (roll, pitch, rudder, throttle). Each other one
has the original's key it gives (or this program's own: the picture, the graphics, the report), and the keys it has at
the start, up to three. The trims are held with Ctrl; the views' and the cursor's go on while they are held.

A key is its place on the keyboard, the PC's scan code. The page shows what the player's own layout writes there.

## Before the game

`ControlKeys`, before everything else in the window that looks at keys (F12, the page of the graphics, the numpad by
Alt, the pause's menu's Escape):

- A chord (a key with Ctrl, Shift or Alt) is looked up as it is; with Shift and nothing of its own, as the key alone.
- A chord that is the usual one of the function that has it, or that nobody ever had, passes untouched.
- A usual chord taken from its function does nothing.
- Any other gives the function's own key; Ctrl, Shift and Alt are let go or pressed round it as that key needs, and put
  back. A function given with Ctrl is pressed and let go at once. A trim held keeps its Ctrl, and other keys pressed
  or let go meanwhile are given without it: under Ctrl the game takes a key let go for a command and what its press
  began (the trigger, a stick's key, the wheel brakes) would go on. A function's own key is let go as it was pressed,
  without Ctrl and Alt, also under the player's own Ctrl; a key that passes keeps the player's own Ctrl, as the
  original's keyboard has it.
- After a right Shift let go so, a key nobody has is let go: the original swallows the next release then.
- A function held by two things is let go with the last one. The window left: nothing is held; what a device's
  button or hat held is let go in the game then (`FlightControls::letGo`: the system tells of the keyboard's keys let
  go, not of a device's) and does nothing until it is pressed anew.

While a page is open over the flight the keys are the page's as they are, but for the one that opens and closes
GRAPHICS (unless the page itself uses it) and Ctrl+Q, while that still ends the flight.

## The devices in a flight

`FlightControls`, at every refresh:

- A device is known by its maker's and product's numbers, which of several alike it is, and whether it is a gamepad.
- One the player assigned has his profile. Else the first joystick has the usual one when no other device flies: its
  axes by `joystick-axes` and `joystick-invert`, the buttons 1 to 4 as the original's (the trigger, the next weapon, the
  gun, the air brake), the hat looks round. A T.16000M has its twist as the rudder and its slider as the throttle.
- A button, a hat's side, or an axis past three fifths of its way to one end presses its function. Held, the functions
  that go on are given again as by the keyboard's repeat. What was held before the flight, or while a page was open,
  does nothing until it is pressed anew.
- The four axes are put together from all devices; of two for the same one the last moved by a hand counts. A stick
  makes a joystick for the simulation; pedals or a lever alone lie over the virtual joystick (`gamepad.md`), which the
  keyboard's keys move.
- A control of a gamepad that is assigned leaves the pad's own layout; the others keep it. Its stick assigned (to
  tune or reverse it) makes no joystick for the simulation (`FlightControls::stick`): it lies over the pad's own
  virtual joystick, whose triggers, shoulders and keys go on moving the throttle and the rudder. Beside a real
  joystick, what the pad has assigned stays the flight's also while the pad's own layout flies in the joystick's place
  (`padDevice`).
- A joystick without a rudder or a throttle leaves that one to the keyboard's keys (`sim.md` "The joystick": the
  program's calibration reads only the axes the device has). An axis the player set to NOTHING counts as lacking.
- A device taken away lets go what it held; back again, it goes on.
- The axes are where the device stands from the flight's first step, also one nobody touched yet (`platform.md` "The
  axes before the device's first report"): the throttle is the lever's, the stick's centre where the stick stands.
- With `joystick` = `game` and `su27.ini` without a joystick only gamepads are read.

**An axis's tuning** (`tunedReading`): the dead zone about the middle (the throttle's at idle), the curve (a part of the
cube mixed in; below zero the other way), the range (the part of the way that gives the whole), the output (what the end
gives), the reverse. Untuned it is the device's reading exactly.

### The square

The original squares the deflection of the stick and the rudder after all that (`sim.md` "The joystick"): half the way
gives a quarter, so an axis is gentle about its middle without a curve, and no curve makes it straight (-50 comes
nearest). `linear` (the page's "Squared, as the original does" off) takes the square off one axis. The throttle has none.

- It is the simulation that leaves it out, by a bit an axis with each reading (`JoystickReading::linear`,
  `FlightControls::readAxes`); a root taken before the game would make the centre, read where the stick stands at the
  start, wrong. So it holds at once when changed over a flight.
- `linear` is off unless the player chose it. The trace has it as `joy.linear` (`trace.md`), only when an axis
  has it; a track records the deflections themselves and needs nothing.
- The virtual joystick's own axes (touch, a gamepad's layout) are always squared.

## The file

`controls.ini` in the user's folder, made with the first change. `[keyboard]` has only the functions whose keys differ
from the usual ones (`gear = N, Ctrl+G`, or `none`); each device the player changed has a section with all it does:

```
[joystick 044f:b10a Thrustmaster T.16000M]
roll = axis1 dead-zone 5 curve 30
pitch = axis2 linear
fire = button1
look-up = hat1-up
throttle = axis4 reverse
```

A second device of the same kind has `#2` after its numbers. An axis as a button: `axis3+`, `axis3-`. What does not read
is logged with its line and left out. The settings of `reborn.ini` stay as they are.

## The page

Eight parts on top: the seven groups and the options (`gamepad`, `joystick`, `outside-mouse`). A row: the function, its
keys, its controls; an axis has a bar with what the flight has of it now, the square too (the throttle's idle
at the left, full at the right, though the flight reads it the other way round), and TUNE. A cell whose control is held is lit.
Several devices go by their numbers in the line under the table, one gamepad is "Pad"; what only the pad's own layout
does is dimmed.

- A cell pressed opens a panel that waits for a key, or for a control of any device: the first button or hat pressed, an
  axis moved about a third of its whole way. It takes the place of what the function has, or comes beside it by the
  switch. NOTHING, THE USUAL, CANCEL (Escape: so Escape itself is given back only by THE USUAL).
- What was taken from another function is said under the table; nothing is asked.
- TUNE: four sliders, the reverse, the square (not for the throttle), the curve with a point where the axis is now. The
  curve is what the simulation has in the end (`data::flownPlace`: the tuning and the square, by the calibration this
  program makes). NO TUNING puts back all of it.
- A change of one joystick writes every joystick connected, so that each keeps what it does.
- BACK TO THE DEFAULTS puts back everything, the keys and the devices.

The application gives the page the devices only while it is shown, and the keyboard's letters each time it is opened. A
gamepad does not move about the page while a control is waited for. Each change is written at once.

A menu's script has `device <entries>` (a script's joystick in place of the real ones, moved as they say, all at the
picture 0), and `key <name>` gives the key a panel waits for.

## Over a flight

CONTROLS is in the pause's menu too (`menu.md` "The pause's menu"), on Windows, the Mac and Linux: the same table and panels,
in a page of their own width (`SettingsPages::overControls`), whose least size is the menu's, not the narrow pages'.

- **A panel that asks has everything**: while it waits for a key, all of them but Ctrl, Shift and Alt first are the
  answer, Escape leaves it, and U, F12, PrtScn and Ctrl+Q do nothing else; while it waits for a control, the pad's Start is one.
  With a panel open neither U nor Start closes the page.
- **A change holds at once** and is written at once. A function held by a device is let go (`FlightControls::changed`)
  and a button still held does nothing until it is pressed anew; a key held lets go of what it began.
- **The axes are the page's meanwhile** (`setAside`): where the flight goes on behind it (a network game), the stick and
  the rudder read their middle, the throttle its last place. So reads an axis taken from its device, too.
- **An axis the flight's joystick was not loaded with** (no joystick at the start, a throttle without one) flies from the next flight on; its
  row says so. The simulation's joystick is settled at the load, for the trace and the track.
- The options: the outside view by the mouse at once, the gamepad and the joystick from the next flight on.
- The menu reads the file again after a flight.

A `--graphics-script` has the menu's `device` and `key` too; its `device` is for the page alone.

## A script's joystick

`--device-script <entry>[,<entry>...]` (a flight in the window, for the tests): a joystick with four axes, sixteen
buttons and a hat; each entry for two pictures or `+<pictures>`: `button1@<picture>`, `hat1-up@<picture>`,
`axis1@<picture>=<percent>` (-100 to 100). Its section in `controls.ini`: `[joystick 0000:0000]`.

## The tests

- `reborn_unit_tests`: "controls: ..." (the table, the names, the tuning, the file), "control keys: ..." (every key and
  every key with each modifier passes when nothing is assigned), "flight controls: ...", "controls page: ...".
- `app-window-controls`: `T_FREEF.MIS` by assigned keys and the script's joystick, replayed headless the same.
- `app-window-menu`: a change on the menu's page written.
- `app-window-graphics-controls`: the table by the pause's menu, U, F12 and Escape given to a panel, a button of the script's
  joystick; written, there again at the next opening, the flight, its trace and its track the same as without it.
