# The roadmap

What is still to do, milestone by milestone; each ends with something to run. The first milestones in detail, the
later ones get their detail (and a plan of their own) when they come. What was learned goes into `.claude/docs`,
never here. Design: `.claude/docs/architecture.md`; checks and the gate of each stage: `.claude/docs/verification.md`.

## Status
_Last updated: 2026-12-18_

- **M0 step 1 — the known-good path**: ✅ Done. Hello world built in the Win7 VM, run on the E7, debugged with CODA
  (Belle's agent, not App TRK). How-to: `architecture.md` "The official toolchain in its VM".
- **M0 step 2 — the probe built with A and B**: ✅ Done. A has only a freestanding C++ library; B has
  nearly all of libc++. `architecture.md` "The community toolchains and the probe".
- **M0 step 3 — the probe on the E7 and 808**: ✅ Done. A and B match the PC in everything that must match; run
  without hands through CODA over WLAN (`tools/symbian/coda`). `architecture.md` "Running on the phone without hands".
- **M0 step 4 — window, EGL, GLES 2.0**: ✅ Done. A and B draw at 61 fps on both phones, follow the screen's turn,
  pause without focus; keys and touch work. `architecture.md` "A window with EGL and OpenGL ES 2.0".
- **M0 step 5 — the budgets**: ✅ Done. A step costs 6.4 us per object on the E7, 3.5 on the 808 (B 20 % faster);
  heap and stack only as the EXE allows, so the simulation goes into its own thread. `architecture.md` "The budgets".
- **M0 step 6 — debugging**: ✅ Done. `coda.py debug` from the console (logs, breakpoints, registers, callers, panics) on
  both phones with A and B; Carbide not used. B debuggable on the 808 only as an unsigned package. `architecture.md`.
- **M0 step 7 — EKA2L1**: ✅ Done. symbian-platform's EKA2L1 with the E7's own firmware runs every M0 program with A and
  B (GLES 2.0 too); not for budgets. `tools/symbian/emu/run-in-emulator.sh`; `architecture.md` "EKA2L1".

## Now

- M0 is done (2026-12-18): the decisions are in `decisions.md`. Left from M0 for later: an N8 (Symbian Anna) run
  once Marek has the phone; B's leaves out of system code; A on Linux, without the VM.
- **M1 step 1 — the build**: ✅ Done. CMake, the `windows-msvc-x64` preset, the libraries' rules checked, SDL3 and
  doctest pinned; `ctest` passes in Debug and Release. `build.md`.
- **M1 step 2 — `core`'s types and x86 layer**: ✅ Done. Wrapping, shifts, wide products, divisions with their faults;
  tested at the limits and against the CPU itself on x64 (MASM), GCC 13 too. `core.md`.
- **M1 step 3 — the window and `--game`**: ✅ Done. `reborn --game <folder>` finds SCE 1.5 by SHA-256, opens a window
  with OpenGL 3.3 and logs F12; `ctest` with the real game locally. `app.md`, `data.md`, `platform.md`, `render-gl.md`.
- **M1 step 4 — the Symbian build**: ✅ Done. core, data and their tests built with B (the project's CMake) and A (the VM);
  both pass in EKA2L1 and on the E7 and the 808. `build.md` "Building for Symbian".
- **M1 step 5 — the local check**: ✅ Done. `tools/check.sh` in place of CI; every part passes. `build.md` "The
  local check".
- **M1 step 6 — the fixed-point math**: ✅ Done. `core`'s math the same as the original's routines over every angle
  and millions of arguments (Windows x86, the original's code run from `FSIM.LBB`); its tables read by `data`; the
  local check has an x86 part. `core.md`, `data.md`.
- **M1 is done** (2026-12-18). Next: M2.

## M0: the Symbian question

Why first: the compiler that builds the shared core for Symbian decides its language standard, its standard library
allow list and the build; changing those after the core has code is expensive. What is known: `architecture.md`
"Building for Symbian".

The candidates:

- **A: GCC 14.2** for `arm-none-symbianelf` with the Belle SDK's `epoc32` (headers, ARMV5 libraries, `elf2e32`,
  `makesis`/`signsis`), on Linux or as the Windows build.
- **B: symbian-platform** (Apache-2.0): Clang and LLD, C++20 with libc++, CMake and Ninja, ARMv5T/ARMv6, its own
  headers, import libraries, E32 conversion and SIS packaging; hosts Linux or macOS; no C++ exceptions (the core uses
  none). Its own guide warns that a package copied to a phone proves nothing about running.
- **C, the fallback**: the SDK's own GCCE 4.4 or RVCT, a core at about C++03.

The steps:

1. **The known-good path, written down**: a hello world for Belle (ARMV5) built with the official toolchain,
   installed on a phone and debugged with App TRK once more; how each step is done goes into `architecture.md`.
2. **A probe program** built with A and with B: the C++20 the core would use, every header of the allow list (and
   which others work), 64-bit multiply and divide, division by zero and `INT_MIN / -1`, static constructors, packed
   structs read with `memcpy`, `float`/`double` with no fused multiply-add, a fixed-step timer; it writes its results
   into a file.
3. **On the phones** (the E7 and the 808): installed, run, the results file read back.
4. **A native window with EGL and OpenGL ES 2.0** drawing a triangle; key and touch events logged.
5. **The budgets** measured on both phones: the core's fixed-point math in a loop as a stand-in for a 1/16 s step,
   the free heap, the stack a thread gets (Symbian's default is small: the probe finds what the core needs and the
   build sets it), GLES fill rate at 640x360.
6. **Debugging**: CODA (or App TRK) with Carbide, or the emulator's. A debugger that fails does not reject a compiler:
   a log file is the fallback. Marek's wish: a way for the agents to debug from the console (no GUI), or the work
   kept independent of a debugger.
7. **EKA2L1** with the same SIS, as a phone-less way to run it.

Judged separately: the compiler, the standard library, running on the phones, GLES, the debugger, the emulator.

Done when `decisions.md` records: the toolchain and its host, the language standard, the header allow list, how
CMake builds a SIS, how to debug, the phones' budgets. The order of retreat: A or B at C++20; C++20 with fewer
standard headers (our own containers are the plan anyway); C last, with what failed written down.

## M1: the skeleton (Windows)

The steps:

1. **The build**: CMake and presets (`windows-msvc-x64`), the libraries as empty static targets with the dependency
   rules (checked at configure time, and the includes of each library by a test: other libraries only as allowed,
   standard headers of the portable ones only from the allow list); SDL3 and doctest pinned by version and hash,
   their licences listed; the compiler's flags (C++20, no fused multiply-add, no exceptions or RTTI in the portable
   libraries); clang-format; a unit test runner that runs in `ctest`.
2. **`core`**: the types and the x86 integer layer (wrapping, shifts, 32x32->64 products, division with its faults),
   with unit tests at the limits.
3. **`app`**: a window, a GL 3.3 context, a clear colour, F12 logged; `--game <folder>` with the SHA-256 check of
   `FSIM.LBB` and `SU27.EXE` (the hash in `data`, tested on the standard's vectors; the real files only locally).
4. **The Symbian build** of the core libraries as M0 decided: B through CMake in WSL, A in the VM; `core`'s tests
   run in EKA2L1 (and once on a phone).
5. **The local check** (no CI for now, `decisions.md` 2026-12-18): `tools/check.sh` runs Windows MSVC, Linux GCC
   and Clang, Symbian B in EKA2L1, with options Symbian A and the phones.
6. **`core`'s fixed-point math**: the original's routines (sine and cosine from its table, atan2, the square root,
   lengths, normalising, the products and quotients with shifts, the dot product, the bit scans) with the same
   results; the tables read from the player's `FSIM.LBB` by `data`; checked against the original's own routines run
   from the player's `FSIM.LBB` in a 32-bit Windows test (a new preset `windows-msvc-x86`).

Each step updates the docs of what it builds (`core` and `app` get docs of their own with their Key Files).

Done when `reborn --game <folder>` opens a window and says it found SCE 1.5, and M1's gate passes.

## M2: the data and the oracle

- The `*.LBB` libraries, palettes, PCX and IMG pictures, fonts, `FSIM.LBB` as a data source (the PE sections to file
  offsets); every reader checks sizes and offsets; the damaged-file tests.
- The game folder read only; written files go to the user's folder (`architecture.md` "Data").
- A data viewer mode in the app: pictures, palettes, fonts (models in M4).
- **The oracle defined** (`verification.md` "The oracle"): the trace's format, the moment of the record, the
  generators, the order, the `FM15` split, incomplete runs. Then the reference traces recorded twice on the developer's
  machine: two demo tracks and two calm live flights with scripted controls.

Done when the viewer shows a cockpit picture in the original's palette, `core` and `data` build for Symbian, and the
reference traces agree with themselves.

## M3: the headless simulation

- Missions (`*.MIS`, every version), the time loop in both modes, the object list, the player's flight model (the
  older 1/16 s step and the 128 Hz step), the controls; tracks played; the `FM15` split taken from the trace.
- `--trace`, `tools/trace-diff`.
- The split of the 128 Hz steps in live flight as the original computes it (`verification.md`), then `decisions.md`
  item 3 confirmed with Marek (leaning to a fixed split).
- The headless simulation built for the phones; the same trace there.
- The facts of the flight model and the missions written into this project's docs as they are implemented.

Done when the simplest demo track and one live flight give the original's state at every step, on x64 and on ARM, and
a step fits the phones' budget.

## M4: the classic renderer (flat)

- Models, terrain, the original's 3D pipeline, the software rasteriser, palette and time of day, the 2D overlay list
  with the HUD's basics.

Done when, in the chosen frames of that track, the 3D world (cockpit and HUD masked) matches the original's pixel for
pixel wherever two runs of the original agree, and a mission flies live with the keyboard.

## M5: the modern renderer

- The GL layer, 3D at full resolution, 16:9, the cockpit panel centred, the HUD as vectors; F12 cycles modern and
  classic flat.
- Smooth motion: both ways measured (`architecture.md` "Time"), one chosen and recorded in `decisions.md`.
- The independence tests (`verification.md`), permanent from here.

Done when the same mission runs smooth at 144 Hz, F12 switches without a hitch and the independence tests pass.

## M6: the whole flight, in parts

Each part ends when no reference flight's first difference lies in its systems (`tools/trace-diff` names the object
and the field) and the frames compare wherever it draws; its flights join the gate.

- M6a: the world: the objects, the mission's events, ground units and ships moving.
- M6b: AI: aircraft, air defence, their decisions.
- M6c: avionics and weapons: radar, EOS, fire control, missiles, guns, bombs.
- M6d: hits, damage, crashes, the end of the flight, the debriefing byte for byte.
- M6e: the cockpit and its instruments, the views F1..F11, the map; whole frames compared.
- M6f: sound, joystick, classic smooth.
- M6g: every set of reference flights the same (the demos, the New missions tracks, the live flights) and every
  mission of the game flies; record and replay of our own flights.

## Later, each with its own plan

- M7: macOS, iPadOS, iOS (the remote build on a Mac, ANGLE, touch and gamepad, the data through the Files app).
  First the build Mac's tools (CMake).
- M8: Symbian: the native platform backend on the toolchain M0 chose; the E7 first, then the 808, N8 and X7 with
  touch; the budgets checked on the whole flight.
- After Apple and Symbian: Android (SDL3, GLES 3, the data through the Storage Access Framework).
- M9: the menu and the mission editor (`SU27.EXE`'s part), once its behaviour is known well enough.
- The network game; the fixes of the original's simulation bugs as options; videos; help.
