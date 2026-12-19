# Verification: how "faithful" is measured

## Overview

The simulation is faithful when it gives the original's results on the same input, step by step, in both of the
original's modes of time. The judge is the original program itself, run by a harness on the developer's machine (the
oracle; not part of this repository). Status: **planned**; the oracle is defined in M2, before the simulation's code
(`.claude/plans/roadmap-plan.md`).

## Scope

Owns: the original's two modes of time as far as checking goes, the reference flights, the oracle (its trace's format
and `tools/trace-diff`: `trace.md`), frames and the debriefing, the independence of the simulation, record and replay, the gate by stage, determinism
across builds, CI and local tests, performance. Does not own: what the simulation computes (the area docs), the
libraries and the time loop's design (`architecture.md`).

## Key Files

- `tests/unit/` — the unit tests (doctest), one program for every library; each library's tests in its doc
  (`core.md`, `data.md`, `lbb.md`, `pictures.md`), the build of them in `build.md`.

The trace's format, its code and `tools/trace-diff`: `trace.md`. Planned: `tests/tracks/` (the reference flights),
`tests/data/`.

## The original's two modes of time

A mission or track file starts with its version: `FM10`, `FM11`, `FM12` or `FM15`. A mission started live is `FM15`
whatever its file's version (**read**). The 1/16 s step of every object runs in every version: for the player's
aircraft the atmosphere, the flight regimes (lift, drag, thrust, the angle of attack), the engines and the controls
(**read**). The version changes two things (**read**):

- **How motion is integrated**:

  | Version | The aircraft and the other moving objects | Replays exactly |
  |---|---|---|
  | `FM10`, `FM11`, `FM12` | one older-style move per 1/16 s; no 128 Hz steps | the demos yes (**verified** 2026-12-15); on most `FM11` tracks of `New missions` only the player (below) |
  | `FM15` (every live flight) | 8 moves of 1/128 s per 1/16 s step | only with the split fixed (below; **verified** 2026-12-17) |

- **Branches that check the version**: parts of the AI (an AI fighter's use of its own radar), of the air defence,
  of the radar's lock and of the mission's reading behave differently from `FM11`, `FM12` or `FM15` on.

- **The split of the 128 Hz steps**: between two objects' 1/16 s steps there are always 8 flight-model steps; how many
  of them run before the objects' step is the 1/128 s part of the time past the last whole step (**read**). With every
  picture on time the clock moves by whole picture periods and two runs of the original split alike at every step; a
  late picture moves the split, and from that step the world differs (**verified** 2026-12-17). A track records the
  controls, not the split.
- **A live flight that replays exactly**: the split forced, the random seed fixed (a live mission takes it from the
  system clock, **read**) and the keys given per step: two runs of the original agree at every step, also with the
  machine loaded (**verified** 2026-12-17, calm flight, AI combat, ships and air defence, AI landing).
- **`New missions`' world differs from itself**: on most `FM11` tracks there two runs of the original differ in the
  other objects' state (effects and projectiles first); the player's state never (**verified** 2026-12-17, the cause
  not known).
- **A track cut short** (the game ended during the recording) plays back only part of its steps in the original
  (**verified** 2026-12-17).
- **The pictures of older files**: below `FM15` the original draws every object up to 20 ms ahead of the simulation by
  the wall clock (**read**). The simulation is not touched; frames are compared with that prediction off on both
  sides.
- **The files on the CD** (checked 2026-12-17): the 22 demo tracks are `FM10`; the `New missions` folder holds 96
  tracks (7 `FM10`, 87 `FM11`, 2 `FM12`) and 208 missions (205 `FM10`, 3 `FM15`). **No track on the CD tests the 128 Hz
  motion of live flight nor the branches only `FM15` takes**: the demos alone can pass while live flight is wrong. The
  demos do test the 1/16 s step, the flight regimes included.

## The reference flights

All local: they need the game's data and the original. Never committed.

| Set | What it is | Mode |
|---|---|---|
| Demos | the 22 demo tracks of the CD | older (`FM10`) |
| New missions | the 96 tracks of the CD's `New missions` folder: the player's state; the other objects only where two runs of the original agree | older (`FM10`..`FM12`) |
| Live | missions flown by the original under the harness with keys per step, a fixed seed and a forced split | `FM15` |
| Vectors | single routines of the original, input to output, recorded while the original runs (the 128 Hz step first, recorded in live flight); exact whatever the wall clock does | both |

The live set grows with the simulation: a few calm flights first (take-off, cruise, turns, landing), then combat.

## The oracle

Defined in M2 before any simulation code, so that a first difference is never a doubt about the measurement. The
format is specified in `trace.md` (version 1, M2 step 5); the recorder writes it from step 6.

- **A neutral state trace**, versioned: a head with the trace format's version, the flight (track or mission and the
  scripted controls), the mode and the program that wrote it. Then one record per 1/16 s step. Binary, the fields'
  names and types listed once in the head, so a field is found by its name and new ones can be added
  (`trace.md`).
- **When**: at the end of each 1/16 s step, after the objects' steps, the removals, the messages and the step's
  remaining 128 Hz steps; before anything is drawn.
- **What**: the step number, the simulation's random generators, the object list in its own order (an order that
  differs is a difference), and for each object a named set of fields (id, kind, side, flags, position, pose, speed,
  damage, ...). Named fields, not raw bytes: this program's data layouts are its own.
- **The generators**: their seeding is part of the flight's start (the mission head's time stamp, **read**) and is
  checked in the first record.
- **The `FM15` split**: each record also holds how many of the step's 128 Hz steps ran before the objects' step; the
  references are recorded with it forced. The replay takes it as input.
- **An incomplete run** (it ends early, faults out, hangs) fails at the last step it reached; a trace shorter than the
  reference differs at its end.
- **The original's repeatability**: every reference is recorded twice. A field that differs between the two runs is
  that flight's noise and is not compared (the flight's noise list, `trace.md` "The noise list"); a flight whose state
  differs between the two is not a reference.
- `reborn --game <folder> --play <track> --headless --trace <file>` (**planned**, M3) writes the same trace;
  `tools/trace-diff` names the first step, object and field that differ, with both values (`trace.md` "trace-diff").

## Frames and the debriefing

- Classic flat makes 8-bit frames; they are compared pixel by pixel with the original's frames at the same steps,
  wherever two runs of the original agree with each other. The count of differing pixels is reported, not only "equal
  or not".
- The chase view moves by the wall clock between pictures (**read**): its frames are compared only where the two
  originals agree.
- What is compared grows with the milestones: in M4 the 3D world (terrain, models, sky) with the cockpit and the HUD
  masked; whole frames once M6 has drawn everything.
- The debriefing (`debrf.tmp`) is compared byte by byte.
- The first frames compared (M2, by hand, `pictures.md`): the original's 8-bit frame with its start picture and with
  the cockpit by day against the data viewer's pages; in `ctest` the viewer's capture is compared pixel by pixel with
  the converted picture (`app.md` "Tests").

## The independence of the simulation

The simulation's input is the mission, the controls of each step and the clock: when the program advances it and by
how much. With the same input the state is the same whatever draws it. A permanent test replays one recorded clock
sequence through: headless; each renderer; F12 switched during the flight; sound off; irregular drawing times. All
traces must be equal.

## Record and replay

A flight recorded by this program and played back by it gives the same trace. In the older modes the track is enough.
For `FM15` the split must be the same too: how, `decisions.md` "Waiting for Marek" (leaning to a fixed split in live
flight, confirmed in M3).

## The gate by stage

A change that can move the simulation's state lands only after the gate of the current stage passes. What once
passed stays in the gate.

| From | The gate |
|---|---|
| M1 | `core`'s unit tests: the x86 arithmetic at its limits (overflow, shifts, division faults), the fixed-point math against the original's own routines (`core.md` "Tests") |
| M2 | the data tests: readers and converters, damaged and truncated files; the oracle's reference traces agree with themselves |
| M3 | the first demo track and the first live flight: the state at every step, on x64 and on ARM |
| M4 | the frames of M4's comparison |
| M5 | the independence tests |
| M6 | each part's reference flights as it ends; at the end every set |

## Determinism across builds

The vectors and the headless traces give the same results in Debug and Release, with MSVC, Clang and GCC, on x64 and
ARM: the phones' ARMv5/v6 (or the Symbian emulator) at M3, M4 and M6, ARM64 on the Mac from M7.

## Local checks

No CI for now (`decisions.md`, 2026-12-18): the development machine runs every check before a commit that changes
code.

- **`tools/check.sh`** (Git Bash on Windows; `build.md` "The local check"): the builds and the unit tests on
  Windows (MSVC x64, Debug and Release), Linux in WSL (GCC and Clang, x64) and Symbian B in EKA2L1; with `--vm` also
  Symbian A. The phones (`--phone`) only after large steps, such as the end of a milestone, or when only a phone can
  show it.
- **Needs the game**: the reference flights, the frames, the recorded vectors, performance. The tests that need them
  are skipped without them; the game folder is given to CMake as `REBORN_GAME_DIR` (`build.md`). Tests without the
  game use only files they write themselves.
- **CI later** (GitHub Actions, public, no game data): when others send pull requests or a platform needs machines
  this one has not.

## Unit tests

- Tests first: the expected values of a routine (`core`'s fixed-point math, a converter, a step of the simulation)
  are recorded from the original, input to output, and the new code is written to pass them. The recorded values are
  local material of the developer's machine.
- Where a routine stands for the CPU's own arithmetic (`core`'s x86 layer), the CPU itself is the reference: on
  Windows x64 the tests run the same instructions in assembly and compare (`core.md` "Tests").
- Where a routine of the original stands alone (no state, no calls into the rest but its allocator, which the test
  points at its own), the original itself is the reference: on Windows x86 the test maps the player's `FSIM.LBB` into
  its process (sections and relocations, no entry point, no imports), calls the routine with the same arguments and
  compares, over every input or millions of
  them (`tests/unit/fsimcode/`; `core.md` "Tests"). Nothing is recorded or kept: the comparison runs each time.
- Format readers against small files written by the tests themselves, damaged ones included (truncated, offsets out
  of range, sizes over the limits, wrong versions): a clear error, never a read out of bounds. The real files only in
  the local data tests.

## Performance

- **Reference machines**: the slowest target phone (an ARM11 at 680 MHz), a faster one (1.3 GHz), a Windows PC.
- **Measured**: the time of one 1/16 s step of the simulation (the worst over a flight, headless), the frame time of
  each renderer, the peak memory.
- **Budgets** for the phones are set in M0 from measurements there and checked at M3, M4, M6 and M8.
