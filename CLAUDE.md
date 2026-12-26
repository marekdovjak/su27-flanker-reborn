# Su-27 Flanker Reborn

A new program that does what *Su-27 Flanker SCE 1.5* does, written anew, public under MIT. One application: the
simulator, its menu and its mission editor (its first part). Windows 11 first, then macOS, iPadOS and iOS, Symbian
Anna/Belle, later Android. The simulation faithful to the original step by step; the picture modern, with the
original's look at F12. The player's own game data are required and never in the repository.

**Status: M6a, the world, done (2026-12-22): the ground units, ships and still objects placed, the units' sensors and the sides' contacts, the AI aircraft flying their routes, take-offs, landings and formations, trails; the engine's sound and the outside views by the mouse came before it. In work since (2026-12-22): M6c, avionics and weapons with M6d's hits on the ground (the weapons released and flying, the seven attack demos the same as the original at every step; drawn and heard in both renderers, the views F5 and F7), M6d, aircraft hit and destroyed, the ejection seat, the debriefing (drawn and heard too), M6e, the cockpit's instruments and lamps in both renderers, the views F3, F4, F6 and F8, the map F10 and the clock F11, the radar screen in both renderers (its frame, map and markers, and what its camera
draws of the world: the modern one with more detail than the original's). M6b, the computer's opponents (the ground units' fire, the AI aircraft's air combat, missile defence and attacks on the ground, the AWACS, the tail gunner, the player's attack orders and the wingmen's radio, every branch by the file's version checked; their picture in both renderers: the units' antennae aimed, the turret, the view F9, the radio's boxes). M6f since 2026-12-23: the joystick (its calibration, the original's controls, SDL's device), classic smooth (the scene's choices under the original's OpenGL driver, checked by x86; drawn through the GL layer with the map's polygons cut convex as the original's driver reads them, F12 cycling modern, classic flat and classic smooth; the other platforms next). M6g since 2026-12-24: every track of the game (124) played and every mission (221) flown headless, the 102 tracks without a reference recorded and compared (61 whole); its steps fix the first differences, record the missions live and write our own flights as tracks. R1, the first version for Windows (0.1.0), made 2026-12-25 with its video; the release and the upload are Marek's. M5, the modern renderer, done (2026-12-21): 3D at the window's resolution and refresh rate in any aspect, a z-buffer and antialiasing, the ground and the objects farther and finer than the original's (settings; 1 gives the original's), smooth motion by prediction, the cockpit scaled to the height with its sides and the HUD as vectors, F12 between modern and classic flat at the next refresh; 144 Hz held fullscreen; the same picture in OpenGL ES 2.0; its portable code tested on Linux, the Mac and Symbian A and B. A demo-track player on Symbian plays the game's tracks on the E7 and the 808 at the original's pace. M4, the classic flat renderer (every reference frame's 3D world the same as the original's pixel for pixel), M3, the headless simulation (the player's flight the same as the original at every step), M2 and M1 done before. M0 decided: Symbian builds with symbian-platform (B), GCC 14.2 (A) as the second build, C++20.** Start with `.claude/docs/brief.md` and
`.claude/docs/architecture.md`; the order of the work: `.claude/plans/roadmap-plan.md`; decisions and what waits for
Marek: `.claude/docs/decisions.md`. Where an area's knowledge lives: `.claude/rules/where-to-look.md` (always loaded).

## Areas (planned)

| Area | Folder | Doc |
|---|---|---|
| Types, x86 arithmetic, fixed-point math | `src/core/` | `core.md` |
| The game's files and formats; the state trace | `src/data/` | `data.md`, `lbb.md`, `pictures.md`, `trace.md`, `debriefing.md` |
| The simulation | `src/sim/` | `architecture.md`, `verification.md` |
| Views, frame snapshot, 2D overlay | `src/scene/` | `architecture.md` "The simulation and the picture" |
| Renderers (classic flat and smooth, modern, GL layer) | `src/render/` | `architecture.md` "The renderer and OpenGL", `render-classic.md`, `render-gl.md` |
| Sound | `src/audio/` | `architecture.md` |
| Window, input, files, sound output | `src/platform/` | `platform.md` |
| The executable | `src/app/` | `app.md` |
| Tests, the reference flights, the gate | `tests/` | `verification.md`, `build.md` |
| The comparison of two traces | `tools/trace-diff/` | `trace.md` |
| The recorded frames and their comparison | `src/data/Frame*`, `tools/frame-diff/` | `frames.md` |
| The project's page (GitHub Pages) | `docs/` | `website.md` |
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
