# platform

## Overview

What the program needs of the system, behind one interface: the program's start, the window and its GL context,
input events, files, the log. It knows nothing of the game. Backends: `sdl` (SDL3: Windows now, macOS, iOS, Android
later), `symbian` (native, **planned** for M8). State (M1 step 3): the SDL backend with one window, OpenGL 3.3 core,
the keys Escape and F1..F12, reading a file, the log.

## Scope

Owns: `src/platform/`, the interface (`src/platform/Platform.h`) and its backends. Does not own: GL itself
(`render-gl.md`), what the program does with events (`app.md`), the build of SDL3 (`build.md`).

## Key Files

- `src/platform/Platform.h` — the interface: `programMain`, `log`, `lastError`, `startVideo`, `Window`,
  `glProcAddress`, `Key`, `Event`, `pollEvent`, `InputFile`.
- `src/platform/sdl/Main.cpp` — the entry point: SDL's `main`, which calls `programMain`.
- `src/platform/sdl/Platform.cpp` — the SDL3 backend.
- `src/platform/CMakeLists.txt` — the target (`build.md`).

## The interface

- **The start**: the backend owns `main`. With SDL it is SDL's (`SDL_main.h`): on Windows the command line comes in
  UTF-8, on the phones the system's own start works; it calls `programMain(argc, argv)`, which the program defines,
  and quits SDL after it. `main` lives in the static library and the linker takes it from there.
- **The header is portable**: `render/gl` includes it, so it uses only standard headers of the allow list.
- **The log**: one line per call, UTF-8; SDL writes it to the console's error stream and the debugger on Windows.
- **The window**: one object per window with its OpenGL 3.3 core context, double-buffered with a 24-bit depth
  buffer, high pixel density, resizable; vsync adaptive where the driver has it, else plain. `pixelSize` gives the
  drawing area in pixels.
- **Keys** are known by their place on the keyboard (scancodes), whatever the layout, as the original reads them.
  Only the keys the program uses are named; the others come as `Key::Unknown`.
- **Files**: `InputFile` reads a file from its start to its end, the path in UTF-8. A failed open leaves the
  system's reason in `lastError()` without the path (SDL's "Couldn't open <path>:" is cut off), so the program
  names the path once.

## Traps

- SDL3's functions return `bool` (true on success), unlike SDL2's 0.
- `SDL_GL_GetProcAddress` gives OpenGL 1.1's functions too on Windows (from `opengl32.dll`).
