# The demo-track player on Symbian

## Overview

A small Symbian program ahead of M8 (`.claude/plans/roadmap-plan.md`): it plays a track of the game (a demo `*.TRK`,
or a flight the player's file names) at the original's pace and shows classic flat's picture, landscape, on a
640 x 360 phone. No controls, no sound, no menu. Built with compilers A and B (`build.md` "Building for Symbian"),
checked in EKA2L1 (below); the phones by hand (Marek).

## Scope

Owns: the player's program (`tools/symbian/player/`), the Symbian code it shares with the headless program and the
window test (`tools/symbian/shared/`), the player's file, its log, its check in the emulator. Does not own: the
flight it runs (`sim.md` "A flight in a window", "The time loop"), the picture it draws (`render-classic.md` "A
flight's pictures"; the scaling: "The picture on a small screen" there), the builds (`build.md`), the window
server's ways and the budgets (`architecture.md` "A window with EGL and OpenGL ES 2.0", "The budgets"), the M8 game
(**planned**).

## Key Files

- `tools/symbian/player/PlayerSymbian.cpp` — the Symbian part: the window, the two threads, the picture shown, the
  player's file, the log.
- `tools/symbian/player/PlayerRun.cpp` — the portable part: the line read, the flight run and paced, each picture
  handed over; the picture's scaling through `render/classic`'s `ScreenPicture`.
- `tools/symbian/player/PlayerBridge.h` — between the two parts, built-in types only.
- `tools/symbian/player/CMakeLists.txt`, `tools/symbian/player/symbian.toml` — compiler B's target and package (UID
  0xE527000F); compiler A's build is in `tests/symbian/build-gcc14.cmd` (UID 0xE527000E).
- `tools/symbian/player/run-player.sh` — the check in EKA2L1: the pictures against the PC's, the pace, the back key.
- `tools/symbian/player/compare-screen.py` — a captured screen against the PC's frame of the same step, scaled the
  same way.
- `tools/symbian/shared/` — shared by the Symbian programs: `Bridge.h` (the built-in types between a program's two
  parts), `SymbianIo.h`/`.cpp` (files, the log, a flight's memory, the counter), `FlightIo.h`/`.cpp` (a flight's
  command line in the program's folders, the flight's file found, the game's files, the flight's host),
  `AppWindow.h`/`.cpp` (the full-screen window, also the window test's).

## What it plays

The flight is the first line of `E:\Data\Su27FlankerReborn\player.txt` that is not empty (`#` starts a comment), the
file next to the game folder `Game\` (`architecture.md` "Data"); without the file, the first track of
`Game\MISSION\` by name (`*.TRK`; on the CD `AEROS_D.TRK`). The line is either a track's file name, played as
`--play <name>`, or a flight's command line as the headless program takes it (`sim.md` "A flight run headless":
`--play AIR1.TRK`, `--mission T_FREEF.MIS --controls-from <trace>`, `--steps`, `--seed`, ...; the game folder `Game\`
unless `--game` names another; no `--trace`, no `--pictures`). Two words of the player's own:

| Word | What it does |
|---|---|
| `--pacing original` | the default: the frames paced as the original paces its pictures (`sim.md` "The time loop": `FrameClock::pace` and `present`, at most 32 a second), the drawn poses predicted as the original predicts them for older files |
| `--pacing steps` | a picture after each step at the step's moment (16 a second), the drawn poses not predicted: each picture the one the headless program and the reference frames draw at that step (for checking the picture) |
| `--hold <step>` | the first picture of that step or later stays on the screen, the flight stops there (`player.held=yes` in the log) |

A track played to its end starts again (`player.again=`); with `--hold` it stays at its last picture.

## How it runs

- **Two threads.** The flight's thread (256 KB of stack, a heap of up to 64 MB, as the headless program's:
  `architecture.md` "The budgets") runs `sim`'s `FlightRun` frame by frame by the wall clock (the fast counter) with
  `render/classic`'s `FlightPictures` drawing every picture, and copies each picture (its 8-bit frame, its palette,
  its step) into the shared slot under a mutex, completing the main thread's request. The main thread owns the
  window and waits for the window server's events, the next picture and the flight thread's end at once; a picture
  is drawn from the slot as soon as it comes, the latest one only.
- **The picture**: the 640 x 480 frame through its palette, scaled to 480 x 360 (`render-classic.md` "The picture on
  a small screen") into a bitmap of the screen's size (32 bits), black bars beside, put into the window with one
  `BitBlt`. Landscape always: the window follows the screen's mode (`AppWindow::FollowScreen`); in a portrait mode
  the picture is turned a quarter, the way that takes it to a landscape mode's lie (the modes' rotations), so it lies
  the same on the phone however the screen turns.
- **The end**: Escape, the red key, the right soft key or Backspace (as a key or a key's scan code), a tap in the
  screen's top right corner (64 pixels; touch phones, the emulator); or the program sent to the background after it
  had the focus (the red key and the menu key do that on the phones, the red key itself never reaches a program;
  `architecture.md` "A window with EGL and OpenGL ES 2.0"); or the flight's thread ending (a flight that cannot be
  played). The flight stops at its next frame; its thread is waited for 5 s, then ended.
- **Waits** of the flight's thread go through a timer of its own (`RTimer::HighRes`): in EKA2L1 a `User::After` of
  50 ms took 4 to 90 s now and then.
- **The screen stays lit**: `User::ResetInactivityTime()` every 32 pictures.
- **The log** `E:\Data\Su27FlankerReborn\User\reborn-player-<gcc14|clang>.txt` (and `RDebug`), written whole every
  5 s and at each flight's end: `player.flight=`, the flight's own lines, `player.first_picture=` (its frame's ms),
  `player.frame=` (the first eight frames and any later one more than a second after the one before: its time, step
  and wait), `player.screen=` (the mode, its size and rotation, the turn: 0 none, 1 clockwise, 2 anticlockwise),
  `player.pace=` every 5 s and `player.played=` at the end (from the second frame's end, so that the first
  picture's lateness made up in the second does not count: the wall clock's ms, the steps, the pictures shown, the
  steps a second), `player.key=`, `player.key_down=`, `player.tap=`, `player.focus=`, `player.held_step=`,
  `player.held=yes`, `player.again=`; at the program's end `player.thread=`, `player.exit=` (why), `player.end=ok`.

## Checking it

`tools/symbian/player/run-player.sh <gcc14|clang>` (in WSL; `REBORN_GAME_DIR`, `reborn-headless` of the Linux GCC
build) puts the game's libraries, the cockpit's pictures, `su27.ini` and the tracks on the emulator's drive E: and
runs the player twice in EKA2L1 with the E7's firmware (`tools/symbian/emu/run-in-emulator.sh`, which captures the
screen and presses keys through the emulator's control socket):

1. **The pictures**: `AIR1.TRK --pacing steps --hold 400`; at `player.held=yes` the screen is captured, then the top
   right corner tapped (EKA2L1 0.1.0's control socket takes no keys: "Unknown emulator control operation"), and the
   player must end (`player.end=ok`). `reborn-headless` draws the PC's frame of the held step (`--pictures` with a
   manifest of that step, the flight a few steps longer: the last step's picture is not drawn) and
   `compare-screen.py` scales it as `ScreenPicture` does, places it as the log's turn says and compares: each
   channel within 2, the bars black.
2. **The pace**: `AIR1.TRK --hold 480` by the original's pacing; `player.played=` is reported, not required: EKA2L1
   is slower than a phone (12.5 steps a second); then the tap again.

Results in `build/player/emulator/<tag>/`. The phones: the same package installed through CODA
(`tools/symbian/coda`: `put` the game's files, the tracks and `player.txt`, `install`, `run`), or started from the
menu; the log read with `get`. On the E7 (B's build, `AEROS_S.TRK`, 2026-12-21): 16.0 steps a second from the
first 5 s on, about 8 pictures a second. On the 808 (B's build, `AIR2.TRK`, 2026-12-21): 16.0 steps a second
from the first 5 s on, about 14 pictures a second. A redraw before the flight's first picture (the screen's
change event comes first) shows nothing and logs nothing; `player.error=the picture does not fit the screen` means
a picture that could not be scaled into the window.
