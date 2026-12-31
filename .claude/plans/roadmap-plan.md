# The roadmap

What is still to do, all of it in this one file. A large piece of work gets a plan of its own when it begins
(`.claude/plans/<topic>-plan.md`); once it is done that plan is deleted, what was learned lies in `.claude/docs` and what is
left of it comes here. Design: `.claude/docs/architecture.md`; checks and the gate of each stage:
`.claude/docs/verification.md`; how fast it is: `.claude/docs/performance.md`.

## Now

- **The three that interested him most** (Marek, 2026-12-30) are built: the original's bugs fixed as options
  (`corrections.md`; nothing left but the network's and the track's), the soft smoke and explosions (E17) and the shadows
  on the ground's shape (E11; both `render-modern.md`). What comes next is his to choose.
- **Put off by that** (the order of 2026-12-29), each in a session and on a branch of its own: Android everywhere, the
  editor's box, Android's Visual Studio solution ("Left from what is built", "Later").

## Left from what is built

**By Marek's hands**

- A real gamepad: in a flight on Windows, the Mac, the iPad and the Android tablet (`gamepad.md`); his Xbox 360 pad in the table of
  the controls (`controls.md`).
- The Mac: the dialogs, the sound, fullscreen, the keys without a numpad (`app.md` "Without a numpad"), the table of the
  controls with a joystick.
- Linux, released since 0.6.0: a real one started from a USB stick on the PC (in WSL the window and the sound work):
  the graphics driver, how smooth it is, Alt+Enter and Alt+Tab in GNOME or KDE, the sound, the folder's choice, a joystick
  or a gamepad.
- The Android tablet with its new package: the mission editor, sharing.
- Sharing: a computer with another device at home; a file really sent by the system's own window from Windows and the Mac
  (AirDrop does not work on his devices).
- The phones with Symbian: the menu, the keyboards of the E7 and the E6, the gun; the mirrors on the E7 and the X7; the 808
  with the corrected sky.

**To build**

- **The mission editor**: several things selected by a box (half built: `MissionDocument::selectBox` with its tests;
  nothing on the page calls it yet); a question before the old recording behind a mission is lost (now
  the mission's panel says it); values that take their time by single presses, such as a start an hour later.
- **Android everywhere**: its part in `tools/check.sh`. A key for a release only before others get the package
  (`decisions.md` 2026-12-29).
- **Sharing, Windows' double click** on a mission: only when Marek asks, it changes what the system opens files with.
- **Symbian**: the HUD's vertical scale and the horizon's line as lines, not from the atlas (Marek's idea).

**To measure or find out**

- The towns' speed (2026-12-30; `performance.md` "The ground and the towns", the trees as one mesh): measured on the PC alone. Compare
  the version before it (`a9601340`) with it on an iPad and on the Android tablet over a town (`CAS_1.TRK`, the steps 30 to
  199); there also `kSmallDraw` at about 510 against 300 (`ModernRenderer.h`: the nearest trees have up to 505 corners and
  are drawn by themselves now). On the Mac the whole ground before a flight's first picture: how long it takes.
- Single stalls of 100 to 210 ms in some hidden runs, none fullscreen: the cause is not known.
- An older iPad; the editor's map near a town on the iPad; a display of a variable rate (G-Sync, FreeSync).
- The original's editor: a mission saved by it before and after one change, the same change made in both editors
  (`editor.md` "Not known yet"; it needs the original run).
- Symbian: the flights and pictures of M6b to M6f on the 808, with `T_DSHIP`'s worst step (`performance.md`); the reference
  flights on an N8; 16 bits a pixel and a depth of 16 bits, an object's parts gathered together, the menu's live scene
  (82 ms a picture on the E7 and the X7: what holds it); B leaving out of system code; A on Linux, without the VM; EKA2L1's
  stall while the demo-track player runs (`player.md`).

## The modern picture's extras: optional

Built: the relief (E1), the night's lights (E2), the sea (E3), the pictures' pace (E4), the render scale (of E5), no popping
(E6), the smooth outside cameras (E7), the mirrors (E16): `render-modern.md`, `app.md` "The pictures' pace", `scene.md`
"The outside view by the mouse and touch".

**The measure of each** (Marek, 2026-12-31): the original's flat look is kept, not a "Flanker 2.0" made; an extra is a
small improvement, as those built are, and **the player can switch it off** on the page GRAPHICS; the original's whole look is F12, so it
needs no switch of its own. So no detail textures of the ground (E9) and nothing like them.

Each is picture-only (no trace moves; the ground's drawn shape stays the simulation's, so finer ground only in its look,
never its height), from the original's data only (anything new made by this program's own code: generated, not drawn by
hand or taken from elsewhere), on the ES 2.0 base with any extra optional per platform, never on Symbian. Value for the
player, cost of the work, risk; Marek chooses which and in what order (`decisions.md` 2026-12-20 and 2026-12-26).

| # | What | Value | Cost | Risk |
|---|---|---|---|---|
| E5 | **A fixed resolution**: the modern picture at a fixed size scaled by whole factors with square pixels and bars; screenshots larger than the window. Built: the render scale, the classic pictures by a whole factor (`classic-size`), a PNG at the window's size by the report key | medium | low | low |
| E8 | **Free look** by the mouse and head tracking: a picture-only turn on top of the original's pan (the look angles the fire control reads stay the original's; a free look the simulation sees would be an option recorded in a track's head, `.claude/rules/core-code.md`). Later (Marek, 2026-12-26, asked for under the video). OpenTrack first: its UDP output (six little-endian doubles: x, y, z in cm, yaw, pitch, roll in degrees), tested by a script's head and by its webcam tracker. TrackIR itself open: no device here, its SDK seems to need an agreement with its maker, and OpenTrack does not list its camera as an input | high for sim players | medium | medium: the panel is a flat picture, so it moves as a whole |
| E10 | **Lighting per pixel** on the models (the sun's glint on the canopy and the metal) beside Gouraud; only if he asks: a light the original has not | medium | low to medium | low; fill rate on the phones |
| E11 | **The shadows on the ground's shape**: the flat shadows laid on the meshes: built 2026-12-30 (`render-modern.md` "The shadows on the ground's shape"); real shadows (shadow maps: depth textures are an ES 2.0 extension) with self-shadowing only if he asks: simple effects are enough for him | medium near the ground | medium; high for shadow maps | medium |
| E12 | **The sun's bloom and a halo**, the horizon's glow at dawn and dusk over the bands' colours; only if he asks, as E10 | medium | low to medium | low: overdone easily |
| E13 | **Brightness, gamma** and the shading in linear light; palette editions (other colour sets of the game's 236 colours, the player's own) | low to medium | low | low |
| E15 | **The HUD in the outside views** (a setting), the cockpit's panel hidden (the HUD alone) | low to medium | low | low |
| E17 | **Smoke, trails, contrails, explosions** as soft particles: built 2026-12-30 (`render-modern.md` "The soft smoke"); the flames and the cloud layer with them 2026-12-31 ("The soft flames", "The soft clouds"); left: the speed on the iPad and the Android tablet | high | medium to high | low: their simulation is built |

Smaller ideas: debris on hits falling to the ground (picture only); a camera to look at a crash site; a "recover" after a
crash or ejection, only as an option recorded in a track's head (it changes the flight).

## Later

- **M6h, put off** (Marek, 2026-12-26; an idea, nothing is built until he says): the world's rate, the player and the world
  at 128+128 or 256+256 steps a second, every quantity a step scaled to the step's length (`sim.md` "The rates"), the
  original's 128+16 the default, a gate of its own (no recordings of the original at those rates).
  Also a key that switches the simulation's style during a flight (Marek, 2026-12-20): at a step's boundary, the
  state kept and every quantity a step rescaled to the new step's length; the moment and the new rates written
  into the flight's own track so a replay switches at the same step (such a track no longer plays in the original).
- **A Visual Studio solution for Android** (Marek, 2026-12-26: separate, not in `vs/Su27FlankerReborn.slnx`, which must open and
  build without Android's tools). Written by `tools/vs/generate.py` over the same sources; its projects start this project's
  own CMake presets and scripts (build, package, install, start), so there is one build, not two. To find out: whether Visual
  Studio can debug the C++ code on the device (its own Android part for C++ is a download to ask for; the NDK brings LLDB,
  not GDB). If not comfortably, the solution builds and starts, and that is said. *Check*: built and started in the emulator
  from Visual Studio; a breakpoint, if debugging works.
- **A Visual Studio solution for Symbian** (Marek's idea, 2026-12-26; low priority as all of Symbian), its own as Android's.
  `../symbian-vs-devkit` builds with GCC 14.2 on Windows and debugs by F5 on the E7 and the 808 through CODA (its readme; in
  EKA2L1 without single step). To find out: whether the player builds with it.
- **M8, the rest of Symbian** (low priority, Marek 2026-12-26): the native platform backend on the toolchain M0 chose.
- **The menu and the editor**: campaigns, a pilot's log, an instant fight, random missions (`decisions.md` 2026-12-26).
- **The network game without a home network**: Bluetooth before the internet (Marek, 2026-12-25; an idea, not decided), as
  another carrier behind `net::Datagrams`.
- **Tilting the device as the stick** (`touch.md`).
- **Help** for the player.

## Done

One line a milestone; what was learned is in the docs named, the decisions in `decisions.md`. The steps as they were
written and closed: M0 to M6 `git show f26c2b3:.claude/plans/roadmap-plan.md`, the others
`git show d1c90795:.claude/plans/<name>`, the name in the row.

| Milestone | Done | Docs |
|---|---|---|
| M0: the Symbian question (toolchains A and B, the phones' budgets) | 2026-12-18 | `architecture.md` "Building for Symbian" |
| M1: the skeleton: the build, `core`, the window, the local check | 2026-12-18 | `build.md`, `core.md`, `app.md` |
| M2: the game's data, the trace, the reference flights | 2026-12-19 | `data.md`, `lbb.md`, `pictures.md`, `trace.md`, `verification.md` |
| M3: the headless simulation: the player's flight the original's at every step | 2026-12-19 | `sim.md`, `flight-model.md`, `mission.md`, `map.md` |
| M4: classic flat: the 3D world the original's pixel for pixel | 2026-12-20 | `render-classic.md`, `frames.md`, `scene.md`, `models.md` |
| M5: the modern renderer, 144 Hz, F12 | 2026-12-21 | `render-modern.md`, `render-gl.md` |
| Small steps after M5: the engine's sound, the outside views by mouse and touch; the demo-track player on Symbian | 2026-12-21 | `audio.md`, `scene.md`, `player.md` |
| M6a: the world, its objects, the AI aircraft flying their routes | 2026-12-22 | `sim.md`, `scene.md` |
| M6b: the computer's opponents | 2026-12-23 | `ai.md` |
| M6c: avionics and weapons, with the hits on the ground | 2026-12-22 | `avionics.md`, `weapons.md` |
| M6d: aircraft hit and destroyed, the seat, the debriefing | 2026-12-22 | `weapons.md`, `debriefing.md` |
| M6e: the cockpit's instruments, the views F3 to F11, the mirrors | 2026-12-24 | `scene.md`, `render-modern.md` |
| M6f: the joystick and classic smooth | 2026-12-25 | `sim.md` "The joystick", `render-classic.md` |
| M6g: every track and mission of the game, our own flights as tracks | 2026-12-25 | `verification.md` "M6g's survey", `mission.md` |
| R1: the first version for Windows (0.1.0), and R1's video | 2026-12-25 | `app.md` "The start", `build.md` "The package", `video.md` |
| R2: 0.2.0, the Mac, the gamepad and the touch controls | 2026-12-25 | `build.md` "The package", `gamepad.md`, `touch.md` |
| R3: 0.3.0, the start menu, the network game and the mission editor's first part | 2026-12-26 | `menu.md`, `network.md`, `mission-editor.md` |
| R4: 0.4.0, the mission editor | 2026-12-26 | `mission-editor.md` |
| R5: 0.4.1, the debriefing's page, the encyclopedia, games on the home network found, the night's lights | 2026-12-27 | `menu.md`, `encyclopedia.md`, `network.md`, `render-modern.md` |
| R6: 0.4.2, missions and recordings shared and received, the page GRAPHICS | 2026-12-27 | `sharing.md`, `menu.md` |
| R7: 0.5.0, the controls assigned, the pause's menu, the graphics in a flight, the hills and the sea | 2026-12-30 | `controls.md`, `menu.md`, `render-modern.md` |
| R8: 0.5.1, the modern picture smooth and whole over the towns | 2026-12-30 | `render-modern.md`, `performance.md` |
| R9: 0.5.2, the original's bugs fixed by a switch, the stick's square switched off | 2026-12-30 | `corrections.md`, `controls.md` |
| R10: 0.5.3, soft smoke and explosions, the shadows on the ground's shape, the camera smooth after a crash | 2026-12-30 | `render-modern.md`, `menu.md` |
| R11: 0.5.4, the program's own name on Windows, the package for Windows on ARM, what to do with Windows' warning | 2026-12-31 | `build.md` "The package" |
| R12: 0.6.0, soft flames and clouds, smoke seen farther, the sun without its checkerboard, the radar's picture kept in its screen | 2026-12-31 | `render-modern.md`, `performance.md` |
| R13: 0.6.1, the audit's fixes: a mission's chance at each flight, every map object in a player's simulation, the original's bugs fixed by default, the controls, the radar screen's contacts, the editor, the menu | 2026-12-31 | `sim.md` "A flight's object detail", `corrections.md`, `controls.md`, `decisions.md` |
| R14: 0.6.2, a joystick nobody touched yet reads where it stands at a flight's start (Windows: the throttle flew at half) | 2026-12-31 | `platform.md` "The axes before the device's first report", `decisions.md` |
| M7: the Mac, the iPad and the iPhone (`m7-apple-plan.md`) | 2026-12-25 | `platform.md`, `touch.md`, `gamepad.md`, `build.md` |
| M10: the network game, with the original too (`m10-network-plan.md`) | 2026-12-26 | `network.md` |
| M9: the start menu, the mission editor, the debriefing, the encyclopedia (`m9-editor-plan.md`) | 2026-12-29 | `menu.md`, `ui.md`, `mission-editor.md`, `editor.md`, `render-map.md`, `encyclopedia.md` |
| Sharing missions and recordings (`sharing-plan.md`) | 2026-12-27 | `sharing.md` |
| Symbian: a mission flown, the menu, the picture at 480 x 360 (`symbian-menu-plan.md`) | 2026-12-28 | `player.md`, `render-classic.md` "The small picture" |
| Symbian: the modern look by the graphics chip, with sound (`symbian-modern-plan.md`: the trials of the speed) | 2026-12-29 | `player.md`, `performance.md` |
| Android on the tablet, with a player's package (`android-plan.md`) | 2026-12-29 | `build.md`, `platform.md`, `performance.md` |
| The controls assigned by the player (`controls-plan.md`) | 2026-12-30 | `controls.md` |
