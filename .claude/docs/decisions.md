# Decisions

## Overview

Marek's decisions that shape the project, with their dates, and what still waits for him. A decision is a rule the
work keeps until Marek changes it; the details live in the docs linked.

## Scope

Owns: what was decided, when and why, and what is still open. Does not own: the details of each area (the area docs).

## Key Files

None.

## Decided

| Date | Decision |
|---|---|
| 2026-12-17 | **Public under MIT; no code of the original program in the repository.** This project's code has its own names, structure and layouts, written to the original's behaviour; the original's tables are read from the player's `FSIM.LBB`; the game's files are never committed. The README says only what is true: "No code of the original program is in this repository." (`.claude/rules/original.md`) |
| 2026-12-17 | **The facts the code implements are documented here**, publicly, as facts about the original program. |
| 2026-12-17 | **The reference is SCE 1.5**: `FSIM.LBB` and `SU27.EXE` with the SHA-256s of the shim's knowledge base (`docs/knowledge-base.md`). |
| 2026-12-17 | **The simulation faithful, the picture modern.** The original's rates and precision are kept (`brief.md` point 1). |
| 2026-12-17 | **Both of the original's looks** as classic modes: flat (software) and smooth (OpenGL 1.1). F12 cycles modern, classic flat, classic smooth. Smooth after flat. |
| 2026-12-17 | **Classic flat before modern**: it proves the 3D pipeline against the original's frames and runs without GL. |
| 2026-12-17 | **One application** for the simulator and the editor; the mission editor later; first a flight started from the command line. |
| 2026-12-17 | **Platforms**: Windows 11 first; then macOS, iPadOS, iOS; Symbian Anna/Belle; Android after Apple and Symbian. |
| 2026-12-17 | **The original's formats** read and written through packed structures, turned into the program's own where a platform needs it, no forced hacks. |
| 2026-12-17 | **Static libraries** by area, one executable; no DLLs. |
| 2026-12-17 | **The GL base of OpenGL ES 2.0** (GLSL ES 1.00): desktop GL 3.3 core on Windows, GL 4.1 on macOS while Apple keeps it, then ANGLE over Metal; ANGLE on iOS; GLES 2.0 on Symbian. |
| 2026-12-17 | **The cockpit in 16:9**: the panel scaled to the height and centred, the world on the sides, the HUD and the instruments as vectors at full resolution; the classic modes stay 4:3. |
| 2026-12-17 | **The original's bugs whose fix changes the simulation**: the faithful game by default; each fix later only as an option, off by default, recorded in the track's head. |
| 2026-12-17 | **The AI setup**: the knowledge base in `.claude/docs`, the rules in `.claude/rules`, the plans in `.claude/plans`, hooks that name a file's docs and ask for the docs after a change of the sources, `CLAUDE.md` for Claude and `AGENTS.md` for Codex. Repository files in English, the conversation in Slovak. |
| 2026-12-17 | **Agents commit locally after each finished step**; never a push, never a change of remotes. |
| 2026-12-18 | **Symbian's toolchain** (M0): **B, symbian-platform** (Clang 23, libc++, CMake, in WSL or on Linux) builds the game for Symbian; **A, GCC 14.2 with the Belle SDK** (the Windows 7 VM) stays as the second build that keeps the core free of one compiler. Reasons: B needs no VM, builds through CMake, has nearly all of libc++, runs about 20 % faster and brings EKA2L1. Its known limits: young (0.3.0), `operator new` at most 16 MB, the 808 debugs it only from an unsigned package, no `std::sort`, larger packages, leaves out of system code not yet examined (`architecture.md` "Building for Symbian"). |
| 2026-12-18 | **The language: C++20** everywhere; the core's standard headers only those both A and B have (the allow list in `architecture.md` "The language and the rules of the code"); no `<cstring>` and no `<cmath>` in the core: its own copy and its own math. |
| 2026-12-18 | **Debugging on Symbian** from the console: `coda.py debug` (CODA over WLAN) and `RDebug` logs; EKA2L1 with the player's own phone's firmware for runs without a phone. |
| 2026-12-18 | **No CI for now; one local check instead.** While Marek works alone and the agents run the tests, `tools/check.sh` runs every build and test of the development machine before a commit that changes code (Windows MSVC, Linux GCC and Clang in WSL, Symbian B in EKA2L1; Symbian A in the VM with `--vm`). The phones only after large steps (the end of a milestone) or when nothing else can show it. CI (GitHub Actions) when others send pull requests or a platform needs machines this one has not (`verification.md` "Local checks"). |
| 2026-12-18 | **The phones' budgets**: the simulation in a thread of its own with the stack and heap it asks for (about 256 KB of stack, the heap it needs up to 64 MB); the CPU is plentiful (thousands of objects a step); the E7's GPU is the limit (about 4 whole screens in a 60 Hz frame): little overdraw there, or 30 frames a second (`architecture.md` "The budgets"). |
| 2026-12-19 | **The recorder of the references** (M2): Marek's own harness on the developer's machine, outside this repository, extended to write this project's trace format with the portable trace code of `data`. It already forces the `FM15` split, fixes the random seed and gives keys per step. The addresses and layouts of the original's state stay out of the public repository; only this machine records references for now. A recording mode in the public shim later, if others ever need to record (`verification.md` "The oracle"). |
| 2026-12-19 | **The trace** (M2): binary, versioned, the names of the fields listed once in the head; `tools/trace-diff` prints any step as text. The reader and writer in `data`, shared by the simulation and the recorder. The references: the simplest demo track, a demo track with AI, two calm live flights with scripted controls (a take-off and climb, a cruise with turns), the `FM15` split forced to 0 and the seed fixed, each recorded twice; kept as local material in a folder given to CMake (like `REBORN_GAME_DIR`), never committed. |
| 2026-12-19 | **M3's questions**: the fixed split of our own live flights is **0** (all eight 128 Hz steps before the objects, as the references are recorded), confirmed after M3 step 10 (below); the Mac check (M3 step 12) stays in M3, Marek connects a Mac; the game's files may be copied to the E7's and the 808's memory cards for the simulation's runs there (never into the repository). |
| 2026-12-19 | **The simulation's rates as parameters**: the original's rates by default and in every reference (the world, the AI and the older modes once per 1/16 s; the player's flight model eight times a step, 128 Hz, in live flight), but the code keeps them as named parameters of the time loop, not numbers spread through it, so that later an option can raise them (the AI's step up to the player's rate, the player's up to 256 Hz). Such an option is a deviation: off by default, recorded in a track's head (`.claude/rules/core-code.md`). Not built now; the per-step quantities that assume 1/16 s (speeds, timers, gains) are what such an option will have to scale. |
| 2026-12-19 | **Our own live flights: a fixed split of 0** (way (2) of the former "Waiting" item 2, confirmed after M3 step 10): all eight 128 Hz steps before the objects' step, as every reference is recorded, so every live flight replays exactly with no extra file and the simulation does not depend on the picture rate. The original's split from the clock stays an option (`--clock-from` replays a flight from its recorded times; `sim.md`). |
| 2026-12-19 | **M4's reference frames**: the three flights of M3 (`AIR1`, `T_FTOFF_CLIMB`, `T_FREEF_TURNS`) in the views they fly in and again in the outside view F2 (the same flights with another camera: the player's own model, its shadow, its moving parts checked too); dusk and night wait for M6. The recorder keeps with each frame the final 8-bit picture, the picture right after the 3D world (before the cockpit and the HUD) and the list of 2D primitives the original handed to its filling code, so a difference is told apart as the 3D pipeline's or the rasteriser's (`roadmap-plan.md` M4 step 2). |
| 2026-12-19 | **Where the original's drawing cannot be copied** (it writes outside its frame, or would loop forever on a degenerate polygon): the original's pixels inside the frame exactly; outside it clipped, a hopeless polygon dropped and logged once. Nothing of it is visible, so no option. The rasteriser's own limits (M4 step 3): a primitive whose division faults or whose loop would run 2^32 rounds or for ever dropped, at most 1,024 corners a polygon (`render-classic.md` "Where the original fails"). **Keys by position** (scan codes) as the original, on every keyboard layout; remapping with the menu (M9). Both as recommended for M4; Marek did not object. |
| 2026-12-20 | **The modern mode's terrain view distance longer than the original's**: the map's tiles and meshes drawn farther out (a setting), in the modern renderer only (M5); the classic modes keep the original's reach. A picture change only: the picture reads its own map blocks, apart from the simulation's, so no track's state moves. |
| 2026-12-20 | **The modern mode's objects drawn much farther and finer**: today's PCs handle far more, so in the modern renderer (M5) the objects (aircraft, ground objects, the cells' objects of every detail level) are drawn much farther out (the kind's draw distance times a multiplier), at their best model longer (the level of detail chosen by the size on the screen at the window's resolution and field of view, times a multiplier), and the original's object detail (`su27.ini`) drops none unless the player asks; with the terrain's distance, settings with high defaults on the desktop (lower ones per platform later, the phones in M8); 1 gives the original's reach and choice. A picture change only: the simulation, and what it reads from the picture (`sim.md`), stay the original's. |
| 2026-12-20 | **The modern mode's look** (M5): the world in the original's OpenGL driver's look by default (smooth shading, the meshes shaded by height, the sky's bands as gradients, the patterns as their colours' mix, haze at the distance), the flat original colours a setting; an object too small for its model drawn as a mark sized for the window (seen as far as in the original); the cockpit's picture with its edges smoothed (the shim's way), the HUD's letters as outlines traced from the original's; the default distances the farthest this PC holds at 144 Hz with room (step 11's measurement), with haze. **M5's extras first**: E4 (frame pacing for 144+ Hz and variable refresh), E6 (fades instead of popping), E5 (render scale, fixed resolution, full-resolution screenshots); the others later. |
| 2026-12-20 | **The map's edge in the modern mode**: past the map's last regions the simulation's ground is the sea at 0 m, so the smooth look draws the sea on to the horizon, in the haze, with no edge; the flat look keeps the original's edge. |

## Waiting for Marek

1. **Smooth motion**: decided after measuring both ways in M5 (`architecture.md` "Time", `roadmap-plan.md` M5 steps
   7 and 8). Measured (M5 step 8, `verification.md` "Performance"; the frames on the steps' moments): at 144 Hz off
   30 ms behind and the least even, interpolation 63 ms behind and even, another aircraft 36 pixels off where it is
   now, prediction 0 ms behind, the evenest, corrections up to 0.1 m and 0.7 degrees (9 pixels) as a roll begins or
   ends, another aircraft 6 pixels off; a key's effect 76 to 79 ms in every way.
2. **The world's rate** (Marek's candidates for the modern mode: the player and the world at 128+128 or 256+256
   steps a second, the original's 128+16 kept): measured as a model in M5 step 8 (every way within 4 to 9 ms behind,
   a key in 12 to 17 ms, so the choice in item 1 matters little there; the CPU's cost on this PC 1.7 and 3.5 times the
   original's, small); `--rates` exists for measurements only, the quantities a step not scaled to it (`sim.md` "The
   rates": a step of its own).
