# The original's mistakes put right

## Overview

The original's simulation has slips: a value taken from the wrong row, a distance in the wrong unit, a sign lost. The
faithful game keeps every one of them. Eight are also written the way they were meant, each a **correction** that is off
unless the player asks for them: all together by the menu's switch, or one by one by `--corrections`. State: built. They
are eight of about eighty known; a player hardly notices any of them ("What a player notices"), and the rest of the
known ones is not put right ("What is not put right").

## Scope

Owns: the list of the corrections, how a flight gets them, how a track keeps them, what they change in practice. Does
not own: what each part of the simulation computes (`ai.md`, `avionics.md`, `weapons.md`, `flight-model.md`, where the
original's slips stand in their places), the track's format (`mission.md`), the trace's head (`trace.md`).

## Key Files

- `src/data/Corrections.h`, `src/data/Corrections.cpp` — the bits, their names, the command line's value read.
- `tests/tools/CorrectedReplay.cmake` — a corrected flight's track played (`corrections-replay`).

## The corrections

A bit's meaning never changes, for tracks hold it; a new correction takes the next bit. How sure the original's side of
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

## How a flight has them

- **The menu**: SETTINGS, GAME, "Fix the original's mistakes" (the setting `corrections`, `app.md` "The settings"; off by
  default): all eight in every mission flown in the window from the next flight on, a network game's too. Not on Symbian,
  whose player flies the original's simulation.
- **The command line**, above the setting: `--corrections none|all|<names with commas>` (`reborn`, `reborn-headless`).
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

Measured 2026-12-30, headless: every mission of the game's folder `MISSION` with 4 seeds (208 flights) and 40 of its
`New missions` with 2 (80 flights), 10 minutes each, the player's aircraft left to the autopilot, once without and once
with each correction; the events of the debriefings counted. So the numbers say how a battle around the player changes,
not how a pilot's own fight does.

| Correction | Flights that go another way (of 208, of 80) | What is seen of it |
|---|---|---|
| `drop-scatter` | 66, 10 | the same share of targets destroyed; the misses lie on every side |
| `search-reach` | 58, 8 | launches and losses the same within 2 % |
| `wingman-weapon` | 3, 0 | nothing |
| `reload-drag` | 0, 0 | needs a jettison of a part, a landing and a reload |
| `alpha-limit` | 12, 2 | the roll below Mach 0.6, below |
| `system-failure` | 11, 4 | one more failure after some hits; nobody can tell it from the original's |
| `route-round` | 0, 0 | no route of a player in 168 missions begins with a take-off and ends without a landing |
| `nearest-mount` | 76, 6 | launches and losses the same within 2 % |
| all | 129, 23 | AI aircraft lost 2,070 for 2,093 without, and 390 for 393 |

A flight that goes another way is no sign of a difference one can see: one other draw of the generator changes all that
follows. The sums are what a player would notice, and they stay.

`alpha-limit` is the one a pilot's hand could feel (`T_FREEF.MIS`, the stick full aside): at Mach 0.58 the original rolls
15 % slower (the rate 2,988 for 3,510), and in the narrow band around Mach 0.61 by 40 % (2,140 for 3,588); from there to
Mach 1, where air combat is flown, the roll is the same.

## What is not put right

The original has about eighty known slips that change its simulation; the docs name those a reader of the code meets.
Eight are above. Of the others:

- Most change a number by little or only at an extreme (a wrap in 16 bits, a mask that clears a bit), or which of two
  equal things comes first.
- Some may change more: a guided missile's turn before its straight steps are over compares another angle than its own
  (`weapons.md`), an antenna with several targets stays on the first (`ai.md`). Putting such a one right makes the
  missiles and the air defence other than the game's own. None of them has been measured here.
- Those of the network and of the track's format stay for the sake of games and tracks shared with the original.

What ends the original itself is no correction and has no switch: a division it faults on gives 0 in the flight model
(`flight-model.md`), a search for a waypoint that never ends stops after one round (`avionics.md`).

## Tests

- Each correction beside the original's behaviour: `AiCombatTests`, `UnitFireTests`, `HitsTests`, `EffectTests`,
  `FlightModelTests`, `NavigationTests` (`tests/unit/sim/`); the names and the track's record: `TrackWriterTests`
  (`tests/unit/data/`).
- The setting: `SettingsPagesTests`, `ProgramFilesTests`; `app-window-menu` turns it on in the menu, flies and finds all
  eight in the flight's track.
- `corrections-replay`: `T_A2A.MIS` flown with all of them and recorded, its track played: the same at every step; flown
  without them, another flight. By hand 2026-12-30 with 8 missions of 6,381 steps: the same.
- That none of them changes the faithful game: the gate (`sim-*`, `debriefing-*`; `verification.md`).
