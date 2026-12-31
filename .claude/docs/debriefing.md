# The debriefing

## Overview

`debrf.tmp`, the file the original leaves after every flight for its menu's debriefing screen: the mission's head and
title as the flight started, then one event of 16 bytes for each thing that happened to a target or a weapon. This
program keeps the events in flight and writes the same file (M6d step 7). State: written, the original's for all 27
reference flights with a recorded file: 12 byte for byte, 15 in all but the events' length, which their recordings lack
("Tests"). The events are put together for a person ("The summary") with what the flight keeps beside them ("Beside the
file"); the menu's page shows it (`menu.md` "The debriefing").

## Scope

Owns: the file's format, its events and when each is written, where this program puts the file, its check against the
original's; what a flight keeps beside it; the summary made of both. Does not own: the explosion, the damage and the
destruction that send the events (`weapons.md` "Hits"), the object list that sends the others (`sim.md` "The object
list"), the mission's head (`mission.md`), the debriefing's page and its words (`menu.md` "The debriefing"), the flight
saved as a mission (not built; "What it does not hold").

## Key Files

- `src/data/Debriefing.h`, `src/data/Debriefing.cpp` — the event's struct, what its bits and classes mean, the file
  written and read.
- `src/sim/DebriefingLog.h`, `src/sim/DebriefingLog.cpp` — the events a flight keeps (`LoadOptions::debriefing`, beside
  the world; null: none), what each holds of its object. No step reads it.
- `src/data/FlightNotes.h` — what a flight keeps beside the file.
- `src/data/DebriefingSummary.h`, `src/data/DebriefingSummary.cpp` — the summary: the end, the weapons, the losses, the
  course's lines.
- `tests/unit/data/DebriefingSummaryTests.cpp`, `tests/unit/data/DebriefingSummaryGameTests.cpp` — the summary on made
  events; the recorded debriefings against another count.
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
| 8 | 16 | its class (`data::DebriefingClass`): `0x3001` a ground object, `0x3005` the player, `0x3006` an AI aircraft, `0x3007` a missile, `0x3008` a bomb, `0x300F` a shell or a rocket, the ground units' eight, ... |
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
the flight as a new mission; this program has no such "save". It keeps the hits and the craters
(`weapons.md` "Hits"), as the trace compares them.

## Beside the file

What this program's page needs and the file does not have, kept in `data::FlightNotes` when the flight is given room for
it (`FlightSetup::notes`; the menu's flights). `DebriefingLog` fills it; the file is byte for byte the same with it and
without it, and no step reads it.

| What | When it is kept |
|---|---|
| the clock at the flight's start and end; whether the player's aircraft is in the air, on the ground or lost at the end | the start, the end |
| the player's take-offs, landings and ejection | a step after which the aircraft is off the ground, or on it, and stays so for 3 s; so no bounce is one. At the flight's end the last change counts at once. Counted from the step the player's aircraft is placed: a flight that comes later in the air did not take off |
| what a guided weapon was let go at | its event `0x44` |
| the id and the place of a ground object hit | its event `0xA` or `0x22`: many have no id there |
| the mission's marked targets and whose they are | the mark set (`mission.md`), here or by the other computer |
| the callsigns of the other players' aircraft | each second of a network game, and its end |

## The summary

The ids of the events go round in a long flight (12 bits; a busy one gives 4,096 in 17 to 45 minutes), and one is
given again whether its object is still there or not: the summary keeps the released objects of an id apart from the
aircraft, ground objects and units of it, so a shell that comes with the id of an aircraft still flying does not take
its place (who let something go is never a released object; who did a hit is the one of the two that came later).

`data::DebriefingSummary::make`, of the events, the notes and the names' table of the player's `SU27.EXE` (which kinds
are ships, aircraft, units). Without the notes it says as much as the events do.

- **How it ended for the player**: shot down (destroyed by a weapon, whose and which), destroyed by a weapon of its own
  or by another aircraft's explosion, crashed (went off undestroyed; with the weapon that had hit it last before),
  ejected (left while nothing had destroyed it), landed, on the ground without a take-off, in the air. The seat that
  leaves a destroyed aircraft changes none of the first four; it is said beside them.
- **The player's side** (`playerSide`): that of the last aircraft of his that came into the world.
- **The player's weapons** by type: how many were let go, how many of those did damage (a weapon once, whatever it
  met; one that struck only the remains did none), what they destroyed. A store jettisoned is none.
- **The losses** by side and group (aircraft, ground units, ships, objects): each object once, destroyed or damaged. An
  aircraft that went off is destroyed. An aircraft parked is an aircraft; a radar, a launcher or a vehicle is a ground
  unit; what no mission can place (a bridge, a house) is an object, mostly of no side. An object without an id is known
  again by its place (in the map's units of 8) and kind: also a ship or a vehicle hit again while its destruction goes
  on, which the file has as another, of no side (`weapons.md` "Hits"). The marked targets are counted again apart, with
  how many there were.
- **The course**, a line for what belongs together: a guided weapon with its target and its result, at its launch;
  bombs, rockets and rounds of one shooter within 3 s of each other; guided weapons of one shooter at one target that
  all did nothing, within 60 s of each other; an aircraft lost by no weapon; the player's take-off, landing and
  ejection. No line: what comes into the world, an aircraft that leaves it alive, others' bombs, rockets and rounds
  that met nothing.

### The original's debriefing

**Verified** 2026-12-26: the editor's Flight, Debriefing (`SU27.EXE`) shown the recorded files of `CAS_1`, `CAS_3`,
`SHIP1`, `GATTACK4` and `SWEEP1` (a copy of the game, on a desktop nobody sees). A line for each hit and for each
missile that met nothing: the time of the launch, the initiator, the weapon, the status (`hit` damaged, `destroy`,
`kill` of an aircraft, `miss`), the target, its side and category; below them the aircraft, SAMs, ships and radars
destroyed and lost. The summary has the same launches with the same results (the last four lines of `SHIP1` and the last
of `CAS_1`, below the window's edge, were counted, not read). It says more: a missile destroyed on its way (`miss`
there), one still flying at the end (no line there), a crash (`SWEEP1`: no line and no aircraft lost there), the objects
of no side (in no number there); an aircraft that destroys itself is its side's loss (`CAS_3`: one destroyed there).

## Where this program writes it

- **`--debriefing <file>`** (`reborn`, with a window or without, and `reborn-headless`): there, at the flight's end; a
  flight stopped by `--steps` as it stands then. The Symbian headless program refuses the option.
- **The game on Symbian** keeps the file's bytes in the flight's memory for its page and writes no file.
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
  of event; the limit; the notes, a bounce among them, and the same events without them.
- `tests/unit/data/DebriefingSummaryTests.cpp` (every platform): the summary on made events: each end, the lines put
  together, a target hit many times, the marked targets, another player's aircraft. `DebriefingSummaryGameTests.cpp`
  (`REBORN_TRACES_DIR`): every recorded debriefing beside the references, M6g's too: the weapons let go and those that
  hit, the losses and the missiles told equal a count made straight over the events.
- `tests/unit/fsimcode/HitsOriginalTests.cpp` (Windows x86, with the game): the events of its 5,000 scenes of explosions
  and destructions, and 200,000 events of objects of every class added, hit and removed, against the original's own.
