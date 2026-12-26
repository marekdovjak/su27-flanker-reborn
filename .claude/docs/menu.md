# The start menu

## Overview

What a player sees before and after a flight: the missions and the recordings to choose from, the settings
(`.claude/plans/m9-editor-plan.md`). A person's start (`app.md` "The start") comes into it once the game's folder is
found, and every flight returns to it. Built: the first page, the missions, the recordings, a flight and what
comes after it, the settings. **Planned**: the debriefing's screen, one column on a phone.

## Scope

Owns: the library `menu`, the menu's window and the missions' folders read for it. Does not own: a mission's line made from its file's
bytes (`mission.md` "A mission's line in a list"), the settings file and how one setting is written (`app.md` "The
settings"), the start up to the menu (`app.md` "The start"), typed text and the clipboard (`platform.md` "Typed text"),
the elements and their letters (`ui.md`).

## Key Files

- `src/menu/` — the library `menu`: portable, no files, no window. `src/menu/MissionList.h`,
  `src/menu/MissionList.cpp`: the list of missions and recordings. `src/menu/Menu.h`, `src/menu/Menu.cpp`: the
  pages. `src/menu/SettingsPages.h`, `src/menu/SettingsPages.cpp`: the settings' pages. `src/menu/Words.h`: a short text put together without the heap.
- `src/app/MenuWindow.h`, `src/app/MenuWindow.cpp` — the menu's window: its input, the drawing, the flights started.
- `src/app/LastMission.h`, `src/app/LastMission.cpp` — the mission flown last, kept in a file.
- `src/app/MenuScript.h`, `src/app/MenuScript.cpp` — `--menu-script`'s lines read.
- `src/app/MissionFolders.h`, `src/app/MissionFolders.cpp` — the folders walked and the files read for the list.
- `tests/unit/menu/MissionListTests.cpp` — the list on made entries; every platform.
- `tests/unit/menu/MenuTests.cpp` — the pages used by made input, on made entries; every platform.
- `tests/unit/menu/SettingsPagesTests.cpp` — each control of the settings; every platform.
- `tests/tools/MenuFlights.cmake` — the program in its menu, used by a script (`app-window-menu`).
- `tests/gl/MissionFoldersTests.cpp` — the folders on made files, and the game's own with the time they take (in
  `reborn_gl_tests`, which has the application's sources and the platform).

## The list of missions

- **Where the files come from**: every folder of the game's folder, and `missions` and `tracks` in the user's
  (`platform.md` "The user's folder"). `*.MIS` is a mission, `*.TRK` a recording, in any case of letters. The
  user's are found first, so that a list that is full still has them; what did not fit is counted, never silent.
  Folders are followed eight deep.
- **An entry** is named for good by its place (the game's folder or the player's) and its path within it: so the
  mission flown last is found again wherever the folders lie on the disk.
- **Two passes**: the names at once, then each file's line, as many as fit into the time given: a part between two
  pictures, so the start waits for nothing. Until its line is read a mission is shown by its file's name, as is one
  without a title.
- **A damaged file stays in the list** with its reason; it cannot be flown. A file that cannot be read is one of them.
- **What is shown**: missions or recordings; all, the game's training missions (the original names them `T_*`), the
  game's others, the player's; the words searched for, each in the title or the path, A to Z in any case. The order:
  the title, the time of day or the folder; equal ones by the place and the path, so that the order is always the
  same.
- **The briefing** is not kept: it is read from the file when it is shown (`missionBriefingText`).

## The pages

`Menu` builds the page of one input (`ui.md`) and says what the application is to do: nothing, fly an entry, quit. It
opens no file and no window; a briefing it wants to show it asks for (`wantedBriefing`).

- **The first page**: the green button leads straight into the aircraft and has the keys at once: CONTINUE with the
  mission flown last, FIRST FLIGHT (`MISSION/T_FREEF.MIS`) when none was. Then MISSIONS, RECORDINGS, SETTINGS, and QUIT where a
  program ends itself (not on the iPad and the iPhone). Escape does nothing here, so that nobody leaves the program by
  one Escape too many. What is not built yet has no button.
- **The missions, the recordings**: the list at the left, the chosen one's briefing with FLY or PLAY at the right,
  above them whose files are shown and the search. NAME and TIME, pressed, are the order. Enter or a double press on
  a line flies it at once; Enter in the search goes into the list. A recording has its file's name as a second line,
  since many are made of one mission; a mission has it when another shown has the same title (the path when the file's
  name is the same too). A damaged one says why and has no FLY.
- **The same line stays chosen** by the place and the path when the files are found again after a flight, or the
  order and the filter change.
- **After a mission** (`MenuPage::After`; a recording played comes back to where it was started): FLY AGAIN, which has
  the keys, BACK TO THE MISSIONS (also Escape) on the mission flown, WATCH IT and the file's name with its length when
  the flight was recorded; DEBRIEFING is grey until its screen is built. The length is the recording's, to its last
  record (`mission.md` "Where a track ends"): what is flown after the last touch of the controls is not in it.
- **A recording deleted**: DELETE stands beside PLAY for the player's own only, never for the game's. It asks first;
  the keys are on KEEP IT. The line beside it is chosen then. A file that cannot be deleted says why.
- **The search** has a button that clears it, for fingers.
- **A message** (`tell`) lies over the page until it is read: a flight that ended with an error, with the log's last
  line as its reason.

## The settings

`SettingsPages` changes a copy of the settings as the file has them (`loadFileSettings`, never with the command line's
options) and names what changed; the application writes those lines alone and at once (`keepSettings`, `app.md` "The
settings"), a slider's when it is let go. They hold from the next flight on; only the full screen is also the menu's own
at once. A setting that cannot be written says why.

| Page | What |
|---|---|
| Picture | `renderer`; `fullscreen`; the detail; `antialiasing`; `field-of-view` (its slider in degrees, at 47 the setting's `original`) |
| Sound | `sound`; `sound-volume` in steps of 5 % |
| Controls | `touch`; `gamepad`; `joystick` and `joystick-invert`, an axis each; `outside-mouse` |
| Game | the game's folder; `callsign`; `record` |

- **The detail** is three levels of `ground-distance`, `object-distance` and `detail` together: low 4, 2, 2, medium 16,
  4, 4, high 64, 8, 8 (the defaults). Other numbers show as Custom and stay until a level is pressed. What the levels
  cost: `verification.md` "Performance".
- **What a device has not is not shown**: the full screen, the joystick and the game's folder on the iPad and the
  iPhone, the touch controls elsewhere.
- **Back to the defaults** is the page's alone; the game's folder stays.
- **The game's folder**: a chosen one is checked as at the start (`app.md` "The start") before it is kept; then the
  missions are its own. One that is not the game is named with what is missing, the old one stays.
- **The callsign** that cannot be one (`data::isCallsign`) is not kept, the last good one stays. No flight reads it yet.

## The window

`runMenu` (`MenuWindow.cpp`): the menu has a window of its own, closed before a flight and opened after it; the flight
opens its own as from the command line, so it flies the same. The files are found again before each opening (a flight
may have made a recording), and after a recording is deleted, their lines read about 6 ms at a time between two pictures. A picture is drawn after an
input, a change, while something moves (`Ui::moving`), and every half a second; else the loop sleeps.

One finger is the pointer, the others are not looked at. The gamepad: the directions and the left stick with a
repeat, South presses, East goes back, the shoulders turn a list's page; a button still held from the flight presses
nothing. The desktop's fullscreen follows the settings.

**Recorded** (the setting `record`): the menu names the file (`trackPathFor`) and gives it to the flight as `--record`,
so that it knows the recording afterwards; the file is the one the flight would have made by itself. The start's own
`--record` and `--trace` are not a later flight's.

## The mission flown last

`last-mission.txt` in the user's folder, one line: `game: <path>` or `player: <path>`, the path within that place's
folder. Written before the flight, for missions only (a recording played does not change what CONTINUE flies). A file
that is missing or says something else means none. A mission that is gone or damaged is named at the first page's
bottom and the first flight is offered.

## A script

`--menu-script <file>` (for the tests, not in `--help`) uses the menu instead of a person; it is a person's start, so
the menu comes even with `--hidden-window` or `--frames` (which each flight then keeps). A line each, `#` a comment:

- `wait` until every file's line and the briefing are read; `pause <ms>`.
- `tap <element>`, `finger <element>` in its middle; `key <name>` (`escape enter space tab backspace up down left right
  home end pageup pagedown`); `type <text>`. The elements' names are those `Menu.cpp` gives them.
- `expect <text>`, `lacks <text>`: the page's words (`Ui::spoken`).
- `shot <width> <height> <scale> <mouse|touch> <file.bmp>`: the page drawn at that size off the window.
- `trace <file>`: the next flight's `--trace`. `remove <file>`: a file deleted, as another program would. `folder
  <path>`: the next folder asked for, without the system's dialog. `quit`.

Past its last line the program ends with 0. A line that cannot be done is logged with the page's words, exit 1.

## Tests

`menu: ...` in `reborn_unit_tests`: every page's actions, a recording deleted only after the question, the line kept, messages, each page inside its window at six
sizes. `app-window-menu`: the first flight, the same mission from the list and a track played, their traces the same
byte for byte as from the command line; CONTINUE at the next start; a mission gone before the start, gone while the
menu is open, damaged; with `record = on` a flight recorded, watched, one of two recordings deleted; settings changed on each page,
the other lines of `reborn.ini` the same byte for byte, the next flight in the picture chosen, the defaults back.

`mission list: ...` in `reborn_unit_tests`, `missions' folders: ...` in `reborn_gl_tests`. With `REBORN_GAME_DIR` the
second also reads the game's own folder and prints how long the finding, the reading and one showing take.
