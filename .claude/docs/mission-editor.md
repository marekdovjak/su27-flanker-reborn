# The mission editor

## Overview

This program's own mission editor (M9). Built (2026-12-26): the mission edited without a window (the document, its
history, the commands, the checks), on `data`'s reader and writer; the map and its page: things looked at, selected,
moved, copied, deleted, the mission saved, flown and back. **Planned**: new things and every value changed in the
panels (`.claude/plans/m9-editor-plan.md` steps 16 to 19). It must save what the original opens, and never lose or
change a group's weapons unasked.

## Scope

Owns: `src/editor/`. Does not own: the file's format, its reading and writing (`mission.md`), what the original's
editor does (`editor.md`), the menu and its ways into the editor (`menu.md`), the elements it is made of (`ui.md`),
the ground's picture (`render-map.md`).

## Key Files

- `src/editor/MissionDocument.h`, `src/editor/MissionDocument.cpp` — the document: the head, the texts, the records in
  their order, the selection, the history; `Command`, one step of the history.
- `src/editor/Commands.h`, `src/editor/Commands.cpp` — what is done with the things: move, delete, add, copy, paste, a
  group's numbers, weapons and route, units, marks, failures, the weather, the head, the texts.
- `src/editor/MissionChecks.h`, `src/editor/MissionChecks.cpp` — what is wrong before a flight.
- `src/editor/MapCamera.h`, `src/editor/MapCamera.cpp` — where a place of the map is seen on the page and back.
- `src/editor/EditorPage.h`, `src/editor/EditorPage.cpp` — the page: the bar, the strip, the panels, the map's marks,
  the pointer on the map, the questions.
- `src/app/EditorWindow.h`, `src/app/EditorWindow.cpp` — the editor in the menu's window: the map read, the files, the
  work not saved, the flight's copy, the right button, two fingers, the keys with Ctrl.
- `src/editor/CMakeLists.txt` — the library.
- `tests/unit/editor/MissionDocumentTests.cpp` — the document, also on the game's own missions; the desktop.
- `tests/unit/editor/EditorPageTests.cpp` — the camera and the page by made input, over hills written there.
- `tests/tools/EditorFlights.cmake` — the program's editor used by a script (`app-window-editor`).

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

## The page

`EditorPage` is built as every page of `ui` and says what the application is to do (`EditorAction`); it opens no file.

- **The bar**: the way back, the mission's title with a dot while it is not saved, undo and redo, copy and paste, MORE
  (the map's view, select all), SAVE, FLY. The time, the weather and the briefing are dim until step 17.
- **The strip** at the left: SELECT; the kinds of new things are dim until steps 16 and 17.
- **The panel** at the right: of a flight three tabs (its aircraft, its weapons and fuel, its route a point at a
  time), of a unit its side, skill, course and reach, of nothing the mission's counts and what the checks found. The
  values are only read until step 16. The arrival at a point is the original editor's (`editor.md` "The route").
- **The status line**: the place under the pointer in kilometres north and east of the map's middle, its ground's
  height, the view. The game's data name neither degrees nor the airfields, so there are none here.
- **The marks**: the player's side blue, the others red, what is selected yellow. A route's points are shown for the
  flight in hand alone. A ring is the farthest reach of an air defence unit's weapons.
- **FLY** with a grave fault says which and does not fly. Leaving with work not saved asks.

## The map

- **Two views** straight down: with perspective (55° across, hills lean outwards) and without. The switch keeps the
  middle and the zoom; it is the setting `editor-map`, also under MORE. The camera never goes into a hill.
- **The first view**: all of the mission's things; in a mission with nothing in it Crimea across the picture
  (`MapCamera::showCrimea`; Marek, 2026-12-26), nearer than the original's editor starts (`editor.md` "The map"). In both
  the middle lies so far south that the map's end north of Crimea, 163.8 km from the middle, is not seen. ALL leads back
  to it.
- **A place pressed is the ground seen there**, hills and all (`MapCamera::toGround` goes along the look until it meets
  the ground the simulation has); the marks stand on that ground. So a point put down in one view is at the same place
  in the other.
- **One finger or the left button** moves the map; only what is selected already can be dragged, so a finger that means
  the map moves nothing. A thing goes by the way of the pointer and does not jump under it. A whole drag is one step of
  the history.
- **A tap** selects; several things in one place are asked about; a tap on nothing lets go.
- **Two fingers or the right button** hold the ground under them and zoom; the wheel zooms at the pointer. A second
  finger takes back what the first had begun to drag.
- **The keys**: Ctrl (on a Mac Command) with Z, Y or Shift+Z, C, V, S, A. Everything is on the page too.

## The files

- A mission of the game is opened **as a copy**: its first SAVE asks for a name (plain letters, digits, spaces, `-`,
  `_`) and writes `missions` of the user's folder; one of that name there is replaced only after a question. The
  player's own is saved where it is, in a folder of `missions` too. Written beside and then renamed: a full disk leaves the old one whole.
- **The work not saved** is kept in `editor/unsaved.mis` and `unsaved.txt` (whose it is) of the user's folder, a moment
  after each change and when the program is put aside, since a tablet may end it then. The editor's next start opens it,
  also when another mission was asked for, and says so. Saved or left without saving it is deleted.
- **FLY** flies a copy (`editor/flight/<name>`), so what is not saved can be tried; then `menu.md` "The pages" leads
  back.

## Tests

`editor camera: ...`, `editor page: ...`: a place pressed and seen the same at every zoom in both views, a waypoint
dragged over hills landing at the same place in both, one step back for a drag, two fingers, the questions, the first view of a mission
with nothing in it at three windows' shapes.
`app-window-editor`: a game's mission saved as it is is the same file, flown from the editor its trace is the mission's
own; a waypoint moved, taken back, saved; work left waits in the next start; the game's folder unchanged.
`tests/unit/editor/MissionDocumentTests.cpp`: random changes of every kind, undone and done again, on a mission of the
test's and on every mission of the game folder: all taken back give the file's bytes, all done again the last ones,
each group's weapons the same bytes throughout, and what is written opens; saving, the tail, a damaged file, the
selection, a drag, the numbers' end, a route's start, the weapons' command, copying between two documents, the checks.
