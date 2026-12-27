# M9: the start menu, then the mission editor

What comes up when the game starts, on every device, and to which every flight returns; then a whole mission editor on
Windows, the Mac and the iPad, for a mouse and for fingers (Marek, 2026-12-25). What is still to do and how each step
is checked; what is learned goes into `.claude/docs`, what is done gets one or two lines here. Decisions:
`decisions.md`; the libraries: `architecture.md` "The libraries".

## Status
_Last updated: 2026-12-27_

- **The survey done** (2026-12-26): the community's tools, Flanker 2.0 and 2.5, DCS World. What is taken over is in
  "What it is" below.
- **1 done** (2026-12-26): any setting written into `reborn.ini` in its place (`app.md` "The settings").
- **2 done** (2026-12-26): the setting `callsign` and `playerCallsign` (`app.md` "The callsign"); no flight reads it
  until M10's line does.
- **3 done** (2026-12-26): typed text, the keys that edit it and the clipboard in `platform` (`platform.md` "Typed
  text"); the iPad's keyboard is tried in step 10.
- **4 done** (2026-12-26): the menu's library with the list's data, the missions' and tracks' lines read in parts, the
  search and the order (`menu.md`); shown from step 5.
- **5 done** (2026-12-26): the libraries `ui` and `render_ui` (`ui.md`), with letters of their own; the touch controls'
  drawing and letters stay as they are.
- **6 done** (2026-12-26): the program starts in the menu: the first page, the missions, the recordings played, each
  flight and back; `--menu-script`, `app-window-menu` (`menu.md`).
- **7 done** (2026-12-26): the page after a flight, a recording watched from it, the player's own deleted after a
  question (`menu.md`).
- **8 done** (2026-12-26): the settings' pages, each change written at once (`menu.md` "The settings"); the levels
  measured on the notebook in a hidden window (`verification.md`). Left: fullscreen there, and the iPad (step 10); the
  map's perspective comes with the editor.
- **18, the debriefing, done** (2026-12-26): its page after every kind of flight (`menu.md` "The debriefing",
  `debriefing.md` "The summary"); tried by Marek on the iPad.
- **18, the encyclopedia, done** (2026-12-26): 136 objects with their models and `TECH.DAT`'s texts, from the menu and
  from the editor's INFO (`encyclopedia.md`). Left: a look on the iPad and the iPhone (step 19).
- **12, the reading part, done** (2026-12-26): `editor.md`, and the head and the weather in `mission.md`. Left: a
  mission saved by the original before and after one change (it needs the original run), what is "Not known yet" there.
- The sketches are with the developer, not in the repository; approved by Marek 2026-12-26 (`decisions.md`).
- **13 done** (2026-12-26): `data::MissionWriter`; 217 missions the same byte for byte, the copies fly the same
  (`mission.md` "Writing a mission").
- **14 done** (2026-12-26): the library `editor`, without a window (`mission-editor.md`). A group has at most 4 aircraft
  there, not 8: the bytes after the fourth pilot are the fuel. Left for the map's steps: the airfield a take-off
  belongs to, the ground's height under a moved unit.

- **11 done** (2026-12-26): one window, the live background, the network game's page (`menu.md`). A game between two
  real devices flown by Marek the same day.
- **9 done** (2026-12-26): the phone's pages (`menu.md` "The phone"), seen in the simulators; `chooseFromList` is gone.
  Left: the iPad and the iPhone in hand.
- **10 done but for the trial** (2026-12-26): `Ui::textArea` (`ui.md` "Fields of text"), 8,000 letters in the simulators.
  Left: Marek types on the iPad (a script's `write`), then the decision about the elements.
- **15 done** (2026-12-26): the map (`render-map.md`), the page and the whole circle (`mission-editor.md`); used by
  Marek with the mouse and on the iPad, what they found is mended. Left: several things selected by a box.
- **16 done** (2026-12-26): a new flight, its values, route, loads and fuel (`mission-editor.md` "A
  flight", `editor.md`). The rules change nothing in the 650 flights of the game's missions.
- **17 done** (2026-12-26): units, objects, targets, the time and the rules, the failures, the
  weather, the briefing (`mission-editor.md` "Units, objects and targets", "The mission itself").
- **20 done but for the iPad** (2026-12-26): the map's own objects (`render-map.md` "The objects"). Left: the frame's time
  on the iPad.
- **19 done but for the iPad and the iPhone** (2026-12-27): Windows, Linux, the Mac and Symbian in the emulator
  built and tested (not Android, nor the Symbian phones), the frame times (`verification.md` "Performance"), the docs,
  the readme and the page. Left: Marek's look at both devices (the encyclopedia, the debriefing on the iPhone, the
  map near a town).
- **Open**: the same change made in both editors (a mission saved here opens, is saved and flies in the original:
  `editor.md`, 2026-12-26); the editor on Android; a question before the old recording behind a mission is
  lost (now the mission's panel says it); values that take their time by single presses, such as a start an hour later.

## What it is

- **The menu**: Continue (the mission flown last; at the first start First flight, `T_FREEF.MIS`), Missions,
  Recordings, Mission editor (not on the iPhone and Symbian), Network game (once M10 is there), Settings, Quit (not on
  the iPad and the iPhone). The first button always leads straight into the aircraft.
- **The missions** by their content, not by their file's name: the title, the time of day, the side, the player's
  aircraft and how many fly with it, the briefing beside the list; a search.
- **After a flight**: Fly again, or back to where it was started from.
- **Four pages of settings** (Picture, Sound, Controls, Game), about 15 of them; every other stays in `reborn.ini` only.
- **The editor**: the map over the whole window, the kinds of objects on the left, one panel of what is selected on
  the right. A step back and forward from the first version on, copy and paste (between missions too), a flight by one
  button and back to the same place.
- **Later**: campaigns, a pilot's log, an instant fight, random missions, keys chosen by the player. **Never**: triggers
  and scripts (the mission's file has no place for them), an editor on a phone.
- **The program's own elements** (buttons, lists, fields) over `render/gl`, the same for the menu and the editor;
  nothing is downloaded. Dear ImGui stays the way out if the long text does not work out on the iPad (step 10).
- The windows' words are English, the program's own; no text, icon, table or picture of `SU27.EXE` (`original.md`).

## The steps at a glance

**No look** marks what needs neither the sketches nor a decision about them, so it can be built at once.

| Step | What | No look | Needs |
|---|---|---|---|
| 1 | A setting written into `reborn.ini` | yes | - |
| 2 | The callsign in one place | yes | 1 |
| 3 | Typed text in `platform` | yes | - |
| 4 | The list's data | yes | - |
| 5 | The elements and the letters | | the sketches |
| 6 | The menu, the missions, a flight and back | | 1, 4, 5 |
| 7 | After a flight; the recordings | | 6 |
| 8 | The settings' pages | | 1, 2, 3, 6 |
| 9 | The menu on the iPad and the iPhone | | 6 to 8 |
| 10 | A long text on the iPad | | 3, 5, 9 |
| 11 | One window for the menu and the flight | yes | 6, M10 in `main` |
| 12 | `SU27.EXE` mapped | yes | - |
| 13 | A mission written | yes | its version's rule: 12 |
| 14 | A mission edited, without a window | yes | 13 |
| 15 | The editor's first whole circle | | 5, 6, 10, 14 |
| 16 | The aircraft whole | | 12, 15 |
| 17 | The other objects and the mission | | 12, 15 |
| 18 | The debriefing; the models and the encyclopedia (done) | | 7, 15 |
| 19 | Everywhere | | all |

Three lines can go side by side: 1 to 4, then the menu (5 to 10); 12; 13 and 14. Steps 1 and 2 touch the same file and
go one after the other.

## Beside the network game (M10)

M10 changes `src/app` too (`CommandLine`, `Main.cpp`, `Start.cpp`, `WindowFlight.cpp`, `Flight.cpp`, `FlightTouch`). So
until it is in `main`:

- M9's code of the application lies in new files; in the old ones it takes one call in `Main.cpp` (step 6) and the
  sources' list in `src/app/CMakeLists.txt`. `CommandLine` gets one option for the tests (`--menu-script`), as a block
  of its own. `Start.cpp`, `WindowFlight.cpp` and `Flight.cpp` stay as they are; what needs them waits for step 11.
- **The callsign has one place** (step 2): `playerCallsign` in `src/app/Callsign.h`, the order `--callsign` (M10's
  option), the setting `callsign`, else empty, which means `su27.ini`'s as the simulation reads it today
  (`GameData::callsign`). M10's one line that hands `options.callsign` to the flight's setup takes this function
  instead; the length and the letters allowed are checked by one function for both.
- The menu's Network game is one entry that calls what M10 gives (its step 7, "a window for it"); without it the entry
  is not there.

## First, without a look

1. **A setting written into `reborn.ini`**: `setGameFolderLine` made general: one setting's line set by its name, every
   other line byte for byte; a setting put back to its default becomes the comment again, so a later default reaches
   the player (`app.md` "The settings"). The file's own values read apart from the command line's above them, so that
   an option of one start is never written.
   *Files*: `src/data/ProgramSettings.*`, `src/app/Settings.*`.
   *Check*: unit tests: every setting set and read back, the lines' ends, a file of version 1, a setting named twice, a
   text that does not fit; the game folder's tests as they are.
2. **The callsign in one place**: the setting `callsign` (at most 10 characters, none by default) and
   `playerCallsign`, as above.
   *Files*: `src/data/ProgramSettings.*`; new `src/app/Callsign.*`.
   *Check*: a unit test of the order and of the names refused. No test's flight sets it, so every track recorded by
   the tests stays the same.
3. **Typed text in `platform`**: an event with the text typed (UTF-8), text input started and stopped for a field at a
   place of the window with its kind (text, several lines, a number), whether the system's keyboard is up, the
   clipboard's text. SDL gives all of it; on the iPad it moves the window's view so that the field stays above the
   keyboard (**read** in SDL 3.4.22's source, not tried).
   While no field is open nothing changes: a flight's keys come as before.
   *Files*: `src/platform/Platform.h`, `src/platform/sdl/Platform.cpp`.
   *Check*: `tests/gl/EventTests.cpp`: SDL's events handed in and read back, letters of two and three bytes, nothing
   without a field; the keys' tests as they are; on the iPad in step 10.
4. **The list's data**: a mission's line (the title, the briefing, the clock, the side, the player's type and number
   of aircraft, whether it is a mission, a track or damaged) from the file's bytes, without the whole file staying in
   memory; then the list: the folders (the game's `MISSION` and what lies below, the user's missions and tracks),
   sorting, the search, the mission flown last. The type of the task only once step 12 says what its numbers mean.
   Portable and without a window, so that Symbian can use it.
   *Files*: new `src/data/MissionSummary.*`; the new library `menu` (`src/menu/MissionList.*`;
   `cmake/RebornLibraries.cmake`).
   *Check*: unit tests on made files; the game test: all 221 missions and 124 tracks of the developer's folder, the
   four damaged named as damaged, the time it takes (the list must not make the start wait: else read in parts between
   pictures).

## The menu

**Done when** the program starts in the menu on Windows, the Mac, the iPad and the iPhone, a mission is flown from it
and ends in it, the settings are changed there, and the docs agree with the code.

5. **The elements and the letters**: a button, a switch, a choice, a slider, a number with − and +, a list that a
   finger scrolls and that runs on, a line of text, pages and panels; laid out in points within the safe edges, used
   by the mouse, fingers, the keyboard and a gamepad's cross. They give shapes, as the touch controls do, and know no
   GL. The letters: strokes of this project's own, small letters and the Latin accents too; many letters at once are
   drawn from a one-channel texture made of the strokes at the display's scale. A page is drawn again only when
   something of it changes.
   *Files*: the new libraries `ui` (`src/ui/`) and `render_ui` (`src/render/ui/`).
   *Check*: unit tests of every element by scripted pointers and keys, of the layout at six window sizes, a finger's
   size kept; the painter's GL tests in GL 3.3 and OpenGL ES 2.0; the touch controls' pictures as before.
6. **The menu, the missions, a flight and back**: the first page, the missions' list with the briefing and Fly, the
   flight in its own window as today, then the menu again on the same line. With a mission on the command line all
   stays as it is; the file dialog's loop stays for `--dialog-answers` (the test `app-window-start`).
   The mission flown last is kept in a file of its own in the user's folder, not in the settings.
   *Files*: `src/menu/`; new `src/app/MenuWindow.*`; one call in `src/app/Main.cpp`; `--menu-script` in `CommandLine`.
   *Check*: `app-window-menu`: a hidden window, the menu used by a script, a mission flown twice and a track played
   from it, the traces the same byte for byte as flown from the command line; Continue at the next start; a mission
   that is gone or damaged says so.
7. **After a flight; the recordings**: Fly again or Back; a flight that failed says why. The recordings (the user's
   and the game's) with Play and, for the user's own, Delete after a question. Whether the flight is kept as a
   recording is the setting's.
   *Files*: `src/menu/`, `src/app/MenuWindow.*`. *Check*: the script of step 6 goes on through both.
8. **The settings' pages**: Picture: the picture, fullscreen, the detail in three levels (which set `ground-distance`,
   `object-distance` and `detail` together; other numbers in the file show as Custom and are left alone),
   antialiasing, the field of view. Sound: the style, the volume. Controls: the joystick, its axes turned round, the
   gamepad, the touch controls, the outside view by the mouse. Game: the game's folder (Windows, the Mac), the
   callsign, each flight recorded; the editor's map without perspective (the default) or with it, where there is an
   editor (not on the iPhone; `decisions.md` 2026-12-26). Every change is written at once by step 1 and holds from the next flight on. What a
   device has not is not shown.
   *Files*: `src/menu/SettingsPages.*`, `src/app/MenuWindow.*`.
   *Check*: each page by the script, `reborn.ini` read back, the player's own lines and comments the same; the low
   and the middle level measured on this notebook and the iPad.
9. **The menu on the iPad and the iPhone**: one column on the phone, the briefing as a page of its own; back by a
   button, never only by a gesture. The list of files of `platform` (`chooseFromList`) is then used by nothing and goes.
   *Files*: `src/menu/`, `src/ui/`, `src/platform/sdl/FileList.*`. *Check*: the simulators, then Marek's iPad and
   iPhone in hand.
10. **A long text on the iPad**: a field of many lines with the cursor, the selection, copy and paste, a finger's
    scrolling, with the system's keyboard and with a real one, tried with a briefing of 8,000 characters (the game's
    longest is 8,323).
    *Files*: `src/ui/TextArea.*`. *Check*: unit tests; Marek types and corrects a text on the iPad.
    **Then decided**: good, and the editor uses the program's own elements; else Dear ImGui for the editor (its download
    is Marek's to allow), the menu stays as it is.
11. **One window for the menu and the flight**, once M10 is in `main`: the flight takes the menu's window instead of
    opening its own, so nothing flashes between them and fullscreen stays.
    *Files*: `src/app/Display.*`, `src/app/WindowFlight.*`, `src/app/Start.cpp`. *Check*: every `app-window-*` test;
    the independence tests; many flights in a row leave no GL object and no memory behind.

    **The menu's background live, drawn by the engine** (Marek's wish, 2026-12-26), in the same step: a Su-27 parked on
    the runway, buildings and radars behind it, the aircraft in the free part right of the buttons; the radars turn, the
    time is the device's own and goes on. Not Marek's words but the plan's, to be changed for a better reason:
    - *The scene*: `MISSION/T_FTOFF.MIS` from the player's files, the outside view at heading -72, pitch -12, distance
      59 %, the modern picture; the view's axis moved right (`ModernCamera`, its centre), nothing stretched. The
      mission's clock (offset 8 of the head, 1/16 s since midnight) set in memory only, its aircraft the common Su-27 without a marking (`menu.md`); the player's file is never
      written.
    - *It comes in*: the menu shows at once with today's calm background, the scene fades in when loaded. The calm one
      stays for a mission missing, a scene that does not load, and a slow device. The other pages have the same scene,
      darkened as today.
    - *Quiet and cheap*: no sound, no status line, no controls; at most 30 pictures a second, none while the window is
      not seen. After a sleep the clock is set to the device's again.
    - *The setting* (live or calm) is in `reborn.ini` only, not on the settings' page.
    - *It never touches a flight*: with no room for two worlds at once it is dropped before a flight and loaded again
      after it.
    - *The phone*: where the aircraft has no room, a view chosen for the place there is.

    *Check*: `app-window-menu`'s traces the same byte for byte; the aircraft in its place and the mission not ended
    after an hour; the menu readable at midnight, in the morning, by day and in the evening; pictures of each and of the
    phone's; the cost of a picture on the notebook and the iPad.

## The editor

**Done when** Marek makes a new mission and changes one of the game's on Windows, the Mac and the iPad, saves both,
flies them and comes back to the editor; the original opens and flies what was saved; the docs agree with the code.

12. **`SU27.EXE` mapped**: the original's editor used by hand and its loading, saving and checks read. Into a new
    `.claude/docs/editor.md` and `mission.md`, each fact **read**, **verified** or **guess**:
    - the head's 23 bytes from `+0x0F` (perhaps the class and the password) and the version it saves;
    - the target marks (`0xC`), a flight group's tasks and extra values, the kinds of waypoints;
    - which weapons and fuel each aircraft may have, whether by whole loads only or station by station, and where the
      tables of loads and names lie in the player's file;
    - what it fills in by itself (height, speed, the time of arrival) and what it refuses.

    *Files*: docs only. *Check*: a mission saved by the original's editor before and after one change, compared, for
    every fact that lands in the file. The original is run on the developer's machine only when nobody is working at
    it.
13. **A mission written**: every record from structures; the text cut and coded as the original has it (the game's 221
    titles are all plain ASCII). What the reader does not know is kept as bytes. The four damaged files are opened to
    look at only; the tail of an old track after three missions is kept while the file is not changed, and said when
    it is.
    *Files*: new `src/data/MissionWriter.*`.
    *Check*: each of the 221 missions read and written without a change is the same byte for byte (the damaged ones
    refused); a copy written flies the same trace as its file with the same seed.
14. **A mission edited, without a window**: the mission as a document, each change a command that can be taken back and
    done again; select, move, add, delete, copy, paste between two documents; the checks before a flight (nobody is the
    player, a group without a route, more than the file's limits: 32 waypoints, 8 aircraft, 12 extra values).
    **A group's weapons are its bytes until the player chooses others**: they are shown, also when no known load
    matches, and never put right silently.
    *Files*: the new library `editor` (`src/editor/MissionDocument.*`, `src/editor/Commands.*`).
    *Check*: unit tests: random changes all taken back give the first bytes, all done again the last; every change of
    something else leaves the weapons' bytes.
15. **The first whole circle, early into Marek's hands**: open a mission, see it on the map, move a flight and a
    waypoint, save it into the user's missions, fly it, be back at the same place with the same selection. The map:
    the ground from above with the airfields, the routes and the signs of the objects (drawn for this project), the
    wheel to the pointer, the right button or two fingers to move it, buttons for both; the selected object alone can
    be dragged, so that a finger moving the map moves nothing else; a tap on several at once asks which. A flight from
    the editor takes a copy, so an unsaved mission can be tried; the work is kept in the user's folder all the time,
    since the iPad may end a program put aside. First to find out: the modern renderer's ground from straight above or
    a picture made of the map's blocks, whichever keeps 60 Hz from the whole theatre down to one airfield (the map
    F10's own picture is 640 x 480, too coarse for this). Both views are measured; a picture made ahead has to fit
    the perspective from high up too.
    **Two views** (Marek, `decisions.md` 2026-12-26): without perspective and with it, straight down at about 55°, from
    the same 3D data; the setting of step 8, also under More. The switch keeps the map's middle and its zoom. The
    point under the pointer or the finger is found on the real ground in both, not at the height 0 as in the original.
    *Files*: `src/editor/`, new `src/app/EditorWindow.*`, `src/render/modern/` or `src/scene/` by what is found.
    *Check*: `app-window-editor` by a script on made and on the game's missions; the saved file differs only where it
    was changed; the same waypoint placed in both views lands at the same place, in hills and at the picture's edge
    too; Marek with the mouse and on the iPad.
16. **The aircraft whole**: a new flight, its side, type, number, task, pilots and their skill, when and by what chance
    it comes; the route by taps, a point's action, height, speed and time; the weapons by whole loads with their
    weight, station by station too if step 12 finds that the original allows it; the fuel; the route's summary.
    *Check*: a mission made new here opened and flown by the original; the same change made in both editors, the files
    compared.
17. **The other objects and the mission**: air defence, ships, radars, still objects, target marks; the time and the
    day, the side, the title, the briefing, the weather, the failures, the skills and the toughness. A classified
    mission is opened and changed as any other, its class and password kept as they are (Marek, 2026-12-26). *Check*: as step 16's, each kind once.
18. **The debriefing, the models and the encyclopedia**: done (`menu.md`, `encyclopedia.md`).
19. **Everywhere**: the whole `ctest` on Windows x64 and x86, the Mac, the iPad and the iPhone; `tools/check.sh`; the
    frame times of the menu and the editor; `README.md` and the page with pictures of the editor (Marek, for the next
    release), the packages' texts and `CLAUDE.md`; the docs read against
    the code.
20. **The map's own objects on the editor's map** (Marek, 2026-12-26): the houses, trees, masts, hangars and bridges the
    flight shows, seen from above when the map is near; the original's editor draws them below a height of 10 km
    (`editor.md` "The map"). Under the mission's marks, never in the way of a tap. *Files*: `src/render/map/`,
    `src/app/EditorWindow.*`, the modern renderer's models used, not changed. *Check*: an object of the map at the same
    place in the editor and in the flight; pictures of an airfield and a town at three heights, on a PC and at the
    iPad's size; the frame's time with a town in view, on the iPad too.

## The rules of every step

- **The simulation does not change.** What touches `sim` or the missions' reader runs the simulation's gate
  (`verification.md`).
- **Fingers**: everything can be done on an iPad without a keyboard and a mouse. Nothing lies only under the right
  button, or only shows itself under a pointer at rest.
- **No numpad, no F-key needed**: every zoom and move by the mouse and by plain keys too.
- The game's folder is only read; missions go to `missions` in the user's folder.
- The menu does not know the editor: the application gives it the entry, or not.
