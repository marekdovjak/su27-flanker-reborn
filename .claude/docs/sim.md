# sim

## Overview

The simulation: the world of one flight and its 1/16 s step, the same as the original's step by step
(`architecture.md` "The simulation and the picture"). State (M3 step 4): the object list in the original's order with
its ids and messages, the events by their time, the clock, the step loop of both modes of time with the 128 Hz split as
an input; a mission or track loaded into it (the head applied, the flight groups as events, the failures, the weather
and the clouds' generator); the player's aircraft made by its flight group and placed on the runway or in the air, not
flying yet; the state trace written after every step. Not yet: the track's keys and controls (M3 step 5), the flight
model (steps 7..10), the AI aircraft and the ground units (M6), the weapons.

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
- `src/sim/PlayerAircraft.h`, `src/sim/PlayerAircraft.cpp` — the player's aircraft placed, its pose, its switches.
- `src/sim/World.h`, `src/sim/World.cpp` — the world: the mission loaded, the frame's start, the step.
- `src/sim/TraceRecorder.h`, `src/sim/TraceRecorder.cpp` — the state trace written from the world.
- `src/sim/CMakeLists.txt` — the target (`build.md`).
- `tests/unit/sim/WorldTests.cpp`, `tests/unit/sim/WorldGameTests.cpp` — the world without the game (every platform)
  and with it ("Tests").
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
Before each picture's steps, with no object left the clock jumps to the step before the mission's next event, or the
flight ends (8) when nothing of the mission is to come. One step:

1. (The track's records and the controls: **planned**, M3 step 5.)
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
player at (352433, 161, -1095779), kind `0x44`, flags `0x1F41F`, health 640, gear down, on every step until the flight
model moves it; `T_FTOFF_CLIMB`'s until step 19):

- Made once with the world as an aircraft of type 0 (its kind the Su-27's, `0x44`).
- No failures; its flags the kind's (bits 11..15 left out) with `0x17000`, `0x20000` above `FM12`; number, waypoint
  count and side from the group; its speed the first point's; the pose the identity turned to the heading at the
  place, the velocity along its nose.
- Below the height `0x140` it stands on the ground: the gear down (the switches reset with the gear's whole travel
  and the clock), waypoint 0, its height the type's. Else the switches up and the waypoint given (0: 1; 0 when it has a
  leader).
- The stations loaded from the group's extra values (a weapon type above `0x45`: the original's fatal error 6): a
  station of count 0 keeps nothing of a missile and of categories 8 and `0x10`, of a bomb whose shot is its pylon's, of
  a gun or rockets whose shot is the pylon's or whose pylon is `0xCE`.
- The flight path (its pose) is the pose; its axes transposed, and the fine forms; the speed `<< 14`. Regime 0 with the
  gear down, else 1 (the engines and the angle of attack in the air need the atmosphere: **planned**, M3 step 7).
- The drawn pose from the path (sideslip, then the angle of attack: below `0xE3` the nose pushed along the up axis by
  `(alpha << 14) / 0xA2F` and the axes made orthonormal, else turned); on the ground the path's height is the gear's
  contact height (162) and the pose's position the path's less the contact point turned, at the pose's height (32).
- The older step's position the path's `<< 2`, live flight's that `<< 3`; the stores' drag of the record's stations;
  with the head's "bare kind" flag and no stores' drag the kind becomes `0xFF`.

## The trace

`TraceRecorder` writes the head (`trace.md` "HEAD") and after every step the step's fields and the object list by name.
It writes the fields the simulation computes so far: `split`, `clock`, `random.sim`, `random.clouds`, the player's
regime, speed, switches, failures, both positions and the fine path; each object's id, kind, side, flags, health,
position, velocity, speed and aircraft velocity. Not yet: the flight model's fields, the short path's axes and the
pose's axes, which the first step's move makes again (**verified** 2026-12-19: `AIR1`'s differ in their last bit from
step 0 on); they join with the flight model (M3 step 7). `trace-diff` notes the fields only the reference has and does
not compare them.

## Tests

- `tests/unit/sim/WorldTests.cpp` (every platform, Symbian with A and B included): the object list's ids, buckets, two
  lists, wrap and removing; the events' order; the clock's rounding; a step of each mode with objects of the test's own
  (the order, the objects made during it, the finished, the messages, the older step, the 128 Hz split); the frame's
  start with no object; the stations; the nearest airfield.
- `tests/unit/sim/WorldGameTests.cpp` (the desktop, with `REBORN_GAME_DIR`): the tables and kinds of the game; `AIR1.TRK`
  loaded with its player's identity and place as the reference has them; every mission flown and track played of the
  game folder loads and runs 32 steps (345 files, the player placed in 296; **verified** 2026-12-19).
- The reference flights run and compared: `sim-<flight>` (`verification.md` "The simulation's gate").
