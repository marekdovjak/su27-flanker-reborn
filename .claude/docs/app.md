# app

## Overview

The executable `reborn`: it ties every library together, reads the command line, checks the game folder, opens the
window and runs the main loop. State (M2 step 4): the check of the game folder, a window with an OpenGL 3.3 context
cleared to one colour, F12 written to the log; the data viewer, which pages through the game's palette, pictures and
fonts and writes a capture of a page; nothing of the game is flown yet.

## Scope

Owns: `src/app/`, the command line, the main loop, the data viewer's pages, the capture's format, the program's
messages and exit codes. Does not own: what the game folder must hold (`data.md` "The game folder"), the game's
formats and colours (`pictures.md`, `lbb.md`), the window, input, files and the user's folder (`platform.md`), GL and
the 8-bit picture drawn through its palette (`render-gl.md`), the build (`build.md`).

## Key Files

- `src/app/Main.cpp` — `programMain` (called by the platform's entry point), the log lines, the main loop.
- `src/app/CommandLine.h`, `src/app/CommandLine.cpp` — the options and `--help`'s text.
- `src/app/GameCheck.h`, `src/app/GameCheck.cpp` — reads the expected files of the game folder and compares their
  SHA-256s.
- `src/app/Files.h`, `src/app/Files.cpp` — a name in a folder, absolute paths, whole files read and written through
  the platform.
- `src/app/ViewerPages.h`, `src/app/ViewerPages.cpp` — the data viewer's pages from the game folder.
- `src/app/Capture.h`, `src/app/Capture.cpp` — the capture's BMP.
- `src/app/CMakeLists.txt` — the target (`build.md`).
- `tests/app/CaptureCheck.cpp` — `reborn_capture_check`: a capture compared with the picture as `data` converts it.

## The command line

```
reborn [--game <folder>] [--view [<file>] [--capture <file>]] [--user <folder>] [--frames <n>]
```

- `--game <folder>`: the folder of the player's Su-27 Flanker SCE 1.5. Its `FSIM.LBB` and `SU27.EXE` are hashed;
  each one missing, unreadable or different is named with its path (and, when different, both hashes), then
  "Su-27 Flanker SCE 1.5 was not found in <folder>" and exit 1, before any window opens. When they match: "Found
  Su-27 Flanker SCE 1.5 in <folder>". Without `--game` the program says so and runs without the game. **Planned**:
  the folder also from the settings or found next to the program (`architecture.md` "Data").
- `--view [<file>]`: the data viewer (below), from the page of the file (its name as the game has it, the case
  ignored: `sw00.img`, `SU27.PCX`, `fint8x16.fnt`, `palette`); without a file from the first page. Needs `--game`. A
  name that is no page: the pages' names, exit 1.
- `--capture <file>`: writes the first page shown as a BMP (below) and logs "Wrote <path>: <page>, <w> x <h>". A
  relative name goes into the user's folder, an absolute path (`C:\...`, `/...`, `\\server\...`) is taken as it
  is. Needs `--view`. A capture that cannot be drawn or written: exit 1.
- `--user <folder>`: the user's folder in place of the platform's (`platform.md` "The user's folder"), made when
  missing; for the tests and for a player who keeps both in one folder (`architecture.md` "Data").
- `--frames <n>`: ends after n pictures; for the tests and the agents. 0: no window at all after the check, but with
  `--capture` a hidden one whose GL context draws only the capture.
- `--help`, `-h`: the usage, exit 0. A wrong option or a missing value: the reason and the usage, exit 2.

The log goes through the platform (`platform.md`): on Windows to the console's error stream and the debugger.

## The main loop

Starts the video, opens a 1280x720 window (in the desktop's units, high pixel density) with an OpenGL 3.3 core
context, loads the GL functions it uses (`render-gl.md`) and logs the context's version, renderer and vendor. Each
picture: the events (the window closed ends the loop; F12 pressed, not held, writes "F12: the picture's mode" to the
log, where the renderers' cycle will be), the viewport to the window's pixel size, the clear colour, the swap
(vsync where the display has it, adaptive first). At the end it logs how many pictures it drew. **Planned**: the
simulation's clock and steps (`architecture.md` "Time"), the renderers, F12's cycle.

With `--view` the loop draws the page in place of the clear colour, and the keys page through the pages: Right or
Page Down the next, Left or Page Up the one before (both round), Home the first, End the last, Escape ends the
program. Each page shown is logged ("Page n of N: <name>, <where from and what>") and named in the window's title.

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
presenter (`render-gl.md` "The frame presenter"): scaled to the window with its shape kept, by a whole factor when it
fits at least once.

The colours of the frame indices the cockpit keeps (its kept colours lie among the day's colours) come from the time of
day in the original's frame; the viewer shows `FSIM.LBB`'s table for them, so the cockpit's pictures have the
original's indices everywhere but differ in those few colours (planned: the time of day, with the scene).

## The capture

The page shown, drawn at its own size (one pixel of the capture per pixel of the 8-bit picture, not the window's
scaled picture) off the window through the same shader and read back (`FramePresenter::capture`), written as an
uncompressed BMP: the 14-byte file head (`BM`, the file's size, the pixels' offset 54), a `BITMAPINFOHEADER` (40
bytes: the width, a positive height so the bottom row comes first, 1 plane, 24 bits, `BI_RGB`, 72 dots per inch, no
palette), then the rows from the bottom, each pixel B, G, R, each row padded with zeros to a multiple of 4 bytes. Any
viewer of pictures reads it; no third-party code writes it.

The game folder is only read; a capture goes into the user's folder (`architecture.md` "Data").

## Tests

In `ctest` (`tests/CMakeLists.txt`), none opens a window: `app-help`, `app-wrong-option` (must fail),
`app-no-game` (a folder without the game: both files named, "was not found"), `app-view-no-game` (`--view` without
`--game`), `app-capture-no-view` (`--capture` without `--view`), `app-capture-no-file` (`--capture` without its
file). Locally, with the CMake cache variable `REBORN_GAME_DIR` set to the game folder:

- `app-game`: found, an OpenGL context, 30 pictures; `app-view`: the viewer from its first page, 30 pictures (both
  show a window for a moment); `app-view-unknown`: a file that is no page is refused.
- `app-capture-cockpit` writes `sw00.bmp` into a user's folder of the build (`--user`, a relative name), and
  `app-capture-pcx` `su27.bmp` by its absolute path, each from a hidden window (`--frames 0`); then
  `app-capture-cockpit-equal` and `app-capture-pcx-equal` (`reborn_capture_check`, its own BMP reader) compare every
  pixel with the picture as `data` converts it (`SW00.IMG` mapped first and then with the cockpit's day light, its
  gaps index 0; `SU27.PCX` through `pcxFramePalette`), through the frame's palette. One pixel changed in a capture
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
