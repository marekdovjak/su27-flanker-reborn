# app

## Overview

The executable `reborn`: it ties every library together, reads the command line, checks the game folder, opens the
window and runs the main loop. State (M1 step 3): the check of the game folder, a window with an OpenGL 3.3 context
cleared to one colour, F12 written to the log; nothing of the game is loaded or flown yet.

## Scope

Owns: `src/app/`, the command line, the main loop, the program's messages and exit codes. Does not own: what the
game folder must hold (`data.md` "The game folder"), the window, input and files (`platform.md`), GL
(`render-gl.md`), the build (`build.md`).

## Key Files

- `src/app/Main.cpp` — `programMain` (called by the platform's entry point), the log lines, the main loop.
- `src/app/CommandLine.h`, `src/app/CommandLine.cpp` — the options and `--help`'s text.
- `src/app/GameCheck.h`, `src/app/GameCheck.cpp` — reads the expected files of the game folder and compares their
  SHA-256s.
- `src/app/CMakeLists.txt` — the target (`build.md`).

## The command line

```
reborn [--game <folder>] [--frames <n>]
```

- `--game <folder>`: the folder of the player's Su-27 Flanker SCE 1.5. Its `FSIM.LBB` and `SU27.EXE` are hashed;
  each one missing, unreadable or different is named with its path (and, when different, both hashes), then
  "Su-27 Flanker SCE 1.5 was not found in <folder>" and exit 1, before any window opens. When they match: "Found
  Su-27 Flanker SCE 1.5 in <folder>". Without `--game` the program says so and runs without the game. **Planned**:
  the folder also from the settings or found next to the program (`architecture.md` "Data").
- `--frames <n>`: ends after n pictures (0: no window at all after the check); for the tests and the agents.
- `--help`, `-h`: the usage, exit 0. A wrong option or a missing value: the reason and the usage, exit 2.

The log goes through the platform (`platform.md`): on Windows to the console's error stream and the debugger.

## The main loop

Starts the video, opens a 1280x720 window (in the desktop's units, high pixel density) with an OpenGL 3.3 core
context, loads the GL functions it uses (`render-gl.md`) and logs the context's version, renderer and vendor. Each
picture: the events (the window closed ends the loop; F12 pressed, not held, writes "F12: the picture's mode" to the
log, where the renderers' cycle will be), the viewport to the window's pixel size, the clear colour, the swap
(vsync where the display has it, adaptive first). At the end it logs how many pictures it drew. **Planned**: the
simulation's clock and steps (`architecture.md` "Time"), the renderers, F12's cycle.

Exit codes: 0 done, 1 the game not found or no window or GL, 2 a wrong command line.

## Tests

In `ctest` (`tests/CMakeLists.txt`), none opens a window: `app-help`, `app-wrong-option` (must fail),
`app-no-game` (a folder without the game: both files named, "was not found"). Locally, with the CMake cache variable
`REBORN_GAME_DIR` set to the game folder, `app-game`: found, an OpenGL context, 30 pictures.

**Verified** 2026-12-18 on Windows 11 (Intel Iris Xe, OpenGL 3.3 core): the window shows the clear colour, F12
pressed twice gives two lines, closing the window ends the program, about 60 pictures a second with vsync.
