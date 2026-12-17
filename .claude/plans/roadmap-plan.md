# The roadmap

What is still to do, milestone by milestone; each ends with something to run. The first milestones in detail, the
later ones get their detail (and a plan of their own) when they come. What was learned goes into `.claude/docs`,
never here. Design: `.claude/docs/architecture.md`; checks: `.claude/docs/verification.md`.

## Now

- M0, before any code of the core: Symbian's toolchain decides the language standard, the core's rules and the build.

## M0: the Symbian question

Why first: the compiler that builds the shared core for Symbian decides its language standard, its standard library
allow list and the build; changing those after the core has code is expensive. What is known and the candidates:
`architecture.md` "Building for Symbian".

1. **The known-good path, written down**: a hello world for Belle (ARMV5) built with the official toolchain,
   installed on a phone and debugged with App TRK once more; how each step is done goes into `architecture.md`.
2. **GCC 14.2 for `arm-none-symbianelf`** (on Linux or the Windows build), with the Belle SDK's `epoc32` (headers,
   ARMV5 libraries, `elf2e32`, `makesis`/`signsis`) from the official SDK, kept local.
3. **A probe program**: the C++20 the core would use, every header of the allow list (and which others exist),
   64-bit multiply and divide, static constructors, packed structs read with `memcpy`, `float`/`double` with no
   fused multiply-add, a fixed-step timer; it writes its results into a file on the phone. Built, converted
   (`elf2e32`), packaged (self-signed SIS), installed and run on the E7 and the 808.
4. **A native window with EGL and OpenGL ES 2.0** drawing a triangle; key and touch events logged.
5. **Debugging the GCC 14.2 binary** with Carbide and App TRK (old debuggers may need DWARF 2 or 4).
6. **EKA2L1** with the same SIS, as a phone-less way to run it.

Done when `decisions.md` records: the toolchain and where it runs, the language standard, the header allow list, how
CMake builds a SIS, and how to debug on the phone. If GCC 14.2 fails, the fallback is the SDK's own compilers and a
core at about C++03: decided then, with what failed.

## M1: the skeleton (Windows)

- CMake and presets (`windows-msvc-x64`), the libraries as empty static targets with the dependency rules, SDL3 and
  doctest pinned (FetchContent or submodules); the Symbian build of the core libraries as M0 decided.
- `app`: a window, a GL 3.3 context, a clear colour, F12 logged; `--game <folder>` with the SHA-256 check.
- `core`: the types and the x86 integer layer, with unit tests.
- CI: GitHub Actions, the Windows build and the unit tests (and the Symbian compile if M0 put it in Linux).
- clang-format; the docs of `core` and `app` with their Key Files.

Done when `reborn --game <folder>` opens a window and says it found SCE 1.5.

## M2: the data

- The `*.LBB` libraries, palettes, PCX and IMG pictures, fonts, `FSIM.LBB` as a data source (the PE sections to file
  offsets).
- A data viewer mode in the app: pictures, palettes, fonts (models in M4).

Done when the viewer shows a cockpit picture in the original's palette and `core` and `data` build for Symbian.

## M3: the headless simulation and the oracle

- Missions (`*.MIS`), the time loop, the object list, the player's flight model, the controls; tracks played.
- The neutral state trace (`verification.md`), `--trace`, `tools/trace-diff`; the recording of the original's traces
  on the developer's machine.
- The facts of the flight model and the missions written into this project's docs as they are implemented.

Done when the simplest of the 22 demo tracks gives the original's player state at every step.

## M4: the classic renderer (flat)

- Models, terrain, the original's 3D pipeline, the software rasteriser, palette and time of day, the 2D overlay list
  with the HUD's basics.

Done when that track's frames match the original's within its noise and a mission flies live with the keyboard.

## M5: the modern renderer

- The GL layer, 3D at full resolution, 16:9, the cockpit panel centred, the HUD as vectors; F12 cycles modern and
  classic flat.
- Smooth motion: both ways measured (`architecture.md` "Time"), one chosen and recorded in `decisions.md`.

Done when the same mission runs smooth at 144 Hz and F12 switches without a hitch.

## M6: the whole flight

- The cockpit and its instruments, the views F1..F11, the map, weapons, AI, ground units, damage, the debriefing;
  sound; joystick; classic smooth.

Done when all 22 tracks give the original's results and every mission of the game flies.

## Later, each with its own plan

- M7: macOS, iPadOS, iOS (the remote build on a Mac, ANGLE, touch and gamepad, the data through the Files app).
  First the build Mac's tools (CMake).
- M8: Symbian: the native platform backend on the toolchain M0 chose; the E7 first, then the 808, N8 and X7 with
  touch.
- After Apple and Symbian: Android (SDL3, GLES 3, the data through the Storage Access Framework).
- M9: the menu and the mission editor (`SU27.EXE`'s part), once its behaviour is known well enough.
- The network game; the fixes of the original's simulation bugs as options; videos; help.
