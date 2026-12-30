# Verification: how "faithful" is measured

## Overview

The simulation is faithful when it gives the original's results on the same input, step by step, in both of the
original's modes of time. The judge is the original program itself, run by a harness on the developer's machine (the
oracle; not part of this repository). Status: the oracle is defined (M2, before the simulation's code): the trace,
`tools/trace-diff`, the recorder and M2's four reference flights, which agree with themselves (`ctest`'s
`reference-*`). The simulation and its comparison with them come in M3 (`.claude/plans/roadmap-plan.md`). M4's
reference frames are recorded and accepted (`reference-frames-*`, "The reference frames").

## Scope

Owns: the original's two modes of time as far as checking goes, the reference flights, the oracle (its trace's format
and `tools/trace-diff`: `trace.md`), frames (the frame's format and `tools/frame-diff`:
`frames.md`), the independence of the simulation, record and replay, the gate by stage, determinism
across builds, CI and local tests, performance. Does not own: what the simulation computes (the area docs), the
libraries and the time loop's design (`architecture.md`).

## Key Files

- `tests/unit/` — the unit tests (doctest), one program for every library; each library's tests in its doc
  (`core.md`, `data.md`, `lbb.md`, `pictures.md`, `mission.md`, `map.md`), the build of them in `build.md`.
- `tests/tools/ReferencePair.cmake` — a reference flight's two recordings compared by `trace-diff` with the flight's
  noise list (the `ctest` tests `reference-*`, "The reference flights").
- `tests/tools/ReferenceFrames.cmake` — a reference flight's two runs of frames compared by `frame-diff` in what they
  agree on (the `ctest` tests `reference-frames-*`, "The reference frames").
- `tests/tools/FrameReplay.cmake` — a reference flight's frames, both runs, drawn again by this program's rasteriser
  with `frame-replay` (the `ctest` tests `frame-replay-*`, "The reference frames").
- `tests/tools/SimFlight.cmake` — a reference flight run by the simulation and compared up to the step it has reached
  (the `ctest` tests `sim-*`, "The simulation's gate"), or a trace a phone or the emulator wrote.
- `tools/symbian/headless/run-flights.sh` — the reference flights on Symbian (M3's, M6a's), in EKA2L1 or on a
  phone, compared here, the budget's flights timed, the joystick's flight against Windows'
  ("Determinism across builds", "Performance"; `build.md` "Building for Symbian").
- `tests/tracks/` — per reference flight its command line and the step it agrees to.
- `tests/tracks/survey/` — the same for the game's other tracks, recorded for M6g's survey ("M6g's survey"; `sim-*`
  alone, not on Symbian).
- `tests/tracks/live/` — the same for M6g step 9's missions flown live ("M6g's live missions"; `sim-*` and
  `debriefing-*`, label `live`, not on Symbian).
- `tests/tools/FramesUntil.cmake` — a recording's manifest cut at a flight's `until`, for the pictures' tests.
- `tests/tools/FrameFlight.cmake`, `tests/frames/` — a reference flight's pictures written by `reborn` and compared
  with the recorded frames within its ratchet (the `ctest` tests `frame-*`, "The reference frames").
- `tests/tools/ModernAgree.cmake`, `tests/modern/` — a reference flight drawn by both renderers and compared by the
  share of the view's pixels that agree (the `ctest` tests `modern-agree-*`, "The modern picture against classic
  flat").
- `tests/tools/ModernEs2.cmake` — a reference flight's modern pictures in OpenGL ES 2.0 against desktop GL 3.3 (the
  `ctest` tests `modern-es2-*`, "The modern picture in OpenGL ES 2.0").
- `tests/tools/SmoothPictures.cmake`, `tests/smooth/` — a reference flight's classic smooth pictures: stable, in ES 2.0
  as in GL 3.3, not empty, the 8-bit frames shown as they are, the classic frames unchanged (the `ctest` tests
  `smooth-*`, "Classic smooth's pictures").
- `tools/smooth-measure/` — the smooth motion measured on a recorded flight's steps against the truth between them
  ("Performance", M5 step 8).

The trace's format, its code and `tools/trace-diff`: `trace.md`; the frames' format, its code and `tools/frame-diff`:
`frames.md`. Planned: `tests/data/`.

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
  of them run at a step's end, after its objects' step, is the 1/128 s part of the time past the last whole step, and
  the other 8 minus it run before the next step's objects, those a later picture's time reaches before then at that
  picture (**read**; `sim.md` "The time loop"). With every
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

### M2's four

The first references, M2's gate (`decisions.md` 2026-12-19), each recorded twice by the original under the harness
("Recording a reference"); the tracks at 8 times the speed, the live flights at the normal speed with the seed 1234
(`0x4D2`) and the split forced to 0:

| Flight | File | Mode | Steps | What it is |
|---|---|---|---|---|
| `AIR1` | `AIR1.TRK` | `FM10` | 1,500 | the simplest demo: the player alone; the track quits itself |
| `SWEEP1` | `SWEEP1.TRK` | `FM10` | 1,488 | a demo with AI: 32 objects come and go, 18 of them move, up to 20 at once and 12 moving |
| `T_FTOFF_CLIMB` | `T_FTOFF.MIS` | `FM15` | 3,200 | a take-off from the runway, a climb, the altitude held |
| `T_FREEF_TURNS` | `T_FREEF.MIS` | `FM15` | 3,200 | a cruise with the altitude held and four turns |

- **Why `SWEEP1`**: of the demos with AI it has the most objects that move (`AIR2`: three objects, only the player
  moves; `AEROS_D`: two aircraft); all three agree with themselves.
- **The keys** (the step a key goes in, held one step unless said; the trace's controls show each one step later,
  "Recording a reference" 4):
  - `T_FTOFF_CLIMB`: Page Up at 16 and 24 (the throttle two detents up, military power), Down held 24 steps from 280
    (the stick back), Up held 20 steps from 350 (the stick nearly back to the middle), G at 400 (the gear up), H at
    640 (the altitude held). It leaves the runway at about step 350, climbs at up to about 35 degrees, and the
    autopilot brings it back to a level flight by about step 1,200. The stick keys move the stick while held and
    leave it there, so the push must nearly match the pull: Up held 2 steps longer ends on the ground, 1 step
    shorter climbs into a loop, as does this script without H (**verified** 2026-12-19, at 8 times the speed).
  - `T_FREEF_TURNS`: H at 8 (the altitude held), then Left, Right, Right, Left, Left, Right, Right, Left each held 10
    steps, at 300, 700, 1100, 1500, 1900, 2300, 2600, 3000: four turns of about 20 degrees of bank, each rolled out
    again; the altitude stays within 0.4 % of its start.
- **Their noise**: each step's `time.ms` alone (the time the picture that ran the step set: the wall clock); the two
  runs of each are the same at every step in every other field (**verified** 2026-12-19, again 2026-12-21); each
  flight's noise list is `field time.ms`.
- **The player's fields** (`trace.md` "The player's fields", M3 step 2): the four recorded again with them, twice
  each, 8 runs at once in 207 s. Each pair the same at every step and field, the player's included, no noise; and
  every field the first recording had is the same in the new one, so the fields added changed nothing of the flights
  (**verified** 2026-12-19). What they show: the ground under the nose is 0 for the whole of `AIR1`, `SWEEP1` and
  `T_FREEF_TURNS` and changes along `T_FTOFF_CLIMB`'s way; the position of the mode not flown changes only at the
  take-off (`AIR1`'s live one at step 933, `T_FTOFF_CLIMB`'s older one at step 341, as each leaves the wheels); in
  `SWEEP1` the player is hit: failures from step 859, and from step 983 the left engine burns.
- **The other objects' fields** (`trace.md` "The other objects' fields", M6a step 1): the four recorded again with
  them, twice each (`AIR1` and `SWEEP1` at 8 times, the live flights at the normal speed): every field of the
  recording before the same in both runs of each, and each pair the same in every field but `time.ms` (each step's
  time, the wall clock: the noise lists name it) (**verified** 2026-12-21). These recordings replace the folder's.
- **The speed**: both live flights also give the same trace at 8 times (**verified** 2026-12-19); they are recorded
  at the normal speed all the same ("Recording a reference" 7).
- **Where they are**: the developer's machine only, in a folder given to CMake as `REBORN_TRACES_DIR` (`build.md`;
  on this machine `.claude/local/traces/reference/`). In it: the traces `<flight>-a.trace` and `-b.trace`, each
  flight's noise list `<flight>.noise.txt`, `flights.txt` (the harness's list: how each was flown) and `manifest.txt`,
  a line per flight: `<flight> <trace a> <trace b> <noise list or ->`.
- **The tests**: `ctest`'s `reference-AIR1`, `reference-SWEEP1`, `reference-T_FTOFF_CLIMB`, `reference-T_FREEF_TURNS`
  each run `tools/trace-diff` with the noise list on the flight's two traces (`tests/tools/ReferencePair.cmake`) and
  pass only on its exit 0; without the folder they are reported as skipped, a folder without the flight or its files
  fails. They are M2's gate ("The gate by stage") and run in the local check.
- **The world drawn from the frames' inputs** (M4 step 7; `render-classic.md` "Tests"): every frame of both runs
  drawn by the classic renderer from its own recorded camera and time of day: our sky's, sun's and ground's
  primitives all among the recorded world's, by depth, and the world's picture the same where the lists are (the
  frames with no object in view). **Verified** 2026-12-20: 384 frames, 122 the same list and picture.
- **The pictures' ratchet** (M4 step 7): `ctest`'s `frame-<flight>`, the same six, fly the flight with
  `reborn-headless --pictures` on every desktop build (with the app `app-frame-<flight>` with `reborn --headless
  --pictures`, `app.md` "The flight's pictures"; the arguments in `tests/frames/<flight>.txt`, the steps of
  the recording's run 1) and compare the frames written with `frame-diff --manifest --pair <run 2>`
  (`tests/tools/FrameFlight.cmake`): the 3D world inside the view (`--only world --view`) and the final picture
  (`--only frame`), each picture allowed at most the flight's `allow` and `allow-final` differing pixels beyond the
  two runs' noise, and every picture of the recording written. The ratchet is lowered as the steps land (the script
  says when it can be), never raised. 2026-12-23 (the radar screen drawn, M6e step 6):
  `allow` 0 for all six, every one of the 192 world's pictures the same pixel for pixel (and its primitives the
  recorded ones in order); `allow-final` 2 for the cockpit views (the 2 pixels at the panel's left edge that no
  picture covers, where the original keeps an older picture's), the outside views 0. Skipped without the game or the frames.
  **The 2 pixels** (**verified** 2026-12-24): `(0, 368)` and `(1, 368)` (`(0, 128)` and `(1, 128)` with the panel
  looked down at), which no item of the original's frame changes (`frame-replay --pixel`) and whose world's picture
  holds the same value: what the last picture of a view whose world reaches there drew, the original's frame buffer
  not cleared between pictures. In `AIR1` the cockpit frame at 640 keeps 205 from the outside one at 560, in `AIR6`
  10 to step 1,760 (from before the flight), then 191, 196 or 195 after its outside pictures and 95 or 31 after
  others it drew between the frames; after the clock F11, which clears the frame, 0 as here (`SHIP1_LIVE-clock`
  1,200 to 1,960). This program clears its frame for each picture, and a headless flight draws no picture between the
  frames, so no flight of it can give those values: the reason of every `allow-final 2` (the cockpit views).
- **Recording them again**: the harness's list (`flights.txt`) recorded with two runs each, all at once (the 8 runs
  took 206 s: the live flights' 3,200 steps are 200 s); then `trace-diff` on each pair. A field that differs goes
  into the flight's noise list (`trace.md` "The noise list"); a flight whose state differs in more than noise is no
  reference and is replaced. The new traces, the noise lists and the manifest replace the folder's.

### The reference frames

M4's (`decisions.md` 2026-12-19, `frames.md`), recorded by the harness with the trace ("Recording a reference" 9): the
three flights of M3, `AIR1`, `T_FTOFF_CLIMB` and `T_FREEF_TURNS`, every 80th step, in the views they fly in and again
as `<flight>-outside` with F2 pushed at step 0 (a view key, not one of the trace's controls), twice each. The original
as shipped: without the shim, its own window and software driver; `AIR1`'s drawn poses not predicted; all at the
normal speed, the live flights with the seed 1234 and the split 0. Each frame holds the final picture, the 3D world's
picture and the primitives the rasteriser was given.

- **What was checked** (**verified** 2026-12-20): 18 frames a run of `AIR1`, 39 of each live flight, 192 in each
  run of the set (about 0.65 MB a frame); every run's trace equals its flight's reference trace at every step and
  field; each pair, in every frame, has the same final picture, palette and primitives, and the same 3D world inside
  the view's rectangle (`frame-diff --view`). The views' rectangles: the cockpit F1 0, 0, 639, 367 (0, 0, 639, 127
  in two of `AIR1`'s frames: its cursor button looks down at the panel), the outside view F2 0, 0, 639, 461.
  `AIR1`'s own track changes the view: 11 of its frames in F2, 7 in F1; in `AIR1-outside` the F2 pushed drops the
  track's own view keys (`sim.md` "A track played").
- **The frames' inputs** against this code (`scene.md` "Tests", **verified** 2026-12-20): a headless flight with the
  scene gives every input that does not follow the wall clock (the view, its rectangle, the camera, the eye's height,
  the g, the glare, the prediction) of every frame of both runs, the time of day at each run's own refresh step and
  the palette from each frame's own fade and glare.
- **The pairs' noise**, the original's own:
  - the inputs that go by the wall clock: `picture`, `picture.count`, `time.ms`, `time.steps`; and the time of day,
    refreshed every 9th picture (`sim.md` "The time of day"), at a step the wall clock picks: `camera.flags.step`, `time_of_day.countdown` in
    most frames, `ambient`, `sun.light` (by 1), `sun.direction.*` (by 1) and `sun.fade.level` in a few. None of them
    moved a pixel of these flights at the normal speed. At 8 times the speed the two runs' refreshes come tens of
    steps apart (35 in one frame) and they do (`AIR1` in F2: a polygon's corner a pixel over, a face's shade 101
    against 102, up to 146 pixels of the world inside the view), so a track's frames are recorded at the normal
    speed;
  - the 3D world's picture outside the view's rectangle (below it: the cockpit's place in F1, the status line's in
    F2), up to 175 pixels in 20 of the 192 frames: what the previous picture left there, drawn over before the
    picture is shown (the final pictures never differ). `frames.md` "WRLD".
- **A key typed on the desktop** reaches a run's window when it has the focus and moves the flight (**verified**
  2026-12-20: B posted to a run's window put the air brake out); the runs of a set open their windows at once, so
  the harness drops the window's own keys (its keys go into the game's key queue themselves).
- **Where they are**: `REBORN_TRACES_DIR`'s `frames/`: per flight `<flight>[-outside]/run1`, `run2`, each with its
  frames (`frames.md` "The manifest"'s default names), `manifest.txt` and `run.trace` (the run's trace); `flights.txt`
  (the harness's list), `README.txt`, and `manifest.txt`, a line per comparison: `<flight> <run 1's manifest> <run
  2's manifest> [frame-diff's options]`, each of which must give "the same": `--only frame,palette,items` and
  `--only world --view` for every flight.
- **The tests**: `ctest`'s `reference-frames-<flight>` (`AIR1`, `T_FTOFF_CLIMB`, `T_FREEF_TURNS` and each
  `-outside`) run the flight's lines with `frame-diff --manifest` (`tests/tools/ReferenceFrames.cmake`) and pass only
  when each gives exit 0; without the folder or its `frames/manifest.txt` they are reported as skipped.
- **The first frames of this program** (M4 step 3): `ctest`'s `frame-replay-<flight>`, the same six, draw every frame
  of both runs again from its recorded primitives with this program's rasteriser (`frame-replay --game`,
  `tests/tools/FrameReplay.cmake`; `frames.md` "frame-replay"): the items before `world.items` must give the 3D
  world's picture inside the view, all of them the final picture, every pixel drawn. **Verified** 2026-12-20: all 384
  frames the same, the world and the final picture. Skipped without the game or the frames.
- **Recording them again**: the harness's list (`frames/flights.txt`), two runs each, all 12 at once (223 s: the live
  flights' 3,200 steps are 200 s); each run's trace against the reference with `trace-diff`, each pair under
  `frame-diff --manifest`: what the two runs disagree on is the frame's noise, and a pair whose 3D world differs
  inside the view, or whose final pictures or primitives differ, is looked into before it replaces the folder's.

### M6a's references

M6a's gate (`decisions.md` 2026-12-21, `.claude/plans/roadmap-plan.md` M6a): the flights where the mission's objects
exist and the AI aircraft fly their routes, so a whole flight checks M6a's systems (`sim.md` "Ground objects and
units", "AI aircraft", "Trails"). Chosen 2026-12-21 from the game's files (their records read: the groups' sides,
tasks and waypoints, the units' types): no demo has a ground unit or a ship that moves (none does in the original),
and every demo with an enemy aircraft fights. Recorded 2026-12-21 (M6a step 1) by the developer's harness with the
AI's, the units' and the trails' fields and the sides' contacts (`trace.md` "The other objects' fields"), each twice:
the tracks at 8 times the speed, the live flights at the normal speed with the seed 1234 and the split 0.

| Flight | File | Mode | Steps | What it holds (**verified** 2026-12-21, read from the traces) |
|---|---|---|---|---|
| `AIR6` | `AIR6.TRK` | `FM10` | 7,789 | an AI Su-27 of the player's side (task 0) made at step 1 in the air, its route (waypoints 1..4), from step 1,545 its landing, gone at step 7,707 (its flight's end); the two landings' dropped drag chutes (kind `0xAE`): the player's at step 7,250, the AI's at 7,530; the track quits itself |
| `KVOTCHUR` | `KVOTCHUR.TRK` | `FM10` | 9,766 | the player's group of four in the air: three AI wingmen in formation (mode 4) from step 0; at step 1,850 the fourth flies into the ground (mode 10, destroyed; its explosion at 1,857), the player's smoke at 5,446..5,854, the other two landing from steps 7,200 and 7,570 |
| `AEROS_D` | `AEROS_D.TRK` | `FM10` | 5,233 | aerobatics with a wingman in formation from the runway (mode 4), its landing from step 5,030 |
| `SHOW_96` | `New missions/MISSIONS/FLYING/SHOW_96.TRK` | `FM10` | 13,535 | an airshow: two pairs take off at steps 1 and 481 (a leader's take-off, its wingman's formation), the solo AI flies two points and leaves at step 62, the wingmen let go (mode 11) at 6,259; the player's side's Shilka; its two runs the same: a reference |
| `SHIP1` | `SHIP1.TRK` | `FM10` | 3,624 | two ships, an early-warning radar (its side's contacts from step 0), two ground-alert pairs (task 4) taking off at steps 1 and 497; then M6b..d: the player's first missile at step 694, the first air combat (mode 3) at 820, the ship's first target at 2,405 |
| `GATTACK4` | `GATTACK4.TRK` | `FM10` | 515 | an S-300 site (a SAM site over its search radar, its track radar and five launchers) and still objects; then M6b..d: the track radar's first target at step 243, its first missile at 272, the player's first weapon at 288 (M6c) |
| `AIR6_ROUTE` | `AIR6.MIS` flown live | `FM15` | 3,200 | `T_FTOFF_CLIMB`'s keys from AIR6's runway (it leaves the ground at about step 350 and levels off at about 480 m) and T at steps 1,200 and 2,000 (the two smoke trails from step 1,201, let go at 2,001, gone at 2,240); the AI Su-27 in the air from step 0 flying its route at 128 Hz (waypoints 1..7) |
| `KVOTCHUR_TURNS` | `KVOTCHUR.TRK` flown live | `FM15` | 3,200 | `T_FREEF_TURNS`'s keys (the altitude held, four turns) from KVOTCHUR's start in the air at 1,000 m; the three wingmen in formation (mode 4) through the turns (a track's file flown is its mission: its steps are not read, `mission.md`) |

- **The keys**: `AIR6_ROUTE` `PageUp@16,PageUp@24,Down@280+24,Up@350+20,G@400,H@640,T@1200,T@2000` (`T_FTOFF_CLIMB`'s,
  checked first at 8 times the speed to climb clear of AIR6's runway: it does, unchanged, and the same at the normal
  speed); `KVOTCHUR_TURNS` `T_FREEF_TURNS`'s (`M2's four`).
- **Their noise**: each step's `time.ms` (the time the picture that ran the step set: the wall clock, in the tracks at
  8 times and in the live flights at the normal speed alike); every other field the same at every step in both runs
  of each (**verified** 2026-12-21). Each flight's noise list is `field time.ms`.
- **What the drawing writes** is not in the trace (`trace.md` "The other objects' fields"): a first recording had an
  AI aircraft's switches' travel and clock, the units' antennae and a trail's oldest point, and two runs at 8 times
  differed there and only there, at the steps the pictures fell on; a trail's offset (never set without its flag) and
  its newest point before its first step held what memory held.
- **The first differences past M6a**: `SWEEP1` (recorded again with the new fields): the player's navigation at step
  70 (M6c, "The simulation's gate"), the player's decoys dropped at step 413 (Q: a puff, two decoys and their trails,
  `player.decoys.count` 31; M6c step 6), its enemy's air combat at 688 and its first target at 689 (M6b); `SHIP1` and `GATTACK4` as the table
  says; all three whole today ("The simulation's gate");
  `KVOTCHUR`'s wingman destroyed at step 1,850 and its explosion at 1,857 (M6d step 1).
- **The frames** (as "The reference frames"): `AIR6` (at the normal speed), `AIR6_ROUTE` and `KVOTCHUR_TURNS`, every
  80th step, in the views they fly in and as `<flight>-outside` with F2 at step 0, twice each, the original as shipped
  (**verified** 2026-12-21): 97 frames a run of `AIR6`, 39 of each live flight; every run's trace equals its flight's
  reference (but `time.ms`). `AIR6_ROUTE` and `KVOTCHUR_TURNS` agree in every frame (the final picture, the palette,
  the primitives, the world inside the view). `AIR6`'s pairs agree but in five frames of each view, the original's own
  noise: the time of day refreshed at a step the wall clock picks (a palette's colour, faces' shade or a shadow's corner
  by 1: steps 4,800 and 6,000 in its views, 6,880 and 7,680 in F2, up to 34 pixels) and the drag chute on the runway,
  whose canopy flutters by the drawing's own random generator (steps 7,360, 7,440 and 7,520, up to 7,103 pixels). The
  frames' `manifest.txt` compares `AIR6`'s other frames whole (each run's `manifest-agree.txt`) and these within their
  noise (`manifest-noise.txt`, `--allow`). This program's rasteriser draws them all again from their primitives
  (`frame-replay`) but three of `AIR6`'s cockpit frames, looked at in M6a step 9 (2026-12-22) and left: steps 4,000
  and 6,880 have pixels no recorded primitive draws (108 from 2,0 in a world as large as the frame; 640, the view's
  top row): what the original's earlier picture left where its world does not cover the view, which no
  replay of one frame's primitives can draw (**verified** 2026-12-22 on `PINPOINT`'s step 1,440, where this program
  drawing the 16 steps before it too gives the original's row); step 4,400's 28 pixels are the cockpit's picture (item 96) in one colour
  mapped 225 where the replay maps 228, **guess**: the cockpit light's remap of another time of day's refresh, as the
  frames' own noise. All three lie past `AIR6`'s gate (57) and its frames drawn by the flight (to step 1,920).
- **The time**: the eight tracks (`AIR1` and `SWEEP1` among them), 16 runs, 4 at once: 197 s; the four live flights
  (M2's two among them), 8 runs, 4 at once: 409 s; the frames, 12 runs, 4 at once: 902 s (`AIR6` at the normal speed
  is 490 s).
- **This program today** (2026-12-22, M6a steps 6 and 8: the AI's take-off, landing, formation and the flight's
  messages; the trails):
  the player's own state agrees with the references wherever M6a's later objects do not touch it: `AIR6_ROUTE` and
  `KVOTCHUR_TURNS` whole, `KVOTCHUR` too since M6d step 1 (its wingman's explosion at step 1,857);
  `AIR6` to step 57 and `AEROS_D` to step 772, where the navigation lets the autopilot's bank and pitch holds in (M6c,
  as `SWEEP1` at step 70): these two tracks are whole only with M6c's navigation. The AI aircraft, with the fields
  their later steps own noised (`trace-diff`'s noise: the player, the effects' kinds, the autopilot's three fields):
  `AEROS_D`'s wingman and `KVOTCHUR`'s three to the end, their joins, breaks and landings with them (`KVOTCHUR`'s
  wingman's drag chute at step 7,875 with M6c step 6); `AIR6`'s to the end, its drag chute at step 7,530 with M6c step
  6 (the chute at 7,250 is the player's); `AIR6_ROUTE` whole, its smoke trails with it;
  `SHOW_96`'s to the end (M6c step 7's box test, at step 6,645). `AIR6`'s frames were drawn to step 1,920 only (its flight apart from there); with M6c
  step 3's navigation and step 6's drag chutes (2026-12-22) `AIR6` agrees whole and `frame-AIR6` and
  `frame-AIR6-outside` compare its frames: since M6c step 9 95 of the 97, without the two in the view F3 (6,160 and
  7,280; Marek, `decisions.md`), all 97 since M6e step 7 built F3 (2026-12-22), all the same but five in the outside view
  from 7,120 on (ratchets 4,287 and 17,223; 207,915 and 208,732 with the two in another view); since M6e step 9
  (2026-12-24) all 97 the original's, those five with the drawing's random numbers found (`random`, the open chute)
  and the cockpit's slip balls moved by the recording's own pictures (`pictures recorded`, `scene.md` "The slip
  balls"): ratchets 0 and 2 (the panel's 2 pixels, "The pictures' ratchet"); in F2
  all the same since M6c step 9 (ratchet 0, 1,483 before): the player's open chute at steps 7,120 and 7,200 flutters by
  the drawing's random numbers (**verified** 2026-12-22: with the count found for each, every pixel).
- **The tests**: `reference-<flight>` for the eight, `reference-frames-<flight>` for the six frame flights,
  `frame-replay-<flight>` for five of them (not `AIR6`'s cockpit view); the simulation's `sim-<flight>` ("The
  simulation's gate") and the pictures' `frame-<flight>` and `app-frame-<flight>` for the live flights and their
  outside views ("The pictures' ratchet", ratchets of 2026-12-21: `AIR6_ROUTE` 0 and 17,159, its world the same from M6a step 5, its AI
  aircraft drawn, `KVOTCHUR_TURNS` 0 and 17,159, its outside view 0 and 0 from M6a step 6; `AIR6_ROUTE`'s outside view
  950 and 950 until M6a step 9 drew its smoke trails (the frames of steps 1,280 to 2,000), 0 and 0 since 2026-12-22; the
  cockpit views' final pictures 2 since the radar screen is drawn, M6e step 6) at what this program reaches today, lowered as M6a's
  steps land; `modern-agree-<flight>` for the four live flights' views from M6a step 9 ("The modern picture against
  classic flat"). The unit cases that compare the reference frames
  flight by flight (`OverlayFramesGameTests.cpp`, `ReferenceFramesGameTests.cpp`, `ModernObjectsGameTests.cpp`) compare each flight's
  frames of the steps its simulation agrees to: those before the step of its gate (`tests/tracks/<flight>.txt`'s
  `until`, an outside view its flight's; `tests/unit/FrameFlightLimit.h`), all of a flight without one. M4's flights
  are whole, and `KVOTCHUR_TURNS` and `AIR6_ROUTE`; a gate file's line `frames <step>` stops them earlier, where a
  flight's frames show what is still to build: `AIR6`'s at 4,800 (a palette's colour by 1 at the time of day's refresh,
  the pair's own noise that this program's refresh meets at another step, at 5,440 the outside view's status line
  filled with a pattern no recorded polygon of its world set) until M6c step 9, 6,160 then (the view F3), whole since M6e
  step 7: the palette is now compared at the run's own refresh and fade, the pattern taken from the overlay's own first
  polygon. The line `frames-without <step> ...` leaves out single frames of the flight itself (not its outside view):
  `CAS_1`'s and `GATTACK1`'s in the views F3 and F6 until M6e step 7; no flight has one now. Each frame comes in as its flight's gate is raised. A flight line's word `fly` flies a track's file live as
  a mission (its step records not read), as `KVOTCHUR_TURNS`'s.

### M6a's live flights

What no other reference flies live (`FM15`) of M6a's live branches (`sim.md` "Live flight's branches"; each checked
against the original's own routine already, x86), in a whole flight. Recorded 2026-12-22 (M6a step 7) by the
developer's harness at the normal speed with the seed 1234 and the split 0, twice each, with the fields of "M6a's
references" (lanes 2 at once):

| Flight | File | Mode | Steps | Keys | What it holds (**verified** 2026-12-22, read from the traces) |
|---|---|---|---|---|---|
| `AIR6_LANDING` | `AIR6.MIS` flown live | `FM15` | 14,000 | `AIR6_ROUTE`'s without the T: `PageUp@16,PageUp@24,Down@280+24,Up@350+20,G@400,H@640` | the player takes off and holds 480 m over the sea to the end; the AI Su-27's whole flight at 128 Hz: its route (waypoints 1..9, the 10th from step 6,399), its landing (mode 2) from step 6,399, the entry, the final, the runway claimed, the touchdown and the roll-out; its drag chute (kind `0xAE`) dropped as it stops at step 13,648; the aircraft last in the list at step 13,824 |
| `SHIP1_LIVE` | `SHIP1.MIS` flown live | `FM15` | 3,200 | `H@8` | the ships' and the early-warning radar's searches after their drawn delays (the first contact, side 2's, at step 163), the sides' contacts; the two ground-alert pairs (task 4) spawned at steps 512 and 1,008 with their own route, their take-offs (mode 1) and the wingmen's formation (mode 4) on the runway at 128 Hz; the first leader's air combat (mode 3) from step 1,327; at 1,328 its wingman takes the player as its target (M6b) |

- **Their noise**: each step's `time.ms`; every other field the same at every step in both runs of each (**verified**
  2026-12-22). Each flight's noise list is `field time.ms`.
- **The time**: 4 runs, 2 at once, 1,088 s: `AIR6_LANDING` 861 s a run, `SHIP1_LIVE` 198 s.
- **This program today** (2026-12-22, after M6c step 6): `AIR6_LANDING` whole, the AI's drag chute dropped at step
  13,648 as it stops (an effect) with it, the AI aircraft gone at the same step. `SHIP1_LIVE` agrees whole since M6b steps 4 and 5.
- **The tests**: `reference-<flight>` and the simulation's `sim-<flight>` and `app-sim-<flight>` ("The simulation's
  gate"); no frames.

### M6c's references

M6c's gate (`.claude/plans/roadmap-plan.md` M6c): the flights where the player's avionics and weapons work with no AI,
so a whole flight checks M6c's systems and M6d's hits on the ground (`avionics.md`, `weapons.md`). Chosen 2026-12-22
from the game's files: the demos where the player attacks still targets alone have 8 still objects of the other side
and no flight group but the player's (`PINPOINT` also an early-warning radar). Recorded 2026-12-22 (M6c step 1) by
the developer's harness with the fields of `trace.md` "The avionics' and the weapons' fields", each twice: the tracks
at 8 times the speed and twice more at the normal speed, the live flights at the normal speed with the seed 1234 and
the split 0.

| Flight | File | Mode | Steps | What it holds (**verified** 2026-12-22, read from the traces) |
|---|---|---|---|---|
| `CAS_1` | `CAS_1.TRK` | `FM10` | 2,760 | the ground mode at step 38; 30 S-13 rockets (weapon 22) from step 702, the first hit at 740: 30 hits on the map, 22 craters, 6 smoke plumes; at most 22 objects |
| `CAS_2` | `CAS_2.TRK` | `FM10` | 1,168 | the ground mode at 64; 6 PB-250 (weapon 18) from 269, the first hit at 330: 6 hits, 6 craters, 2 plumes |
| `CAS_3` | `CAS_3.TRK` | `FM10` | 1,195 | the ground mode at 42; 4 RBK-500 (weapon 34) from 356, the first hit at 415: 4 hits, no crater, 4 plumes |
| `GATTACK1` | `GATTACK1.TRK` | `FM10` | 2,167 | the ground mode at 36; 6 FAB-500 (weapon 19) from 192, the first hit at 265: 6 hits, 6 craters, 3 plumes |
| `GATTACK2` | `GATTACK2.TRK` | `FM10` | 1,330 | the ground mode at 28; 6 ZAB-500 (weapon 31) from 220, the first hit at 264: 6 hits, no crater, 2 plumes |
| `GATTACK3` | `GATTACK3.TRK` | `FM10` | 5,314 | the ground mode at 25; 60 BRAB-25 (weapon 36) from 1,142, the first hit at 1,187: 60 hits, 33 craters, 5 plumes; at most 48 objects; the navigation and a landing after |
| `PINPOINT` | `PINPOINT.TRK` | `FM10` | 1,789 | the ground mode at 87; a KAB-500 (weapon 20) at 722 and a Kh-29 (weapon 10), the first hit at 1,066: 2 hits, 2 craters; the player's ECM on from step 0; the ground radar's cursor never moves, no lock |
| `AIR6_NAV` | `AIR6.MIS` flown live | `FM15` | 4,900 | `AIR6_ROUTE`'s take-off without H and T, the next navigation mode (Caps Lock) at 640: the route (mode 1), the autopilot (A) at 660 holds it at 1,000 m; Caps Lock at 2,400: the return (mode 2) to airfield 4; the landing mode (3) by itself at 4,210, its phases 2 and 1 in turn from 4,652; at its end the approach descends (in the trials at 8 times it meets the ground at about 5,250, so the flight ends before) |
| `CAS_1_LIVE` | `CAS_1.TRK` flown live | `FM15` | 3,200 | in the air at its start: the ground mode, eight trigger presses (the rockets from step 36, 6 hits at 74..79), the pull-up, H, the gun (C) and its trigger (8 hits from 414), two decoys (Q), the ECM (E), the stores jettisoned (Ctrl+W) |
| `PINPOINT_LIVE` | `PINPOINT.TRK` flown live | `FM15` | 3,200 | H, the ground mode, the cursor's buttons, the lock (Tab) at 508, the trigger through the KAB-500's window (released at 688), the next weapon twice, a dive, the lock and the trigger (the Kh-29 at 907), the pull-up: hits at 1,016 and 1,044 |

- **Object by object** (**verified** 2026-12-22, `HitsGameTests.cpp`): the seven attack demos (and five flights with
  opponents, `weapons.md` "Tests") flown whole with this program's own weapons, the effects, the plumes, the hits and
  the craters the recording's at every step, `CAS_3`'s
  player destroyed by its own bombs at step 1,164 and burning to the end among them (`weapons.md` "Tests").
- **The keys of the live flights** (their file: the harness's list, `flights.txt`): found by trial at 8 times the
  speed (19 runs), so that the weapons leave and hit and the aircraft does not meet the ground.
  - `AIR6_NAV`: `PageUp@16,PageUp@24,Down@280+24,Up@350+20,G@400,Capital@640,A@660,Capital@2400`.
  - `CAS_1_LIVE`: `D4@4`, `Space@16+2` and every 6 steps to `Space@58+2`, `Down@62+14,Up@110+10,H@250,C@260,
    Space@270+16,Q@400,Q@440,E@500,ControlKey@700+3,W@701`. Without the pull-up the aircraft meets the ground; with
    the altitude hold (H) on before the trigger the rockets never leave (`fc.can_fire` 0 level).
  - `PINPOINT_LIVE`: `H@8,D4@20,0x34@179+35,0x35@408+9,Tab@508`, `Space@686+2` and every 6 steps to `Space@722+2`,
    `D0@740,D0@746,H@760,Up@770+4,Down@800+4,Tab@900,Space@906+2,Down@912+10,Up@950+6,H@1000`. The KAB-500 can
    leave only in its window (`fc.can_fire` 1 from about step 686 to 716); the cursor's keys held move nothing.
- **Their noise**: each step's `time.ms`; every other field the same at every step in both runs of each
  (**verified** 2026-12-22). Each flight's noise list is `field time.ms`.
- **8 times against the normal speed** (**verified** 2026-12-22): every track's runs at 8 times the same as its runs
  at the normal speed but `SHIP1`'s: its ground radar's point (`fc.point.x`, `.z`, `fc.point_angles.*`, steps 444 to
  461), which the radar screen's drawing writes (`sim.md` "What the simulation reads from the picture"): its pair at
  the normal speed is its reference. `AIR6_NAV` and `PINPOINT_LIVE` the same as their trials at 8 times;
  `CAS_1_LIVE`'s third salvo's crater lies 1 unit off in x and z at 8 times from step 79 (its object, `map.hits.hash`,
  `map.craters.hash`; **guess**: the impact's height read from the ground as the drawing paged it): the normal speed
  is the reference.
- **Again with the new fields**: M6a's seven tracks (`AIR6`, `AEROS_D`, `KVOTCHUR`, `SHOW_96`, `SWEEP1`, `SHIP1`,
  `GATTACK4`), `AIR1` and `AIR6_LANDING`; every field of their recordings before the same in both new runs
  (`trace-diff` of the old reference against each, `time.ms` noised; **verified** 2026-12-22). `SHIP1_LIVE` keeps its
  recording of M6a step 7 (it holds none of M6c: H alone).
- **The still objects** (`still.*`) of the seven attack demos are the same 8 in every step: the weapons hit the
  map's own objects (`map.hits.*`, `map.craters.*`), never a still object. Hits on the map in M6a's tracks:
  `KVOTCHUR` 1 (its wingman's crash), `SWEEP1` 2, `SHIP1` 23, `GATTACK4` 1.
- **A crater's heading** is left out of `map.craters.hash`: the exploding weapon's heading, which no weapon sets, so
  memory gives it (**verified** 2026-12-22: the first pairs differed there, `trace.md` "The avionics' and the weapons'
  fields").
- **The frames** (as "The reference frames"): `CAS_1`, `GATTACK1` and `PINPOINT` every 80th step in the views they
  fly in and as `<flight>-outside` with F2 at step 0, twice each, at the normal speed (34, 27 and 22 frames a run);
  each run's trace equals its flight's reference trace at every step and field (but `time.ms`). Their pairs' noise
  (**verified** 2026-12-22), the original's own: the weapons' explosions and smoke, irregular polygons whose points
  differ from run to run (**guess**: their shapes drawn by the drawing's own random generator, as `AIR6`'s drag
  chute): `CAS_1` 12 of 34 frames, up to 4,858 pixels of the world; `CAS_1-outside` 16, up to 8,822; `GATTACK1` 7 of
  27, up to 1,286; `GATTACK1-outside` 9, up to 178; `PINPOINT` 4 of 22, up to 43; `PINPOINT-outside` 4, up to 10;
  and a palette colour by 1 (the time of day's refresh). Each run's `manifest-agree.txt` and `manifest-noise.txt` as
  `AIR6`'s, the noise frames compared with `--allow` at their most. `GATTACK1`'s cockpit runs fault once each in the
  rasteriser (a span outside the frame, about step 1,680, `render-classic.md` "Where the original fails"); the game
  goes on and the trace is the same.
- **The time**: the tracks at 8 times, 30 runs, 4 at once: 401 s (once more for the 8 with craters: 280 s);
  at the normal speed, 16 runs, 4 at once: 907 s, and `SHOW_96`, `SWEEP1`, `GATTACK4` once: 852 s; the trials, 19
  runs: 757 s; the live flights, 6 runs, 2 at once: 717 s; `AIR6_LANDING`, 2 runs one at a time: 879 s each;
  the frames, 12 runs, 2 at once: 866 s.
- **This program today** (2026-12-22, before M6c step 2): each flight agrees to the step its player first does
  something of M6c ("The simulation's gate"): the attack demos to their first weapon's release (the player's mass
  and drag), `AIR6_NAV` to the navigation's first mode, `CAS_1_LIVE` to its first rockets, `PINPOINT_LIVE` to its
  KAB-500, in the fields it writes: M6c's own (`fc.*`, `nav.*`, `still.*`, `map.*`, the stations', the weapons' and
  the effects') it does not write yet, so `trace-diff` notes them and does not compare them. The frames:
  `frame-replay` draws `CAS_1-outside`, `GATTACK1`, `GATTACK1-outside` and `PINPOINT-outside` the same as the
  original, every frame of both runs (`GATTACK1`'s faulting frame too); `CAS_1`'s cockpit differs in one frame (step
  1,200: 13 pixels of the cockpit's picture at 290, 425, colour 225 for 228) and `PINPOINT`'s in 42 of 44 (a picture
  of 309,251 bytes this program does not find among the game's). This program's own pictures of them (`frame-*`)
  are in the pictures' ratchet whole since M6c step 9 (2026-12-22; before, up to the first release): 34 frames of
  `CAS_1-outside`, 27 of `GATTACK1-outside`, 22 of `PINPOINT` and of `PINPOINT-outside`, 26 of `CAS_1` and 15 of
  `GATTACK1`; these two without the frames in the views F3 and F6 until M6e step 7, 34 and 27 since. **Verified**
  2026-12-22: the world's picture of all 166 the same pixel for pixel, the final pictures of the outside views and of
  the views F3 and F6 too; the cockpit views' since 2026-12-23 (M6e step 6) but the 2 pixels at the panel's left edge,
  and `PINPOINT`'s 1,455 at most where its radar screen's camera draws the world (M6e step 6: every colour and every
  primitive of it the original's). Its cause (**verified** 2026-12-24, M6e step 9): the frame's snapshot took the
  radar camera before the picture's overlay placed it, so the box showed the picture before's camera (`scene.md` "The
  radar screen", "Its camera's picture"); with this picture's camera the box of 8 of the 11 frames is the original's
  pixel for pixel, 12, 6 and 32 pixels in the other three, and the ratchet is 34 (with the panel's 2).
- **What a frame does not record** of its machine's run is given in the flight's file (`tests/frames/`;
  `tests/tools/FramesUntil.cmake` writes it into a copy of the recording's manifest): `random <step> <count>`, how many
  of the drawing's random numbers were drawn before that picture, `craters <heading>,...`, the headings the original's
  memory gave the craters, `refreshed <step> <time>`, the time of day's refresh where it fell on another step;
  `without <step> ...` leaves frames out, `until <step>` the rest of a flight. The counts and headings are found by
  `reborn-headless --find-random <most>` beside the recorded frames: it draws the step's world with each count within
  `most` of the expected one and keeps the one whose polygons are the recording's, the craters turned until their
  corners fit (a quarter turn looks the same). They hold for run 1 only, so with `alone world` the world is compared
  with run 1 alone. The counts are no measure of this program: the original draws more pictures between two frames
  than this program's one a frame, so in the cockpit flights they lie up to about 1,500 from the expected (up to
  100,000 before M6e step 7, while the views F3 and F6 were not drawn). Every other pixel of these frames has to come out by
  itself.
- **The tests**: `reference-<flight>`, the simulation's `sim-<flight>` and `app-sim-<flight>` ("The simulation's
  gate"); `reference-frames-<flight>` for the six frame flights, `frame-replay-<flight>` for the four above; the
  `unit` cases on the reference frames (the views' cameras, the 2D overlay, the modern objects' level of detail) on
  the same frames ("The simulation's gate"), the
  ground mode's HUD in them the same as the original's (**verified** 2026-12-22).
- **`CAS_1-outside`'s 3 pixels**: at the steps 480 and 560 the Su-27 has parts turned by the drawing's random numbers
  (8 a picture; `scene.md` "The drawing's random numbers"), whose generator goes on with every picture drawn; the
  original drew about two a step (870 to step 480, 1,032 to 560), this program's headless run only the frames asked for.
  Eight polygons differ by some pixels at both steps, hidden behind others at 480. **Verified** 2026-12-22: with the
  generator 3,784 numbers further on at step 480 and 5,080 at 560 (162 pictures of 8 numbers between them) every
  primitive and pixel of both worlds is the original's; the flight's file says the counts, its ratchet 0 (3 before). The count of the original's pictures is the recording
  machine's, so no program can meet it by the flight alone; the two runs drew equally many, so it is not in their noise.

### The destructions in the air

Recordings of an aircraft destroyed in the air that lives to its destruction's last two stages, the explosion and the
pieces (`weapons.md` "An aircraft's destruction"), found 2026-12-22 (M6d step 6): flown whole by
this program (`T_A2A` also a gate flight), the material of `HitsGameTests.cpp`.

| Recording | File | Mode | Steps | What it holds (**verified** 2026-12-22, read from the traces) |
|---|---|---|---|---|
| `T_A2A` | `New missions/MISSIONS/DOGFIGHT/T_A2A.TRK` | `FM11` | 765 | the player's missiles destroy three AI aircraft: one at step 292 strikes the ground at 423; one at 425 burns, explodes at 619 and leaves its pieces at 639; one at 551 explodes at 665, its pieces at 685; the pilots' seats, two parachutes (449, 641) |
| `SHIP1_LIVE_HIT` | `SHIP1.MIS` flown live | `FM15` | 3,200 | `SHIP1_LIVE` again with M6c's fields: the player hit at 2,304 burns, explodes at 2,482, its pieces at 2,502, its parachute from 2,467 |

- **Where they are**: none of the game's 22 demo tracks has one: every aircraft destroyed there strikes the ground
  first (`SWEEP2`'s and `SWEEP3`'s AI aircraft about 80 to 100 steps after, `SHIP1`'s player 192). Of 12 `FM11` tracks of
  `New missions/MISSIONS/DOGFIGHT` flown once each, seven have one by the time from the hit to the explosion
  (`1V1SU-27`, `1V5`, `1VS3SU27`, `1VS4SU27`, `MISSILEB`, `NOECM`, `T_A2A`); all but `T_A2A`'s explode 290 steps after
  the hit, the longest wait. `T_A2A` is the shortest and its two waits differ.
- **Their noise**: each step's `time.ms` alone, in both runs of each.
- **Checked** (**verified** 2026-12-22): both flown whole by this program, every object with what its class keeps the
  same at every step to the recording's end.

### M6b's references

What the game's computer decides (`ai.md`), recorded 2026-12-22 (M6b step 3; `T_A2A` M6d's) by the developer's harness,
each twice: the tracks at 8 times the speed, the live flights at the normal speed with the seed 1234 and the split 0.
Chosen from the files' records (the units' types, the groups' tasks and waypoints): the shortest that hold each part.

| Flight | File | Mode | Steps | What it holds (**verified** 2026-12-22, read from the traces) |
|---|---|---|---|---|
| `ROCKETS` | `New missions/MISSIONS/CAS/ROCKETS.TRK` | `FM11` | 1,061 | no AI aircraft; two enemy Shilkas: one takes the player at step 462, two bursts of 16 shells, lets it go at 704 |
| `ROCKETS_LIVE` | `ROCKETS.TRK` flown live | `FM15` | 3,200 | both Shilkas take the player (541, 560) and let it go (640, 672) without a shot |
| `T_S300` | `New missions/MISSIONS/Antiradar/T_S300.TRK` | `FM10` | 9,833 | an S-300 site with one launcher: from step 324 the player and its anti-radar missiles as targets, four missiles at them (352, 768, 1,088, 1,248), then empty: no reload ends |
| `SWEEP3` | `SWEEP3.TRK` | `FM10` | 2,883 | two pairs of fighters: a missile answered by decoys (486), air combat (mode 3) from 634, targets handed through a flight (1,152) |
| `T_A2A` | `New missions/MISSIONS/DOGFIGHT/T_A2A.TRK` | `FM11` | 765 | three fighters: the target handed at step 1, all three destroyed ("The destructions in the air", its recording) |
| `OUCH` | `New missions/MISSIONS/MISC/OUCH.TRK` | `FM11` | 19,901 | a bomber's attack (mode 5) from step 1, two pairs of escorts against the player's; the last decision at 8,075 |
| `T_DSHIP` | `New missions/MISSIONS/ANTISHIP/T_DSHIP.TRK` | `FM11` | 26,206 | an AWACS (mode 9) to 7,138, air combat of ten aircraft from 6,550 to 14,940; its two ships never fire and no AI attacks them |
| `PGM_1` | `New missions/MISSIONS/PINPOINT/PGM_1.TRK` | `FM11` | 22,168 | every attack: modes 8 (613), 6 (1,089), 7 (1,430), 5 (9,361), the wingmen let go (11), air combat from step 1; 17 units, 12 of them with targets: five guns, a Kub radar and its launcher, five other missile units |
| `SWEEP1_LIVE` | `SWEEP1.TRK` flown live | `FM15` | 3,200 | one ground-alert fighter: air combat from 1,183, the player its target at 1,664 |
| `S_LEAD_LIVE` | `S_LEAD_1.MIS` flown live | `FM15` | 3,200 | 19 AI aircraft in every mode but 8 and 11 (the missile defence, 12, from 267), 59 units: three S-300 track radars with their launchers, a Kub, guns, other missile units |
| `SWEEP4_LIVE` | `New missions/MISSIONS/SWEEP/4X4SWEEP.MIS` flown live | `FM15` | 3,600 | the player's four against four: the enemy's first target at 2,240, the attack order [ at 2,440 sends a wingman (its target at 2,441), the missile defence from 2,726, an AWACS |

- **The keys**: H at step 8 in every live flight; `S_LEAD_LIVE` `0x1A@160,0x1A@800,0x1B@1600,0x1A@2400` (`0x1A` is [,
  `0x1B` ]: no enemy within the orders' reach, no answer); `SWEEP4_LIVE` `0x1A@2440,0x1A@2520,0x1B@2960,0x1B@3040`, found by
  trial at 8 times (`NO_A2A3` before it: nobody there carries a missile, so nobody takes a target).
- **Their noise**: each step's `time.ms`; every other field the same in both runs of each but four tracks':
  - `T_S300` from step 5,441 and `T_DSHIP` from 7,856: the ground radar's point (`fc.point*`), which the picture
    writes, as `SHIP1`'s at 8 times ("M6c's references"). Both stay in the noise lists after M6e step 6: the two runs
    of each differ there because their own pictures fall on different steps, which no rule of the screen's drawing
    reaches.
  - `ROCKETS` and `PGM_1`: where a weapon met the ground (`ROCKETS` its objects 49 and 58 from steps 466 and 488,
    `PGM_1` its object 260 from 4,887) and the two hashes that hold the places. The normal speed does not cure it: two more
    runs of `ROCKETS` there differ from each other from step 431, in the count of hits too. Of its four runs three
    agree with each other and with this program at every impact but those two; at 49 the four have three places and this
    program a fourth. **Guess** as at `CAS_1_LIVE`: the ground read as the drawing paged it.
- **This program today** (2026-12-22): "The simulation's gate". `T_S300`, `ROCKETS` and `ROCKETS_LIVE` agree whole: a SAM
  site and a gun unit; `T_A2A`, `SWEEP3` and `SWEEP1_LIVE` since M6b steps 4 to 6: the air combat; `PGM_1` since M6b
  step 7: every attack on the ground; `OUCH`, `S_LEAD_LIVE` and `SWEEP4_LIVE` since M6b step 8: the AWACS, the attack
  orders and the radio. `T_DSHIP` agrees whole since 2026-12-23, the ground radar's point the picture writes left out
  from step 7,155 (M6e); since M6g step 7 (2026-12-24) with the point too, at its recording's pictures' moments.
- **Not recorded** then: a reload to its end, a tail gunner's target and gun (`OUCH`'s bomber is a tail gunner's type,
  but nothing comes within 1 km of it), the rockets' waypoint (6); since M6g step 9 each in missions flown live ("M6g's
  live missions": `T_CAP_1_LIVE`, `GENERAL4_LIVE`, `PILOT_6__LIVE`, `FLEETDEF_LIVE`), whole.
- **The time**: the tracks at 8 times, 14 runs, 4 at once, and `ROCKETS_LIVE`: 922 s; the other live flights, 6 runs: 434 s.
- **Their picture** (M6b step 10, recorded 2026-12-23 as "M6e's references", twice at the normal speed):
  `S_LEAD_LIVE-outside` (`frames/S_LEAD_LIVE-outside`), `S_LEAD_1.MIS` flown live as `S_LEAD_LIVE` to step 1,000 (its keys
  to then: H at 8, `0x1A` at 160 and 800), F2 from step 0, a frame every 40th step: the wingmen's radio's boxes at the
  top in most frames (the wingman's answers and calls). Each run's trace equals `S_LEAD_LIVE`'s reference to step 1,000
  (but `time.ms`); the pair differs in 6 of 24 frames by the time of day refreshed by the wall clock at dawn (palette
  colours by 1, up to 27 pixels). This program (**verified** 2026-12-23, `frame-S_LEAD_LIVE-outside`): every picture,
  world and final, the original's pixel for pixel, the radio's boxes, the AI aircraft and the units among them; the
  modern picture against it (`modern-agree-S_LEAD_LIVE-outside`, first measured): the world 98.37 % at least, 98.41 %
  on average, the overlay with the radio's boxes 93.81 % and 94.14 %. The units' antennae: `GATTACK4` and
  `SHIP1_LIVE-ship` ("M6e's references").

### M6e's references

The views F3, F4, F6 and F8 (M6e step 7), recorded 2026-12-22 by the developer's harness, each twice at the normal
speed, every frame's inputs and pictures (`frames/GATTACK4`, `frames/SHIP1_LIVE-ship` beside the others):

- **`GATTACK4`**: the track in its own views, a frame every 20th step: the cockpit to step 55, then F4 on a ground unit
  turned by the numpad (about 150 presses) and F4 again (the next unit, 272), Chase+ F7 (304), the tower F3 (336) and
  its place found again (432). Chosen as the track whose own keys hold F4 with its commands, the tower and the chase
  view; its simulation agrees whole (gate 515).
- **`SHIP1_LIVE-ship`**: `SHIP1.MIS` flown live as `SHIP1_LIVE` (whole in the gate), F8 from step 0 and keys of its own:
  the ship's camera place by numpad 7 (400, 480, 560), 9 (640, 720), the next ship (F8 at 1,000), 3 (1,200), 1 (1,300),
  5 (1,800), numpad * four times (2,000 to 2,030). No track holds F8 with its place's keys.
- **The pairs**: each run's trace equals the flight's reference trace (but `time.ms`); the pictures differ by a
  polygon's point by 1 in some frames (`GATTACK4` four up to 6 pixels and its smoke at 460, 3,336; `SHIP1_LIVE-ship` 29
  of 39 up to 32), the frames' `manifest-noise.txt` as `AIR6`'s; `reference-frames-<flight>` compares the pairs.
- **This program** (**verified** 2026-12-22, `frame-*`, `app-frame-*`, the unit cases on the reference frames): every
  input of every frame the original's (the cameras through every key above, the palette), the overlay's primitives and
  pixels the same; the world's picture apart only where the units' and the ships' antennas and guns turned to their
  targets in the original and rested here until M6b step 10 (`GATTACK4` 1,457 pixels at step 260, `SHIP1_LIVE-ship` up
  to 11,988, its gun turret beside the camera at 2,320). Since M6b step 10 (2026-12-23, the antennae aimed): `GATTACK4`
  3 pixels at most (a polygon's point by 1, which the pair disagrees on too), `SHIP1_LIVE-ship` 366 at most (the
  Udaloy's two dish antennae from step 1,040, whose model reads words past those its unit writes: the original's draw
  pool's leftovers, `scene.md` "The model's state words"; the gun turret and every other antenna the original's). Those
  are their ratchets (`tests/frames/`). Since M6e step 9 (2026-12-24) `GATTACK4` 0 and 2: its 3 pixels at 340 were
  shadows' corners by 1 under a sun the original refreshed at another step (`refreshed`, from the frame's input
  `camera.flags.step`), its 1 at 380 a polygon's random corner (`random`, as its others). `SHIP1_LIVE-ship` 9 and 9:
  the dish antennae read the draw pool's next item, the ground's dots, written there now (`scene.md` "The model's
  state words"); its 1 to 9 left a polygon's point by 1 at the items the two recordings disagree on too.

The map F10 and the clock F11 (M6e step 8), recorded 2026-12-22 the same way (`frames/SHIP1_LIVE-map`,
`frames/SHIP1_LIVE-clock`), both `SHIP1.MIS` flown live as `SHIP1_LIVE`, a frame every 40th step:

- **`SHIP1_LIVE-map`**: the map from step 0 turned by its commands (nearer, along, farther, the start; with Ctrl the
  larger steps down below 200,000, where the world is drawn at every picture), F2 and the map again (its place kept),
  F1 with the player ejected, the map again. **`SHIP1_LIVE-clock`**: the clock at 400 (its fast time), the cockpit at
  1,200, the clock at 2,000, the map at 2,400, the clock at 2,800. No track holds either view.
- **The pairs**: each run's trace equals `SHIP1_LIVE`'s reference trace but its scripted keys; the map's frames and
  palettes the same, the clock's but one colour by 1 at step 1,200 (`manifest-noise.txt`); the items the same but a
  `stamp`'s buffer address (`frames.md` "Frames without a world").
- **This program** (**verified** 2026-12-22): the map's every picture the original's pixel for pixel (the world's 62,
  the final 79, the 17 kept ones without a world), its inputs but the pictures' cadence; the overlay's items and pixels
  the same (the unit case adds the face the recorder leaves out at the view's first picture). The clock's face and
  the map's world in it the original's; its digits differ (18 to 85 pixels): in fast time the original's time ran
  32 s a picture ahead of the steps its pictures came at (the recording's pictures 40 steps apart), and its clock
  shows that time while this program's headless flight shows the steps'; after it the world's colours of that later
  time of day, up to 8 pixels at 1,840 to 1,960; the cockpit's frames draw the radar screen (M6e step 6). Those were
  its ratchets (`allow 8`, `allow-final 85`) until M6e step 9 (2026-12-24): each picture given the time its frame
  showed (`time recorded`, the frame's `time.steps`) and the time of day refreshed at the original's time at 1,840 to
  1,960 (`refreshed`, where the original drew a picture every 40 steps after the fast time), every picture is the
  original's but the cockpit's 2 pixels ("The pictures' ratchet"): 0 and 2. Before, a flight replayed with the clock's own advances (`--clock-from`)
  would close them, but cannot be split as the frames' flights are.

### M6e step 11's references

The rear-view mirrors on (`scene.md` "The mirrors"), recorded 2026-12-24 by the developer's harness, each twice at the
normal speed, with the option set in the harness's copies of the game (`su27.ini`'s block `+0x39` = 1); the flights'
lines as their flights' but the names (`<flight>-mirrors...`, which the unit cases read as the option:
`FrameFlightLimit.h`'s `mirrorsFlight`) and their `tests/frames/` files' `--mirrors on`:

- **`T_FREEF_TURNS-mirrors`**, **`T_FTOFF_CLIMB-mirrors`**: every 40th step, the cockpit panned by the numpad at 400
  (8), 720 (5), 880 (4), 1200 (5), 1360 (6), 1680 (5), 1840 (7), 2160 (5), 2320 (9), 2640 (5), 2800 and 2840 (8),
  3120 (5): each mirror drawn into its own buffer (100 to 300 primitives of `target` 0 a frame) and copied through its
  spans. **`AIR1-`**, **`CAS_1-`**, **`T_FREEF_TURNS-mirrors-straight`**: every 80th step looking ahead, the mirrors'
  set of cockpit pictures and no mirror in view.
- **The pairs**: each run's trace equals its flight's reference trace (but `time.ms`); the frames, palettes and items
  the same in four flights; `CAS_1-mirrors-straight` six frames apart by its explosions' and smoke's random corners
  (1,440, 1,840, 1,920, 2,000, 2,560, 2,640, up to 1,821 pixels: `manifest-noise.txt`, the rest `manifest-agree.txt`).
- **This program** (**verified** 2026-12-24, `frame-*`, `app-frame-*`): every world and every mirror of the four
  flights the original's pixel for pixel, every primitive of the mirrors (their camera, light and clip, the player's
  model in the side mirrors, the lamps after them in the pattern the mirrors left) the same; the final pictures but the
  2 pixels at the panel's left edge. `CAS_1-mirrors-straight` (its `random` and `craters` found by `--find-random`,
  `alone world`) 27 and 24 pixels at most: the craters' polygons, whose headings the search found only near the
  recording's (its ratchet, the first measured).

### M6g's survey

M6g's measure (`.claude/plans/roadmap-plan.md` M6g): every track of the game against the original, every mission
flown, measured 2026-12-24 before any of M6g's steps.

**The game's tracks**: 124 (`mission.md` "The game's files"): the 22 demos and 102 of `New missions` (96 under
`MISSIONS`, 6 in `Special Edition`); 35 `FM10`, 87 `FM11`, 2 `FM12`. This program plays all 124 to their ends
(`reborn-headless --play`, 3 at once: 267 s, 3.9 million steps, 12 by their own quit), none faults or hangs. 22 had a
reference already (15 demos, 7 of `New missions`), all whole in the gate ("The simulation's gate"). The other 102 (7
demos: `AEROS_S`, `AIR2` to `AIR5`, `SHIP2`, `SWEEP2`; 95 of `New missions`) were recorded on 2026-12-24 by the
developer's harness, each twice at 8 times the speed (`REBORN_TRACES_DIR`'s `m6g/`, its `README.txt`):

- **Cut short**: a whole recording of the largest is up to 9.6 GB a trace (the `EMAILCAM` campaign's tracks: 115,000
  to 188,000 steps, 700 objects and more), so each was cut short near 150 MB (the harness's `steps=N`): 50 whole, 52
  cut short, 818,606 of their 3,759,662 steps; 19 GB in all. Their runs: five lists, 4 at once, 74 minutes.
- **Names**: those of `New missions` were played from copies in the runs' `MISSION` folders; the names that come twice
  or more (`DURANDAL.TRK` five times, `MB1-0600`, `MB1-1000` and `MB1-1400.TRK` three times each) and those the
  harness cannot pass (`ALAN'S`, `WES'S`, `ils.trk`) from a folder of their own, so the trace's `flight.file`, which
  `trace-diff` compares, is the game's name. The flights' names: `DUR_<folder>`, `<campaign>_MB1-<n>`, `ALANS`, `WESS`,
  `ILS`.
- **The pairs**: each pair the same but each step's `time.ms` and, in 15, the ground radar's point from the step its
  runs first part there (the picture writes it, "M6c's references"; in their noise lists); 11 pairs part at a step of
  their own, and those flights are references up to there: the places of hits on the map (`map.hits.hash`: `DUR_RWY`,
  `KH-35`, `KMGU`, `OFAB-250`, `TB_D2_M1`, `URBACK`, as `ROCKETS`' and `PGM_1`'s, **guess**: a crater's box turned by
  the heading each run's memory gives it, as **verified** at `KH-35_N1`, `weapons.md` "Hits"), an aircraft's kind 0 in one run where the other's is 68, the Su-27's (`ALTTES` the player's for three
  steps, `MB2_ML` another Su-27's; cause not known), a missile's place by a unit or two (`SCRAMBLE`, `TB_SRUN`; below), the player at rest after its flight's
  end (`SPEED`, below).
- **At the normal speed** (speed=1, twice each, 443 s): `SCRAMBLE_N1`, `DUR_SWP_N1`, `DUR_ASHP_N1`, three of the
  table's flights again. `SCRAMBLE`'s pair is the same there (it parts at 8 times); `DUR_SWP`'s parts at 3,408 at both
  speeds; `DUR_ASHP`'s is the same at both, its runs at 8 times equal to those at 1.
- **Again with each step's pictures** (M6g step 7, 2026-12-24; the recorder's `pictures`, "Recording a reference" 8;
  speed=1, twice each, 4 at once, 1,909 + 2,220 s): `SCRAMBLE_N1` and `DUR_SWP_N1` again (the first pair without the
  pictures kept aside), and the other ten pairs that part at 8 times as `<flight>_N1`, cut as at 8 times. Their pairs:
  the same to the end `TB_SRUN_N1`, `SPEED_N1`, `KH-35_N1`, `MB2_ML_N1` (the kind 0 of `MB2_ML` and `ALTTES` comes with
  a run whose drawing faulted in the software rasteriser's span routine and went on, **guess**: memory that fault
  wrote); apart at the same step as at 8 times `URBACK_N1`, `TB_D2_M1_N1`, `KMGU_N1`, `DUR_RWY_N1` (a hit's place on
  the map) and `ALTTES_N1` (the kind 0 in run a), `OFAB-250_N1` at 4,172 (4,156); `SCRAMBLE_N1` at 3,312 and
  `DUR_SWP_N1` at 3,409, where their pictures refresh the sun at other steps. This program flown at each run's
  pictures (`--clock-from`, the pictures that ran no step too) agrees with it to the pair's step or the end
  (**verified** 2026-12-24; `tests/tracks/survey/<flight>_N1.txt`): whole `TB_SRUN_N1` 15,266, `SPEED_N1` 15,133,
  `MB2_ML_N1` 6,100 (since step 8 14,519, the whole track), `SCRAMBLE_N1` 3,407 and `DUR_SWP_N1` 3,558 (with either run); to the pair's step `URBACK_N1`
  10,205, `TB_D2_M1_N1` 20,648 (with run b to 24,981), `KMGU_N1` 5,106, `DUR_RWY_N1` 3,583, `ALTTES_N1` 7,287 (with run
  b whole), `OFAB-250_N1` 4,172 (with run b whole); and `KH-35_N1`, whose pair is the same, to 6,744: an effect at a
  hit placed a unit off (its y 0 against the original's 1), the first difference of this program at the normal speed:
  a shell that meets a crater's box in the original, turned by the heading the original's memory gives it (`weapons.md`
  "Hits", **verified** 2026-12-24), which no program can know; it stays at 6,744.
- **Recorded further** (M6g step 8, 2026-12-24; each step's pictures in the trace): the 48 flights this program agreed
  with to their cut (`until` the cut) and `MB2_ML_N1`, twice again at 8 times (`MB2_ML_N1` at 1), to the track's end
  (21) or to about 0.9 GB a trace (28), 1,200,778 steps, 73 GB (8 lists, 4 at once, 2 hours; the pairs they
  replace kept aside). The other `_N1` flights at the normal speed stay as recorded. Their pairs: the same to the end
  but 14. Where two runs' pictures fall on other steps: a missile's pose (`DUR_SWP` 3,381, `TB_SRUN` 15,201,
  `SCRAMBLE` 3,321, `SM_MB1-0600` 5,981, `GLORY2` 4,080, `INCAP` 17,876, `LST_KILL` 12,881) and the ground radar's point
  (`2IFBYSEA` 19,535, `DUR_GATK` 1,812, `ANTI-RAD` 5,537, `PILOT_2` 35; the last three's noise lists from there). Not by
  the pictures: a hit's place on the map (`DUR_ASHP` 5,502, `STRIKE1` 21,700, as `KH-35_N1`'s, **guess**) and an AI
  aircraft's wanted height in run a two steps before `TB_D1_M1`'s end (34,249: 503,340,644 where run b and this program
  have 0, **guess**: memory the original never set). This program (**verified** 2026-12-24, the `sim-` tests to the new
  `until`): every one whole or to its pair's step. 35 to their recordings' ends as recorded; the 11 that part by the
  pictures whole at their recording's pictures' moments (`--clock-from @reference`, each with either run, `PILOT_2`
  with its noise list); `DUR_ASHP`, `STRIKE1` (with run b to 25,129) and `TB_D1_M1` to their pair's step. No first
  difference of its own. The debriefings of the 19 whole ones the original's (`debriefing-<flight>`,
  `REBORN_TRACES_DIR`'s `m6g/debriefings/`).
- **This program against them** (**verified** 2026-12-24; the tests `sim-<flight>` of `tests/tracks/survey/`, each to
  the step measured): 61 agree with the whole recording (38 tracks whole, 23 to their cut), 6 up to their pair's own
  first difference, and 35 differ before. The 61: `1V1SU-27`, `1V5`, `1VS3SU27`, `1VS4SU27`, `2IFBYSEA`, `73S27`,
  `AERO2`, `AEROS_S`, `AIR2`, `AIR3`, `AIR4`, `AIR5`, `AIRSHOW`, `ALANS`, `ALT_REC`, `BARREL`, `CB1-1400`, `CHRIS5`,
  `DUR_PINP`, `GLIDING`, `GLORY2`, `ILS`, `INTERCEP`, `KGARTEN`, `KH-31P`, `LNR1_ML`, `LST_KILL`, `MA2A15`, `MA2A9`,
  `MA2G13`, `MA2G7`, `MB4-TBD`, `ME73S27`, `MGUNS27`, `MIN`, `MISSILEB`, `MSLS27`, `NOECM`, `NTMRLAND`, `SM1-0600`,
  `SM1-1000`, `SM1-1400`, `SM_MB1-1000`, `SPD_REC`, `STERRET2`, `STRIKE1`, `STUNTX`, `SURVLNCE`, `SWEEP2`, `SWEEP96`,
  `S_LEAD_8`, `TAIR6`, `TAIR7`, `TB_BEGIN`, `TB_D1_M1`, `TB_D1_M2`, `THE_LOT`, `THIERRY2`, `TJSTERRE`, `WESS`, `ZAB`.
  With M6e step 6 joined `SHIP2` agrees whole too, and nine whose first difference is the ground radar's point leave
  `fc.point*` out from there until M6g step 7 (Marek, 2026-12-24; the original computes it only at the pictures that
  draw the radar screen): with that, eight agree to their recordings' ends and `KH-35` to its pair's step.
  M6g's steps since (each **verified** with its flights; the table below holds what is left): with step 1 (the
  player's record without a player) the 16 tracks that place no player agree, 15 to their recordings' ends
  (`CB1-0600`, `CB1-1000`, `CB_MB1-0600`, `CB_MB1-1000`, `CB_MB1-1400`, `GAISAVEM`, `INCAP`, `SM_MB1-1400`, `TB1-0600`,
  `TB1-1000`, `TB1-1400`, `TB1-2200`, `TB_MB1-0600`, `TB_MB1-1000`, `TB_MB1-1400`) and `DUR_RWY` to its pair's 3,583;
  with step 4 (an AI aircraft's largest speed below the height 0) `DUR_ASHP` and `DUR_ASHP_N1` to their cut, 3,754;
  with step 5 (the ejection's end code in the player's step) `6DONE` whole, 11,507, and `SPEED` to its pair's 14,807;
  with step 3 (the drawn AI aircraft's switches moved on by the picture) `AIRSHOW2` whole, 7,847; with step 7 (a
  track flown at its recording's pictures' moments, `--clock-from @reference`) the nine whose first difference was the
  ground radar's point whole without their skips (`KH-35` to its pair's 6,746), `SOS` whole (step 2), and the four missiles that took the sun to their
  recordings' ends (step 6: `SCRAMBLE`, `DUR_SWP`, `TB_SRUN`, `SM_MB1-0600`; `SCRAMBLE` and `TB_SRUN` with run b by b's
  moments too).
  The others, each's first difference (the step, the field, the object's id; "steps" the recorded of the track's):

| Flight | Folder | Mode | Steps | The pair | This program's first difference |
|---|---|---|---|---|---|
| `ALTTES` | FLYING | `FM11` | 14,234 | apart from 7,287 | none to 7,287 |
| `DUR_RWY` | RUNWAY | `FM11` | 5,804 of 23,178 | apart from 3,583 | none to 3,583 |
| `KH-35` | Ground attack | `FM11` | 8,134 | apart from 6,746 | none to 6,746 |
| `KMGU` | Ground attack | `FM11` | 6,746 | apart from 5,106 | none to 5,106 |
| `MB2_ML` | Competition/KIROVSKO | `FM11` | 6,100 of 14,519 | apart from 5,494 | none to 5,494 |
| `OFAB-250` | Ground attack | `FM11` | 5,648 | apart from 4,156 | none to 4,156 |
| `SHIP2` | demo | `FM10` | 2,790 | the same | none (with M6e step 6's ground point) |
| `TB_D2_M1` | CAMPAIGN/TERRORIS | `FM11` | 29,785 of 49,444 | apart from 20,648 | none to 20,648 |
| `URBACK` | CAS | `FM11` | 15,118 of 23,484 | apart from 10,205 | none to 10,205 |

The first differences by their system (**verified** where said, else read from the traces):

- **The player's record without a player** (16: 13 of the `EMAILCAM` campaign's tracks, `GAISAVEM`, `INCAP`,
  `DUR_RWY`; none with a player in its object list at the start, in either program): the original's player's record holds at step 0 what no placed player
  sets: both engines' state `0xFF` and spinning 1, the three axes' `y` of the fine path 2.0 (`0x20000`), 32 decoys, the
  landing phase 0; this program's held zeros (1 for the landing phase). With M6g step 1 it holds the same (`sim.md`
  "The player's aircraft"), and all 16 agree to their recordings' ends (`DUR_RWY` to its pair's own difference).
- **The ground radar's point** (10, and 5 more whole within their noise lists): the radar screen's, M6e step 6, as
  `SHIP1`'s and `T_DSHIP`'s; with the six `fc.point*` fields left out from there all 10 agree to their recordings' ends.
  **Verified** 2026-12-24 (M6g step 7): the recording's pictures at 8 times fall every two steps or so, and the point
  is written only at the pictures that draw the screen; flown at those pictures' moments (`--clock-from`) all 10 agree
  with the point too (`KH-35` to its pair's step), and their skips are gone.
- **A missile's place by a unit** (4: `SCRAMBLE`, `TB_SRUN`, `DUR_SWP`, `SM_MB1-0600`): every one a missile of weapon
  type 3 (kind 63) in flight, its `x` 1 or 2 apart, where the original's own runs also part a few steps later (`SCRAMBLE`
  and `TB_SRUN` at 8 times, `DUR_SWP` at both speeds). **Verified** 2026-12-24 (M6g step 6): an infrared missile that
  took the sun flies along the sun's direction, which the picture refreshes every 9th picture (`sim.md` "What the
  simulation reads from the picture"); flown with the recording's frames (a trial of `--clock-from` for `--play`)
  all four agree with run a to their recordings' ends, `SCRAMBLE` and `TB_SRUN` with run b by b's frames too. At the
  normal speed (`SCRAMBLE_N1`, `DUR_SWP_N1`) the original also draws pictures that run no step, which no recording
  holds: with the steps' frames alone they still part a step later (3,313; 3,425). With step 7 (`--clock-from` for
  `--play`) the four at 8 times agree to their recordings' ends; at the normal speed, recorded again with each step's
  count of pictures and flown with them, `SCRAMBLE_N1` and `DUR_SWP_N1` agree to theirs too, each with either run.
- **The player at rest after its flight's end** (2: `6DONE`, `SPEED`): stopped on the ground, its cockpit word changing
  (`player.cockpit` `0x580F` to `0xD00F`); the original's pressure per mass is 0 for a step and its controls keep their
  last values a step more, this program's not; `SPEED`'s two runs part there by a step too. **Verified** 2026-12-24
  (M6g step 5): the cockpit's change is the ejection (Ctrl+E at rest), whose end code 4 ends the player's update in
  НАВ after the navigation's step, before its controls and its regime (`sim.md` "The flight's end").
- **An AI aircraft in its destroyed dive** (1: `DUR_ASHP`, id 63, mode 10): its speed 440 against this program's 444
  from step 2,368; the same at both speeds in the original. **Verified** 2026-12-24 (M6g step 4): diving into the sea
  it is below the height 0 there, its band of the largest speeds -1, and the original reads the word before the
  type's table (0); this program held the band at 0 (`sim.md` "AI aircraft"). With that both agree to their cut.
- **An AI wingman's wheel brakes** (1: `AIRSHOW2`, id 2, in formation (mode 4) on the runway, phase 3): at step 192 the
  original lets its wheel brakes go (the switch `0x100` off, its AI flags `0x8` on), this program keeps them.
  **Verified** 2026-12-24 (M6g step 3): the wingman takes the leader's switches with its flaps still moving more than
  `0x50` steps after they last moved, so its switch's move resets the parts and drops the brakes; in the original the
  picture's drawing of the wingman had moved its parts on to the end. Since the pictures move on the switches of the AI
  aircraft they draw as models (`sim.md` "What the simulation reads from the picture") `AIRSHOW2` agrees whole.
- **The look angles of a track** (1: `SOS`): at step 2,256, the track's grave key pressed and its controls' bit `0x20`
  held, the original's look elevation is 2,752 and its azimuth 0, this program's the other way round. **Verified**
  2026-12-24 (M6g step 2): the pictures' moments, not the track. The contact button in БВБ presses the padlock key,
  whose choice reads the last picture's camera and the drawn poses ("What the simulation reads from the picture"):
  the original's camera is of the picture two steps before (two steps a picture at 8 times), it chooses nothing and
  the cockpit's pan writes the look; this program's, a step later, takes aircraft id 8 (its cosine 14,220 against the
  limit 14,188) and keeps the track's look. Flown with the recording's frames (`--clock-from`, M6g step 7) `SOS`
  agrees whole, 9,261 steps.

**The game's missions**: 221 (218 `FM10`, 3 `FM15`: `MISC`'s `battle1`, `battle2`, `test`). Each flown by
`reborn-headless --mission --seed 1234 --keys H@8` for 8,000 and again for 64,000 steps (an hour and 7 minutes of
flight), 2 at once, a hard limit of 600 s each (**verified** 2026-12-24): all 221 fly every step, exit 0, none hangs
(64,000 steps in 9.9 s at most, 320 s for all); the four damaged missions of `HMASP` (`mission.md`) fly with their
warning, without their records. Compared with the original: the live references' (`T_FTOFF`, `T_FREEF`, `AIR6`,
`SHIP1`, `S_LEAD_1`, `4X4SWEEP` and five tracks' files flown) and, since M6g step 9, 30 more ("M6g's live missions"):
the other 180 are not recorded.

**The live flights**: the 13 references flown live (`FM15`: "M2's four", "M6a's references", "M6a's live flights",
"M6c's references", "M6b's references"; the two `*_CLOCK` and `T_FTOFF_PICTURES`) all whole in the gate, and M6g step
9's 30 ("M6g's live missions"): the three `FM15` files, a mission of each folder of `New missions`, a reload to its end,
a tail gunner's target and gun, the rockets' waypoint (6). Not recorded live: a flight with a joystick ("M6b's
references", `roadmap-plan.md` M6f).

**Record and replay** ("Record and replay"): what there is replays from a trace (its scripted controls, the window's
keys, `--clock-from`); this program writes no track (`*.TRK`) of a flight flown here, so neither it nor the original
can play one back yet.

### M6g's live missions

M6g step 9 (`.claude/plans/roadmap-plan.md`; about 30, Marek 2026-12-24, `decisions.md`): missions flown live by the
original as `SHIP1_LIVE` ("M6a's live flights"): the seed 1234, the split forced 0, H (the autopilot) at step 8, 3,200
steps (`GENERAL4_LIVE` 6,400), twice each at the normal speed by the developer's harness on 2026-12-24
(`REBORN_TRACES_DIR`'s `m6g-live/`, its `README.txt`; three lists, 4 at once, lanes 171..174: 1,021 + 1,022 +
1,223 s). Chosen by this program's own flights of all 221 missions (3,200 and 6,400 steps, a probe not kept): the most
of each folder's systems in 3,200 steps, and for the branches no live flight had reached the first missions where they
come. The missions of `New missions` were copied into the lanes' `MISSION` folders under their own names (none is also
in the game's `MISSION`); `BVR Level TEN.mis`, whose name the harness cannot pass, as `BVR_TEN.MIS` (its copy in
`m6g-live/files/`, which its test flies: `@references/`, "The simulation's gate").

- **The pairs**: 29 the same at every step and field but each step's `time.ms` and `pictures` (their noise lists);
  `MA2A16_LIVE`'s part at step 1,809 in an infrared missile's pose (weapon type 59, kind 256), one that took the sun,
  whose direction the picture refreshes every 9th picture (M6g step 6, "M6g's survey"): two runs' pictures at the
  normal speed fall on other steps.
- **This program** (**verified** 2026-12-24; the tests `sim-<flight>` of `tests/tracks/live/`, label `live`): all 30
  whole, and their debriefings the original's byte for byte (`debriefing-<flight>`, the original's
  `m6g-live/debriefings/`). Flown as recorded (a picture after each step) `MA2A16_LIVE` is run b's to its end and
  parts from run a at the pair's 1,809; flown at run a's pictures with the split still forced (`--split 0
  --clock-from`, allowed together since M6g step 9, `app.md`) it is run a's whole, and run b's by b's. No first
  difference of this program: none to fix, no step of its own.
- **Where the player is**: H does not take off, so in 19 of them the player stays on its airfield (Marek 2026-12-24:
  as it is); it flies in 6 and is destroyed in 4 by step 3,199.

| Flight | File | What it holds (from this program's flight of it, the same as the original's) |
|---|---|---|
| `BATTLE1_LIVE`, `BATTLE2_LIVE`, `TEST_LIVE` | `MISC/battle1.mis`, `battle2.mis`, `test.mis` (`FM15` files) | 114, 122 and 206 objects: air combat, formations, an AWACS |
| `PILOT_6__LIVE` | `ANTISHIP/PILOT_6_.MIS` | eleven AI aircraft at a rockets' waypoint (6) from the start, attacks on the ground, mounts reloaded from step 799, the missile defence |
| `IRONHAND_LIVE` | `Antiradar/IRONHAND.MIS` | anti-radar attacks (mode 8), attacks on the ground, an AWACS, destructions |
| `BVR_TEN_LIVE` | `BVR/BVR Level TEN.mis` | 53 objects, about 1,400 made: air combat's missiles, the missile defence, destructions |
| `D01-1000_LIVE` | `CAMPAIGN/EMAILCAM/CB_VS_MB/D01-1000.MIS` | 121 objects: take-offs, air combat, wingmen let go (mode 11), an AWACS |
| `BEGIN_LIVE` | `CAMPAIGN/MISSIONS/FREEDOMF/BEGIN.MIS` | air combat, formations, an anti-radar attack |
| `D1_M1_LIVE` | `CAMPAIGN/MISSIONS/TERRORIS/D1_M1.MIS` | take-offs, air combat, the missile defence, destructions |
| `RUS3_LIVE` | `CAMPAIGN/MISSIONS/X-CAMPAI/RUS3.MIS` | take-offs, air combat, bombing (mode 5), an anti-radar attack |
| `FLEETDEF_LIVE` | `CAP/FLEETDEF.MIS` | six AI aircraft at a rockets' waypoint from step 1,214, bombing and anti-ship attacks, an AWACS |
| `FURBALL_LIVE` | `CAP/FURBALL.MIS` | twenty aircraft's air combat, about 680 objects made |
| `T_CAS1_C_LIVE` | `CAS/T_CAS1_C.MIS` | guided bodies' runs at the ground (mode 6), nine mounts reloaded from step 831, a tail gunner's target at 1,280 |
| `BUFF_LIVE` | `Competition/HMASP/BUFF.MIS` | the folder's one whole mission: take-offs, air combat, an AWACS |
| `MB4_LIVE` | `Competition/KIROVSKO/MB4.MIS` | a course of 84 objects on the ground, no AI aircraft |
| `T_A2A_CO_LIVE` | `DOGFIGHT/T_A2A_CO.MIS` | air combat in formations, the enemies destroyed, a landing |
| `ESCORT2_LIVE` | `ESCORT/ESCORT2.MIS` | an escort: air combat, an AWACS, about 280 objects made |
| `LAND_LIVE` | `FLYING/LAND.MIS` | the folder's one mission: the player alone |
| `GROUND2_LIVE` | `Ground attack/GROUND2.MIS` | take-offs, air combat, bombing, an AWACS, mounts reloaded, destructions |
| `PILOT_2__LIVE` | `Ground attack/PILOT_2_.MIS` | about 740 objects made: attacks on the ground (modes 5 to 7), air combat |
| `INTRCPT7_LIVE` | `Intercept/INTRCPT7.MIS` | 79 objects: air combat, formations, an AWACS, the missile defence |
| `PILOT_8__LIVE` | `PINPOINT/PILOT_8_.MIS` | about 630 objects made: every attack on the ground, rockets' waypoints, destructions |
| `T_RWY_CO_LIVE` | `RUNWAY/T_RWY_CO.MIS` | attacks on the ground, eight mounts reloaded from step 1,231, the missile defence |
| `SCRAMBLE_LIVE` | `SCRAMBLE/SCRAMBLE.MIS` | take-offs, air combat, an AWACS |
| `T_REV_LIVE` | `SWEEP/T_REV.MIS` | about 680 objects made: air combat and attacks on the ground (modes 2 to 10) |
| `WOLFHOUN_LIVE` | `SWEEP/WOLFHOUN.MIS` | 95 objects: take-offs, air combat, an anti-radar attack, destructions |
| `MA2G13_LIVE` | `Special Edition/MA2G13.MIS` | about 690 objects made: attacks on the ground, the missile defence, a mount reloaded |
| `MA2A16_LIVE` | `Special Edition/MA2A16.MIS` | air combat and attacks on the ground, three mounts reloaded; its pair parts at 1,809 (below) |
| `T_CAP_1_LIVE` | `MISSION/T_CAP_1.MIS` (the branches) | mounts reloaded to their end from step 783 (8), a tail gunner's target from 1,203 and its gun from 1,260 |
| `GENERAL4_LIVE` | `MISSION/GENERAL4.MIS`, 6,400 steps (the branches) | a tail gunner's target from 5,667 and its gun, 57 shells |

The branches that no live flight had reached before ("M6b's references" "Not recorded"; `ai.md`): a ground unit's
reload to its end (`T_CAP_1_LIVE`, `PILOT_6__LIVE`, `T_CAS1_C_LIVE`), a tail gunner's target and gun (`T_CAP_1_LIVE`,
`GENERAL4_LIVE`), the rockets' waypoint (`PILOT_6__LIVE`, `FLEETDEF_LIVE`; mode 7 from the waypoint's kind 6). Each
was found by a count in this program's own flights of every mission (where the reload ends, the tail gunner's search
finds a target and its gun fires, the waypoint of kind 6 is set), then recorded.

### The modern picture against classic flat

M5's measure (`render-modern.md`): the modern renderer's picture of the same snapshot as classic flat's, at the same
size, through the frame's colours. `ctest`'s `modern-agree-<flight>`, the six reference flights,
later M6a's live ones, M6c's attacks (whole, below) and the others with a file in `tests/modern/`
(`tests/tools/ModernAgree.cmake`; `until <step>` in `tests/modern/<flight>.txt` would keep the pictures before that
step only; no flight has one): `reborn` flies the flight as headless (the arguments of `tests/frames/<flight>.txt`)
and at the steps of the recording's run 1 writes the classic frames and beside each the modern picture, drawn in a
hidden window at 640 x 480 in the flat look with the original's field of view and reach (the user's folder's settings
with `ground-distance`, `object-distance` and `detail` at 1 and `object-detail` the game's; `app.md` "The flight's
pictures");
`frame-diff --rgb --manifest --view` gives each picture's share of the view's pixels whose colours agree with the
classic 3D world's (`frames.md` "frame-diff"). The test passes while the lowest share is not below
`tests/modern/<flight>.txt`'s `agree` and their average not below its `average`, every picture of the recording
written; the ratchet is raised as M5's steps land (the script says when it can be), never lowered, kept less than 0.1
below the measured share (the drivers' rounding). Skipped without the game, the frames or a window with OpenGL.

**The depth's bits** must not decide what the ground shows: `modern-agree-depth24-<flight>` is the same test, against
the same ratchets, with the target's depth packed with the stencil, 24 bits (`reborn --packed-depth`, as AMD's and
Apple's drivers have it and nearer to the player's window), where Intel's driver gives 16. The two meet since
2026-12-25 (concave faces cut by their ears, faces in almost one plane layered in the original's order:
`render-modern.md` "The ground", the contested faces); lowest and average, measured on the Intel Iris Xe, the flights
that moved:

| Flight | Before, 16 bits | 16 bits | 24 bits | The ratchets |
|---|---|---|---|---|
| `KVOTCHUR_TURNS` | 82.37 %, 94.53 % | 82.57 %, 95.29 % | 82.54 %, 95.29 % | 82.5, 95.25 |
| `KVOTCHUR_TURNS-outside` | 82.94 %, 95.62 % | 88.00 %, 96.20 % | 88.00 %, 96.21 % | 87.95, 96.15 |
| `AIR6_ROUTE-outside` | 93.53 %, 96.81 % | 94.24 %, 96.84 % | 94.82 %, 96.87 % | 94.2, 96.8 |
| `T_FREEF_TURNS` | 91.78 %, 96.32 % | 91.95 %, 96.37 % | 91.95 %, 96.37 % | 91.9, 96.3 |
| `T_FREEF_TURNS-mirrors` | 91.05 %, 97.14 % | 91.10 %, 97.18 % | 91.10 %, 97.18 % | 91.0, 97.1 |
| `T_FREEF_TURNS-outside` | 88.07 %, 94.68 % | 88.19 %, 94.72 % | 88.18 %, 94.71 % | 88.1, 94.65 |
| `T_FTOFF_CLIMB-outside` | 91.33 %, 97.20 % | 91.36 %, 97.23 % | 91.37 %, 97.23 % | 91.3, 97.1 |

`AIR6_ROUTE` and `GATTACK1-outside` moved by 0.01; the other flights by nothing. What it costs (`T_FREEF_TURNS`' keys
at 1920 x 1080 in a hidden window at 144 Hz, the Iris Xe, one run each, before and after): the depth passes' CPU time
0.39 and 0.62 ms on average in the flat look, 0.31 and 0.39 ms in the smooth one (the latter's second run beside other
work on the PC, so likely less).

The overlay the same way (M5 step 9): the modern picture drawn again with the 2D overlay over it
(`<frame>-modern-overlay.bmp`, `modern-overlay.txt`) against classic flat's final picture in the overlay's pixels
(`frame-diff --rgb --overlay`: outside the view's rectangle, or where classic's final picture differs from its 3D
world). Two kinds of picture, each with its own pair of ratchets, told apart by the overlay's number of pixels
(`--overlay-is`, `--overlay-not`): **the status line alone** (the outside views, F5, F6, the tower: 640 x 18 = 11,520
pixels, its traced glyphs antialiased, so 93.5 to 96 % by its text) holds `status` and `status-average`; every other
overlay (the cockpit, with the mirrors too; the radio's boxes over an outside view) holds `overlay` and
`overlay-average`. A file with a ratchet for a kind its flight does not show, or without one for a kind it does, fails
the test, and so does a count of the two kinds together that is not the recording's. No flight of `tests/modern` shows
the map (F10) or the clock (F11). 2026-12-20: the cockpit flights' F1 frames 99.30 % lowest and
99.35 % on average (the HUD's lines and the glyphs' edges antialiased, the HUD a pixel nearer its nose); the status
line of F2 94.3 to 94.8 % (its glyphs' edges).

2026-12-22, M6e step 5 (the instruments and lamps drawn by both renderers; before, by neither, so their pixels were the
panel's in both): lower in the seven flights with a cockpit's view, whose ratchets were measured anew (Marek,
`decisions.md`); the world's shares and the other flights' are as they were:

| Flight | Lowest, average | The ratchets before | The ratchets |
|---|---|---|---|
| `AIR1` | 94.77 %, 96.75 % | 94.7, 96.9 | 94.7, 96.7 |
| `T_FTOFF_CLIMB` | 98.81 %, 98.93 % | 99.3, 99.3 | 98.75, 98.9 |
| `T_FREEF_TURNS` | 98.83 %, 98.90 % | 99.3, 99.3 | 98.8, 98.85 |
| `AIR6_ROUTE` | 98.81 %, 98.97 % | 99.2, 99.3 | 98.75, 98.9 |
| `KVOTCHUR_TURNS` | 98.76 %, 98.86 % | 99.2, 99.3 | 98.7, 98.8 |
| `CAS_1` | 98.21 %, 98.39 % | 98.6, 98.9 | 98.15, 98.35 |
| `PINPOINT` | 98.33 %, 98.51 % | 98.8, 98.9 | 98.3, 98.45 |

2026-12-23, M6e step 6 (the radar screen drawn by both renderers; before, by neither, so its box was the panel's
picture in both): lower again in the six flights whose cockpit frames show it, measured anew as step 5's were; `AIR1`
and the world's shares are as they were (its pan keeps the screen out of the frame):

| Flight | Lowest, average | The ratchets before | The ratchets |
|---|---|---|---|
| `T_FTOFF_CLIMB` | 98.71 %, 98.83 % | 98.75, 98.9 | 98.6, 98.7 |
| `T_FREEF_TURNS` | 98.73 %, 98.80 % | 98.8, 98.85 | 98.6, 98.7 |
| `AIR6_ROUTE` | 98.73 %, 98.87 % | 98.75, 98.9 | 98.6, 98.75 |
| `KVOTCHUR_TURNS` | 98.67 %, 98.77 % | 98.7, 98.8 | 98.55, 98.65 |
| `CAS_1` | 97.88 %, 98.09 % | 98.15, 98.35 | 97.75, 98.0 |
| `PINPOINT` | 98.25 %, 98.42 % | 98.3, 98.45 | 98.15, 98.3 |

2026-12-24, M6e step 6's camera picture (what the radar screen's camera draws of the world, in both renderers): lower
in `PINPOINT` alone, whose cockpit frames show it; the modern renderer draws it at its own detail, smooth ground where
classic has the original's coarse tiles, so its box agrees with classic only in part, as it should (Marek):

| Flight | Lowest, average | The ratchets before | The ratchets |
|---|---|---|---|
| `PINPOINT` | 96.90 %, 97.64 % | 98.15, 98.3 | 96.8, 97.5 |

**The six attack flights whole** (M6e step 9, 2026-12-25; the ratchets by Marek's decision of 2026-12-24,
`decisions.md`). The shares are the lowest and the average, the world's, the cockpit's overlay's and the status line's;
"before" the ratchets over the first pictures, up to the step named (the overlay's then of both kinds):

| Flight | Before: to, the world; the overlay | The world | The cockpit's overlay | The status line | The ratchets: the world; the overlay; the status line |
|---|---|---|---|---|---|
| `CAS_1` | 800, 92.75, 97.05; 97.8, 98 | 74.15 %, 96.76 % | 97.28 %, 98.08 % (26 pictures) | 94.92 %, 95.28 % (8) | 74.1, 96.7; 97.2, 98.0; 93.5, 95.2 |
| `CAS_1-outside` | 702, 94.6, 96.2; 94.5, 94.8 | 90.51 %, 95.74 % | | 94.46 %, 94.85 % (34) | 90.45, 95.65; 93.5, 94.8 |
| `GATTACK1` | 480, 96.4, 97.2; 94.9, 95.05 | 94.30 %, 97.25 % | | 93.56 %, 95.01 % (27) | 94.25, 97.2; 93.5, 94.95 |
| `GATTACK1-outside` | 192, 98.0, 98.0; 94.9, 94.9 | 93.92 %, 96.01 % | | 94.38 %, 94.74 % (27) | 93.85, 95.95; 93.5, 94.7 |
| `PINPOINT` | 1,040, 96.3, 98.0; 97.45, 97.95 | 96.38 %, 98.18 % | 97.57 %, 98.14 % (21) | 93.61 % (1) | 96.3, 98.1; 97.5, 98.05; 93.5, 93.55 |
| `PINPOINT-outside` | 1,280, 94.4, 95.95; 94.6, 95.0 | 94.43 %, 96.29 % | | 94.44 %, 94.93 % (22) | 94.4, 96.2; 93.5, 94.85 |

`status` is one value for the six, just below the lowest of them all (`GATTACK1`, step 2,000), so the script says of
the others that it can be raised. What each fall below the ratchets before comes from (the picture looked at):

- `CAS_1`'s world, step 1,520 (74.15 %): the cockpit in a plume's thin smoke; a plume's density moves with the age
  here, so a puff's pattern differs from classic's between its steps.
- `CAS_1`'s overlay, step 1,280 (97.28 %): a cockpit panned up. All that does not agree is the HUD's antialiased lines
  and glyphs and the compass's; the panel, most of the other cockpit pictures' pixels, is not in it (61,350 pixels, not
  149,000).
- `CAS_1-outside`, step 1,520 (90.51 %): the aircraft in an explosion's smoke, which lies before or behind it by each
  pixel's depth, in classic as a whole (`render-modern.md` "The bodies in the air"), and the explosion's random shapes.
- `GATTACK1`, step 1,680 (94.30 %), `GATTACK1-outside`, step 1,280 (93.92 %): the bands' and the far styles' edges a
  row apart, the roads a pixel, the far meshes this renderer keeps at the horizon.
- The averages: the same causes, and a plume's farthest puff, which comes in gradually here (`CAS_1` at 880).

**The other flights'** ratchets of the overlay (2026-12-25): in the outside views of `AIR1`, `AIR6_ROUTE`,
`KVOTCHUR_TURNS`, `T_FREEF_TURNS` and `T_FTOFF_CLIMB` every picture is the status line alone, the values moved to the
new names. Two flights have both kinds, each measured:

| Flight | Before (both kinds together) | The other overlays | The status line | The ratchets |
|---|---|---|---|---|
| `AIR1` | 94.7, 96.7 | 98.85 %, 99.03 % (7 pictures) | 94.77 %, 95.24 % (11) | 98.8, 99.02; 94.7, 95.23 |
| `S_LEAD_LIVE-outside` | 93.7, 94.0 | 93.81 %, 93.97 % (19, the radio's boxes) | 94.59 %, 94.79 % (5) | 93.75, 93.95; 94.5, 94.75 |

**Errors of the modern renderer that the later pictures showed, fixed** (`render-modern.md`):

| Where | What | Fix |
|---|---|---|
| the radar screen's scope (Marek's `T_FTOFF` step 1,061) | its patch over the lower corners drawn as the box of its corners: a dark band over the scope's lower third | a polygon that is not a box filled as the original's spans |
| the radar screen's camera | the view's dots near the camera drawn black in it | the screen camera's own flags |
| the TV picture (`PINPOINT` 400 to 960) | none of the cells' objects (the target, its hangars) | the cells' objects through the screen's tables and light, in the view's depth passes (in one pass the ground hid them) |
| `GATTACK1` 2,160, the tower | a wall of a large object near the tower that its side's face list leaves out | a model's faces by its side |
| `CAS_1` 1,520, the cockpit in a plume's thin smoke | the puff at the eye left out (36.65 %) | drawn over the view (74.15 %) |
| `CAS_1` 1,840 and 2,400, `CAS_1-outside` 1,760 and 1,840 | plumes with the fires at their sources missing: their reach measured by the straight way | measured by the original's scaled depth (`CAS_1` 2,400: 95.32 to 95.49 %) |

What does not agree, measured in every fourth picture of five flights against the pictures from before the instruments:
of the 1,100 to 2,050 pixels a picture that the instruments change in classic, 81 to 85 % have the same colour in the
modern one, the rest are the needles' and glyphs' antialiased edges and the attitude ball's tape at its unrounded row
(0 or 1 pixel from classic's rounded down); 180 to 300 more lie within 2 pixels of them. Every other pixel of the overlay
is as before (but about 40 a picture on the HUD's lines, at most 6 of 255 apart).

2026-12-20, M5 step 6 (the bands, the sun, the ground and the objects), step 5's shares before it:

| Flight | Lowest | Average | Step 5 | What does not agree |
|---|---|---|---|---|
| `AIR1` | 88.65 % | 94.56 % | 77.17 %, 88.78 % | the models' and polygons' edges a pixel apart, the parts classic draws over others in its order |
| `AIR1-outside` | 94.72 % | 95.83 % | 83.64 %, 93.00 % | the aircraft's edges, the shadows of the cells' objects |
| `T_FTOFF_CLIMB` | 96.70 % | 98.59 % | 96.12 %, 98.52 % | the polygons' edges a pixel apart, the dots |
| `T_FTOFF_CLIMB-outside` | 91.33 % | 97.19 % | 90.24 %, 95.77 % | the aircraft's edges |
| `T_FREEF_TURNS` | 91.78 % | 96.32 % | 91.78 %, 96.31 % | the meshes' and polygons' edges a pixel apart (the classic 16-bit camera space and edge walk) |
| `T_FREEF_TURNS-outside` | 88.07 % | 94.68 % | 87.21 %, 93.37 % | the aircraft's edges, the ground's edges |

Above the ground classic draws, the bands agree but for single pixels where a band's edge crosses a row: the classic
edge walk's rounding (`render-classic.md` "The polygon") against the exact line.

### The modern picture in OpenGL ES 2.0

The modern renderer uses OpenGL ES 2.0's feature set only (`render-gl.md`), so the phones can draw it (M8). Kept by
`ctest`'s `modern-es2-<flight>`, the six reference flights (`tests/tools/ModernEs2.cmake`): the modern pictures of
`modern-agree-<flight>` (the world alone and with the overlay, 640 x 480, the flat look, the original's field of view,
reach and detail) drawn twice, in a hidden window with `--gl core` (desktop GL 3.3) and with `--gl es2` (OpenGL ES
2.0: the desktop driver's ES profile; the script fails when the log names no ES context), and compared with
`frame-diff --rgb-both --manifest` (`frames.md` "frame-diff"). **The rule**: in every picture at least 99 % of the
pixels have the same colour, and no pixel's colour is more than 3 apart in a channel. Antialiasing is off in both:
the pictures are drawn into a target of one sample (ES 2.0 has no multisampled framebuffers on this driver,
`render-gl.md` "The optional features"), whatever the window's samples. The renderer asks for no optional feature, so
the ES 2.0 context's optional features (this driver has some) do not change what it draws. Skipped without the game,
the frames or a window with either context.

**Verified** 2026-12-20 (Windows 11, Intel Iris Xe, "OpenGL ES 2.0 - Build 32.0.101.7085"):

| Flight | The world | The overlay: the lowest share the same, the largest difference |
|---|---|---|
| `AIR1` | the same in every pixel | 99.65 %, 1 |
| `AIR1-outside` | the same in every pixel | the same in every pixel |
| `T_FTOFF_CLIMB` | the same in every pixel | 99.57 %, 2 |
| `T_FTOFF_CLIMB-outside` | the same in every pixel | the same in every pixel |
| `T_FREEF_TURNS` | the same in every pixel | 99.59 %, 2 |
| `T_FREEF_TURNS-outside` | the same in every pixel | the same in every pixel |

**Verified** 2026-12-21 (Windows 11, AMD Radeon RX 6800, its driver's ES 2.0 profile): every picture of the six
flights, the world and the overlay, the same in every pixel.

The overlay's differences lie in the cockpit's view (F1 only): the cockpit's picture smoothed by its shader and the
HUD's antialiased vectors (`render-modern.md` "The overlay"), the drivers' two compilers rounding the fragment
shaders apart. The window in an ES 2.0 context: `app-window-independence-gl-es2` ("The independence of the
simulation"). Mesa's ES 2.0 in WSL is not installed on this machine (`render-gl.md` "Tests"): the comparison runs on
Windows only.

### Classic smooth's pictures

The original's OpenGL driver's picture (M6f, `render-classic.md` "Classic smooth: the picture drawn") has no references
of the original: its calls are verified against the original's routines by x86 (`render-classic.md` "Tests",
Marek's option (d), `decisions.md` 2026-12-23), its picture by eye. Kept by `ctest`'s `smooth-<flight>`, all 23
reference flights (`tests/tools/SmoothPictures.cmake`): `reborn --pictures ... --renderer classic-smooth` draws the
smooth picture of each step of the recording's first run beside the classic frame, in a hidden window, twice with `--gl
core` and once with `--gl es2`, and `reborn --headless --pictures` the classic frames alone. **The rules**: the classic
frames written beside the smooth pictures are those written without them (`digests.txt`); the two GL 3.3 runs draw
the same pictures, every pixel; in ES 2.0 every picture has GL 3.3's colour in at least the flight's `es2-agree` share
of its pixels and no channel differs by more than its `es2-within`; the pictures shown as the 8-bit frame are, every
pixel, that frame through its palette converted on the CPU; no picture drawn by GL has fewer colours than the flight's
`colours`. On the Mac, which has no OpenGL ES of its own, all of it but the ES 2.0 pictures. The bounds in
`tests/smooth/<flight>.txt` are the first measured (2026-12-23, Windows 11, Intel Iris Xe; the tests stay on that card
where there are two, as `modern-agree-*`), never loosened, but the fewest colours of `CAS_1` and `PINPOINT`, which are
an AMD Radeon RX 6800's, one colour fewer than Intel's (142 and 162; 2026-12-30, `decisions.md`). The M1's fewest colours are Intel's in every flight but four,
which have one fewer (`colours-mac`, 2026-12-25): its pictures have Intel's colour in at least 97 % of their pixels (99 %
in most; the rest edges and rounding), but one picture in 88.6 % (`CAS_1` step 1440: one shade of a large face, no
channel by more than 8). ES 2.0's differences are of 1
(the drivers' rounding of the shading between corners and of the blending): 5 flights the same in every pixel (the
views of the 8-bit frame), the others from 93.70 % (`CAS_1`) to 98.99 %. The bounds were measured with the map's
polygons cut convex (`render-classic.md`).

### The pictures on Android

`tools/android/pictures.sh <traces>` has the application draw what `modern-es2-*` and `smooth-*` draw (every flight they
have, the same command line and steps) and compares it with the OpenGL ES 2.0 pictures those tests left in Windows' build
folder. **The rule**: in every picture at least 98 % of the pixels have the colour within 3 in each channel; the classic
flat frames written beside them are the same byte for byte. A lower share than in one machine's two contexts, as another
rasteriser decides the edges and which of two of the ground's faces in one plane lies in front.

**Verified** 2026-12-26 in the emulator (Android 15, its software renderer SwiftShader, OpenGL ES 3.0) against Intel's
OpenGL ES 2.0 on Windows: 44 runs (19 of the modern picture, 25 of classic smooth), every one of the 1,808 classic flat
frames the same. The modern picture: at least 99.40 % in every picture but `AIR6_ROUTE-outside`'s step 1440, 98.63 % (the
ground's faces). Classic smooth: at least 99.74 % (without the allowance of 3 `CAS_1`'s step 1440 has 86.48 %: one shade of
a large face, as on the Mac). Not yet run: a device's own driver.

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
- **The `FM15` split**: each record also holds the step's 1/128 s part: how many of its 128 Hz steps ran after the
  objects' step (the next step runs the rest before its own); the references are recorded with it forced to 0 (all 8
  before the objects). The replay takes it as input.
- **An incomplete run** (it ends early, faults out, hangs) fails at the last step it reached; a trace shorter than the
  reference differs at its end.
- **The original's repeatability**: every reference is recorded twice. A field that differs between the two runs is
  that flight's noise and is not compared (the flight's noise list, `trace.md` "The noise list"); a flight whose state
  differs between the two is not a reference.
- `reborn --game <folder> --play <track> --headless --trace <file>` (or `reborn-headless`) writes the same trace;
  `tools/trace-diff` names the first step, object and field that differ, with both values (`trace.md` "trace-diff").

## Recording a reference

The references are the original's traces, written by the developer's own harness on the developer's machine (not
part of this repository, `decisions.md` 2026-12-19). It runs the player's SCE 1.5 game and writes the trace with this
repository's own writer (`trace.md` "The recorder writes this format"). The procedure:

1. **A copy of the game folder per run**: the game writes into its folder (the debriefing, logs), so each run plays
   from a copy of its own, never the player's folder; the runs of a set go at once, one copy each.
2. **The flight**: a track is played as it is (its controls are in the file). A mission is flown live from its start
   with the keys given per step, the mission head's random seed fixed and the split forced to 0; the harness ends it
   after the steps the script gives (the script's last step). A track's file can be flown live the same way, as the
   mission it holds (`KVOTCHUR_TURNS`).
3. **The moment of a record**: where the original's main loop handles the keys after a step: after the step's objects,
   removals, messages, the clock's step and the step's remaining 128 Hz steps; before the next step's track records,
   the drawn poses and the drawing (**verified** 2026-12-19: a record's clock is its step's). The object list is the
   objects the simulation steps, in its order; the objects that never step (buildings and the other fixed ground
   objects) are kept apart by the original and are not in the trace.
4. **The keys**: the harness puts a key into the game's key queue as a step starts; the original handles it at the
   loop's top after that step, so the trace's control is written at the next step, the first that sees it. The game
   window's own keys are dropped: a key typed on the desktop would reach the run whose window has the focus ("The
   reference frames").
5. **The end**: the track's last record, or a track's own quit (its recorded quit key: the flight ends there, not
   after the steps the next picture would run before the end dialog): finished. The script's last step: finished. A
   step limit before a track's end, the game ending the flight, a fault that ends the game, or no step for 3 s (a
   hang, a dialog): cut short, with the reason and the last fault. A run killed from outside stays unfinished.
6. **Twice, then `trace-diff`**: each flight is recorded twice and the two compared; what differs is the flight's
   noise (`trace.md` "The noise list").
7. **The speed**: the harness can run the game n times faster (more steps per picture). A track's state per step does
   not depend on it (**verified** 2026-12-19: `AIR1`, `AIR2`, `AIR4`, `AEROS_D`, `CAS_2`, `GATTACK1`, `SHIP1`, `SWEEP1`, `SWEEP2` the same at
   the normal speed and at 8 times). A live flight's can: `GENERAL5` (seed 1234, the autopilot) flown at 4 and 8 times
   differs from the normal speed from about step 3,840 in one missile's pose, and its two runs at 4 or 8 times differ
   from each other there too, while its two runs at the normal speed agree for 4,000 steps; `T_FREEF` and `S_LEAD_1`
   (1,600 steps) and M2's two live flights (3,200 steps) are the same at both speeds (**verified** 2026-12-19). The
   cause (**read** 2026-12-19, its check M6c): an infrared missile's step reads the sun's direction and light, which
   the picture sets every 9th picture from the time of day (`sim.md` "What the simulation reads from the picture"): at
   the normal speed that is every few steps, at 8 times every 16 or more and at moments the wall clock picks, so a
   missile near the sun's cone is lost to the sun (or not) at another step. So tracks are recorded at 8 times, live
   flights at the normal speed; a track's frames at the normal speed too (9).
8. **The clock's time**: the recorder writes each step's `time.ms`, the time its picture set (`trace.md`). Without the
   split forced (the harness's `split=clock`) a live flight flies with the split the wall clock gives; two runs then
   differ (from step 0, in the split) and each is replayed from its own times ("The simulation's gate"). Since
   2026-12-24 (M6g step 7) it also writes each step's `pictures`, the pictures drawn before the step's own (the
   original's count): at the normal speed about four a step under the shim, most of them running no step; a replay
   with `--clock-from` draws those too (`app.md`). Two runs differ in it as in `time.ms`: a noise list of a
   recording since then holds `field pictures` too.
9. **The frames** (`frames.md`, "The reference frames"): with the trace, the frames of every n-th step of the
   trace's numbering. The picture of a step is the one drawn after its end, before the next step: a picture whose
   clock would run past a wanted step is held there (the next catches up; the steps the same). The view keys of a
   flight (F2 at step 0) go into the key queue as the step keys but are not the trace's controls. What a frame holds
   is taken from the original's own drawing: the final picture as the window shows it and its colours, the frame
   right after the view's 3D scene is drawn, every call to the software rasteriser's routines from the step's end to
   the present with its drawing state, the camera and the time of day's state at the scene. At 8 times the speed the
   time of day's refreshes come at other steps in two runs and move pixels of the world, so the frames are recorded
   at the normal speed.

What the first recordings gave (**verified** 2026-12-19, the original under the harness, two runs each): all 22 demo
tracks at 8 times and the live `T_FREEF` and `S_LEAD_1` (1,600 steps, seed 1234, the autopilot on at step 8) the same
at every step under `trace-diff`, every field: **no noise** in any of them (the original's own hashed bytes differed
between two runs in four demos; the named fields do not). The simplest demo is `AIR1` (the player alone, 1,500 steps,
the track quits itself). A run cut short is marked so: `AIR1` stopped after 600 steps is `cut short` with its reason
and differs from the whole flight at step 600. The time: all 22 demos and the two live flights, twice each (48 runs,
12 at once), 163 s; `AIR1` alone about 20 s; a live flight takes its own length (1,600 steps: 100 s).

## Frames

**The reference frames** (M4 step 2, accepted 2026-12-20): `AIR1`, `T_FTOFF_CLIMB` and `T_FREEF_TURNS` every 80th
step, in their views and in F2, twice each, the original as shipped; each pair the same in every final picture,
palette and primitive and in the 3D world inside the view ("The reference frames" under "The reference flights").
Their primitives drawn again by this program's rasteriser give every frame's 3D world and final picture pixel for
pixel (`frame-replay-*`, M4 step 3), so a later difference in a frame of this program points first at the
primitives the scene makes.

- Classic flat makes 8-bit frames; they are compared pixel by pixel with the original's frames at the same steps,
  wherever two runs of the original agree with each other. The count of differing pixels is reported, not only "equal
  or not".
- **The frame's file** (`frames.md`): an 8-bit BMP any viewer shows (the final picture and its colours), with the
  picture's inputs (the step, the picture's number, the view and its rectangle, the camera, the time of day's state),
  the 3D world's picture before the cockpit and the HUD, and the 2D primitives the scene gave the rasteriser; a
  manifest per flight names its frames. The references hold all three pictures' parts (`decisions.md` 2026-12-19), so
  a difference is told apart as the 3D pipeline's (the primitives) or the rasteriser's (their pixels).
- **`tools/frame-diff`** compares two frames, or two flights' frames by their manifests: with the reference's second
  run (`--pair`) what the two runs disagree on is the frame's noise and is left out (pixels, colours, inputs,
  primitives); a rectangle, the view's rectangle or a mask limits the pixels; it counts the pixels that differ (the
  first with both values, a picture of them), names the first input or primitive that differs with both items, and
  `--allow` sets how many pixels may still differ while a stage closes in on them.
- The chase view moves by the wall clock between pictures (**read**): its frames are compared only where the two
  originals agree.
- What is compared grows with the milestones: in M4 the 3D world (terrain, models, sky) with the cockpit and the HUD
  masked; whole frames once M6 has drawn everything.
- The debriefing (`debrf.tmp`) is compared byte by byte by its own tests (`debriefing.md` "Tests").
- The first frames compared (M2, by hand, `pictures.md`): the original's 8-bit frame with its start picture and with
  the cockpit by day against the data viewer's pages; in `ctest` the viewer's capture is compared pixel by pixel with
  the converted picture (`app.md` "Tests").

## The independence of the simulation

The simulation's input is the mission, the controls of each step and the clock: when the program advances it and by
how much (each picture's advance, `sim.md` "The time loop"; where the simulation reads what the picture writes, the
pictures' moments are those advances, `sim.md` "What the simulation reads from the picture"). With the same input the
state is the same whatever draws it. A permanent test replays one recorded clock sequence through: headless; each
renderer; F12 switched during the flight; sound off; irregular drawing times. All traces must be equal. The first
(M3 step 10): `sim-T_FTOFF_PICTURES`, a recorded clock flown headless with about 3,200 pictures more put between at
random moments: the same trace as the original's. The window's (M4 step 10, `app.md` "A flight in the window"):
`app-window-keys`, `T_FREEF.MIS` flown in the window by its wall clock with a key script (sped up by Ctrl+A, F2 and F1
on the way): the same trace as the same command line headless (**verified** 2026-12-20, 1,200 steps in about 90
frames). F12 and the display's rate (M5 step 3): `app-window-f12`, the same flight at a display clock of 144 Hz
(`--display-clock 144`: the loop's clock a refresh of 1/144 s per picture, no waiting) with F12 pressed five times
(`--press`: modern, classic flat and back), the same trace as headless; its `--frame-times` read back by
`reborn_frame_times_check` (five switches, each the mode's change, a refresh of 1/144 s per line, nothing missed).
The smooth motion (M5 step 7): `app-window-smooth-off`, `-interpolate`, `-predict`, the same flight at 144 Hz with
`--smooth <way>` and F12 twice, the same trace as headless; their `--frame-times` read back with `--smooth <way>`
(every modern refresh drawn by the way, the drawn state's delay measured, the whole ground made before the first). The window tests run their window hidden
(`--hidden-window`), each in its own user's folder (`--user`: the settings' defaults, so the modern picture at the
start).

The independence tests (M5 step 10, M5's gate): `app-window-independence-<way>`, `app-window-keys`' flight
(`T_FREEF.MIS`, `--seed 1234`, 1,200 steps of its key script) through each way of drawing, each way's trace the same as
the same flight headless at every step and field (`tests/tools/WindowFlight.cmake`; the table of ways in
`tests/app/IndependenceTests.cmake`, one line a way, label `independence`):

| Way | How |
|---|---|
| `headless` | headless with `--irregular-pictures 7` (about 1,200 pictures put between) against headless without |
| `classic`, `modern` | each renderer from the start, by the wall clock (about 90 frames, 5 s) |
| `frame-limit`, `frame-limit-off` | `modern` with at most 40 pictures a second (`frame-limit=40`), and with no limit; the other ways by the wall clock have the default's 60 |
| `f12` | from classic flat, F12 pressed seven times during the flight (`--press`), at a display clock of 60 Hz |
| `clock-60`, `clock-144`, `clock-240` | `--display-clock` at each rate |
| `irregular` | `--display-clock 144 --irregular-refreshes 7`: each refresh after a chance interval of a quarter to three refreshes; F12 twice |
| `size-640x480`, `size-1280x720`, `size-2560x1080` | `--size`, F12 twice (both renderers at that size) |
| `multipliers-1`, `multipliers-64` | the settings' `ground-distance`, `object-distance` and `detail` at 1 and at 64, their highest (written into the test's `reborn.ini`; a setting that does not read fails the test) |
| `smooth-off`, `smooth-interpolate`, `smooth-predict` | the settings' `smooth` |
| `pacing-original` | `--frame-pacing original` at 144 Hz, interpolating: the frames by the original's pacing as it is (the others move them onto the steps' moments, `app.md` "A flight in the window") |
| `gl-es2` | the window's context OpenGL ES 2.0 (`--gl es2`), at a display clock of 60 Hz, F12 twice (both renderers) |
| `sound-original`, `sound-modern`, `sound-off` | the settings' `sound` (through SDL's dummy driver: the hidden window never sounds); the modern one at 144 Hz with the least latency, linear, half volume, F12 twice (`audio.md`) |
| `mouse`, `mouse-classic` | the outside view turned and zoomed by the mouse and by fingers (`--mouse`: drags, the wheel both ways, a finger's drag, pinches in and out, the middle button's reset, between the frames 40 and 60, while F2 is shown) in the modern picture at 144 Hz (eased at each refresh), and from classic flat with `outside-mouse-classic=on` at 60 Hz with F12 twice (both renderers); the window's flight must have taken the gestures (`scene.md` "The outside view by the mouse and touch") |
| `camera-keys` | the outside view turned, raised and zoomed by the numpad's keys held in the window (`--press`, the frames 40 to 58): given again at the frames and followed evenly in the modern picture at 144 Hz, classic flat and smooth between (`scene.md` "The numpad's steps followed") |
| `camera-letters` | the same by the keys that stand for the numpad's (`,` `;` `/` `-` `=`), which do in the game what they do (`scene.md` "Without a numpad") |
| `numpad-by-alt` | the numpad's keys by others with an Alt held (`app.md` "Without a numpad"): the throttle, the camera, the padlock's key, the stick let go meanwhile |

**Pending**: the multipliers are stored but not used until M5 steps 5 and 6; their tests pass the settings already, so
they start checking when those steps use them (each prints its note). The smooth ways draw since M5 step 7. The sound's
ways since the engine's sound (2026-12-21: the three pass in Release and Debug). The mouse's ways since the outside view by the mouse (2026-12-21: both pass in Release and Debug). **Verified** 2026-12-20 (Windows 11, Intel Iris Xe): all 18 pass in Release (24 s, the two by
the wall clock about 5 s each, the rest about a second) and Debug (39 s). Only on Windows (`tools/check.sh`'s
`windows-msvc`): the Linux and Mac parts build no app; Linux through Mesa in WSL when it runs there.

## Record and replay

A flight recorded by this program and played back by it gives the same trace. In the older modes the track is enough.
For `FM15` the split must be the same too: our live flights use a fixed split of 0 (`decisions.md`, 2026-12-19), so
they replay by themselves. Either way works (M3 step 10): a forced split replays by itself, and a flight flown by the
clock replays from each step's time (`--clock-from`). A flight flown in the window keeps the keys the window gave in its
trace's scripted controls, each at the step it was read before (`sim.md` "A flight in a window"), and replays headless
from them (`--controls-from <its trace>`, as many steps as it has): `app-window-press` flies `T_FTOFF.MIS` by keys given
as the window's (`--press`, by frame, through the window's key messages; a take-off, the gear, the autopilot, the views,
Escape) and replays it to the same trace (**verified** 2026-12-20, 640 steps). Flown by hand: `app.md` "Flying it by
hand". What a replay cannot give back: an ejection read before a frame's first step whose step is also a crash
(`sim.md` "A flight in a window").

**Missions of our own editor** (**verified** 2026-12-26; `editor.md` "A mission saved by this program" names the three):
flown by the original under the harness (the seed 1234, the split 0, the normal speed) and by `reborn-headless`, each
the same at every step, every field but `time.ms` and `pictures`: the new mission 2,400 steps with a take-off by keys
(`PageUp@16,PageUp@24,Down@280+24,Up@350+20,G@400,H@640`), the one whose player comes later 1,200 steps, the changed copy
of `T_CAS_1` 1,600 steps (`H@8`; 23.7 million values). The missions and the original's traces: `REBORN_TRACES_DIR`'s
`m9-editor/`; no test runs them.

**Our own flights as tracks** (M6g step 10, `mission.md` "Writing a track"): a mission flown here is written as the
original's recorder writes a track (`--record`, the window's setting `record`) and played back by `--play`, in this
program and in the original. A track played ends in its last record's step, which does not run, so its replay is the
flight's steps before that one; the pilot's own state the track does not carry differs (`player.input.pitch_step`,
the trims, as in the original), and a look turned up or down alone replays sideways (the original's slip). Checked
(**verified** 2026-12-24):

- `app-window-record`: `app-window-press`'s flight in the window with the setting `record`, its track the same file
  as the headless replay's from its trace (`--controls-from ... --record`); played headless, the window's trace to
  the track's last record's step (`trace-diff --no-heads`, the pitch step left out); played in the window (a display
  clock of 60 Hz), the same trace as headless.
- `sim-OWN_FTOFF`, `sim-OWN_FREEF` (`tests/tracks/own/`): `T_FTOFF.MIS` and `T_FREEF.MIS` flown headless by a key
  script and written by `--record` (the file the same at every run), played by `reborn-headless` and compared with
  the original's two runs of the same track (the developer's harness, the split forced 0, 8 times the speed;
  `REBORN_TRACES_DIR`'s `m6g-own/` with its `README.txt`), the heads too (the same file, the same hash).
  `OWN_FREEF` turns the cockpit's look up alone at step 900: both programs replay it sideways from 901.

## The simulation's gate

Each reference flight is run by this program's simulation and compared with the original's recording (the manifest's
trace `a`, with the flight's noise list): `ctest` `sim-<flight>` runs `reborn-headless --game <folder> --trace <file>`
with the flight's arguments (`app-sim-<flight>` the same with `reborn --headless`) and then `trace-diff --until
<step>`; on Symbian `tools/symbian/headless/run-flights.sh` brings the traces back and compares them the same way
("Determinism across builds"). `tests/tracks/<flight>.txt` holds two lines: `args` (the flight's arguments;
`@reference` stands for the reference trace's path, for its scripted controls or its clock) and `until` (the steps
before it must agree), and may name a recording of its own (`reference <path>` from the references' folder, no noise
list) in place of the manifest's; `@references/<path>` stands for a file in the references' folder (a game's file
under a name the harness can pass: `BVR_TEN_LIVE`). A line `skip <a line of a noise list>` leaves out what this program does not compute as
the original yet, beside the original's own noise; the test prints what it left out. Only with Marek's yes
(`decisions.md`), only from its first difference on, and gone once the part is built (today `SHIP1`'s alone). A frame flight's file may hold `frames <step>`: the unit cases that check the picture's
inputs and parts against its reference frames (`tests/unit/FrameFlightLimit.h`) compare only the frames before it
where the picture's own parts still to build come before the simulation's first difference (today `AIR6` 6,160
alone), `frames-without <step> ...` all but these; without it they stop at `until`. The test passes while the first difference is not before that step, so what once
agreed stays; the step is raised as M3's steps land and never lowered. Without the game (`REBORN_GAME_DIR`) or the
references (`REBORN_TRACES_DIR`) the tests are reported as skipped. The 115 flights of M6g's survey (105, and since step 7 ten more at the normal speed) have their files in
`tests/tracks/survey/` (`sim-<flight>`, label `survey`; "M6g's survey" lists them), and M6g step 9's 30 missions
flown live in `tests/tracks/live/` (label `live`, "M6g's live missions"): not in the table below, nor in `app-sim-*`,
whose traces of them would be large (`run-flights.sh` flies four short ones of the survey); each removes this program's trace once it agrees
(`SimFlight.cmake`'s `DROP`: up to 1 GB a flight), one that differs is kept.

| Flight | Arguments | Agrees to (**verified** 2026-12-19) | The first difference |
|---|---|---|---|
| `AIR1` | `--play AIR1.TRK` | the whole flight (1,500 steps) | none |
| `SWEEP1` | `--play SWEEP1.TRK` | the whole track, 1,488 steps (**verified** 2026-12-22) | none: the radar's search and its side's contacts, the ground-alert Su-27 made at the original's step and taking off (M6a steps 4 and 6), the player's navigation from step 70 (M6c step 3), its decoys (Q) from 413 (M6c step 6), its enemy's air combat from 689 (M6b steps 4 and 5), whose missiles hit it at 859 and 983, its crash at 1,061 |
| `T_FTOFF_CLIMB` | `--mission T_FTOFF.MIS --seed 1234 --split 0 --steps 3200 --controls-from @reference` | the whole flight (3,200 steps) | none |
| `T_FREEF_TURNS` | `--mission T_FREEF.MIS --seed 1234 --split 0 --steps 3200 --keys H@8,Left@300+10,...` (the recorder's script) | the whole flight (3,200 steps) | none |
| `T_FTOFF_CLOCK` | `--mission T_FTOFF.MIS --seed 1234 --steps 3200 --controls-from @reference --clock-from @reference` | the whole flight (3,200 steps) | none |
| `T_FREEF_CLOCK` | the same with `T_FREEF.MIS` | the whole flight (3,200 steps) | none |
| `T_FTOFF_PICTURES` | `T_FTOFF_CLOCK`'s and `--irregular-pictures 7` | the whole flight (3,200 steps) | none |
| `AIR6` | `--play AIR6.TRK` | step 7,789 (**verified** 2026-12-22) | the whole track: the player's navigation from step 57 (M6c step 3), its drag chute dropped at step 7,250 and the AI aircraft's at 7,530 (M6c step 6); 7,802 steps against the original's 7,789 (its quit) |
| `KVOTCHUR` | `--play KVOTCHUR.TRK` | the whole track, 9,766 steps (**verified** 2026-12-22) | none: the wingman that flies into the ground at step 1,850 and its explosion at 1,857 (its wreck, the hit, the fire and the flash: M6d step 1), the player's navigation from step 1,990 (M6c step 3), the other two wingmen's landings |
| `AEROS_D` | `--play AEROS_D.TRK` | step 5,233 (**verified** 2026-12-22) | the whole track: the player's navigation from step 772 (M6c step 3), the wingman's take-off, formation, breaks and landing |
| `SHOW_96` | `--play "New missions/MISSIONS/FLYING/SHOW_96.TRK"` | the whole track, 13,535 steps (**verified** 2026-12-22) | none: the player's fire control in ДВБ, БВБ and ШЛЕМ with its radar's lock (M6c step 4), from step 4,993 the locked AI's draw every 33 steps on hearing of it (`sim.md` "AI aircraft", "The flight's messages"), the player's navigation's next mode at 6,122 (M6c step 3), the box test of an AI aircraft's collision check at 6,645 (M6c step 7) |
| `SHIP1` | `--play SHIP1.TRK` | the whole track, 3,624 steps, every field (**verified** 2026-12-23) | none: the two ground-alert pairs' air combat from 821 (M6b steps 4 and 5), the player destroyed at 3,308, its crash at 3,500; the ground radar's point, which only the pictures that draw the radar screen write (M6e step 6, `avionics.md` "What the picture writes") |
| `GATTACK4` | `--play GATTACK4.TRK` | the whole track, 515 steps (**verified** 2026-12-22) | none: the track radar's targets from step 243, the launchers' missiles at the player (M6b steps 1 and 2) |
| `T_S300` | `--play "New missions/MISSIONS/Antiradar/T_S300.TRK"` | the whole track, 9,833 steps (**verified** 2026-12-22), the ground radar's point from 5,441 the original's own noise | none: a SAM site's targets and four missiles (M6b steps 1 and 2) |
| `ROCKETS` | `--play "New missions/MISSIONS/CAS/ROCKETS.TRK"` | the whole track, 1,061 steps (**verified** 2026-12-22), two impacts' places the original's own noise | none: a gun unit's target and two bursts (M6b steps 1 and 2) |
| `ROCKETS_LIVE` | `--mission "New missions/MISSIONS/CAS/ROCKETS.TRK" --seed 1234 --split 0 --steps 3200 --keys H@8` | the whole flight (3,200 steps; **verified** 2026-12-22) | none: two gun units' targets in a live file |
| `SWEEP3` | `--play SWEEP3.TRK` | the whole track, 2,883 steps (**verified** 2026-12-22) | none: an AI aircraft told of a missile at 486 (M6b step 6), two pairs' air combat from 634, a target handed through a flight at 1,152 (M6b steps 4 and 5) |
| `SWEEP1_LIVE` | `--mission SWEEP1.TRK --seed 1234 --split 0 --steps 3200 --keys H@8` | the whole flight (3,200 steps; **verified** 2026-12-22) | none: one fighter's air combat from 1,184 at 128 Hz (M6b steps 4 and 5) |
| `T_A2A` | `--play "New missions/MISSIONS/DOGFIGHT/T_A2A.TRK"` | the whole track, 765 steps (**verified** 2026-12-22) | none: a target handed through a flight of three from step 1 (M6b steps 4 and 5), all three destroyed |
| `PGM_1` | `--play` with its path ("M6b's references") | the whole track, 22,168 steps (**verified** 2026-12-22), an impact's place from 4,887 the original's own noise | none: every attack on the ground (modes 5 to 8), the claims, a radar's beam answered (M6b step 7) |
| `OUCH` | `--play` with its path ("M6b's references") | the whole track, 19,901 steps (**verified** 2026-12-22) | none: a bomber's run (mode 5, M6b step 7), the player's attack order ([) to its wingman at 3,600 (M6b step 8) |
| `T_DSHIP` | `--play` with its path ("M6b's references") `--clock-from @reference` | the whole track, 26,206 steps (**verified** 2026-12-24) | none: the AWACS (mode 9) and the air combat from 6,550 (M6b step 8). The ground radar's point, whose place the recording's own pictures decide from 7,855 on (its two runs each hold the point still at steps of their own), at those pictures' moments (M6g step 7; before, its six fields left out from there, Marek 2026-12-23) |
| `S_LEAD_LIVE`, `SWEEP4_LIVE` | `--mission` with each one's file and keys ("M6b's references") | the whole flights, 3,200 and 3,600 steps (**verified** 2026-12-22) | none: the AWACS and its side's contacts, the attacks on the ground, the attack orders ([ and ]) and the missile defence (M6b steps 4 to 8) |
| `AIR6_ROUTE` | `--mission AIR6.MIS --seed 1234 --split 0 --steps 3200 --keys PageUp@16,...,T@1200,T@2000` | the whole flight (3,200 steps; **verified** 2026-12-22) | none: the player, the AI aircraft and the two smoke trails (in the list from step 1,201, let go at 2,001, gone at 2,240) |
| `KVOTCHUR_TURNS` | `--mission KVOTCHUR.TRK --seed 1234 --split 0 --steps 3200 --keys H@8,...` | the whole flight (3,200 steps; **verified** 2026-12-22) | none: the three wingmen join and hold their formation through the turns |
| `AIR6_LANDING` | `--mission AIR6.MIS --seed 1234 --split 0 --steps 14000 --keys PageUp@16,...,H@640` | the whole flight (14,000 steps; **verified** 2026-12-22) | none: the AI's route, landing and roll-out at 128 Hz, its drag chute dropped as it stops at step 13,648 (M6c step 6) |
| `SHIP1_LIVE` | `--mission SHIP1.MIS --seed 1234 --split 0 --steps 3200 --keys H@8` | the whole flight (3,200 steps; **verified** 2026-12-22) | none: the searches after their drawn delays, the contacts, both ground-alert pairs spawned and taking off, their air combat from 1,328 (M6b steps 4 and 5), the player destroyed at 2,304; with M6c's fields too, against `SHIP1_LIVE_HIT` |
| `CAS_1` | `--play CAS_1.TRK` | the whole flight (2,760 steps; **verified** 2026-12-22) | none: 30 S-13 rockets and their hits (M6c step 5) |
| `CAS_2` | `--play CAS_2.TRK` | the whole flight (1,168 steps; **verified** 2026-12-22) | none: six PB-250 under their parachutes (M6c step 5) |
| `CAS_3` | `--play CAS_3.TRK` | the whole flight (1,195 steps; **verified** 2026-12-22) | none: four RBK-500, the player destroyed by their explosions at 1,164 (M6c step 5) |
| `GATTACK1` | `--play GATTACK1.TRK` | the whole flight (2,167 steps; **verified** 2026-12-22) | none: six FAB-500 (M6c step 5) |
| `GATTACK2` | `--play GATTACK2.TRK` | the whole flight (1,330 steps; **verified** 2026-12-22) | none: six ZAB-500 (M6c step 5) |
| `GATTACK3` | `--play GATTACK3.TRK` | the whole flight (5,314 steps; **verified** 2026-12-22) | none: 60 BRAB-25, a landing (M6c step 5) |
| `PINPOINT` | `--play PINPOINT.TRK` | the whole flight (1,789 steps; **verified** 2026-12-22) | none: a KAB-500 and a Kh-29 (M6c step 5) |
| `AIR6_NAV` | `--mission AIR6.MIS --seed 1234 --split 0 --steps 4900 --keys PageUp@16,...,Capital@640,A@660,Capital@2400` | step 4,900 (**verified** 2026-12-22) | the whole flight: the navigation's route, return and landing modes at 128 Hz (M6c step 3) |
| `CAS_1_LIVE` | `--mission CAS_1.TRK --seed 1234 --split 0 --steps 3200 --keys D4@4,Space@16+2,...` | the whole flight (3,200 steps; **verified** 2026-12-22), one crater's x and z within 1 (`skip` with `within`) | none: the rockets, the gun, the decoys, the jettison. The third salvo's crater lies 1 unit off from step 79, as in the original's own run at 8 times (above); `map.hits.hash` and `map.craters.hash`, which hold its position, are left out from there, their counts are not |
| `PINPOINT_LIVE` | `--mission PINPOINT.TRK --seed 1234 --split 0 --steps 3200 --keys H@8,D4@20,...` | the whole flight (3,200 steps; **verified** 2026-12-22) | none: a KAB-500 and a Kh-29, `FM15` (M6c step 5) |

The `*_CLOCK` flights (**verified** 2026-12-19) are the original's live flights with the split its clock gave (the
harness at the normal speed, the same seed and keys as `T_FTOFF_CLIMB` and `T_FREEF_TURNS`, each step's `time.ms`
recorded; their splits 0..7, about half 0 and half 1; 11 late pictures that ran two steps in `T_FTOFF_CLOCK`),
recorded once (two runs differ, by the clock; both runs of each replay whole) beside the references in `../clock/`
(`tests/tracks/<flight>.txt`'s `reference` line); without them their tests are skipped.

The heads agree for all (the flight, the file and its SHA-256, the mode, the split, the seed, the scripted
controls). The fields the simulation does not write yet are noted by `trace-diff` and not compared (`sim.md` "The
trace").

## The gate by stage

A change that can move the simulation's state lands only after the gate of the current stage passes. What once
passed stays in the gate.

| From | The gate |
|---|---|
| M1 | `core`'s unit tests: the x86 arithmetic at its limits (overflow, shifts, division faults), the fixed-point math against the original's own routines (`core.md` "Tests") |
| M2 | the data tests: readers and converters, damaged and truncated files; the oracle's reference traces agree with themselves (`reference-*`, "M2's four") |
| M3 | `AIR1`, `T_FREEF_TURNS` and `T_FTOFF_CLIMB` run by the simulation: their references' state at every step and field (`sim-*`; so far up to the steps of "The simulation's gate"), on x64 and on ARM (Symbian with `run-flights.sh`, "Determinism across builds") |
| M4 | the frames of M4's comparison; the frames' inputs and palette (the views' cameras, the time of day: `scene.md` "Tests"); the world's primitives from the frames' inputs (`render-classic.md` "Tests"); the pictures' ratchet (`frame-*`, "The reference frames"): the world of every reference frame, both views, pixel for pixel (`allow 0`) |
| M5 | the independence tests (`app-window-independence-*`, "The independence of the simulation"); the modern picture against classic flat (`modern-agree-*`, "The modern picture against classic flat") and in OpenGL ES 2.0 (`modern-es2-*`, "The modern picture in OpenGL ES 2.0") |
| M6 | each part's reference flights as it ends; at the end every set |

## Determinism across builds

The vectors and the headless traces give the same results in Debug and Release, with MSVC, Clang and GCC, on x64 and
ARM: the phones' ARMv5/v6 (or the Symbian emulator) at M3, M4 and M6, ARM64 on the Mac from M3 (once, step 12) and M7.

The same headless simulation runs everywhere (`sim.md` "A flight run headless"): `reborn-headless` and `reborn
--headless` on the desktop (the `sim-*` and `app-sim-*` tests), the headless program on Symbian
(`tools/symbian/headless/run-flights.sh`: the traces written on the drive E: of the emulator or the phone, brought back
and compared on the PC by the same `SimFlight.cmake`). **Verified** 2026-12-19: `AIR1`, `T_FREEF_TURNS` and
`T_FTOFF_CLIMB` equal their references at every step and field (`trace-diff` exit 0, no noise) with:

| Build | Where |
|---|---|
| MSVC x64, Debug and Release | Windows 11 (`sim-*` by `reborn-headless`, `app-sim-*` by `reborn`) |
| GCC and Clang, x64, Release | Linux in WSL (`sim-*`) |
| Apple Clang, arm64, Release | the Mac (M1, macOS 26; `sim-*`, the game's files copied there) |
| B (symbian-platform's Clang, ARMv6; ARMv5T until 2026-12-28) | EKA2L1 with the E7's firmware, the E7, the 808 (as ARMv6: every flight and picture in EKA2L1; on the phones all flown, the traces of 23 flights on the E7 and 22 on the 808 fetched and the same) |
| A (GCC 14.2, ARMv6; ARMv5T until 2026-12-28) | EKA2L1 with the E7's firmware, the E7, the 808 (as ARMv6 only in EKA2L1: the unit tests, the player's picture and its flown mission) |

The classic renderer's pictures too (M4 step 11; `render-classic.md` "A flight's pictures"): each build flies the
six flights of pictures (`frame-<flight>` on the desktop, `run-flights.sh` on Symbian) and writes every frame at the
reference frames' steps with its SHA-256; `tools/compare-pictures.sh` compares each build's manifests and digests (and
the frames against their digests where they are) with Windows x64 Release's, byte for byte, so a platform's
difference shows also where the ratchet allows pixels (`PINPOINT`'s radar screen camera). `tools/check.sh` does it in every
part. It compares the flights the frame tests register (those with `tests/frames/<flight>.txt`): a flight one build
drew and the other did not fails; a flight neither drew (its reference frames not on the machine) is skipped with a
note; a build folder's frames of a flight no longer registered (left from an older build, as `AIR6`'s from before it
waited for M6c) are named and not compared. **Verified** 2026-12-20: all 192 frames of the six flights (both views, the objects drawn) the same byte for
byte as Windows x64 Release's, which pass the ratchet (the world inside the view the original's in every frame), with
MSVC x64 Debug, GCC and Clang on Linux, Apple Clang on the Mac (arm64), and A and B in EKA2L1, on the E7 and on the
808 (the E7 three times and the 808 four with each build, the frames from the phones compared by their digests).

M6a's reference flights too (M6a step 10): every flight of `tests/tracks/` with a reference in the manifest (M3's
three; `AIR6`, `KVOTCHUR`, `AEROS_D`, `SHOW_96`, `SHIP1`, `GATTACK4`, `SWEEP1`, `AIR6_ROUTE`, `KVOTCHUR_TURNS`,
`AIR6_LANDING`, `SHIP1_LIVE`), each to its gate step, and the frames of `AIR6_ROUTE` and `KVOTCHUR_TURNS` in both
views. **Verified** 2026-12-22: all fourteen flights equal their references up to their gate steps (`trace-diff` exit 0,
no noise; on Symbian the tracks flown with `--steps` one past their gate step, so a whole track ends by itself) and all 348 frames of the ten flights of
pictures are the same byte for byte as Windows x64 Release's, with MSVC x64 Release and Debug, GCC and Clang on Linux,
A and B in EKA2L1 and on the 808. Not yet run: the E7 (it did not answer on the network that night) and the Mac (off
the network): the next `tools/check.sh` with `--phone` for the E7 and `--mac`. And every build plays the seven
`TB_VS_MB` tracks of the New missions to their ends ("Performance").

M6's weapons, hits, ejection, debriefing, instruments, views F3 to F11 and M6b's AI too (M6c step 10, M6d step 9,
M6b step 11, M6e step 10). **Verified** 2026-12-23: the 38 `sim-*` flights on Linux (GCC and Clang) and the 35 of
`run-flights.sh` (the others are the clock's, desktop only) with A and B in EKA2L1 equal their references to their
gate steps, all 930 frames of the 22 flights of pictures the same byte for byte as Windows x64 Release's (GCC, Clang,
A, B), and the seven `TB_VS_MB` tracks played to their ends on A and B. On Symbian the flights of pictures ask for
their steps as the desktop's tests ask (`random`, `refreshed`, `craters`, `without`: before 2026-12-23 they did not,
and the frames with the original's random shapes differed on both builds). Not yet run: the phones, the Mac (off),
the Windows part (run separately).

M6f's joystick and classic smooth too (M6f step 8). The joystick's flight (`tests/joystick/T_FREEF.txt`:
`T_FREEF.MIS` by a joystick's script and Ctrl+C, 320 steps) is flown by every build and its trace compared with
Windows x64 Release's `joystick-flight` trace by `trace-diff`, every field at every step (Linux: `tools/check.sh`;
Symbian: `run-flights.sh`, whose program reads no `joywin.ini` and takes the default calibration, as the desktop's
headless flight does without `--joystick-calibration`). **Verified** 2026-12-24: the joystick's flight the same with
GCC and Clang on Linux and A and B in EKA2L1; the joystick's units (`JoystickTests.cpp`) and classic smooth's
(`SmoothPictureTests.cpp`, `ConvexTilesTests.cpp`) pass there (522 cases on Symbian, no failure); the 38 `sim-*`
flights on Linux and the 35 of `run-flights.sh` equal their references, all 954 frames of the 23 flights of pictures
the same byte for byte as Windows x64 Release's (GCC, Clang, A, B), the seven `TB_VS_MB` tracks played to their ends
on A and B. Classic smooth's picture itself is drawn only with a window (Windows; Symbian's with M8). Not yet run: the
Mac (off), the phones.

The mirrors, the clock's and map's views, the ground radar's point at the recording's own pictures and M6g's survey
and live flights too (M6e steps 10 and 11, M6g step 11). On Symbian the flights are asked for as the desktop's tests
ask since 2026-12-25: `run-flights.sh` makes the pictures' steps with the same `FramesUntil.cmake`, the program takes
`--mirrors`, and a flight of `--clock-from @reference` gets a small trace with the reference's `time.ms` and
`pictures` alone (before, the mirrors' and the clock's frames, two of `AIR6`'s and `T_DSHIP`'s point differed on both
builds). **Verified** 2026-12-25: the whole ctest (590 tests: the reference flights, the survey, the live missions, the
pictures against the ratchet) with Apple Clang on the Mac (arm64), GCC and Clang on Linux; `run-flights.sh`'s flights
(four short ones of the survey among them, `T_DSHIP` whole) with A and B in EKA2L1; the 1,203 frames of the 28 flights
of pictures and the joystick's flight the same byte for byte as Windows x64 Release's on every one of them; the seven
`TB_VS_MB` tracks played to their ends on A and B.
The E7 with A and B: the unit tests (545 cases, no failure), and over USB (`architecture.md` "Running on the phone
without hands: CODA"; B's run was started over WLAN and fetched over USB) 15 flights (`T_DSHIP` and the long ones left
out), the joystick's flight and the 28 flights of pictures (by their digests), all the same. Not yet run: the 808.

Android too (`android-plan.md` step 2; `build.md` "The tests in the emulator"): the same `ctest` as the desktop's but
for what needs the app or a window. **Verified** 2026-12-26 in the emulator (Android 15), NDK r30's Clang, Release: of
595 tests 499 pass and 96 are skipped, none fails, with the x86-64 build and with the ARM 64 one (run by the image's
translation, not by an ARM processor), the same numbers as those tests have on Windows x64. The 96 are the survey's
debriefings, whose recordings were not on that machine. The 1,203 frames of the 28 flights of pictures and the
joystick's flight are the same byte for byte as Windows x64 Release's with both. Of the unit tests the three that
compare with the CPU's own instructions in assembly are Windows x64's alone. Not yet run: a real device.

The modern renderer's parts without GL (`render-modern.md` "Tests") are float math of this program's own, not the
original's: no build is compared with another byte for byte; each build runs their tests within the tests' bounds.
**Verified** 2026-12-21 (M5 step 12): MSVC x64 Debug and Release, GCC and Clang on Linux, Apple Clang on the Mac
(arm64), and A and B in EKA2L1 (the camera, the bands' slices, the smooth motion, the overlay's layout, the models'
meshes and the objects chosen and posed: 292 cases, no failure). The modern pictures themselves are compared
between two contexts on one machine ("The modern picture in OpenGL ES 2.0"); between platforms with M7 and M8.

## Local checks

No CI for now (`decisions.md`, 2026-12-18): the development machine runs the checks (`decisions.md`, 2026-12-22):

- **After a step**: Windows only, x64 Release built and its `ctest` (the reference flights, the frames, the window);
  x86 Release too when the step has routines compared with the original's. Run once: by who builds the step, again
  after a merge only when it joined two branches' code.
- **After a larger whole** (a milestone, a group of steps) or when Marek asks: the whole `tools/check.sh`, the Mac and
  the phones with it when they are reachable.

- **`tools/check.sh`** (Git Bash on Windows; `build.md` "The local check"): the builds and the unit tests on
  Windows (MSVC x64, Debug and Release), Linux in WSL (GCC and Clang, x64) and Symbian B in EKA2L1; with `--vm` also
  Symbian A; with `--mac` everything on a Mac with Apple Clang (arm64), the app and its window too. The phones (`--phone`) only after
  large steps, such as the end of a milestone, or when only a phone can show it. With the game and the references
  every part also flies the reference flights ("The simulation's gate", "Determinism across builds").
- **Needs the game**: the reference flights, the frames, the recorded vectors, performance. The tests that need them
  are skipped without them; the game folder is given to CMake as `REBORN_GAME_DIR`, the reference traces' folder as
  `REBORN_TRACES_DIR` (`build.md`). Tests without the game use only files they write themselves.
- **CI later** (GitHub Actions, public, no game data): when others send pull requests or a platform needs machines
  this one has not.

## Unit tests

- Tests first: the expected values of a routine (`core`'s fixed-point math, a converter, a step of the simulation)
  are recorded from the original, input to output, and the new code is written to pass them. The recorded values are
  local material of the developer's machine.
- Where a routine stands for the CPU's own arithmetic (`core`'s x86 layer), the CPU itself is the reference: on
  Windows x64 the tests run the same instructions in assembly and compare (`core.md` "Tests").
- Where a routine of the original stands alone (no state but globals the test sets and reads, such as a generator's
  state, the map blocks' cache filled beforehand or the player's aircraft written at its place; no calls into the rest
  but its allocator, small helpers of its own or MSVCRT's `_ftol`,
  which the test points at its own, or a message it turns into a plain return), the original
  itself is the reference: on Windows x86 the test maps the player's `FSIM.LBB` into its process (sections and
  relocations, no entry point, no imports), calls the routine with the same arguments and compares, over every input
  or millions of
  them (`tests/unit/fsimcode/`, in parts at the same time: `build.md`; `core.md` "Tests", `map.md` "Tests", `flight-model.md` "Tests", `models.md` "Tests",
  `render-classic.md` "Tests"). Where the original would not end or would work past its memory on an input (the
  clipper's loops, the sort's endless parts), this program's routine says so and the test leaves the original out for
  that input. Nothing is recorded or kept: the comparison runs each time.
- Format readers against small files written by the tests themselves, damaged ones included (truncated, offsets out
  of range, sizes over the limits, wrong versions): a clear error, never a read out of bounds. The real files only in
  the local data tests.

## Performance

- **Reference machines**: the slowest target phone (an ARM11 at 680 MHz), a faster one (1.3 GHz), a Windows PC.
- **Measured**: the time of one 1/16 s step of the simulation (the worst over a flight, headless), the frame time of
  each renderer, the peak memory.
- **Budgets** for the phones are set in M0 from measurements there and checked at M3, M4, M6 and M8: the simulation's
  step within a quarter of its 62.5 ms (15.6 ms, `architecture.md` "The budgets"), in a thread with 256 KB of stack
  and a heap of up to 64 MB.
- **M3, measured** 2026-12-19 by the headless program's `--time` (`run-flights.sh`; the step with its frame, without
  the trace's record; the fast counter of 32,768 Hz, so a step's time is within 31 us), builds A and B, two runs of
  each on each phone, the slowest of them:

  | Flight | Build | E7: slowest step | E7: average | 808: slowest step | 808: average |
  |---|---|---|---|---|---|
  | `AIR1` (1,500 steps) | A | 0.46 ms | 0.02 ms | 0.34 ms | 0.013 ms |
  | | B | 0.98 ms | 0.02 ms | 0.85 ms | 0.012 ms |
  | `T_FREEF_TURNS` (3,200) | A | 2.7 ms | 0.13 ms | 0.98 ms | 0.07 ms |
  | | B | 1.7 ms | 0.11 ms | 0.98 ms | 0.06 ms |
  | `T_FTOFF_CLIMB` (3,200) | A | 2.5 ms | 0.12 ms | 1.3 ms | 0.07 ms |
  | | B | 2.2 ms | 0.10 ms | 1.3 ms | 0.06 ms |

  Every step fits the budget (the slowest a sixth of it). The slowest step moves between runs on the E7 (1.6 to 5.3 ms
  for `T_FREEF_TURNS` with B over five runs, in different steps), which points at the phone's own interruptions rather
  than the simulation (not looked into further); step 0, which reads the first map blocks, takes up to 2.5 ms. The
  heap after a flight: about 8 MB, most of it the game's five libraries read whole. On the PC (`reborn-headless
  --time`, Release) a step takes 2 us on average.
- **M4, the classic frame's time, measured** 2026-12-20 by the headless program's `--pictures --time`
  (`run-flights.sh`; `render-classic.md` "A flight's pictures": the 3D world, its list made, sorted and drawn with
  the primitives handed over; the 2D overlay, its list made and drawn; the frames' writing and digests not counted)
  over the reference frames of the six flights (18 pictures of `AIR1`, 39 of each live flight), builds A and B, the
  E7 three runs of each, the 808 four; the slowest over the runs and the average of the runs' averages, in ms:

  | Flight (view) | Build | E7 world: slowest, average | E7 overlay | 808 world | 808 overlay |
  |---|---|---|---|---|---|
  | `AIR1` (both) | A | 59, 37 | 34, 10 | 36, 19 | 19, 5.9 |
  | | B | 128, 37 | 38, 12 | 30, 19 | 33, 6.9 |
  | `AIR1-outside` (F2) | A | 73, 38 | 3.3, 0.9 | 31, 20 | 0.7, 0.5 |
  | | B | 73, 38 | 2.7, 1.0 | 29, 19 | 0.9, 0.5 |
  | `T_FTOFF_CLIMB` (F1) | A | 67, 24 | 61, 24 | 19, 12 | 15, 13 |
  | | B | 61, 25 | 108, 27 | 20, 12 | 23, 15 |
  | `T_FTOFF_CLIMB-outside` | A | 99, 41 | 2.2, 0.9 | 40, 21 | 1.3, 0.5 |
  | | B | 96, 42 | 2.6, 1.0 | 38, 21 | 1.7, 0.5 |
  | `T_FREEF_TURNS` (F1) | A | 36, 26 | 106, 24 | 22, 14 | 26, 13 |
  | | B | 69, 27 | 65, 26 | 27, 14 | 25, 15 |
  | `T_FREEF_TURNS-outside` | A | 124, 36 | 1.5, 0.9 | 35, 19 | 0.9, 0.5 |
  | | B | 124, 37 | 1.7, 1.0 | 37, 19 | 0.8, 0.5 |

  A picture of the world takes 24 to 42 ms on the E7 on average and 12 to 21 ms on the 808 (more outside, where
  more ground and objects are in view); in the cockpit the overlay adds 10 to 27 ms on the E7 and 6 to 15 ms on the
  808 (most of it the cockpit's picture copied with its transparent runs), outside about 1 ms. A whole cockpit
  picture is thus about 50 ms on the E7 and 27 ms on the 808 on average: the 808 holds the original's 16 pictures a
  second beside the simulation's step (`architecture.md` "The budgets"), the E7 about one picture a step on average
  and not at its slowest. The slowest picture moves between runs (on the E7 from 49 to 124 ms for the same flight,
  in different steps; within 10 ms on the 808), as the steps' did: the phone's own interruptions. A and B are alike
  (B's spread larger on the E7). The heap with the pictures: about 24 MB (their buffers and the models' 4 MB arena
  beside the simulation's 8 MB). How classic flat runs on Symbian (M8) is decided from these.
- **The player's pictures, measured** 2026-12-28 (build B; the player with its times logged; `T_FREEF.MIS` from the
  cockpit with the controls drawn, 160 steps, the second flight of each; the processor's time of a picture in the
  flight's thread and in the window's; both phones unlocked, the program with the focus):

  | The player | E7: pictures a second | E7: flight, window | 808: pictures a second | 808: flight, window |
  |---|---|---|---|---|
  | before (Thumb, ARMv5T; the picture by `BitBlt`) | 7.3 | 85, 19 ms | 13.3 | 46, 12 ms |
  | ARM instructions, ARMv5T | 10.9 | 54, 15 | 16.9 | 32, 11 |
  | ARM instructions, ARMv6 | 9.5 | 50, 15 | 17.1 | 28, 11 |
  | the same with the floating-point unit (not kept) | 9.9 | 48, 15 | 17.7 | 28, 11 |
  | ARMv6 and the drawing's quicker loops | 19.0 | 23, 15 | 22.3 | 15, 11 |
  | and the picture by the graphics chip, no wait beyond the original's 31 ms | 32.0 | 25, 2 | 32.2 | 18, 2 |

  32 a second is the most the original's pacing gives (`sim.md` "The time loop"). With the spans' and the shrinking's
  loops by 32-bit words, measured on `T_FTOFF.MIS` (from the runway): 31.9 on the E7 (19 and 2 ms, a third of the time
  asleep; 26 and 2 before), 32.3 on the 808 (14 and 2 ms, half of it asleep; 19 and 2 before). The X7 (the first run
  of the player there, B's build, the same mission standing on the runway, 25 s): 30.4 pictures and 16 steps a second.

  **The small picture** (`render-classic.md`), measured the same day against the player before it, one after the other
  on each phone (B's builds, 25 s of the phone's own `player.txt`, `player.work=` in the log: the flight's thread, a
  step's share, the drawing and the picture handed over):

  | Phone, flight | Drawn 640 x 480 and made smaller | Drawn 480 x 360 | Pictures a second |
  |---|---|---|---|
  | E7, `T_FTOFF.MIS`, the last 5 s | 21.5 ms a picture | 19.5 | 31 |
  | 808, `AIR2.TRK` | 11.9 | 10.4 | 32 |
  | X7, `T_FTOFF.MIS` | 19.0 | 17.1 | 32 |

  About a tenth less: most of a picture is the world's geometry, which does not depend on the size. (The E7's first
  15 s are left out: the program had no focus until then, `player.md` "How it runs".)

  **The modern look** (`player.md`), 2026-12-29, build B in EKA2L1 on the notebook, the PC's processor as the chip: only
  the counts say something of a phone. `T_FTOFF.MIS` flown for a minute: 1956 pictures (32 a second), 16.0 steps a
  second; a picture's orders 3.5 to 8.9 ms on average (the objects 0.4 to 5.7 of them, the ground about 0.5, the 2D 0.2
  to 0.8, the controls 0.7 to 2.2), 58 to 138 draws. The most draws found: 215 in `PINPOINT.TRK`'s cockpit with the camera's
  picture on the radar's screen, 164 to 261 with the head turned to the mirrors.

  **On the 808**, its screen lit and unlocked, measured the same day (B's build as it is installed, which waits for the
  display; 35 to 55 s of each; the first 5 s, with the start's picture of some 200 ms, left out):

  | Flight | Pictures a second shown, by 5 s | The orders, a picture | The chip after them |
  |---|---|---|---|
  | `AIR1.TRK`, the cockpit by day | 31 to 32 | 11 to 16 ms (the longest 15 to 115) | 19 to 27 ms |
  | `T_FTOFF.MIS`, on the runway, the touch controls | 32 | 16 (23 to 28) | 25 to 30 |
  | the same, the head turned to the mirrors | 31 | 20 (30 to 32) | 26 to 32 |
  | the same, the outside view | 32 | 9 (11 to 15) | 15 to 21 |
  | `PINPOINT.TRK`, by night, the camera's picture on the radar's screen at the end | 31 to 32 | 15 to 23 (19 to 55) | 19 to 26 |

  The menu's live scene there: 45 pictures in 2.5 s, 15 ms each, the longest 17 and 25 in two runs.

  **The same changes on this PC** (2560 x 1440, four samples a pixel, a hidden window, the display clock at 60 Hz, `--frame-times`, the
  first 500 steps, twice; the middle refresh): what gives the same picture is on for every platform.

  | Flight | The renderer's CPU before | after | The GPU before | after |
  |---|---|---|---|---|
  | `AIR1.TRK` | 2.3 ms | 1.0 | 2.5 | 1.9 |
  | `CAS_1.TRK` | 3.2 | 1.4 | 2.6 | 2.2 |
  | `T_FTOFF.MIS` | 3.3 | 1.4 | 2.8 | 2.0 |
  | `PINPOINT.TRK`, by night | 1.7 | 1.0 | 1.6 | 1.5 |

  Most of it is the overlay prepared before the world and sent as one (1.0 to 1.9 ms of the CPU, 0.03 after). Not measured on the
  Mac, the iPad, the iPhone and Android.

  **On the E7 and the X7**, lit and unlocked, measured the same day (B's build; 25 to 35 s of each; the simulation 16 steps a
  second in all), the time from picture to picture by 5 s, the first 10 s (26 to 43 ms with the start's picture, then 21 to 29)
  left out:

  | Flight | E7 | X7 | E7, the least detail | X7, the least detail | 808 |
  |---|---|---|---|---|---|
  | `AIR1.TRK`, by day | 26.2 ms | 26.1 to 26.9 | 24.3 to 24.6 | 24.5 to 24.7 | 16.4 to 16.6 |
  | `PINPOINT.TRK`, by night | 27.0 to 28.3 | 27.7 to 29.3 | 18.9 to 20.8 | 19.0 to 19.5 | 16.2 to 16.3 |
  | `T_FTOFF.MIS`, on the runway, the touch controls | 28.9 | 28.7 | 26.4 | 26.2 | 16.3 to 16.4 |

  (The least detail: `ground-distance`, `object-distance` and `detail` at 1, the phones' default since that evening; else 4, 2 and
  3. The 808 at its display's rate.) So 34 to 38 pictures a second on the E7 and the X7, 38 to 53 with the least detail,
  60 on the 808, more than the simulation's 32 frames: those between them are the smooth motion's (`player.md` "The
  modern look", the pace). 58 to 88 ms with the picture's corners sent at a dozen places, the depth cleared between the passes and
  one program for every kind of ground (`player.md` "What the E7's and the X7's driver wants"; the trials:
  `symbian-modern-plan.md`).

  **On the N8 and the E6**, lit and unlocked, with the phones' default, the least detail (B's build, the same day; the same chip
  and memory as the E7's; the E6's display is 640 x 480, the picture in its middle), by 5 s after the first 5 s:

  | Flight | N8 | E6 | E7 |
  |---|---|---|---|
  | `AIR1.TRK`, by day | 23.8 to 28.3 ms | 27.9 to 31.9 | (above) |
  | `PINPOINT.TRK`, by night | 21.6 to 24.0 | 25.0 to 27.6 | 18.9 to 22.6 |
  | `T_FTOFF.MIS`, on the runway, the touch controls | 28.5 to 30.7 | 32.1 to 35.6 | 26.2 to 26.9 |
  | `T_FREEF.MIS`, the outside view turned and brought nearer | 23.4 to 23.9 | 27.1 to 27.2 | 20.1 to 22.6 |

  So 32 to 46 pictures a second on the N8, 28 to 40 on the E6. The first picture comes after 1.5 s on the E7, 1.5 to 3.9 on the
  others.

  **At the phones' own pace** (the original's, at most a picture in 31 ms, the smooth motion off; both tables above are with
  it on; `AIR1.TRK`, 25 s of it, lit and unlocked, 2026-12-29), pictures a second by 5 s: 31.6 to 32.7 on the 701, 30.5 to
  32.7 on the 808, 30.9 to 32.4 on the N8, 28.1 to 32.5 on the E7, 27.6 to 32.7 on the E6, 24.9 to 32.3 on the X7; 16 steps
  on each. The 701 is as quick as the 808. The E6 on its whole display (640 x 480, the third more pixels; both tables above
  are with 640 x 360 in its middle): `T_FTOFF.MIS` with the touch controls 31.1 to 32.1, by keys 28.5 to 32.3. The 701 in the
  same mission 30.4 to 32.1, in `PINPOINT.TRK` by night 31.5 to 31.8.

  **With the sound** (B's build, 2026-12-29, `AIR1.TRK`, 20 s): the flight's thread's work a picture on the E7 12.9 to 13.5 ms
  without it, 15.4 to 16.3 in the modern style, 14.3 to 15.1 in the original's; the pictures a second the same, 30.6 to 32.3
  (without it 30.9 to 32.5). `T_FREEF.MIS`, 20 s, on the six phones: two to four gaps in all, one stream opened, no error.

  The menu's live scene on the E7 and the X7: 45 pictures in 3.7 s once all is made, 82 ms from one to the next, 20 ms of orders each, the
  longest 21; the first 80, while it is made, 8.4 to 9.1 s, the longest 380 ms. Six flights one after another on the E7, five on the X7.

  **On the same phone locked** (45 to 50 s of each) the display holds every second picture back for some 500 ms, so a trial
  build drew each picture into a texture and did not show it: what the program and the chip can do without the display:

  | Flight | Pictures a second, by 5 s | The orders, a picture | The chip after them |
  |---|---|---|---|
  | `AIR1.TRK`, the cockpit by day | 31 to 32 | 15 ms (the longest 25) | 25 ms |
  | `T_FTOFF.MIS`, on the runway, the touch controls | 32 | 16 (31) | 27 |
  | the same, the head turned to the mirrors | 31 to 32 | 21 (32) | 39 |
  | `PINPOINT.TRK`, by night, the camera's picture on the radar's screen at the end | 32, the last 10 s 30 | 25 (49) | 29 |

  The chip works while the processor makes the next picture, so its time is not added to the orders'; it is counted from
  the orders' end to the end of all it had, at one picture of many. 32 is the pacing's most. Before the ground's cells, the
  pictures drawn apart first, the kept answers and the one blending (`player.md` "What the 808's driver wants") a picture took
  53 to 57 ms one after another, and the night fell to 16 a second.
- **M6a, measured** 2026-12-22 on the 808 (the E7 did not answer that night: to be measured, then M6a's gate's "the
  worst step on the E7" decided) by the headless program's `--time` (`run-flights.sh`), builds A and B. The reference
  flights to their gate steps (one run each; the slowest step, the average, in ms):

  | Flight (steps flown) | A: slowest, average | B: slowest, average |
  |---|---|---|
  | `AIR6_LANDING` (14,000, an AI Su-27's whole flight at 128 Hz) | 1.9, 0.21 | 8.8, 0.23 |
  | `KVOTCHUR_TURNS` (3,200, three wingmen at 128 Hz) | 12.5, 0.45 | 2.8, 0.70 |
  | `SHIP1_LIVE` (3,200, ships, a radar, two pairs) | 1.1, 0.33 | 1.9, 0.49 |
  | `AIR6_ROUTE` (3,200) | 1.2, 0.17 | 1.2, 0.22 |
  | `SHOW_96` (4,993 of the track) | 0.7, 0.07 | 4.5, 0.08 |
  | `KVOTCHUR` (1,857), `AEROS_D` (772), `SHIP1` (694), `GATTACK4` (243) | at most 2.0, 0.03 to 0.09 | at most 2.7, 0.02 to 0.09 |

  These ran with CODA asking every 10 s after the first 15 s, so a slowest step past that (`KVOTCHUR_TURNS`' 12.5 ms
  with A, `AIR6_LANDING`'s 8.8 ms with B) may be a question's stall (below). The live flights with AI cost 0.2 to 0.7 ms a step on average (three to ten times M3's flights alone), the demos up
  to their gates less. **The largest missions**, the New missions' seven `TB_VS_MB` tracks (736 units: ground units,
  ships, still objects, AI aircraft), played whole (115,000 to 128,000 steps each, no trace): on average 0.15 to 0.35 ms
  a step with A and 0.16 to 0.38 ms with B (the PC: 0.005 to 0.014 ms), 17 to 48 s a track. Their slowest step in the
  runs without CODA's questions (A once, B twice; `REBORN_PHONE_QUIET=420`, the phone asked nothing until the run's
  end): 11.6 ms at most in the 21 track runs, and 16.2 ms once (B, `MB1-1400` at step 61,640, 11.3 ms in B's other run
  and 3.1 ms with A); the same ~11 ms come back in random steps of every track and build, so they are the phone's own
  interruptions, not the simulation; the slowest step that repeats in the same step is 2.6 ms (`TB1-1000`, step
  85,691, both of B's runs and A's). With CODA asking every 10 s (the ordinary run) each long track's slowest is 15 to
  17 ms: the question's stall. So the simulation's own worst step on the 808 is under 5 ms, a third of the budget
  (15.6 ms); a step that meets one of the phone's interruptions reaches 11 to 16 ms. The heap after a flight: 9.4 to
  9.5 MB for the reference flights, 10.4 to 11.0 MB for the `TB_VS_MB` tracks (the stores beside the world: ground
  units, AI aircraft, trails), with the pictures about 25 MB: far below the thread's 64 MB. In EKA2L1 the same flights
  run and agree too; its times are its host's, with pauses of up to 0.5 s: not a measure of the phones.
- **The E7 measured** 2026-12-25 (`run-flights.sh`, one run of each build, CODA asking every 10 s; during B's also
  files copied, so its slowest steps say little). The flights without pictures, in ms:

  | Flight (steps flown) | A: slowest, average | B: slowest, average |
  |---|---|---|
  | `KVOTCHUR_TURNS` (3,200) | 25.9, 0.88 | 5.1, 1.26 |
  | `AIR6_ROUTE` (3,200) | 4.6, 0.32 | 2.3, 0.41 |
  | `T_A2A` (765) | 6.2, 0.19 | 5.8, 0.18 |
  | `ROCKETS` (1,061) | 5.6, 0.16 | 4.2, 0.12 |
  | the other 11 | at most 3.7, 0.03 to 0.14 | at most 2.9, 0.03 to 0.13 |

  `KVOTCHUR_TURNS` flown three times in A's run (twice more with pictures) has its slowest step, 26 ms each time, in
  three different steps (1,054, 2,321, 2,637): a stall of the phone, as CODA's questions make, rather than the
  simulation (a guess: a run without questions, `REBORN_PHONE_QUIET`, is not done). It is over the budget of 15.6 ms.
  The heap at most 30.7 MB, with pictures.
- **M6b step 11, `T_DSHIP` measured** 2026-12-23 (no phone: the E7 and the 808 to come) by the headless program's
  `--time`: the whole track (26,206 steps; the AWACS, ten aircraft's air combat, two ships) on this PC in 0.13 s, on
  average 0.005 ms a step, its slowest 0.49 to 0.72 ms, in step 3,905 with MSVC x64 Release (three runs) and Clang on
  Linux, 3,189 with GCC. In EKA2L1 (`run-flights.sh`, to step 7,156, the track's `until` then; it is compared whole since): the slowest again step 3,905, 2.7 ms with A and
  1.9 ms with B, on average 0.10 and 0.11 ms; the `TB_VS_MB` tracks there 0.07 to 0.24 ms a step on average, their
  slowest 4 to 114 ms (the emulator's pauses, not a measure of the phones). The phones' worst step of `T_DSHIP`: to be
  measured with `--phone`.
- **M5 step 8, the smooth motion measured** (2026-12-20, this PC, Release). `tools/smooth-measure` hands a recorded
  flight's steps to `render/modern`'s `SmoothMotion` as the window hands its frames (the window loop's display clock
  and pacing, `sim`'s `FrameClock` with `FSIM.LBB`'s levels) and compares each refresh with the truth at the refresh's
  moment: `T_FREEF_TURNS` (the original's live flight, rolls each way; the truth between the steps its 128 Hz poses,
  which lie on the line between two steps: a step's 128 Hz moves are its own constant one, `flight-model.md`; the
  orientation by the shortest turn) and `SWEEP1` (the original's demo with AI: the player and its moving aircraft
  within 3 km; their truth between the steps the same line), from 5 s on, the screen 1280 x 720 at the original's
  vertical angle (831 pixels a radian). The model's delays and corrections agree with the window's own
  (`--frame-times`' `behind_us` and `jump_mm` at 60, 144 and 240 Hz: off 46 / 32 ms, interpolation 94 / 64 ms,
  prediction 0, the corrections' largest 0.09 m / 0.08 m and 0.8 / 0.7 degrees, by the original's pacing / by the
  steps). Run from the build folder: `tools\smooth-measure\Release\smooth-measure.exe --game <game> --trace
  <traces>\T_FREEF_TURNS-a.trace --subject 1 [--world 16,128,256] [--pacing original,aligned,each-step]
  [--hz 60,144,240] [--ease step,4,67ms]` (a line per configuration). What the columns are:
  - **delay**: how far the state drawn is behind the picture's moment, the average (ms);
  - **jump**: prediction's correction of the player when a step comes, the largest over the flight (m, degrees, and
    the degrees in pixels at 720 lines);
  - **uneven**: each refresh's turn of the camera less the truth's turn over the same refresh (RMS, degrees), and the
    same of the horizon's move on the screen (RMS, pixels, the largest of its left end, middle and right end): 0 is
    motion as even as the truth's;
  - **key**: from a key to the first picture that shows its effect (a roll key: the step that reads it turns the path
    from the next step's 128 Hz moves on), pressed anywhere between two frames, the average (ms); the least is a step
    (62.5 ms) at the original's rates;
  - **pair**: another moving aircraft's place on the screen (from the player's cockpit) against the truth at the
    picture's moment, the average (pixels; `SWEEP1`), and its place relative to the player (formation, m). Against the
    truth at the moment the picture stands for the error is 0 off, 0.6 pixels (0.02 m) interpolating and the same as
    above predicting: every object is drawn at the same moment, so none shifts against another.

  **The original's rates (the player's 128 Hz, the world's 16 Hz), the window's frames by the steps** (the default,
  app.md "A flight in the window"; by the original's pacing the delays are 46 ms off and 94 ms interpolating, the
  corrections 0.11 m and 0.96 degrees, the pair 22, 52 and 6.6 pixels, the keys 78 and 93 ms off and interpolating);
  prediction's correction eased over a step's time:

  | Way | Hz | delay | jump m / deg / px | uneven deg / px | key | pair px / m |
  |---|---|---|---|---|---|---|
  | off | 60 | 32 | - | 0.128 / 1.49 | 79 | 19 / 7.0 |
  | | 144 | 30 | - | 0.091 / 1.05 | 76 | 18 / 6.7 |
  | | 240 | 32 | - | 0.072 / 0.84 | 79 | 19 / 7.0 |
  | interpolate | 60 | 63 | - | 0.018 / 0.22 | 79 | 36 / 13.9 |
  | | 144 | 63 | - | 0.008 / 0.09 | 77 | 36 / 13.9 |
  | | 240 | 63 | - | 0.005 / 0.06 | 79 | 36 / 13.9 |
  | predict | 60 | 0 | 0.09 / 0.63 / 9 | 0.014 / 0.19 | 79 | 6 / 0.23 |
  | | 144 | 0 | 0.09 / 0.65 / 9 | 0.006 / 0.08 | 76 | 6 / 0.23 |
  | | 240 | 0 | 0.09 / 0.68 / 10 | 0.004 / 0.05 | 79 | 6 / 0.24 |

  **The world at 128 Hz and at 256 Hz, modelled** (Marek's candidates 128+128 and 256+256, `sim.md` "The rates": not
  built; the truth sampled at each 1/128 s or 1/256 s step, its velocity the next step's move, as a world stepped so
  often would hand over; a frame at each step's moment, at most one a refresh, all the steps due run then; with the
  original's pacing, frames at most 32 a second, four or eight steps a frame: the delays 19 / 17 ms off and 39 / 35 ms
  interpolating, little gained):

  | World | Way | Hz | delay | jump m / deg / px | uneven deg / px | key | pair px / m |
  |---|---|---|---|---|---|---|---|
  | 128 | off | 60 / 144 / 240 | 4.4 / 4.0 / 4.4 | - | 0.012 / 0.011 / 0.018 deg, 0.15 / 0.13 / 0.21 px | 16 / 12 / 12 | 2.7 / 0.96 |
  | | interpolate | 60 / 144 / 240 | 8.8 | - | 0.004 / 0.003 / 0.002 deg, 0.06 / 0.04 / 0.02 px | 17 / 13 / 12 | 5.3 / 1.9 |
  | | predict | 60 / 144 / 240 | 0 | at most 0.09 / 0.09 / 1.2 | 0.004 / 0.004 / 0.003 deg, 0.06 / 0.06 / 0.04 px | 16 / 12 / 12 | 0.9 / 0.02 |
  | 256 | off | 60 / 144 / 240 | 2.3 | - | 0.008 / 0.008 / 0.005 deg, 0.10 / 0.09 / 0.06 px | 12 / 7 / 6 | 1.5 / 0.5 |
  | | interpolate | 60 / 144 / 240 | 4.8 | - | 0.003 / 0.002 / 0.001 deg, 0.04 / 0.03 / 0.02 px | 13 / 8 / 6 | 2.9 / 1.1 |
  | | predict | 60 / 144 / 240 | 0 | at most 0.14 / 0.04 / 0.6 | 0.002 / 0.002 / 0.003 deg, 0.04 px | 12 / 7 / 6 | 1.1 / 0.03 |

  What they show: at the original's rates prediction is the evenest and has no delay, its price a correction of up to
  9 pixels (0.6 to 0.7 degrees as a roll begins or ends) eased over 62.5 ms; interpolation is nearly as even, exact
  between its steps, but a step behind (63 ms), which puts another aircraft 36 pixels (14 m) from where it is at the
  picture's moment; off shows each step for 30 to 60 ms (the uneven column ten times the others'). A key's effect needs
  a step at these rates whatever the way (76 to 79 ms on average). With the world at 128 Hz and a frame at each step
  every way is within a few hundredths of a degree a refresh, the delay 4 to 9 ms and a key 12 to 17 ms: the choice
  between the ways matters little there. The easing over a step's time is evener than over 4 refreshes at 144 and 240
  Hz (0.006 against 0.010 and 0.004 against 0.007 degrees) and the same at 60 Hz. Interpolation's Hermite curve
  against the 128 Hz truth at the moment it stands for: within 0.02 m (another aircraft's place relative to the
  player), so the player's eight poses of a step need not be handed over.

  **The simulation at 128+128 and 256+256** (`--rates`, headless `--time`, `T_FREEF.MIS` for 200 s of its time, the
  player and the mission's still objects; the AI and the moving objects are not built until M6): 45 µs of the PC's
  time a second of the flight at 128+16, 75 µs at 128+128, 160 µs at 256+256; the slowest step 0.1 to 0.2 ms. The
  phones (an estimate): the E7's 0.13 ms a step at 16 Hz (M3 above) gives about 2 ms a second; the world's own work a
  step (the AI, M6) is multiplied by 8 at 128 Hz and by 16 at 256 Hz.
- **M6a step 9, the smooth motion on the AI aircraft** (2026-12-22, this PC, Release; the decision of 2026-12-20 for
  prediction stands). `tools/smooth-measure` as above, `--pacing aligned` (the window's frames by the steps), on the
  original's live flights with AI aircraft (FM15: theirs a 128 Hz move too): `KVOTCHUR_TURNS` (three wingmen in
  formation through four turns) and `AIR6_ROUTE` (the AI Su-27 on its route, within 3 km of the player at times); a
  trail left out of the pair (`kind` 0: its place jumps as its ring's origin moves, and it is drawn at its step's
  places). The other aircraft's place relative to the player against the truth at the picture's moment, m (60 / 144 /
  240 Hz alike): off 0.13 and 8.9, interpolation 0.25 and 18.0, prediction 0.19 and 0.03; the player's own columns as
  M5's (prediction no delay, its correction at most 0.17 m and 0.6 to 0.7 degrees, 9 pixels, in `KVOTCHUR_TURNS`'
  rolls, 0.12 m and 4 pixels in `AIR6_ROUTE`; interpolation 63 ms behind). The wingmen in close formation stay within
  a fifth of a metre every way; the AI on its own route is drawn where it is only by prediction.
- **M5 step 11, the modern picture's frame times** (2026-12-21, the desktop PC: 24 threads, an AMD Radeon RX 6800
  (GL 3.3 core), the display 2560 x 1440 at 144 Hz; Release, `--frame-times`; the flights flown by the references'
  controls, `--controls-from` `T_FREEF_TURNS` and `T_FTOFF_CLIMB`, 3,200 steps (200 s) each, the views F1, then F2
  and F1 again by `--press`; nothing else building or running meanwhile). **Fullscreen** at 2560 x 1440, vsync,
  MSAA 4x, F12 pressed 20 times by `--press`; the modern refreshes after the first second, in ms, average / 99th
  percentile / slowest, against 6.94 ms:

  | Run | Distances, detail | modern CPU | modern GPU | missed refreshes (all) | the switches' refreshes |
  |---|---|---|---|---|---|
  | `T_FREEF`, 144 Hz | 64, 8, 8 (the defaults) | 0.43 / 0.66 / 5.3 | 1.6 / 2.7 / 2.8 | 91 of 28,743 | 5 to 9 ms, one 14.5 |
  | `T_FTOFF`, 144 Hz | 64, 8, 8 (the defaults) | 0.26 / 0.77 / 2.1 | 1.0 / 4.4 / 8.6 | 69 of 28,747 | 1 to 8 ms, one 10.6 |
  | `T_FREEF`, 144 Hz | 64, 6, 8 | 0.31 / 0.44 / 1.5 | 1.2 / 2.6 / 7.2 | 85 | |
  | `T_FREEF`, 144 Hz | 64, 10, 10 | 0.57 / 0.93 / 4.8 | 2.6 / 5.1 / 9.6 | 75 | |
  | `T_FREEF`, 144 Hz | 64, 12, 12 | 0.75 / 1.3 / 3.0 | 3.1 / 6.6 / 7.0 | 284 | up to 13.3 ms |
  | `T_FTOFF`, 144 Hz | 64, 12, 12 | 0.28 / 0.75 / 3.1 | 1.2 / 6.2 / 7.2 | 81 | |
  | `T_FREEF`, 144 Hz | 64, 64, 64 | 2.8 / 3.5 / 7.1 | 7.5 / 10.9 / 21.4 | 6,222 of 23,149 | 14 to 28 ms |

  **The defaults** (`app.md` "The settings file") are the highest that hold 144 Hz with room: the 99th percentile
  within 70 % of the period for the CPU and the GPU in both flights (the take-off over the airfield is the heaviest:
  its GPU's 4.4 ms); 10, 10 and 12, 12 pass it on the GPU (5.1 and 6.6 ms) and 12, 12 misses refreshes by load. The
  ground's distance costs little (its choice and building 0.03 ms on average, the slowest 1.2 ms), so it is at its
  highest; the objects' distance and the detail make the draws. **The missed refreshes left**: 70 to 90 flagged in each
  200 s run whatever the load (35 to 57 lost by the clock: the elapsed time over the period less the refreshes; the
  per-refresh count also flags a late swap followed by an early one, e.g. 11 ms then 2.5 ms). At each of them the
  loop's own work was small (the events 3 µs, the picture 0.3 to 0.6 ms, no simulation frame on most, no sleep: the
  swap waits for the display) and the swap itself blocked 10 to 34 ms; spaced irregularly (0.01 to 10 s apart), not
  after F12 nor at the steps. Unchanged by classic flat alone (0.1 ms refreshes), without `--frame-times` (no file
  written, no timer queries), with `glFinish` after the swap, and with SDL's exclusive fullscreen at the desktop's
  mode (short runs of 46 s, 12 to 18 each); a program of a few lines that only clears and swaps an SDL OpenGL window
  in fullscreen with vsync missed 9 in 45 s on the same PC. So they come from the presentation of a windowed OpenGL
  picture on Windows (the desktop's composition and the driver), not from the program; more of them while the PC is
  used beside the run. A switch's refresh (F12) costs at most 2.4 ms of CPU at the defaults (the first modern picture
  after classic flat) and fits; at the highest multipliers it does not (5 to 7 ms). The highest multipliers draw at
  about 90 Hz on this PC, GPU-bound, and reach the objects' table's room (`ModernObjects::kMaxDraws`, 8,192 models;
  measured before a group of trees was one draw, "The trees as one mesh").

  **The hidden window** (`--hidden-window --size 2560x1440`, MSAA 4x, `--display-clock`, the same flights) measures
  the CPU but not the GPU's whole cost: its GPU times are a third to a half of fullscreen's at the same settings (no
  pixel of a hidden window is shaded), so a setting is checked fullscreen. At the defaults, 144 Hz: CPU 0.36 / 0.98 /
  2.1 (`T_FREEF`) and 0.29 / 0.99 / 5.8 (`T_FTOFF`); at 60 Hz the same flights 0.39 / 0.72 / 1.6 and 0.29 / 1.0 / 2.5,
  no refresh over the period. The highest multipliers at 60 Hz: CPU 5.2 / 9.3 / 10.9 and GPU 5.8 / 8.8 / 11.3
  (`T_FREEF`), 2.3 / 8.9 / 14.1 and 2.6 / 8.6 / 12.1 (`T_FTOFF`): about 60 Hz on average, not at the 99th percentile.
  Where the CPU goes at the highest multipliers (`T_FREEF`, the parts' columns, average / 99th percentile): the
  objects' decision 2.2 / 2.7 ms (posing the 8,192 models' parts; the cells' walk about 0.5 ms of it), the depth
  passes 1.9 / 6.5 ms, the ground 0.03 / 0.04. At 60 Hz windowed the display's own rate would need a change of the
  display's mode, so 60 Hz is measured by the display clock only.
  **The Mac's** (a MacBook Pro, M1, macOS 26.6, OpenGL 4.1 over Metal, 2026-12-25; the same flights' first 800 steps,
  the views F1, F2, F12 three times; fullscreen at 2756 x 1676, 60 Hz, MSAA 4x, the defaults 64, 8, 8), in ms, average /
  99th percentile / slowest, against 16.7: `T_FTOFF` CPU 7.2 / 7.8 / 13.4, GPU 7.5 / 8.5 / 11.7; `T_FREEF` CPU 6.7 / 7.6 /
  17.9, GPU 4.3 / 6.9 / 10.1; no refresh missed after the first second but one when F12 comes back to modern (28 and
  33 ms). Classic flat and classic smooth: CPU 1.0, GPU 2.5 to 3.1. So the defaults stay. Most of the CPU's time
  is the depth's passes (about 6 ms, the driver's draws), so a display of 120 Hz would not be held by an M1.
  The notebook's (an i7-12700H with Intel Iris Xe, 2026-12-20, the earlier code): 60 Hz fullscreen at the then
  defaults 4, 4, 2 held (no refresh missed after the first second, CPU 1.9 / 4.5 / 9.0, GPU 3.3 / 3.9 / 4.3 ms).
- **M9 step 8, the settings' three levels of detail as they were then** (2026-12-26; today's: the next
  point), on the notebook (Intel Iris Xe, GL 3.3 core; Release, `--hidden-window --size 1920x1080 --display-clock 60`,
  MSAA 4x, the flights and controls of M5 step 11, 800 steps in F1). The modern refreshes after the first second, in ms, average / 99th percentile, and the models drawn on average:

  | Level (`ground-distance`, `object-distance`, `detail`) | `T_FREEF` CPU | GPU | models | `T_FTOFF` CPU | GPU | models |
  |---|---|---|---|---|---|---|
  | high (64, 8, 8) | 3.1 / 9.3 | 1.7 / 2.4 | 1,039 | 4.5 / 16.1 | 2.0 / 4.5 | 1,795 |
  | medium (16, 4, 4) | 1.6 / 4.6 | 1.5 / 2.2 | 105 | 3.3 / 6.6 | 1.6 / 2.6 | 1,127 |
  | low (4, 2, 2) | 1.1 / 4.5 | 1.6 / 3.1 | 11 | 1.9 / 3.5 | 1.3 / 2.1 | 350 |

  The slowest refresh was 28 to 44 ms at every level (other programs were running). A hidden window shades no pixel,
  so the GPU's whole cost is **not measured** here: a fullscreen run on the notebook and the iPad are left.
- **Android's level of the graphics, measured** 2026-12-27 on Marek's tablet, a HONOR Pad 9 (Adreno 710, OpenGL ES 3.2,
  2560 x 1600, the display at 60 Hz, in a few runs at 90), the package of tests (Release), the cockpit of the track
  `CAS_1.TRK` over a town, `--frame-times`. `ground-distance` is 64; the pictures of the first half second are left out.
  The pictures a second and the GPU's median time, against 16.7 ms:

  | `object-distance` | `detail` | `antialiasing` | pictures a second | GPU |
  |---|---|---|---|---|
  | 8 | 8 | 4 (High, the PC's defaults) | 8 | 111 ms |
  | 8 | 8 | 0 | 24 | 33 ms |
  | 8 | 2 | 0 | 46 | 15.7 ms |
  | 4 | 4 | 0 | 50 | 14.5 ms |
  | 3 | 4 | 2 | 36 | 19.8 ms |
  | 3 | 4 | 0 | 58 | 11.5 ms |
  | 3 | 3 | 0 | 60 | 9.9 ms |
  | 2 | 4 | 2 | 54 | 11.4 ms |
  | 2 | 2 | 4 | 37 | 14 ms |
  | 2 | 2 | 2 | 60 | 8.3 ms |
  | 2 | 8 | 0 (Medium, a tablet's defaults) | 60 | 7.9 ms |

  Over 18 s of the same track, with the densest part of the town, 2, 8, 0 holds 60 with no refresh missed; 3, 8, 0 has
  56 (12.1 ms). A new player's start there (a user's folder with no `reborn.ini`) takes Medium by itself and holds the
  same 18 s: 1,050 pictures, 60.0 a second, one refresh missed, the GPU 8.3 ms, 9.4 at the 95th percentile. A file
  with numbers of its own (3, 4, 2) keeps them, byte for byte.
  What it says: the antialiasing costs the most (with 4x more than three times the picture without it), then the
  objects' reach; the models' detail costs little while the reach is short, and the ground's reach nothing that can be
  seen (4, 4, 0 is the same at `ground-distance` 16). So Medium spends the time on the detail and has no antialiasing.
  **Low** was to be 16, 2, 4 without antialiasing: 7.6 ms against Medium's 7.8 in the same minutes (the track's first
  120 steps), so it would have been no faster. The objects' reach alone makes a difference: 16, 1, 4 and 16, 1, 2 and
  64, 1, 8 are 5.2 to 5.3 ms (about 60 models drawn, at reach 2 about 540; the depth's passes 1 ms of the processor
  instead of 3). 4, 1, 1 had 6.9 ms, not looked into. Over the 18 s 64, 1, 8 holds 60 with 5.7 ms and 64, 1, 4 with
  5.6, against Medium's 8.3. So Low is 64, 1, 8: the original's reach of the objects, the rest as Medium's.
  **The night's lights** (`PILOT_7`, 100 steps, on and off twice each): 7.5 and 7.6 ms with them, 7.5 and 7.8 without:
  nothing that can be measured.
  **The hitches in a hard pull**: farther in the same track (26.5 to 30 s, the steps 423 to 477) 38 pictures cost the
  GPU 62 to 76 ms at 2, 2, 2 and 44 pictures 61 to 70 ms at Medium, nearly all the first of a new step; those between
  them 3 to 4 ms. It is the blackout by the player's g: the headless frames of those steps have the palette darker,
  those before and after them have not, and the cockpit's pictures are made again with each new palette
  (`render-modern.md` "Traps"). The same flight seen from outside (F2 before the pull), where no cockpit is drawn, has
  no picture over 9 ms in those steps. So no level of the graphics takes it away. These are the numbers of the smoothing
  in one draw. **In three draws** (`render-modern.md` "The edges in three draws"), 2026-12-29, on the notebook: the same steps at Medium, `--hidden-window --size 2560x1600 --display-clock 60 --steps 500` (the kept
  pictures are drawn whole in a hidden window too), the GPU's median of the first picture of a step in the pull, and over
  that of the steps 300 to 415 before it:

  | Card | one draw | three draws |
  |---|---|---|
  | Intel Iris Xe | 4.6 ms, 3.7 over | 2.0 ms, 1.1 over |
  | NVIDIA RTX 3050 Ti | 2.3 ms, 2.0 over | 1.05 ms, 0.8 over |

  In OpenGL ES 2.0, the tablet's, the same: 4.6 and 2.0 ms on Intel's, 2.4 and 1.1 ms on NVIDIA's.

  **On the tablet** (2026-12-29, the same pull at Medium, 500 steps, the display at 90 Hz, at most 60 pictures a second; the version of
  2026-12-27, `77ccb67`, then this one, `6dc3cf5`, installed over it, two runs each):

  | The steps 423 to 477 | before | after |
  |---|---|---|
  | pictures a second | 23.1, 23.4 | 58.6, 59.2 |
  | the GPU, the first picture of a step, median | 62.1, 62.2 ms | 16.3, 16.7 ms |
  | the same, the worst | 70.1, 70.2 ms | 35.4, 35.4 ms |
  | pictures over 30 ms | 44, 44 | 4, 2 |
  | refreshes missed | 177, 178 | 7, 5 |

  The slowest pictures left are at the pull's start (the steps 423 and 424). Before the pull (the steps 30 to 400) both
  versions hold 60 with no refresh missed, but the GPU's median is about 1 ms higher in the new one (8.4 and 9.5 ms in the steps 120
  to 250, both runs alike), the overlay's processor time 0.3 ms instead of 1.0. Why: the next paragraph.

  **The phones' ways of drawing on the tablet** (2026-12-29, the same place, the steps 30 to 199 at Medium, 60 pictures a second in
  every run with no refresh missed; switches of a trial, of which `main` has `--gathering` alone; two runs where two numbers stand). The processor's time is
  the ground's, the objects', the passes' and the overlay's together:

  | Way | The GPU, median | The processor |
  |---|---|---|
  | `77ccb67`, two days before | 8.1, 8.2 ms | 6.6, 6.4 ms |
  | `main` | 9.4, 9.4 | 5.4, 5.6 |
  | the depth cleared between the passes, not drawn over (`forgetDepth`) | 8.8, 8.8 | 5.6, 5.6 |
  | the ground's corners not packed (`setGroundPacked(false)`) | 8.5, 8.6 | 5.7, 5.6 |
  | both of these | 8.1 | 5.4 |
  | what is drawn apart left where the list has it (`setApartFirst(false)`) | 9.1 | 5.8 |
  | nothing hidden under the cockpit's tiles | 9.3 | 5.5 |
  | the ground in cells (`setGroundCells`) | 9.2, 9.2 | 5.5, 5.6 |
  | the objects gathered while the camera stands (`setGathering(true)`) | 9.4 | 5.6 |
  | **every draw of at most 300 corners gathered** (`setGathering(true, 300)`, the phones') | **5.4, 5.4** | **3.9, 3.9** |
  | that and the ground in cells | 5.1 | 4.0 |
  | that, the depth cleared and the corners not packed | 5.5 | 4.0 |

  So the millisecond more is the depth drawn between the passes and the packed corners, both made for the phones' chips and on everywhere; with
  the objects gathered neither costs anything. With the objects' reach at 4 (the steps 30 to 149) the gathering brings 46.5
  pictures a second to 59.9 (the GPU 17.7 and 5.9 ms), at 8 26.5 to 35.6 (32.6 and 23.8 ms; more than half of the draws' time stays,
  likely as the list has no room for all of them: not looked into). On a PC the gathering
  costs up to 0.8 ms of the processor and saves the GPU nothing. The iPad and the iPhone: below. Since then the gathering is on for Android, and it takes an object's parts all together or none
  (`render-modern.md` "The objects gathered"); these times are from before that.

  With that rule and the hills' relief in the program (2026-12-29, the same flight, steps and settings, two runs each, 60 pictures a second,
  no refresh missed): the GPU 9.2 and 9.3 ms without the gathering, 6.2 and 6.2 with it, 5.4 and 5.4 with it and
  `hill-relief = off`; the processor 5.5 and 4.0. So the rule costs nothing and the hills 0.8 ms, which without the gathering do not show.
  The hard pull holds 59.2 pictures a second as before, the reach 4 59.9 (the GPU 6.7 ms).

  **The gathering on the iPad and the iPhone** (2026-12-29, an iPad Pro with the M4, 2752 x 2064 at 120 Hz, and an iPhone 15 Plus with
  the A16, 60 Hz; `CAS_1`, the steps 30 to 199, the ground 64, `hill-relief = fine`, `frame-limit = off`, two runs each way in turned order,
  each number a run). Every run without a trace holds the display's rate either way: 120.0 on the iPad with no refresh missed, 59.6 to
  60.1 on the iPhone with 0 to 5 missed, off and on alike. The processor is the ground's, the objects', the passes' and the overlay's median together:

  | Device, the objects' reach, the detail | The processor, off | on | The GPU, off | on |
  |---|---|---|---|---|
  | iPhone, 2, 8 (Medium) | 3.3, 3.8 ms | 1.9, 1.9 ms | 3.05 ms | 2.91 ms |
  | iPhone, its own settings (the program's for a touch device) | 2.9, 3.0 | 1.9, 2.0 | - | - |
  | iPhone, 4, 8 | 5.9, 6.0 | 4.1, 4.1 | 4.43 | 4.32, 4.24 |
  | iPhone, 8, 8 | 6.1, 6.1 | 6.0, 6.1 | 6.51 | 5.90 |
  | iPad, 2, 8 (Medium) | 3.0, 3.1 | 2.3, 2.3 | 2.49, 2.48 | 2.34, 2.29 |
  | iPad, 4, 8 | 3.0, 3.0 | 3.3, 3.3 | - | - |
  | iPad, 8, 8 | 3.9, 3.9 | 3.7, 3.7 | - | - |
  | iPad, 16, 16, smooth edges 2 | 5.2, 5.2 | 5.3, 5.4 | 6.06, 5.88 | 6.01 |

  How far the numbers go. The driver has no timer queries, so the GPU's time is of Instruments' "Metal System Trace" (`xctrace` over
  the network): the union of the game's vertex and fragment intervals divided by the pictures. The trace itself holds the GPU at its lowest
  clock (the state "Minimum", induced), so off and on compare at one clock, but a flight's own times are others; each number is of 0.8 to
  4.4 s, where the connection broke there is one run alone, and "-" is not measured at that clock. With the GPU's instrument alone the clock is
  the system's: the iPhone at Medium 3.10 to 3.34 ms off and 2.84 to 2.90 on, but at the reach 4 and 8 from 2.8 to 6.3 ms in the same setting,
  of no use for a comparison. The processor's clock is the system's too: at the reach 4 on the iPad the ground, the same work, took twice as long with
  the gathering on (0.12 ms and 0.06), so that row says nothing against it; in the last row it took the same. Both devices stayed cool
  (the thermal state Nominal in every trace).

  So the iPhone gains 1 to 2 ms of the processor up to the reach 4 and loses nowhere: on. The iPad gains 0.7 ms of the processor and 0.2 of
  the GPU at Medium, at the higher level the GPU gains nothing and the processor loses 0.2 ms: off. Neither shows more pictures by it.

  **The gathered objects' pictures** (2026-12-29, the notebook's Intel chip, `--pictures --renderer modern` with
  `--gathering off` and `on`, 1280 x 800, the ground 64, the detail 8, no smooth edges, the smooth look; 24 pictures of each
  flight, the world alone and with the overlay, 25 million pixels each; ES 2.0 and OpenGL 3.3):

  | Flight | The objects' draws a picture | Pixels apart, the world / with the overlay |
  |---|---|---|
  | `CAS_1`, the objects' reach 2 (ES 2.0) and 4 (GL 3.3) | 458 and 1,016, together 11 and 13 | 0 / 0 in both |
  | `T_FTOFF`, a take-off, the cockpit, 2 (ES) and 4 (GL) | 296 and 827, together 17 | 16 / 15 in both |
  | the same from outside, 2 (ES) | 134, together 17 | 215 / 5 |
  | `PINPOINT`, by night, 2 (ES) and 4 (GL) | 55 and 158, together 6 and 10 | 5 / 11 and 3 / 9 |
  | `SHIP1`, ships, 4 (ES) | 178, together 10 | 1 / 0 |
  | `AIR6`, from outside, 2 (ES) and 4 (GL) | 182 and 420, together 21 and 23 | 0 / 0 in both |

  Single pixels at the edges of far things, at most 4 in a picture, but for the take-off from outside: up to 55 in one patch of the
  vapour over the wing's root, which lies over itself there, and whether a pixel of it is drawn once or twice hangs on
  the last bit of its depth. It is so without the gathering too: the same picture with the overlay and without parts there in 498 pixels.

  The same on Marek's tablet (the Adreno 710's driver, `--pictures` in the application, 23 pictures of a flight, 1280 x 800): `CAS_1`,
  `T_FTOFF` from the cockpit and `PINPOINT` by night the same to the last bit, the world and with the overlay; `T_FTOFF` from
  outside 181 / 2 pixels apart, up to 50 in a picture in the same patch of vapour (364 pixels part there without the gathering
  too); `PILOT_7`, by night on an airfield from outside, 109 pixels a picture by 1 of 255. `CAS_1` at 2560 x 1600 with the
  reach 4, five pictures: 7 / 4 single pixels. The draws fall from 456 to 11 a picture (`CAS_1`), at the reach 4 from 1,273 to 34.

  The same on the iPad and the iPhone (Apple's OpenGL ES 2.0 over Metal, 23 pictures of a flight, 1280 x 800, the reach 2, the world and with the
  overlay alike): `T_FTOFF` from the cockpit and `PINPOINT` by night the same to the last bit, `CAS_1` one pixel; `T_FTOFF` from outside
  699 pixels on the iPad and 696 on the iPhone, at most 157 in a picture, on the arms of far lamp posts. None by more than 1 of 255. The draws fall
  from 557 to 13 a picture (`CAS_1`) and from 663 to 33 (`T_FTOFF`).

  The picture with the cockpit (`--pictures`' `...-modern-overlay.bmp`; `...-modern.bmp` is the world alone and shows nothing of
  this) is the same but for the last bit of a few pixels: 37 pictures in OpenGL 3.3 and the same 37 in ES 2.0 on each card,
  252 million pixels a card (`CAS_1` through the whole pull at 2560 x 1600 and three steps at 1280 x 720 and 1600 x 1200,
  `PILOT_7` by night at 2556 x 1179, `AIR1` at 1920 x 1080, both with the mirrors): 4 pixels differ on Intel's card and 20
  on NVIDIA's, each by 1 of 255.
- **M9 step 19, the menu, the encyclopedia and the editor** (2026-12-27, the notebook: Intel Iris Xe, GL 3.3 core;
  Release of 0.4.1, nothing else compiling). Each page drawn 240 times in a row off the window, four samples a pixel,
  1.5 pixels a point at 1920 x 1080 and 2 at 2732 x 2048, every picture to its end (`glFinish`), three runs, by a
  measuring loop that is not in the program. In ms, the average of the best and the worst run / the highest 99th
  percentile of the three:

  | Page | CPU | whole, 1920 x 1080 | whole, 2732 x 2048 |
  |---|---|---|---|
  | the menu's first page over the living airfield | 1.7 to 2.0 / 3.3 | 7.8 to 9.0 / 14.7 | 10.3 to 10.5 / 18.0 |
  | MISSIONS over the same | 1.8 to 2.0 / 6.0 | 8.1 to 11.4 / 13.5 | 12.6 to 12.9 / 19.6 |
  | the encyclopedia, the Su-27 | 0.0 to 0.2 / 0.5 | 1.4 to 1.9 / 2.7 | 1.9 to 2.2 / 3.0 |
  | the editor, the whole Crimea | 0.1 to 0.2 / 0.6 | 1.4 to 1.7 / 3.1 | 2.6 to 3.8 / 4.7 |
  | the editor, an airfield near (3 m a point) | 0.1 to 0.2 / 2.1 | 0.8 to 1.2 / 1.9 | 2.0 to 3.0 / 5.0 |
  | the editor, a town near (3 m a point) | 0.1 to 0.2 / 0.6 | 1.2 to 1.5 / 2.3 | 2.5 to 3.4 / 4.2 |
  | the editor, the town at 12 m a point | 0.1 to 0.2 / 0.5 | 1.0 to 1.6 / 2.8 | 2.9 to 3.4 / 4.3 |

  So the editor is no slower than `render-map.md` has it (1.2 to 2.7 and 2.4 to 4.7 ms) and the living menu costs the
  processor what `menu.md` has (2 to 4 ms a picture, about 16 pictures a second). Not measured on the iPad.
- **The whole ground before a flight's first picture** (2026-12-30, `app.md` "A flight in the window"; Marek-PC, a hidden
  window of 2560 x 1440, the defaults, `T_FREEF` and `T_FTOFF`, four runs each): 58 to 62 ms of the picture's 63 to 68, after
  the graphics were made anew 54 to 57, and nothing left to build at the pictures after it; made a part a picture it was
  complete after some 1,030 pictures (7 s at 144 Hz). From the picture's start to the next one's 74 to 85 ms by the wall clock
  (113 the first time, in the driver's swap); by the flight's 0.2 ms at most (the last run of each).
- **The trees as one mesh** (2026-12-30, `render-modern.md` "The meshes"; the PC with the RX 6800, 2560 x 1440, 144 Hz, MSAA 4x,
  Release, `object-distance` and `detail` 16, the ground 64, `frame-limit = off`). Three flights of 20 s of `T_FREEF` moved over the
  densest town: LOW 72 m high through it, HIGH 1,990 m high towards it, BACK 72 m high looking to lower z. Three programs:
  0.5.0; the cells walked from the camera outward ("The cells' cache"); that and the trees joined. Two runs of each, in turned
  order, the first 30 steps left out; a hidden window drawn into a target of its own with 4 samples, so that its pixels are
  shaded. The GPU's and the processor's time, median / 99th percentile in ms, of the worse run:

  | Flight | Program | GPU | CPU | models | left out, most | `glDrawElements` |
  |---|---|---|---|---|---|---|
  | LOW | 0.5.0 | 4.50 / 6.51 | 4.46 / 7.25 | 8,192 (full) | 5,431 | 12,389 |
  | | the order | 4.47 / 5.06 | 2.07 / 4.99 | 8,192 (full) | 5,431 | 12,448 |
  | | the trees too | 1.78 / 2.20 | 1.41 / 1.60 | 4,416 | 0 | 5,927 |
  | HIGH | 0.5.0 | 4.45 / 5.05 | 4.10 / 5.33 | 8,192 (full) | 8,022 | 12,535 |
  | | the order | 4.48 / 4.96 | 4.26 / 5.24 | 8,192 (full) | 8,022 | 12,535 |
  | | the trees too | 1.97 / 2.43 | 1.49 / 1.90 | 4,552 | 0 | 6,573 |
  | BACK | 0.5.0 | 2.67 / 3.46 | 3.00 / 3.38 | 8,192 (full) | 8,458 | 9,602 |
  | | the order | 4.49 / 4.95 | 2.15 / 4.96 | 8,192 (full) | 8,458 | 12,354 |
  | | the trees too | 1.87 / 2.17 | 1.29 / 1.49 | 4,160 | 0 | 6,345 |

  So the order alone changes what is missing (the nearest object ever left out in BACK 7.1 km away, 84 m before) and saves no
  time: BACK's GPU has more to do, the near things that were missing. The trees bring the time and the room. What was dear was
  not the triangles but the change from faces to lines and back, once for each tree of a group: about 4,000 such draws a
  picture, 0.6 us of the GPU each (LOW without its lines took 1.8 ms instead of 4.4; that is also why `detail` 8 cost 1.5 ms
  less than 16 with nearly as many draws).

  Fullscreen with `swap = adaptive`, LOW, two runs of each: a GPU's time past about 4.9 ms made the next picture late.

  | Program | GPU | interval, median / 95th / 99th | intervals over 7.4 ms | pictures a second |
  |---|---|---|---|---|
  | 0.5.0 | 4.34, 4.41 | 7.01 / 7.64 / 7.91 | 21.0, 21.9 % | 140.1, 139.9 |
  | the order | 4.67, 4.58 | 7.01 / 7.57 / 7.82 | 19.8, 15.5 % | 140.2, 140.5 |
  | the trees too | 1.08, 1.08 | 6.95 / 7.04 / 7.10 | 0.3, 0.3 % | 143.9, 143.6 |

  Windows' own list of the pictures shown (PresentMon, 12 s, one run of each): 72 of 1,650 stayed for two refreshes before
  (4.4 %), 1 of 1,032 now. HIGH: 141.9 and 142.7 pictures a second before, 143.9 now, the GPU 4.5 and 1.4 ms. BACK: 143.8 and
  143.9, 1.6 and 1.4 ms. LOW with `swap = off`: 203 pictures a second before, 392 now. With 8 and 8 LOW and HIGH held 144
  before as now, the GPU 1.9 and 0.7 ms in LOW, 1.1 and 0.6 in HIGH.

  With `object-distance` and `detail` 8 (hidden, 0.5.0 and the trees too, the worse of two runs, in LOW one run; nothing left out by either):

  | Flight | GPU | CPU | models |
  |---|---|---|---|
  | LOW | 2.41 / 3.36, now 0.82 / 1.05 | 1.34 / 1.93, now 0.75 / 0.92 | 5,781, now 2,108 |
  | HIGH | 1.86 / 2.26, now 0.74 / 1.06 | 1.45 / 1.91, now 0.82 / 0.96 | 5,864, now 2,101 |
  | BACK | 2.47 / 3.07, now 0.96 / 1.24 | 1.51 / 2.23, now 0.90 / 1.05 | 6,017, now 2,348 |

  With `--gathering on` and 4, 4 (the phones' way, on this PC, 2560 x 1600, 60 Hz, LOW): the models 2,092, now 970; the data
  sent 1.12 MB a picture, now 0.72; the GPU's 99th percentile 1.26 ms, now 0.35; the draws 244, now 268, for the nearest trees
  are past the list's 300 corners. In HIGH 146, now 137.

  **Not solved by it**: single stalls of about 105 or 210 ms in some hidden runs, in the driver or the swap, in 2 of the 17
  runs of the two older programs and in 2 of the 11 of the new one; none in the fullscreen runs. Their cause is not known.

  The pictures are the same: with the parts joined and apart (a temporary switch, the table's room raised so that neither
  leaves anything out), smooth look, six steps of each flight, 12 of the 18 are equal to the bit and each of the other 6
  differs in one pixel of 3.7 million, one sample at the edge of a far tree (a corner placed by the processor and one by the
  GPU round apart). Not measured: a phone, a tablet, the Mac.
- **The hills' relief** (2026-12-29, `render-modern.md`), on this notebook's integrated chip (Intel Iris Xe, driver
  32.0.101.7085, GL 3.3), Release, a hidden window of 1920 x 1080, 4 samples, the display clock 60 Hz, the graphics'
  defaults, 12:00, the outside view: 24 s among the hills at 950 m, at the end a slope over nearly the whole picture.
  Two runs of each, the second in the other order; the GPU's median / 95th percentile, ms:

  | `hill-relief` | in flight | a slope fills the view |
  |---|---|---|
  | `off` | 1.7 to 1.8 / 2.1 | 1.8 to 1.9 / 2.2 |
  | `smooth` | 1.8 / 2.2 | 1.9 / 2.4 |
  | `fine` | 2.0 / 2.4 | 2.2 / 2.7 |
  | `strong` | 2.0 to 2.3 / 2.7 | 2.1 to 2.2 / 2.6 |

  **Switched in a flight** (`menu.md` "The settings in a flight"; the same chip and window, no display clock, the pictures
  about 3 ms apart; `--graphics-script`, `--frame-times`), over the hills with the page open: from off all the regions are
  made anew within 29 pictures (0.2 s), back to off within 18 (0.1 s); with the ground at 16x within 33 and 20. The
  first picture of each comes 24 to 40 ms after the one before, the others at most 16 ms, so at 60 Hz one or two pictures
  are late while the flight waits, then half a second of building. The page closed at once after the change (the budget of
  a flight): 190 pictures, about 3 s at 60 Hz, none later than 11 ms but the first (33 ms).

  The sea switched the same way (2026-12-30, the display's own pace, a picture each 33 ms in the hidden window): each
  change makes one picture late, 39 to 70 ms after the one before, the others as before. Not measured on the other chip,
  a phone or a tablet.

  So `smooth` costs about 0.1 ms and the gullies 0.2 to 0.6; the processor's time is the same (0.7 to 1.0 ms at the
  median) and building the ground takes no longer in one picture (at most 4.7 to 5.3 ms with it, 6.5 without) but goes on
  over more of them. A hidden window's times compare the settings, they are not a fullscreen flight's. Not measured: a
  phone, the Mac, the other chip.

  On Marek's Android tablet (2026-12-29, Adreno 710, 2560 x 1600, Medium, the small objects gathered, a mission over the hills from
  2,200 m, the outside view, the steps 30 to 299, two runs of each in turned order; 60 pictures a second in all, no refresh
  missed), the GPU's median / 95th percentile / worst, ms: `off` 9.2 / 9.6 / 9.8, `smooth` 9.5 / 10.1 / 10.2, `fine` 10.3 / 10.8 to 11.1 /
  11.8, `strong` 10.2 / 10.8 / 11.9; the processor's time the same (1.3 to 1.4). So `fine` costs 1.1 ms of the 16.7 there and
  fits the tablet's level Medium (the default is `smooth` since that evening). A slope that fills the view was not measured there.
- **The sea** (2026-12-29, `render-modern.md` "The sea"), on the same notebook and chip, the same window and settings: 900
  pictures of the outside view over the open sea, which is about two thirds of the picture, the first 60 left out (the
  aircraft falls into it and the camera stays there). At 19:30 two runs of each, the second in the other order, at 12:00
  one; the GPU's median / 95th percentile, ms:

  | `sea` | 19:30 | 12:00 |
  |---|---|---|
  | `off` | 0.44 / 0.55 | 0.49 / 0.85 |
  | `soft` | 0.56 to 0.58 / 0.67 to 0.73 | 0.66 / 0.93 |
  | `waves` | 0.70 to 0.71 / 0.82 to 0.84 | 0.92 / 1.17 |
  | `strong` | 0.80 to 0.81 / 0.91 to 0.94 | 1.06 / 1.25 |

  So `soft` costs 0.1 to 0.2 ms, `waves` 0.3 to 0.4 and `strong` 0.4 to 0.6. The processor's time does not tell them apart (a
  median of 0.2 to 0.4 ms with each) and no refresh was missed, not in the first seconds either, when the map's sea
  is read. `off` is every pixel of the program before it, in both looks, the classic frames and classic smooth (three
  missions, three steps of each). Not measured: a phone, the Mac, a low flight in a steep turn.

  On the Android tablet (2026-12-30, HONOR Pad 9, 2560 x 1600, Medium, the hills `smooth`, 60 pictures a second at most; the
  outside view with the sea about half of the picture, 12:00, two runs of each in turned order): the GPU's median is
  7.65 ms with `off`, 10.43 to 10.48 with `soft` and 12.12 to 12.14 with `strong` (95 % of the pictures within 7.8, 11.0 and
  15.0 ms), so 2.8 and 4.5 ms for the sea where the notebook pays a tenth of that; every run held 60 with 0 to 2
  refreshes missed. On the iPad Pro (M4, no limit, `SHIP1` from outside, one or two runs of each) every setting held 120; its
  GPU's time is not measured.
