# The roadmap

What is still to do, milestone by milestone; each ends with something to run. The first milestones in detail, the
later ones get their detail (and a plan of their own) when they come. What was learned goes into `.claude/docs`,
never here. Design: `.claude/docs/architecture.md`; checks and the gate of each stage: `.claude/docs/verification.md`.

## Status
_Last updated: 2026-12-19_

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
- **M2's steps written** (2026-12-19, below).
- **M2 step 1 — the libraries**: ✅ Done. `data` reads `*.LBB` (both versions, damaged ones refused) and finds a data
  file as the original's loader; locally all four libraries open, every CRC matches, the CRC table equals FSIM.LBB's.
  `lbb.md`, `data.md`.
- **M2 step 2 — the palette and the pictures**: ✅ Done. `data` reads the palette from FSIM.LBB, SU27.PCX and the
  `*.IMG` pictures and maps their colours as the original's own routines (x86); the PCX waits for step 4's frame.
  `pictures.md`, `data.md`.
- **M2 step 3 — the fonts**: ✅ Done. `data` converts the five `*.fnt` of FS.LBB (both forms) byte for byte as the
  original's own conversion (x86); damaged fonts refused. `pictures.md`, `data.md`.
- **M2 step 4 — the data viewer**: ✅ Done. `reborn --view` pages through the palette, pictures and fonts through a GLES 2.0
  shader; `--capture` writes a BMP, equal to the converted picture in `ctest`. SU27.PCX and SW00.IMG verified against
  the original's 8-bit frame (the cockpit's kept colours take the time of day's RGB). `app.md`, `pictures.md`.
- **M2 step 5 — the trace and `tools/trace-diff`**: ✅ Done. Version 1 of the trace (binary, fields by name), its writer,
  reader, noise list and comparison in `data`; `trace-diff` names the first difference, `--dump` prints steps. `trace.md`.
- **M2 step 6 — the recorder**: ✅ Done. The harness writes the trace (this repository's writer); all 22 demos and two live
  flights recorded twice agree with themselves, no noise; a run cut short is marked. `verification.md` "Recording a reference".
- **M2 step 7 — the reference traces**: ✅ Done. `AIR1`, `SWEEP1` (the demo with the most moving AI) and two live
  flights (a take-off and climb from `T_FTOFF`, a cruise with four turns over `T_FREEF`), each recorded twice: the same
  at every step, no noise; in `REBORN_TRACES_DIR`, compared by `ctest`'s `reference-*` (M2's gate). `verification.md`
  "The reference flights".
- **M2 is done** (2026-12-19): `tools/check.sh --vm` and both phones pass (A and B: 68 cases, 13,336 checks, on the
  E7 and the 808 too).
- **M3's steps written** (2026-12-19, below).
- **The Mac** (2026-12-19): Apple Clang (arm64) builds `core`, `data` and their tests, all pass with the references;
  `tools/check.sh --mac` (`setup.md` "A Mac"). M3 step 12 then adds the simulation's traces.
- **M3 step 1 — the mission and track files**: ✅ Done. Every version and record; all 221 missions and 124 tracks of
  the game read; `AIR1` and `SWEEP1` reach their references' last step. `mission.md`.
- **M3 step 2 — the player's state in the trace**: ✅ Done. 126 `player.*` fields; the four references recorded again,
  the same twice, no noise. `trace.md`.
- **M3 step 3 — the generators and the pose math**: ✅ Done. The same as the original's routines over about 70 million
  calls (the FPU's square root in integers). `core.md`. Symbian A waits for the VM's runner.
- **M3 step 4 — the world and `--trace`**: ✅ Done. `sim`'s object list, events, clock and step loop, a mission loaded and
  the player on the runway; `--play --headless --trace`, the `sim-*` ratchets (`AIR1` to step 234, `T_FTOFF_CLIMB` to
  19). `sim.md`.
- **M3 step 6 — the ground**: ✅ Done. The map's blocks and the ground's height, the same as the original's routines
  (13 million calls) and at all 1,136 looks of the references. `map.md`.
- **M3 step 5 — the track played**: ✅ Done. The key handler, the controls each step, the track's end: `AIR1` 1,500 steps
  and its own quit; the controls and lamps the same in all four references. `sim.md`.
- **M3 step 7 — the player's flight model**: ✅ Done. `AIR1` the same as the original at every step and field (228,000
  values), M3's first gate; both live flights whole too (the 128 Hz move came with it); the routines the same as the
  original's over about 20 million calls. `flight-model.md`.
- **M3 steps 8, 9, 10 — live flight and the clock**: ✅ Done. `--keys`, the time loop from the clock's advances
  (`FrameClock`, the rates as parameters); two live flights the original flew by its own clock replayed the same at
  every step; GENERAL5's cause named (the sun, refreshed per picture). The live split decided: fixed 0. `sim.md`.
- **M3 steps 11, 12 — everywhere**: ✅ Done. `reborn-headless` (and its Symbian EXE, the game on the card under
  `E:\Data\Su27FlankerReborn\Game\`): the three flights the same on Windows, Linux, the Mac, Symbian A and B in
  EKA2L1, the E7 and the 808; the worst step 2.7 ms on the E7 (budget 15.6). `build.md`, `verification.md`.
- **M3 is done** (2026-12-19). Next: M4.
- **M4's steps written** (2026-12-19, below).
- **M4 steps 1, 3, 4**: ✅ Done (the frames' files and `frame-diff`; the rasteriser, 17M calls the same as the
  original's; the models, cells' objects, time of day and HUD tables). `frames.md`, `render-classic.md`, `models.md`.
- **M4 steps 2, 6**: ✅ Done. The reference frames recorded and accepted (6 flights x 2 runs, every 80th step, the
  pairs the same in picture, palette, primitives and world); the camera, clipper and draw list the same as the
  original's (their endless cases too). `verification.md` "The reference frames", `render-classic.md`.
- **M4 steps 5, 7, 8, 9, 10, 11**: ✅ Done. The views and the time of day; the sky, sun and ground; the models and
  objects; the cockpit's picture, the HUD's basics, the status line; a flight in the window replaying headless. The 3D
  world of all 384 reference frames the same as the original's pixel for pixel (M4's gate), the outside views whole;
  the frames the same byte for byte on Windows, Linux, the Mac, Symbian A and B, the E7 and the 808; a cockpit picture
  about 50 ms on the E7, 27 ms on the 808. `render-classic.md`, `scene.md`, `verification.md`.
- **M4 is done** (2026-12-20). Next: M5.
- **A Visual Studio solution in the repository**: ✅ Done. `vs/Su27FlankerReborn.slnx`, generated by `tools/vs/generate.py` after larger pieces or on request. `build.md`.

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

What is there from M1: `data` takes bytes (the program reads files through `platform`), `FSIM.LBB` read as a PE
image with its tables found by address (`PeImage`), `REBORN_GAME_DIR` for the local tests, the x86 test that runs the
original's routines from the player's `FSIM.LBB`, the local check with Symbian A and B.

The steps:

1. **The libraries (`*.LBB`)**: the reader in `data` (the head, the directory XORed with the CRC-16 table, both
   versions, the files XORed in 1.00, each file's CRC checked, a name found as the original finds it) and the lookup
   of a game file as the original's loader does it (the open libraries first, then the folder). Tests: libraries
   written by the tests, damaged ones too (truncated, offsets and sizes out of range, a wrong CRC, an unknown
   version); locally all four libraries of the game open and every file's CRC matches; the CRC table this project
   makes equals the one in `FSIM.LBB`. Docs: a doc of its own for the format (`lbb.md`, its line in `docs-index.md`),
   `data.md`.
2. **The palette and the pictures**: the game's palette read from `FSIM.LBB` at its place, the PCX picture (its RLE
   and its own palette), the `*.IMG` pictures in each of their formats with their colours, and their colours mapped
   to the game's palette as the original maps them. Tests: pictures written by the tests, damaged ones too; locally
   every picture of the game folder and of `FS.LBB` converts; the palette and the mapping checked against the
   original (its own routine in the x86 test where it stands alone, else its 8-bit frame). Docs: `pictures.md` (new,
   its line in `docs-index.md`), `data.md`.
3. **The fonts**: the `*.fnt` files of `FS.LBB` into glyphs as the original converts them. Tests: fonts written by
   the tests, damaged ones too; locally every font of `FS.LBB` converts. Docs: `pictures.md`, `data.md`.
4. **The data viewer**: `reborn --game <folder> --view [<file>]` pages through the game's pictures, its palette and
   its fonts, an 8-bit picture drawn through its palette (GL ES 2.0's subset, `decisions.md`); `--capture <file>`
   writes what is shown into the user's folder (`platform` gets the user's folder and the writing of a file; the
   game folder is only read, `architecture.md` "Data"). Tests: the command line's cases in `ctest`; with the game,
   a capture of a cockpit picture equal to the converted picture. **Verified** once by hand: the cockpit picture the
   same as in the original's 8-bit frame where nothing covers it. Docs: `app.md`, `platform.md`, `render-gl.md`.
5. **The trace's format and `tools/trace-diff`**: the oracle's section in `verification.md` written out (the head with
   the format's version, the flight, the scripted controls per step, the mode and the writer; a record per 1/16 s
   step at its end with the step, the `FM15` split, the generators, the object list in its order and each object's
   named fields; the end of a run, a run cut short); the writer and reader as portable code (`data`), so the
   simulation in M3 and the harness write the same; `tools/trace-diff` names the first step, object and field that
   differ with both values, and leaves out a flight's noise (the fields two runs of the original disagree on).
   Tests: traces written by the tests (equal, a field changed, objects in another order, one shorter, a wrong
   version, damaged). Docs: `verification.md`, `data.md`, `build.md`.
6. **The recorder**: the harness that runs the original on the developer's machine (not in this repository,
   `verification.md` "The oracle") writes this format: it plays a track or flies a mission with the keys given per
   step, the random seed fixed and the `FM15` split forced, and records at the moment the format names. Checked: a
   demo track recorded twice agrees with itself under `tools/trace-diff`; a run the original ends early is marked
   so. Docs: `verification.md` (how a reference is recorded, without the harness's code).
7. **The reference traces**: two demo tracks (the simplest and one with AI) and two calm live flights with scripted
   controls (a take-off and climb, a cruise with turns), each recorded twice; their noise lists; kept as local
   material in a folder given to CMake (like `REBORN_GAME_DIR`), never committed. A `ctest` test compares each pair
   when the folder is given; it joins M2's gate and the local check; the end of the milestone runs the local check
   with `--vm` and the phones. Docs: `verification.md` "The reference flights", `build.md`.

Each step updates the docs of what it builds; each new portable test also runs on Symbian (`build.md` "The tests").

Done when `reborn --game <folder> --view` shows a cockpit picture with the same colour indices as the original's
frame wherever nothing covers it (the RGB of the colours the time of day sets comes with M4's palette, Marek
2026-12-19); every library, picture and font of the game folder reads and every damaged-file test passes, on
Windows, Linux and Symbian (A and B); and the four reference traces, each recorded twice, agree with themselves under
`tools/trace-diff` (M2's gate).

## M3: the headless simulation

What is there from M2: the libraries and the lookup of a data file (`lbb.md`), `FSIM.LBB` read by address
(`PeImage`), `core`'s x86 layer and fixed-point math, the trace and `tools/trace-diff` (`trace.md`), the recorder on
this machine, the four references in `REBORN_TRACES_DIR` (`verification.md` "M2's four"). What the first flights need
(their files read 2026-12-19): `AIR1.TRK` is an `FM10` file with one flight group, the player's, starting with a
take-off from a runway and no weather record; `T_FREEF.MIS` and `T_FTOFF.MIS` are `FM10` files flown live as `FM15`,
the first starting in the air, the second on a runway. So the ground, the take-off and the airfields come with `AIR1`;
the 128 Hz step with the live flights.

The steps (1, 2 and 3 do not depend on each other and can go at once; 6 needs 1 and 2):

1. **The mission and track files** (`data`): the version (`FM10`..`FM15`, the extra head before it; a recorded network
   game refused with a clear message), the head, the title and the briefing, the records (flight groups with their
   routes and, from `FM15`, the starting waypoint; ground and sea units, failures, the weather, target marks, map hits,
   craters, the recorder's callsign) with the original's limits, then a track's step records (the steps between them,
   the keys, the controls that changed, packets walked past). Tests: files written by the tests, damaged ones too (cut
   short, a length past the end, a count, side or type past the original's limits, an unknown version); locally every
   `*.MIS` and `*.TRK` of the game folder and of `New missions` reads, and `AIR1.TRK`'s and `SWEEP1.TRK`'s steps reach
   their references' last step. Docs: `mission.md` (new, its line in `docs-index.md`), `data.md`.
2. **The player's state in the trace**: the step fields grow by name, without a new version (`trace.md`), by the
   player's flight model (`player.*`: the regime, the angle of attack and the sideslip, the fine speed, the mass and the
   fuel, the engines, the controls as given and as the flight model reads them, the trims, the autopilot's modes, the
   switches, the ground's height under the nose, the fine pose of the 128 Hz step), so `trace-diff` names the first
   wrong inner value, not only its effect on the pose. The recorder writes them; the four references recorded again,
   twice each, the same and still without noise; M2's gate passes on the new folder. Docs: `trace.md`,
   `verification.md` "M2's four".
3. **`core`: the generators and the pose math**: the simulation's random generator and its draw in a range, the clouds'
   generator; the axes turned by heading, pitch and roll, poses and vectors multiplied and composed, the axes
   orthonormalised and the cheaper correction step, the fine forms (`<< 3`) and the conversions between the two; the
   one routine that takes a square root on the FPU done in integers with the FPU's rounding. Checked as M1 step 6:
   against the original's own routines run from the player's `FSIM.LBB` (x86), over millions of arguments; the
   generators over the start of their sequences. Docs: `core.md`.
4. **The world and `--trace`** (`sim`, `app`): the object list in the original's order (ids and their table, flags,
   adding, removing, messages), the events by their time, the clock, the step loop of both modes in the original's
   order (`verification.md` "The original's two modes of time") with the split as an input; a mission loaded into it
   (its head applied: the clock, the seed, the side, the options; the flight groups as events; the player's aircraft
   spawned with its type and kind from the tables of `FSIM.LBB` and `SHPLIB.LBB`'s kinds, placed on the runway from
   `FSIM.LBB`'s airfields; `FM10` with `MAP0.LBB`; the clouds' generator advanced as the cloud layer's making does);
   the player placed, not flying yet. The trace written by the simulation by name. `reborn --game <folder> --play
   <track> --headless --trace <file> [--steps <n>]`: no window, as fast as it runs. A `ctest` `sim-<flight>` per
   reference flight runs it and `trace-diff` against the reference (with the game and `REBORN_TRACES_DIR`); it passes
   while the first difference is not before the step the flight reached (`tests/tracks/`, raised as the steps land;
   `trace-diff --until <step>`), so what once agreed stays. Checked: `AIR1`'s head and records the same up to the
   first field the flight model sets (the clock, the generators, the object list; the player's id, kind, side, flags,
   health and its place on the runway); every mission and track of the game folder loads. Docs: `sim.md` (new, its
   line in `docs-index.md`), `app.md`, `trace.md`, `verification.md`, `build.md`.
5. **The track played** (`sim`): the step records at their clock: the keys through the key handler's part of the
   simulation (the switches, the throttle's detents, the master modes, the autopilot's keys, the player's commands,
   the quit; the view and sound keys left to the picture), the controls and the look angles each step; the end at the
   last record or the track's own quit, and a flight the game ends. Checked: `AIR1` gives its reference's count of
   steps and its end, and the controls as given at every step; unit tests of the key handler's effects. Docs:
   `sim.md`, `mission.md`.
6. **The ground under the aircraft** (`data`, `sim`): the map's blocks in `MAP.LBB` and `MAP0.LBB` (their names, the
   coarse heights, the mesh items), the ground's height under a point and the coarse height of a region. Tests: blocks
   written by the tests, damaged ones too; locally every block of both maps reads; the height at the points the
   references' player flew over equals the recorded `player` ground height wherever the original refreshed it
   (step 2). Docs: `map.md` (new, its line in `docs-index.md`), `data.md`.
7. **The player's flight model, the older mode** (`sim`): the player's 1/16 s step: the atmosphere (the weather
   record or the default), the constants and the tables by Mach read from `FSIM.LBB` at their places, the regimes (on
   the ground, flight, slow, falling, departure, the Cobra, destroyed), the engines and the fuel, the controls with the
   trims and the autopilot, the switches' travel, the mass and the stores' drag, the ground effect, the take-off, the
   older move once a step; the original's slips kept; of the avionics only what `AIR1` reaches and the trace sees (the
   rest M6c). Checked: `AIR1` the same as its reference at every step and field (`trace-diff` exit 0, no noise):
   `sim-AIR1` whole, M3's first gate. Docs: `flight-model.md` (new, its line in `docs-index.md`), `sim.md`, `data.md`
   "FSIM.LBB as data".
8. **Live flight in the air** (`sim`, `app`): a mission flown live as `FM15` (the branches that check the version, in
   the reading and the loading), the player's 128 Hz step (the fine pose and position, the turn by the rates, the
   correction step) split around the objects' step by the given split, the keyboard's controls (the stick keys'
   growing steps, the throttle keys), the seed given; where the keyboard's controls are read (per step or per picture)
   found and documented. `reborn --game <folder> --mission <file> --headless --trace <file> --steps <n> --seed <n>
   --split <n> [--keys <script> | --controls-from <trace>]` (the script as the recorder's). Checked: `T_FREEF_TURNS`
   the same at every step, `sim-T_FREEF_TURNS` whole. Docs: `flight-model.md`, `sim.md`, `app.md`.
9. **Live take-off**: the ground under the 128 Hz step, a live mission's place on the runway, the throttle's
   detents, the gear raised, the climb and the altitude held. Checked: `T_FTOFF_CLIMB` the same at every step,
   `sim-T_FTOFF_CLIMB` whole. Docs: `flight-model.md`, `sim.md`.
10. **The clock** (`sim`, `app`): the time loop as the original computes it from the clock (the steps due, the split
    from the time past the last step, the picture's period and its levels, a late picture's lateness, accelerated
    time, the pause), the clock's advances an input and never read by the simulation (`architecture.md` "Time"). And
    what the simulation reads that the picture writes (the drawn poses moved ahead, the controls if read per picture),
    found by reading the original and documented; where such a value exists, the pictures' moments are part of the
    clock's input, headless a picture after each step (the original at the normal speed). Checked: a live flight the
    original flies with its own split, the recorder writing each step's time, replayed from that time: the same splits
    and the same state at every step; one advance sequence replayed headless and with irregular pictures: equal traces.
    Then `decisions.md` "Waiting for Marek" 2 confirmed with Marek; live flight follows it. **`GENERAL5`** (one
    missile's pose differs at 4 and 8 times, `verification.md` "Recording a reference" 7): its cause named here if the
    reading finds it; checked in M6c when missiles fly: `GENERAL5` at the normal speed as a reference, and an 8-times
    run reproduced from its recorded picture moments. Docs: `sim.md`, `architecture.md` "Time", `verification.md`,
    `decisions.md`.
11. **The same trace everywhere, and the phones' budget**: the headless simulation as a program of its own on Symbian
    (B and A; the game's files read from the memory card, the trace written there and compared on the PC); the three
    flights in EKA2L1 and on the E7 and the 808, on Windows x64 (Debug and Release) and Linux (GCC, Clang): every trace
    equal to its reference; the worst step of each flight timed on the phones against the budget (`architecture.md`
    "The budgets"); the `sim-*` tests in `tools/check.sh`. Docs: `build.md`, `verification.md` "Determinism across
    builds", "Performance".
12. **Once on a Mac**: `core`, `data`, `sim` and their tests built with Apple Clang for ARM64, the three flights' traces
    the same: the first check of Apple's compiler before M7. Needs a Mac on the network (`setup.md` "macOS, iPadOS,
    iOS"); without one it moves to M7. Docs: `build.md`, `setup.md`.

Each step updates the docs of what it builds, the facts of the original it implements included (the loop, the
missions, the flight model; `.claude/rules/original.md`); each new portable test also runs on Symbian (`build.md` "The
tests"); a change in `sim` runs the `sim-*` tests before it lands.

Done when `AIR1`, `T_FREEF_TURNS` and `T_FTOFF_CLIMB`, played or flown headless, give their references' state at every
step and field (`trace-diff` exit 0, no noise) on Windows x64, Linux and ARM (Symbian B and A in EKA2L1 and on the E7
and the 808); every mission and track of the game folder loads; the live split is decided in `decisions.md`; the worst
step of those flights on the E7 fits the budget; and the `sim-*` tests run in the local check (M3's gate).

## M4: the classic renderer (flat)

What is there from M3: the player's flight the same as the original's at every step, headless in every program
(`sim.md`); `World::runFrame` with the clock's advances as its input and the pictures' pacing (`FrameClock`); the
palette, the pictures (the cockpit's, `sun.img`, `htan.img`) and the fonts converted (`pictures.md`); the map's blocks
read whole with their tiles' items and meshes (`map.md`); the object kinds and their models' names (`data.md` "The
object kinds"); `render/classic`'s frame presenter and the data viewer's capture (`render-gl.md`, `app.md`); the
recorder on this machine and the references in `REBORN_TRACES_DIR`. What the picture needs that the simulation does not
(**read**): the models of `SHPLIB.LBB`, the time of day's keys in `FS.LBB`, the sky's and the ground's colour tables, the
cells' objects of the map blocks (the buildings, the airfields), the HUD's layout `hsu27hud.dat`. What the reference
flights meet: all three by day with the player alone; `AIR1` over `MAP0.LBB` in the older mode, whose drawn poses the
original predicts up to 20 ms ahead by the wall clock (so its frames are recorded with the prediction off); the live
flights over `MAP.LBB`, `T_FTOFF_CLIMB` from a runway among the airfield's buildings.

How the frames are compared (`verification.md` "Frames and the debriefing"): 8-bit frames index for index at chosen
steps, each reference frame recorded twice and the pixels the two runs disagree on left out (the frame's noise); in M4
the 3D world inside the view's rectangle, not the cockpit, the HUD and the status line drawn over it; the frame's
palette on its own. Two layers place a difference: the 2D primitives the 3D pipeline gives the rasteriser (the
polygons with their corners, colours and fill modes, in the original's order) and the pixels the rasteriser makes of
them.

The steps (1, 3, 4 and 6 do not depend on each other and can go at once; 2 needs 1, and 3 closes with 2's frames; 5
needs 2 and 4; 7 needs 3, 5 and 6; 8 needs 7; 9 needs 3, 4 and 5 and can go beside 7 and 8; 10 needs 8 and 9; 11 needs
8):

1. **The frames' files and `tools/frame-diff`** (`data`, `tools/`): a reference frame's format: the 8-bit frame (640 x
   480 frame indices) and its 256 colours; the picture's inputs (the flight's step and time, the picture's number since
   the flight began, the view and its rectangle, the camera's pose and corners, the time of day's state the picture
   drew with: the sun's direction and light, the ambient light, the camera's flags and the step they were refreshed
   at; the drawn poses' prediction); optionally the 3D world's frame before the 2D overlay and the 2D primitives the
   scene gave the rasteriser (each call with its arguments and the drawing state: the colours, the fill mode, the
   pattern, the clip rectangle, the view centre); a manifest per flight naming its frames. The reader and writer as
   portable code in `data` (the recorder, `reborn` and the Symbian program share them); the frame as an 8-bit BMP with
   its palette, so any viewer shows it. `tools/frame-diff` compares two frames, or a frame with the original's pair:
   the pixels that differ inside a rectangle and beyond the pair's noise, their count, the first, a picture of them;
   and two primitive lists item by item (the first that differs, with both). Tests: frames and lists written by the
   tests (equal, a pixel changed, a corner moved, an item missing, cut short, a wrong version, damaged). Docs:
   `frames.md` (new, its line in `docs-index.md`), `verification.md` "Frames and the debriefing", `data.md`, `build.md`.
2. **The reference frames** (the harness on this machine, not in this repository; what it records is Marek's choice,
   `decisions.md` once made): the recorder writes step 1's frames at the steps a manifest gives, the original as
   shipped in its software driver (classic flat, none of the shim's changes to the picture), the trace beside them as
   before. Recorded twice each: `AIR1` (the prediction off), `T_FTOFF_CLIMB` and `T_FREEF_TURNS`, every 80th step (5
   s), in the views they fly in, and the same again in the outside view (F2 from the first step; a view changes no
   state). Checked: each flight's trace still equals its reference (neither the shim nor the view moves a step); each
   pair under `frame-diff`: every frame's noise counted, and a frame whose two runs differ in more than a few pixels
   looked into before it is a reference; kept beside the traces in `REBORN_TRACES_DIR` (never committed);
   `reference-frames-*` in `ctest` compare each pair. Docs: `verification.md` "Recording a reference", "The reference
   flights" (without the harness's code).
3. **The rasteriser** (`render/classic`, portable code): the original's 8-bit target (its size, stride, view centre and
   clip rectangle), the colours (the engine's colour + 10), the fill modes (solid, the two-colour patterns of 4 x 4 and
   8 x 8 anchored to the screen, the same with their clear bits transparent, the recolour), the polygon's fill (its
   edges' steps and rows, the 16-bit division's fault), the lines (clipped, both ends drawn), polylines and thick
   lines, pixels and markers, symbols and glyphs (the bits' order, the hot spot), text in a font, the pictures with
   their transparent runs (`pictures.md`'s forms), rectangles; the original's slips that change a pixel kept. It builds
   without GL (the frame presenter beside it, `build.md`). Checked: against the original's own routines run from the
   player's `FSIM.LBB` (x86, as M1 step 6), each with its drawing state set by the test, over millions of random calls
   (polygons of every shape, size and clip; every fill mode and pattern; symbols, texts, pictures); then each
   reference frame's primitives (step 2) drawn by this rasteriser give the original's 3D world's frame pixel for pixel
   (`frame-replay-*`): the first frames of this program compared. Docs: `render-classic.md` (new, its line in
   `docs-index.md`; the frame presenter moves there from `render-gl.md`), `build.md`.
4. **The picture's data** (`data`): the models (`SHPLIB.LBB`'s and the game folder's: the head, the vertices and their
   scale, the faces of each kind, the parts and their commands, the levels of detail, the shadow, the colours); the
   cells' objects of the map blocks (each entry's kind, place and heading; `map.md`'s class `0x2004`); the time of
   day's keys (`FS.LBB`'s `c*.bin`: the sun's light, the ambient, the sun's azimuth and elevation, the day's colours)
   and their table of times, the time windows of the camera's flags; the sky's bands, the ground's styles, the
   shading's colour ramps and the colours' brightness, the dots' symbols, the HUD's layout `hsu27hud.dat` (its places
   and glyphs); each from `FSIM.LBB` at its place or from `FS.LBB`. Tests: files written by the tests, damaged ones
   too; locally every model and key file of the game reads, and the cells' objects of both maps. Docs: `models.md`
   (new, its line in `docs-index.md`), `map.md`, `data.md` "FSIM.LBB as data", `pictures.md`.
5. **The views' cameras and the time of day** (`scene`, `sim`): the time of day as the original computes it every 8th
   picture (the keys interpolated, the sun's direction and light, the ambient, the day's colours in the frame's
   palette, the camera's flags by the time windows, the sun's fade and glare, the fade by the player's g, the cockpit's
   light and its pictures mapped again), kept in the simulation's frame, since the simulation reads the sun
   (`sim.md` "What the simulation reads from the picture"); headless from the refresh step a reference frame names.
   The frame snapshot (`architecture.md` "The simulation and the picture"); the drawn poses (predicted below `FM15`);
   the cockpit view F1 (the camera at the player's drawn pose and eye, its look angles from a track or the numpad's
   pan, kept for the simulation; its view rectangle and corners) and the outside view F2 (the object followed, its
   distance and direction, the numpad's commands, the camera kept above the ground); the other views M6e. Checked: at
   every reference frame the camera's pose, rectangle and corners, the time of day's state and the frame's palette
   equal the recorded ones; the data viewer's cockpit pages get the original's RGB in the kept colours too (M2's
   open point). Docs: `scene.md` (new, its line in `docs-index.md`), `sim.md`, `pictures.md`, `architecture.md` "The
   simulation and the picture".
6. **The camera and the 3D pipeline** (`render/classic`): the camera (its view, scale, half sizes and corners from the
   view's rectangle, its own transform from the pose's inverse, the distance and sphere tests), the transforms (a pose
   into camera space with its shift and unit, the eye in the model's frame, the vertices into 16-bit camera space,
   projected or not), the clipping and the projection (the outcodes, the edges cut against the planes in 16 bits, the
   corners projected), the draw pool and the draw list (its limits, the sort far to near as the original sorts, so
   items of equal depth keep its order), the draw items' kinds. A polygon the original would loop on for ever (fewer
   than 3 corners) is dropped and logged. Checked: each routine against the original's own (x86) over millions of
   inputs: the camera's preparation, a transform's, the vertices, the clipper with every outcode, the sort with equal
   depths. Docs: `render-classic.md`, `core.md` (math added there).
7. **The sky, the sun and the ground** (`render/classic`, `app`): the sky's and the ground's bands from the altitude and
   the horizon's dip, the sun's picture and glare, the tiles' tree around the camera (the levels, their reaches by the
   altitude, the culling), the tiles' polygons by their styles (the depth by the style, outline or fill by the detail),
   points, the meshes' near, far and low faces, the ground's dots; the map blocks the drawing reads kept apart from the
   simulation's (their shared cache's effect is M6's, `sim.md`). The first pictures of the simulation: `reborn --game
   <folder> --play <track> | --mission <file> --headless --pictures <folder> --picture-steps <manifest> [--view
   outside]` writes step 1's frames at the manifest's steps; `ctest`'s `frame-<flight>` (with the game and the
   references) draws them and compares them with `frame-diff`; it passes while no frame differs in more pixels beyond
   the noise than `tests/frames/<flight>.txt` allows, lowered as the steps land and never raised. Checked: every
   reference frame's primitives of the sky, the sun and the ground equal the recorded ones in their order (the
   objects' left out), and the frames with no object in view pixel for pixel. Docs: `render-classic.md`, `map.md`,
   `app.md`, `verification.md`, `build.md`.
8. **The models and the objects** (`render/classic`, `scene`): a model drawn (the level of detail by the distance, the
   faces of each kind, the colour word, the sun's and the ambient light into the ramps' shades, the shadow along the
   sun by day, the parts' tree with its commands and the moving parts from the object's state words: the player's
   gear, flaps and surfaces from `sim`; the nested shapes, the mirrored halves); an object near as its model, farther
   as a glyph, farthest as a pixel; the cells' objects at their places; the world's order of drawing (the objects, the
   sky and the sun, the ground, the objects drawn last). Checked: every reference frame's primitives equal the recorded
   ones; every reference frame's 3D world pixel for pixel wherever the two originals agree, in both views (`frame-*`
   with 0 allowed): M4's gate. Docs: `render-classic.md`, `models.md`, `scene.md`, `verification.md` "The gate by
   stage".
9. **The 2D overlay: the cockpit's picture, the HUD's basics, the status line** (`scene`, `render/classic`): the overlay
   list (lines, polygons, glyphs, texts and pictures in palette colours, in the original's 640 x 480 coordinates) drawn
   by step 3's rasteriser; the cockpit's picture by the look's pan, the world showing through its gaps; the HUD in the
   navigation mode from `hsu27hud.dat` (the mode's name, the heading tape, the speed, the altitude or the height above
   the ground, the pitch line, the aircraft symbol by the bank, the fixed symbols, the waypoint's circle and distance;
   none with the HUD's failure; the weapons' elements with M6c); the outside views' status line (the view, the side,
   speed, heading, altitude, climb, the time). Checked: the outside view's reference frames whole, pixel for pixel (the
   world and the status line); in the cockpit view the HUD's pixels (where the original's whole frame differs from its
   3D world's) and the cockpit picture's where no instrument lies (the instruments M6e). Docs: `scene.md`,
   `render-classic.md`, `pictures.md`.
10. **A flight in the window** (`app`, `platform`): `reborn --game <folder> --mission <file>` (or `--play <track>`)
    without `--headless`: the main loop gives `World::runFrame` the wall clock's advances paced as the original (its
    levels, at most 32 pictures a second; the pause when the window is left), the keys into the key queue by the
    original's key codes, one classic flat picture a frame shown at every refresh of the display (4:3, letterboxed),
    F1, F2 and the numpad, Escape and the end, F12 logged (modern comes in M5). `--trace` also writes the keys the
    window gave each step as the trace's scripted controls. Checked: a flight flown by hand replays headless from its
    trace (`--controls-from`) to the same trace (our live split 0, `decisions.md`); a window flight given a key script
    (`--keys`, `--frames`) gives the same trace as headless (`verification.md` "The independence of the simulation");
    `T_FREEF.MIS` and `T_FTOFF.MIS` flown by hand (the take-off, turns, F1 and F2) and their captures looked at beside
    the original's. Docs: `app.md`, `platform.md`, `architecture.md` "Time", `verification.md`.
11. **The same frames everywhere, and the phones' time**: the headless pictures on Windows x64 (Debug and Release),
    Linux (GCC, Clang) and Symbian B and A (the Symbian headless program writes its frames to the memory card; EKA2L1,
    the E7, the 808), and once on the Mac when it is connected: every frame equal to the reference's; the classic
    frame's time (the 3D world, the overlay) on the E7 and the 808, the slowest and the average over the reference
    frames, recorded beside the simulation's step (what classic flat costs there decides how it runs on Symbian in
    M8); the `frame-*` tests in `tools/check.sh`. Docs: `build.md`, `verification.md` "Determinism across builds",
    "Performance", `architecture.md` "The budgets".

Each step updates the docs of what it builds, the facts of the original it implements included (the rasteriser, the
pipeline, the models, the time of day, the views; `.claude/rules/original.md`); each new portable test also runs on
Symbian (`build.md` "The tests"); a change in `sim` runs the `sim-*` tests, a change in `scene` or `render/classic` the
`frame-*` tests, before it lands.

Done when the reference frames of `AIR1`, `T_FTOFF_CLIMB` and `T_FREEF_TURNS` (every 80th step, in the views they fly
in and in the outside view, each recorded twice), drawn headless by classic flat, have the original's 3D world pixel
for pixel inside the view's rectangle wherever the two runs of the original agree (`frame-diff`: no pixel beyond the
noise; the cockpit and the HUD drawn over it not compared), with the frame's palette and the outside view's status
line the same; the same frames on Windows x64, Linux and Symbian (B and A in EKA2L1 and on the E7 and the 808), the
classic frame's time on the phones measured; `reborn --game <folder> --mission T_FREEF.MIS` flies live in a window
with the keyboard in classic flat (F1 with the cockpit's picture and the HUD's basics, F2) and its trace replays the
same headless; and the `frame-*` tests run in the local check (M4's gate).

## M5: the modern renderer

- The GL layer, 3D at full resolution, 16:9, the cockpit panel centred, the HUD as vectors; F12 cycles modern and
  classic flat.
- Smooth motion: both ways measured (`architecture.md` "Time"), one chosen and recorded in `decisions.md`.
- A longer terrain view distance than the original's (Marek, 2026-12-20): the map's tiles and meshes drawn farther
  out, with a setting; the picture only (its own map blocks, apart from the simulation's), classic modes unchanged.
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
