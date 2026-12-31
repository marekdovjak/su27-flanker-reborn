# The brief

## Overview

Marek's brief of 2026-12-17, what each point means for this project, and what the brief did not say yet, each with a
proposal and, where it is settled, what was built. The decisions taken from it, and those that still wait for Marek:
`decisions.md`.

## Scope

Owns: what the project must do and for whom. Does not own: how it is built (`architecture.md`), how it is checked
(`verification.md`), the dates of the decisions (`decisions.md`), the order of the work
(`.claude/plans/roadmap-plan.md`).

## Key Files

None yet.

## What the project is

A new program that does what *Su-27 Flanker SCE 1.5* does: first the simulator (`FSIM.LBB`), later the menu and the
mission editor (`SU27.EXE`), in one application. It reads the player's own copy of the game. It has two faces:

- **the simulation**, faithful to the original step by step: the same numbers, the same results;
- **the picture**, modern by default (any resolution, refresh rate and aspect), and the original's at a key.

The knowledge comes from what is known about how the original works: the analysis of the program, the shim's
documentation, the files' formats and the original's observed behaviour. The check is the original program itself,
run on the same input (`verification.md`). No code of the original is in the repository (`.claude/rules/original.md`).

## Marek's points

| # | Marek's point | What it means here |
|---|---|---|
| 1 | The engine as faithful to the original as possible; its rate and precision are enough. | The simulation keeps the original's numbers: steps of 1/16 s with 8 flight-model steps in each (128 Hz), the integer world of 1/32 m, 14-bit angles, its fixed-point math and its order of operations (**read**). "Faithful" is measured in both of the original's modes of time: the demo tracks (older files, one move per 1/16 s) and recorded live flights (128 Hz) give the same state at every step as the original (`verification.md`). The good news: the original's simulation is integer arithmetic (floating point only in the polygon decomposition, a fine vector type and the terrain mesh, **read**), so its results can be the same on x86, x64 and ARM, Symbian included. |
| 2 | The renderer modernised: precision, refresh rate, 16:9, smoother motion. | A GPU renderer at the window's resolution and refresh rate, any aspect (16:9, 16:10, 21:9, the iPad's 4:3, phones), a z-buffer, antialiasing, positions at full precision (not the original's 16-bit camera space). Smooth motion comes from interpolating and predicting between the simulation's steps (`architecture.md` "Time"), never from changing the simulation. |
| 3 | Windows 11 first, then macOS, iPadOS, iOS, maybe Android, and Symbian (Anna, Belle). | Windows 11 x64 first (ARM64 comes almost free). Symbian sets the limits of the shared code (`architecture.md` "Platforms", "The language"). |
| 4 | The map editor and the simulator one application. | One executable with modes: flight first; later the menu, the mission editor, the debriefing. The simulation library knows nothing of the modes. |
| 5 | The code split into libraries by area. | Static libraries, one per area, one executable. No DLLs: iOS and Symbian make them costly and nothing here needs them. |
| 6 | OpenGL can be used on all the platforms. | Yes, with two reservations. Apple deprecated OpenGL in 2018: it still runs on macOS 26 (at most 4.1) and on iOS, but the planned path there is ANGLE (OpenGL ES over Metal). Symbian has only OpenGL ES 2.0, so the renderer's base is the feature set of ES 2.0. |
| 7 | The original software renderer too, switched by a key (as the shim, as the Tomb Raider remasters). | The original has **two** looks, both 640x480: the software driver (8-bit palette, "flat") and the OpenGL 1.1 driver ("Smooth Shading"). Both become classic modes: the original's 3D pipeline with its two drivers. **F12** cycles modern, classic flat, classic smooth, as the shim's F12 does. |
| 8 | The game needs the original data; they never go into the public repository. | The game folder (the CD's files) is chosen by the player. `FSIM.LBB` is data too: the tables it carries are read from it. Tests that need the data are skipped without them. |
| 9 | The original's formats, read and written with the original's packed structures; turned into our own structures after loading where a new platform needs it; no hacks for compatibility's sake. | Every format has a packed file struct, read with `memcpy` and converted into the program's structures where it needs something else (`architecture.md` "Data"). |
| - | The first versions without the mission editor: the simulator started with a fixed input. | The original's own missions from the command line, the way `SU27.EXE` starts `FSIM.LBB` with `m"<mission>"`: `reborn --game <folder> --mission MISSION\<name>.MIS`; `--play <track>` plays a track. |

## What the brief did not say yet

1. **The original's code and this project's code.** No code of the original in the repository; this project's
   code has its own names, structure and layouts, written to the original's behaviour; the original's tables are read
   from the player's `FSIM.LBB` (`.claude/rules/original.md`).
2. **How "faithful" is measured.** By the oracle (`verification.md`), not by feel.
3. **Time and smooth motion.** The simulation steps at 16 Hz (the player's flight model at 128 Hz); a monitor shows
   60..240 pictures a second (`architecture.md` "Time").
4. **The x86 integer arithmetic.** The original computes as 32-bit x86 does: wrapping on overflow, arithmetic shift
   right, 32x32 products to 64 bits and then shifted, and division that faults on zero and on overflow (a fault the
   original catches and goes on). In C++ signed overflow is undefined and ARM does not trap a division by zero. A small
   layer in `core` gives the x86 results exactly, faults included. The few floating-point places use `double` with no
   fused multiply-add, in the original's order of operations; no track is known to depend on the x87's 80-bit
   intermediates (**verified** on the demo tracks).
5. **The original's bugs.** Some of the original's bugs are such that their fix changes the simulation. The default here
   stays the faithful game; each fix can later become an option, off by default and written into a track's head so the
   track plays back the same. Where the original survives a fault, the faithful game does too: an AI that ends its climb
   to an attack with no weapon selected makes the original fault in live flight and end the flight with its crash
   message (**verified** 2026-12-17), and so does the faithful game. **Built** (`corrections.md`): 24 corrections
   behind one switch, written into a track's head; on by default for the missions flown from the menu since 2026-12-31,
   while what is compared or shared with the original flies without them (`decisions.md`).
6. **Input.** Tracks record the keyboard's scan codes and the controls' values. So every input (keyboard, joystick,
   HOTAS, gamepad, touch, tilt, Symbian's keypad) becomes the original's scan codes and control values. Keyboard
   first, then joystick; touch and tilt need a design of their own. The Nokia E7 has a keyboard: the natural first
   Symbian device. **Built**: the keyboard, the joystick with every function assigned by the player, the gamepad,
   the touch controls (`controls.md`, `gamepad.md`, `touch.md`), the E7's keyboard (`player.md`); tilt is not.
7. **Sound.** The original mixes 11,025 Hz, 8-bit mono itself. Here the same mixer, played through the platform.
   **Built**, with a modern mixer of the same sounds beside it (`audio.md`).
8. **The cockpit and the HUD in 16:9** (decided). The cockpit is 640x480 pictures. In the modern mode the HUD and
   the instruments are drawn as vectors at full resolution (as the shim does), the panel scaled to the height and
   centred, the world visible left and right. The classic modes stay 4:3. **Built**, with the cockpit's sides drawn
   in a wide window (`render-modern.md`, `scene.md`).
9. **The data on mobile devices.** iOS/iPadOS: the game folder copied into the app's documents through the Files app.
   Android: the Storage Access Framework. Symbian: a folder on the memory card. Never inside an app package.
   **Built** for the iPad, the iPhone and Android (`platform.md`, `build.md`) and for Symbian's player (`player.md`).
10. **The network game.** Not in the first versions; the deterministic simulation and the known protocol keep the door
    open, even to a game with the original. **Built** (`network.md`): several players at home, one of them may fly
    the original.
11. **Videos and help.** Out for now (Indeo 3.2 AVIs, WinHelp).
12. **The name and the rights.** Not affiliated (README). No original logos, box art or pictures from the game's files
    in the repository. App store listings are a question for later.
