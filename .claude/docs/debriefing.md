# The debriefing

## Overview

`debrf.tmp`, the file the original leaves after every flight for its menu's debriefing screen: the mission's head and
title as the flight started, then one event of 16 bytes for each thing that happened to a target or a weapon. This
program keeps the events in flight and writes the same file (M6d step 7). State: written, the original's for all 27
reference flights with a recorded file: 12 byte for byte, 15 in all but the events' length, which their recordings lack
("Tests"); the screen that shows it is the menu's (M9).

## Scope

Owns: the file's format, its events and when each is written, where this program puts the file, its check against the
original's. Does not own: the explosion, the damage and the destruction that send the events (`weapons.md` "Hits"), the
object list that sends the others (`sim.md` "The object list"), the mission's head (`mission.md`), the debriefing's
screen and the flight saved as a mission (M9; "What it does not hold").

## Key Files

- `src/data/Debriefing.h`, `src/data/Debriefing.cpp` — the event's struct, what its bits and classes mean, the file
  written and read.
- `src/sim/DebriefingLog.h`, `src/sim/DebriefingLog.cpp` — the events a flight keeps (`LoadOptions::debriefing`, beside
  the world; null: none), what each holds of its object. No step reads it.
- `tests/tools/DebriefingCheck.cpp`, `tests/tools/DebriefingFlight.cmake` — the comparison with the original's file
  (`debriefing-<flight>`).
- `tests/unit/sim/DebriefingTests.cpp` — the file and the events on hand-worked values.

## The file

**Verified** 2026-12-22 (the original's own files of the reference flights). Little-endian, packed:

| Bytes | What |
|---|---|
| 4 | `FM10`, whatever version the flight's file has |
| 2 | `0x27`, the head's size |
| `0x27` | the mission's head as the flight started with it (`mission.md`): of a mission flown live the stamp is the flight's own seed; the player's side is the file's, not yet the one its flight group sets |
| 2, n | the title: its length (up to its first 0 byte, at most 128) and its characters |
| 2 | `0xE`, the events' type |
| 4 | the events' length, these 4 bytes counted: 4 + 16 × the events |
| 16 each | the events, in the order they happened |

The original opens the file as the mission's head is applied and writes each event at once; the length is written when
the flight is closed, `FM10` standing in its place until then. It never shortens an older file, so a shorter debriefing
keeps the older one's tail after its events (**read**); this program writes a new file.

## The events

**Verified** 2026-12-22 against the original's own routines (x86) and its files; a network game's part
2026-12-26 by games with the original (`network.md` "With the original").

| Offset | Bits | What |
|---|---|---|
| 0 | 32 | the simulation's clock; for an object that moves and comes into the world the clock it was made at: the same but for the player's aircraft, whose is 0, and another computer's object in a network game, whose state tells its own (**verified** 2026-12-26, `network.md` "With the original") |
| 4 | 16 | what happened (below) |
| 6 | 16 | the object's side |
| 8 | 16 | its class (`data::DebriefingClass`): `0x3001` a ground object, `0x3005` the player, `0x3006` an AI aircraft, `0x3007` a missile, `0x3008` a bomb, `0x300F` a shell or a rocket, the ground units' seven, ... |
| `0xA` | 16 | its kind |
| `0xC` | 16 | its id with the bit 4, else 0 |
| `0xE` | 16 | with `0x40` an aircraft's flight's leader (itself when it leads) or a weapon's shooter; with 8 or `0x20` the object that did it; else 0 (with `0x100` what the explosion gives: 0). Always an id |

| What | When |
|---|---|
| `0x44` came | an object with the flag `0x8` (a mission's target) or `0x100` (a weapon) is added to the world, its id given. So the player, the AI aircraft, the ground objects of a mission and every weapon, but no effect; a store jettisoned is a weapon |
| `0x84` left alive | a target with health is taken out of the world (an AI aircraft that landed) |
| `0x104` went off | an explosion, after its crater and before its damage: the weapon, or an aircraft that crashes or explodes |
| `0xD`, `0x25` hit | the damage to one object: damaged and left with health, or destroyed; after the messages |
| `0x10` hit again | the damage to one object without health |
| `0xA`, `0x22` hit around | a ground object in an explosion's reach, damaged or destroyed: with 4 (its id) when it steps, a destroyed one also when it takes the 128 Hz step; with `0x200` when the mission marks it (a target mark), else with `0x400` when its kind is a target by itself (the kind's flag 8). One event for each, after its destruction has begun |

### What it does not hold

**Read.** The target marks, the hits and craters of the map, the destroyed units' records, the weather, the callsign and
the events still to come are not in it. The original keeps those lists for the "save" of its end dialog, which writes
the flight as a new mission; that belongs to the dialog (M9). This program keeps the hits and the craters
(`weapons.md` "Hits"), as the trace compares them.

## Where this program writes it

- **`--debriefing <file>`** (`reborn`, with a window or without, and `reborn-headless`): there, at the flight's end; a
  flight stopped by `--steps` as it stands then. The Symbian headless program refuses the option.
- **A flight in the window** without the option: `debrf.tmp` in the user's folder, written over the last flight's.
- Never into the game folder. A headless flight without the option keeps nothing.

The log holds 65,536 events; one more is counted, and logged at the end.

## Tests

- `debriefing-<flight>` (`tests/CMakeLists.txt`): `reborn-headless --debriefing` with the arguments of
  `tests/tracks/<flight>.txt` against the original's `debriefings/<flight>.tmp` beside the references; skipped without
  the game or that file. All 27 flights with a recorded file, `SWEEP1`, `SHIP1`, `GATTACK4`, `SHIP1_LIVE` and `T_A2A`
  with opponents among them, are held to their end by the simulation and compared byte for byte (`-DPART=1` of
  `tests/tools/DebriefingFlight.cmake` would compare only the events before a flight's gate step).
  M6g's too (`-DDEBRIEFINGS=<folder>`, `verification.md` "M6g's survey", "M6g's live missions"): the missions flown live
  of `tests/tracks/live/` against `m6g-live/debriefings/` (all 30 the same, **verified** 2026-12-24), the survey's
  tracks recorded to their end by M6g step 8 and whole of `tests/tracks/survey/` against `m6g/debriefings/` (all 19 the
  same, **verified** 2026-12-24; the others have no file there: skipped).
- **A recording stopped in the end dialog** has no events' length (`AIR1`, `AIR6`, `PINPOINT` quit by their own key; the
  missions flown live end at the script's step): the harness ends the game there, before the flight is closed. The check
  takes those events to the file's end and compares all else.
- The flights in the window (`app-window-*`, `app.md` "Tests"): `debrf.tmp` in the user's folder the same as the
  headless flight's.
- `tests/unit/sim/DebriefingTests.cpp` (every platform): the file byte by byte, read back, refused when cut; each kind
  of event; the limit.
- `tests/unit/fsimcode/HitsOriginalTests.cpp` (Windows x86, with the game): the events of its 5,000 scenes of explosions
  and destructions, and 200,000 events of objects of every class added, hit and removed, against the original's own.
