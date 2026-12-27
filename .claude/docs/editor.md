# The original's mission editor

## Overview

What `SU27.EXE`, the original's shell and mission editor, does with a mission: what it reads, checks, fills in and
saves, and where its tables lie in the player's own file. It is what the mission editor of this program
(`mission-editor.md`) has to agree with. State: read from the program (2026-12-26) and
compared with the 221 missions of the game folder; the editor itself was run only on three missions of this program
("A mission saved by this program") and for its debriefing (`debriefing.md`). **Read** unless marked; "compared"
means that every mission of the folder agrees.

## Scope

Owns: the original editor's behaviour and its tables. Does not own: the file's format (`mission.md`), what the
simulation does with a record (`sim.md`), the menu (`menu.md`), this program's own editor (`mission-editor.md`).

## Key Files

- `src/data/EditorTables.h`, `src/data/EditorTables.cpp` — the aircraft types, their loads and the weapons' names and
  weights, the object kinds' names and where each can be put, read from the player's `SU27.EXE`.
- `src/editor/FlightRules.h`, `src/editor/FlightRules.cpp` — these rules for this program's editor: the tasks, the
  loads, the fuel, the heights and speeds, what is put right in a route.
- `src/editor/MissionRules.h`, `src/editor/MissionRules.cpp` — the units, the weather and the failures for this
  program's editor.
- `tests/unit/editor/MissionRulesTests.cpp` — the missions' weather made again of its own numbers the same byte for
  byte up to the clouds' word, every unit of theirs one the lists have.
- `tests/unit/data/EditorTablesTests.cpp` — the tables from a file written there, and the player's own.
- `tests/unit/editor/FlightRulesTests.cpp` — the rules on the 650 flights of the game's `MISSION` folder: none of them
  changes anything there.

## What it opens and saves

- **Opened**: `FM10`, `FM11`, `FM12` and `FM15`, with the extra head or without one, and a recorded network game.
  Record types it knows: 1, 2, 8, 10, `0xC`, `0x15`, `0x16`; any other is walked past and so **lost at the next save**.
- **Saved**: always `FM15`, whatever was opened, with a head of `0x27` bytes; so every flight group gets its starting
  waypoint, 1 for a group of an older file. A track opened keeps its version and its step records behind the mission.
- 218 of the 221 missions are `FM10` and three `FM15` (compared): most were made by an earlier version of the editor.
- **The seed** (`+0x06`) is saved as 0 for a mission; only a track keeps its own.
- **The head's unread bytes** are the editor's: where its map stood, the mission's class and the password
  (`mission.md` "The head").
- **Not saved**: a group without waypoints, and one with a single waypoint unless its task is the ground alert, whose
  group then has just the one.
- A record's flag 2 marks what is selected on the map; it is taken off before saving.

## The class and the password

The mission's class (the head's `+0x0B`) is 0 not classified, 1 training, 2 a pilot's, 3 a squadron leader's, 4 a
general's. A class above 0 is given with a password of up to 8 characters, and decides what whoever opens the mission
may see and change: a set of permissions for each class (32-bit masks at `0x458530`). Classifying marks records with
the flag `0x10`: everything of the other sides; of the player's own side everything but, for class 3, the group with
the player, and for class 4, the groups and units. What the flag then hides or locks on the screen was not followed.
The password lies in the head scrambled, its length before it; the right one makes the mission unclassified again and
clears both. **It protects nothing**: the records are plain. An editor that keeps the head's bytes keeps the class and
the password.

## The map

- Drawn by the same kind of 3D drawing as the simulator's: a perspective camera looking straight down. Its place is
  three numbers, north, height and east (saved in the head, `mission.md`); the height, from 100 m to 500 km, is what
  the zoom changes. It starts 500 km above the middle of the map (0, 0), about 520 km across: Crimea; the menu's Entire
  Map is that view too (37 of the 52 missions of the game's `MISSION` folder are saved so).
- **The field of view**: half the width is 0x4000 at a distance of 0x7AE9, so about 55° across the width (the map F10
  in the flight has 90°).
- **The ground** is drawn with its shading; the map's objects only while the camera is below 10 km. Above that the
  ground's picture is kept and drawn again only when the view changes.
- **The point under the pointer** is where the ray from the camera meets the height 0; the ground's height is not
  asked for, so over hills it is beside what is seen there.

## The aircraft types

40 pointers at `0x45C670`: the 14 types in the order of the simulation's table (`data.md`), then the Su-27 again for
the numbers `0xE` to `0x27`. Addresses are the program's (its image starts at `0x400000`). A type:

| Offset | Size | What |
|---|---|---|
| `+0x00` | up to 12 | the name |
| `+0x0C`, `+0x0E`, `+0x10` | 2 each | the lowest, the usual and the highest speed, in 1/2 m/s (444 is 800 km/h), as a waypoint's (compared: the game's missions have the same numbers) |
| `+0x12` | 2 | the highest speed for its height, against the speed of sound (1024 = 1; the scale a **guess**; see "The route") |
| `+0x14`, `+0x16`, `+0x18` | 2 each | the lowest, the usual and the highest height, in m |
| `+0x1A` | 4 | the empty weight in kg (a **guess** by its use in the sum of the weights) |
| `+0x1E` | 4 | the full fuel in kg |
| `+0x22` | 4 | the range in km |
| `+0x26` | 2 | the tasks it can be given, a bit each |
| `+0x28` | 4 | the address of its loads |

## The tasks

A flight group's task (`+0x05` of its record), by its number: 0 none, 1 escort, 2 combat air patrol, 3 intercept,
4 ground alert, 5 close air support, 6 fighter sweep, 7 ground attack, 8 against radars, 9 a point target, 10 against
ships, 11 AWACS, 12 against a runway, 13 reconnaissance. Every group has a task its type allows (compared).

## The loads and the fuel

- **By whole loads only.** A type has a list of loads (`0x48` bytes each, an empty name ends it): the name (`+0x00`,
  up to 20), the tasks it is for (`+0x14`, 16 bits, a bit each), of them those it is the usual one for (`+0x16`, 16
  bits; compared: one load for each task but 0 of a type's list has the bit, and only for a task the load is for; what
  the editor does with it was not followed), 12 values (`+0x18`, 32 bits each). They are the
  group's **extra values**: the low 16 bits how many, the high 16 which weapon; a value for each station, 0 an empty
  one, the zeros at the end not written. The player chooses among the loads of the group's task.
- 2,304 of the 2,320 groups have a load of their task to the last value (compared). Of the other 16, 14 have no extra
  values at all and 2 a load that is in no list: the original keeps such a group's own values as they were
  read. So does an editor that must not lose a load: **the values stay the file's until the player picks a load**.
- **The weapons' names** are at `0x451CA0`, `0x14` bytes each by the weapon's number: the name (16 characters), the
  weight in kg (`+0x10`), the kind's flags (`+0x12`; `0x10` a gun). 51 of them, from 1.
- **The fuel** is chosen in tenths of the full fuel, 2 to 10 (a new group 5), and written in kg into the group's
  `+0x0C` (32 bits): every group of the folder holds such a tenth (compared).

## The skills

Four bytes from the group's `+0x08`, one for each aircraft: 0 to 3 from the lowest to the highest, 4 the player (only
the first aircraft of a Su-27's group, one in a mission), 5 a player of the network game. A new group's are 1.

## The route

The kinds of a waypoint (`WaypointRecord::kind`): 0 a turn, 1 take-off, 2 landing, 3 bombs, 4 a missile at a ground
target, 5 a missile at a ship, 6 rockets, 7 a loop's beginning, 8 its end, 9 the wingmen on, 10 the wingmen off, 11 the
height locked, 12 unlocked. What it puts right at each change and before saving:

- Take-off only as the first point, landing only as the last; elsewhere they become turns. Any other kind at the first
  point becomes a turn.
- **Take-off and landing** go to the nearest of six airfields, height and speed 0.
- **Another point**: a height up to 10 m with a speed below 10 (1/2 m/s) gets the type's usual height and speed; else the
  height is held between the type's lowest and highest and the speed between its lowest and the highest for the height.
  Heights are written in 1/32 m. How the highest is worked out was not followed; a **guess** that agrees with all
  points of the game's missions: the highest near the ground grown as the air thins, up to the type's part of the speed
  of sound there (a Tu-22M3's 583 becomes 778 at 12,000 m).
- **km/h into the file's 1/2 m/s** is cut down: 800 km/h is 444 (compared).
- A point's `count` is 0 in every mission; the simulation fills it.
- **The starting waypoint** is held between 1 and the last.
- **The time of arrival** is not in the file, only shown: the mission's clock and the group's start, each leg's length
  over its speed (300 for a speed below 190, in 1/2 m/s), 960 for a take-off and 3,840 for a landing in the clock's
  steps of 1/16 s (60 and 240 s; the units of the legs' share were not followed).

## The units and the objects

- **The object kinds** lie at `0x453A38`, 27 (`0x1B`) bytes each, by the kind (1 to 362): `+0x00` the ground unit
  type the kind is (8 bits), `+0x02` what it is (8 bits: 1 air defence, 2 a ship, 4 a radar, 8 an aircraft, `0x80`
  another thing, `0x10` it can be put into a mission), `+0x0E` the address of its short name, `+0x12` of its long one,
  `+0x16` its size (32 bits), `+0x1A` which part of the encyclopedia shows it (8 bits, **read**: `0x40` it is shown, with
  one of 1 air defence, 2 a ship, 4 a radar, 8 an aircraft, `0x20` a weapon; `0x40` alone a vehicle). What the
  encyclopedia says of a kind: `encyclopedia.md` "The texts".
- **What can be put** (compared: every kind in the missions is among them): 14 kinds of air defence, 13 ships, 2
  radars, 40 aircraft and 17 other things. As a thing that only stands there any of them, the first three too.
- **A unit's dialog**: the side, the kind (those of its sort), the heading, the skill, by chance. A standing object has
  no skill.
- **The record** (`mission.md`): the kind and its unit type, for a standing object the type `0xFF`; the flags `0x0C`,
  in every unit of the folder (what the two mean was not found; the simulator reads neither), and `0x40` by chance;
  the number 0; the height 0 in all 11,343 units of the folder (compared), the simulator puts them on the ground.

## The failures

Thirteen systems, each with a record of its own (compared: no record has two bits): `0x1` the radar, `0x4` the optical
sensor, `0x8` the missile warning, `0x10` the hydraulics, `0x20` the autopilot, `0x40` and `0x80` the left and the right
engine, `0x100` the pitot tube, `0x400` the helmet sight, `0x800` the flight control, `0x1000` the jammer, `0x2000` the
head-up display, `0x4000` the radar screen. Either at an exact time (`time` in steps, `upTo` 0) or at a random one up
to `upTo` (`time` 0). They are the player's aircraft's alone.

## The rules

The lowest and the highest skill hold every pilot and unit of the mission between them; the player's strength has four
levels (`damageLevel`, `mission.md`). Compared: 198 missions have no option set, 14 forbid the outside views, 7 have the
easy landing, 2 the map that shows everything; none has "fly on", which this program's simulation does not read either.

## The target marks

Record `0xC`: a place on the ground (its height 0) and a mode chosen as it is placed: a target to attack or one to
defend. 0 is to attack, 1 to defend: the order of the editor's names, and what the simulation does with it
(`mission.md`), agree.

## The weather

The player sets the temperature, the pressure, the wind high and low with its speed and direction, the turbulence and
the clouds; the editor keeps those in the record's bytes that the simulation does not read (`mission.md` "The
weather's own numbers") and works out what it reads. The formulas give the same numbers in all 74 weather records
(compared). A mission has one weather record at most: setting it takes the old one away (compared: 74 missions have one, 147
none).

## Limits and messages

- A route has at most 32 waypoints: a further one is not added, with no message.
- The messages found in its data speak only of files it cannot open, read or write, of the password, and of the
  joystick and the display. None speaks of a faulty mission: it puts such a one right without a word (above) or leaves
  it so. Texts in its resources were not looked through.

## A mission saved by this program

**Verified** 2026-12-26 with the original's editor and simulator, on three missions this program's editor saved: a new
one (a flight from a runway and back to it, air defence, an object, two ships, another flight, a target mark), a new one
whose player comes later, and a copy of the game's `T_CAS_1` (`FM10`, so written anew as `FM15`) with a unit deleted and
its own weather. The original's editor opens each without a message and shows what was put on the map; saved by it at
once, each file has the same bytes. How the original flies them: `verification.md` "Missions of our own editor".

## Not known yet

- Whether it limits the number of groups and objects.
- What the flags 4 and 8 of a unit mean, set in every one of the folder.
- The limits its weather's dialog holds the numbers to.
