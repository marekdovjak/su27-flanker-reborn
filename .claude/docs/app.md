# app

## Overview

The executable `reborn`: it ties every library together, reads the command line, finds and checks the game folder
(asking for it when a person starts it, "The start") and opens the menu, from which the flights are flown (`menu.md`).
State (0.6.0), all built:

- a flight in the window, its simulation's frames paced as the original's and its picture drawn at every refresh of the
  display: the modern picture, classic flat or classic smooth, F12 cycling them; flown by the keyboard, a joystick
  (`controls.md`), a gamepad (`gamepad.md`) or fingers (`touch.md`); its sound in the original's or the modern style;
  alone or in a network game (`network.md`); its trace replaying headless;
- a track played or a mission flown without a window, its state trace and its pictures written;
- the program's settings file, the report key, the frame times, the flight's video;
- the data viewer, which pages through the game's palette, pictures and fonts and writes a capture of a page.

## Scope

Owns: `src/app/`, the command line, the main loop, the data viewer's pages, the capture's format, the program's
messages and exit codes. Does not own: what the game folder must hold (`data.md` "The game folder"), the game's
formats and colours (`pictures.md`, `lbb.md`), the window, input, files and the user's folder (`platform.md`), GL and
the 8-bit picture drawn through its palette (`render-classic.md`), the build (`build.md`).

## Key Files

- `src/app/Main.cpp` — `programMain` (called by the platform's entry point), the log lines, the main loop.
- `src/app/CommandLine.h`, `src/app/CommandLine.cpp` — the options and `--help`'s text.
- `src/app/StartPlan.h`, `src/app/StartPlan.cpp` — what a start does, decided without files or dialogs ("The start");
  `tests/unit/app/StartPlanTests.cpp` its table of cases.
- `src/app/Start.h`, `src/app/Start.cpp` — the game's folder found, asked for and kept, the flights chosen one after
  another, the log's file.
- `src/app/MenuWindow.h`, `src/app/MenuWindow.cpp`, `src/app/LastMission.*`, `src/app/LastHost.*`,
  `src/app/LiveBackground.*`, `src/app/MenuScript.*`, `src/app/MissionFolders.*` — the menu (`menu.md`).
- `src/app/FileSharing.h`, `src/app/FileSharing.cpp`, `src/app/KeptFiles.*`, `src/app/ReceivedFiles.*` — missions and recordings shared and received (`sharing.md`).
- `src/app/NetGame.h`, `src/app/NetGame.cpp` — a network game's session for a flight, over the computer's network or
  played from a track (`network.md`).
- `src/app/Dialogs.h`, `src/app/Dialogs.cpp` — the dialogs through the platform, or answered from a file.
- `tests/tools/StartFlights.cmake` — the whole start with its dialogs answered from a file (`app-window-start`).
- `src/app/GameCheck.h`, `src/app/GameCheck.cpp` — reads the expected files of the game folder and compares their
  SHA-256s.
- `src/app/GameCopy.h`, `src/app/GameCopy.cpp` — the game's folder asked for and copied (Android, "The start").
- `src/app/Files.h`, `src/app/Files.cpp` — a name in a folder, absolute paths, whole files read and written through
  the platform, the user's folder, a track's free name in its `tracks`.
- `src/app/ViewerPages.h`, `src/app/ViewerPages.cpp` — the data viewer's pages from the game folder.
- `src/app/Capture.h`, `src/app/Capture.cpp` — the capture's BMP, where it goes.
- `src/app/Display.h`, `src/app/Display.cpp` — the window with its GL functions and the frame presenter; the menu
  and its flights share one.
- `src/app/Flight.h`, `src/app/Flight.cpp` — a flight's files read through the platform and its setup, the track's
  file written as it goes (`--record`); the flight without a window, `sim`'s headless run (`sim.md` "A flight run
  headless").
- `src/app/WindowFlight.h`, `src/app/WindowFlight.cpp` — the flight in the window.
- `src/app/FlightNotice.h`, `src/app/FlightNotice.cpp` — a line of words over its picture; `src/scene/LateFlight.h`,
  `src/scene/LateFlight.cpp` — those of a flight that comes later (below), `tests/unit/scene/LateFlightTests.cpp` and
  `app-window-late`, `app-window-late-there` their tests.
- `src/app/NumpadByAlt.h`, `src/app/NumpadByAlt.cpp` — the numpad's keys on a keyboard without one ("Without a
  numpad"); `tests/unit/app/NumpadByAltTests.cpp` its tests.
- `src/app/Seconds.h`, `src/app/Seconds.cpp` — the seconds of the command line and `--press`, read;
  `tests/unit/app/SecondsTests.cpp` its tests.
- `src/app/LoopClock.h` — the clock of the flight's loop, which stands while the flight waits for a page ("The pages
  over a flight"); `tests/unit/app/LoopClockTests.cpp` its tests.
- `src/app/FlightGraphics.h`, `src/app/FlightGraphics.cpp` — the pause's menu and the settings over the picture (`menu.md`);
  `src/app/PageInput.h`, `src/app/PageInput.cpp` — the window's events as a page's input (`ui.md`).
- `src/app/PicturePace.h`, `src/app/PicturePace.cpp` — when the next picture starts by the limit of pictures a second
  ("The pictures' pace"); `tests/unit/app/PicturePaceTests.cpp` its tests.
- `src/app/FlightPictures.h`, `src/app/FlightPictures.cpp` — the flight's pictures (`render/classic`'s with the
  program's files): written as frames (`--pictures`), or drawn for the window while classic flat is shown.
- `src/app/Settings.h`, `src/app/Settings.cpp` — the settings file read (made when missing), alone
  (`loadFileSettings`) or with the command line above it (`loadSettings`), settings written into it (`keepSettings`), and
  the device's defaults (`deviceDefaults`).
- `src/app/FrameTimesFile.h`, `src/app/FrameTimesFile.cpp` — `--frame-times` written, the GPU's time by timer queries.
- `src/app/FlightAudio.h`, `src/app/FlightAudio.cpp` — the flight's sound: the platform's stream, the game's sounds
  and tables read, the style started from the settings ("The sound"; the sound itself: `audio.md`).
- `src/app/FlightVideo.h`, `src/app/FlightVideo.cpp` — `--video`: the pictures and the sound written ("The flight's
  video").
- `src/app/Reports.h`, `src/app/Reports.cpp` — the report key's files written on a thread, logged, the modern
  picture copied to the clipboard.
- `src/data/Png.h`, `src/data/Png.cpp` — a picture written as a PNG (portable; `pictures.md` "PNG").
- `src/data/ProgramSettings.h`, `src/data/ProgramSettings.cpp` — the settings file's text read and written (portable).
- `src/data/FrameTimes.h`, `src/data/FrameTimes.cpp` — the frame times' format written and read (portable).
- `src/app/ModernPictures.h`, `src/app/ModernPictures.cpp` — the modern renderer set up from the settings and the
  game's `sun.img`; the modern pictures beside the classic frames (`--pictures` with `--renderer modern`).
- `src/app/SmoothPictures.h`, `src/app/SmoothPictures.cpp` — the classic smooth pictures beside the classic frames
  (`--pictures` with `--renderer classic-smooth`).
- `src/render/modern/` — the modern renderer (`render-modern.md`).
- `tests/app/FrameTimesCheck.cpp` — `reborn_frame_times_check`: a `--frame-times` file read back and checked.
- `src/app/Callsign.h`, `src/app/Callsign.cpp` — the player's callsign ("The callsign").
- `tests/gl/SettingsTests.cpp` — the settings' file made, read and one setting written in the user's folder (in
  `reborn_gl_tests`).
- `tests/unit/data/ProgramFilesTests.cpp` — the frame times and the settings written and read back, the settings'
  defaults written as comments and the player's own as values, a file of version 1 upgraded, a PNG written and read
  back (every platform).
- `src/app/CMakeLists.txt` — the target (`build.md`).
- `tests/app/CaptureCheck.cpp` — `reborn_capture_check`: a capture compared with the picture as `data` converts it, or
  with a frame; the report key's files read back (`--report`, its own PNG reader).
- `tests/tools/WindowFlight.cmake` — a flight in the window against the same flight headless (`app-window-*`).
- `tests/app/IndependenceTests.cmake` — the independence tests' table of ways (`app-window-independence-*`).

## The command line

```
reborn [--game <folder>] [--user <folder>] [the window's options below]       (asks for the rest: "The start")
reborn [--game <folder>] --view [<file>] [--capture <file>] [--user <folder>] [--frames <n>] [--gl es2|core]
       [--size <w>x<h>]
reborn --game <folder> (--play <track> | --mission <file>) [--trace <file>] [--steps <n>] [--seed <n>] [--split <n>]
       [--debriefing <file>] [--record <track>]
       [--controls-from <trace> | --keys <script>] [--press <script>] [--view <view>] [--capture <file>]
       [--joystick <script>] [--joystick-calibration <file>] [--mirrors off|game|on] [--side-marks flags|colours]
       [--side-names countries|plain] [--watch-incoming]
       [--frames <n>]
       [--renderer modern|classic|classic-smooth] [--classic-size height|whole] [--fullscreen] [--size <w>x<h>]
       [--display-clock <hz> [--irregular-refreshes <seed>]] [--frame-times <file>]
       [--smooth off|interpolate|predict] [--frame-pacing steps|original] [--hidden-window]
       [--rates <player>+<world>] [--corrections <which>] [--object-detail <0..3|game>]
       [--sound off|original|modern] [--sound-volume <0..100>]
       [--sound-latency <ms>] [--sound-interpolation nearest|linear|cubic] [--audio-driver <name>]
       [--video <file> --video-to <s> [--video-from <s>] [--video-every <n>] [--video-sound <file>]]
       [--touch auto|on|off] [--gamepad on|joystick] [--gamepad-script <script>] [--device-script <script>] [--mouse <script>] [--outside-<setting> <value>]     (a flight in the window)
reborn --game <folder> (--mission <file> --host | --join <address>[:<port>] [--mission <own file>])
       [--callsign <name>] [--net-address <own address>] [the window's options above]     (a network game)
reborn --game <folder> --play <track> --headless [--trace <file>] [--steps <n>] [--clock-from <trace>]
reborn --game <folder> --mission <file> --headless --steps <n> [--seed <n>] [--split <n>] [--clock-from <trace>]
       [--controls-from <trace> | --keys <script>] [--joystick <script>] [--joystick-calibration <file>]
       [--irregular-pictures <seed>] [--trace <file>] [--record <track>]
both headless flights also [--debriefing <file>] [--pictures <folder> --picture-steps <manifest>] [--view <view>] [--rates <p>+<w>]
       [--mirrors off|game|on] [--corrections <which>] [--object-detail <0..3|game>]
reborn --game <folder> (--play <track> | --mission <file>) [the headless flight's options] --pictures <folder>
       --picture-steps <manifest> --renderer modern [--size <w>x<h>] [--look smooth|flat] [--gl es2|core]
                                                     (the modern pictures beside the classic frames)
reborn --game <folder> (--play <track> | --mission <file>) [the headless flight's options] --pictures <folder>
       --picture-steps <manifest> --renderer classic-smooth [--gl es2|core]
                                                     (the classic smooth pictures beside the classic frames)
```

- `--game <folder>`: the folder of the player's Su-27 Flanker SCE 1.5. Its `FSIM.LBB` and `SU27.EXE` are hashed;
  each one missing, unreadable or different is named with its path (and, when different, both hashes), then
  "Su-27 Flanker SCE 1.5 was not found in <folder>" and exit 1, before any window opens. When they match: "Found
  Su-27 Flanker SCE 1.5 in <folder>". Without it the folder is found or asked for ("The start"); a flight or `--view`
  that finds none: "needs the game", exit 2. Only `--frames` without either runs without the game, and says so.
- `--view [<file>]`: the data viewer (below), from the page of the file (its name as the game has it, the case
  ignored: `sw00.img`, `SU27.PCX`, `fint8x16.fnt`, `palette`); without a file from the first page. Needs the game. A
  name that is no page: the pages' names, exit 1.
- `--capture <file>`: writes the first page shown as a BMP (below) and logs "Wrote <path>: <page>, <w> x <h>". A
  relative name goes into the user's folder, an absolute path (`C:\...`, `/...`, `\\server\...`) is taken as it
  is. With a flight in the window: the last picture shown, at the flight's end; in classic flat "Wrote <path>: the
  picture of step <n>, 640 x 480", and beside it `<name>-frame.bmp`, the 8-bit picture the presenter was given as a
  frame (`frames.md`, without the world's picture and the primitives); the other modes: the end of "The frame times". Needs `--view` or a flight in the window. A capture
  that cannot be drawn or written: exit 1.
- `--user <folder>`: the user's folder in place of the platform's (`platform.md` "The user's folder"), made when
  missing; for the tests and for a player who keeps both in one folder (`architecture.md` "Data").
- `--dialog-answers <file>` (for the tests, not in `--help`): "The start" with its dialogs answered from the file, a
  line each in their order: `folder <path>`, `file <path>`, `yes`, `no`, `cancel`; past the end every dialog is
  cancelled, a message is only logged ("Shown: ..."). With it the flights are chosen by the file
  dialog, not the menu; before it a line `alone`, `host` or `join <address>`, any other line flies alone, past the end
  the program quits.
- `--menu-script <file>` (for the tests, not in `--help`): the menu used by a script (`menu.md` "A script").
- `--graphics-script <file>` (the same; needs a flight in the window): the pages over the flight used by a
  script whenever one is open (`menu.md` "A script").
  With `--video` the pages and their pointer are in the video (`menu.md` "A script filmed").
- `--packed-depth` (for the tests, not in `--help`; the modern pictures only, else exit 2): their target's depth packed
  with the stencil, 24 bits (`render-gl.md` "Drawing with the layer"), as on the drivers that take the two only
  together; a context without that form: the pictures cannot be made.
- `--small-overlay` (for the tests, not in `--help`; the modern pictures only, else exit 2): their 2D overlay drawn as on a
  phone's small graphics chip (`render-modern.md` "On a small graphics chip") and the ground in cells ("The ground in cells");
  with `--size 640x360` the picture a
  Symbian phone must show (`player.md` "Checking it").
- `--gathering on|off` (for the tests and measurements, not in `--help`; a flight in the window or its modern pictures, else
  exit 2): the modern picture's small draws put together or each drawn by itself (`render-modern.md` "The objects gathered"),
  whatever the platform has; with `--pictures` the log says how many draws the objects took.
- `--frames <n>`: ends after n pictures (a flight's: its frames); for the tests and the agents. 0: no window at all
  after the check, but with `--capture` a hidden one whose GL context draws only the capture. With it a flight in the
  window does not pause when the window is left (a test's run must not hang on where the keyboard is).
- `--gl es2|core`: the window's context (`platform.md` "The window"): `es2` OpenGL ES 2.0 (the desktop driver's ES
  profile, Mesa's on Linux; the default on the iPad, the iPhone and Android), `core` desktop OpenGL 3.3 core (the
  default elsewhere). Anything else: exit 2. The viewer, a
  capture and a flight in the window draw the same with either (the frame presenter keeps to OpenGL ES 2.0).
- `--play <track>`, `--mission <file>`: a track played, a mission flown (one of them), in the window ("A flight in the
  window") or with `--headless` without one (below). The file is the path given, else the name in the game folder,
  else in its `MISSION` folder. Needs the game.
- `--headless`: no window; the flight's steps as fast as they run.
- `--press <script>`: keys given as the window's own (`Name@picture[+pictures],...`, the names of `--keys`): each
  pressed before that frame of the window's flight (counted from 0) and let go so many frames later, through the
  window's key messages as a pressed key's would go (`sim.md` "The window's keys"; Alt's code as the right Ctrl); for
  the tests: a flight "flown by hand". `renew@picture` makes everything of GL anew before that
  picture, as after Android took the context. `prtscn@picture` is the report key at that picture's refresh (the window's own
  name, no key of the game: "The report key"); `leftshift` held over `f12` is Shift+F12, the report key too; `leftalt`
  is the left Alt itself (the window's own name too: "Without a numpad"). Only in
  the window. A moment in seconds, `Name@<s>s[+<s>s]` (`num4@43.5s+0.2s`; held 0.03 s without the second number), is by
  the loop's clock from the flight's start instead: before the first frame at or after it. With `--display-clock` it
  falls on the same frame each time, whatever the rate's pictures are written for.
- `--mouse <script>`: the mouse's and the fingers' gestures given as the window's own events (`kind@picture[=values],...`),
  each before that frame of the window's flight (counted from 0), through the same handling as the system's events
  (so taken only while the outside view is shown and the mode's setting is on): `drag@n=dx/dy` the left button
  pressed, moved by so many pixels and let go; `wheel@n=notches` (positive away from the player: nearer);
  `swipe@n=dx/dy` a finger's drag; `pinch@n=percent` two fingers an eighth of the window's height apart moved to that
  percent of it; `reset@n` the middle button; `click@n=dx/dy` the mouse moved so many pixels from the middle and its
  left button clicked there (the map's click); `touch@n=control[/dx/dy][+pictures]` a finger at a touch control
  (`touch.md` "A script's fingers"; needs `--touch on`). Places about the window's middle. For the tests (the independence
  tests' `mouse` ways, `app-window-map`); a wrong entry: its text, exit 1. Only in the window. At the flight's end the
  log says "The outside view's look: <n> gestures taken (<a> drags, <b> wheel turns, <c> pinches, <d> resets); at the
  end heading <h>, pitch <p> degrees, distance <z> %" when any was taken or a script was given, and "The map: <n>
  clicks" when the map took any.
- `--outside-mouse on|off`, `--outside-mouse-classic on|off`, `--outside-turn <degrees>`, `--outside-invert
  none|across|up|both`, `--outside-wheel <percent>`, `--outside-nearest <percent>`, `--outside-farthest <percent>`,
  `--outside-ease <ms>`: the outside view by the mouse's settings ("The settings"), above the file's; each value read
  as the file reads its line, a wrong one: its reason, exit 2. With `--mouse`: only with a flight in the window (not
  headless, not the modern pictures), else exit 2.
- `--trace <file>`: the flight's state trace (`trace.md`) written there at the end.
- `--debriefing <file>`: the flight's debriefing (`debriefing.md`) written there at the end. Without it a flight in the
  window writes `debrf.tmp` into the user's folder, a headless one none.
- `--record <track>` (a mission flown, headless or in the window; else exit 2): the flight written there as a track
  (`*.TRK`) as the original's recorder writes one (`mission.md` "Writing a track"), straight through as it goes;
  "Wrote <path>: the flight as a track" at the end, before it "The track: <n> records over <m> steps". The path as
  given (relative: the current folder). Without it a mission flown in the window is recorded when the setting
  `record` is on ("The settings"). A file that cannot be made: exit 1 before the flight. In the window it is deleted
  again when no flight begins (the mission is damaged, no host answers). Played by `--play` (in this
  program or the original's): the flight's own trace up to its last record's step (`verification.md` "Record and
  replay").
- `--host`, `--join <address>[:<port>]`, `--callsign <name>`, `--net-address <address>`: a network game in the window
  (`network.md` "The start"); not headless, not with a track played, the pictures' or the video's options,
  `--controls-from` or `--display-clock`, else exit 2. A host that cannot open its port, a joiner whose host is not there or sends nothing for 30 s: exit 1.
  `--record` and the settings' `record` write its track (`network.md` "A recorded network game"), a joiner's under the
  name `joined`.
- `--steps <n>`: at most n steps. A track runs to its end without it (`mission.md` "Where a track ends"); a mission
  flown with `--controls-from` as many steps as that trace has; any other mission headless needs it (a flight without
  a pilot has no end of its own); in the window a mission has no limit without it. At the limit the next step's keys
  are still read (a quit among them ends the flight, `sim.md` "A flight run headless").
- `--seed <n>`, `--split <n>`, `--controls-from <trace>`: a mission's stamp (the original takes the system's time;
  default 0, so that a flight named on the command line or flown headless is the same each time; a mission flown from
  the menu or the editor, a hosted one too, takes the system's time in seconds unless `--seed` is given or a menu's
  script runs, `menuFlightSeed`, and the log names it: "The mission's seed: n"), `FM15`'s 1/128 s part of every step (0..7, default 0: `forced N` in the trace), and the scripted
  controls copied from another trace's head into this one's (a reference flight's keys: each `key.<name>` pressed (1) or
  let go (0) through the key handler before the step it is given in, as a frame's key; any other control is refused,
  exit 1). A track carries its own: with `--play` they are refused.
- `--keys <script>`: the scripted keys as the recorder's script gives them (`Name@step[+held],...`: pressed at the
  start of the flight's step, let go `held` steps later, 1 when not given; the names the trace's or the recorder's,
  `data::parseKeyScript`, `trace.md` "CTRL"): the same scripted controls in the head as the recorder writes, each read
  after its step. A wrong entry: its place, exit 1. Not with `--controls-from`.
- `--joystick <script>` (a mission; `reborn-headless` too, the Symbian program without a calibration's file): a
  joystick's readings, `name=value@step,...` (`x`, `y`, `rudder`, `throttle` 0..32767, this program's devices
  0..16383 the centre 8192; `buttons` the four buttons' bits 0..15), each from the start of that step on, those of step
  0 the load's (the middle of every axis before any); a joystick that answers with the stick, and the throttle and the
  rudder when the script names them, and flies the aircraft whatever `su27.ini` and the setting `joystick` say
  (`sim.md` "The joystick"); its readings into the trace's controls and its device and calibration into the head
  (`trace.md`), so the trace replays with `--controls-from`. In the window no device is read then. A wrong entry: its
  place, exit 1. Not with `--controls-from` (a joystick's trace has its own).
- `--joystick-calibration <file>`: the joystick's calibration in `joywin.ini`'s format (`data.md` "The joystick's
  calibration"); not 86 bytes: the joystick does not fly (logged, as the original). Without it the default one, in the
  window the user's folder's `joywin.ini` when there is one.
- `--mirrors off|game|on` (any flight; `reborn-headless` too): the original's rear-view mirrors in the cockpit
  (`scene.md` "The mirrors"): never, as the game's `su27.ini` says (the default without the window and of
  `reborn-headless`), or always; in the window it goes above the setting `mirrors`. Anything else: exit 2.
- `--side-marks flags|colours`: the sides' markings on the aircraft and the units: the original's flags and emblems, or
  one colour a side (`scene.md` "The sides' markings"); in the window above the setting `side-marks`, else `flags`.
  Anything else: exit 2.
- `--watch-incoming`: the views F5 and F7 follow a missile that flies at the player, for a video (`scene.md` "The views
  that follow a weapon"); the simulation is the same.
- `--side-names countries|plain`: the sides on the pages (the lists, the editor, the debriefing) by their countries, or
  in words of no country, for a video: the player's side `Friend`, the others `Enemy`, `Enemy 2`, `Enemy 3`
  (`missionSideName`, `src/data/MissionSummary.h`; in the debriefing the side he flew for); the lists of missions then leave the side out. Anything else: exit 2.
- `--rates <player>+<world>` (any flight; `reborn-headless` too): the player's flight model's and the world's steps a
  second, `128+16` (the original's, the default), `128+128` or `256+256` (`sim.md` "The rates"); anything else: exit
  2. Another than the original's is a deliberate deviation for measurements (the CPU's cost of a faster world, M5 step
  8): recorded in the trace's head (`rates`, `trace.md`), and the quantities a step are not scaled to it yet, so the
  flight is not the original's (at `128+128` the path flies as at 128+16 but the engines, the fuel, the controls'
  keys, the autopilot and the time of day go eight times as fast; at `256+256` the aircraft also flies twice as fast).
- `--corrections none|all|<names>` (a mission flown; `reborn-headless` too): the original's bugs fixed, names
  with commas between them (`corrections.md`); not given, a flight named on the command line has none (in the window
  and without one), and the menu gives its own flights the setting `corrections`; a track played has its own.
- `--object-detail 0..3|game` (`reborn-headless` too): the map's objects the flight keeps, the simulation and every
  picture alike (`sim.md` "A flight's object detail"); not given, the game's `su27.ini`, and the menu gives its own
  flights the setting `object-detail`; a track with a record of its own has that. Anything else: exit 2.
- `--clock-from <trace>` (headless only, as `--irregular-pictures` and `--pictures`): each step's frame at the time
  that trace's `time.ms` gives, so the pictures come where the original's did (a frame that ran two steps there runs
  two here); a time that reaches no step: exit 1. A mission's split is then the clock's (`clock` in the head, the step
  field `time.ms` written: a live flight the original flew with its own split); with `--split` too (since M6g step 9)
  the split stays the one forced and the clock gives only the frames and the pictures (a live reference recorded with
  the split forced, whose pictures decide a step: `MA2A16_LIVE`, `verification.md` "M6g's live missions"). A track's (since
  M6g step 7; its mode has no split) keeps its pictures' moments: what the picture writes for the steps (the sun, the
  ground radar's point, the padlock's camera and the drawn poses: `sim.md` "What the simulation reads from the
  picture") comes at the recording's pictures; past the trace's last step a picture after each step (the frame that
  reads the track's last record among them). When the trace has the step field `pictures` (the recorder's, `trace.md`)
  the pictures the original drew that ran no step come too: before a step's frame as many as its count says, at
  times spread evenly between the last frame's and this one's and before the next step (the count is recorded, their
  times are not); the log counts them ("Pictures: <n>, <m> of them put between without a step").
- `--irregular-pictures <seed>`: before each frame up to two pictures more by chance, each at a time before the next
  step's start (they run no step, only the 128 Hz steps their part has reached): the same trace (`verification.md`
  "The independence of the simulation"). The log counts the pictures.
- `--pictures <folder>`, `--picture-steps <manifest>` (together, with a flight): the flight's pictures at the steps a
  frames' manifest names (`frames.md` "The manifest") written into the folder as frames ("The flight's pictures").
  With `--renderer modern` and without `--headless` the flight runs as headless and the modern picture of each frame's
  snapshot is written beside it ("The modern pictures"); `--press`, `--display-clock`, `--irregular-refreshes`,
  `--frame-times`, `--capture` and `--fullscreen` are refused with it (exit 2). `reborn-headless` and the
  Symbian headless program, not the app, take `--small-pictures` too: classic flat's pictures at 480 x 360, as the
  Symbian player draws them (`render-classic.md` "The small picture").
- `--view <view>` (with a flight): the view chosen at the first step, its key at step 0 before the script's keys
  (`sim::startViewKeys`): `outside` `F2`, `tower` `F3`, `ground` `F4`, `chase` `F6`, `ship` `F8`, `map` `F10`, `clock`
  `F11`; not with
  `--controls-from`. Any other word with a flight: exit 2. `reborn-headless` and the Symbian program take the same.
- `--renderer modern|classic|classic-smooth` (a flight in the window): the picture at the start, above the settings'
  `renderer`; anything else: exit 2 ("--renderer takes modern, classic or classic-smooth: <word>"). With `--pictures`:
  `modern` or `classic-smooth`, the pictures beside the classic frames.
- `--classic-size height|whole` (a flight in the window): the classic pictures' size, above the settings'
  `classic-size`; anything else, or without a flight in the window: exit 2.
- `--touch auto|on|off` (a flight in the window): the controls for fingers (`touch.md`), above the settings' `touch`;
  a scripted flight and a hidden window have them only with `--touch on` here; anything else, or without a flight in
  the window: exit 2.
- `--gamepad on|joystick` (a flight in the window): a gamepad read as one or as a plain joystick, above the settings'
  `gamepad`; anything else, or without a flight in the window: exit 2.
- `--device-script <script>` (a flight in the window): a joystick given by picture (`controls.md` "A script's
  joystick"), for the tests; a wrong entry: said, exit 1. Without a window: exit 2.
- `--gamepad-script <script>` (a flight in the window): the pad's state by picture (`gamepad.md` "A script's pad"), for
  the tests; a wrong entry: its text, exit 1; without a flight in the window: exit 2.
- `--look smooth|flat` (a flight in the window or its modern pictures): the modern picture's look, above the
  settings' `look`; anything else: exit 2.
- `--smooth off|interpolate|predict` (a flight in the window): the modern picture's smooth motion, above the settings'
  `smooth` (`render-modern.md` "Smooth motion"); anything else, or without a flight in the window (headless, the
  modern pictures): exit 2.
- `--frame-pacing steps|original` (a flight in the window; else exit 2): `steps` (the default) moves each frame onto
  the nearest step's moment ("A flight in the window", step 4), `original` keeps the original's pacing as it is. The
  same trace either way.
- `--fullscreen` (any window): borderless fullscreen at the start, above the settings' `fullscreen` (Alt+Enter
  switches it).
- `--display-clock <hz>` (a flight in the window; 1 to 1000, else exit 2): the loop's clock goes on by a refresh of
  that rate per picture, without waiting (the swap waits for nothing): a window flight at 60, 144 or 240 Hz runs as
  fast as it draws and the same each time (the tests and the agents): the clock starts at a constant (1 s), not at the
  system's, so the frames fall on the same refreshes in every run.
- `--video <file>`, `--video-from <s>`, `--video-to <s>`, `--video-every <n>`, `--video-sound <file>` (a flight in the
  window with `--display-clock`, its refreshes regular; else exit 2): "The flight's video".
- `--irregular-refreshes <seed>` (with `--display-clock`, else exit 2): each refresh of the display clock after an
  interval by chance (`core`'s `SimRandom` seeded with it, the program's own and not the simulation's): a quarter to
  three of the clock's refreshes, in quarters; the same each time with the same seed. For the independence tests:
  refreshes at irregular moments must not move the trace (`verification.md` "The independence of the simulation").
  The log's line of the picture names it.
- `--size <w>x<h>` (any window): the window's size at the start in the desktop's units (`platform.md` "The window";
  each from 64 to 16384, else exit 2; default 1280 x 720); the log's line of the picture names the pixels had. With
  the modern pictures their size (default 640 x 480).
- `--frame-times <file>` (a flight in the window): each refresh's times written there ("The frame times"); a path as
  given (relative: the current folder).
- `--hidden-window` (any window): the window drawn and swapped but never shown (the tests: nothing on the desktop, the
  keyboard's focus left where it is).
- `--sound off|original|modern`, `--sound-volume <0..100>`, `--sound-latency <10..500>`, `--sound-interpolation
  nearest|linear|cubic` (a flight in the window): above the settings of the same names ("The sound"); a value out of
  its range or another word: exit 2.
- `--audio-driver <name>` (a flight in the window): the system's sound driver by SDL's name (`platform.md` "Sound");
  default the system's, `dummy` with `--hidden-window` (the tests never sound). The sound's options without a flight
  in the window: exit 2.
- `--renderer`, `--display-clock` and `--frame-times` without a flight in the window (with `--headless` or without a
  flight), `--fullscreen`, `--hidden-window` or `--size` with `--headless`: exit 2.
- `--version`: "Su-27 Flanker Reborn <version>" on the standard output, exit 0; nothing else is read or opened. The
  number is the project's `VERSION` in the top `CMakeLists.txt`, the one place it is set: it is also in the log's first
  line, the windows' titles ("Su-27 Flanker Reborn <version>: <file>"), the traces' and tracks' writer and the
  program file's version resource (`build.md` "The program's resources on Windows").
- `--help`, `-h`: the usage, exit 0. A wrong option or a missing value: the usage and the reason, exit 2.

The log goes through the platform (`platform.md` "The console and the log"): on Windows to the error stream and the
debugger; without a console into a file ("The start").

## The start

`reborn` alone (a double click), or with options that name no work, is a start by a person, who is asked for what is
missing. A run is **nobody's** when an option names its work: `--play`, `--mission`, `--headless`, `--frames`,
`--view`, `--capture`, `--hidden-window`, `--pictures`, `--help`, `--version`; also with the environment's
`REBORN_NO_DIALOGS=1`, which `ctest` sets for every test. Such a run never opens a dialog or a message box, but for one on the iPad and the iPhone (1 and 3 below). What runs and where the game comes from is
decided by `planStart` (`StartPlan`), without files or dialogs.

1. **The game's folder**: `--game`; else the setting `game` ("The settings"); else the program's own folder or its
   subfolder `game`, when it holds the game; on the iPad and the iPhone also the folder the Files app shows as the
   program's (`platform::sharedFolder`) and each folder in it; else, by a person's start, a message says what is needed
   and a folder dialog asks for it (on the iPad and the iPhone: what to copy where, a wrong copy there named, and it is
   looked for again after the OK). A run of nobody's takes the first three and only reads the setting.
2. **Its check** (`--game` above). A folder that is not the game: a box with the reasons, as the log has them, and
   what is needed, "Choose another folder" or "Quit". A folder chosen that passes is kept in `reborn.ini`: its line
   `game = <folder>` written in place of the one in force, else of the default's comment `# game =`, else at the end;
   every other line stays byte for byte (`data::setGameFolderLine`). One given by `--game` is not kept.
3. **The flights**: the menu (`menu.md`), to which every flight returns. A flight named by `--play`, `--mission` or
   `--join` is on a desktop the run's only one: the program ends after it, without the menu (`planStart`); on the iPad,
   the iPhone and Android it is flown before the menu. A flight that ended with an error says its reason in the menu.
   **A network game** is a flight by its options alone: `Options::hosts` with `mission` (the file), or `Options::join`
   ("address" or "address:port") without one; `callsign` and `netAddress` as from the command line. The flight opens
   `NetGame`, waits for the host (up to 30 s; in the menu's window the person can give up, which is no error) and returns `kExitFailed` with the reason logged last. The own address
   to show: `platform::ownAddresses`.

   With `--dialog-answers` instead of the menu: the file's line for alone, host or join, then a
   file dialog for a mission or a track (`*.mis`, `*.trk`, any case; a hosted game: a mission), shown first in the game's
   `MISSION` folder, later where the last one was chosen (within this run). The extension says flown or played; then
   "A flight in the window" with the command line's options. After it the dialog comes again; cancelled, the screen. A
   flight that ended with an error: its reason in a box, then the same.

   On the iPad and the iPhone a program does not end itself and an ended one would leave a black screen: a flight named by
   `--play` or `--mission` is flown first, without asking, and the list comes after it. Not when an option makes the run
   a script's (`StartFacts::script`: `--steps`, `--frames`, `--headless`, `--hidden-window`, `--pictures`, `--keys`,
   `--controls-from`, `--press`, the video's): that flight ends and the process with it.

   **On Android** the start is the iPad's, but the game's folder is asked for and copied (`copyGame`, `GameCopy.cpp`):
   the person chooses it once in the system's window (`platform.md` "The dialogs"), it is copied into `Game` in the
   app's own folder and checked as everywhere. A folder without the game, another version, no room and a copy given up
   are told and the question comes again; "Quit" ends the program. A wrong version's copy stays until the next one
   replaces it. A copy put there by a computer over the cable, in any folder of the app's own, is found without asking.
   Then the menu comes, as everywhere.
   A command line, in a package for tests alone, is `build.md` "The application on Android".

A dialog cancelled, "Quit", or the menu's window closed ends the program with 0. A flight's window closed ends that
flight and the menu (or the dialog) comes again; the program's own end asked for during a flight (the Mac's Command+Q; `platform::quitAsked`) ends the program
after it. The process flies any number of flights: each makes and
takes away its own GL objects, sound and joystick; the window is the menu's (`menu.md` "The window"), without the menu
the flight's own. The options of a flight in the window may be
given to such a start (`reborn --renderer classic`); those that need `--mission` may not.

**Without a console** (started from Explorer; `platform.md` "The console and the log") the log goes into `reborn.log`
in the user's folder, this run's alone; the last run's is kept as `reborn.old.log`. A person's start that ends with
an error, a wrong command line among them, says the log's last line in a message box, so the reason is always logged
last: a flight in the window keeps the first thing that failed and ends its log with it ("The flight failed: ...",
"The flight's files were not all written: ..."), whatever was logged after it. With a console it is only logged.

## A flight without a window

`runHeadlessFlight` (after the game folder's check) reads the flight's file and the scripted controls' and the clock's
traces through the platform and hands them with the game folder's files to `sim`'s `runFlight` (`sim.md` "A flight run
headless"; the same run as `reborn-headless`'s and the Symbian program's), which loads the game's data (`sim.md` "The
game's data"; a missing or damaged `FSIM.LBB`, `SHPLIB.LBB` or `shplib.bin` named, exit 1), reads the flight's file
(`mission.md`; refused with its reason and byte, exit 1), loads it into a world (`sim.md` "A mission loaded"), gives
the world its ground from the map in the map's slot (`MAP0.LBB` for an `FM10` track, else `MAP.LBB`; each block read
once and kept, `map.md`) and runs its frames (`sim.md` "The time loop"): a picture after each step, its time the next
step's first whole ms, or each step's frame at the time `--clock-from` gives (a late picture's frame runs two steps;
a track's past the trace's last step a picture after each),
with `--irregular-pictures` pictures between. After each step the trace's record, then the script's keys of the next
step into the key queue; the quit (7) ends the flight after its step's record (the end dialog), the step limit at
once. A track's with its records to its end or its own quit (`sim.md` "A track played") or `--steps`, a mission's
`--steps` (the scripted keys before their steps), earlier when the game ends the flight (`sim.md` "The flight's end").
With `--trace` the trace's head names this program (`reborn <version>`), the flight (`track` or `mission`), the file's
name and SHA-256, the mode, the split (`none` below `FM15`, else `forced N`, or `clock` with `--clock-from`), the seed
(the head's stamp, or `--seed`) and the scripted controls; after every step the simulation's state; the end
`finished` (a mission's `--steps`, "the track's end", "the track's own quit"), or cut short by "a step limit" (a track
stopped before its end) or "the game ended the flight (<code>)". The log: "Played <file>: <mode>, <n> steps" (or
"Flew") with the end, with a clock or irregular pictures "Pictures: <n>, <m> of them put between without a step", for
a track "The track's records read: <n> of <m>", what the simulation did not make yet (AI aircraft, units), "Wrote
<trace>: <n> steps".

### The flight's pictures

With `--pictures` the flight's frames tell a `FlightPictures` (`src/app/FlightPictures.cpp`: `render/classic`'s, the
same as `reborn-headless` and the Symbian program draw with, `render-classic.md` "A flight's pictures", with the
program's files) of each picture: the scene
(`scene.md`), the 2D overlay's data loaded at the first picture, and at each picture whose step a line of the manifest
names (the first picture of that step) the classic renderer's world drawn (`render-classic.md` "The world: the sky,
the sun and the ground", "The objects": the object list's objects from the snapshot, the cockpit view's subject left
out, the cells' objects by `su27.ini`'s object detail) into an empty 640 x 480 frame, then the scene's overlay made from the drawing state the
world left and drawn over it (the overlay is made at every picture: the cockpit's shown items go on from one to the
next). At the picture's end the frame is written (`frames.md`): the final picture and its palette, the inputs
(`scene::addFrameInputs`, the renderer's `view.centre.*`, `camera.scale.*`, `camera.half.*`, `world.items`), the 3D
world's picture, the primitives of the world then of the overlay as the recorder writes them; named as the manifest's
line names it (`frameFileName` with its view), and at the end `manifest.txt` with a line per frame written and
`digests.txt` with each frame's SHA-256 (`sha256sum`'s form). The drawn
poses are drawn without the older files' prediction, as the reference frames are recorded. The log: "Wrote <n> pictures into <folder>"; a manifest that does not read, a frame that cannot be made
or written, the overlay's data or the objects' models (`shplib.bin`) missing: exit 1; damaged models are logged and
drawn as none. The folder must exist. `ctest`'s `app-frame-<flight>` compares the
frames with the original's (`verification.md` "The pictures' ratchet"); `frame-<flight>` does the same with
`reborn-headless --pictures`, whose frames differ from these only in the writer's name.

### The modern pictures

With `--pictures` and `--renderer modern` (no `--headless`) the headless flight above runs with a `ModernPictures`
(`src/app/ModernPictures.cpp`) around its `FlightPictures`: a hidden window gives a GL context (`--gl`'s), the modern
renderer is set up from the settings (`look` above them `--look`, `field-of-view`, the distances and the detail), the
game's `sun.img` and the objects' models and the map the classic pictures read, and at
the end of each picture whose classic frame was written the same snapshot is drawn by the modern renderer into a
target of the pictures' size (`--size`, default 640 x 480) and written as a 24-bit BMP beside the frame,
`<frame's name>-modern.bmp` (the world alone), then again with the 2D overlay over it (`render-modern.md` "The
overlay"), `<frame's name>-modern-overlay.bmp`; at the end `modern.txt` and `modern-overlay.txt` in the folder, their
manifests (`step <n> [view <v>] file <name>`, `frames.md` "The manifest"). The log names the size, the look and the
field of view, then "Wrote <n> modern pictures into <folder> (modern.txt; with the overlay modern-overlay.txt)". No window to be made, the renderer's shaders refused, a picture that
cannot be drawn or written: exit 1. `ctest`'s `modern-agree-<flight>` compares them with the classic frames
(`verification.md` "The modern picture against classic flat").

### The classic smooth pictures

With `--pictures` and `--renderer classic-smooth` (no `--headless`) the headless flight runs with a `SmoothPictures`
(`src/app/SmoothPictures.cpp`) around its `FlightPictures`: a hidden window gives a GL context (`--gl`'s) with the
frame presenter and the smooth renderer, `FlightPictures::drawSmoothAtSteps` has the smooth driver draw the pictures of
the manifest's steps beside classic flat's (`render-classic.md` "Classic smooth: the picture drawn"; the classic frames
stay as they are), and at the end of each such picture the picture shown is written as a 24-bit BMP of 640 x 480
beside the frame, `<frame's name>-smooth.bmp`: the GL target read back, or the 8-bit frame through the frame presenter
when the driver shows that frame (then also `<frame's name>-smooth-8bit.bmp`, the same frame through its palette on
the CPU), or the picture before when the driver keeps it. At the end `smooth.txt` (every picture),
`smooth-frame.txt` and `smooth-8bit.txt` (the frames shown, both ways) in the folder, manifests as above; the log
"Wrote <n> classic smooth pictures into <folder> (smooth.txt): <g> drawn by GL, <f> the 8-bit frame, <k> kept; the
fewest colours of a GL picture <c> (step <s>)". No window to be made, the shaders refused, a picture that cannot be
written: exit 1. `ctest`'s `smooth-<flight>` reads them (`verification.md` "Classic smooth's pictures").

Files the original reads though they are damaged are read as it reads them, with a warning: a mission whose records
run past the file's end ("a record runs past the file's end", the four `HMASP` missions of `mission.md`) and a track
that ends inside its last record. A file played that has no step records is flown as a mission without keys (it needs
`--steps`).

## A flight in the window

`runWindowFlight` (`--play` or `--mission` without `--headless`): the flight's files and setup as headless, the
settings read ("The settings"), the trace's head kept for the end (the window's keys go into its scripted controls),
`sim`'s `FlightRun` opened (`sim.md` "A flight in a window"), a `FlightPictures` that draws every picture while classic
flat is shown (the classic renderer's world and the 2D overlay over it, as `--pictures` draws its frames; the scene,
the time of day, the views and the overlay's list are made at every picture whatever is shown), then the window ("Su-27
Flanker Reborn <version>: <file>", 1280 x 720 or `--size`'s, resizable, the settings' samples, swap and fullscreen) with the frame presenter
and the modern renderer, which takes the picture's tables (`FSIM.LBB`'s) from the classic one. The log names the mode
at the start, the display's refresh rate, the display clock (and its irregular refreshes), the samples and the
window's pixels had. The loop parts the simulation's
frames (paced as the original, at most 32 a second) from the display's refreshes; at every refresh:

1. The events: the window closed ends the flight; the window left (it lost the keyboard) pauses it, after
   its first picture (not a network
   game: the players share the time), back it goes on
   (`FrameClock::pause`, `resumeAfterPause`: no frame runs meanwhile, then the lateness, at most a second, catches up;
   not with `--frames`); F12 pressed (not its repeats) is counted for this refresh and is never the game's, so is the
   report key (PrtScn, Shift+F12: "The report key"; Shift itself still goes to the game as a key held); any other
   key, pressed, repeated while held or let go, goes by its place through the original's key messages (`sim.md` "The
   window's keys") to the codes for the next frame. The touch controls, when on, take the fingers and the mouse's left
   button first (`touch.md`), and are drawn last over whichever picture. The mouse and the fingers (`platform.md`) move the outside view's
   look while the latest frame's view is the outside view and the setting of the mode shown is on (`outside-mouse`,
   `outside-mouse-classic`): a move with the left or right button held drags, the wheel and two fingers' pinch zoom,
   one finger drags, the middle button resets (`scene.md` "The outside view by the mouse and touch"); the window left
   lets go of the buttons and the fingers. Escape is the program's: the pause's menu (`menu.md`). While a page is open over the flight ("The pages over a flight") the
   mouse, the fingers and the keys are the page's. While the latest frame's view is the map (F10) the mouse's place is its
   cursor and a left click or a finger put down picks the object under it (`scene.md` "The map and the clock"): the
   place taken into the original's 640 x 480 as the mode shows it (classic flat: the frame presenter's place,
   `render::classic::picturePlace` with the setting `classic-size`; the modern picture: the overlay's 4:3 at the window's height), held within it.
   The cursor and the pick are the picture's: none of it reaches the simulation.
2. The loop's clock read: the wall clock, or with `--display-clock` the first refresh's time plus a refresh of that
   rate per refresh before (with `--irregular-refreshes` each refresh's interval by chance); it stands while the flight
   waits for a page over it (`LoopClock`). Whether the next frame is due by it (the first at once, then at the time the pacing set:
   `FrameClock::present`'s due time; the original's levels, a late frame a level slower, its lateness added to the next
   advance; S stops the clock, Ctrl+A speeds it up, `sim.md` "The time loop"); when due, `--press`'s keys of that frame
   (F12 among them counted as the window's F12, Shift+F12 and `prtscn` as the report key), `--mouse`'s gestures of
   that frame (as step 1's), then the outside view's look's target given to the views for the frame.
3. F12: each press counted switches the mode, modern, classic flat and classic smooth in turn, from this refresh on,
   logged ("F12: classic flat", "F12: classic smooth", "F12: the modern picture"); classic flat's drawing of the 8-bit
   picture follows (`render-classic.md` "A flight's pictures"), and the smooth driver draws every picture while
   classic smooth is shown (`FlightPictures::drawSmooth`). Under a debugger on Windows, F12 also breaks into the
   debugger before the program sees it: Windows' user debugger hot key (`UserDebuggerHotKey` under
   `HKLM\SOFTWARE\Microsoft\Windows NT\CurrentVersion\AeDebug`, 0 = F12) runs a breakpoint in a new thread of the
   debugged process. Continue (F5) goes on and the program then gets its F12; the value set to another key (e.g.
   `0x13`, Pause) and a restart move that break off F12.
4. The frame, when due: the window's keys into the key queue (and the trace's controls), the frame
   (`FlightRun::windowFrame` at the loop's clock's ms: its steps and its picture), its pacing ended (`present`, at the
   wall clock's ms, or the loop's with the display clock), then (`--frame-pacing steps`, the default) the next frame
   moved onto the nearest step's moment (`FrameClock::alignNextToStep`, `sim.md` "The time loop": as many frames as
   the original's pacing, each step's state known at its moment, so the smooth motion's delay is a step and not a
   step and the frames' spacing; only at the normal speed). The moment the frame was due (the pacing's due time before
   it ran, and the lateness the pacing adds to its advance after a picture that came late, `FrameClock::advanceLatenessMs`:
   its time stands that much past its due moment; the refresh's own at the first frame, or when it was more than a second late) is kept: the flight's time of
   the frame and the loop's clock since that moment go on together. The frame's snapshot is handed to the modern
   renderer whatever is shown (`ModernRenderer::takeFrame`: its smooth motion keeps the latest steps); the outside view's look read back from the views as they limited it (its
   pitch and zoom, the raise above the ground). A frame the flight ended in (the quit, a track's end,
   `--steps`) ends the loop after this refresh's picture; so does `--frames` (counted in frames).
5. The picture of the mode shown, from the latest frame: classic flat its 8-bit frame through its palette, scaled into
   the window with its 4:3 shape kept, centred (by `classic-size`: the whole height, or a whole factor), given to the frame
   presenter when a frame ran or the mode changed (a picture made while modern was shown drawn now: the world from the
   latest snapshot, the overlay's list as made then); classic smooth the smooth driver's picture
   (`render-classic.md` "Classic smooth: the picture drawn": the GL target drawn once per picture and scaled into the
   window as classic flat, or its 8-bit frame through the frame presenter, or the picture before kept; a mode changed
   without a frame draws the latest snapshot's at once); modern from the latest snapshot and the loop's time since the
   latest frame was due (`render/modern`, "The modern picture"), the outside view's look shown (eased by the loop's
   clock since the refresh before) turning the snapshot's outside camera. On a PC and the Mac the flight's first modern
   picture of the world, and the first after the graphics were made anew, is drawn once its whole ground is made
   (`setGroundWhole`), the loop's clock standing until it is shown (not in a network game, whose players share the time): made a
   part a picture, the ground would come in over the first seconds. On a tablet and a phone it comes so. Then
   the swap (vsync, adaptive or none as the settings say; none with the display clock); without the display clock,
   when the swap did not wait, the loop sleeps a millisecond (with a limit it has waited already, "The pictures'
   pace"). With `--frame-times` the refresh's line. The report
   key's picture is read back before the swap, its classic picture and frame made after it ("The report key"); the
   reports finished since are logged and copied to the clipboard.

### The pictures' pace

The setting `frame-limit` gives the flight's window at most so many pictures a second, in every mode: 60 by default on
every platform, for the battery and less heat (`decisions.md` 2026-12-30); `off` as many as the display shows. The menu
and the editor draw only when something changes and have no need of it. It holds back the pictures alone: the simulation
follows the clock, and the smooth motion draws each picture for its own moment. The program on Symbian has the original's
pace instead (`player.md`).

- **The wait** is at the start of a refresh, before the keys and the clock are read, so the picture shows the latest of
  both; `platform::sleepExactly`, on an even grid (`PicturePace`): a picture late by less than a period does not move
  the ones after it, after a longer stop the grid begins again. None with the display clock or `--video`.
- **A display of a fixed rate** with a swap that waits: a limit at its rate or above does nothing; a whole share of it
  (72, 48 or 36 of 144, within 1 %) takes exactly that share, so each picture stays as many refreshes; any other limit
  shows some pictures a refresh longer than others, so a share looks the smoother. The default is a share of 60, 120
  and 240 Hz; of 75, 90, 100, 144 and 165 it is not ("Computed" below): there `off` or a share is even.
- **A display of a variable rate** (G-Sync, FreeSync, ProMotion) shows a picture when it comes, if the driver lets a
  window's OpenGL do so (the program cannot ask). There a limit a few under the highest rate (141 of 144) keeps the
  swap from waiting: the pace is then the limit's, even, and the keys' way to the picture the shortest.
- **`missed`** in the frame times counts the refreshes past those the limit gives a picture.
- **Measured** (2026-12-26, a notebook's 60 Hz display, a hidden window, 12 s each): 30 gives each of 357 pictures two
  refreshes, their starts 33.33 ms apart (standard deviation 0.06 ms); 40 one and two refreshes by turns; off the same
  as before the setting. Not measured: a display of a variable rate, 144 Hz.
- **Computed** (2026-12-30, `PicturePace` against a display of a fixed rate, a picture drawn in 3 to 4 ms), the default
  60: how many refreshes the pictures stay, and how far a picture's motion is from the time it is seen for, on average
  (root mean square). Without a limit, and on 60, 120 and 240 Hz, every picture stays alike and that is 0.

  | Display | One refresh | Two | Three | The motion off by |
  |---|---|---|---|---|
  | 75 Hz | 75 % | 25 % | | 5.8 ms |
  | 90 Hz | 50 % | 50 % | | 5.6 ms |
  | 144 Hz | | 60 % | 40 % | 3.4 ms |
  | 165 Hz | | 25 % | 75 % | 2.6 ms |

  **Measured** the same day by the same ratios on a 60 Hz display (`T_FREEF.MIS`, a hidden window, vsync,
  `--frame-times`): 48 of 60 as 60 of 75, 197 pictures one refresh and 64 two; 40 as 60 of 90, 107 and 106; 25 as 60 of
  144, 71 two refreshes and 47 three; the default 60 there one refresh each, as without a limit. Not tried on a display
  of 75, 90, 144 or 165 Hz.
- **A measurement of what the device can do** sets `frame-limit = off` in its user's folder (`--user`); with the display
  clock there is no limit anyway.

### Without a numpad

For a keyboard without a numpad (a MacBook, most notebooks), on every platform and in every picture: while an Alt (the
Mac's Option) is held, other keys are the numpad's (`NumpadByAlt`):

| With Alt | The numpad's key | What it does |
|---|---|---|
| the top row's `1` to `9`, `0` | `1` to `9`, `0` | the view turned, `5` ahead, `0` held the peek |
| the arrows | `4` `6` `8` `2` | the view turned |
| `=`, `-` | `+`, `-` | the throttle |
| `/`, P, `.` | `/`, `*`, `.` | farther, nearer; in the cockpit `*` the padlock |

In the original a key pressed with an Alt held is the system's and never reaches the game (`sim.md` "The window's
keys"), so no key of the game is lost; every other key with an Alt stays the system's (Alt+Enter, Alt+Tab, Alt+F4).
What the key stands for goes to the game as the numpad's own (its repeats, its letting go; the camera's steps even in
the modern picture, `scene.md` "A held key"). A key keeps what it was when pressed until it is let go, whatever the
Alts do meanwhile; so a key held before the Alt (the stick to one side) is let go in the game too, where the original's
rule would drop it. A page opened over the flight changes nothing of it: a key held then (R for the throttle) is let go
as the numpad's key it was pressed as.

**The throttle by one key**: R more, D less, held as the numpad's + and - (the original does nothing with either letter);
beside the rudder's Z and X, with the stick on the arrows. A track written has the numpad's keys. On the Mac Command with the arrows up and down is Page Up and Page Down, its top row F1 to
F12, and a Touch Bar shows F1 to F12 with a word for each (`platform.md` "The Mac's Command", "The Touch Bar").

Without an Alt `,` `/` `;` `.` `=` `-` still turn and zoom the outside views (`scene.md` "Without a
numpad").

### The report key

PrtScn or Shift+F12 during a flight in the window (a press, not its repeats; never the game's: F11 is the original's
view key, so it is not used) makes a report of the next refresh with a picture (after the first frame), into the
user's folder's `Screenshots\` (made when missing), each named `<flight>-step<n>` after the mission's or track's file
and the picture's step (`-2`, `-3`, ... when those files are there already):

- `<name>-modern.png`: the modern picture at the window's pixels, as drawn at that refresh (when classic flat is
  shown, the modern picture is drawn first, read back, and classic's drawn over it: the window shows classic);
- `<name>-classic.png`: classic flat's picture of the same step (640 x 480, its 8-bit picture through its palette);
- `<name>-frame.bmp`: the frame's file with its inputs (`frames.md`: the scene's inputs, the 3D world's picture and
  the primitives; `render-classic.md` "A flight's pictures" `writeLatestFrame`), so `tools/frame-replay` draws it
  again (`frame-replay --game <game> <name>-frame.bmp`).

The PNGs are 8-bit RGB without compression (`pictures.md` "PNG"; about 2.7 MB at 1280 x 720, 6 MB at 1920 x 1080).
The refresh reads the window's pixels back (`glReadPixels` of the drawn back buffer, a few ms) and makes classic's
picture and frame after the swap; the PNGs and files are written on a thread of their own, the refresh never waits
for them. The log says "The report key: step <n>; the picture read back <a> ms before the swap, classic flat's
picture and frame <b> ms after it; the files to <name>-*" (on an Iris Xe at 1280 x 720 with 4 samples: the read
back 7 to 15 ms, most of it the GPU finishing the picture, which the swap waits for anyway, so that refresh may come
a refresh late; classic's under 1 ms, 5 ms the first time), then, when
written, "The report of step <n>: wrote <file> (...), ..." (or what was not made). The modern picture then goes to the
clipboard (`Window::copyPicture`, `platform.md` "The clipboard": on Windows a bitmap and the PNG): "The modern picture
copied to the clipboard"; never with `--hidden-window` (the tests do not touch the clipboard). At the end "Reports: <n>
written, <m> not whole" when there were any; the flight waits for the last files at its end.

On Windows 11 PrtScn may open the Snipping Tool instead (Settings, Accessibility, Keyboard: "Use the Print screen key
to open screen capture", on by default in newer builds): the program sees it only when that setting is off; Shift+F12
always works.

### The modern picture

`render/modern`'s `ModernRenderer` (portable, OpenGL ES 2.0's features, `render-modern.md`), made on the heap and
set up from the settings (`look`, `field-of-view`, `ground-distance`), the game's `sun.img`, the flight's map files
(the classic pictures', made at the first picture) and the window's depth and stencil bits: each refresh the
window's area drawn from the latest snapshot: the camera on the window's pixels (the original's vertical angle, a
wider window seeing more at the sides), the sky's and the ground's bands as a backdrop in the settings' look, the
sun's picture, the map's ground (`render-modern.md` "The ground"), the objects (their models, parts, shadows and
marks; `render-modern.md` "The objects"), then the 2D overlay of the latest picture (the
flight's pictures' overlay list and its data, `setOverlay`; the cockpit and the HUD in 16:9, the status line across,
`render-modern.md` "The overlay"; in the map and the clock, no world: their kept picture of classic flat's,
`FlightPictures::background`, under the overlay, `render-modern.md` "The map and the clock"); the target cleared to
the day's sky colour first (the sky's band just above the
horizon in the frame's palette, `scene`'s `horizonSkyBand` and `bandColour`), black while the view draws nothing (no
subject); the objects' poses, the camera and the HUD's attitude by the smooth motion's way (`smooth`, `--smooth`;
`render-modern.md` "Smooth motion"), the renderer given each frame's snapshot as it ran. The log's line of the picture
names the way ("smooth motion off"). It reads only the snapshots, the overlay's list and the map's blocks; nothing it
does reaches the simulation.

### The pages over a flight

The pause's menu and the settings it leads to (`menu.md` "The pause's menu", "The settings in a flight") change the flight's settings between two pictures:
`setModernSettings` for the renderer's (the looks of the hills, the sea, the smoke and the shadows, which need
programs of their own, only where they changed), `ModernRenderer::setWorldSamples` for `antialiasing`, the limit of pictures a second read at each picture,
`FlightAudio::change` for the sound, F12's own switches for `renderer`, the window's fullscreen.

- **The flight waits by the game's own pause for a window left** (`FrameClock::pause`, the sound with it): no frame runs,
  while the pictures go on. The loop's clock stands too, so at the closing nothing is late, nothing is caught up and the
  flight goes on as if the page had never been open: the trace, the track and with a display clock every later refresh
  are the same. What the page's opening finds is what its closing leaves: a pause of the player's own stays (S; it is the
  speed's), and a window left meanwhile keeps the flight paused until it is back. The picture's own time goes on, for
  what comes and goes softly.
- **In a network game** the time is the players' together: the flight goes on under the page, without the player's hand.
  So it does with `--frames` without a `--graphics-script`: a test's run must not hang on a page nobody closes.
- **The regions made anew** for another relief of the hills (`render-modern.md` "The hills' relief") have more of each
  picture's time while the flight waits.

### The settings

The program's own settings: `reborn.ini` in the user's folder (`platform.md` "The user's folder"; `--user`'s with it);
the original's `su27.ini` stays the original's (`data.md`). Lines `name = value`, `#` a comment, names and words in any
case; read at the start of any window (the flight's, the viewer's, the main loop's); made when missing ("Wrote
<path>: the settings' defaults") with its version (`settings-version = 2`) and every setting with a comment, each at
its default **as a comment** (`# smooth = predict`): a setting the file does not set as a value takes the program's
default, so a default changed later reaches every player who has not chosen otherwise; a value the player writes
(removing the `#`) is theirs and stays. The program writes the file only when it is missing or of an earlier version,
and single lines: `game` when a person chooses the game's folder ("The start"), and any setting by its name
(`keepSettings`, for the menu's pages: `menu.md` "The settings").
**The defaults are the device's** (`deviceDefaults`, `src/app/Settings.h`; Marek, 2026-12-27): on a tablet and a phone
(`platform::touchDevice`: Android, the iPad, the iPhone) `data::weakerDeviceSettings`, Medium below
(`menu.md` "The settings"), everywhere else `ProgramSettings{}`, High below. High is too much for an Android tablet's
graphics card (`performance.md`). An iPad Pro (M4) and an iPhone 15 Plus hold it (the same place); an older
one has not been measured and begins at Medium to be safe. That one function gives them to the file's comments, to what
a setting the file does not set takes, and to the menu; `data` is given them and knows no device. A value in a player's
file stays whatever the defaults are. A file written on such a device before that day has the other systems' defaults in
its comments; what it does not set takes Medium all the same.
**A setting written** (`data::setProgramSettingLine`): `name = value` in place of the last line that sets it, else of
the default's comment (`# smooth = predict`), else at the end; a value that is the default turns every line that sets
it into that comment, so a later default reaches the player (all of them: else an earlier line would come into force).
A comment after the value stays; every line of another setting and every other comment stay byte for byte. Read for this by
`loadFileSettings`, without the command line, so an option of one start is never written.
**A file of version 1** (no version line: written with every value, so the defaults of then were pinned, as `smooth =
off` before `predict`) is upgraded once when read: the version's line and a note of the comments' meaning put first, each value that was a default of
version 1 (today's defaults, and `smooth = off`, `ground-distance = 4`, `object-distance = 4`, `detail = 2`) made the comment of today's default, every other line (the player's
own values, comments, lines that do not read) kept as it is; written back and logged ("Updated <path> to the
settings' version 2: <n> values that were the defaults made comments, the defaults now in force"). A value of
version 1 equal to a default then cannot be told from the player's own choice of it: it follows the default (choose
it again to keep it). A line that does not read is logged with
its number and reason and its setting keeps the default; a file that cannot be read or written is logged and the
defaults are used. The command line goes above it (`--renderer`, `--fullscreen`, `--classic-size`, `--touch`, `--gamepad`, `--look`, `--smooth`, `--outside-*`, `--mirrors`,
`--side-marks`, `--sound`, `--sound-volume`, `--sound-latency`, `--sound-interpolation`, `--corrections`, `--callsign`). The tests'
files (`tests/tools/WindowFlight.cmake`, `ModernAgree.cmake`) say the current version, so their values are taken as
they are.

| Setting | Values | Default | What |
|---|---|---|---|
| `renderer` | `modern`, `classic`, `classic-smooth` | `modern` | the picture at a flight's start |
| `fullscreen` | `on`, `off` | `off` | borderless fullscreen at the start |
| `antialiasing` | 0, 2, 4, 8, 16 | 4; on a tablet and a phone 0 | the window's samples (fewer where the driver has not so many) |
| `swap` | `vsync`, `adaptive`, `off` | `adaptive` | how the swap waits for the display |
| `frame-limit` | `off`, 20 to 1000 | 60 | the most pictures a second in a flight ("The pictures' pace") |
| `ground-distance`, `object-distance`, `detail` | 1 to 64 | 64, 8, 8; on a tablet and a phone 64, 2, 8 | the modern picture's reach and detail, times the original's (1: the original's); `ground-distance` the ground's (`render-modern.md` "The ground"), `object-distance` and `detail` the objects' (`render-modern.md` "The objects"); their defaults the highest the desktop PC holds at 144 Hz fullscreen with room, by M5 step 11's measurement (`decisions.md` 2026-12-20, the modern mode's look; the numbers in `performance.md`); a file of version 1 whose values were the defaults then (4, 4, 2) takes today's |
| `object-detail` | 0 to 3, `game` | 3 | the map's objects a flight from the menu or the editor keeps, in the simulation and every picture alike (3 all); `game` the game's `su27.ini`, as the original. A flight named on the command line, one without a window and a menu's script fly with the game's unless `--object-detail` says otherwise (`sim.md` "A flight's object detail") |
| `look` | `smooth`, `flat` | `smooth` | the modern picture's sky and ground: smooth gradients between the bands, or the original's flat bands in their patterns (`render-modern.md`; `decisions.md` 2026-12-20) |
| `night-lights` | `on`, `off` | `on` | the modern picture's lamps as small round points seen from far and the stars, in the look `smooth` only (`render-modern.md` "The night's lights") |
| `detail-fade` | `on`, `off` | `on` | the modern picture's detail coming and going over a quarter of a second, in the look `smooth` only (`render-modern.md` "The fade") |
| `hill-relief` | `off`, `smooth`, `fine`, `strong` | `smooth` (`ProgramSettings::hillRelief`) | the modern picture's hills: each piece of the map lit by itself, joined over their borders, with gullies and ridges besides, with deeper ones; in the look `smooth` only (`render-modern.md` "The hills' relief") |
| `sea` | `off`, `soft`, `waves`, `strong` | `soft` (`ProgramSettings::sea`) | the modern picture's sea: one colour as the original's, the sky in it and the sun's glint, small waves besides, patches of wind and foam besides; in the look `smooth` only (`render-modern.md` "The sea") |
| `smoke` | `off`, `soft`, `strong` | `soft` (`ProgramSettings::smoke`) | the modern picture's trails, smoke plumes, explosions, engines' flames and clouds: ribbons, discs and flat faces as the original's, soft billows, deeper ones with the fire's light in the air; in the look `smooth` only (`render-modern.md` "The soft smoke") |
| `ground-shadows` | `off`, `soft`, `strong` | `soft` (`ProgramSettings::groundShadows`) | the modern picture's shadows: on a level plane as the original's, on the ground's own shape, the same and darker; in the look `smooth` only (`render-modern.md` "The shadows on the ground's shape") |
| `render-scale` | 25 to 100 | 100 | the modern picture's world drawn at so many percent of the window's width and height, the cockpit and the HUD at all of them (`render-modern.md` "The render scale") |
| `field-of-view` | `original`, 20 to 120 | `original` | the modern picture's vertical angle in degrees; `original` the original's (its corners') |
| `classic-size` | `height`, `whole` | `height` | the size of classic flat's and classic smooth's 640 x 480 in the window: the whole height (the whole width in a window narrower than 4:3), scaled sharply (`render-classic.md` "The frame presenter"), or by a whole factor, bars above and below where the height is no multiple of 480 (Marek, 2026-12-24). A file of version 2 written before the setting has no line for it: the default |
| `sound` | `off`, `original`, `modern` | `modern` | the flight's sound: none, the original's (11,025 samples, 8 bits, its mixer bit for bit) or the same sounds mixed smoothly at the device's rate (`audio.md`; `decisions.md` 2026-12-20 "Two styles") |
| `sound-volume` | 0 to 100 | 100 | the sound's volume in %, the output's gain (the samples made stay as they are) |
| `sound-latency` | 10 to 500 | 40 | the modern sound's samples made ahead of the device, in ms, more after a gap (`audio.md`; the original's: a buffer of 372 ms, fixed) |
| `sound-interpolation` | `nearest`, `linear`, `cubic` | `cubic` | how the modern sound reads between a sound's samples |
| `outside-mouse`, `outside-mouse-classic` | `on`, `off` | `on`, `off` | the outside view (F2) turned by a drag of the mouse or a finger and brought nearer or farther by the wheel or a pinch, beside the numpad's steps, in the modern picture and in the classic ones, flat and smooth (the original's style: off unless the player chooses; `decisions.md` 2026-12-21); the middle button the numpad's view again (`scene.md` "The outside view by the mouse and touch") |
| `outside-turn` | 10 to 1440 | 180 | degrees a drag across the window's height turns |
| `outside-invert` | `none`, `across`, `up`, `both` | `none` | a drag's ways turned round (by default to the right the camera goes left round its object, down it goes up: the object as if held) |
| `outside-wheel` | 1 to 100 | 15 | a notch of the wheel: the distance so many percent nearer (away from the player) or farther |
| `outside-nearest`, `outside-farthest` | 1 to 100, 100 to 10000 | 10, 1000 | the mouse's distance within these percent of the numpad's (the original's least and most distance stay) |
| `outside-ease` | 0 to 1000 | 60 | the modern picture follows the mouse, and the numpad's steps in the outside views, by this time constant in ms (0 at once); classic flat follows the simulation's frames |
| `mirrors` | `off`, `game`, `on` | `game` | the original's rear-view mirrors in the cockpit, seen with the cockpit turned up or to the sides by the numpad: never, when the game's `su27.ini` says so (the original's option), or always; in every picture, the cockpit's pictures then the set with them (`scene.md` "The mirrors") |
| `side-marks` | `flags`, `colours` | `flags` | the sides' markings on the aircraft and the units, in every picture: the original's flags and emblems, or the own side's blue and the others' red (`scene.md` "The sides' markings") |
| `joystick` | `off`, `game`, `on` | `on` | whether a joystick connected flies the aircraft: never, when the game's `su27.ini` says so (the original's option, the original's style), or whenever one is (the default: a player who plugs one in flies with it; `decisions.md` "Waiting for Marek") ("The joystick") |
| `joystick-axes` | four of 0 to 7 or `none` | `0 1 2 3` | the device's axes that are the stick across (x) and along (y), the throttle and the rudder; of a joystick with nothing of its own in `controls.ini`; at the default a T.16000M has `0 1 3 2` (`controls.md`) |
| `joystick-invert` | `none`, or any of `x`, `y`, `throttle`, `rudder` | `none` | which of those four are turned round on such a joystick (a throttle whose lever back reads high, a stick the wrong way): the device's lowest the original's highest reading; the window's trace holds the readings turned, so its replay is the same |
| `menu-background` | `live`, `calm` | `live` | the menu's background: the aircraft on its runway, or a plain sky and ground (`menu.md` "The live background") |
| `editor-map` | `perspective`, `flat` | `perspective` | the mission editor's map seen with perspective or without (`mission-editor.md` "The map") |
| `gamepad` | `on`, `joystick` | `on` | a gamepad connected flies the aircraft with the layout of `gamepad.md`, or is read as a joystick like any other (`joystick-axes`); never with `joystick` = `off` |
| `touch` | `auto`, `on`, `off` | `auto` | the controls for fingers over the picture (`touch.md`): on an iPad, an iPhone and Android alone, everywhere or never; not in a scripted flight or a hidden window |
| `record` | `on`, `off` | `off` | each mission flown in the window written as a track into the user's folder's `tracks` (made when missing) as `<mission>-<n>.TRK`, n the first number free from 1 (`--record`, "The command line"); the original has no key for it: its editor's start records |
| `callsign` | 1 to 10 letters, digits and signs of plain ASCII, no `#` | none | the player's name ("The callsign") |
| `sharing` | `on`, `off` | `off` | with the menu open, other devices of the home network find this one and may offer it a mission or a recording, which is asked about first; off: nobody finds it, files can still be given (`sharing.md` "What a device tells of itself") |
| `corrections` | `on`, `off` | `on` | the original's bugs fixed in each mission flown from the menu or the editor, all of them (`corrections.md`); `--corrections` stands above it; a flight named on the command line and a network game have none without that option; a track played has its own |
| `game` | a folder | none | the folder of the player's Su-27 Flanker SCE 1.5 ("The start"), in UTF-8, taken whole to the line's end (spaces, diacritics and `#` too), under 1024 bytes |
| `smooth` | `off`, `interpolate`, `predict` | `predict` | the modern picture's motion between the simulation's steps: the latest frame as it is, between the steps a step behind (with the frames on the steps), or ahead of the latest step and corrected (`render-modern.md` "Smooth motion"); prediction by default, Marek's choice after M5 step 8's measurement (`decisions.md` 2026-12-20, `performance.md`) |

### The callsign

`playerCallsign` (`src/app/Callsign.h`) gives it from one place: an option of this start (`--callsign`, the
network game's), else the setting `callsign`, else empty: then the game's `su27.ini` says it, as the simulation reads
it (`data.md` "The settings"). `data::isCallsign` says for all of them what a name can be: the original keeps 10
characters and a 0, and a `#` begins a comment in `reborn.ini`; `--callsign` with another name is exit 2. A network game's flight takes it
(`network.md`), set on the menu's page Game; a flight alone and its track have `su27.ini`'s.

### The joystick

A flight in the window not scripted (no `--keys`, `--controls-from`, `--press`, `--mouse`, `--joystick`, `--gamepad-script`, `--device-script`: a script
is the pilot), shown (not `--hidden-window`: the tests'), with pictures (not `--frames 0`) and the setting `joystick` not
`off`: the platform's joysticks started and every device read (`platform.md` "Every device"); its buttons, hats and axes
as the player assigned them (`controls.md`), a joystick nobody assigned by `joystick-axes` and `joystick-invert`; the
calibration `--joystick-calibration`'s, else the user's folder's `joywin.ini`, else the default. Logged for each: "The
joystick: <name>, <n> axes, <n> buttons, <n> hats, <n> controls assigned", the calibration's path, then whether it flies
the aircraft by the setting and `su27.ini`; a device taken away. Before each frame its readings go to the flight (`FlightRun::windowJoystick`) and into
the trace's controls; a joystick gone keeps its last readings until it is back (with the touch controls on, its axes
are theirs meanwhile, and so are the axes it has not: `touch.md` "The virtual joystick"). A gamepad is read beside it
and flies by its own layout (`gamepad.md`). Ctrl+C centres it where it is. Tried
with real devices: `platform.md` "The joystick".

### The sound

`FlightAudio` (a flight in the window, not with `--frames 0`): the style from `sound` (off: "The sound: off", nothing
more); the platform's sound started with `--audio-driver`'s driver (`dummy` with `--hidden-window`, else the system's);
the engine's tables read from `FSIM.LBB`; the 17 sounds found as the original finds a data file (the flight's open
libraries, then the game folder), each read and loaded (`audio.md` "The sounds' files"); the style started on the
platform's stream and the volume set as its gain. Logged: "The sound: <style> (<its rate and way>) through <driver>,
volume <n> %; <n> of 17 sounds (missing: <names>)". Without a sound device, the tables or the stream the flight goes on
silent, logged. After each frame the sound is fed the frame's requests and state (`audio.md` "The sound of a flight"),
at each refresh the modern style makes its samples ahead; the window left pauses it (the original's pause closes its
output), back it goes on; the flight's end stops it and logs "The sound's gaps: <n>", how often the device ran out of
samples (`platform.md` "Sound"). The sound reads the world only, so the trace is the same with
every style (`app-window-independence-sound-*`).

### The frame times

`--frame-times <file>`: a text of this program's own (`data`'s `FrameTimes`, portable, written and read back). The
head: `reborn-frame-times 3`; `writer reborn <version>`; `display_millihz` the display's refresh rate in 1/1000 Hz as
the system gives it (0 unknown); `display_clock_hz` (0: the wall clock); then the columns' line, and a line per refresh
of whitespace-separated fields (read too: version 1, which ends at `switch`, and version 2, at `jump_mdeg`):

| Column | What |
|---|---|
| `refresh` | the refresh's number from 0 |
| `time_us` | the loop's clock at the refresh's start, from the first refresh's (with the display clock exactly `refresh` × 10⁶ / hz, rounded down), and the time it stood for the page of the graphics |
| `interval_us` | the wall clock from the swap before to this refresh's swap (0 at the first) |
| `swap` | `vsync`, `adaptive`, `off` (the swap interval in force) or `clock` (the display clock) |
| `cpu_us` | the renderer's CPU time: classic flat its 8-bit picture given to the presenter (and a picture drawn late) and drawn; modern its draw. A frame's own classic picture is drawn inside the frame (`frame_us`) |
| `gpu_us` | the GPU's time of the same, by timer queries (`render-gl.md` "The optional features"); -1 without them or for a disjoint result. A line waits for its query's result (a few refreshes) before it is written |
| `frame_us` | the simulation frame's time run in this refresh (its steps and its picture), -1 when none ran |
| `step` | the step the picture drew (the trace's number of the last step run) |
| `since_us` | the loop's clock since the latest frame ran |
| `missed` | refreshes missed before this swap: with a swap that waits and a known rate, an interval over one and a half periods gives its whole periods less one (with `frame-limit` less those the limit gives each picture); 0 with the display clock. A late swap followed by an early one (the pair within two periods) counts too: the vblanks really lost are the elapsed time over the period less the refreshes |
| `mode` | `modern`, `classic` or `classic-smooth` |
| `switch` | 1 when F12 switched the mode at this refresh |
| `smooth` | the smooth motion's way the refresh drew by: `off`, `interpolate`, `predict` (`off` for classic flat) |
| `behind_us` | how far the state the modern picture drew is behind the picture's moment, in the wall clock's µs (`render-modern.md` "Smooth motion"); -1 for classic flat |
| `jump_mm`, `jump_mdeg` | prediction's correction of the camera's subject when a step came (the pose shown before against the new prediction), in mm and 1/1000 degree; 0 otherwise |
| `ground_us`, `build_us`, `objects_us`, `passes_us`, `overlay_us` | the modern picture's parts' CPU times (`render-modern.md` "Drawing and capturing"): the ground chosen and built, its building alone, the objects decided, the depth's passes drawn, the overlay drawn; -1 for classic flat |
| `models` | the models the modern picture drew; -1 for classic flat |

At the end the log says "Wrote <file>: <n> refreshes" and, for any window flight, "Refreshes: <n>, <m> missed; F12
switched <k> times".

At the end `--capture`'s picture is read back (classic flat: as below; classic smooth: its GL target as shown or its
frame through the presenter, "Wrote <path>: classic smooth's picture of step <n>, 640 x 480", nothing beside it; the modern picture: drawn again off the window
at the window's pixel size and read back, "Wrote <path>: the modern picture of step <n>, <w> x <h>", nothing beside
it; with the touch controls or a network game's notice on: the window's whole picture with them, in every mode), the flight finished (`Flew <file>: FM15, <n> steps`, with the end:
"the game ended the flight (7)" for END FLIGHT or Ctrl+Q; a mission closed or at `--steps` is finished, a track closed
before its end cut short "the window was closed"), "Ended after <n> pictures", the trace written (its head, then its
steps: "Wrote <trace>: <n> steps"). Exit codes as headless.

What it shows: the views of `scene.md` (F1 the cockpit, F2 the outside view with the status line, the others; the
numpad turns them). With nothing to follow (the
player's aircraft destroyed and nothing else in the world) the view draws nothing: the world stays black, and only
END FLIGHT, Ctrl+Q or closing the window ends the flight.

### A flight that comes later

A mission can have the player's flight come after it begins, or by chance (one in eight does not come at all). Until
then the views follow nobody by themselves and classic's picture is black, also with others flying; the player may not
command (END FLIGHT and Ctrl+Q end it all the same). With nothing at all in the world the clock jumps from event to event (`sim.md` "The time
loop"): the 88 minutes of Marek's mission were 62 s. With anything in it they are all there.

**The modern picture is not left black** (Marek, 2026-12-26). As soon as another aircraft is in the world F2 is given
in the player's place, once (the outside view, F2 again the next one; recorded as a key pressed; not in a flight by a
script, nor where the mission leaves the view keys out). Until there is one, or without it, the place where the flight
begins is shown: from 700 m behind its first point and 150 m above it or the ground, towards the next point
(`LateFlight::findPlace`, `showPlace`: a copy of the snapshot with that camera, `FlightNotice::shown`). Nothing of it
reaches the simulation. The aircraft there, the cockpit comes by itself.

In a flight in the window a line over the picture says so, in every renderer: "Your flight comes at
13:28:00. Ctrl+A: faster, Ctrl+Q: end" (with the touch controls without the keys), or "Your flight does not come"; the
log has it too. It is gone once the aircraft is there. `scene::LateFlight` reads the player's group among the world's
events; a track played and a network game have no such line. It lies and is drawn as the host's
(`network.md` "Who is there"); `--capture` then takes the window's whole picture.

### The flight's video

`--video <file>` with `--display-clock <hz>` and `--video-to <s>`: the flight flown at that clock in a hidden window and
each refresh's picture from `--video-from` (default 0) to `--video-to` (its own refresh not written) put into the file,
however long it takes: a video of the display's own motion, no refresh missed. `--video-every <n>` (1 to 1000) writes
every n-th of them alone: the flight, its frames and what the keys do stay those of the clock, so a sketch at
60 Hz / 6 and a full video at 60 Hz show the same moments. The refreshes not written are not drawn. The picture is the
mode's as F12 has it, drawn off the window: modern at `--size` (default 640 x 480) with the edges smoothed by the
setting `antialiasing` (fewer samples where the driver has not so many), classic flat and classic smooth 640 x 480;
the size may not change in one file (F12 between modern and classic at another size ends the run with exit 1). The flight ends at `--video-to` or at its own end, whichever comes first.

The file: a line `reborn-video 1 <width> <height> <hz>/<n>`, then the pictures, R, G, B, A, 8 bits each, the top row
first, nothing between them. 2560 x 1440 at 60 Hz is about 0.9 GB a second. `--video-sound <file>`: the sound of the
same time as a WAV (16 bits, one channel; 48,000 a second in the modern style, 11,025 in the original), by the same
clock (`audio.md` "The sound recorded"), as long as the pictures. `tools/video` makes an MP4 of the two (`video.md`
"The encoder"). The log at the end: "The video: <n> pictures of <w> x <h> into <file>; <n> samples of sound, ...".

### Flying it by hand

From the build folder (`build\windows-msvc-x64`; `Release` flies smoothly, `Debug` may fall to slower levels), with
the game folder `<game>` (the picture at the start is the settings', modern by default;
F12 shows classic flat, then classic smooth, then modern again; `--renderer classic` or `classic-smooth` starts in it; add `--fullscreen` and `--frame-times
freef-times.txt` to see the refreshes' times):

```
src\app\Release\reborn.exe --game <game> --mission T_FREEF.MIS --trace freef.trace --capture freef.bmp
src\app\Release\reborn.exe --game <game> --mission T_FTOFF.MIS --trace ftoff.trace --capture ftoff.bmp
```

The smooth motion's ways side by side (`render-modern.md` "Smooth motion", the numbers in `performance.md`): the same flight with `--smooth off`, `--smooth interpolate` and `--smooth predict`, best fullscreen at
the display's own rate (`--frame-times`' head names it: `display_millihz`; `frame-limit = off` in the settings).

`T_FREEF.MIS` starts in the air, `T_FTOFF.MIS` on the runway. The keys are the original's, by their place on a US
keyboard (on a Slovak one Z is where Y is printed): the arrows the stick (Down pulls the nose up), Z and X the rudder,
F12 the picture (modern, classic flat, classic smooth), Escape the pause's menu with the settings, U the graphics' settings by themselves, PrtScn or Shift+F12 a report ("The report key"), Alt+Enter fullscreen; numpad + and - the throttle, Page Up and Page Down the throttle to its next detent (twice from idle: full power without
afterburner, four times: full afterburner), G the gear,
F the flaps, B the air brake, W the wheel brakes, A the autopilot's bank and pitch hold, H its altitude hold; F1 the
cockpit, F2 the outside view (F2 again: the next object); the numpad's 4 6 8 2 turn the view (the cockpit's look, the
outside view's angle), 5 ahead, numpad * and / nearer and farther (outside); without a numpad with an Alt held ("Without a numpad"), and in the modern picture's outside views, `,` `/` `;` `.` turn it held and `=` `-` are nearer and farther (`scene.md` "Without a numpad"); in the outside view also a drag of the
mouse (either button) or a finger round the aircraft, the wheel or a pinch nearer and farther, the middle button the
numpad's view again (in the classic pictures with `--outside-mouse-classic on`); S pauses, Ctrl+A speeds the time up (S
again: the normal speed); Ctrl+Q ends the flight, as END FLIGHT of Escape's menu. The capture is the last picture shown (Ctrl+Q at the moment
wanted); a relative name goes into the user's folder (`%APPDATA%\Su27 Flanker Reborn\Reborn\`), the trace into the
current folder. Then the flight replayed headless from its own trace:

```
src\app\Release\reborn.exe --game <game> --mission T_FREEF.MIS --headless --controls-from freef.trace --trace replay.trace
tools\trace-diff\Release\trace-diff.exe freef.trace replay.trace
```

"The same: <n> steps" is the check; a flight flown with `--seed` replays with the same `--seed`.

## The main loop

Starts the video, opens a 1280x720 window (in the desktop's units, high pixel density) with an OpenGL 3.3 core
context (OpenGL ES 2.0 with `--gl es2`), loads the GL functions it uses (`render-gl.md`) and logs the context's
version, renderer and vendor and its optional features ("OpenGL's optional features: ...", and those it does not have:
"OpenGL's optional features this driver lacks: ..."). Without such a driver the log names the first function missing
and then, as its last line, which the message box shows, what is needed, what this computer has ("OpenGL 1.1.0 (GDI
Generic)" of Windows without a maker's driver, so also in Windows Sandbox) and what to install. Alt+Enter switches the
window to borderless fullscreen and back (the platform's, `platform.md`). Each
picture: the events (the window closed ends the loop; F12 pressed, not held, writes "F12: the picture's mode (a
flight's)" to the log: the renderers' cycle is a flight's), the viewport to the window's pixel size, the clear colour,
the swap (vsync where the display has it, adaptive first). The settings' `fullscreen` (or `--fullscreen`) at the
start. At the end it logs how many pictures it drew. A flight in the window runs its own loop ("A flight in the
window").

With `--view` the loop draws the page in place of the clear colour, and the keys page through the pages: Right or
Page Down the next, Left or Page Up the one before (both round), Home the first, End the last, Escape ends the
program. Each page shown is logged ("Page n of N: <name>, <where from and what>") and named in the window's title.

This window without a flight or a page (one colour) opens only with `--frames` and neither of them.

Exit codes: 0 done, 1 the game, its data, the window, GL or a capture not had, 2 a wrong command line.

## The data viewer

`loadViewerPages` reads the game folder through the platform (`Files.h`) and makes every page at the start, each an
8-bit picture (frame indices) with the frame's palette it is shown with (`pictures.md` "The frame and the game's
palette"). The libraries are opened and a data file found as the original's loader finds it (`lbb.md`; MAP.LBB and
FS.LBB in their slots). The pages, in order:

| Page | What it shows |
|---|---|
| `palette` | the frame's 256 colours in 16 rows of 16 cells: Windows' static colours at 0..9 and 246..255, the game's from `FSIM.LBB` at 10..245 (the day's colours 170..245 as the file has them, not as a time of day sets them) |
| `SU27.PCX` | the start picture, its pixel + 10 with its own colours at the frame's 10..245 (`pcxFramePalette`) |
| `SW00.IMG`..`SW07.IMG` | the cockpit's pictures, mapped first as they load, then again with the cockpit's light by day (`kCockpitDayLight`), as the original's frame shows them; their gaps black (index 0) |
| every `*.img` of the libraries | `htan.img` (the ADI's tape, again with `kAdiTapeDayLight`), `sun.img` (only the first mapping) |
| every `*.fnt` of the libraries | the font as converted, its 256 glyphs 16 a row, white (index 255) on black, a grey grid (index 248) |

A page that cannot be read or converted is left out with a line "Left out: <file>: <reason>"; the palette or a
library that cannot be had ends the program (exit 1). The drawing through the palette is `render/classic`'s frame
presenter (`render-classic.md` "The frame presenter"): scaled to the window with its shape kept, by a whole factor when it
fits at least once.

The colours of the frame indices the cockpit keeps (its kept colours lie among the day's colours) come from the time of
day in the original's frame: the viewer shows the cockpit's pictures and the ADI's tape with the day's colours at noon
(`sim::paletteAt`, the time of day's keys from `FS.LBB`; without them `FSIM.LBB`'s, with a line among the problems).

## The capture

The page shown, drawn at its own size (one pixel of the capture per pixel of the 8-bit picture, not the window's
scaled picture) off the window through the same shader and read back (`FramePresenter::capture`), written as an
uncompressed BMP: the 14-byte file head (`BM`, the file's size, the pixels' offset 54), a `BITMAPINFOHEADER` (40
bytes: the width, a positive height so the bottom row comes first, 1 plane, 24 bits, `BI_RGB`, 72 dots per inch, no
palette), then the rows from the bottom, each pixel B, G, R, each row padded with zeros to a multiple of 4 bytes. Any
viewer of pictures reads it; no third-party code writes it.

The game folder is only read; a capture goes into the user's folder (`architecture.md` "Data").

## Tests

In `ctest` (`tests/CMakeLists.txt`), none opens a window: `app-help`, `app-version` (exactly the one line), `app-wrong-option` (must fail),
`app-no-game` (a folder without the game: both files named, "was not found"), `app-nothing` (nothing to run and nobody
to ask), `app-view-no-game` (`--view` without the game), `app-capture-no-view` (`--capture` without `--view`), `app-capture-no-file` (`--capture` without its
file); a flight's command line: `app-play-no-game`, `app-trace-no-flight`, `app-debriefing-no-flight`, `app-mission-no-steps` (headless),
`app-play-seed` (a track with `--seed`), `app-play-clock` (a track with `--clock-from` passes the command line), `app-split-range`, `app-clock-and-split` (`--clock-from` with `--split` passes it), `app-keys-and-controls`,
`app-pictures-no-steps`, `app-pictures-no-flight`, `app-view-flight` (a word that is no view with a flight),
`app-window-clock` (`--clock-from` in the window), `app-press-headless`, `app-press-no-flight`, `app-gl-wrong` (`--gl`
other than `es2` or `core`), `app-renderer-wrong`, `app-classic-size-wrong`, `app-touch-wrong`, `app-touch-headless`, `app-gamepad-wrong`, `app-gamepad-headless`, `app-display-clock-range`, `app-renderer-headless`,
`app-renderer-no-flight` (the display's options without a flight in the window), `app-size-wrong` (a size out of
range), `app-size-headless`, `app-irregular-refreshes-no-clock`, `app-rates-wrong`, `app-mirrors-wrong`, `app-pacing-headless`,
`app-look-wrong`, `app-look-headless`, `app-gathering-wrong`, `app-gathering-headless`, the modern pictures': `app-packed-depth-window`,
`app-small-overlay-window`, `app-modern-pictures-window-options`, `app-pictures-classic-window`, the video's: `app-video-no-clock`, `app-video-no-end` (nothing
between its times), `app-video-sound-alone` (its options without `--video`), the sound's options: `app-sound-wrong`,
`app-sound-volume-range`, `app-sound-latency-range`, `app-sound-interpolation-wrong`, `app-sound-headless`; the
outside view's: `app-outside-wrong` (an `--outside-*` value out of its range), `app-mouse-headless` (`--mouse` without
the window). The GL layer's own tests in a hidden window: `gl`, `gl-es2`, `gl-no-optional`
(`render-gl.md` "Tests"). Locally, with the CMake cache variable `REBORN_GAME_DIR` set to the game folder:

- `app-window-start`: "The start" with its dialogs answered from a file and a hidden window: a folder without the
  game refused, another kept in `reborn.ini` with every other line the same; a file that is no flight and one that is
  not there; a mission flown twice and a track played in one process; the next start from the kept folder; a kept
  folder that is the game's no more; cancels. The mission's flights, recorded, are the same byte for byte as one
  flown in a process of its own, and so is its state trace after a track.
- `app-play`: `AIR1.TRK` played 16 steps, its trace written ("ended by a step limit"); `app-play-missing`: a track
  that is not there. The reference flights run by `reborn` and compared: `app-sim-<flight>` (by `reborn-headless`:
  `sim-<flight>`; `verification.md` "The simulation's gate"). Their pictures written and compared: `app-frame-<flight>`
  (by `reborn-headless`: `frame-<flight>`; `verification.md` "The pictures' ratchet").
- A flight in the window, each a few seconds, run one at a time, its window hidden (`--hidden-window`) and its own
  user's folder (`--user`, so the settings' defaults) (`tests/tools/WindowFlight.cmake`; skipped where no window
  opens), the window's `debrf.tmp` in that folder compared with the headless one: `app-window-keys` (`T_FREEF.MIS` with a key script of 1,200 steps, Ctrl+A to speed it, F2 and F1 on
  the way: the window's trace and the headless one the same), `app-window-joystick` (the same with a joystick's
  script, `--joystick`: its readings and Ctrl+C's centring in the window's trace as headless), `app-window-press` (`T_FTOFF.MIS` flown by keys given as
  the window's, `--press`: full throttle, the take-off, the gear, Shift+F, the autopilot, F2, the numpad, F1, Ctrl+Q;
  its trace replayed headless from its own controls: the same), `app-window-record` (the same flight with the setting
  `record = on`: its track in the user's folder's `tracks` the same file as the headless replay's `--record`; played
  headless the window's trace up to its last record's step, the heads and the pitch step left out; played in the
  window at a display clock of 60 Hz the same as headless: `verification.md` "Record and replay"),
  `app-window-capture` (`T_FREEF.MIS`'s last picture
  in classic flat (`--renderer classic`) read back through the frame presenter: every pixel the 8-bit picture it was given through its palette; against the
  headless picture of the same step only reported: the palette's fade follows the g picture by picture, `scene.md`
  "The palette", so a picture depends on the pictures before it), `app-window-f12` (`app-window-keys`' flight at a
  display clock of 144 Hz with F12 pressed at five frames by `--press`: the same trace as headless; its
  `--frame-times` read back by `reborn_frame_times_check --cycle`: every line reads, five switches, each to the next
  mode of F12's cycle (modern, classic flat, classic smooth), a refresh of 1/144 s per line, nothing missed), `app-window-smooth-<way>` (`off`, `interpolate`, `predict`:
  `app-window-keys`' flight at 144 Hz with `--smooth <way>` and F12 pressed twice: the same trace as headless; its
  `--frame-times` read back with `--smooth <way>`: every modern refresh by that way, its `behind_us` at least 0 and
  below a second, and with `--whole-ground`: the ground's building took longer before the first picture than in all the later
  ones; the summary prints the delay on average and at most and prediction's largest correction).
- The classic pictures filling the height: `app-window-classic-<size>` (1920x1080, 2560x1440; `app-window-capture`'s
  flight in a window of that size: the capture stays the picture's own 640 x 480, every pixel) and
  `app-window-classic-smooth-<size>` (F1, F2, then the map with two clicks of the mouse: the trace as headless);
  `app-window-classic-whole` (the setting `whole` from the file, the map and F12).
- `app-window-map` (`T_FREEF.MIS`, 600 steps: the map from step 100 with two clicks of the mouse on it by `--mouse
  click@...`, the clock from 300, the map again from 400, F2 at 500): the map took the clicks, the window's trace and
  the headless one the same (the fast time's frames among them).
- `app-window-touch` (`T_FTOFF.MIS` flown by a script's fingers with `--touch on`: `touch.md` "The tests"): the
  window's trace replayed headless from its own controls the same.
- `app-window-graphics-keys`, `app-window-graphics-touch` (`T_FTOFF.MIS` with the page of the graphics opened twice, by U and by
  the touch controls' menu, used by a `--graphics-script`): pictures with the page over them, the relief's other setting another
  picture and OFF again the first one, the settings written into `reborn.ini`; the trace, and with the keys the track too, the same
  as of the flight without the page. `app-window-graphics-pause` (`T_FREEF.MIS`): the pause's menu by Escape, each of its
  pages, then the flight's end by it: the same as by Ctrl+Q at that picture.
- `app-window-gamepad`, `app-window-gamepad-later` (`T_FTOFF.MIS` and `T_FREEF.MIS` flown by a script's pad:
  `gamepad.md` "The tests"): the same.
- `app-window-report` (`T_FTOFF.MIS`, 40 frames, the report key four times by `--press`: `prtscn` in the modern
  picture and in classic flat, F2 between, Shift+F12 once by `leftshift` held over `f12`): four reports, each read
  back by `reborn_capture_check --report` (its own PNG reader: the CRCs, the stored blocks, Adler-32; the modern
  picture of the window's size and not of one colour, classic's PNG every pixel its frame's picture through its
  palette) and its frame drawn again by `frame-replay` the same; the window's trace and the headless one from its
  controls the same (the key reached no game).
- The independence tests `app-window-independence-<way>` (`ctest -L independence`; `verification.md` "The
  independence of the simulation"): `app-window-keys`' flight through each way of drawing, the table of ways in
  `tests/app/IndependenceTests.cmake`; each with its own settings written into its user's folder (`SETTINGS`: a
  setting that does not read fails it); with `--mouse` the window's flight must have taken some of its gestures.
- `app-game`: found, an OpenGL context, 30 pictures; `app-view`: the viewer from its first page, 30 pictures (both in
  a hidden window); `app-view-unknown`: a file that is no page is refused.
- `app-capture-cockpit` writes `sw00.bmp` into a user's folder of the build (`--user`, a relative name), and
  `app-capture-pcx` `su27.bmp` by its absolute path, each from a hidden window (`--frames 0`); then
  `app-capture-cockpit-equal` and `app-capture-pcx-equal` (`reborn_capture_check`, its own BMP reader) compare every
  pixel with the picture as `data` converts it (`SW00.IMG` mapped first and then with the cockpit's day light, its
  gaps index 0, its colours with the day's colours at noon as `sim::paletteAt` gives them from `FS.LBB`'s keys;
  `SU27.PCX` through `pcxFramePalette`), through the frame's palette. One pixel changed in a capture
  fails it.

**Verified** 2026-12-18 on Windows 11 (Intel Iris Xe, OpenGL 3.3 core): the window shows the clear colour, F12
pressed twice gives two lines, closing the window ends the program, about 60 pictures a second with vsync.

**Verified** 2026-12-19 (the same machine): the viewer's 17 pages load from SCE 1.5 and each one's capture is written;
the window's picture read back shows the cockpit letterboxed in 1280 x 720. Against the original's own 8-bit frame
(SCE 1.5 in classic flat, read out of the running simulator): the capture of `SU27.PCX` equals the start picture's
frame in every pixel's colour (307,200 of 307,200); the cockpit's view straight ahead (F1, `T_FTOFF.MIS` at 12:50,
paused) holds `SW00.IMG` with its hot spot at the frame's top left, and all 128,445 of its pixels in the frame that no
instrument covers have the viewer's frame index (the 1,979 others lie under the needles, the numbers, the ADI and the
compass drawn over it); their colours differ only in the kept colours' five frame indices (225..229), which the time
of day sets (above). `pictures.md` has the facts.
