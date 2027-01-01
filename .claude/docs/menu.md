# The start menu

## Overview

What a player sees before and after a flight: the missions and the recordings to choose from, the settings.
A person's start (`app.md` "The start") comes into it once the game's folder is found, and every flight returns to it.
Built: the first page, the missions, the recordings, a flight and what comes after it, the network game, the settings, the live background, the ways into the mission editor, the debriefing,
the encyclopedia.

## Scope

Owns: the library `menu`, the menu's window and the missions' folders read for it. Does not own: a mission's line made from its file's
bytes (`mission.md` "A mission's line in a list"), the settings file and how one setting is written (`app.md` "The
settings"), the start up to the menu (`app.md` "The start"), typed text and the clipboard (`platform.md` "Typed text"),
the elements and their letters (`ui.md`), the encyclopedia, whose page and list lie in `src/menu/` too
(`encyclopedia.md`).

## Key Files

- `src/menu/` — the library `menu`: portable, no files, no window. `src/menu/MissionList.h`,
  `src/menu/MissionList.cpp`: the list of missions and recordings. `src/menu/Menu.h`, `src/menu/Menu.cpp`: the
  pages. `src/menu/SharePage.h`, `src/menu/SharePage.cpp`: SHARE and its question (`sharing.md`). `src/menu/DebriefingPage.h`, `src/menu/DebriefingPage.cpp`: the debriefing's page and its words. `src/menu/SettingsPages.h`, `src/menu/SettingsPages.cpp`: the settings' pages. `src/menu/Words.h`: a short text put together without the heap.
- `src/app/MenuWindow.h`, `src/app/MenuWindow.cpp` — the menu's window: its input, the drawing, the flights started.
- `src/app/LiveBackground.h`, `src/app/LiveBackground.cpp` — the aircraft on its runway behind the pages.
- `src/app/LastHost.h`, `src/app/LastHost.cpp` — the host joined last, this computer's own address.
- `src/app/LastMission.h`, `src/app/LastMission.cpp` — the mission flown last, kept in a file.
- `src/app/MenuScript.h`, `src/app/MenuScript.cpp` — `--menu-script`'s and `--graphics-script`'s lines read.
- `src/app/Film.h`, `src/app/Film.cpp`, `src/app/FilmHand.h`, `src/app/FilmHand.cpp` — a script filmed: the video's
  file with its held clock, the hand with its pointer ("A script filmed").
- `src/app/FlightGraphics.h`, `src/app/FlightGraphics.cpp` — the pause's menu and the settings over a flight's picture ("The settings in
  a flight"); `src/app/PageInput.h`, `src/app/PageInput.cpp` (`ui.md` "The input").
- `src/app/MissionFolders.h`, `src/app/MissionFolders.cpp` — the folders walked and the files read for the list.
- `tests/unit/menu/MissionListTests.cpp` — the list on made entries; every platform.
- `tests/unit/menu/MenuTests.cpp` — the pages used by made input, on made entries; every platform, Symbian too.
- `tests/unit/menu/SettingsPagesTests.cpp` — each control of the settings; every platform.
- `tests/tools/MenuFlights.cmake` — the program in its menu, used by a script (`app-window-menu`).
- `tests/gl/MissionFoldersTests.cpp` — the folders on made files, and the game's own with the time they take (in
  `reborn_gl_tests`, which has the application's sources and the platform).

## The list of missions

- **Where the files come from**: every folder of the game's folder, and `missions` and `tracks` in the user's
  (`platform.md` "The user's folder"). `*.MIS` is a mission, `*.TRK` a recording, in any case of letters. The
  user's folder inside the game's (a tablet with the game's files straight in the shared folder) is not looked through as
  the game's. The user's are found first, so that a list that is full still has them; what did not fit is counted, never
  silent. Folders are followed eight deep.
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

`Menu` builds the page of one input (`ui.md`) and says what the application is to do (`MenuAction`): fly an entry, host
or join a game, open the editor, delete a recording, choose the game's folder, quit. It opens no file and no window; a
briefing it wants to show it asks for (`wantedBriefing`).

- **The first page**: the green button leads straight into the aircraft and has the keys at once: CONTINUE with the
  mission flown last, FIRST FLIGHT (`MISSION/T_FREEF.MIS`) when none was. Then MISSIONS, RECORDINGS, MISSION EDITOR,
  NETWORK GAME, ENCYCLOPEDIA, SETTINGS, and QUIT where a program ends itself (not on the iPad, the iPhone and Android).
  Escape does nothing here, so that nobody leaves the program by one Escape too many. What is not built yet has no
  button. The buttons are as high as the window has room for.
- **The missions, the recordings**: the list at the left, the chosen one's briefing with FLY or PLAY at the right,
  above them whose files are shown and the search. NAME and TIME, pressed, are the order. Enter or a double press on
  a line flies it at once; Enter in the search goes into the list. A recording has its file's name as a second line,
  since many are made of one mission; a mission has it when another shown has the same title (the path when the file's
  name is the same too). A damaged one says why, its FLY is grey.
- **The editor** (`mission-editor.md`; not on a phone's page): MISSION EDITOR opens the work left there, else a new
  mission; under FLY a mission has EDIT A COPY, the player's own EDIT too. After a flight from the editor the page has
  FLY AGAIN and BACK TO THE EDITOR (also Escape), and the mission is not the one CONTINUE flies. The editor's page is
  shown in the menu's window in place of the menu's (`MenuFacts::editor`; the library `menu` does not know it).
- **The same line stays chosen** by the place and the path when the files are found again after a flight, the editor or a
  deletion, or the order and the filter change. While the files are read, whose titles sort the list anew, it is kept in
  view until the player's first input (`ListPage::follow`), and one that a search does not find by its file's name stays
  chosen until its title is known (`MissionList::mayCome`).
- **After a mission** (`MenuPage::After`): FLY AGAIN, which has the keys, BACK TO THE MISSIONS (also Escape) on the
  mission flown, WATCH IT and the file's name with its length when the flight was recorded, DEBRIEFING. After a
  recording the same page has PLAY AGAIN and BACK TO THE RECORDINGS; one watched from the page after its flight comes
  back there. The length is the recording's, to its last
  record (`mission.md` "Where a track ends"): what is flown after the last touch of the controls is not in it.
- **Sharing** (`MenuPage::Share`, `sharing.md` "The pages"): SHARE stands beside FLY and PLAY for the player's own only,
  never for the game's. Back leads to the list, on the same line, or to the editor when it was opened from there.
  Another device's question lies over any page.
- **A mission or a recording deleted**: DELETE stands under PLAY, and beside EDIT and EDIT A COPY, for the player's own only, never for the game's. It asks first;
  the keys are on KEEP IT. The line beside it is chosen then, on a phone the list is shown. A file that cannot be deleted
  says why. Work on that mission left in the editor stays (`mission-editor.md` "The files").
- **The debriefing** (`MenuPage::Debriefing`, "The debriefing"): opened by its button on the page after a flight, and on
  the network game's page when the last flight was a network game. Back leads to the page it was opened from.
- **The encyclopedia** (`MenuPage::Encyclopedia`, `encyclopedia.md`): back leads to the first page, from the editor's INFO
  to the editor.
- **The search** has a button that clears it, for fingers.
- **What the device has not has no button** (`MenuFacts`): QUIT, MISSION EDITOR, NETWORK GAME, SHARE, and the field of
  the search where no letters can be typed.
- **A message** (`tell`) lies over the page until it is read: a flight that ended with an error, with the log's last
  line as its reason.

## The phone

A touch screen lower than 500 points (`Menu::setArea`: `kPhoneHigh`) has the same pages laid out for it, nothing smaller
than a finger or than 13 points of text (with less than 760 x 405 points free, `kPhone`, all of it a little smaller):

- **The first page**: the green button and below it the others two beside each other; the aircraft at the right.
- **The encyclopedia**: the list alone, an object touched on a page of its own.
- **The list is alone on its page.** A line touched opens the mission's own page: BACK, FLY (or PLAY, HOST), DELETE and SHARE in
  the row above, below them the whole briefing. A gamepad's or a keyboard's directions only move in the list, the
  press opens.
- The settings, the network game, the page after a flight and the messages have closer rows; a message longer than the
  screen is scrolled.

The phones with Symbian have these pages too, in a small window of their own (`player.md` "The menu"), with larger
letters (`MenuFacts::pocket`, `ui.md` "The layout and the display"): the page of 760 x 405 points is there 640 x 360 pixels
of a display of 2.5 to 4 inches. What would stand too close is laid out for them where the page asks `Ui::largeLetters`: the first page's buttons wider, the settings' notes
shorter and under their row, GRAPHICS in two columns of three, the debriefing's result on three lines. Without a
keyboard the list's choice has the search's room.

Every way back is a button; Android's "back" does what Escape does (on the first page nothing). The iPad has the desktop's pages with larger buttons.

## The network game

`MenuPage::Network`: HOST A GAME and JOIN A GAME side by side, below them the name the other player sees. What is behind
it: `network.md`; what the application gives a flight: `app.md` "The start".

- **Hosting**: this computer's address to be told to the other player (`platform::ownAddresses`' first; "No network"
  when there is only the computer itself; it follows another Wi-Fi within 15 s), then CHOOSE A MISSION: the missions'
  page again (`MenuPage::Host`) with only those that have a group for another player (`MissionSummary::joinable`), HOST in place of FLY, its own chosen line, and
  Escape back. In place of YOUR FLIGHT the list has PLAYERS: "Together" or "Against each other", by the sides of the
  player's group and of the other's (`MissionSummary::against`; the other's is the first Su-27 group that waits for a
  player, the one everybody who joins flies in). The page of one says it whole: "You both fly for Russia", "You fly for
  Russia, the other player for Ukraine". Of the game's 30 missions for two 23 are together, 7 against each other.
- **Joining**: the games found on the network (`network.md` "Finding a game"; `Menu::setGames`), a green button each with
  the mission's title and under it who hosts, together or against each other and how many players: a press joins. Three have
  room in a high window, two on a phone. One of another version, or full, is grey and says so. Until one is found:
  "Looking for games on your network…".
- **By the address**, for a host that is not found: the field has the host joined last (`last-host.txt` in the user's
  folder); JOIN, or Enter in the field, works once it is an address (`isNetworkAddress`: four numbers, with or without a port).
- **While the host is looked for** (up to 30 s) the page says so; Escape, a click or a touch gives up, without an error.
- After either flight the menu is on this page again; what went wrong lies over it as a message: "The game was not
  hosted", "The game was not joined", and "The game is over" when the host left or is not heard any more
  (`FlightNews`). A flight the player ended has none.
- No mission flown so is the one CONTINUE offers. With `record` on it is recorded as any other flight, by the flight
  itself (`WindowFlight`): a joined one as `joined`.

## The live background

`LiveBackground` (`menu-background` = `live`, the default): behind the pages the game's own mission `T_FTOFF.MIS`, the
player's Su-27 on its runway, drawn by the modern renderer from the outside view, at the device's time of day. The
simulation runs, so what turns there turns. Nobody hears it, nothing of it is written, no 2D is drawn over it. What the
scene is (the mission's bytes changed, the camera, the night's light) is `src/scene/MenuScene.h`, shared with the
Symbian player, which runs it its own way (`player.md` "The live background").

**The aircraft** has no country's marking (Marek, 2026-12-26). The mission's own is the display Su-27 (the head's "bare
kind" flag, `sim.md`), white, blue and red with a flag in the model's own paint. So the flag is cleared in the mission's
bytes in memory, which gives the common Su-27, and its side is 0 once it is loaded, whose markings are none (`scene.md`
"The model's state words", words 10 and 11). A flight of the same mission stays the game's.

- **Loaded on a thread of its own** with its own files, 80 to 130 ms on the development PC; till then, and whenever it
  is not to be had (logged), the calm picture is there: a sky, hills and the ground, drawn by `Menu::background` in
  colours of its own. Its land has about the scene's outline (Marek, 2026-12-26), so that the land stays where it is
  when the scene comes: the horizon at 0.539 of the window's height, the hills about as high at the same distance from
  the middle of the aircraft's room (`Menu::room`), both in shares of the height. Whoever moves the scene's camera or
  its place looks at `kHills` too. The
  scene fades in over it within 0.7 s, once the ground around the aircraft is made. Its models are made at the first
  picture, 110 to 270 ms once.
- **The time** is written into the mission's bytes in memory. When the scene's is more than 90 s off the device's, or
  the mission has ended, it is loaded again; one that ended within a minute is not, the calm picture then.
- **The place**: the view's axis slides into the room right of the first page's buttons (`CameraTarget::axis`), farther
  away where the room is narrow. Behind the buttons the picture is darkened from the left, on the other pages all over, so that
  between the panels nothing shines.
- **The night** has a moon the game's has not: the light on the objects never below a dusk's and the sky's and the ground's
  colours lifted together, else the aircraft cannot be seen. It is the menu's picture alone; a flight's night stays the
  game's.
- **When not**: with `calm`, in a script without `live`, in a window nobody sees (`Window::seen`), behind the editor and
  the encyclopedia (its scene rests until the menu's pages are back), and once 45 pictures took over 50 ms on average
  (the first 60 not counted, the ground comes in them; the log says the average): then the calm picture for the rest of
  the run. It is taken down before every flight and made again after it, so a flight has the memory for itself.
- **Its cost**: 2 to 4 ms of the processor a picture on the development PC, about 16 pictures a second; an hour of it
  leaves the parked aircraft where it was, bit for bit.

## The settings

`SettingsPages` changes a copy of the settings as the file has them (`loadFileSettings`, never with the command line's
options) and names what changed; the application writes those lines alone and at once (`keepSettings`, `app.md` "The
settings"), a slider's when it is let go. They hold from the next flight on, which each page says (those of Picture,
Graphics, Sound and the table of Controls can be changed in a flight too, below, and these pages say how; the page Game
says it of the recording and the bug fixes alone); the full screen is also the menu's own at once, as its row says, and
what the live background shows of them is seen behind the page at the next picture
(`LiveBackground::setSettings`). The smooth edges need the window made anew, so they come with the flight. A setting
that cannot be written says why.

| Page | What |
|---|---|
| Picture | `renderer`; `fullscreen`; `field-of-view` (its slider in degrees, at 47 the setting's `original`) |
| Graphics | `ground-distance` (1, 4, 16, 64); `object-distance` and `detail` (1, 2, 4, 8, 16); `hill-relief` (off, smooth, fine, strong); `sea` (off, soft, waves, strong); `smoke` and `ground-shadows` (off, soft, strong); `antialiasing`; `render-scale` (its slider from 25 to 100 %); `night-lights`; `detail-fade`; `frame-limit` (its slider from 30 to 240 pictures a second, 60 by default, its right end no limit) |
| Sound | `sound`; `sound-volume` in steps of 5 % |
| Controls | on Windows, the Mac and Linux the table of the keys and the devices (`controls.md`, its file `controls.ini`), under OPTIONS `gamepad`, `joystick`, `outside-mouse`; elsewhere `touch`, `gamepad`, `outside-mouse` and, where a joystick can be, `joystick` and `joystick-invert`, an axis each |
| Game | the game's folder; `callsign`; `record`; `sharing` (at once, not from the next flight); `corrections` (`corrections.md`); `editor-map` |

- **No level of the graphics** (low, medium, high) stands over the numbers: there was one until 0.5.0, and it changed no
  more than the reach of the objects and the smooth edges, whose own rows are there (Marek, 2026-12-30). Each row says in
  a few words what more of it costs. A number that no choice has is said in its row and stays until one is pressed.
- **A tablet and a phone** (Android, the iPad, the iPhone) begin with `object-distance` 2 and `antialiasing` 0 in place
  of 8 and 4 (`data::weakerDeviceSettings`; "Medium" in `performance.md`'s measurements, the PC's "High", and "Low" is
  `object-distance` 1): these two cost the graphics card, the ground's reach and the models' detail (with a short reach)
  nearly nothing.
- **On a phone** the rows of Graphics stand in two columns of five, each control under its name with a short note beside
  the name, the two switches side by side in the last place but one and the smoke and the shadows in the last, so that
  nothing is scrolled (elsewhere each of these two pairs shares a row, but over a flight on a phone, whose rows scroll; a
  low window has the rows closer together). The button of the defaults lies in the row of the page's name, on every
  page and every device.
- **What a device has not is not shown**: the full screen, the joystick and the game's folder on the iPad, the iPhone
  and Android, the touch controls on a computer, `editor-map` on a phone. A device with classic flat alone, no sound,
  no controls to choose, no network (Symbian) or no corrections says so in `SettingsFacts` (`modern`, `sound`,
  `controls`, `network`, `corrections`): the pages
  with nothing left are not there, and Picture then holds the two choices of classic flat, `mirrors` and `side-marks`.
  A device that has the modern picture alone, by a small chip (`smallChip`: Symbian, `player.md` "The modern look"), has
  the page Graphics besides, without the relief of the hills, the sea, the smoke and the shadows (it keeps them
  as they are), the smooth edges and the pictures a second.
- **Back to the defaults** is the page's alone; the game's folder stays, and so does what the page does not show on
  this device (a tablet's window is always the whole display). They are the device's (`app.md` "The settings").
- **The game's folder**: a chosen one is checked as at the start (`app.md` "The start") before it is kept; then the
  missions are its own. One that is not the game is named with what is missing, the old one stays.
- **The callsign** that cannot be one (`data::isCallsign`) is not kept, the last good one stays. A flight takes
  `--callsign`, else this one, else the game's own (`playerCallsign`).

## The pause's menu

Escape in a flight, a track played too, opens a menu in the middle of the picture (`SettingsPages::pauseMenu`): RESUME,
which has the keys, PICTURE, GRAPHICS, SOUND, CONTROLS (where its table is: Windows, the Mac and Linux) and END FLIGHT, with the keyboard's own key beside each that has one. So
nobody has to know a key to find the settings, and one Escape ends no flight.

- **Opened** by Escape, by the touch controls' pause button (`touch.md`), by the pad's Start (`gamepad.md`), and by Android's "back" when the touch controls are off (with
  them on it opens their own menu, `touch.md`, which has END FLIGHT and GRAPHICS). Also when the player may no longer
  command (shot down, ejected), where the game's own Escape does nothing. **Closed** by RESUME, Escape, the pad's East or
  Start: the flight goes on. A pause of the player's own (S) stays.
- **END FLIGHT** ends it as Escape does in the original, and what comes after a flight comes (the debriefing). It gives
  the game its Ctrl+Q, which ends a flight whoever may command, a network game's and a track's too.
- **Ctrl+Q ends the flight at once**, without the menu, and from any of these pages.
- **In a network game** the time is shared: the menu is there, named MENU in place of PAUSED, and the flight goes on.
- **Not with `--video`**, and not where it cannot be drawn: there Escape ends the flight.
- **CONTROLS** is no narrow column but the menu's own table (`controls.md` "Over a flight").

## The settings in a flight

The pages PICTURE, GRAPHICS and SOUND open over a flight's picture too, at the window's left side, half seen through,
with the world beside it, so that each change is seen as it is made. The rows are the menu's own (`SettingsPages`' pages,
built by `buildOverFlight`): a row that comes to a page is there in a flight by itself. They stand in one column, the two
switches side by side: all of them are seen at once in a window of 1280 x 720, and by fingers of 1280 x 800 points. In a
lower one (a phone's shows about half of them) their box scrolls; the page's button of the defaults and CLOSE stay in
the head.

- **Opened** from the pause's menu, where BACK, Escape and the pad's East lead back to it. GRAPHICS also by itself: by U
  on a keyboard and by GRAPHICS in the touch controls' menu (`touch.md`), in a track played too; then its button is CLOSE
  and Escape goes back to the flight. **U**
  because neither the game nor this program has it, it lies at the same place on a Slovak and a German keyboard (Y does
  not), farther from Space, which fires, than N, the other free letter, and a Mac needs no Fn for it. U closes any of the pages, the
  pad's Start too. Not with `--video`.
- **Used** by the mouse, a finger, the keys and a gamepad as in the menu. The flight gets nothing of them: a key
  pressed on the page is the page's until it is let go; one held since before it is let go in the flight when the finger
  lifts; the pad lies untouched for the flight meanwhile (`FlightGamepad::setAside`). F12 and the report key work on.
- **The flight waits** (`app.md` "The pages over a flight") and the page says so; the players of a network game share
  the time, so there it goes on.
- **A change holds from the next picture on** and is written into `reborn.ini` as from the menu, a slider's when it is
  let go. An option of the command line above the file's stays until its row is changed. **The smooth edges** too,
  though a window's samples are settled when it opens: the world is then drawn with its own (`render-modern.md` "The world's own
  samples"); where the driver cannot, the row says "from the next flight on". **The sea** too; of it only the far sea,
  turned on from off, comes a few seconds later (`render-modern.md` "The sea"). A look the driver refuses is off, the log
  says why, the flight goes on.
- **PICTURE** shows the picture as it is, whoever chose it (F12, Alt+Enter): another one is drawn from the next picture
  on, and unlike F12's it is written, so the next flight begins with it. **SOUND**: the volume at once; another style is
  begun anew (`FlightAudio::change`), heard once the flight goes on.
- **Over a classic picture** (F12) the page GRAPHICS says that the settings are the modern picture's and has a button that shows it.

## The window

`runMenu` (`MenuWindow.cpp`): **one window** (`Display`) from the start to the end; a flight started from the menu draws
into it (`runWindowFlight`'s `shared`) and gives it back, so nothing flashes between them and the full screen stays.
What a flight made in the context it takes away however it ends; the menu's own painter stays. The window is opened anew
only when `antialiasing` has changed, since a window's samples are its own for good. The files are found again each time
the menu comes back (a flight may have made a recording, the editor a mission), after a mission or a recording is deleted
or one from another device is kept, and after another folder of the game is chosen, their lines read about 6 ms at a time between two pictures. A picture is drawn
after an input, a change, while something moves (`Ui::moving`), and every half a second; else the loop sleeps.

One finger is the pointer; two are looked at only on the editor's map and the encyclopedia's model. The gamepad: the
directions and the left stick with a repeat, South presses, East goes back, the shoulders turn a list's page; a button
still held from the flight presses nothing. The desktop's fullscreen is the setting's at the start and when it is
changed; Alt+Enter switches the window alone.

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

- `wait` until every file's line and the briefing are read, on the encyclopedia's page its files; `pause <ms>`.
- `pinch <times>`: two fingers on the editor's map or the encyclopedia's model, at the end so many times farther from each other; they come as the
  system's own events do.
- `tap <element>`, `finger <element>` in its middle; `key <name>` (`escape enter space tab backspace up down left right
  home end pageup pagedown`); `type <text>`. The elements' names are those `Menu.cpp` gives them.
- `device <entries>`: a script's joystick for the page CONTROLS, moved so (`controls.md` "The page").
- `expect <text>`, `lacks <text>`: the page's words (`Ui::spoken`). `until <text>`: waits until they have it, 30 s at
  most (a game found on the network).
- `drop <file>`, `open <file>`: files given as the system gives them, dropped onto the window or opened with the program
  (`sharing.md` "Received as a file"); several at once with `|` between them. `drop-in-flight`, `open-in-flight`: the
  same as the next flight begins.
- `shot <width> <height> <scale> <mouse|touch> <file.bmp>`: the page drawn at that size off the window.
- `trace <file>`: the next flight's `--trace`. `remove <file>`: a file deleted, as another program would. `folder
  <path>`: the next folder asked for, without the system's dialog. `system`: SHARE has the system's own window from now
  on, to be tried by hand (`sharing.md`). `pocket`: from now on the pages of a phone with Symbian, 640 x 360 with the
  larger letters and without what the player there has not, so that each is looked at on the PC by `shot 640 360 1 touch`. `live <hh:mm>`: the live background at that time of
  day, whole at once (a script has the calm one otherwise). `renew`: everything
  of GL made anew, as after Android took the context. `quit`.
- `editor <words>` with the editor open: `look <km north> <km east> <metres a point>`, `put <km north> <km east>` (the
  map pressed there), `box <km north> <km east> <km north> <km east> [held]` (a drag from one place to the other, with
  `held` not let go; not in a film), `press <what> <n>` and `drag
  <what> <n> <km north> <km east>`, what being `flight`, `unit` or `mark` in the file's order, `flight 1.3` its third
  point after the start. `wait` waits for its map too.
- `write`: a text of 8,000 letters in a field over the whole window (`ui.md` "Fields of text"), to be tried by hand with
  a long `pause` after it.

`--graphics-script <file>` (for the tests) uses the pages over a flight, the pause's menu too, by the same
words, those of a page alone (`tap`, `finger`, `key` with `u` and `f12` too, `device`, `expect`, `lacks`, `until`, `pause`, `shot`: the flight's
picture with the page over it), a line at each refresh from the opening; opened again they go on with the next
line, and past the last one they are closed.

With `--menu-script` `--callsign` and `--net-address` are taken too: for a network game started from the menu, and for the sharing,
which a script's menu has only with `--net-address`.

Past its last line the program ends with 0. A line that cannot be done is logged with the page's words, exit 1.

### A script filmed

For the project's videos (`video.md` "The menu and the pages filmed"), in `--menu-script`:

- `film <width> <height> <scale> <hz>/<n> <file>`: from now on the pages drawn at that size off the window (the
  edges by the setting `antialiasing`), every n-th
  picture of a clock of `hz` into the file of `app.md` "The flight's video". The program's clock is held
  (`platform::holdClock`) and goes on by a picture at a time, so nothing depends on how fast the machine draws; while an
  unmet `wait` waits, nothing is written. `film-end`, a flight's start and the menu's end close it.
- **The hand**: while filming, `tap`, `type`, `key` and the editor's `put`, `press` and `drag` are done as a person does
  them: the pointer goes there, rests, presses; the next line waits for it. The pointer, a ring at a press and the key's
  name are in the picture.
- `aim <element> [<across> <down>]` the pointer only; `stroke <element> <a> <d> <a> <d> <ms>` a drag inside it; `wheel
  <notches> <ms>`; `label <text>` a key's name shown; `note <heading> | <line>` a light band with a heading and a
  line for 5.6 s, the page darkened under it; `pointer on|off`;
  `sweep axis<n> <from %> <to %> <ms>` the script's joystick moved, after a `device`.
- `tap` takes shares of an element too (`tap clock 0.36 0.5`), and `@` is the whole page: for a list's rows and a
  choice's list, which have no names.
- `<file>.heard`: when a button went down (`d`), up (`u`) and a key (`k`), in seconds, for the clicks' sound.

A `--graphics-script` with `--video` is filmed the same way (all the words but `film` and `film-end`): the pages come
over a video's flight only then. The picture has the video's size in every look (F12), laid out 720 points high.

## The debriefing

The flight flown last, from the summary (`debriefing.md` "The summary") that `MenuWindow.cpp` makes after each flight
that ended without an error; another flight's start takes it away.

- **At the top** how it ended for the player, with the weapon and who fired it; at the right the mission's title, the
  time of day from the start to the end and the length.
- **At the left** the player's weapons (type, what they destroyed, fired, hit) and under them the losses, a row for a
  side's aircraft, ground units, ships and objects that lost something and for its marked targets ("1 of 3"). Each has
  the height it needs; when both are too high they share the room and scroll.
- **At the right** the course: the time, who, the weapon and how many, the target, the result. What the player did or
  suffered is written stronger. The lists are for reading: a row is marked only where the keys are.
- **On a phone** three parts, one at a time: RESULT (the end and the weapons), LOSSES, COURSE.
- **The names** are the long ones of the player's `SU27.EXE` (`editor.md`), with a capital, without "unknown" before
  them and without a Su-27's number; the guns' rounds, "shell" there, are "Gun". Without that file a kind has its number.
  The player is "You", in a recording "The pilot", since another may have flown it; another player goes by the callsign,
  the aircraft's type under it.

## Tests

`menu: ...` in `reborn_unit_tests`: every page's actions, a recording deleted only after the question, the line kept,
messages, the debriefing from each page that opens it and back, each number of the graphics (also by
the keys alone and with a weaker device's defaults), a network game hosted and joined, each page inside its window at six
sizes and on two phones. `app-window-menu`: the live background's aircraft without a marking; the first
flight, the same mission from the list and a track played, their traces the same byte for byte as from the command line,
with the live background before and between them; CONTINUE at the next start; a mission gone before the start, gone
while the menu is open, damaged; the encyclopedia opened, its object turned, the same picture after GL is made anew, and
back; the debriefing after a mission and after a recording; with `record = on` a flight recorded, watched, one of two
recordings deleted; settings changed on each page, a folder that is not the game refused, the
other lines of `reborn.ini` the same byte for byte, the next flight in the picture chosen, the defaults back.

`tools/android/app.sh check-menu`: the menu by a finger in Android's emulator (`build.md` "The application on Android").

`app-window-network`: a network game from two menus, with its debriefing in both (`network.md` "Tests").
`app-window-share-kept`, `app-window-share-refused`: files shared between two menus; `app-window-received-kept`,
`app-window-received-refused`: files the system gives (`sharing.md` "Tests").

`settings pages: ...` in `reborn_unit_tests`: each control of the settings, the page over a flight too (every row by the
keys alone at five sizes, all of them at once without one over another at four and scrolled on a phone, what closes it, a
classic picture). `app-window-graphics-keys`, `app-window-graphics-touch`: the page opened twice in a flight and used by a
script (`app-window-graphics-pause`: the pause's menu, its pages, the flight ended by it as by Ctrl+Q): the picture behind it another at once and the same again, `reborn.ini`, the trace and the track the same as without
it. `app-window-graphics-sea`: the same by the sea's four looks, over a coast. `mission list: ...` there too, `missions'
folders: ...` in `reborn_gl_tests`. With `REBORN_GAME_DIR` the
second also reads the game's own folder and prints how long the finding, the reading and one showing take.
