# The roadmap

What is still to do, all of it in this one file. A large piece of work gets a plan of its own when it begins
(`.claude/plans/<topic>-plan.md`); once it is done that plan is deleted, what was learned lies in `.claude/docs` and what is
left of it comes here. Design: `.claude/docs/architecture.md`; checks and the gate of each stage:
`.claude/docs/verification.md`; how fast it is: `.claude/docs/performance.md`.

Cut by Marek on 2027-01-01 to what stands here (`decisions.md`); what comes next of it is his to choose.

## Left from what is built

- **The mission editor**: several things selected by a box (half built: `MissionDocument::selectBox` with its tests;
  nothing on the page calls it yet); a question before the old recording behind a mission is lost (now
  the mission's panel says it); values that take their time by single presses, such as a start an hour later.
- **Android**: its part in `tools/check.sh`. A key for a release only before others get the package
  (`decisions.md` 2026-12-29).
- **Symbian**: the HUD's vertical scale and the horizon's line as lines, not from the atlas (Marek's idea).

## The modern picture's extras: optional

**The measure of each** (Marek, 2026-12-31): the original's flat look is kept, not a "Flanker 2.0" made; an extra is a
small improvement, as those built are, and **the player can switch it off** on the page GRAPHICS; the original's whole look is F12, so it
needs no switch of its own. So no detail textures of the ground (E9) and nothing like them.

Each is picture-only (no trace moves), from the original's data only (anything new made by this program's own code), on
the ES 2.0 base with any extra optional per platform, never on Symbian.

| # | What | Value | Cost | Risk |
|---|---|---|---|---|
| E8 | **Free look** by the mouse and head tracking: a picture-only turn on top of the original's pan (the look angles the fire control reads stay the original's; a free look the simulation sees would be an option recorded in a track's head, `.claude/rules/core-code.md`). Later (Marek, 2026-12-26, asked for under the video). OpenTrack first: its UDP output (six little-endian doubles: x, y, z in cm, yaw, pitch, roll in degrees), tested by a script's head and by its webcam tracker. TrackIR itself open: no device here, its SDK seems to need an agreement with its maker, and OpenTrack does not list its camera as an input | high for sim players | medium | medium: the panel is a flat picture, so it moves as a whole |
| E10 | **Lighting per pixel** on the models (the sun's glint on the canopy and the metal) beside Gouraud; only if he asks: a light the original has not | medium | low to medium | low; fill rate on the phones |
| E11 | **The shadows on the ground's shape**: the flat shadows laid on the meshes: built 2026-12-30 (`render-modern.md` "The shadows on the ground's shape"); real shadows (shadow maps: depth textures are an ES 2.0 extension) with self-shadowing only if he asks: simple effects are enough for him | medium near the ground | medium; high for shadow maps | medium |
| E12 | **The sun's bloom and a halo**, the horizon's glow at dawn and dusk over the bands' colours; only if he asks, as E10 | medium | low to medium | low: overdone easily |

## Later

- **A Visual Studio solution for Android** (Marek, 2026-12-26: separate, not in `vs/Su27FlankerReborn.slnx`, which must open and
  build without Android's tools). Written by `tools/vs/generate.py` over the same sources; its projects start this project's
  own CMake presets and scripts (build, package, install, start), so there is one build, not two. To find out: whether Visual
  Studio can debug the C++ code on the device (its own Android part for C++ is a download to ask for; the NDK brings LLDB,
  not GDB). If not comfortably, the solution builds and starts, and that is said. *Check*: built and started in the emulator
  from Visual Studio; a breakpoint, if debugging works.
- **A Visual Studio solution for Symbian** (Marek's idea, 2026-12-26; low priority as all of Symbian), its own as Android's.
  `../symbian-vs-devkit` builds with GCC 14.2 on Windows and debugs by F5 on the E7 and the 808 through CODA (its readme; in
  EKA2L1 without single step). To find out: whether the player builds with it.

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
| Symbian closed (M8): the player is the game there, no backend of `platform`; its missions fly as on the other platforms, another program in front makes it wait | 2027-01-01 | `player.md`, `architecture.md` "The game on Symbian" |
