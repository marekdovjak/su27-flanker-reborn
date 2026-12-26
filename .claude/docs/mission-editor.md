# The mission editor

## Overview

This program's own mission editor (M9). Built (2026-12-26): the mission edited without a window (the document, its
history, the commands, the checks), on `data`'s reader and writer. **Planned**: the map, the panels and everything
seen (`.claude/plans/m9-editor-plan.md` steps 15 to 19). It must save what the original opens, and never lose or change a
group's weapons unasked.

## Scope

Owns: `src/editor/`. Does not own: the file's format, its reading and writing (`mission.md`), what the original's
editor does (`editor.md`), the menu (`menu.md`), the elements it will be drawn with (`ui.md`).

## Key Files

- `src/editor/MissionDocument.h`, `src/editor/MissionDocument.cpp` — the document: the head, the texts, the records in
  their order, the selection, the history; `Command`, one step of the history.
- `src/editor/Commands.h`, `src/editor/Commands.cpp` — what is done with the things: move, delete, add, copy, paste, a
  group's numbers, weapons and route, units, marks, failures, the weather, the head, the texts.
- `src/editor/MissionChecks.h`, `src/editor/MissionChecks.cpp` — what is wrong before a flight.
- `src/editor/CMakeLists.txt` — the library.
- `tests/unit/editor/MissionDocumentTests.cpp` — all of it, also on the game's own missions; the desktop.

## The document

- **Each record is its bytes**, in the file's order, with an id of its own while the document is open. A flight group's
  are FM15's: one of an older file gets the starting waypoint 1 as it is opened, as the original's editor gives it. What
  a command does not mean to change stays the same byte, a record of a type nobody knows too (the original loses those).
- **Saved** (`save()`): while the document is where it was opened or last saved, the very bytes of that file; changed,
  written anew as `FM15` (`mission.md` "Writing a mission"), as the original's editor does. Changes taken back
  bring the file's bytes back.
- **The tail** some files have behind the mission (a longer track they were saved over) is kept while nothing is changed
  and lost at a save of a changed mission; `losesTail()` says so, for the editor to say. So is an extra head (no file of
  the game has one).
- **Damaged**: what the reader refuses is not opened; a file whose records run past its end (four of the game folder) is
  `readOnly()`: every command refuses.
- **A new mission** is an empty one at noon, the player's side Russia, the skills open, the original's map 500 km up.

## The history

- Every change is a `Command`: the changes it makes (a record put in, taken out, its bytes replaced, the head, a text)
  with the bytes before and after, and the selection before and after. `undo()` and `redo()` play them back. There is no
  limit to their number.
- A command that changes nothing leaves nothing. Commands of one kind one after another with the same number (`joins`,
  not 0) are one: a drag. They never join over a save or over a command taken back.
- A new command after one taken back drops what could be done again, and the file's place with it when it lay there:
  the document then counts as changed.

## The commands

- One that would break a limit of the file (a side above 4, a type above `0x27`, 32 points, 12 values of weapons) does
  nothing and says so. **A group has at most 4 aircraft** here, not the reader's 8: the record's bytes past the fourth
  pilot are the fuel. No mission of the game has more.
- **The weapons** (a group's extra values) are changed by `setWeapons` alone. A change of the aircraft's type leaves
  them; that they are no load of the new type is for the panel to show.
- **Moved**: whole things or a route's points, all by the same way, stopped where the first of them reaches the end of
  32 bits. Heights stay; the map's ground and the airfields a take-off belongs to are the later steps'.
- **Points** put in or taken out before the starting waypoint take it with them; it stays between 1 and the last. A
  group whose last point is deleted goes too.
- **Pasted** into any document, in the mission's order, each after the last of its kind. A mission has one player: a
  player's group pasted where there is one gets a computer's pilot of the highest skill.
- **The weather** is one: setting it leaves only the last record, the one that holds in the simulation (`sim.md`).

## The checks

`checkMission` names the faults and puts nothing right: nobody the player, a player's type he does not fly, more groups
with the player (the first is flown), a group without a route, more than 32 points, 4 aircraft or 12 values, a starting
waypoint outside the route; and, worth a word only, a group of one point not on the ground alert, which the original's
editor drops when it saves (`editor.md`).

## Tests

`tests/unit/editor/MissionDocumentTests.cpp`: random changes of every kind, undone and done again, on a mission of the
test's and on every mission of the game folder: all taken back give the file's bytes, all done again the last ones,
each group's weapons the same bytes throughout, and what is written opens; saving, the tail, a damaged file, the
selection, a drag, the numbers' end, a route's start, the weapons' command, copying between two documents, the checks.
