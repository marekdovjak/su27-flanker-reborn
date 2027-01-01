# The game on Symbian: the menu, missions flown, tracks shown

## Overview

The game on Symbian, whole (`architecture.md` "The game on Symbian"): it begins with the game's menu ("The menu"), plays a
recording or flies a mission chosen there and comes back to it. The flight runs at the original's pace in the modern
look, drawn by the phone's graphics chip ("The modern look"), or in classic flat, drawn by the processor, landscape, on the
whole display: 640 x 360, on the E6 640 x 480 ("The display's rows"); the pilot flies by the fingers and by a keyboard, the
E7's and the E6's own or one connected ("Flying"). A
text file on the card may name a flight that begins at once instead of the menu ("What it plays"). The flight is heard ("The sound"). No
mission editor, no network game. Built with compilers A and B (`build.md` "Building for Symbian"),
checked in EKA2L1 (below); on the phones the menu's start and classic flat's flights without a hand on them (2026-12-28:
the E7, the 808, the X7) and the modern look's (2026-12-29: the same three, the N8, the E6 and the 701), the rest by hand
(Marek).

## Scope

Owns: the player's program (`tools/symbian/player/`), the Symbian code it shares with the headless program and the
window test (`tools/symbian/shared/`), the player's file, its log, its check in the emulator. Does not own: the
flight it runs (`sim.md` "A flight in a window", "The time loop"), the picture it draws (`render-modern.md`;
`render-classic.md` "A flight's pictures", its size: "The small picture" there), the touch controls themselves (`touch.md`: their
layout for a small phone, what each finger does), the menu's pages (`menu.md`), their elements and drawing (`ui.md`),
the keys' effects (`sim.md` "The keys"), the builds (`build.md`),
the window server's ways and the budgets (`architecture.md` "A window with EGL and OpenGL ES 2.0", "The budgets").

## Key Files

- `tools/symbian/player/` — the player's program, every file of it; its parts:
- `tools/symbian/player/PlayerSymbian.cpp` — the Symbian part: the window, the threads, the picture shown, the
  player's file, the log; the window's fingers and keys put into the flight's queue.
- `tools/symbian/player/ScreenGl.h`/`.cpp` — the picture and the controls, or the menu's page, shown by the graphics chip
  (EGL, OpenGL ES 2.0).
- `tools/symbian/player/ModernFlight.h`/`.cpp` — a flight's picture in the modern look: the modern renderer and the
  controls given to the graphics chip, the phones' settings, what a picture took.
- `tools/symbian/player/PlayerMenu.cpp` — the menu: its input, the files found and read, the flights from it.
- `tools/symbian/player/PlayerFlight.h` — a flight as the menu asks for it, and what it leaves for the pages after it.
- `tools/symbian/player/ModelBook.h`/`.cpp` — the encyclopedia's files read and its model drawn by classic flat.
- `tools/symbian/player/LiveScene.h`/`.cpp` — the live scene behind the menu's pages: loaded, stepped, drawn by the
  modern renderer.
- `tools/symbian/player/Heap.cpp` — compiler B's `new` and `delete` taken from the thread's own heap.
- `tools/symbian/player/PagePainter.cpp` — a page drawn by `render/ui`; `tools/symbian/player/GlFunctions.h`/`.cpp` — the
  OpenGL functions given to the GL layer (`render-gl.md` "The loader"), the driver's questions answered without it, the
  chip's memory, "The first draws".
- `tools/symbian/player/PlayerRun.cpp` — the portable part: the line read, the flight run and paced, each picture
  handed over (the modern look's asked for, classic flat's small one shown).
- `tools/symbian/player/PlayerBridge.h` — between the two parts, built-in types only.
- `tools/symbian/player/PlayerControls.h`/`.cpp` — the controls of a mission flown or a recording watched: the fingers and keys taken, given to the
  flight before each frame.
- `tools/symbian/player/PlayerKeys.h`/`.cpp` — the phone's keyboard as the game's keys.
- `tools/symbian/player/PlayerSound.h`/`.cpp` — a flight's sound: the game's sounds read, `audio`'s styles fed, the volume;
  `tools/symbian/player/SoundStream.h`/`.cpp`, `tools/symbian/player/SoundSpeaker.h`/`.cpp` — the ring of samples, the
  thread behind it with the system's stream and the phone's volume keys ("The sound").
- `tools/symbian/player/HandScript.h`/`.cpp` — a script's hand for the checks ("A script's hand").
- `tools/symbian/player/TouchLayer.h`/`.cpp` — the controls' picture drawn by the processor, in whole numbers.
- `src/app/VirtualJoystick.h`, `src/app/VirtualJoystick.cpp` — the virtual joystick as the flight's (`touch.md` "The virtual joystick"), built
  into the player from its place.
- `tests/unit/player/` — the tests on the desktop: the keys, the controls' picture, whole flights and the menu by a
  script (`tests/unit/player/Phone.h`: the phone they run on).
- `tools/symbian/touch/` — a program of its own that shows and logs the fingers and keys a phone tells ("The fingers'
  test").
- `tools/symbian/shot/` — a program of its own that keeps a picture of the phone's screen ("A picture of the phone's
  screen").
- `tools/symbian/player/CMakeLists.txt`, `tools/symbian/player/symbian.toml` — compiler B's target and package (UID
  0xE527000F), on the phone "Su-27 Flanker Reborn" with the icon `icon.svg` (`build.md` "The icon"); compiler A's build is in `tests/symbian/build-gcc14.cmd` (UID 0xE527000E).
- `tools/symbian/player/run-player.sh` — the check in EKA2L1: the pictures against the PC's, the pace, the back key;
  `tools/symbian/player/run-flight.sh`, `tools/symbian/player/run-menu.sh` — a mission flown, the menu used;
  `tools/symbian/player/run-away.sh` — another program in front.
- `tools/symbian/player/compare-screen.py` — a captured screen against the PC's frame of the same step, scaled the
  same way.
- `tools/symbian/shared/` — shared by the Symbian programs: `Bridge.h` (the built-in types between a program's two
  parts), `SymbianIo.h`/`.cpp` (files, the log, a flight's memory, the counter), `FlightIo.h`/`.cpp` (a flight's
  command line in the program's folders, the flight's file found, the game's files, the flight's host),
  `AppWindow.h`/`.cpp` (the full-screen window, also the window test's), `FloatToLong.cpp` (what compiler B's runtime lacks).

## What it plays

The first line of `E:\Data\Su27FlankerReborn\player.txt` that is not empty (`#` starts a comment), the file next to the
game folder `Game\` (`architecture.md` "Data"), says what the program begins with. **Without the file, or without a line
in it: the menu.** A line that begins with `-menu` is the menu too, with words for the checks: `-trace <file>`, the
trace of the first mission flown, and `-renderer classic`, the menu's flights in classic flat. The program started with `-menu` on its command line (`coda.py ... run
reborn_player_clang.exe -menu`) shows the menu whatever the file says. When the menu cannot be shown (no OpenGL ES 2.0,
no memory) the first track of `Game\MISSION\` by name is played (on the CD `AEROS_D.TRK`).

Any other line is a flight that begins at once and ends the program with it. It is either a track's file name, played as
`--play <name>`, or a flight's command line as the headless program takes it (`sim.md` "A flight run headless":
`--play AIR1.TRK`, `--mission T_FREEF.MIS --controls-from <trace>`, `--steps`, `--seed`, ...; the game folder `Game\`
unless `--game` names another; no `--pictures`). A `--mission` without `--controls-from`, `--keys`, `--joystick` and
`--pacing steps` is flown by hand, and needs no `--steps`: the pilot ends it; everything else is only shown. Such a flight
is the original's as everywhere (the seed 0, the object detail of `su27.ini`, no corrections) unless `--seed`,
`--object-detail` or `--corrections` says otherwise. The words of the player's own
(and `--sound`, `--sound-volume`: "The sound"):

| Word | What it does |
|---|---|
| `--pacing original` | the default: the frames paced as the original paces its pictures (`sim.md` "The time loop": `FrameClock::pace` and `present`, at most 32 a second), the drawn poses predicted as the original predicts them for older files |
| `--pacing steps` | a picture after each step at the step's moment (16 a second), the drawn poses not predicted: each picture the one the headless program and the reference frames draw at that step (for checking the picture) |
| `--renderer modern` | the default: the modern look, by the graphics chip, with the settings of `User\reborn.ini` over the phones' own ("The modern look") |
| `--renderer classic` | classic flat, by the processor |
| `--hold <step>` | the first picture of that step or later stays on the screen, the flight stops there (`player.held=yes` in the log) |

A track played to its end starts again (`player.again=`); with `--hold` it stays at its last picture. A flown mission
that ends (END FLIGHT in the menu, Ctrl+Q, `--steps`) ends the program.

`--trace <file>` writes the flight's trace in two files, since the head (with the controls given) is known only at the
end and the file cannot be put together in the phone's memory: the steps into the file named, the head into the same name
with `.head`. The head before the steps is the whole trace (`cat live.trace.head live.trace > whole.trace`), which
`reborn-headless --controls-from` replays.

## The menu

The desktop's own menu (`menu.md`), its library and its pages for a phone, without what a phone has not here: no
mission editor, no network game, no SHARE, and no search on a phone without a keyboard (the program
has none of its own to show) until a letter is typed on one connected. `player.keyboard=` in the log is what the phone says
of itself: the E7 and the E6 say nothing of their keyboards (error -5) and are known by their machine numbers
(`HAL::EMachineUid`, `0x2002BF96` and `0x20023767`, read from the phones 2026-12-28 and 2026-12-29).

- **Where it runs**: in the flight's thread, so that a page and a flight never run at once and a page's files are read
  with the flight's memory. The page is made there (`ui`'s shapes) and drawn in the window's thread, which has the
  OpenGL context: into a texture of the display's size, shown turned as the picture is. The menu's thread waits until its page is
  drawn. Its letters are larger than on any other device (`menu.md` "The phone").
- **Its memory** (the list, the shapes, the debriefing's names, the painter: some megabytes) is taken once by
  `User::Alloc` and stays (`operator new` of compiler B is too small, `build.md`). Everything else is the flight's memory
  and is freed after each use, so ten flights leave no more in use than one.
- **The files**: the game's folder and `User\missions`, `User\tracks` (`architecture.md` "Data"), the list and its order
  the desktop's (`menu.md` "The list of missions"). Their lines are read a part at a time between two looks at the
  fingers. The mission flown last is kept in `User\last-mission.txt` as on the desktop.
- **The input**: the first finger is the pointer; a second one is looked at only on the encyclopedia's model. The keyboard's arrows move, Enter,
  Space and the middle of the E6's arrows press, Backspace and Escape go back, letters go into the search; Tab, Home, End,
  Page Up and Page Down as on the desktop.
- **What a mission from the menu flies with** is what it flies with on the other platforms: its seed is the phone's clock
  (the seconds since 1970), so what a mission leaves to chance comes out anew each time; the map's objects are kept by
  `object-detail` of the settings (3, all of them) in the simulation and the picture alike, so what is seen can be hit; the
  original's bugs are fixed unless the page GAME says no (`corrections.md`). A recording has all three from its own flight,
  the game's recordings are the original's. The mission that writes its trace (`-trace`) keeps the seed 0, the game's detail
  and the original's bugs, to be compared. The log: `player.rules=`. The whole object detail costs the
  simulation next to nothing ("What the whole object detail costs"). Should it cost a phone too much, it is one number for
  both: `settings.objectDetail` in `ModernFlight.cpp`'s `phoneSettings`, or `object-detail` in
  `User\reborn.ini` on that phone alone.
- **A flight** is flown as any other ("Flying"); a recording has the buttons to watch it (`touch.md`: the view, the
  pause, the menu with END FLIGHT). Escape, the right soft key and, for a recording, Backspace end the flight and not
  the program. Then the page after it with the debriefing. The debriefing's names of objects come from the original's editor
  (`Game\SU27.EXE`); without it they are numbers.
- **The settings**: PICTURE (the mirrors and the side marks), GRAPHICS (the modern look's, "The modern look"; not with
  `-renderer classic`), SOUND (the style and the volume), GAME (the flight recorded or not, the original's bugs fixed or not); the others do nothing here
  and are not shown (`menu.md` "The settings"). They are kept in `User\reborn.ini`, the
  desktop's file (`app.md` "The settings"), its other lines left as they are.
- **A flight recorded** goes to `User\tracks\<mission>-<n>.TRK` as it is written, the way a trace does, and is offered on
  the page after the flight and in the recordings. A flight that writes a trace is not recorded.
- **The encyclopedia** (`encyclopedia.md`): its files (the models, `TECH.DAT`, the names in `SU27.EXE`) lie in the
  flight's memory while its page is open and are freed when it is left, so nothing else is read meanwhile. `ModelBook`
  draws the model by classic flat (`WorldView::objectsAlone`: the object over
  nothing, no sky, no ground) with noon's colours and a light from the viewer's upper left, at the finest level of detail.
  Its size is measured once from three looks far away: the kind's own radius in the game is what hits are looked for in,
  and a model may be many times larger or smaller. The picture is drawn again only when it is turned, and lies between the page's
  two layers (`PagePicture`), as on the desktop.
- **The end**: QUIT, or the program closed from the phone's list of programs. Another program in front only makes the page
  wait ("How it runs", "Another program in front").

### The live background

The same scene as on the other platforms (Marek, 2026-12-28; `menu.md` "The live background": the aircraft on its
runway at the device's time of day, live, by the modern renderer), its mission and camera from the same source
(`scene/MenuScene`). What differs is where it runs and how much of it a phone draws:

- **Loaded in a thread of its own** (`EPriorityLess`, its own heap and files) beside the menu, begun once the first page is
  shown. The thread stays, asleep, with the scene's memory, until the scene ends: before every flight, which so has the
  phone's memory for itself, and at the menu's end. After a flight it is loaded again.
- **Stepped in the menu's thread, drawn in the window's** into a texture of its own with a depth buffer (24 bits where the
  chip has them: with 16 the world takes twice as many passes). Every page is drawn over that texture, so a page that
  follows the fingers costs no drawing of the scene; while they move it, the scene rests. The menu's thread waits while a
  page is drawn, so the two never use the scene at once. The blocks of the map are read while it is drawn: what
  `SymbianIo` allocates comes from the heap of the thread that opened it, whichever thread asks.
- **The renderer** is made without its overlay and with the smooth look's shaders alone
  (`ModernRenderer::Parts::SmoothWorld`, `render-modern.md`): the 808's chip refuses the program of the cockpit's pictures
  ("Too many texture accesses"), the X7's has no memory for it (2026-12-28). The models are built one a picture, when they
  are first seen (`setModelsAsNeeded`), the ground within a budget of its own; its distances and detail are its
  own (`LiveScene.cpp`'s constants), whatever the page GRAPHICS says.
- **Fast enough by three things**, each measured on the 808 (2026-12-28; 153 to 176 ms a picture without them, about 20
  with them, 14.5 pictures a second of the simulation's 16): the map's objects gathered into one draw
  (`render-modern.md` "The objects gathered"; the driver takes about 0.1 ms a draw, however small, and there were 837),
  the scene's own nearest and farthest distance (`kMenuSceneNearest`, one pass of the depth instead of two to four), and
  the texture above. The pixels cost next to nothing there: a picture of 80 x 45 took as long. On 2026-12-29, with the
  gathered objects kept together while an aerial turns and the ground in cells (the build of the modern flight's branch,
  cb8233d; the phone locked, so only the work a picture counts): 15 ms a picture, the longest 16 to 18 in two runs, where it
  had been 111; while the scene still loads, up to 140.
- **Trap: a vertex shader that stops the 808's chip for good.** The ground's shader compiled and linked, but its first draw,
  of six indices, never ends when it reads the fourth number of `normalStyle` too (2026-12-28; why is not known). So the
  shader leaves it, and what a style means for the drawing is in the kind (`GroundKind::FilledPolygon`). After such a stop
  CODA still answers; with the program ended by its id the chip came back by itself within two to ten minutes, twice.
- **What it draws with**: the sky's bands, the ground, the models, the gathered objects; at night the stars and the
  airfield's lamps too. The sun, the marks and the smoke's and trails' program are made and linked but draw nothing in it
  (counted on the desktop for this scene at 23:38 and 13:00, 2026-12-29; the 808 ran it at both times without an error).
- **It comes in** over the calm picture as elsewhere, once the ground near the aircraft and the models are made.
- **Off** with `menu-background = calm`; for the rest of the run after an error or when a picture takes too long on
  average; and until the file is deleted when `User\live-scene.txt` says that two tries did not come to their end (a
  graphics driver may stop the whole phone: the file is written before the scene's first picture and deleted once it has
  been seen and measured, or was left in order).
- **The log**: `player.scene_loaded=` (ms), `player.scene_seen=` (ms after, its parts), `player.scene_pictures=` (the
  window's thread's time a picture and what of it went where), `player.scene=off:` and why.

## Flying

The fingers and the keys go the way `reborn`'s window gives them (`touch.md`, `app.md`), so the simulation sees a
joystick's readings and the window's keys, and the trace holds them: `scene`'s `TouchControls`, `TouchKeys` and
`VirtualStick` with the small phone's layout (`touch.md` "The layout", `TouchArea::pocket`), then
`FlightRun::windowJoystick` and `windowKey` before each frame. The window's thread puts each event into a queue of 64
under the mutex (a finger's move takes the place of its move still waiting; with no room left all is dropped for one
"all let go", so nothing stays held), its place turned into the landscape picture's; the flight's thread empties it at
its next frame. A screen's change lets go of everything.

- **The fingers**: the window asks for every finger (`RWindowBase::EnableAdvancedPointers` before it is activated); each
  event's `TAdvancedPointerEvent::PointerNumber` says whose it is. With only one finger told the flight still flies: the
  throttle stays where it is left, then the same finger takes the stick.
- **The outside view's camera** is the other platforms' (`scene.md` "The outside view by the mouse and touch"): the fingers
  the controls do not take go to `TouchGestures`, one turns the camera (`OutsideLookControl::drag`), two bring it nearer or
  farther (`pinch`), in shares of the picture's height. The fingers are taken before every picture, those between two of
  the simulation's too, and each picture is drawn with the look of its own moment, eased (`ModernFlight::turnCamera`): the
  camera moves at the pictures' rate, not at the simulation's. The numpad's steps (Shift with an arrow) come eased by
  `OutsideFollow`, held keys by the clock (`CameraKeysHeld`). With `--pacing steps` nothing is eased.
- **In a flown mission** the corner's tap and Backspace do not end the flight: both are the pilot's.
- **A key hides the controls** but for the menu's button, unless a finger is down; the next finger shows them.

### The keyboard

A key that gives no letter or sign (the arrows, Space, Backspace, Enter, Tab, the F-keys, the numpad and what is above the
arrows) acts by its scan code when it goes down. Every other key acts by the character it
gives (its `EEventKey`), which on the E7 depends on Fn, and is let go by its scan code; so a digit written with Fn works.
A keyboard connected (by USB where the phone takes one, by Bluetooth) comes the same way, with the scan codes of
`e32keys.h`: its keys are the PC's by their places (`sim.md` "The window's keys").

| Key | What it does |
|---|---|
| The arrows | the stick (down pulls the nose up); with Shift the view turned (numpad 4 6 8 2), repeated while held |
| R, D | the throttle up, down while held |
| Z, X | the rudder |
| Space, the middle of the E6's arrows | fires; Space with Shift the look ahead (numpad 5) |
| Backspace, Enter, N | the next weapon, the lock (Tab), the target (`` ` ``) |
| U, Y | the outside view, the map; again: the cockpit |
| 1 to 6 | the master modes |
| `(` `)` | `[` `]`, the attack orders |
| On a whole keyboard F1 to F8, F10, F11, Tab, `` ` ``, the numpad, Page Up and Page Down, Home, End, Insert, Delete | the game's own, as on a PC: the views, the lock, the target, the view turned and brought nearer, the throttle |
| The other letters and signs, Ctrl with a letter | the game's own (G the gear, F the flaps, B the air brake, W the wheels, C the gun, I the radar, O the EOS, Q the decoys, S the pause, Ctrl+Q the end, Ctrl+E the ejection, ...) |

### The controls' picture

In the modern look the graphics chip draws the controls, by `render/touch` as on the other platforms. With classic flat's
picture the processor draws them, for its picture may have to be shown without the chip: the programs are built without the processor's floating-point unit, so `TouchLayer` draws `TouchControls::shapes` in
whole numbers by the rule of `render/touch`'s shader into a layer of 640 x 360 (colours multiplied by their alpha). The
layer is kept in tiles of 40 x 40: only the tiles of shapes that changed are drawn again (`takeDrawn` names them), and only
those are given to the graphics chip, which lays the whole layer over the picture. Without the chip the tiles with
anything in them are laid over by the processor. The shapes are worked out at every other picture (they are in floating
point).

## How it runs

- **Its threads.** The program's main thread makes the window's thread and waits for it: a main thread's stack is small,
  and making the modern renderer takes more. In what follows "the main thread" is the window's.
- **The flight and the window.** The flight's thread (256 KB of stack, a heap of up to 64 MB, as the headless program's:
  `architecture.md` "The budgets") runs `sim`'s `FlightRun` frame by frame by the wall clock (the fast counter) with
  `render/classic`'s `FlightPictures`, which in classic flat draws every picture and else only makes what is to be drawn. It
  puts each picture (8-bit, its palette, its step; in the modern look only the request for one, "The modern look") into the
  shared slot under a mutex, completing the main thread's request. The main thread owns the
  window and waits for the window server's events, the next picture and the flight thread's end at once; of an event and a
  picture that are both there the event is taken first (with the modern look's pictures one after another the next is
  always ready, and a finger or a key would never be taken: EKA2L1's flown mission showed it); a picture
  is drawn from the slot as soon as it comes, the latest one only. The main thread runs a little above the flight's
  (`EPriorityMore`): its work is short, and a picture ready is shown at once. Its stack is 192 KB: what draws there
  (`render/ui`, the letters of `ui`, `render/modern`) keeps no large array on it (the emulator does not notice an
  overflow, `architecture.md` "EKA2L1").
- **Memory**: `new` takes from the calling thread's heap, with compiler B by this program's own `Heap.cpp` (`build.md`
  "Traps").
- **Classic flat's picture**: the processor draws it at the screen's 360 rows, 480 x 360 (`render-classic.md` "The
  small picture"), and it is given to the graphics chip as a texture of indices (`ScreenGl`). The chip looks the
  colours up in the palette's texture, puts the picture in the middle pixel for pixel, black bars beside, lays the
  controls over it and turns both. So a picture is copied twice, into the shared slot and into the chip's texture. The
  window's configuration has neither alpha nor depth nor samples. Where EGL
  or a shader fails, the player shows the pictures the older way: through the palette into a bitmap of the screen's
  size (32 bits), put into the window with one `BitBlt`; the log says which (`player.shown_by=`). Without the focus (a
  locked phone) `eglSwapBuffers` waits long, on the E7 about 370 ms (**measured** 2026-12-28): measure only on an
  unlocked phone. Landscape always: the window follows the screen's mode (`AppWindow::FollowScreen`); in a portrait mode
  the picture is turned a quarter, the way that takes it to a landscape mode's lie (the modes' rotations), so it lies
  the same on the phone however the screen turns.
- **The pace**: the original's (`sim.md` "The time loop"), but always at its quickest level, at most a picture in 31 ms.
  The original goes to a slower level after a late picture and comes back only after many early ones; on the phones it
  so slept half of the time after one slow picture (**measured** 2026-12-28).
- **Another program in front** (a call, the locked keys, the red or the menu key: the red key itself never reaches a
  program), once this one has had the focus: as on the iPhone (`platform.md` "Behind another program") the flight stands and
  goes on where it was. The window's thread lets every finger and key go (`Lost`) and sets `away`; the flight's thread comes
  to it at its next frame or wait (`Player::waitWhileAway`), closes the sound's stream, so the call has the sound and the
  volume keys, writes the log and waits on a semaphore: no step, no picture, no processor taken. In front again the last
  picture is shown at once, the stream opened anew, and the time away is taken off the flight's clock (`Player::stood`), so
  its trace replays as that of a flight never left. The menu's pages wait the same way, then draw and go on with their live
  scene. The log: `player.focus=`, `player.away=`, `player.back=`. A program started without the focus (a locked phone) goes
  on until it has had it. Checked on the desktop (`PlayerFlightGameTests.cpp`, `PlayerMenuGameTests.cpp`) and in
  EKA2L1 (`run-away.sh`, "Another program in front, checked"); not tried on a phone, nor is it known what the chip does
  with this program's textures when another one needs its memory meanwhile.
- **The phone's list of programs** has the player in it with both compilers: the window group is named as applications name
  theirs (`AppWindow.cpp`). Closed there (`EEventUser` with the system's shutdown) it ends.
- **The end**: Escape, the right soft key or Backspace (as a key or a key's scan code), a tap in the
  screen's top right corner (64 pixels; touch phones, the emulator; only a track of the player's file); from the menu
  the keys end only the flight ("The menu"); the red key where it comes as a key; or the program closed from the list of
  programs; or the flight's thread ending (a flight that cannot be played). The flight stops at its next frame; its thread is waited for 5 s, then ended.
- **Waits** of the flight's thread go through a timer of its own (`RTimer::HighRes`): in EKA2L1 a `User::After` of
  50 ms took 4 to 90 s now and then.
- **The screen stays lit**: `User::ResetInactivityTime()` every 32 pictures.
- **The log** `E:\Data\Su27FlankerReborn\User\reborn-player-<gcc14|clang>.txt` (and `RDebug`), written whole every
  5 s and at each flight's end: `player.flight=`, the flight's own lines, `player.rules=` (the seed, the object detail, the
  original's bugs fixed or left), `player.first_picture=` (its frame's ms),
  `player.shown_by=` (`OpenGL ES 2.0`, or `the window server:` and why), `player.frame=` (the first eight frames and any later one more than a second after the one before: its time, step
  and wait), `player.screen=` (the mode, its size and rotation, the turn: 0 none, 1 clockwise, 2 anticlockwise),
  `player.pace=` every 5 s and `player.played=` at the end (from the second frame's end, so that the first
  picture's lateness made up in the second does not count: the wall clock's ms, the steps, the pictures shown, the
  steps a second), after each of them `player.work=` (how many ms the flight's thread worked on a picture on average: the
  step, the drawing, the picture handed over), `player.key=`, `player.key_down=`, `player.tap=`, `player.focus=`, `player.away=`
  and `player.back=` (another program in front), `player.held_step=`,
  `player.held=yes`, `player.again=`; of a flown mission `player.controls=` (whether its joystick is read and the controls
  drawn), `player.flying=yes` after the first picture, `player.input=` (the fingers, the most at once, the keys),
  `player.outside=` (how far the outside view was turned, up and brought near when the flight ended), `player.trace=`;
  of a script's hand `player.hand=` and `player.hand_picture=` ("A script's hand"); of the menu `player.menu=yes` once its first page is shown, `player.keyboard=`, `player.files=` (how
  many are in the list), `player.lines_read=` (ms), `player.left=yes` (a flight ended by a key),
  `player.debriefing=`, `player.recorded=` (the recording's file, or `failed`), `player.encyclopedia=` (its objects and
  texts), `player.encyclopedia_read=` (ms); after each flight `player.flight_end=` with the heap's size and what of it is in use; at the
  program's end `player.thread=`, `player.exit=` (why), `player.end=ok`.

## The sound

The game's own sounds by the two styles of the other platforms (`audio.md`), the modern one by default.

- **From the flight's thread** (`PlayerSound`): after each frame of the simulation `audio::FlightSound` makes samples for
  100 ms ahead (more than on a computer: the pictures come 31 ms apart and one may take long), 22,050 a second in the modern
  style (twice the game's own rate, a line between two samples), 11,025 in the original's. They are made 16 bits at the volume
  and put into a ring. `src/audio` counts by the processor's floating-point unit (`build.md` "The processor's
  instructions").
- **To the system from a thread of its own** (`SoundStream`, `SoundSpeaker`; its heap apart, its priority above the flight's):
  `CMdaAudioOutputStream` takes parts of 512 samples, two waiting; with none in the ring it gets silence, so it never stands.
  A stream lost (a call, another program's sound) is asked for again every half second while the flight lasts; one that never
  opens is given up after twenty tries, and the flight is silent.
- **The phone's volume keys** come through the remote control's interface (`CRemConCoreApiTarget`), not as keys of the window.
  A press is one of eight steps from nothing to the whole, about 4 dB each, held it goes on; the volume is `sound-volume` of the
  settings, and what a flight from the menu left is kept in `User\reborn.ini`. The page SOUND shows it.
- **SOUND** in the controls' menu is the game's sound key (`audio.md` "The original style").
- **In the player's line**: `--sound off|original|modern`, `--sound-volume <0..100>`; with `--pacing steps` there is none.
- **In the log**: `player.sound=` (the style, the rate, the sounds found), `player.sound_end=` (how often the stream was
  opened, the samples given, the gaps, the system's last error, the volume keys' interface's), `player.volume=`.
- **Trap: a TRAP of compiler B's SDK.** `symbian_enable_native_leaves` links functions of `drtaeabi.dll` that the 808 and the
  701 have and the E7, the X7, the N8 and the E6 have not: a program with one TRAP does not start there at all ("Failed to
  create the process", `KErrNotSupported`; **verified** 2026-12-29 by a program with nothing else). So nothing here catches a
  leave: every call that may leave is made under the thread's active scheduler, whose own trap gives the error to
  `Speaker::Failed`. For that `SoundSpeaker.cpp` alone is built with exceptions (tables to unwind it, no destructor, no
  `new`), and the target has `SYMBIAN_NATIVE_LEAVES`, by which the SDK's startup makes every thread ready for a leave; without
  it a leave ends the thread with KERN-EXEC 3 even where the system would catch it.

## The modern look

What draws what, on every phone:

| The graphics chip (OpenGL ES 2.0) | The processor |
|---|---|
| the sky, the ground, the objects, the lights, the smoke: `render/modern` | which of them, where and how fine: the snapshot, the lists, the matrices |
| the cockpit's pictures, the instruments, the HUD, the lamps, the status line | the numbers and lines they show (the 2D list) |
| the touch controls: `render/touch` | the small objects' corners, put together into one draw (`render-modern.md` "The objects gathered") |
| the scaling and the turning into the window | the map's picture (F10), as on every platform (classic flat's), once when it changes; the chip shows it |

- **Two threads, nothing copied.** The flight's thread steps the simulation and makes the snapshot, the 2D list and the
  controls' shapes; then it asks for the picture (`Screen::flight`) and waits. The window's thread, the only one that
  speaks to the chip, gives it the orders of `ModernFlight::draw`, lets the flight's go on and only then shows the picture
  (`eglSwapBuffers`), so the simulation works while the chip draws. The renderer's own memory is of the window's thread's
  heap; `Screen::flightDrawn` gives it back before the flight's memory goes.
- **The picture** is as large as the display, 640 x 360 or 640 x 480. Where the phone's window lies as the picture does and has a depth of 24 bits (the E7, the X7
  and the 808 held across: `ScreenGl::Open` asks for such a window), it is drawn **straight into the window**; else (EKA2L1's
  window stands upright) into the texture the menu's live scene has, with its depth buffer, and shown turned as a menu's
  page. `render-scale` makes the world inside it smaller, the cockpit and the controls stay sharp.
- **The display's rows** (`screenHeight()`, `PlayerBridge.h`): 360, on the E6 480, told once before the first page or flight
  by `HAL::EDisplayXPixels` and `EDisplayYPixels`. The menu's pages, the modern picture, the controls and the fingers use them
  all; on the E6 the picture is then the original's own 4:3 with no bars beside it, so the left and the right column of the
  controls lie over it. Classic flat's picture and its controls keep 360 rows in the middle.
- **For a small chip**: the shaders of the smooth look alone (`ModernRenderer::Parts::Smooth`), the overlay's small
  settings (`render-modern.md` "On a small graphics chip": the smoothing apart), the
  small draws gathered, the models built as they are first seen, the ground in cells, the mirrors in turn (one a
  picture), the camera's picture on the radar's screen every second step (`render-modern.md` "The objects gathered", "The
  ground in cells", "Before the picture itself"). Why each: "What the 808's driver wants", "What the E7's and the X7's driver
  wants". What gives the same picture is on everywhere: whatever has a picture of its own drawn before the frame, nothing
  drawn under the cockpit.
- **The settings** (`phoneSettings`, then `User\reborn.ini`; the menu's page GRAPHICS): the reach of the ground and of the
  objects, the detail, the world's sharpness, the night's lights, the soft detail. By default each is the least the page
  offers but for the sharpness, which is whole (Marek, 2026-12-29); more is the player's choice there. The edges are never
  smoothed (Marek, 2026-12-28), and the page has no choice for it. The modern picture's extras of the other platforms
  (the hills' relief, the sea, the soft smoke, the shadows on the ground's shape, and those to come) are neither drawn nor offered here (Marek, 2026-12-29): the renderer has
  them off until the program turns them on, and `src/app` alone does.
- **The start**: the flight stands, its clock too, while the first pictures are drawn unseen, until every model in reach and
  the ground near the camera are made, at most a few seconds (`player.made=`); the rest of the ground comes within a budget a
  picture.
- **`--pacing steps`** makes everything a picture wants before it, predicts nothing and lets nothing come softly: each
  picture is the PC's modern one of the step (`--small-overlay`, `app.md`).
- **The pace**: the original's pictures alone, a picture in 31 ms at most, 32 a second ("How it runs"; Marek, 2026-12-29:
  the pace the original's engine is made for, nothing made between): `phoneSettings` has the smooth motion off and no
  `frame-limit`, which the player does not read. With `smooth = predict` or `interpolate` in `User\reborn.ini` there are
  between two frames of the simulation as many pictures as the phone draws until the next is due, each at its own moment
  (`Player::between`, `ModernFlight::again`; `render-modern.md` "Smooth motion"), but never with `--pacing steps` nor with the clock standing. The simulation, its
  steps and its trace are the same. `player.pace=` counts them all as shown.
- **The log**: `player.look=modern, drawn by the graphics chip` or `classic flat, drawn by the processor`; after each
  `player.pace=` and `player.played=`, a picture's average: `player.orders=` (the window's thread giving the chip its
  orders, the longest, and of what), `player.chip=` (the chip's own work after its orders, measured by `glFinish` at the
  64th picture and then at very few, for each is a halt of some 100 ms; how long the showing took, and the most of its memory all programs together used, where the phone
  tells: EKA2L1 says 0), `player.picture=` (the last one: the parts of the ground, the models, the
  objects and all its draws); at the flight's end `player.drawn_with=` (the window's thread's heap with the renderer and
  after it is given back). `player.error=the flight cannot be drawn:` and why: the flight ends, for the processor never takes
  over by itself.

### What the 808's driver wants

**Measured** on the 808 (2026-12-29); what `GlFunctions.cpp`, `ScreenGl.cpp` and `ModernFlight.cpp` do for it. Each is the
driver's; whether each holds for the E7 and the X7 too is not measured.

- **No question to the driver in a picture.** Asked what is bound or whether it blends, it waits until the chip has drawn all
  it was given, 8 to 10 ms a question. `GlFunctions.cpp` remembers the bound framebuffer and renderbuffer and the blending
  and answers for it; what is deleted is forgotten there.
- **At most four forms of a program.** The driver keeps four compiled forms of each (by the blending, by triangles, lines or
  points, by the target) and compiles a fifth anew at every use, about 45 ms each time. So the view and the radar's screen
  share one blending.
- **No array left on.** An array that is on is read for as many corners as are drawn, also when the program has no attribute
  there. `ScreenGl`'s own rectangles come from the stack, so their two arrays are on only while they are drawn
  (`Strip`): left on, the next flight's glyphs read past the stack's end and the program ends (KERN-EXEC 3).
- **Few draws**: about 0.1 ms each, however small.
- **Few corners, few changes of the target**: the chip draws in tiles; a corner thrown away costs as one that shows, and a
  target changed in the middle of a frame puts the frame away and takes it back.
- **No drawing into 16 bits a pixel**: a texture of `GL_UNSIGNED_SHORT_4_4_4_4` is refused as a target
  (`GL_FRAMEBUFFER_UNSUPPORTED`; the E7 and the X7 take it), so the letters' atlas has 32 bits there (`ModernOverlay::create`).
- **The cockpit's pictures made smaller in one program.** In the two steps the E7 and the X7 need (below) they came out
  garbled and the chip stood still for good at the first of them, the phone with it, until it was started again
  (**measured** 2026-12-29, twice; why is not known). `ModernOverlay` tells the driver by the refused 16 bits.
- **The pixels cost little.** The chip's memory is not the limit: 62 of its 134 MB are used in a flight, by all programs
  together.
- **Without the focus** (the phone locked) every second `eglSwapBuffers` waits some 400 to 600 ms: about 2.5 pictures a
  second whatever is drawn. How many pictures a second a phone shows can be measured only unlocked.

### What the E7's and the X7's driver wants

**Measured** on both (2026-12-29); their chip is an older one than the 808's, the same in the two. What
it does for a picture is the limit there, 21 to 26 ms (`performance.md`). A flight that is late never waits for its next step.

- **Little memory**: the chip has 32 MB in all, about 8 of them the system's and the window server's. When it is full, OpenGL
  fails (`GL_OUT_OF_MEMORY`) and the flight ends; near it every picture shown waits some 190 ms. So the ground's corners are
  packed and the overlay's textures small (`render-modern.md` "The corners packed", "On a small graphics chip"), the textures
  of classic flat's picture are made only for it, and the menu page's is given back while a flight is drawn (`ScreenGl`). The most
  seen in a flight: 28 MB. `player.chip=` tells it.
- **Few texture reads in a program.** Eight in one, four of them at places the others gave, came out wrong in four pixels
  side by side here and there, always at the same places of the target (white dashes over the cockpit). Neither another order
  of the reads nor doing without branches helped; two programs of two reads and of one do.
- **The remainder of a multiple is not 0**: `mod(x, 4.0)` of a multiple of 4 comes out as 4, on the 808 too (a grid of
  every fourth row and column in the sky). A pattern's row and column are taken from the pixel's middle and cut.
- **Nothing sent to the chip that need not be.** The driver waits for the chip at a sending (`glBufferData`, or
  `glBufferSubData` into what the chip still reads), whatever its size: a dozen of them, 54 KB, were 8 to 10 ms of a
  picture. Best is a little (some KB) read by the draw from the program's own memory, more into standing buffers in turn
  (`render-gl.md` "Drawing with the layer", `StreamBuffer`); all from the program's memory is as quick for the chip and
  6 ms dearer for the processor. So the overlay is sent as one, the sea and the dots once a picture, the touch controls
  only when they change (`touch.md` "The picture"). Kept textures and buffers never cost anything. Corners in the program's
  memory with indices in a buffer are the worst of both, 9 to 13 ms (`render-gl.md` "Drawing with the layer").
- **Nothing drawn that the cockpit hides** (`render-modern.md` "The cockpit's tiles"): 3 to 4 ms of a picture by day.
- **No clear in the middle of a picture**, of the depth or of the stencil: some 10 ms each on the X7, less on the E7. The chip
  draws in tiles, and a clear ends them all and begins again. A rectangle drawn at the farthest depth does the same for
  nothing (`render-modern.md` "The camera", "The objects").
- **No part of the depth's range for a pass**: with `glDepthRangef` giving two passes a half each, a hill of the far
  pass covered the aircraft and the ground of the near one a hill behind it, in whole faces (**measured** 2026-12-29;
  gone with all of the range for each).
- **Straight into the window**: the way through a texture of the picture's own size is 5 to 14 ms.
- **Short programs, a `discard` only where something is cut**: the pattern of the flat look found at every pixel of the smooth
  sky was 10 ms, one long program for all of the ground 11 ms (`render-modern.md` "The ground's programs").
- **The chip is the limit, the processor close behind it**: about 25 ms of the chip and 15 to 17 of the processor for a picture over
  an airfield.
- **A halt costs more than its time**: `glFinish` and `glGetError` wait for all the chip was given, so both are asked at the
  first pictures and then very seldom.

### What EKA2L1 wants

**Measured** 2026-12-29; the phones showed none of it.

- In the first minutes after WSL has started, a flight's first picture came after almost two minutes with the emulator idle
  (twice); then never. A run that stands at `player.controls=yes`: once more. On 2027-01-01 a run stood still at the reading
  of `User\reborn.ini` and one early in a flight, once each and not seen again in some 30 runs; the cause is not known.
- A uniform set that the program does not have is an error there (`glGetError`), and the flight ends: ask for its place
  first.
- With a target of the overlay made anew at another size for each of the cockpit's pictures, the screen stood still at an
  early picture while the flight and its log went on (the cause inside the emulator not known). Only the picture's comparison with the PC's
  finds it (`run-player.sh`); `run-flight.sh` compares the traces alone.

### The first draws

For a phone whose graphics driver may stop at a program that every other one takes ("The live background", the trap). With
the file `User\first-draws.txt` on the card (an empty one will do) `GlFunctions.cpp` writes into it, each line on the card
before the driver is asked: every program of the renderers before and after it is linked, then its first draw: six
corners alone, waited for, then the whole. The last line so names the program the driver stopped at, by the names of its
attributes. The menu's scene and every flight add their own lines at the file's end; without the file nothing is written and nothing
drawn twice.
**Verified** 2026-12-29 in EKA2L1 with both builds: the flight's 17 programs named, 10 drawn in a mission from the runway
by day, 11 in a recording by night. **Verified** the same day on the N8, the E6 and the 701 (a recording by day, one by night, a
mission from the runway and the outside view), no stop. **Verified** the same day on the 808 (B): recordings by day and by night, an attack on
the ground with smoke and fire, a mission from the runway with the mirrors and with the touch controls: every kind of
program of the flight linked and drawn to its end, no stop; and on the E7 and the X7: a recording by day, one by night,
a mission from the runway, no stop.

## Checking it

`tools/symbian/player/run-player.sh <gcc14|clang>` (in WSL; `REBORN_GAME_DIR`, `reborn-headless` of the Linux GCC
build, `reborn.exe` of the Windows Release build) puts the game's libraries, the cockpit's pictures, `su27.ini` and the tracks on the emulator's drive E: and
runs the player three times in EKA2L1 with the E7's firmware (`tools/symbian/emu/run-in-emulator.sh`, which captures the
screen and presses keys through the emulator's control socket):

1. **Classic flat's pictures**: `AIR1.TRK --renderer classic --pacing steps --hold 400`; at `player.held=yes` the screen is captured, then the top
   right corner tapped (EKA2L1 0.1.0's control socket takes no keys: "Unknown emulator control operation"), and the
   player must end (`player.end=ok`). `reborn-headless` draws the PC's frame of the held step (`--pictures` with a
   manifest of that step and `--small-pictures`, the flight a few steps longer: the last step's picture is not drawn) and
   `compare-screen.py` places it as the log's turn says and compares: each channel within 2, the bars black. A capture
   that holds each of the phone's pixels as a block (the emulator's window
   on a scaled display) is made smaller first.
2. **The modern look's**: the same with `--renderer modern`, against the picture `reborn` makes of that step
   (`--pictures --renderer modern --size 640x360 --small-overlay`, the phones' settings): each channel within 2 but for a
   few pixels at the triangles' edges, where two drivers round apart (`REBORN_PLAYER_SHARE`). **Verified** 2026-12-29 with
   B: of 230,400 pixels 0 to 13 differed in recordings and missions by day (the cockpit, the outside view, an attack on the
   ground, the mirrors), up to 258 by night (the stars and the lamps, points the two drivers draw apart), and 11 to 53 with
   the world at 60 per cent.
3. **The pace**: `AIR1.TRK --hold 480` in the modern look by the original's pacing; `player.played=` is reported, not required: how
   fast EKA2L1 runs depends on the PC (2026-12-28: 16.05 steps and 32 pictures a second); then the tap again.

`run-flight.sh` flies a mission (below). Results in `build/player/emulator/<tag>/`. The phones: the same package
installed through CODA (`tools/symbian/coda`: `put` the game's files with `SU27.EXE` for the names of objects, the
tracks and `player.txt`, `install`, `run`),
or started from the menu; the log read with `get`. On the E7 (B's build, `AEROS_S.TRK`, 2026-12-21): 16.0 steps a second from the
first 5 s on, about 8 pictures a second. On the 808 (B's build, `AIR2.TRK`, 2026-12-21): 16.0 steps a second
from the first 5 s on, about 14 pictures a second. Since 2026-12-28 both show 32 pictures a second, the most the
original's pacing gives (`performance.md`). A redraw before the flight's first picture (the screen's
change event comes first) shows nothing and logs nothing; `player.error=the picture does not fit the screen` means
a picture that could not be scaled into the window.

### A flown mission

`tools/symbian/player/run-flight.sh <gcc14|clang> [modern|classic]` flies `T_FTOFF.MIS` in EKA2L1 by a script's finger
(`REBORN_EMU_GESTURES` of `run-in-emulator.sh`): the throttle to the afterburner, the stick pulled, the gear, the outside
view and back, the gun, the menu's END FLIGHT, the screen captured on the way; then `reborn-headless` replays the phone's
trace from its controls and `trace-diff` must find every step the same. It fails when the emulator took a gesture not at
all, the gun's rounds are whole at the end or the aircraft was lost. EKA2L1 0.1.0's control socket gives one finger, no
moves (a finger let go at another place went there) and no keys: two fingers and the keyboard are checked by the unit
tests and on the phones.

**Verified** 2026-12-29 in EKA2L1: the flown mission's values the PC's at every step (the modern look's 1005 steps, 707157
values with B, 946 and 813650 with A; classic flat's 1015, 868115 with B), about 60 pictures a second in the modern look, 32 in classic flat. The finger goes by
the clock: with a build beside it the emulator falls behind and the aircraft may be lost, or a press of `run-menu.sh`
miss its page; then once more with nothing beside it.

**On the N8, the E6, the E7 and the 701** (B, 2026-12-29), by a script's hand ("A script's hand"), lit: recordings by day and by night, a
mission from the runway with the touch controls (the throttle, the stick), the outside view turned by one finger and brought
nearer by two, and the menu with each page of the settings; looked at in pictures of the screens, the outside view the PC's of the same step.

**By keys alone on the E7 and the E6** (B, 2026-12-29), a script's: the first page left by the arrows and Enter into a flight, the
aircraft pulled up by the arrows; the list of missions by the arrows and Page Down, Tab out of it and back, Enter to a
mission's page; a take-off with the throttle by R, the stick by the arrows, G and F, the views by U, F1 and
F2, turned by Shift with an arrow and by the numpad's keys, the map by Y; the controls hidden but for the menu's button. What
a script cannot say is which codes the phones' own keys and a connected keyboard send: the log has the first twenty
(`player.key_down=`, `player.key=`) of a hand on them.

**The sound** (B, 2026-12-29): on the six phones both styles played with no error of the system's stream
(`performance.md`), heard by Marek; the volume keys pressed by a person on the 701 changed the volume in the
flight. In EKA2L1 under WSL there is no sound device: the stream opens and takes nothing, so `run-flight.sh` asks only that it
opened.

**The modern look on the 808** (B, 2026-12-29): on its lit screen the menu with its live background, recordings by day and by
night, a mission from the runway with the touch controls, the outside view and the head turned to the mirrors by a
script's keys, each at 31 to 32 pictures a second (`performance.md`) and looked at in a picture of the
screen ("A picture of the phone's screen"); locked, twelve flights one after another. Not done there: a flight by a
person's fingers.

Classic flat on the phones, 2026-12-26 on the E7: a
take-off flown by a person's fingers, 31 touches, two at once, 1531 steps at 15.9 a second and about 7 pictures a
second, 613931 values the same as the PC's replay of its trace. At that rate it was slow and lagged to the hand; since 2026-12-28 it
draws 32 pictures a second. Not tried by hand: the phones' keyboards, one connected, the gun on the phone, the 808.

### Another program in front, checked

`tools/symbian/player/run-away.sh <gcc14|clang>` puts another window in front in EKA2L1 by a script's hand ("A script's
hand", `away`): over the menu for 3 s, over a flight of `T_FREEF.MIS` for 8 and for 2 s with the stick held as it comes; then
the flight is ended and the program by QUIT. It fails unless the menu rested once and the flight twice, the flight has only
the steps of the time in front, the program ended by QUIT and the trace is the PC's of the same controls. **Verified**
2027-01-01 with both builds: 236 steps and 94636 values the same with A, 217 to 237 steps and 87017 to 95037 values with B.
There the other window is the player's own: a call, the locked keys and the phone's list of programs are not tried.

### What the whole object detail costs

**Measured** 2027-01-01: the simulation with the detail 3 (all the map's objects) against 0 (the game's own `su27.ini` here); the
modern picture was drawn with 3 before too. Not tried on a phone.

| Where | 0 | 3 |
|---|---|---|
| EKA2L1, B: `CAS_1`, `AIR1`, `PINPOINT`, a step on average (the second run of each) | 0.008, 0.004, 0.007 ms | 0.009, 0.005, 0.007 ms |
| the same, the slowest step | 0.21, 0.18, 0.24 ms | 0.21, 0.21, 0.24 ms |
| the same, the heap | 13159, 13131, 13151 KB | the same |
| Linux on the PC: `MB1-0600` of `TB_VS_MB`, all its 115292 steps, two runs | 0.510, 0.511 s | 0.519, 0.506 s |
| the PC: the player 70 m over the map's densest 16 km, 370 against 1796 objects, 99 of 100 steps within | 1.3 to 1.5 us | 1.5 to 1.7 us |

The heap is the same because the objects' pool has one size (`MapCells::kMaxEntries`). EKA2L1's times are not a phone's: they
only say that the two do not differ.

### The menu

`tools/symbian/player/run-menu.sh <gcc14|clang>` uses it in EKA2L1 by a script's finger, about two minutes: the missions,
a briefing, a recording watched and ended, `T_FREEF.MIS` flown ten times one after another, each ended by its menu, the
debriefing, the first page, QUIT. It fails unless every flight ended so, the tenth left no more memory in use than the
first, the first flight's trace is the PC's of the same controls and the program ended by QUIT. The pages' captures stay in
`build/player/emulator/<tag>/menu/`. The flights are drawn in the modern look. **Verified** 2026-12-29 with both builds: the
window's thread's heap 50 MB in each of the eleven flights, 0.1 MB after each.

### The tests

`tests/unit/player/` (in `reborn_unit_tests`): `PlayerKeysTests.cpp` (the key events of the E7's kind and of a whole keyboard as the game's
keys), `HandScriptTests.cpp` (a script's lines and their times), `TouchLayerTests.cpp` (the layer against the shader's rule in floating point, the tiles drawn again, the turns)
and, with the game, `PlayerFlightGameTests.cpp`: the player's portable part run on the desktop with a script of fingers
(two at once) and keys as the window hands them over, a take-off and a flight by the keyboard, each trace replayed
headless byte for byte, the outside view turned by one finger and brought nearer by two, the flight by the keyboard in both looks (`Phone.h`'s modern phone counts the pictures it is
asked for and draws none), a flight left twice for another program, once for ten minutes, and gone on with in both
looks, its trace replayed the same and its sound closed meanwhile, the program closed while it waits; `PlayerMenuGameTests.cpp`: the menu used so, its list the desktop's of the same folder in the same
order, ten flights that keep no memory, a recording watched and left, the settings kept and a flight recorded, the seed by
the clock, the object detail and the corrections of a mission, of its recording, of a flight compared and of one named, the pages
waiting behind another program, the
encyclopedia opened, turned by one and two fingers and left, every object's model drawn from four sides, none empty,
none cut.

### A script's hand

For a check on a phone without a person's fingers, and for two fingers at once in EKA2L1 (a track named in `player.txt` takes no
fingers, so nothing of it): with the file
`E:\Data\Su27FlankerReborn\hand.txt` the player's window takes its lines as fingers and keys, after its own events and the
same way (`HandScript`, `PlayerSymbian.cpp`). Never left on a phone. A command a line, `#` starts a comment:

| Line | What it does |
|---|---|
| `menu`, `flight` | the times of the lines after it count from the menu's being there, or from a flight's, before it is loaded (on the phones up to 6 s until its first moving picture) |
| `MS tap X Y` | a finger down at X Y of the picture and up again |
| `MS finger N X Y TOX TOY FOR` | finger N down, moved evenly for FOR ms, up; two that overlap are a pinch |
| `MS key SCAN CODE [MODIFIERS [FOR]]` | a key down and up after FOR ms: its scan code, its character's code, the modifiers' bits; a number, `0x..` or `'u'` |
| `MS picture NAME` | the program of "A picture of the phone's screen" started, the picture in `User\NAME.bmp` |
| `MS away FOR` | another window in front for FOR ms, as a call's: the player rests, then goes on |
| `MS leave` | the flight ended as by the red key; in the menu nothing |

The log: `player.hand=` (how many commands, the first wrong line or 0), `player.hand_picture=` (each picture asked for),
`player.hand_away=`.

### The fingers' test

`tools/symbian/touch/` (`build-clang.sh`, UID 0xE5270010, compiler B only) shows a coloured disc under each finger and a
bar for each one down at once, and logs what the phone tells to `User\reborn-touch-clang.txt`: the fingers the device
promises (`touch.device=`), each finger's number, place and event, each key's scan code, character and modifiers,
`touch.most_at_once=`. It ends by the red or the menu key, else after three minutes. In EKA2L1 with the E7's firmware the
device promises 8 fingers. The E7 tells two at once (**verified** in the player, 2026-12-26); the 808 is not tried yet.

### A picture of the phone's screen

`tools/symbian/shot/` (`build-clang.sh`, UID 0xE5270011, compiler B only) copies the screen as the window server gives it
(`CWsScreenDevice::CopyScreenToBitmap`) to `User\screen.bmp` (with a name on its command line to `User\<name>.bmp`) and
ends; `User\screen.txt` says `ok` or what failed. It has no
window, so what is on the screen stays there: with the player started by CODA (`coda.py run` with a short `--timeout`
leaves it running), run it the same way, then `get` the file. It takes about two seconds. The chip's pictures are in
it: **verified** on the 808 (2026-12-29) with the menu and with flights in the modern look. When the player is not on
the screen, the picture is of what is there.
