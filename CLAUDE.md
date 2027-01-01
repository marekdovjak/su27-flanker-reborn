# Su-27 Flanker Reborn

A new program that does what *Su-27 Flanker SCE 1.5* does, written anew, public under MIT. One application: the
simulator, its menu and its mission editor. Windows 11 and macOS first, then Linux, iPadOS and iOS from the source,
Android, Symbian Anna/Belle. The simulation faithful to the original step by step; the picture modern, with the
original's look at F12. The player's own game data are required and never in the repository.

**Status (2027-01-01): version 0.6.2, for Windows 11, macOS and Linux.** Built, one line each in
`.claude/plans/roadmap-plan.md` "Done":

- the whole simulation (M0 to M4, M6a to M6g): every track of the game played and every mission flown headless, the
  tracks and 30 of the missions compared with the original step by step (`verification.md` "M6g's survey": where a
  track still parts from it);
- the three pictures: classic flat, classic smooth, modern (M4, M5, M6f); the sound, the joystick, the gamepad;
- the Mac, the iPad and the iPhone by touch (M7); the network game at home, with the original too (M10);
- the start menu, the mission editor, the debriefing's page and the encyclopedia (M9).

Next: what Marek left in the roadmap (the editor's box, the free look, little else). Built too: sharing missions and
recordings (by the system's own window, over the home network, a file received from the system), Android (it flies on
Marek's tablet), Linux (released since 0.6.0, tried in a container and WSL, on no real PC);
Symbian (M8: the game's menu with its missions and recordings, in the program `tools/symbian/player/`, without the editor
and the network; of low priority). Decided in M0: Symbian builds with symbian-platform (B), GCC 14.2 (A) as the second
build, C++20.

Start with `.claude/docs/brief.md` and `.claude/docs/architecture.md`; the order of the work:
`.claude/plans/roadmap-plan.md`; decisions and what waits for Marek: `.claude/docs/decisions.md`. Where an area's
knowledge lives: `.claude/rules/where-to-look.md` (always loaded).

## Areas

| Area | Folder | Doc |
|---|---|---|
| Types, x86 arithmetic, fixed-point math | `src/core/` | `core.md` |
| The game's files and formats; the state trace | `src/data/` | `data.md`, `lbb.md`, `pictures.md`, `models.md`, `map.md`, `mission.md`, `trace.md`, `debriefing.md` |
| The simulation | `src/sim/` | `sim.md`, `flight-model.md`, `avionics.md`, `weapons.md`, `ai.md`, `corrections.md`, `verification.md` |
| Views, frame snapshot, 2D overlay, the touch controls and the gamepad | `src/scene/` | `scene.md`, `touch.md`, `gamepad.md`, `architecture.md` "The simulation and the picture" |
| Renderers (classic flat and smooth, modern, GL layer) | `src/render/` | `architecture.md` "The renderer and OpenGL", `render-classic.md`, `render-modern.md`, `render-gl.md` |
| The touch controls' picture, the menu's drawing, the editor's map, one model | `src/render/touch/`, `ui/`, `map/`, `model/` | `touch.md`, `ui.md`, `render-map.md`, `encyclopedia.md` |
| Sound | `src/audio/` | `audio.md` |
| The network game, sharing at home | `src/net/` | `network.md`, `sharing.md` |
| The start menu, the settings' pages, the encyclopedia | `src/menu/` | `menu.md`, `controls.md`, `encyclopedia.md`, `debriefing.md` |
| The menu's and the editor's own elements | `src/ui/` | `ui.md` |
| The mission editor | `src/editor/` | `mission-editor.md`, `editor.md` |
| Window, input, files, sound output | `src/platform/` | `platform.md` |
| The executable | `src/app/` | `app.md` |
| The game on Symbian | `tools/symbian/player/`, `tools/symbian/shared/` | `player.md` |
| Tests, the reference flights, the gate | `tests/` | `verification.md`, `build.md` |
| How fast it is, on every device | - | `performance.md` |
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
- **Commits**: locally, after each finished step; a push to `origin` is allowed; never a change of remotes.
- **Local notes** of this machine (`.claude/rules/local-*.md`, `.claude/local/`) are not in git; never copy from
  them into a tracked file.
- **Related**: `../su27-flanker-sce-remastered` (MIT): the shim that runs the original on Windows 11, Marek's own
  renderer; its docs describe the original's insides.
