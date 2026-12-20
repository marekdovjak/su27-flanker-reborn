# Su-27 Flanker Reborn

A new program that does what *Su-27 Flanker SCE 1.5* does, written anew, public under MIT. One application: the
simulator first, the menu and the mission editor later. Windows 11 first, then macOS, iPadOS and iOS, Symbian
Anna/Belle, later Android. The simulation faithful to the original step by step; the picture modern, with the
original's look at F12. The player's own game data are required and never in the repository.

**Status: M4, the classic flat renderer, done (2026-12-20): the original's software rasteriser, 3D pipeline, sky, ground, models and objects, the cockpit's picture, the HUD's basics and the status line; the 3D world of every reference frame the same as the original's pixel for pixel, the frames the same on Windows, Linux, the Mac, Symbian A and B and both phones; a mission flies in a window and replays headless. M3, the headless simulation (the player's flight the same as the original at every step), M2 and M1 done before. Next: M5, the modern renderer. M0 decided: Symbian builds with symbian-platform (B), GCC 14.2 (A) as the second build, C++20.** Start with `.claude/docs/brief.md` and
`.claude/docs/architecture.md`; the order of the work: `.claude/plans/roadmap-plan.md`; decisions and what waits for
Marek: `.claude/docs/decisions.md`. Where an area's knowledge lives: `.claude/rules/where-to-look.md` (always loaded).

## Areas (planned)

| Area | Folder | Doc |
|---|---|---|
| Types, x86 arithmetic, fixed-point math | `src/core/` | `core.md` |
| The game's files and formats; the state trace | `src/data/` | `data.md`, `lbb.md`, `pictures.md`, `trace.md` |
| The simulation | `src/sim/` | `architecture.md`, `verification.md` |
| Views, frame snapshot, 2D overlay | `src/scene/` | `architecture.md` "The simulation and the picture" |
| Renderers (classic flat and smooth, modern, GL layer) | `src/render/` | `architecture.md` "The renderer and OpenGL", `render-classic.md`, `render-gl.md` |
| Sound | `src/audio/` | `architecture.md` |
| Window, input, files, sound output | `src/platform/` | `platform.md` |
| The executable | `src/app/` | `app.md` |
| Tests, the reference flights, the gate | `tests/` | `verification.md`, `build.md` |
| The comparison of two traces | `tools/trace-diff/` | `trace.md` |
| The recorded frames and their comparison | `src/data/Frame*`, `tools/frame-diff/` | `frames.md` |
| CMake, presets, third-party code, style | `CMakeLists.txt`, `cmake/`, `third_party/` | `build.md` |

## Working rules

- **The original program and its data** (`.claude/rules/original.md`, always loaded): no code of the original in the
  repository; the original's tables read from the player's files; the game's files never committed; the facts the
  code implements documented here.
- **The simulation stays faithful**: the original's numbers and order of operations; a change that can move a track's
  state runs the gate of the current stage; a deliberate deviation only behind an option (`.claude/rules/core-code.md`).
- **The docs stay true**: a change of the code updates its docs in the same step. The hooks name a file's docs when
  you open it and stop the end of a turn once when sources changed and no doc did.
- **Repository files in English**; the conversation with Marek in Slovak.
- **Commits**: locally, after each finished step; never a push, never a change of remotes (Marek pushes).
- **Local notes** of this machine (`.claude/rules/local-*.md`, `.claude/local/`) are not in git; never copy from
  them into a tracked file.
- **Related**: `../su27-flanker-sce-remastered` (MIT): the shim that runs the original on Windows 11, Marek's own
  renderer; its docs describe the original's insides.
