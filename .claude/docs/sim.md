# sim

## Overview

The simulation: the world of one flight and its 1/16 s step, the same as the original's step by step
(`architecture.md` "The simulation and the picture"). State (M3 step 4): the object list in the original's order with
its ids and messages, the events by their time, the clock, the step loop of both modes of time with the 128 Hz split as
an input; a mission or track loaded into it (the head applied, the flight groups as events, the failures, the weather
and the clouds' generator); the player's aircraft made by its flight group and placed on the runway or in the air, not
flying by its flight model (M3 step 7, `flight-model.md`); a track's step records played at their clock (M3 step 5): the keys through the key handler (the
modifiers, the game's commands, the cockpit's keys, the aircraft's commands), the controls and the look angles each
step, the flight ended at the track's end or by its own quit; without a track the pilot's controls read each step from
the keys (the keyboard's); the state trace written after every step; a flight run headless, the same in every program
(M3 step 11: `reborn`, `reborn-headless`, the Symbian program). Not yet: the time loop from the clock (M3 step
10), the AI aircraft and the ground units (M6), the weapons and the avionics (M6c), the keys' effects on those.

## Scope

Owns: `src/sim/` (the ground's heights: `map.md`), what the simulation does with the game's data and a mission, the
order of a step, which fields of the trace the simulation writes. Does not own: the files' formats (`mission.md`,
`data.md`, `lbb.md`, `map.md`), the trace's format and `trace-diff` (`trace.md`), the reference flights and the gate
(`verification.md`), the command line that runs a flight (`app.md`), the fixed-point math (`core.md`).

## Key Files

- `src/sim/SimObject.h` — an object of the world: its id, side, kind, flags, health, pose, velocities and its steps.
- `src/sim/ObjectList.h`, `src/sim/ObjectList.cpp` — the object list, the still objects, the table of ids, the
  messages.
- `src/sim/Events.h`, `src/sim/Events.cpp` — the events by their time.
- `src/sim/GameData.h`, `src/sim/GameData.cpp` — the game's data a flight needs, loaded once.
- `src/sim/Airfields.h`, `src/sim/Airfields.cpp` — the airfields, the nearest one, the runway claimed, a group placed.
- `src/sim/Stations.h`, `src/sim/Stations.cpp` — an aircraft's stations loaded from its group's extra values.
- `src/sim/FlightGroup.h`, `src/sim/FlightGroup.cpp` — a flight group read and its spawn; the failure event.
- `src/sim/PlayerAircraft.h`, `src/sim/PlayerAircraft.cpp` — the player's aircraft placed, its pose, its switches and
  their moves and effects; its flight model's step, regimes and moves are `flight-model.md`'s.
- `src/sim/PlayerCommand.cpp` — the aircraft's commands from the keys, the ejection.
- `src/sim/Input.h`, `src/sim/Input.cpp` — the pilot's controls as given: the stick, pedals, throttle, trims, buttons,
  the keys held, the keyboard's controls each step.
- `src/sim/Keys.h`, `src/sim/Keys.cpp` — the key codes and the key handler, the key state beside the controls.
- `src/sim/TrackPlayer.h`, `src/sim/TrackPlayer.cpp` — a track's step records played at their clock, its end.
- `src/sim/World.h`, `src/sim/World.cpp` — the world: the mission loaded, the frame's start, the step.
- `src/sim/TraceRecorder.h`, `src/sim/TraceRecorder.cpp` — the state trace written from the world.
- `src/sim/HeadlessFlight.h`, `src/sim/HeadlessFlight.cpp` — a flight run headless, the same in every program; the
  headless command line ("A flight run headless").
- `tools/headless/` — `reborn-headless`, the headless simulation as a desktop program of its own.
- `tools/symbian/headless/` — the same on Symbian, and its flights run in EKA2L1 and on the phones.
- `src/sim/CMakeLists.txt` — the target (`build.md`).
- `tests/unit/sim/WorldTests.cpp`, `tests/unit/sim/WorldGameTests.cpp` — the world without the game (every platform)
  and with it ("Tests").
- `tests/unit/sim/KeysTests.cpp` — the keys, the controls, the switches' moves and a track played, without the game
  (every platform).
- `tests/tracks/` — the step each reference flight agrees to (`verification.md` "The simulation's gate").

## The game's data

`loadGameData` reads, once before any flight: `FSIM.LBB`'s trigonometric and simulation tables (`data.md` "FSIM.LBB as
data"), the libraries `MAP.LBB`, `MAP0.LBB`, `FS.LBB` and `SHPLIB.LBB` (a missing one finds nothing; `SHPLIB.LBB`
must open), and the object kinds of `shplib.bin`, each model found as the original's loader finds it with `SHPLIB.LBB`
in the map's slot and `FS.LBB` in the second (`data.md` "The object kinds"). The caller gives the files' bytes
(`GameFiles`) and keeps them while the data are used.

## Objects

Every object has (**read**): an id (16 bits; the top 4 the computer's in a network game), a side (0..4), a kind (its
low 9 bits index the kinds), flags, health, the pose (1.14 axes and a 32-bit position) and its fine form (`<< 3`), a
velocity (16-bit, 1/8 unit per 128 Hz step) and a speed. The flags this code names:

| Flag | Meaning |
|---|---|
| `0x8` | a mission's target |
| `0x100` | a weapon |
| `0x800` | a ground object, kept in its map cell |
| `0x1000` | it moves |
| `0x2000` | it takes the 1/16 s step |
| `0x4000` | it takes the 128 Hz step (`FM15`), the older step below `FM15` |
| `0x8000` | in the world |
| `0x10000` | an aircraft |
| `0x20000` | the player's aircraft (set in files above `FM12`) |
| `0x80000` | another computer's |
| `0x200000` | removing it does nothing |

Bits 0..10 come from the kind (`data.md` "The object kinds"); bits 11..15 of a kind's flags are left out.

## The object list

**Read**, and **verified** 2026-12-19 for the player's id and place in the list against the four reference flights.

- **Adding**: the object is marked in the world (`0x8000`); an object that steps, takes the 128 Hz step or is
  another computer's goes to the head of the object list, any other to the head of the list of still objects. Its id
  is the last id plus the step (1 alone), its low 12 bits, with the computer's top 4 bits (0 alone): the first object
  of a flight is 1, and ids wrap after `0xFFF` to 0. It goes to the head of its bucket of 256: `((id >> 8) + id) & 0xFF`,
  the shift arithmetic on 16 bits. (A ground object's map cell and a target's debriefing event: **planned** with the
  ground objects and the debriefing.)
- **Removing** (not for flag `0x200000`): health 0, flags `0x8000` and `0xFF` cleared, out of both lists and its
  bucket, id 0. Its link to the next object stays, so a walk of the list that removes it goes on.
- **Finding** an id: its bucket's chain, the newest first.
- **Messages** (from, to, kind, argument) wait on a stack and are delivered at the step's end, the last sent first; to
  `0xFFFF` every object of the list, else the object of the id if there is one. This code keeps at most 512 a step and
  counts any more as lost (the original has no limit; no flight is known to send that many).

## The events

The mission's events wait in one list sorted by when each is due (**read**). Scheduling with a delay sets `due` =
clock + delay and walks past every event whose time from now (`due - clock`, unsigned) is less than the delay, so a new
event goes before those due at its own time and a delay "below 0" (wrapped) comes last. Each step, while the first is
due (`due <= clock`, unsigned) it is taken off and run; its result is the delay it runs again after, 0 when it is done.
Something of the mission is still to come while a flight group (1), an aircraft's destruction (`0x1B`) or a destruction
(`0x1C`) waits.

## The clock

`clock` is the simulation's clock in 1/16 s steps (the mission's time of day). The head's clock is set through the
original's time (**read**, **verified** 2026-12-19 on `AIR1`): milliseconds = clock × 1000 / 16, back to steps as
(ms / 125) × 2, so it starts at an even step (a whole 1/8 s). A trace's step 0 holds the clock after the first step.

## The step

**Read**, and the order **verified** 2026-12-19 as far as the references show it (the player's place and the clock).
A frame (the main loop once a picture; headless a frame a step): with no object left the clock jumps to the step
before the mission's next event, or the end code is 8 when nothing of the mission is to come (the steps run all the
same); the frame's keys through the key handler ("The keys"; a track's viewer's keys: none headless); the steps due;
then the frame's end ("The flight's end"). One step:

1. A track played: its records due ("A track played"; at its end nothing more of the step runs), then the pilot's six
   controls and the look angles as the records last gave them. Else, while the player's health is above 0 and it has
   not ejected, the pilot's controls read ("The pilot's controls").
2. The events due.
3. Files above `FM12`: the 128 Hz steps due before the objects (`fmStepsDue`), each over every object with `0x4000`.
4. Every object of the list with `0x2000` steps, from the list's head as the step began: result 1 finishes it
   (`0x8000` cleared); result 2 ends the player's flight (5 sends the player back to waypoint 0; 0 becomes 2; for 2, 3, 6
   and 9 the object is finished too).
5. The objects those steps added (now before the old head) step too; only their result 1 counts.
6. The finished objects removed.
7. The messages delivered.
8. Files below `FM15`: the older step of every object with `0x4000`.
9. `fmStepsLeft += 8`, the clock + 1, `fmStepsDue = 8 - split`, `fmStepsLeft -= fmStepsDue`; above `FM12` the 128 Hz
   steps left run now.

The split is an input (`verification.md` "The original's two modes of time"): `LoadOptions::split` for `FM15`, 0 below
(the original predicts the pictures there). Both counters start at 0, so the first step runs no 128 Hz step before its
objects.

## The flight's end

**Read.** The end code (`World::flightEnd`) is set during the frame: 2 crashed, 3 and 6 collided, 4 ejected, 7 quit
(Escape, Ctrl+Q), 8 nothing of the mission left, 11 a track's end (5 asks the route back to waypoint 0 and is no
end). At the frame's end (`World::endFrame`) only 7 (the end dialog) and 11 end the flight; any other code is cleared
and the flight goes on, the view outside after a crash. (A network game keeps 7 and 10 for its session: with the
network.) Headless a mission flown runs to its `--steps` whatever happens in it; a track to its end or its own quit.

## A track played

**Read**, and **verified** 2026-12-19 against `AIR1`'s and `SWEEP1`'s references (their counts of steps, their ends,
the controls at every step). The step records (`mission.md` "The step records") are read as the step starts, before
the events:

- The first record's step is counted from the clock when the mission is read (`TrackPlayer::begin`, after the head's
  clock is set); a record is due when the clock equals it. The clock's jump of an empty world (above) can pass records
  by: they are never read (the clock does not come back), and the track never ends. In the game's tracks this happens
  only where this code leaves the world empty: AI aircraft not made yet (16 of 124 tracks, M6b).
- Each due record in the file's order: its keys through the key handler, each as the key queue holds it (a key a
  viewer's view keys dropped: none headless); a record that ends the track (`TrackRecord::ends`) ends it after its keys; of a record cut short
  only the keys in the file are handled (what the original does with the one it failed to read: `mission.md`);
  then the controls and the look angles it holds are kept; a network packet: with the network game (none in the
  game's tracks). After the last record (or one the file ends inside of) the track ends: the end code 11, and the step
  does not run (its events, objects and clock: none), so a track's last step is the one before its last record's
  (`SWEEP1`: 1,488 steps).
- Every step of the track, after its records: the six controls (the buttons pressed since the last step, the buttons
  held, pitch, roll, rudder, throttle) are the records' last values (0 before), whatever the keys set; the look angles
  too. The pilot's controls are not read (the trims, the keyboard's pitch step stay as they are: the step 4 the
  program starts with, **verified**).
- A track's keys can end the flight first: `AIR1`'s Escape in step 1,499 sets 7, the step runs whole, and the flight
  ends at the frame's end (the reference's 1,500 steps, **verified**).

## The keys

`handleKey` (**read**; each case's effect in `tests/unit/sim/KeysTests.cpp`). A key is the key queue's code
(`trace.md` "CTRL"; `+ 0x80` let go). "May command": the player's aircraft placed, not ejected, its health above 0.

1. **The view modifiers** (Ctrl, Alt and the right Ctrl; the two Shifts; the keys `0x6A` and `0x75`): their bits set and
   cleared, nothing else. Letting go of Ctrl, Alt or the extra pair with no modifier left drops the trim keys held. The
   right Shift let go swallows the next key let go.
2. **With Ctrl or Alt**: Q ends the flight (7, the modifiers cleared); T and C clear the trims (C also centres the
   joystick: the platform's input); M shows or hides the radio's messages (cockpit `0x800`); the trim keys `;` `.`
   `,` `/` Z X held and let go; F (flaps up) and B (air brake in) only while that switch is on; E ejects; V the
   aircraft's command. W (the stores reloaded on the ground after a jettison, or jettisoned in the air) and I (the
   radar's cursor): **planned** (M6c). A (the time accelerated), S (the sound), J (the controls' indicator): not the
   simulation's. Any other key goes on to 4.
3. **Without them, while the player may command**: Escape ends the flight (7); 1..6 the master modes (and the button
   `0x40`); 0, Backspace, Caps Lock the button "next" (2) while held; Tab the lock (`0x10`), `` ` `` the contact
   (`0x20`), Space the trigger (1), `,` `/` `;` `.` the cursor's buttons (`0x1000` .. `0x8000`; let go not while a
   Shift is held), `'` all four cursor buttons off; - and = the radar's zoom (in the ground mode while the radar
   searches, the ground radar's step, held to 0..2; at step 2 the cursor's x 0); the arrows, numpad + and -, Z and X
   held (the keyboard's controls); Page Up and Page Down the throttle to its next detent (`0x333`, `0xDE8`, `0xEA6`,
   `0x1000`; down to 0); F (with a Shift only while the flaps are up), B (with a Shift only while the air brake is in)
   and Q W E I O P [ ] A G H K L C Home End Insert Delete, W and L let go: the aircraft's commands. M clears the
   warnings: **planned** with the avionics (M6c).
4. **Always**: T the two smoke trails (objects: **planned** with the effects, M6), S the pause (the clock's), the
   views (F1..F11, the numpad, F9: the picture's).

The fire control's part the keys set (the master mode, the radar's zoom, the ground radar's step, the cursor) is kept
in `KeyState` until the fire control comes (M6c).

## The pilot's controls

`PlayerInput` (**read**; **verified** 2026-12-19: every step of the four references' `player.input.*`): the six
controls a track records, the three trims, the keys held, the keyboard's pitch step and its growth, the look angles.
The placing of the player's aircraft clears the six, the trims and the keys held (not the pitch step); in the air the
throttle starts at `0xDE8`. Each step of a flight not played from a track (`updateTrims`):

- The trim keys held move their trims by `0x10`, each held to ±`0x800`.
- The keyboard's controls (the joystick's: with the platform's input): while Up or Down is held the pitch trim is 0 and
  the pitch moves by the step (Up +, Down -, held to ±`0x1000`), then the growth + 1 is added to the step (at most
  `0xFA`); else the step is 8 and the growth 0. Left and Right move the roll by `0x80` around its trim, held to
  ±`0x1000`; let go, it goes back by `0x1000` towards the trim at once (onto it when nearer). Z and X move the rudder the
  same way. Numpad + and - move the throttle by `0x20` within 0..`0x1000`.
- The buttons that changed since the last copy are copied into the buttons pressed since the last step (a reader
  clears a bit it handled).

What the flight model makes of them (the autopilot's trims added, clamped; the pitch held to `0x800`):
`flight-model.md` "The controls and the autopilot".

## The aircraft's commands

`PlayerAircraft::command` (**read**): nothing once ejected.

| Key | Effect |
|---|---|
| W, let go | the wheel brakes (switch `0x100`) and their friction `0x800` while held |
| L, let go | refuelling on the ground at rest, dumping fuel in the air (switch `0x200`) while held |
| P | the drag chute (switch 8) once, on the ground faster than `0x32` |
| F, B | the flaps (2), the air brake (4) moved the other way, not with the hydraulics failed |
| A, H | the autopilot's bank and pitch hold (lamp `0x80`), its altitude hold (lamp `0x100`): engaged (active 1) and the lamp lit, or released (active 2) and the lamp out; neither while the other's lamp is lit |
| G, in the air only | the gear up (not with the hydraulics failed); down only below the pressure `0x708`, then cockpit `0x1000` and the master mode back to the navigation (its landing mode, the fire control's stations: M6c) |
| K | the Cobra, in flight within its limits (`flight-model.md` "The regimes") |
| E, I, O, C, V | the jammer, the radar's and the EOS's search, the gun mode, the ripple: the avionics' (M6c) |
| Q, [, ], Home, End, Insert, Delete, in the air | the decoys (M6c), the flight's attack and orders (M6b) |

The ejection (Ctrl+E): cockpit `0x8000` on and `0x800` off, the controls cleared but the throttle, the end code 4
(the seat, the wingmen told: **planned**, M6).

**The switches' moves**: a part's switch set, cleared or turned the other way first moves the moving parts by the
clock's ticks since they last moved (none moving: the clock only taken; the clock gone back, or more than `0x50`
ticks: every part at once where its switch puts it, and the switches above bit 6 dropped), then marks the parts of the
switch moving and `0x8000` (a change). A moving part goes a unit a tick towards its whole travel (on) or 0 (off) and
stops there. The switches above bit 6 have no travel. Each step the flight model moves them on and takes their
effects (`flight-model.md` "The switches").

## A mission loaded

`World::load` does what the original's mission read does (**read**):

- **The version**: a track keeps its file's; a mission flown is read as `FM15` and its stamp is the system's time (here
  `LoadOptions::seed`). A track below `FM15` uses the sixth airfield of the older files and predicts the pictures; an
  `FM10` track uses `MAP0.LBB` as its map (without it the original's fatal error 3); a mission flown, whatever its
  version, uses `MAP.LBB` (`map.md`).
- **The head**: the clock (above), the simulation's generator seeded with the stamp, the options (a lenient
  touchdown, no view keys, flying on), the player's side, the "bare kind" flag (the head's byte `+0xB` is 1), the
  player's 15 systems' strengths (13 of 10, 2 of 30) and health `0x50`, each shifted left by the damage level (at most
  3).
- **The records**, in the file's order:

  | Record | What the load does |
  |---|---|
  | 1, a flight group | read and scheduled ("Flight groups") |
  | 2, a unit | by chance (`0x40`): one in eight is not there (a draw of 8 gives 0), else its skill is drawn up to its own; the unit itself, the destroyed wrecks and the static objects: **planned** (M6a) |
  | 8, a failure | a failure event: its time, or with time 0 a random time up to the record's, in 256 steps (a draw of `(upTo >> 8) + 1`, `<< 8`); when its delay is spent (in runs of `0x4000` steps) the systems' bits fail |
  | 10, the weather | the atmosphere and its copy; the cloud layer made once when the record has clouds (1): its height held to 64,000..`0x1F400` and written back, the clouds' generator seeded with the stamp and stepped 21 times for the 7 clouds' kinds and places |
  | `0xC`, `0x15`, `0x16`, `0x1E` | the target marks, the map's hits and craters, the callsign: counted, **planned** |

## Flight groups

**Read**; the player's group **verified** 2026-12-19 on the four reference flights.

- **Read**: the aircraft to make are the record's count, at most 2 for task 4 (**guess**: GAI). By chance (`0x40`):
  one in eight never comes (a draw of 8 is 0), the start is later by a draw up to `0xF00`, each pilot's skill is drawn
  up to its own. The skills are held to the head's limits (below the least: the least; at or above the most: the most),
  then the first pilot byte gets its own value back (4: the player). A task-4 group of one point gets its own route up
  to 64,000 and back to land (3 points in `FM10`, 4 in later files); any other counts its aircraft to come. The player's
  group (type 0 or above 13, its first pilot 4, the player not placed yet) sets the player's side; when its start is
  below 1 it makes its aircraft at once. Scheduled at its start (files up to `FM12`: 0 becomes 1). The first waypoint
  from `FM15` on is the file's, below 1.
- **The spawn** (its event): nothing left, or fewer than 2 points without task 4: done. A type above 13 is a Su-27 with
  kind type + `0x141`. Fighters (type flag `0x100`) come together, others one a run. In the air: the first point
  becomes "wingmen on" (9), the heading from the first point towards the waypoint (`normalizeTo`, then the arctangent),
  each next aircraft a quarter behind and an eighth beside. A take-off (point kind 1): at most 2 together, placed on
  the runway of the nearest airfield (below), or again in `0x1F0` steps when it is busy; a task-4 group first needs an
  enemy aircraft near its point (else again in `0x200`; the side's contacts come with the AI). Each aircraft takes the
  group's running number (4 bits); the player's aircraft is placed (below) and added to the list; an AI aircraft is
  **planned** (M6b) and only counted. Again in `0x1E0` steps while aircraft are left.

## The airfields

Six slots from `FSIM.LBB` (`data.md`), the sixth replaced for the files below `FM15` (**read**). The nearest to a
point: the slots in order, the original's rough distance (`approxLength3`); one nearer than 48,000 is taken at once,
else the strictly nearest. The touchdown is the reference point less the length along the runway's heading (64-bit
products). A group is placed when the runway's time has come (`clock - busyUntil` not negative) and no moving object
is within 32,000 of the touchdown below the height `0x3C0`: the runway is then busy for `0x1E0` steps, the group's
heading is the runway's reversed, the first aircraft at the touchdown moved back for each one after it.

## The player's aircraft

Placed by its group's spawn as the original's player and aircraft init do (**read**; **verified** 2026-12-19: `AIR1`'s
player at (352433, 161, -1095779), kind `0x44`, flags `0x1F41F`, health 640, gear down; the three flights' every
field from step 0 on):

- Made once with the world as an aircraft of type 0 (its kind the Su-27's, `0x44`).
- No failures, no cockpit flags, the leading edge in; the aerodynamic constants from `FSIM.LBB`; its flags the kind's (bits 11..15 left out) with `0x17000`, `0x20000` above `FM12`; number, waypoint
  count and side from the group; its speed the first point's; the pose the identity turned to the heading at the
  place, the velocity along its nose.
- Below the height `0x140` it stands on the ground: the gear down (the switches reset with the gear's whole travel
  and the clock), waypoint 0, its height the type's. Else the switches up and the waypoint given (0: 1; 0 when it has a
  leader).
- The pilot's controls cleared ("The pilot's controls"); in the air the throttle at `0xDE8`. The autopilot: nothing
  running, the gains 3 (bank) and 6 (pitch), engage, release and the altitude hold allowed (`0x23`).
- The stations loaded from the group's extra values (a weapon type above `0x45`: the original's fatal error 6): a
  station of count 0 keeps nothing of a missile and of categories 8 and `0x10`, of a bomb whose shot is its pylon's, of
  a gun or rockets whose shot is the pylon's or whose pylon is `0xCE`.
- The flight path (its pose) is the pose; its axes transposed, and the fine forms; the speed `<< 14`. Regime 0 with the
  gear down, else 1. The atmosphere at its altitude; the engines spinning, their thrust row's first values, the fuel
  from the group's pilot bytes 4..7 (kg `<< 10`), both running; in the air at military power (rpm `0x1000`, the
  throttle `0xDE8`) and alpha `0x2EA7C` over the scaled pressure.
- The drawn pose from the path (sideslip, then the angle of attack: below `0xE3` the nose pushed along the up axis by
  `(alpha << 14) / 0xA2F` and the axes made orthonormal, else turned); on the ground the path's height is the gear's
  contact height (162) and the pose's position the path's less the contact point turned, at the pose's height (32).
- The older step's position the path's `<< 2`, live flight's that `<< 3`; the mass from the fuel, the empty mass and
  the stores' masses, the stores' drag of the record's stations; the autopilot reset; the home airfield (the nearest
  to the route's last point) and its approach's entry 20 km out along its runway; on the ground the airfield it stands
  at; the switches' effects; with the head's "bare kind" flag and no stores' drag the kind becomes `0xFF`.

## A flight run headless

`runFlight` (`src/sim/HeadlessFlight.h`) is a flight without a window, the same in every program that runs one:
`reborn --headless` (`app.md` "A flight without a window"), `reborn-headless` (the desktop's program of its own,
`tools/headless/`) and the headless program on Symbian (`tools/symbian/headless/`, `build.md` "Building for Symbian").
The program gives it the flight's file and the scripted controls' trace as bytes, the game's files (`GameFiles`), the
trace's output (`data::TraceSink`) and a `FlightHost`: the log's lines, memory kept until the run ends, a counter for
the steps' times. It does what `app.md` "A flight without a window" describes (the game's data loaded, the file read
and loaded into a world, the ground from the map's slot, the steps a frame each, the trace's head and end, the log's
lines) and allocates nothing itself: the game's data, the world, the ground, the readers and every map block read come
from the host's memory (each map block read once and kept, at most 2,048; one more ends the run with an error, never a
different flight). With `--time` each step is timed (the frame's start, its scripted keys, the step and the frame's
end; not the trace's record) and the log says the slowest step, its number, the average and the sum.

`parseFlightArguments` reads the command line of `reborn-headless` and of the Symbian program, the flight's part of
`reborn`'s (`app.md` "The command line"): `--game <folder>` and one of `--play <track>` or `--mission <file>` (with
`--steps`); `--trace`, `--steps`, `--seed`, `--split`, `--controls-from` as `reborn` takes them; `--time`;
`--headless` taken and ignored. The flight's file is found as `reborn` finds it (the path, the game folder, its
`MISSION` folder). `reborn-headless` writes the trace as it goes (`Wrote <file>: <n> steps`), its log to the error
stream, its trace's writer `reborn-headless <version>`; its exit codes are `reborn`'s (0, 1, 2).

## The trace

`TraceRecorder` writes the head (`trace.md` "HEAD") and after every step the step's fields and the object list by name.
It writes every field the reference recorder writes (`trace.md` "The player's fields"): `split`, `clock`,
`random.sim`, `random.clouds` and the player's fields (the flight model's, the controls as given and as read, the
autopilot, the switches, the lamps, the cockpit, the ground below, the positions and both paths); each object's id,
kind, side, flags, health, position, pose axes, velocity, speed and aircraft velocity. `trace-diff` notes the fields
only the reference has and does not compare them: none in the four references.

## Tests

- `tests/unit/sim/WorldTests.cpp` (every platform, Symbian with A and B included): the object list's ids, buckets, two
  lists, wrap and removing; the events' order; the clock's rounding; a step of each mode with objects of the test's own
  (the order, the objects made during it, the finished, the messages, the older step, the 128 Hz split); the frame's
  start with no object; the stations; the nearest airfield.
- `tests/unit/sim/KeysTests.cpp` (every platform): each part of the key handler (the modifiers, the quit, the master
  modes and buttons, the radar's keys, the throttle's detents, the trim keys), the keyboard's controls and the buttons
  copied each step, the switches' moves, the aircraft's commands (the flaps, air brake, wheel brakes, refuelling, the
  autopilot's holds, the gear, the chute, the ejection), the frame's end, a track's records at their clock and its two
  ends.
- `tests/unit/sim/WorldGameTests.cpp` (the desktop, with `REBORN_GAME_DIR`): the tables and kinds of the game; `AIR1.TRK`
  loaded with its player's identity and place as the reference has them, and played: its controls in its first steps,
  the flaps' key in step 234, its own quit after 1,500 steps; every mission flown and track played of the game folder
  loads and runs 32 steps (345 files, the player placed in 296); every track played with its records to its end (78
  of 124, 9 of them by their own quit; the other 46 left empty without their AI and units, most after the player's
  flight ended against what is not made yet: its stores' release, its damage, the ground, which this test has not).
- `tests/unit/sim/FlightModelTests.cpp`, `tests/unit/fsimcode/FlightModelOriginalTests.cpp`: the flight model
  (`flight-model.md` "Tests").
- The reference flights run and compared: `sim-<flight>` by `reborn-headless` (every desktop build with the game and
  the references: Windows, Linux, the Mac), `app-sim-<flight>` by `reborn` (Windows), and on Symbian by
  `tools/symbian/headless/run-flights.sh` (`verification.md` "The simulation's gate", "Determinism across builds").
  `reborn-headless`'s command line: `headless-*` (`build.md` "The tests").
