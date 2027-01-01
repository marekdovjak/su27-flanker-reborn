# The mission editor

## Overview

This program's own mission editor (M9). Built (2026-12-26): the mission edited without a window (the document, its
history, the commands, the checks), on `data`'s reader and writer; the map and its page: things looked at, selected,
moved, copied, deleted, the mission saved, flown and back; every kind of thing put on the map and its values changed;
the mission's time, rules, failures, weather, title and briefing; the way to an object's page in the encyclopedia.
It must save what the original opens, and never lose or change a group's weapons unasked. It is there on every device
but a phone (`menu.md`: the page of a touch device too low for it), so on the iPad and on an Android tablet (Marek,
2026-12-27); on the latter nobody has tried it by hand yet.

## Scope

Owns: `src/editor/`. Does not own: the file's format, its reading and writing (`mission.md`), what the original's
editor does (`editor.md`), the menu and its ways into the editor (`menu.md`), the elements it is made of (`ui.md`),
the ground's picture (`render-map.md`), an object's page in the encyclopedia (`encyclopedia.md`).

## Key Files

- `src/editor/MissionDocument.h`, `src/editor/MissionDocument.cpp` — the document: the head, the texts, the records in
  their order, the selection, the history; `Command`, one step of the history.
- `src/editor/Commands.h`, `src/editor/Commands.cpp` — what is done with the things: move, delete, add, copy, paste, a
  group's numbers, weapons and route, units, marks, failures, the weather, the head, the texts.
- `src/editor/MissionChecks.h`, `src/editor/MissionChecks.cpp` — what is wrong before a flight.
- `src/editor/MapCamera.h`, `src/editor/MapCamera.cpp` — where a place of the map is seen on the page and back.
- `src/editor/FlightRules.h`, `src/editor/FlightRules.cpp` — what a flight can be, by the original's rules
  (`editor.md`): used only on a flight the player changes.
- `src/editor/MissionRules.h`, `src/editor/MissionRules.cpp` — the weather's numbers, the systems that fail, the units
  and objects that can be put on the map (`editor.md`).
- `src/editor/EditorPage.h`, `src/editor/EditorPage.cpp` — the page: the bar, the strip, a flight's panel, the map's
  marks, the pointer on the map, the questions; `src/editor/EditorPanels.cpp` — the panels of all else: units, objects,
  marks, the mission's sheets, the briefing; `src/editor/EditorParts.h` — the numbers and words both write.
- `src/app/EditorWindow.h`, `src/app/EditorWindow.cpp` — the editor in the menu's window: the map read, the files, the
  work not saved, the flight's copy, the right button, two fingers, the keys with Ctrl.
- `src/editor/CMakeLists.txt` — the library.
- `tests/unit/editor/MissionDocumentTests.cpp` — the document, also on the game's own missions; the desktop.
- `tests/unit/editor/EditorPageTests.cpp` — the camera and the page by made input, over hills written there.
- `tests/unit/editor/FlightRulesTests.cpp` — the flights' rules, on the game's missions and on each type's new flight.
- `tests/unit/editor/MissionRulesTests.cpp` — the weather and the units, also of the game's missions.
- `tests/tools/EditorFlights.cmake` — the program's editor used by a script (`app-window-editor`).

## The document

- **Each record is its bytes**, in the file's order, with an id of its own while the document is open. A flight group's
  are FM15's: one of an older file gets the starting waypoint 1 as it is opened, as the original's editor gives it. What
  a command does not mean to change stays the same byte, a record of a type nobody knows too (the original loses those).
- **Saved** (`save()`): while the document is where it was opened or last saved, the very bytes of that file; changed,
  written anew as `FM15` (`mission.md` "Writing a mission"), as the original's editor does. Changes taken back
  bring the file's bytes back.
- **The tail** some files have behind the mission (a longer track they were saved over) is kept while nothing is changed
  and lost at a save of a changed mission; the panel says so while there is one (`hasTail()`), and a save over that file
  asks first ("The files"). So is an extra head (no file of the game has one), unasked.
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
- **The weapons** (a group's extra values) are changed by `setWeapons`, and by `setAircraft`, a whole flight's for
  another type. No other command touches them.
- **The player** is one: `setPlayer` gives whoever he was before a computer's pilot of the highest skill. The
  mission's side goes with his group, as the simulation sets it when it places him.
- A number (`joins`) makes what belongs together one step of the history: a drag and the airfield its take-off then
  stands on, several presses of one control.
- **Moved**: whole things or a route's points, all by the same way, stopped where the first of them reaches the end of
  32 bits. Heights stay. A take-off or a landing then goes to the airfield nearest to it (`FlightRules::settle`).
- **Points** put in or taken out before the starting waypoint take it with them; it stays between 1 and the last. A
  group whose last point is deleted goes too.
- **Copied**: whole things; a group of which only a point is in hand too.
- **Pasted** into any document (the application keeps the copies from one mission to the next), in the mission's order,
  each after the last of its kind. A mission has one player: a player's group pasted where there is one gets a
  computer's pilot of the highest skill. The page puts them beside where they were copied, and as much farther each time
  that a thing of the kind lies there already (`wouldCover`), so that none hides under another.
- **The weather** is one: setting it leaves only the last record, the one that holds in the simulation (`sim.md`).

## The checks

`checkMission` names the faults and puts nothing right. Grave ones (`isGrave`), with which FLY does not fly: nobody the
player, a player's type he does not fly, a group without a route, more than 32 points, 4 aircraft or 12 values, a
starting waypoint outside the route, a group of one point not on the ground alert, of which the simulation makes no
aircraft and which the original's editor drops when it saves (`editor.md`), a group on the ground alert with a route,
which the simulation flies at once (it waits only with a group of one point; a mission made elsewhere may bring one).
**The ground alert** is kept as the original's editor keeps it: the task chosen leaves the flight its first point
alone, in the same step of the history, and no point is added to such a flight. Worth a word only: more groups with the
player (the first is flown); the player's flight coming later than the mission begins, or by chance, which FLY asks
about ("A flight").

## The page

`EditorPage` is built as every page of `ui` and says what the application is to do (`EditorAction`); it opens no file.

- **The bar**: the way back, the mission's title with a dot while it is not saved, undo and redo, copy and paste, the
  time, WEATHER and BRIEFING ("The mission itself"), MORE (the map's view, select all), SHARE ("The files"), SAVE, FLY.
- **The strip** at the left: SELECT, BOX ("The map") and what can be put on the map: AIRCRAFT ("A flight"), AIR DEF., SHIP, RADAR,
  OBJECT, TARGET ("Units, objects and targets"). AIRCRAFT, the units and OBJECT are dim when the player's `SU27.EXE`
  cannot be read, all but SELECT and BOX in a damaged mission.
- **The panel** at the right: of a flight three tabs ("A flight"), of a unit, an object or a mark its values, of nothing the mission's counts and what the checks found, and ADD YOUR FLIGHT while nobody is
  the player. INFO beside the name of a flight, a unit or an object opens the encyclopedia at it (`EditorAction::Show`
  with the object's kind; a flight's by its aircraft type, `FlightRules::kindOf`). The editor stays open under that
  page: back from it the selection, the history and the map are as they were.
- **Deleted** by the button at the panel's foot, no key: on ROUTE the point in hand (DELETE POINT; the flight stays in
  hand at the point before), else the whole flight, the unit, the mark or all that is selected.
- **Escape** takes back a box being drawn, ends BOX or what is being put on the map, then closes the mission's sheet, then lets the selection go, then leaves
  as MENU does.
- **MENU** leads back to where the editor was opened from; on the first page its button is then the one in hand.
- **The status line**: the place under the pointer in kilometres north and east of the map's middle, its ground's
  height, the view. The game's data name neither degrees nor the airfields, so there are none here.
- **The marks**: the player's side blue, the others red, one of no side grey; what is selected has a yellow ring, its
  route is yellow. Under them lie a grid, its lines 1 to 100 km apart by the zoom, and the airfields' runways. A route's
  points are shown for the flight in hand alone. A ring is the farthest reach of an air defence unit's weapons; a line
  from what is in hand shows where it is turned to. A mark to attack is yellow, one to defend blue.
- **FLY** with a grave fault says which and does not fly. Leaving with work not saved asks.

## A flight

- **A new one**: AIRCRAFT, then a tap where it begins, then taps for its points until DONE. A tap on an airfield begins
  it with a take-off; at the route's end it lands there. While nobody is the player it is his (a Su-27); a later one has
  the type and the side last chosen. Two aircraft on patrol (or the first task the type can have), the usual load, half
  the fuel, the skill 1.
- **FLIGHT**: the type, the side, the task (those the type can have), how many (1 to 4), when it comes (`ui.md` "Numbers
  and times"), by chance, each pilot's skill. The first pilot of a Su-27's flight can be you, or another player of a network game.
- **Your flight begins with the mission** (Marek, 2026-12-26: his own was set to 13:28 in a mission of 12:00, and the
  flight began with a minute of a black screen; with anything else in the mission it had been 88, `app.md` "A flight
  that comes later"). So its time says "Starts at" and is the mission's time of day (`beginWithFlight`), and "By chance"
  is there only while the file has it, to be taken off. A file can have it otherwise: 11 of the game's 204 missions with
  a player do, by 0.5 to 16 minutes (compared). The mission's panel says so and FLY asks: start with me, as it is,
  cancel. Starting with him takes his wait off all of them: who came some time after him still does, who came sooner
  begins with him, and the failures' times go along.
- **Another's time written** earlier on the clock than the mission's is the next day's when that is at most half a day
  away (01:00 in a mission of 22:00), else at once (08:00 in a mission of 12:00).
- **Another type** comes with its own usual load of the task, the same tenths of its fuel, and its own heights and
  speeds where the route's are outside them. The list of types is where the player says so; one step back brings all
  of it back.
- **WEAPONS**: whole loads only, those of the task, with what hangs on the aircraft and its weight; the fuel by tenths,
  2 to 10; the weight at take-off. **What the file has stays until another is chosen**, first in the list and marked
  when it is no load of the task, also when the task changes. Only a flight made here since the mission was opened
  follows its task with the usual load, until another is chosen. The type's highest weight is in no table found, so
  the sketch's bar of it is not there.
- **ROUTE**: a point at a time: its action, height (steps of 10 m near the ground, up to 500 m high up; in hand 1,000
  m), speed (10 km/h; in hand 100) and arrival (10 s; in hand an hour, a minute, a second), each written too
  (`ui.md` "Numbers and times") and held to what the type can fly; the arrival changes the speed there. Take-off is offered at the first point, landing at the last.
  ADD POINTS puts further ones after the point in hand, before a landing. Under it the whole route, its time and the
  fuel at its end: an estimate from the type's range, the tanks it carries not counted.
- The arrival is the original editor's (`editor.md` "The route"); it is not in the file.

## Units, objects and targets

- **New ones**: a kind of the strip, then its list at the right with the side and the course, then a tap on the map for
  each, until DONE or another kind. The side is the other one's until another is chosen; the kind, the side and the
  course stay for the next. The names are those of the player's `SU27.EXE`.
- **OBJECT** is a thing that only stands there: vehicles and command posts, parked aircraft, also air defence, radars
  and ships that do not fight. No buildings: those are the map's own.
- **In hand**: the side, the skill and by chance (not of an object), the course by 10° (in hand by 90, or written), and the list of its sort: another
  kind takes its place. A launcher and its system's radar work only together, 5 km from each other at the most
  (`sim.md`): the panel says so of each. A ship on land is said to be there, not moved.
- **A target mark**: to attack or to defend. It is the simulation that finds what it means: the nearest thing that can be
  a target, 3 km away at the most (`sim.md`).

## The mission itself

- **Time and rules**: the time of day, by 10 minutes or written; the player's side (his flight gives it when there is one); the
  lowest and the highest skill, kept in order; how much the player's aircraft bears; the easy landing, the outside
  views, the map that shows everything. "Fly on" is not offered: nothing reads it here; the file's stays.
- **Your failures** (YOUR FAILURES under the rules): each of the thirteen systems works, fails at a time or within one;
  a time the list has not stays until another is chosen.
- **The weather**: none of its own, or the temperature, the pressure, two winds, three turbulences, the clouds and their
  height (2,000 to 4,000 m, what the simulation holds them to). Each number in hand goes by a larger step or is written.
  Only what follows from a number that was changed is
  worked out anew.
- **The title and the briefing** on a page over the map, one step of the history when it is left by DONE or Escape;
  CANCEL leaves the texts as they were. The file's letters are Western Europe's: another becomes a question mark, and
  the page says so.
- **Not here**: the day (the file has none, only the time), the class and the password (kept as they are; a classified
  mission is edited as any other, Marek's decision).

## The map

- **Two views** straight down: with perspective (55° across, hills lean outwards) and without. The switch keeps the
  middle and the zoom; it is the setting `editor-map`, also under MORE. The camera never goes into a hill.
- **The map's own objects** (houses, trees, bridges, runways; `render-map.md` "The objects") appear when the map is
  near. They are part of the picture only: a tap never chooses one, and the mission's marks, routes and rings lie over
  them.
- **The first view**: all of the mission's things; in a mission with nothing in it Crimea across the picture
  (`MapCamera::showCrimea`; Marek, 2026-12-26), nearer than the original's editor starts (`editor.md` "The map"). In
  both the middle lies so far south that the map's end north of Crimea, 163.8 km from the middle, is not seen, unless
  the mission's things reach there or lie very far apart. **+, − and ALL** at the map's side: nearer and farther about
  the middle, and the first view again.
- **A place pressed is the ground seen there**, hills and all (`MapCamera::toGround` goes along the look until it meets
  the ground the simulation has); the marks stand on that ground. So a point put down in one view is at the same place
  in the other.
- **One finger or the left button** moves the map; only what is selected already can be dragged, so a finger that means
  the map moves nothing. A thing goes by the way of the pointer and does not jump under it. A whole drag is one step of
  the history.
- **A tap** selects; several things in one place are asked about; a tap on nothing lets go. With Shift it adds the
  nearest thing to what is selected, or takes it away.
- **A box** selects several: with Shift a drag of the left button, wherever it begins, beside what is selected already;
  without a keyboard BOX in the strip, where a drag of one finger or the left button selects what is in the box instead
  (with Shift beside). In it is what is seen in it: a thing's own mark, a flight's its aircraft, by its place on the page
  (`EditorPage::inBox`), so hills and the view do not matter; a route's points are not caught. They have their rings while it is
  drawn. A box that caught something goes back to SELECT, so the next drag on one of them moves them all; one that
  caught nothing stays in BOX with nothing selected. A second finger, the right button and Escape take it back, the
  selection as it was. No step of the history.
- **While points are added** (ADD POINTS) a tap on a point of the route chooses it, and a drag then moves it, as
  otherwise; the next point comes after the one chosen. A tap on the airfield it began from, at the route's end, is the
  landing there.
- **Two fingers** hold the ground under them, move the map and zoom; **the right button** holds it and only moves the
  map; the wheel zooms at the pointer. A second finger takes back what the first had begun to drag; the program then
  cancels the first one's press, which the grab outlives.
- **The keys**: Ctrl (on a Mac Command) with Z, Y or Shift+Z, C, V, S, A. Everything is on the page too.

## The files

- A mission of the game is opened **as a copy**: its first SAVE asks for a name (plain letters, digits, spaces, `-`,
  `_`) and writes `missions` of the user's folder; one of that name there is replaced only after a question. The
  player's own is saved where it is, in a folder of `missions` too. A save that would lose **the longer recording behind**
  the file's mission asks: SAVE ANYWAY, SAVE AS NEW (the name's box; the file stays as it is) or CANCEL. Written beside and then renamed: a full disk leaves the old one whole.
- **The work not saved** is kept in `editor/unsaved.mis` and `unsaved.txt` (whose it is, and whether its
  file has a recording behind the mission, which the work has not) of the user's folder, a moment
  after each change and when the program is put aside, since a tablet may end it then. The editor's next start opens it,
  also when another mission was asked for (it then says so). Saved or left without saving it is deleted.
- **SHARE** gives on the mission's file (`sharing.md` "The pages"; Marek, 2026-12-27), so the work goes into it first: one
  that is no file of the player's yet asks for its name and is saved, one changed since it was saved asks whether to save
  the changes (DO NOT SAVE gives on the file as it was). The editor stays open as it is under the page SHARE, which leads
  back; what cannot be shared is told over the editor.
- **The name's box on a touch device** stays above the system's keyboard whole, with its buttons (`Ui::keepWithField`,
  `ui.md` "Fields of text").
- **FLY** flies a copy (`editor/flight/<name>`), so what is not saved can be tried; then `menu.md` "The pages" leads
  back. A flight that ended with an error is told over the editor.

## Traps

- **`src/data` is portable**: `EditorTables` includes only what `cmake/RebornLibraries.cmake` allows there (no
  `<vector>`, `<string>`, `<algorithm>`; the test `includes`), so a list is read into the caller's place and the vectors
  live in `src/editor`.
- **The directions**: the world's x is north and z east, `sim::Ground::height` takes z first; an object's heading goes
  against the clock (`courseOf`, `headingOf`), an airfield's with it.
- **A control's presses join** into one step of the history by `EditorPage::steps(item, point, what)`: a new control
  needs a `what` of its own, or it joins another's. A number that was written (`Ui::NumberResult::typed`) is a step of its
  own, and the presses after it another.
- **The weather's numbers come back** (`weatherOf`) from bytes the simulation does not read. Only `setWeatherValues`
  keeps both sides in step; never write one alone.
- **Clang says more than the Visual C++ build** (an unused capture is an error there): a step is built on the Mac before
  its commit. **With the Mac's display asleep** the window's tests stand still until their time is out (seen 2026-12-26
  with `app-window-editor`): `caffeinate -u -t 3` lights it, `caffeinate -d` keeps it on.
- **A script** (`--menu-script`, its words in `menu.md` "A script"): what `editor put`, `box`, `press` and `drag` touch must be
  over the map as it is shown, not under a panel. `drag` moves only what is in hand already.

## Tests

`editor camera: ...`, `editor page: ...`: a place pressed and seen the same at every zoom in both views, a waypoint
dragged over hills landing at the same place in both, one step back for a drag, two fingers, a box in both views and
taken back, the numbers in hand and written, the questions, the first
view of a mission with nothing in it at three windows' shapes. A mission made of nothing, a flight's every value, a load
chosen, another type, each taken back. Each kind of unit put and changed, the rules, the failures, the weather, the
texts, all taken back to the first bytes. A classified mission changed keeps its class and password.
`app-window-editor`: a mission made of nothing and saved flies from the editor as by itself, then with everything else a
mission can have, each kind once; a game's mission saved as it is is the same file, flown from the editor its trace is
the mission's own; a waypoint moved, taken back, saved; work left waits in the next start; the game's mission unchanged;
a flight copied in one mission and pasted into the next; a flight's error told once; given on by SHARE at once, after its question and as a copy that has to be saved first, back to the editor each time,
then deleted in the menu;
from a unit and from a flight to the encyclopedia and back, the same picture and the same bytes (each picture taken
twice, a second apart, the second kept: Apple's driver draws one of a program's first pictures a little differently, 142
pixels by at most 7 of 255). `tests/unit/editor/MissionDocumentTests.cpp`: random changes of most kinds (never the
weapons'), undone and done again, on a mission of the test's and on every mission of the game folder: all taken back
give the file's bytes, all done again the last ones, each group's weapons the same bytes throughout, and what is written
opens; saving, the tail, a damaged file, the selection, a drag, the numbers' end, a route's start, the weapons' command,
copying between two documents, the checks.
