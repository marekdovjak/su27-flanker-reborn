# The original's bugs fixed

## Overview

The original's simulation has slips: a value taken from the wrong row, a distance in the wrong unit, a sign lost. The
faithful game keeps every one of them. Those whose meaning is clear are also written the way they were meant, each group
a **correction**: all together by the menu's switch, which is on unless the player turns it off, or one by one by
`--corrections`; what is compared or shared with the original (a flight without a window, one named on the command
line, a network game) has none unless the option names them. State: built, 24 corrections. Battles stay as hard as they were ("What a player notices"); the slips
of the network and of the track's format stay for the sake of the original ("What is not put right").

## Scope

Owns: the list of the corrections, how a flight gets them, how a track keeps them, what they change in practice. Does
not own: what each part of the simulation computes (`ai.md`, `avionics.md`, `weapons.md`, `flight-model.md`, where the
original's slips stand in their places), the track's format (`mission.md`), the trace's head (`trace.md`).

## Key Files

- `src/data/Corrections.h`, `src/data/Corrections.cpp` — the bits, their names, the command line's value read.
- `tests/tools/CorrectedReplay.cmake` — a corrected flight's track played (`corrections-replay`).

## The corrections

A bit's meaning never changes, for tracks hold it; a new correction takes the next bit. (Once it did: `antenna-aim`
and `high-ground` were finished under their own bits in 0.6.1, the day after 0.6.0 first had them, decided by Marek
2026-12-31: a recording of 0.6.0 flown with them may part from its flight where a unit's channel with several targets
takes another one, or something flies low over a unit on ground above 200 m.) How sure the original's side of
each is stands with its routine in the docs above; what was meant is a **guess**, a safe one here: each is the only
reading under which the code does something sensible.

| Bit | Name | The original | Corrected |
|---|---|---|---|
| 0 | `drop-scatter` | an AI's aim for a drop body is moved by a square, never below 0: always to +x and +z, at most 300 m | the draw keeps its sign: to every side, as far |
| 1 | `search-reach` | above `FM11` an AI with a radar sees an enemy off its nose within the radar's range taken in the wrong unit, 256 times too short: hardly ever | within that range |
| 2 | `wingman-weapon` | a wingman free again that finds nothing to fight: its weapon is chosen in its leader's stations | in its own |
| 3 | `reload-drag` | a reload on the ground adds the stores' drag to the drag there: what was not jettisoned counts twice | counted anew |
| 4 | `alpha-limit` | the roll's gain and the limit of the angle of attack go on from the Mach number of the drag table's row | from their own table's row |
| 5 | `system-failure` | a system whose strength a hit takes to exactly 0 works on, and the hit draws further systems for nothing | it fails and the hit ends there |
| 6 | `route-round` | after the route's last waypoint comes the first, a take-off point too | the first that is no take-off and no landing, as the key for the next waypoint picks |
| 7 | `nearest-mount` | a ground unit measures each of its mounts from the place the one before left: not always the nearest fires | each from the unit |
| 8 | `lock-search` | the seeker's and the close combat's lock go on after a find and keep the last that fits; the anti-radar body's lock keeps the direction of the last radar looked at | the first that fits, never the player's own aircraft; the direction and distance of the radar found |
| 9 | `ground-point` | the radar's lock on the ground holds a point its beam never met: the last one it did | without ground in the beam the cursor stays |
| 10 | `spent-stations` | an emptied station's bits are turned over: one already clear is chosen again; an empty neighbour costs a round | the bits cleared, empty neighbours left out |
| 11 | `aim-marks` | the gun's and the rockets' mark on the ground has its height in the side's field; a cleared aim keeps the mark's height | each in its own field, both cleared |
| 12 | `rounding` | products lose bits before their shift (the altitude hold, the runway's drift of the player and of an AI, the roll of a departure), a sideways force of -1 counts as 0, the lift's slope is held at `0x8000` at its top | whole, the slope held at `0x7FFF` |
| 13 | `takeoff-load` | the stick's load on the ground loses ten of its bits: it moves in steps | whole |
| 14 | `warning-lamp` | a radar's search keeps the lamp of a lock lit that is over | the lamp goes out with the lock |
| 15 | `wingman-hit` | a hit on a wingman in formation damages the systems of the player who leads it | the wingman says on the radio that it is hit |
| 16 | `flight-orders` | the finder of a target takes it and sends its leader at it too; a target handed on never reaches the leaders; a flight's fifth and later aircraft have no missile defence of their own; "no" is said twice to an order | one aircraft a target, the leaders asked, the four manoeuvres round again, one "no" |
| 17 | `gunner-wait` | a tail gunner's next look comes after the age of the lock | after a time by the distance |
| 18 | `ground-claim` | a target of rockets on the ground names itself as its attacker, so nobody else takes it when the attacker is gone; past 65,535 steps (68 minutes) a claim's end is always over | the aircraft is its attacker; the end compared in 16 bits |
| 19 | `first-turn` | a guided body's turn into its flight is limited by the angle to its target: with the target ahead it snaps round | by its own angle to the flight |
| 20 | `antenna-aim` | an antenna with several targets looks at the first | between them, the first weighing twice |
| 21 | `gun-cone` | a gun kept off the unit's front or back does not fire straight away from it either, and a launcher's aim straight away from its cone is turned (a wrap in 16 bits) | it fires; the aim stays |
| 22 | `destruction` | a building explodes twice; until its wreck comes another hit finds it whole again | once; it stays destroyed |
| 23 | `high-ground` | whether an object is near enough to run into goes by the height above the sea: one on high ground may be flown through | by the height above the object |

## How a flight has them

- **The menu**: SETTINGS, GAME, "Fix the original's bugs" (the setting `corrections`, `app.md` "The settings"; on by
  default, decided 2026-12-31): all of them in every mission flown from the menu or the editor from the next flight
  on. Not a network game's, whose computers must fly alike and whose other one may be the original. Not on Symbian,
  whose player flies the original's simulation.
- **The command line**, above the setting: `--corrections none|all|<names with commas>` (`reborn`, `reborn-headless`).
  A flight named there (`--mission`), flown without a window or hosted has none without it, whatever the setting.
  Both end in `FlightSetup`, `LoadOptions`, `World::corrections`.
- **A track** recorded with any holds them in a record of this program's own (`mission.md`, the type `0x4352`) and is
  played with exactly those, whatever the command line says. A track without the record is played with none: the
  original's tracks, and every track of the faithful game, which stay the original's to the byte. A bit this program
  does not know is refused (`LoadError::UnknownCorrections`), for the replay would be another flight.
- The original walks past the record (**read**) and plays such a track without the corrections: another flight.
- A track flown as a mission has the corrections of that flight, not its own; recorded again it holds only those.
- **A network game**: each computer flies its own objects with its own corrections; nothing of them is sent.
- The trace's head names them (`corrections`, `trace.md`), only when there are any.

## What a player notices

Measured 2026-12-30, headless: every mission of the game's folder `MISSION`, 10 minutes each, the player's aircraft left
to the autopilot; the events of the debriefings counted. So the numbers say how a battle around the player changes, not
how a pilot's own fight does.

All of them together, 832 flights (16 seeds) without and with; behind each change the chance alone (one standard error):

| | Without | With all | Change |
|---|---|---|---|
| weapons launched | 26,336 | 26,534 | +0.8 % (0.6) |
| bodies dropped | 2,230 | 2,213 | -0.8 % (3.2) |
| AI aircraft lost | 8,327 | 8,334 | +0.1 % (0.5) |
| ground objects lost | 3,225 | 3,129 | -3.0 % (1.0) |
| the player lost | 288 | 286 | -0.7 % (0.3) |

The one change well beyond chance is `destruction`: the original destroys some buildings twice and counts both.

Each alone, 208 flights (4 seeds), how many go another way:

| Correction | Flights | What is seen of it |
|---|---|---|
| `drop-scatter` | 66 | the same share of targets destroyed; the misses lie on every side |
| `search-reach` | 58 | launches and losses the same within 2 % |
| `alpha-limit` | 12 | the roll below Mach 0.6, below |
| `system-failure` | 11 | one more failure after some hits |
| `nearest-mount` | 76 | launches and losses the same within 2 % |
| `rounding` | 72 | nothing |
| `first-turn` | 103 | launches and losses the same within 1 % |
| `antenna-aim` | 15 | the losses the same |
| `gun-cone` | 33 | the losses the same |
| `destruction` | 87 | one explosion of a building for two |
| `ground-claim`, `wingman-weapon`, `wingman-hit`, `high-ground`, `gunner-wait`, `flight-orders` | 7, 3, 3, 2, 1, 1 | rare; `wingman-hit` is plain to who leads a flight: its own systems no more fail when a wingman is hit |
| `reload-drag`, `route-round`, `takeoff-load`, `lock-search`, `ground-point`, `spent-stations`, `aim-marks`, `warning-lamp` | 0 | of the pilot's own hand and instruments, which the autopilot never uses |

A flight that goes another way is no sign of a difference one can see: one other draw of the generator changes all that
follows. The sums are what a player would notice, and they stay.

`alpha-limit` is one a pilot's hand could feel (`T_FREEF.MIS`, the stick full aside): at Mach 0.58 the original rolls
15 % slower (the rate 2,988 for 3,510), and in the narrow band around Mach 0.61 by 40 % (2,140 for 3,588); from there to
Mach 1, where air combat is flown, the roll is the same. `takeoff-load` is not (`T_FTOFF.MIS`, the stick pulled on the
runway): the wanted angle of attack moves by 2 of 1,161, the aircraft leaves the ground at the same step.

## What is not put right

- **The network's and the track's format's slips**, for the sake of games and tracks shared with the original (Marek's
  decision, `decisions.md`).
- **Those without an effect**: a wrap no value of the game reaches, a mask of bits that are never set, a value worked out
  and not used.
- **Those whose meaning is not certain**, or where the original's result is as good as another: the look at the ground
  every 2 steps, a side's contacts keeping their last heading, a trail's last part, the ground's height left out of a
  blast's reach (`weapons.md`; no object of the map stands higher than 100 m, and the reach is 200 m more than the blast).
- **Those of the picture alone**: the picture is this program's own, the classic one the original's.

What ends the original itself is no correction and has no switch: a division it faults on gives 0 in the flight model
(`flight-model.md`), a search for a waypoint that never ends stops after one round, the radar-homing aim whose target
the player's radar let go chooses the aim again (`avionics.md`).

## Tests

- Each correction beside the original's behaviour: `AiCombatTests`, `UnitFireTests`, `HitsTests`, `EffectTests`,
  `FlightModelTests`, `NavigationTests`, `FireControlTests`, `WeaponsTests` (`tests/unit/sim/`); without a test of
  their own: `takeoff-load` (by hand, `T_FTOFF.MIS`), `rounding` but for the runway's drift, the second "no" of
  `flight-orders`. The names and the track's record: `TrackWriterTests` (`tests/unit/data/`).
- The setting: `SettingsPagesTests`, `ProgramFilesTests`; `app-window-menu` flies from the menu and finds all of them
  in the flight's track, turns it off in the menu, flies and finds none.
- `corrections-replay`: `T_A2A.MIS` flown with all of them and recorded, its track played: the same at every step; flown
  without them, another flight. By hand 2026-12-30 with 12 missions of 6,380 steps: the same.
- That none of them changes the faithful game: the gate (`sim-*`, `debriefing-*`; `verification.md`).
