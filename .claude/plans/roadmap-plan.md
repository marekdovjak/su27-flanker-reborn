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
- **M5's steps written** (2026-12-20, below).
- **M5 steps 1–10 and 9b**: ✅ Done (2026-12-20); the sea past the map's edge too. The shades, the shadow, the settings file and
  the report key fixed (2026-12-21). **Step 11** ✅ Done (2026-12-21): 144 Hz held at the defaults 64, 8, 8; the about
  50 missed refreshes per 200 s left are Windows' presentation, accepted (`decisions.md`). **Step 12** ✅ Done
  (2026-12-21): `modern-es2-*` the same as GL 3.3 in every pixel (RX 6800); `render_modern`'s portable tests on Linux,
  the Mac, A and B in EKA2L1; the Mac's window by hand left for Marek or M7. Symbian A builds natively (`setup.md`).
- **M5 is done** (2026-12-21): its gate (the independence tests, `modern-agree-*`, classic `frame-*` at 0) and every
  part of the local check pass. Next: the small steps after M5, then M6.
- **A demo-track player on Symbian** ✅ Done (2026-12-21) (Marek, 2026-12-20, ahead of M8): A's and B's builds checked in EKA2L1 (the
  picture equal to the PC's) and B's on the E7 and the 808 (16.0 steps a second, `player.md`); open: EKA2L1's stall.
- **Small steps after M5** (Marek, 2026-12-21), each picture- or sound-only, beside other work (they touch neither
  the simulation nor the modern renderer's files):
  - **The engine's sound and the warnings** (`audio`, `platform`), ahead of the rest of M6f: the game's samples from
    `FS.LBB`, the engine's pitch by the engines' rpm and the warning sounds by the simulation's warnings, mixed as the
    original's mixer; the sound key's cycle. The original style as the original (11 kHz, 8 bits, the nearest sample);
    the modern one the same samples resampled smoothly. Tests: the mixer's output on samples the tests write (every
    platform), the independence tests with sound on. Weapons, explosions and the radio wait for M6c, M6d.
    **Done** 2026-12-21 (`audio.md`): both styles in the window on the desktop; the simulation got the warnings and the
    sound's requests (not in the trace, the gate unchanged). Symbian's output waits for M8.
  - **The outside views by mouse and touch** (`platform`, `scene`): in F2 a drag turns the camera round its object and
    the wheel (a pinch) brings it nearer or farther, smoothly, beside the numpad's steps; picture-only (the
    simulation reads only the cockpit's look angles). On in the modern style, a setting off by default in the
    original style; touch on the desktop through SDL now, on the phones with M7 and M8.
    **Done** 2026-12-21 (`scene.md`): the look over the original's camera in `scene`, the mouse's and fingers' events in
    `platform`, the `outside-*` settings and `--mouse` in `app`; the independence tests' `mouse` ways.
- **M6a's steps written** (2026-12-21, below).
- **M6a step 1** ✅ Done (2026-12-21): the references recorded with `ai.*`, `unit.*`, `trail.*`, `contacts.*`; each
  pair the same but `time.ms`, `SHOW_96` a reference, M2's four unchanged (`verification.md` "M6a's references").
  Open for the plan: `AIR6` and `AEROS_D` whole need M6c's navigation (steps 57, 772); `KVOTCHUR`'s wingman crashes (1,850).
- **M6a step 2 — the world's tables**: ✅ Done (2026-12-21). `data` reads the 30 ground unit types with their radar
  types, mount types, mounts and fire channels, and the aircraft types' AI numbers; every type of SCE 1.5. `data.md`.
- **M6a step 3 — ground objects and units placed**: ✅ Done (2026-12-21). Every class from its record in its map cell,
  wrecks, target marks, map hits, craters, the query; `SWEEP1`, `SHIP1`, `SHOW_96` the same at step 0, `GATTACK4`
  but its first search's draws. `sim.md`.
- **M6a step 4 — the sensors' search and the sides' contacts**: ✅ Done (2026-12-22). Search, line of sight, contacts,
  radar warning; `GATTACK4` to 243 (M6b); `SHIP1`/`SWEEP1` to 693/69 with their AI (step 6) left out. `sim.md`.
- **M6a step 5 — AI aircraft made and flying**: ✅ Done (2026-12-21). Made by the spawn with the flight's links, their
  step, both moves (128 Hz included), the route; `AIR6_ROUTE` to the trails (1,201), `AIR6` to 57 (its AI to 1,546); the
  routines agree with the original's (x86). `sim.md` "AI aircraft".
- **M6a step 6 — the route modes**: ✅ Done (2026-12-22). Take-off, landing, formation, wingmen let go, the destroyed dive,
  the flight's messages (the player's Home, End, Insert, Delete too); `KVOTCHUR_TURNS` whole, `KVOTCHUR` 1,857 (M6d),
  `AEROS_D` 772 (M6c), `SHOW_96` 4,993 (a draw not the AI's; its AI to 6,645, the relief's line of sight); x86 agree.
- **M6a step 7 — the AI in live flight**: ✅ Done (2026-12-22). An audit: every live branch of M6a's systems was built;
  the final, the landing, the player-led formation and a sensor made checked by x86. `sim.md`.
  Its two live references recorded (2026-12-22): `AIR6_LANDING` to 13,648 (the drag chute, M6d; whole with it noised),
  `SHIP1_LIVE` to 1,328 (M6b's targets). `verification.md` "M6a's live flights".
- **M6a step 8 — trails**: ✅ Done (2026-12-22). The trail object, its step and origin, its store; the T key's smoke;
  `AIR6_ROUTE` whole; x86 agree. Missiles' and engines' trails with M6c, M6d; drawn in step 9. `sim.md` "Trails".
  With step 4 merged `SHIP1` agrees to 694 and `SWEEP1` to 70, their AI aircraft included (M6c's first).
- **M6a step 9 — the picture of the world**: ✅ Done (2026-12-22). The AI's and the units' state words (x86 agree), the
  trails (classic exact: `frame-AIR6_ROUTE-outside` 950 → 0), the mission's ground units from the flight's cells in
  both renderers; `modern-agree-*` for the four live views; prediction stays (AI 0.03 m). `scene.md`, `render-*.md`.
- **M6a step 10 — everywhere, and the phones' budget**: ✅ Done (2026-12-22; the E7 and the Mac, off that night,
  2026-12-25). The 14 flights and 348 frames the same on MSVC, Linux, A and B in
  EKA2L1 and on the 808; `TB_VS_MB` whole, 808's own worst step < 5 ms (`verification.md` "Performance").
- **M6a is done** (2026-12-22): its gate holds on every platform run, but for three things: the E7 and the Mac (off the
  network that night), and `SHOW_96` whole, whose first difference at 4,993 is the player's radar: it moves to M6c's
  gate. Next: M6c.
- **M6c's steps written** (2026-12-22, below): with M6d's hits on the ground in its steps 6 and 7, so the attack demos
  go whole; the rest of M6d after it (`decisions.md` 2026-12-22).
- **M6c step 2 — the weapons' and the avionics' tables**: ✅ Done (2026-12-22). `data` reads the 68 weapon types whole,
  the motor tables, the layouts, the radar, the approach speeds, the crash's warhead; in `GameData`. `data.md`.
- **M6c step 4 — the fire control and its sensors**: built (2026-12-22), `SHOW_96` whole with step 7's box test; open: in `SHIP1` from 319
  (left out of its test), the ground radar's point waits for the radar screen's pictures. x86 the same. `avionics.md` "What verifies the fire control".
- **M6c step 5 — the weapons released and flying**: ✅ Done (2026-12-22). The attack demos and `PINPOINT_LIVE` whole,
  `SHIP1` to 821 (M6b), `CAS_1_LIVE` whole (one crater within 1 unit). `weapons.md`.
- **M6c step 6 — the effects and the decoys**: ✅ Done (2026-12-22). The effect object, the drag chutes, Q's decoys,
  Ctrl+W; `AIR6_LANDING` and `AIR6` whole, `SWEEP1` to 689 (M6b); x86 the same. `weapons.md` "Effects".
- **M6c step 7 — the hits on the ground**: ✅ Done (2026-12-22). The box test, the explosion, the damage,
  the destruction, the plume; called by step 5's weapons, the attack demos whole.
- **M6c step 8 — M6c in live flight**: ✅ Done (2026-12-22). An audit: every branch by the file's version was built, x86
  the same; the three live flights whole. `weapons.md` "Live flight's branches".
- **M6c step 9 — the picture of the weapons**: ✅ Done (2026-12-22). The HUD, the helmet's sight, the padlock; the bodies,
  plumes, F5 and F7, the sounds; the attack demos' frames whole but F3's and F6's (M6e). `scene.md`, `render-classic.md`.
- **M6b's steps written** (2026-12-22, below); its facts read, `ai.md`.
- **M6b steps 1 and 2 — the ground units' targets and fire**: ✅ Done (2026-12-22), x86 too: `GATTACK4` whole (243
  before); a combat unit's launchers, the reload, the cones by the original's own routines. `ai.md`.
- **M6b steps 4 to 6 — an AI aircraft's target and weapons, air combat, a missile evaded**: ✅ Done (2026-12-22):
  `SWEEP1`, `SWEEP1_LIVE`, `T_A2A`, `SHIP1`, `SHIP1_LIVE`, `SWEEP3` whole, `PGM_1` to 1,090; x86 the same. `ai.md`.
- **M6b step 7 — the attacks on the ground**: ✅ Done (2026-12-22): `PGM_1` whole, `OUCH` to 3,600 (the player's order,
  step 8), `S_LEAD_LIVE` all but its AWACS; x86 the same. `ai.md`.
- **M6b step 8 — the AWACS, the tail gunner, the orders, the radio**: ✅ Done (2026-12-22): `SWEEP4_LIVE`, `OUCH`,
  `S_LEAD_LIVE` whole, `T_DSHIP` to 7,155 (`fc.point*`, M6e; whole without them since 2026-12-23); x86 the same. `ai.md`.
- **M6e step 7 — the views F3, F4, F6 and F8**: ✅ Done (2026-12-22): `AIR6`'s, `CAS_1`'s and `GATTACK1`'s left-out
  frames the original's again; `GATTACK4` and `SHIP1_LIVE-ship` recorded, every camera exact (the units' aim: M6b step 10). `scene.md`.
- **M6b step 9 — M6b in live flight**: ✅ Done (2026-12-22). An audit: every branch by the file's version built and
  checked, x86 over the four versions (the drop bodies' scatter added); an air combat left without a target, where the
  original faults, ends. `ai.md` "By the file's version".
- **M6e step 8 — the map F10 and the clock F11**: ✅ Done (2026-12-22): both renderers, the pick, the fast time;
  `SHIP1_LIVE-map` exact, `SHIP1_LIVE-clock` but its digits (the original's fast time). `scene.md`.
- **M6b step 10 — the picture of it**: ✅ Done (2026-12-23): the units' antennae aimed, the turret, F9, the radio's
  boxes (no sounds in the original); `GATTACK4` 1,457 → 3, `SHIP1_LIVE-ship` 11,988 → 366, `S_LEAD_LIVE-outside` exact. `scene.md`.
- **M6e step 6 — the radar screen**: ✅ Done (2026-12-24): its facts read, the ground point only at the pictures that
  draw it (`SHIP1` whole, `T_DSHIP` 7,155 → 7,855), the frame and the map in both renderers, every item the original's
  (7,615 in ten flights; x86 for its map over 20,000 states); the cockpit views' `allow-final` 17,159 → 2, the modern
  overlay's shares measured anew. Its camera's picture of the world too: classic with the original's own terrain for
  that camera (x86 for its placement and a tile's transform, 2,400 states; `PINPOINT` 5,895 → 1,455, its vertices
  within a pixel), the modern renderer with its own ground, which shows more than the original's (Marek). `scene.md`,
  `render-modern.md`.
- **M6f's steps written** (2026-12-23, below); the joystick's and the OpenGL driver's facts read (`sim.md` "The
  joystick", `render-classic.md` "Classic smooth: the original's OpenGL driver").
- **M6f steps 1 to 3 — the joystick**: built (2026-12-23), checked without a device (units, x86 the same as the
  original's, a script's and a window's flight replayed); tried with Marek's stick the same day (`platform.md` "The joystick").
- **M6f step 4 — an axis turned round**: ✅ Done (2026-12-23): `joystick-invert`, none by default; the rest of the
  modern devices with the menu (M9). `app.md`.
- **M6f step 5 — classic smooth's primitives**: ✅ Done (2026-12-23): the scene's choices under the OpenGL driver and
  its look of each call, the original's on every random scene and call (x86); classic flat unchanged. `render-classic.md`.
- **M6f step 6 — its verification**: option (d) (Marek, 2026-12-23): done by step 5's x86 tests. `decisions.md`.
- **M6f step 7 — classic smooth drawn**: ✅ Done (2026-12-23): through the GL layer, F12's cycle of three, the map's
  polygons cut convex (x86 the same as the original's cut), the `smooth-*` tests on 23 flights. `render-classic.md`.
- **M6f step 8 — everywhere**: in part (2026-12-24): Linux (GCC, Clang) and Symbian A and B in EKA2L1 pass, the
  joystick's flight and every picture the same as Windows'; the Mac and the E7 2026-12-25; left: the 808. `verification.md`.
- **M6e step 11 — the original's mirrors**: ✅ Done (2026-12-24): the option (`su27.ini`, `mirrors`, `--mirrors`), the
  three in classic flat and smooth the original's (five recordings, x86 for the files and the copy), real ones in modern. `scene.md`.
- **M6g's survey and steps written** (2026-12-24, below): the 102 tracks without a reference recorded (twice at 8
  times, cut near 150 MB); 61 agree whole, 6 to their pair's own difference, 35 differ before (16 the player's record
  without a player, 10 the ground point of M6e); every mission flies 64,000 steps. `verification.md` "M6g's survey".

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

How the frames are compared (`verification.md` "Frames"): 8-bit frames index for index at chosen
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
   `frames.md` (new, its line in `docs-index.md`), `verification.md` "Frames", `data.md`, `build.md`.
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

What is there from M4: the frame snapshot after each simulation frame (`scene.md` "The frame snapshot": the step, the
time, the view's camera, the time of day, the palette with its fade and glare, every object's drawn pose with its id,
kind, flags and model state words); the 2D overlay list in the original's 640 x 480 coordinates (`scene.md` "The 2D
overlay"); the models, the picture's tables, the time of day's keys and the HUD's layout read (`models.md`); the map's
blocks whole (`map.md`); classic flat the same as the original and the same on every platform (`render-classic.md`);
a flight in the window paced as the original (at most 32 simulation frames a second), shown through the frame
presenter at every refresh (`app.md` "A flight in the window"); `render/gl` with only what the presenter needs
(`render-gl.md`); the independence tests `sim-T_FTOFF_PICTURES` and `app-window-keys` (`verification.md` "The
independence of the simulation"). `render_modern` is an empty target that may use `core`, `data`, `sim`, `scene` and
`render_gl`, not `render_classic` (`build.md` "The libraries and their rules").

What the modern picture is (`brief.md` points 2 and 8, `decisions.md` 2026-12-17 and 2026-12-20): 3D at the window's
resolution and refresh rate, any aspect, a z-buffer, antialiasing, positions at full precision (the simulation's
integers made relative to the camera before they become `float`); the cockpit's panel scaled to the window's height and
centred with the world on the sides, the HUD as vectors; the terrain, the objects and their models' detail drawn much
farther than the original's, with settings; smooth motion between the simulation's steps. Its input is the frame
snapshot and the overlay list, never the simulation; it writes nothing the simulation reads (the sun, the look angles,
the padlock's target stay the scene's, computed as the original's, `sim.md` "What the simulation reads from the
picture"), so no trace moves whatever it draws or how far. The GL it uses is OpenGL ES 2.0's feature set
(`render-gl.md`); anything above it (MSAA, anisotropic filtering, timer queries) is optional and the picture works
without it, so Symbian and the phones can follow (M8). The field of view: the original's vertical one kept (its corners
`±10,000` across and `±7,500` up at `0x43A8`, about 47 degrees from the top to the bottom and 60 across), the width
following the window's aspect (about 75 degrees across at 16:9), so the HUD and the panel scaled to the height still lie
on the world.

What smooth motion has to deal with (`architecture.md` "Time"): our live flights force the split to 0
(`decisions.md` 2026-12-19), so all eight 128 Hz steps run with each 1/16 s step and the whole state, the player's
included, moves once every 62.5 ms; the simulation's frames come at most 32 times a second and a display refreshes 60
to 240 times. Until M6 only the player (and the camera) move; the other objects' motion is taken from the original's
recorded traces (`SWEEP1`'s aircraft and ground unit) where it is measured.

How the modern picture is checked, having no reference of its own: (1) against classic flat, which is the original's:
drawn at 640 x 480 with the original's field of view, reach and flat shades, no antialiasing and no smoothing, at the
reference frames' steps, its RGB picture agrees with classic flat's in a share of the view's pixels that only rises
(`modern-agree-<flight>`, step 4), and the ground lies where the simulation's ground is (step 5); (2) its own parts
tested on data the tests write (meshes, levels of detail, parts' poses, the smoothing's math), on every platform; (3)
the independence tests (step 10); (4) the frame times at 144 Hz (step 11); (5) Marek's eyes, at the end of steps 5, 6,
8 and 9.

The steps (1 and 2 do not depend on each other and can go at once; 3 needs 2; 4 needs 2 and 3; 5 and 6 need 1 and 4
and can go at once; 7 needs 3 and 4 and can go beside 5 and 6; 8 needs 7 (the window's part also 5); 9 needs 4 and can
go beside 5 to 8, its HUD at the refresh rate after 7; 10 starts with 3 and closes after 7 and 9; 11 needs 5, 6, 7 and
9; 12 needs 5, 6 and 9. Steps 5, 6 and 9 are built with the recommended answer of `decisions.md` "Waiting for Marek"
2 to 5 as the default and the other as a setting, so none waits; step 8 ends with Marek's choice of smooth motion,
"Waiting for Marek" 1):

1. **The picture's shared data below both renderers** (`scene`, `render/classic`): what both renderers read moves out
   of `render/classic` into `scene`, unchanged: every object kind's model as the original's start loads it
   (`ObjectModels`), a colour word resolved into its ramp, brightness and lighting (`Shading`'s part that is not the
   x86 drawing), the scene's slots of a picture (`models.md` "The scene's slots"), a part's commands decoded into their
   operations and values (from the argument, a slot, a table or the drawing's random numbers; each renderer composes
   its own poses from them: the classic one in 16 bits as now, the modern one in `float`), the bands' and the styles'
   tables, the picture's map blocks (`TerrainBlocks`, each renderer with its own cache, apart from the simulation's).
   Checked: classic flat draws the same (`frame-*` with 0 allowed, the `fsimcode` tests, `tools/compare-pictures.sh`
   in every part of the local check). Docs: `scene.md`, `render-classic.md`, `build.md` "The libraries and their
   rules".
2. **The GL layer's growth** (`render/gl`, `platform`): what a 3D renderer needs of OpenGL ES 2.0: vertex and index
   buffers (16-bit indices: ES 2.0 has no 32-bit ones, so a mesh is cut into parts of at most 65,536 vertices),
   static and streamed; textures (RGBA, one channel, sub-images, clamp and repeat, nearest, linear and mipmaps);
   programs with uniforms (matrices, vectors, arrays); the depth test and its writing, the depth buffer's clearing,
   culling, polygon offset, blending, the scissor; framebuffers with a 16-bit depth renderbuffer (ES 2.0's) for
   pictures drawn off the window. The optional functions in a set of their own, looked for once and the feature off
   without them: a multisampled framebuffer and its resolve, anisotropic filtering, timer queries (GPU time), 32-bit
   indices (desktop). The function list generated from Khronos' registry once it is longer than a page (decided in the
   step, `render-gl.md` "The loader"). `platform`: the window's samples and depth bits asked for, the swap interval
   (vsync, adaptive, off), fullscreen on the desktop (borderless, Alt+Enter, which never reaches the game's keys:
   `sim.md` "The window's keys"), and a context of OpenGL ES 2.0 on request (`--gl es2`: the desktop driver's ES
   profile, or Mesa in WSL) for step 12. Tests: a hidden window draws triangles with depth, culling, blending and a
   texture into a framebuffer and reads them back, exact where a rule fixes the pixels (Windows; Linux through Mesa
   in WSL when it runs there). Docs: `render-gl.md`, `platform.md`, `build.md`.
3. **The display's rate and F12's cycle** (`app`, `render/modern`): the window's loop parts the simulation's frames
   (paced as the original, at most 32 a second, as now) from the display's refreshes (each vsync): each refresh draws
   the current mode from the latest snapshot and the wall clock's time since the latest step. Modern is the default,
   F12 cycles modern and classic flat (classic smooth joined in M6f step 7) at the next refresh; classic flat draws its 8-bit
   picture only while it is shown (the scene, the time of day and the views run at every simulation frame whatever
   is shown). Modern draws only the clear colour of the day's sky so far. `--renderer modern|classic` (the start),
   `--fullscreen`; `--display-clock <hz>` (tests and agents): the loop's clock goes on by a refresh of that rate per
   picture, without waiting, so a window flight at 60, 144 or 240 Hz runs fast and the same each time; `--frame-times
   <file>`: each refresh's time, the swap's interval, the renderer's CPU time (and GPU time where timer queries are),
   the simulation frame's time, whether a refresh was missed, the F12 switches. The settings (the renderer, the
   distances, antialiasing, the smoothing) in the program's own settings file in the user's folder, the command line
   above them (`platform.md` "The user's folder"; the original's `su27.ini` stays the original's). Checked:
   `app-window-f12`: `T_FREEF.MIS` with a key script, F12 pressed at several pictures (`--press`), the same trace as
   headless; a `--frame-times` file written and read back by a test. Docs: `app.md`, `architecture.md` "Time",
   `verification.md` "The independence of the simulation".
4. **The modern camera, the sky and the comparison with classic flat** (`render/modern`, `app`, `tools/`): the
   camera from the view's camera (`scene`'s `ViewCamera`: pose, rectangle, corners), the window's aspect as above, a
   field of view setting (the original's vertical by default), its position as the simulation's integers and every
   other position made relative to it in 64 bits before `float`; the depth's range split where one 24-bit (or 16-bit)
   buffer cannot hold a near cockpit and a far horizon (the far part drawn first, the depth cleared, then the near);
   the sky's and the ground's bands as a backdrop by each pixel's elevation above the dipped horizon, in the bands'
   colours from the frame's palette (a gradient between bands, as the original's OpenGL driver draws them, or the
   bands as they are, by the look of step 5); the sun's picture where the camera's flags show it and the glare as the
   palette already carries it. `reborn --mission ... --pictures <folder> --picture-steps <manifest> --renderer modern
   --size 640x480` (a hidden window) writes RGB pictures; `frame-diff` learns RGB pictures: the share of the view's
   pixels whose colours agree, and a picture of the rest; `modern-agree-<flight>` draws the six reference flights'
   steps in both renderers and compares them, passing while the share is not below `tests/modern/<flight>.txt`'s
   (raised as steps land, never lowered); here the sky and the horizon (every pixel above the classic ground the same
   colour band: the horizon within a pixel). Docs: `render-modern.md` (new, its line in `docs-index.md`), `frames.md`,
   `verification.md`, `build.md`.
5. **The ground** (`render/modern`, `scene`): the map's tiles as GPU meshes built once a block and kept in a cache of
   their own (the blocks read ahead around the camera, built a little each refresh, so no refresh waits for one):
   the polygons by their styles, coplanar layers kept in the order of their styles' depth (the original's painter's
   order on flat ground: drawn in that order with polygon offset, never fighting in the z-buffer), the meshes (their
   faces chosen by the modern's own distance rule from the near, far and low sets, so no mesh disappears in the
   distance), the points, the ground's dots near the camera; the colours from the styles and the frame's palette, the
   meshes shaded by their height as the original's OpenGL driver does and lit by the sun through normals made from
   the meshes (their shape unchanged); a pattern as the mix of its two colours (the look decided 2026-12-20, `decisions.md`);
   haze towards the horizon's colour by the distance, so the ground's end is never an edge. **Farther** (Marek,
   2026-12-20): the tiles drawn to a distance multiplier of the original's reach (a setting; 1 is the original's;
   the default high on the desktop, `decisions.md` 2026-12-20), the outer rings of regions included. The drawn ground
   stays where the simulation's is: an aircraft on the runway neither floats nor sinks. Checked: blocks written by the
   tests give the meshes, layers and counts expected (every platform); the drawn surface's height under the points the
   references' player flew over equals `sim`'s `Ground` there, within a few cm (`map.md` "The ground's heights");
   `modern-agree-*` raised by the ground (at the original's reach and with the original's look: flat, its layers
   painted the same); no refresh missed by the blocks' building over `T_FREEF_TURNS` at 144 Hz with the farthest
   default (`--frame-times`). Marek looks at `T_FTOFF.MIS` and `T_FREEF.MIS` flown in the window. Docs:
   `render-modern.md`, `map.md`, `scene.md`.
6. **The models and the objects** (`render/modern`, `scene`): each model (its nested ones too) built once into GPU
   meshes: its levels of detail as ranges of faces, the polygons cut into triangles (concave ones too; up to 128
   corners), the front and the back colour chosen by the side of the face's normal the eye is on, the smooth faces
   with their corners' normals (Gouraud, as the original's OpenGL driver), the patterned faces (markings) as decals
   over their face, the lines thin, the light points at night bright points with a size of at least a pixel; the
   faces of every side drawn with the z-buffer (the sides only order the original's painting); the parts as a tree
   whose poses come each picture from the commands decoded by step 1 with the object's state words (the gear, flaps,
   surfaces, the turning and blinking slots at the picture's moment), the mirrored halves; the shading from the time
   of day's sun and ambient into the colour ramps of the frame's palette (continuous between a ramp's shades, or the
   original's steps: decided 2026-12-20); the shadow flattened along the sun by day as the original's, translucent, on the
   ground under it; the cells' objects at their places. **Farther and finer** (Marek, 2026-12-20): an object's draw
   distance the kind's times a multiplier (a setting, high by default on the desktop; 1 the original's); its level
   of detail chosen by its size on the screen at the window's resolution and field of view times a multiplier (at
   640 x 480, the original's field of view and 1, the original's choice); the cells' objects of every detail level
   kept unless the player asks fewer (the original's object detail of `su27.ini` a setting, not the default); an
   object too small for its model drawn as a mark (decided 2026-12-20). Checked: models written by the tests give the
   meshes, the levels, the parts' poses (the pivots where classic's 16-bit transforms put them, within their rounding)
   (every platform); every model of `SHPLIB.LBB` builds (with the game); the level chosen at the original's settings
   equals classic's at every reference frame; `modern-agree-*` raised by the objects, both views (the player's Su-27
   in F2, the airfield's buildings in `T_FTOFF_CLIMB`). Marek looks at the outside view of a flight. Docs:
   `render-modern.md`, `models.md`, `scene.md`.
7. **Smooth motion, both ways** (`scene`, `render/modern`): the snapshot gains the camera relative to its subject
   (F1: the eye and the look turned in the subject's axes; F2: the offset in the world's) and the latest step's time;
   the renderer keeps the snapshots of the two latest steps and pairs the objects by id. **Interpolation**: every
   object and the camera drawn between the two latest steps, one step (62.5 ms) behind, positions by their speeds
   (Hermite) and orientations as quaternions; the player along its eight 128 Hz poses of the step if the
   measurement (8) asks for them (then `sim` hands them to the snapshot as a record only: the `sim-*` tests run).
   **Prediction**: every object and the camera moved ahead from the latest step by its speed and its turn (from the
   last two steps), at most a step, and eased into the next step over a few refreshes when it comes. **Off**: the
   latest step, as the classic modes. An object new or gone, a view changed, a jump of the clock (the empty world's)
   draw the latest state at once. The camera composed each refresh from its subject's smoothed pose; the scene's
   turning and blinking slots and the time of day by the picture's moment. `--smooth off|interpolate|predict` and the
   settings. Checked: the math on poses the tests give (exact at the steps' times, a constant motion predicted
   exactly, a turn within a bound, the easing's jump bounded) on every platform; the same trace with each way
   (`app-window-smooth-*`). Docs: `render-modern.md`, `scene.md`, `architecture.md` "Time".
8. **Smooth motion measured, and Marek's choice** (`app`, `tools/`): with `--display-clock` at 60, 144 and 240 Hz, per
   refresh, under each way: how far behind the newest state the picture is (ms); the jump when a step comes
   (prediction's correction, in metres, degrees and pixels at the window's size); how even the motion is on the screen
   (the spread of the camera's turn and of the horizon's move from one refresh to the next); the latency from a key to
   the first picture that shows its effect; and between two objects (the player and another) the error of their distance
   on the screen against the truth (formation and gunsight), from the original's `SWEEP1` trace (its moving objects) and
   the live references' 128 Hz poses (the truth between steps). The numbers in `verification.md` "Performance"; then
   Marek flies `T_FREEF.MIS` at 144 Hz with each way and decides; `decisions.md` records it (decided 2026-12-20: prediction) and the
   default follows. The other objects' part measured again when they move (M6a, M6b). Docs: `verification.md`,
   `decisions.md`, `architecture.md` "Time".
9. **The cockpit and the HUD in 16:9** (`scene`, `render/modern`): the overlay list drawn at the window's resolution:
   the 640 x 480 coordinates scaled to the window's height and centred (`decisions.md` 2026-12-17), the world on both
   sides; the cockpit's picture through the frame's palette as a texture, scaled cleanly (its edges smoothed, decided 2026-12-20); the HUD's
   lines, polygons and symbols as antialiased vectors at sub-pixel places, its texts and glyphs as outlines traced from the original's (decided 2026-12-20)
   (outlines traced from the original's own glyphs by default), its clip; the HUD's parts that lie on the world (the
   pitch line, the aircraft symbol by the bank, the heading tape, the waypoint's circle) made at each refresh from the
   smoothed attitude (step 7; the scene's HUD given those inputs, the numbers per simulation frame as now), so they
   never slide against the horizon; the outside views' status line across the window's width. Checked: the overlay
   drawn at 640 x 480 agrees with classic's overlay pixels in a share (`modern-agree-*`'s cockpit part); every glyph
   of the five fonts and the HUD's symbols traced, each outline within a pixel of its bitmap (every platform); the
   pitch line at 0 on the drawn horizon within a pixel at 4:3, 16:9 and 21:9 (computed). Marek looks at F1 in 16:9.
   Docs: `render-modern.md`, `scene.md`, `pictures.md`.
9b. **The cockpit's sides in a wide window** (`scene`, `render/modern`; Marek, 2026-12-20): the cockpit is five
   pictures side by side (in front, left and right of it, two below at the far ends), of which the original shows the
   640 pixels the pilot's pan selects; in a window wider than 4:3 the neighbouring pictures (and their instruments)
   fill the sides beside the panel, placed where the pan would bring them, in the cockpit's light, smoothed as the
   panel, moving with the pan. Checked: at 4:3 the picture unchanged (`modern-agree-*`'s overlay ratchets); at 16:9
   and 21:9 the sides continue the panel without a seam (computed); PNGs for Marek. Docs: `render-modern.md`,
   `scene.md`.
10. **The independence tests, permanent** (`tests/`, `app`): one recorded flight replayed through every way of
    drawing gives the same trace: headless; the window in classic flat; in modern with each smooth way; F12 pressed
    during the flight; `--display-clock` at 60, 144 and 240 Hz; irregular refreshes (a seed); windows of 640 x 480,
    1280 x 720 and 2560 x 1080; the distances' and the details' multipliers at 1 and at their highest; sound off
    (sound joins in M6f). `app-window-independence-*` in `ctest` and `tools/check.sh` (Windows; Linux through Mesa
    in WSL when it runs there); from here M5's gate (`verification.md` "The gate by stage"). Docs: `verification.md`,
    `build.md`.
11. **144 Hz and F12 without a hitch** (`app`, `render/modern`): `T_FREEF.MIS` and `T_FTOFF.MIS` flown in the window at
    144 Hz with vsync on this PC (fullscreen at the display's resolution, MSAA 4x, the default distances and details),
    the `--frame-times` read: after the flight's first second no refresh missed, the renderer's CPU and GPU time per
    refresh, the slowest, what the blocks' building costs; F12 switched twenty times during the flight with no refresh
    of the switch missed; the same at 60 Hz and with the multipliers at their highest. What does not fit is made to fit
    (the blocks' building spread, buffers kept, the draw calls batched), the defaults set by the measurement. The
    numbers in `verification.md` "Performance". Docs: `verification.md`, `render-modern.md`.
12. **OpenGL ES 2.0 and the other desktops** (`render/modern`, `platform`, `tools/check.sh`): the modern renderer in an
    OpenGL ES 2.0 context (`--gl es2`: the desktop driver's ES profile or Mesa in WSL) draws the reference steps the
    same as in GL 3.3 core within a small share of pixels (`modern-es2-*`), so the feature set is kept; Linux (GCC,
    Clang) and the Mac build `render_modern`'s portable code and run its tests, and Symbian B and A in EKA2L1 its
    tests on data the tests write (the meshes' building, the smoothing's math): the local check green in every part;
    the Mac's window once by hand when Marek is at it (GL 4.1 core), else in M7. Docs: `build.md`, `render-gl.md`,
    `verification.md` "Determinism across builds".

Found by Marek in the window (2026-12-20), to fix before M5 closes: in `T_FTOFF.MIS` (the take-off training) the
Su-27's camouflage shows grey where the original shows white in the modern picture (the colour words' ramp and
brightness in the smooth look against classic flat's palette index). Classic flat draws it white with a lit gradient on top (Marek's
screenshots). And the aircraft's shadow: its overlapping triangles darken the ground more than once (patches darker
than the rest); the shadow must darken each pixel once, evenly, as classic's even pattern (e.g. the shadow's faces
written to depth and drawn with a strict depth test, or a stencil).
Tests that catch both: the objects' shades in the smooth look within classic's ramp at the same frame (the
brightest faces reach the ramp's top), and a shadow drawn alone darkens every pixel it covers by the same amount.
The settings file pins old defaults: `reborn.ini` is written with every value on its first run, so a default changed
later (smooth `off` → `predict`) never reaches a player who ran before (Marek's file kept `smooth = off`): write the
defaults as comments and only the player's own choices as values.
For Marek's reports from the window: one key (PrtScn, as E5's screenshot) saves the modern picture, classic flat's of
the same moment and the frame's file with its inputs, so a report replays exactly (`frame-replay`, `--pictures`).
The modern picture also goes to the clipboard at once (Marek, 2026-12-20), and the files into the user's folder
(`Screenshots\`), the log naming them.

Each step updates the docs of what it builds (`render-modern.md` from step 4, its Key Files and its traps); each new
portable test also runs on Symbian (`build.md` "The tests"); a change in `scene` or `render/classic` runs the `frame-*`
tests, a change in `sim` the `sim-*` tests, a change in `render/modern` or `app` the `modern-agree-*` and the
independence tests, before it lands.

Done when `reborn --game <folder> --mission T_FREEF.MIS` (and `T_FTOFF.MIS`) starts in the modern picture: 3D at the
window's resolution in any aspect (checked at 4:3, 16:9 and 21:9, windowed and fullscreen) with a z-buffer and
antialiasing; the sky, the sun, the ground to the longer distance with haze and the objects farther and finer than the
original's (with their settings, 1 giving the original's reach and choice); F1 with the panel scaled to the height and
centred, the world on the sides and the HUD as vectors lying on the world; F2 with its status line; F12 cycles modern
and classic flat at the next refresh without a missed refresh; flown at 144 Hz on this PC no refresh is missed after
the first second (`--frame-times`, the numbers in `verification.md`); both ways of smooth motion are built and measured
and Marek's choice is in `decisions.md` and the default; the independence tests pass in the local check and stay (M5's
gate); `modern-agree-*` passes at its final shares with classic flat's `frame-*` still at 0 allowed; the modern
renderer draws in an OpenGL ES 2.0 context too; and every part of the local check (Linux, the Mac, Symbian A and B) is
green.

### M5 extras: optional, after the core

Common remaster features and other ideas, each picture-only (no trace moves; the ground's drawn shape stays the
simulation's, so finer ground only in its look, never its height), from the original's data only (anything new made by
this program's own code: generated, not drawn by hand or taken from elsewhere), on the ES 2.0 base with any extra
optional per platform. Value for the player, cost of the work, risk; Marek chooses which and in what order
(`decisions.md` 2026-12-20): first E4, E6, E5; the others later.

| # | What | Value | Cost | Risk |
|---|---|---|---|---|
| E1 | **The relief lit by the sun**: the meshes' normals smoothed over the tiles' edges, lit by the time of day's sun and ambient (dawn's long light on the hills), the shape unchanged | high: the hills read at once | low | low |
| E2 | **Lights at night**: the light points, the runways' and the objects' lamps as glowing points that keep their size far away; stars in a night sky (generated) | high at dusk and night | low | low: too bright, a setting |
| E3 | **Water**: the sea's styles drawn with the sun's glint and the sky's colour by the angle (Fresnel), small waves from generated normals | high: much of the map is sea | medium | low: which styles are sea is checked in the data |
| E4 | **Frame pacing for 144+ Hz and VRR** (G-Sync, FreeSync): each picture drawn for the moment it will be shown, a frame cap, the smoothing timed by the presentation | high on such displays | low to medium | low |
| E5 | **A render scale and a fixed resolution**: drawn at a share of the window's pixels (weak GPUs, 4K) or at a fixed size scaled by whole factors with square pixels and bars; screenshots at full or larger resolution (a key, PNG) | medium | low | low |
| E6 | **No popping**: the models' levels and the ground's tiles faded in over a few refreshes (dithered, ES 2.0) instead of switching | medium | medium | low |
| E7 | **Smooth outside cameras**: F2's turn and distance eased between the numpad's steps; later the fly-by and the other views (M6e) | medium | low | low: the views' angles the simulation reads stay the original's |
| E8 | **Free look** by the mouse and head tracking: a picture-only turn on top of the original's pan (the look angles the fire control reads stay the original's; a free look the simulation sees would be an option recorded in a track's head, `.claude/rules/core-code.md`). Later (Marek, 2026-12-26, asked for under the video). OpenTrack first: its UDP output (six little-endian doubles: x, y, z in cm, yaw, pitch, roll in degrees), tested by a script's head and by its webcam tracker. TrackIR itself open: no device here, its SDK seems to need an agreement with its maker, and OpenTrack does not list its camera as an input | high for sim players | medium | medium: the panel is a flat picture, so it moves as a whole |
| E9 | **Detail textures of the ground** by its style (fields, forest, town, runway), generated, with anisotropic filtering where the platform has it; normals for the look only | high low down | medium to high | medium: can clash with the original's flat look |
| E10 | **Lighting per pixel** on the models (the sun's glint on the canopy and the metal) beside Gouraud | medium | low to medium | low; fill rate on the phones |
| E11 | **The shadows on the ground's shape**: the flat shadows laid on the meshes (as decals); later real shadows (shadow maps: depth textures are an ES 2.0 extension) with self-shadowing | medium near the ground | medium; high for shadow maps | medium |
| E12 | **The sun's bloom and a halo**, the horizon's glow at dawn and dusk over the bands' colours | medium | low to medium | low: overdone easily |
| E13 | **Brightness, gamma** and the shading in linear light; palette editions (other colour sets of the game's 236 colours, the player's own) | low to medium | low | low |
| E14 | **Ultra-wide and several monitors**: the field of view by setting (30 to 150 degrees), three screens each with its own projection | low (few have them) | medium | low |
| E15 | **The HUD in the outside views** (a setting), the cockpit's panel hidden (the HUD alone) | low to medium | low | low |
| E16 | **Rear-view mirrors** in the cockpit: a second picture backwards in the mirrors' places (the original's own: M6e step 11) | low to medium | medium | low |
| E17 | **Smoke, trails, contrails, the afterburner, explosions** as soft particles; the cloud layer as soft clouds; their draw distance by the multiplier | high | medium to high | needs their simulation: with M6a, M6c, M6d |
| E18 | **VR** (OpenXR): stereo, the head tracked; the original's cockpit is a flat picture, so only outside views or a floating panel | high for a few | high | high: later, a milestone of its own |

For later milestones (common remaster features, noted where they belong): debris on hits falling to the ground
(picture only) with M6d; the joystick's axes and buttons assigned and calibrated with M6f; a camera to look at a crash
site with M6d, and a "recover" after a crash or ejection only as an option recorded in a track's head (it changes the
flight) with M9; replays of our own flights with M6g (`verification.md` "Record and replay").

## M6: the whole flight, in parts

Each part ends when no reference flight's first difference lies in its systems (`tools/trace-diff` names the object
and the field) and the frames compare wherever it draws; its flights join the gate.

- M6a: the world: the objects, the mission's events, the ground units and ships placed, the AI aircraft flying
  their routes (below; the original's ground units and ships never move).
- M6b: AI: aircraft, air defence, their decisions.
- M6c: avionics and weapons: radar, EOS, fire control, missiles, guns, bombs.
- M6d: hits, damage, crashes, the end of the flight, the debriefing byte for byte.
- M6e: the cockpit and its instruments, the views F3..F11, the map; whole frames compared (below).
- M6f: sound (the engine's and the warnings' earlier, after M5), joystick, classic smooth (below).
- M6h (to be judged first, Marek 2026-12-20: whether it is done at all): the world's rate, the player and the world at
  128+128 or 256+256 steps a second, every quantity a step scaled to the step's length (`sim.md` "The rates"), the
  original's 128+16 the default, a gate of its own (no recordings of the original at those rates).
  Also a key that switches the simulation's style during a flight (Marek, 2026-12-20): at a step's boundary, the
  state kept and every quantity a step rescaled to the new step's length; the moment and the new rates written
  into the flight's own track so a replay switches at the same step (such a track no longer plays in the original).
- M6g: every set of reference flights the same (the demos, the New missions tracks, the live flights) and every
  mission of the game flies; record and replay of our own flights. Its steps below (2026-12-24).

The order (Marek, 2026-12-21, `decisions.md`): M6a, then M6c and M6d on the demos where the player attacks still targets alone
(`CAS_*`, `GATTACK1..3`, `PINPOINT`: weapons and hits without AI), then M6b on the demos with AI (`SWEEP*`, `SHIP*`),
then M6e, M6f, M6g; M6h judged after. Since 2026-12-22 M6e's step 7 (F3, F4, F6, F8) goes before the rest of M6b (Marek).

**Before that step 7: the x86 `unit` test in parts** (Marek). **Done** (2026-12-22): six `ctest` tests at the same time,
the whole x86 `ctest` in 3.4 minutes, the unit cases alone took over 10 one after another (`build.md`).

### M6a: the world, its objects and events, the AI aircraft flying their routes

What is there from M5: the object list with its ids, buckets, still objects and messages, the events by their time,
the clock and the step of both modes (`sim.md`); a mission loaded with its head, the flight groups as events (the
player's aircraft made and placed, an AI aircraft only counted), the failures, the weather; the unit records, the
target marks, the map's hits and craters read by `data` (`mission.md`) but not loaded; the object kinds (`data.md`),
the aircraft types' kind, flags, height and stations, the airfields and the runway's claim (`sim.md` "The
airfields"); the ground's and a region's coarse height, the cells' objects read (`map.md`); the trace's object fields
for every object (`trace.md`); the drawn poses and the snapshot with every object's pose, the player's state words
(`scene.md`), both renderers drawing any object of the snapshot by its kind's model. Of the references only `SWEEP1`
has other objects (8 still objects behind ids 2..9, an early-warning radar with id 10 from step 0, an enemy Su-27 with
id 11 from step 1 that takes off and fights, then missiles, trails, explosions): its first difference is the radar at
step 0 (`verification.md` "The simulation's gate"); no reference has an object of the mission move in the frames.

What M6a needs from the original (**read** 2026-12-21; the facts in `sim.md`'s planned sections "Ground objects and
units", "The sides' contacts", "The mission's targets, hits and craters", "AI aircraft", "Trails"):

- **The ground units and ships never move.** A unit record makes, as it is read, a ground object of its kind (type
  `0xFF`: a still object in its map cell), a wreck (destroyed before the mission), or a ground unit of one of 30 types
  in `FSIM.LBB` by its class: a combat unit (the guns, the SAM vehicles and every ship), a launcher, a launcher with a
  radar, a search, track or search-and-track radar, an early-warning radar, with a SAM site over some. Every one takes
  an id in the file's order, the still ones too; a unit by chance and its skill draw random numbers, and a sensor's
  first search a random delay (not in `FM10`). Their step is their sensor's search and their fire (M6b). What moves is
  the aircraft, the weapons, the effects and the trails.
- **The AI aircraft**: made by their group's spawn (in the air, on a runway, a task-4 group only when its side's
  contacts hold an enemy near its point), flown by a flight model of their own (the speed held between limits by the
  indicated speed, the pitch limit by the corner speed, the rates eased halfway to the wanted ones, the older move
  once a step, the 128 Hz move eight times) and by 13 modes, of which the route, the take-off, the landing, the
  formation on a leader and the wingmen let go are M6a's; their route's waypoint kinds pick the mode; the terrain
  ahead, the fuel.
- **The world's bookkeeping**: the sides' contacts (a table per side its radars report into, refreshed by an event
  every `0xA8` steps); the target marks (3 steps after the load the nearest ground object made the mission's target);
  the map's hits and craters applied at the load; a cell's object made a ground object when a query finds it; the
  trails (the T key's smoke, and those that follow missiles and burning engines) as objects.

**The boundary with M6b**: M6a has an AI aircraft's flight (its flight model, its moves, the route modes, the
formation's keeping of its place, the terrain, the fuel, the flight's links) and a ground unit's existence and its
sensor's search (what it sees, reported to its side's contacts and to the aircraft it sees); M6b what each does with
what it sees: the target's choice, the combat modes (air combat, attack, rockets, missile defence, the AWACS), the
formation's engaging, the attack orders and the radio, a unit's targets, fire channels and launches (the flight's
route orders, rejoin and close formation, and their keys, came with M6a step 6, whose formation answers them). An AI aircraft whose
task patrols (CAP, sweep, escort) flies air combat at a turning point: M6b. The weapons they fire are M6c's, a hit
M6d's. A track's first difference in M6b's systems is an AI aircraft's or a unit's first target.

**The reference flights** (`verification.md` "M6a's references", planned): the existing four stay whole (`AIR1`, the
two live flights) and `SWEEP1` moves on to its first difference past M6a's systems (its enemy's first target, or step
70, the player's navigation, M6c); M4's frames stay at 0. New recordings, each twice, by the developer's harness
(`verification.md` "Recording a reference"), with the AI's and the units' fields (`trace.md`, planned):

| Flight | File | Mode | Steps | What it checks |
|---|---|---|---|---|
| `AIR6` | `AIR6.TRK` | `FM10` | 7,789 | an AI Su-27 of the player's side flying its route to a landing beside the player |
| `KVOTCHUR` | `KVOTCHUR.TRK` | `FM10` | 9,766 | the player leading three AI wingmen in formation, a landing; a wingman flies into the ground at step 1,850 (the destroyed mode, M6d's) |
| `AEROS_D` | `AEROS_D.TRK` | `FM10` | 5,233 | the player's aerobatics with a wingman in formation |
| `SHOW_96` | `New missions/MISSIONS/FLYING/SHOW_96.TRK` | `FM10` | 13,535 | an airshow: a four-ship taking off far away, a solo AI, 42 still objects of three sides, a friendly Shilka; a reference only if its two runs agree |
| `SHIP1`, `GATTACK4` | `SHIP1.TRK`, `GATTACK4.TRK` | `FM10` | 3,624 and 515, to their first M6b..d difference | ships, an early-warning radar and still objects; an S-300 site over its launchers and radars: every class placed |
| `AIR6_ROUTE` | `AIR6.MIS` flown live | `FM15` | 3,200 | `T_FTOFF_CLIMB`'s take-off script from its runway, T twice (the smoke on and off), the AI Su-27 flying its route at 128 Hz |
| `KVOTCHUR_TURNS` | `KVOTCHUR.TRK` flown live as a mission | `FM15` | 3,200 | `T_FREEF_TURNS`'s script: three wingmen holding formation through the turns |

The tracks at 8 times the speed, the live flights at the normal speed with the seed 1234 and the split 0; `SWEEP1`
again with the new fields; the frames (every 80th step, the views flown and F2) of `AIR6`, `AIR6_ROUTE` and
`KVOTCHUR_TURNS` at the normal speed. A track whose player reaches the navigation's modes (M6c) first is compared up
to there; the live flights avoid them.

The steps (1 and 2 do not depend on each other and can go at once; 3 and 5 need 2 and can go at once; 4 needs 3; 6
needs 5 (its task-4 spawn also 4); 7 needs 6 and 1's live flights; 8 can go beside 3 to 6; 9 needs 3, 5, 8 and 1's
frames; 10 needs 6, 7 and 9):

1. **The references for M6a recorded** (Marek or the orchestrator, the harness): the recorder writes the AI's and the
   units' fields; the flights of the table twice each. Checked: each pair under `trace-diff` and `frame-diff`, the
   four M2 references unchanged in their old fields. Docs: `verification.md`, `trace.md`.
2. **The world's tables** (`data`): the ground unit types, their radar types, weapon mounts and fire channels; the
   aircraft types' AI fields (speeds, rates, climb). Tests: PE files the tests write; every type of SCE 1.5 read. Docs:
   `data.md`.
3. **Ground objects and units placed** (`sim`): every class made from its record (ids, flags, health, side, its map
   cell and height, random draws), wrecks, still objects, the map's hits and craters, the target marks, a cell's object
   found by a query. Checked: `SWEEP1`, `SHIP1`, `GATTACK4` at step 0; the original's routines (x86). Docs: `sim.md`.
4. **The sensors' search and the sides' contacts** (`sim`): a unit's sensor (its delay, antenna, range, the line of
   sight), the early-warning radar's step, the contacts' table and its event, the radar's message to an aircraft it
   sees. Checked: `SWEEP1` and `SHIP1` up to a unit's first target; the routines (x86). Docs: `sim.md`.
5. **AI aircraft made and flying** (`sim`): the spawn's AI part (in the air, the take-off's place, the flight's links),
   the AI's flight model, its two moves, its drawn pose. Checked: `AIR6` to its first waypoint; the routines over random
   states (x86). Docs: `sim.md`, `flight-model.md` (its boundary).
6. **The route modes** (`sim`): route, take-off, landing to the end of its flight, formation, wingmen let go, the
   waypoints' kinds, the terrain ahead, the fuel. Checked: `SHOW_96` whole; `AIR6`, `AEROS_D`, `KVOTCHUR` up to their first M6c or M6d difference (the player's navigation at steps 57 and 772, a wingman's crash at 1,850). Docs:
   `sim.md`.
7. **The AI in live flight** (`sim`): the 128 Hz move and the branches that check `FM15`. Checked: `AIR6_ROUTE` and
   `KVOTCHUR_TURNS` whole. Docs: `sim.md`.
8. **Trails** (`sim`): the trail object (its points, its end), the T key's two smoke trails. Checked: `AIR6_ROUTE`'s
   T; the routine (x86). Docs: `sim.md`.
9. **The picture of the world** (`scene`, `render/classic`, `render/modern`): the AI aircraft's and the units' state
   words, the trails drawn; the new frames (`frame-*` at 0), `modern-agree-*` for them; the smooth motion measured
   again on the AI (`tools/smooth-measure`). Docs: `scene.md`, `render-classic.md`, `render-modern.md`,
   `verification.md`.
10. **Everywhere, and the phones' budget**: the new `sim-*` and `frame-*` on Windows, Linux, the Mac, Symbian A and B
    (EKA2L1, the E7, the 808); the worst step against the budget, also of the largest mission flown (`New missions`'
    `TB_VS_MB` tracks: 736 units). Docs: `verification.md`, `build.md`.

Each step updates the docs of what it builds; a change in `sim` runs the `sim-*` tests, a change in `scene` or the
renderers the `frame-*`, `modern-agree-*` and independence tests, before it lands.

Done when `SHOW_96`, `AIR6_ROUTE` and `KVOTCHUR_TURNS` give their references' state at every step and field, the AI's
and the units' fields included (`trace-diff` exit 0, no noise); `AIR6`, `AEROS_D`, `KVOTCHUR`, `SWEEP1`, `SHIP1` and
`GATTACK4` agree up to a first difference that `trace-diff` names in M6b's, M6c's or M6d's systems (the object and the field, the cause in `verification.md`'s table, the step in `tests/tracks/`); `AIR1`
and the live flights stay whole; the frames of the new flights have the original's 3D world pixel for pixel in both
views (`frame-*` at 0) and `modern-agree-*` holds for them; every track of the game plays to its end or to such a
first cause (none left empty by a missing AI aircraft); the same on every platform; the worst step on the E7 fits the
budget (M6a's gate).

### M6b: the computer's opponents: what the units and the AI aircraft decide

What is there: the ground units placed with their channels and mounts, their sensors' searches and the sides' contacts,
the draw a contact gets (M6a); the AI aircraft flying their route modes, the pursuit's manoeuvres, the messages of a
flight, its stations and its decoys' countdown (M6a, M6c); every weapon's object with its launch from a unit's mount or
an aircraft's station (`GuidedBody::make`, `Shell::makeAimed`, `gunLead`: M6c); the hits, the crash, the ejection (M6d);
the references' fields `ai.*`, `unit.channel.*`, `unit.mount.*`.

What M6b needs from the original (**read** 2026-12-22; the facts in `ai.md`, planned):

- **The ground units**: the fire channels' targets (slots), the contact offered to a channel, the track and its messages,
  the mount or launcher chosen, the missile's launch zone and the gun's burst, the reload, a SAM site's hand-over between
  radars and launchers.
- **The AI aircraft**: the radar modes, the search for a target and the answer to an attacker, the lock, the missile, the
  gun; the modes 3 (air combat), 5 and 6 (attacks), 7 (rockets), 8 (anti-radar), 9 (AWACS), 12 (missile defence); the
  pursuit's load and its ground branch; the target handed through a flight; the threat, evasion and decoys; the claims
  of ground targets; the tail gunner.
- **The player's side of it**: the attack orders ([ and ]), the radio's calls, the F9 view's next target.

**The boundary**: `ai.md` owns when and at what; the weapons once fired are `weapons.md`'s, the hits M6d's, the radar
screen and `fc.point*` M6e's (`SHIP1` from 319 leaves them out until then). The drawing of the state words is here (step
10), a weapon's own picture and sound M6c step 9's. Nothing here waits for a part not built.

**The reference flights** (`verification.md` "M6b's references", recorded in step 3). Existing ones first: `GATTACK4` (a
SAM site at the player, whole at 515), `SWEEP1` (one AI's air combat), `SHIP1` and `SHIP1_LIVE` (two pairs, the orders
`0xE` and `0xF`, a ship's gun and missile), `T_A2A` (three AI destroyed, `FM11`), `SHOW_96`. The new ones:

| Flight | Mode | What it is for |
|---|---|---|
| `ROCKETS`, `ROCKETS_LIVE` | `FM11`, `FM15` | a gun unit alone against the player: no AI |
| `T_S300` | `FM10` | a SAM site for a whole track: no AI |
| `SWEEP3` | `FM10` | two pairs of fighters: targets shared in a flight, decoys |
| `SWEEP1_LIVE` | `FM15` | one fighter's air combat in a live file |
| `SWEEP4_LIVE` | `FM15` | four against four: the attack orders, targets shared, the missile defence (12), an AWACS (9) |
| `OUCH` | `FM11` | a bomber's attack (5), escorts |
| `T_DSHIP` | `FM11` | the AWACS (9), ten aircraft's air combat (its ships never fire, no AI attacks them) |
| `PGM_1` | `FM11` | every attack (5, 6, 7, 8), the wingmen let go, guns and missile units that fire |
| `S_LEAD_LIVE` | `FM15` | everything at once in a live file: 19 AI aircraft, 59 units |

The rockets' waypoint (6) and the tail gunners are in long tracks only (`URBACK`; `2IFBYSEA`), a reload's end in none
recorded. `New missions` is the player's own folder: the tests skip without it.

The steps (1 and 2 need nothing new; 3 can go beside any; 4 before 5; 6 needs 5; 7 needs 4; 8 needs 5; 9 needs all
before it; 10 can begin after 2):

1. **The ground units' targets** (`sim`: `UnitChannel`, `GroundUnitSteps`): the slots, the contact offered, the track, the
   aim, the mount or launcher chosen, both classes' scans and steps. Checked: `GATTACK4` past 243, x86. Docs: `ai.md`, `sim.md`.
   **Done** (2026-12-22); x86: the channels' routines and both steps the same as the original's (`ai.md`).
2. **The mounts' fire** (`sim`: `UnitMount`, the reload's event): both aims, the launch, the burst, the reload, the
   state words. Checked: `GATTACK4` whole, `SHIP1`'s ship as far as its aircraft agree; x86. Docs: `ai.md`, `scene.md`.
   **Done** (2026-12-22); x86: the mounts' routines the same, a round's bit fixed (`ai.md`); the state words' aims with step 10; `SHIP1`'s ship first fires past its air combat.
3. **The references of M6b recorded** (the harness): the table's flights. Docs: `verification.md`.
   **Done** (2026-12-22): ten flights, `T_A2A` M6d's; `T_S300`, `ROCKETS` and `ROCKETS_LIVE` whole, the others to an AI's
   first decision.
4. **An AI's target and weapons** (`sim`: `AiWeapons`): the radar modes, the search, the answer, the lock, the missile,
   the gun. Checked: x86; with step 5 `T_A2A` from step 1. Docs: `ai.md`.
   **Done** (2026-12-22).
5. **Air combat** (`sim`: mode 3, the pursuit's load, the attack order in a formation, the messages 1, 6, 8, `0xE`, `0xF`,
   `0x11`, `0x12`). Checked: `SWEEP1`, `SWEEP1_LIVE`, `T_A2A` whole, `SHIP1`, `SHIP1_LIVE`; x86. Docs: `ai.md`,
   `sim.md`.
   **Done** (2026-12-22): all five whole (`SHIP1` but `fc.point*`).
6. **A missile evaded** (`sim`: `AiDefence`, mode 12, the message 7 and `0x13`, the decoys' countdown). Checked:
   `SWEEP3` (its first difference, 486), `SHIP1_LIVE` whole; x86. Docs: `ai.md`.
   **Done** (2026-12-22): both whole; mode 12 itself by x86 alone until `S_LEAD_LIVE` and `SWEEP4_LIVE` reach it.
7. **The attacks on the ground** (`sim`: `AiAttack`, modes 5, 6, 7, 8, the claims and their event, the weapon chosen at a
   waypoint, the pursuit's ground branch). Checked: `OUCH`, `PGM_1`; x86. Docs: `ai.md`.
   **Done** (2026-12-22): `PGM_1` whole, `OUCH` to 3,600 (the player's order, step 8); x86 the same.
8. **The AWACS, the tail gunner, the player's orders and the radio** (`sim`). Checked: `SWEEP4_LIVE`, `T_DSHIP`; x86.
   Docs: `ai.md`, `sim.md` "The keys".
   **Done** (2026-12-22): `SWEEP4_LIVE`, `OUCH`, `S_LEAD_LIVE` whole, `T_DSHIP` to 7,155 (the ground radar's point, M6e;
   whole without it, compared so since 2026-12-23); x86 the same, the radio's texts too. The turret's words and the radio's boxes drawn: step 10.
9. **M6b in live flight**: an audit of `ai.md` "By the file's version", as M6a's step 7. Checked: `S_LEAD_LIVE`. Docs:
   `ai.md`.
   **Done** (2026-12-22): every branch built, verified by x86 over the four versions and the flights it names.
10. **The picture of it** (`scene`, both renderers, `audio`): the units' antennae, the gun's bit, the turrets, F9, the
    radio's boxes, its sounds if any. Checked: `frame-*`, `modern-agree-*`; x86 for the words. Docs: `scene.md`, `render-*.md`.
    **Done** (2026-12-23): x86 the same (every class's words, the antennae left); `GATTACK4` to 3 pixels, `SHIP1_LIVE-ship`
    to 366 (a model reading past its words), `S_LEAD_LIVE-outside` (the radio, recorded) pixel for pixel.
11. **Everywhere, and the phones' budget**: the new `sim-*` on every platform, the worst step of `T_DSHIP`. Docs:
    `verification.md`.
    **In part** (2026-12-23): as M6c step 10; `T_DSHIP`'s worst step on the PC and in EKA2L1 (`verification.md`
    "Performance"). **Done** (2026-12-25) with the Mac, Windows x64 and x86 and the E7; left: the 808, `T_DSHIP`'s worst
    step on a phone.

Done when: `GATTACK4`, `SWEEP1`, `T_A2A`, `SHIP1_LIVE` and step 3's flights agree whole with the original (`SHIP1` but
the radar screen's point), every mode and unit class is checked by x86 or a flight, and no "M6b" is left in the code.

### M6c: avionics and weapons, with M6d's hits on the ground

What is there from M6a: the world, its objects, events and messages, the step of both modes; the ground units and the
still objects in their map cells, the query and the nearest ground object; the sensors' search, the sides' contacts,
the radar warning's messages and lamps; the AI aircraft flying their route modes (their weapons M6b's); the trails (a
missile's branch left, `sim.md` "Trails"); the collision check's three looks (its box test left); the player's
stations loaded from its group (counts, mass, drag, `Stations::select`); the keys the fire control reads kept in
`KeyState` (the master mode, the buttons, the radar's zoom, the cursor), the look angles the cockpit view writes; the
warnings 3 and 4 and the sound's requests 10..16 waiting for their senders; the HUD in the navigation mode with the
fire control's inputs 0 (`scene.md` "The HUD"); of the weapon types their category, mass, drag, pylon and shot kinds
(`data.md`). The tracks the order puts first (`decisions.md` 2026-12-21: `CAS_1..3`, `GATTACK1..3`, `PINPOINT`) have
the player alone over 8 still objects of the other side (`PINPOINT` also an early-warning radar): no AI at all.

What M6c needs from the original (**read** 2026-12-22; the facts in `avionics.md` and `weapons.md`, planned):

- **The navigation** (the master mode НАВ): its four submodes (none, the route, the return home, the landing with
  its three phases), the next-mode key, the director, the autopilot's functions and targets it sets. Every M6a track
  whose player presses the next-mode key stops there today: `AIR6` 57, `SWEEP1` 70, `AEROS_D` 772, `KVOTCHUR` 1,990,
  `SHOW_96` 6,122.
- **The fire control**: the six master modes, the radar's seven modes (search, close combat, track, the ground radar's
  three), the EOS, the contacts and the lock, the weapon chosen per master mode, the eleven aim modes (each weapon's
  launch zone, the gun's lead, the bombs' fall, the seekers of the TV missiles and the guided bombs), the trigger and
  the stations' release, the jammer, the ripple, the gun mode; its messages to its targets (searched, locked, tracked).
  `SHOW_96` 4,993 is its radar's track with the EOS on (a draw every 33 steps).
- **The weapons** as objects: shells and rockets, bombs (a curve to the target, a parachute, the BetAB's rocket),
  missiles (the motor, the guidance word, four seekers, the sun, decoys, the lead, the loft, cruise and terrain, lost,
  the warning to the target), their trails and collisions; the decoys; the stores jettisoned.
- **With them M6d's hits on the ground**: the explosion by the warhead's kind (its effects, sound, crater), the damage
  to one object and to the map cells' objects around, the destruction's stages (fire, smoke plume, explosion, the
  wreck), the effects (smoke, fire, debris, the drag chute, dropped stores), the collision's box test. Without them
  every attack demo stops at its first hit: weapons and hits are planned together (`decisions.md` "Waiting").

**The boundary with M6b and M6d**: M6c owns the player's avionics, the weapons' objects whoever fired them, and their
launch from any aircraft's stations; M6b when and at what an AI aircraft or a unit fires (`ai.*`'s targets, a unit's
channels and mounts, the AI's missile defence); M6d an aircraft hit (the player's damage by parts and systems, the AI's
destruction, the pieces, the crash, the ejection seat) and the debriefing. A track's first difference in M6c's systems
is a `fc.*` or `nav.*` field, a weapon's or an effect's.

**The reference flights** (`verification.md` "M6c's references", recorded in step 1). New recordings by the
developer's harness ("Recording a reference") with the fields of `trace.md` "The avionics' and the weapons' fields",
each twice; the tracks at 8 times the speed and twice at the normal speed (the ground point the radar screen writes
and the sun are the picture's: the normal speed's run is the reference where 8 times differs), the live flights at
the normal speed with the seed 1234 and the split 0:

| Flight | File | Mode | Steps | What it checks |
|---|---|---|---|---|
| `CAS_1` | `CAS_1.TRK` | `FM10` | about 2,760 | ЗЕМЛЯ: S-13 rockets and the gun at still targets (aim mode 7) |
| `CAS_2` | `CAS_2.TRK` | `FM10` | about 1,170 | PB-250 parachute bombs, the ripple (Ctrl+V), the contact button; quits itself |
| `CAS_3` | `CAS_3.TRK` | `FM10` | about 1,195 | RBK-500 cluster bombs (aim mode 8) |
| `GATTACK1` | `GATTACK1.TRK` | `FM10` | about 2,170 | FAB-500 bombs |
| `GATTACK2` | `GATTACK2.TRK` | `FM10` | about 1,330 | ZAB-500 incendiaries (the destruction's stage 0), the lock |
| `GATTACK3` | `GATTACK3.TRK` | `FM10` | about 5,310 | BRAB-25 in tens, then НАВ, the next-mode key and a landing |
| `PINPOINT` | `PINPOINT.TRK` | `FM10` | about 1,790 | the ground radar's cursor and lock, KAB-500 and Kh-29 (aim modes 10, 3), jammer pods, an early-warning radar; quits itself |
| `AIR6_NAV` | `AIR6.MIS` flown live | `FM15` | 4,900 | `AIR6_ROUTE`'s take-off without H and T, then the next-mode key and A: the route, the return and the landing mode's approach flown by the navigation at 128 Hz |
| `CAS_1_LIVE` | `CAS_1.TRK` flown live | `FM15` | 3,200 | 4, the trigger at the targets (rockets, the gun), Q, E, then Ctrl+W: the weapons' 128 Hz moves |
| `PINPOINT_LIVE` | `PINPOINT.TRK` flown live | `FM15` | 3,200 | 4, the cursor, Tab, the next weapon, the trigger: the ground radar, a KAB and a Kh-29 at 128 Hz |

M6a's seven tracks (`AIR6`, `AEROS_D`, `KVOTCHUR`, `SHOW_96`, `SWEEP1`, `SHIP1`, `GATTACK4`) and `AIR6_LANDING` again
with the new fields (every old field the same); the live flights' keys found by trial at 8 times first (as
`AIR6_ROUTE`'s); the frames (every 80th step, the views flown and F2) of `CAS_1`, `GATTACK1` and `PINPOINT` at the
normal speed.

The steps (1 and 2 do not depend on each other and can go beside M6a's last steps; 3, 4 and 6 need 2 and can go at
once, though 3 and 4 share the player's step; 5 needs 4; 7 needs 5 and 6; 8 needs 3 to 7 and 1's live flights; 9 needs
4 to 7 and 1's frames; 10 needs 8 and 9):

1. **The references for M6c recorded** (the harness): the recorder writes the avionics', the stations', the weapons',
   the effects' fields and the still objects; the table's flights. Docs: `verification.md`, `trace.md`.
   **Done** (2026-12-22): every flight twice, its pair the same but `time.ms`; the old fields unchanged; this program
   agrees to each one's first M6c step (`verification.md` "M6c's references").
2. **The weapons' and the avionics' tables** (`data`): the weapon types whole, warheads, motor tables, the stations'
   layouts, the radar's numbers, the approach speeds, the explosions' effects. Docs: `data.md`.
3. **The navigation** (`sim`): НАВ's submodes, the next-mode key, the director, the autopilot's targets. Checked:
   `AIR6`, `AEROS_D` whole, `SWEEP1`, `SHOW_96`, `KVOTCHUR` past their keys; x86. Docs: `avionics.md`.
   **Done** (2026-12-22): `AEROS_D`, `AIR6_NAV` whole, `AIR6` to 7,250 (its drag chute, step 6), `SWEEP1` to 413 (its
   decoy, step 6), `SHOW_96`'s and `KVOTCHUR`'s navigation to their ends; `frame-AIR6` registered; x86 the same.
4. **The fire control and its sensors** (`sim`, the ground point's part of `scene`): the master modes, radar, EOS,
   contacts, the keys, the weapon chosen, the aim modes. Checked: `SHOW_96` past 4,993; x86. Docs: `avionics.md`.
   **Built** (2026-12-22), the trigger to the choice of the station with it; open: `SHIP1`'s ground point (319).
5. **The weapons released and flying** (`sim`): the stations' release (`Stations::release`, `launch`), shells, rockets,
   bombs, missiles, their trails and collisions. Checked: each attack demo to its first hit, `SWEEP1`'s missile; x86. Docs: `weapons.md`.
6. **The effects and the decoys** (`sim`, M6d's object): the effect's three makings and its step, the decoys (Q), the
   drag chute, the stores jettisoned. Checked: `AIR6`, `AIR6_LANDING` whole, `SWEEP1`'s decoys; x86. Docs: `weapons.md`.
7. **The hits on the ground** (`sim`, M6d's part): the explosion, the damage to an object and around, the
   destruction's stages, the smoke plume, the box test. Checked: the seven attack demos whole; x86. Docs: `weapons.md`.
8. **M6c in live flight** (`sim`): its branches by the file's version and the weapons' 128 Hz moves, an audit as M6a
   step 7. Checked: `AIR6_NAV`, `CAS_1_LIVE`, `PINPOINT_LIVE` whole. Docs: `avionics.md`, `weapons.md`.
   **Done** (2026-12-22): every branch was built, each checked by x86 but the view keys; `weapons.md` "Live flight's branches".
9. **The picture and the sound of the weapons** (`scene`, both renderers, `audio`): the HUD's master modes, the
   helmet sight, the padlock, the weapons' and effects' state words, the sounds 10..16. Checked: the new `frame-*`,
   `modern-agree-*`, the independence tests. Docs: `scene.md`, `render-*.md`, `audio.md`.
   Its first half before step 5 (`decisions.md`), done (2026-12-22): the HUD's master modes, the helmet sight, the padlock.
   The T key's smoke ahead of the wings: done (2026-12-22): the original's own (its newest place a step ahead); classic
   keeps it, the modern picture begins a trail at its object as drawn (`render-modern.md` "Where a trail begins").
   **Done** (2026-12-22): the rest. The modern shares after a flight's first release measured with M6e step 9 (`until` raised; `CAS_1-outside`, `GATTACK1-outside` and the later frames: their causes first, M6e step 9's rest).
10. **Everywhere, and the phones' budget**: the new `sim-*` and `frame-*` on every platform; the worst step with
    the most weapons in flight on the E7. Docs: `verification.md`, `build.md`.
    **In part** (2026-12-23): Linux GCC and Clang, Symbian A and B in EKA2L1 and the VS solution pass (flights and
    pictures). **Done** (2026-12-25) with the Mac, Windows x64 and x86 and the E7; left: the 808.

Each step updates the docs of what it builds; a change in `sim` runs the `sim-*` tests, a change in `scene` or the
renderers the `frame-*`, `modern-agree-*` and independence tests, before it lands.

Done when the seven attack demos, `AIR6_NAV`, `CAS_1_LIVE` and `PINPOINT_LIVE` give their references' state at every
step and field (`trace-diff` exit 0, no noise); `AIR6`, `AEROS_D`, `AIR6_LANDING` and `SHOW_96` too; `SWEEP1`, `SHIP1`,
`GATTACK4` and `KVOTCHUR` agree up to a first difference in M6b's or M6d's systems (`verification.md`'s table); every
flight that was whole stays whole; the new frames have the original's 3D world pixel for pixel (`frame-*` at 0) and
the HUD's weapon modes in the final picture; the same on every platform; the worst step on the E7 fits the budget
(M6c's gate).

### M6d: aircraft hit, crashed and destroyed, the flight's end, the debriefing

What is there: the hits on the ground (M6c step 7: the explosion with the crash's warhead, the damage, a ground
object's destruction, the plume, `weapons.md` "Hits"), the effects, the trails, the AI's destroyed mode, the player's
falling and destroyed regimes and its failures' effects on the flight, the flight's end codes. Missing: every sender and
receiver between them.

What M6d needs from the original (**read** 2026-12-22; the facts in `weapons.md` "An aircraft's crash", "An aircraft's
destruction", and `debriefing.md`):

- **Without a weapon**: the crash's explosion (the ground, an object, another aircraft), the destruction's event and its
  stages, the messages of an aircraft destroyed, a burning engine's trail (a failure set by the mission is enough), the
  flight's end, the ejection by its command.
- **With the released weapons** (M6c step 5) in a whole flight: every hit on an aircraft (`SWEEP1` 859, `SHIP1` 3,308,
  `GATTACK4` 442, `CAS_3` 1,164). Their code needs no weapon; until step 5 it is checked by the recorded hits given to
  this program's (`HitsGameTests`) and by x86.
- **Order between them**: the ejected seat takes an object's id before the burning's effects, so a whole flight past an
  aircraft shot down needs the seat too.

The boundary with M6b and M6c is M6c's above: when an aircraft is fired at is M6b's, the weapon M6c's.

**The reference flights**: `KVOTCHUR` (a wingman into the ground at 1,850), `SWEEP1` (the player hit at 859 and 983, an
engine on fire, its crash at 1,061), `SHIP1` (destroyed at 3,308, the crash at 3,500), `GATTACK4` (destroyed at
442), `CAS_3` (destroyed by its own bombs at 1,164): each the player's. The destruction's last two stages (the explosion
and the pieces) are in `SHIP1_LIVE` (128 Hz) and in `T_A2A` (`verification.md` "The destructions in the air").

The steps (1 to 5 need no weapon to be built; 6 to 9 need M6c step 5):

1. **The crash** (`sim`): the explosion where an AI aircraft or the player meets the ground, an object or an aircraft.
   Checked: `KVOTCHUR` whole; units. Docs: `weapons.md`, `sim.md`.
   **Done** (2026-12-22): `KVOTCHUR` whole (9,766 steps, before 1,857).
2. **An aircraft's destruction** (`sim`): its event's four stages (fire and plume, a trail, the explosion, the pieces),
   the AI's answer to it (its destroyed mode), a burning engine's trail. Checked: x86 over random scenes; the recorded
   hits of `SHIP1`, `GATTACK4`, `CAS_3`, `SWEEP1`. Docs: `weapons.md`, `sim.md`, `flight-model.md`.
   **Done** (2026-12-22), with the player's answer to it and what a failed system does at once; no seat (step 4).
3. **The flight's end after a crash** (`sim`): what still runs, what ends the program's loop. Checked: units, the
   tracks that end so. Docs: `sim.md`.
   **Done** (2026-12-22): nothing was missing but the player's leaving its flight; `SWEEP1` to its end after the crash.
4. **The ejection seat** (`sim`): the player's by its command and by the destruction, the AI's, with its parachute as an
   object, the count of ejections. Checked: `CAS_3`'s,
   `SHIP1`'s recorded ends; x86. Docs: `weapons.md`, `flight-model.md`.
   **Done** (2026-12-22): the four recorded seats and their parachutes whole, at 128 Hz too.
5. **The player's damage by parts and systems** (`sim`): what a hit fails (draws of the simulation's generator), the
   engines' fire, the warnings, a hit's shake. Checked: `SWEEP1`'s recorded hits; x86. Docs: `flight-model.md`.
   **Done** (2026-12-22): the five recorded hits by this program's own draws; the shake only asked for (drawn: step 8).
6. **The whole flights, live flight too** (the harness, `sim`): a recording with a destruction to its pieces and one at
   128 Hz (`FM15`); `CAS_3`, `SHIP1`, `SWEEP1`, `GATTACK4` past their hits, up to M6b's. Docs: `verification.md`.
   **Done** (2026-12-22): `CAS_3` whole; the other three whole since M6b steps 4 to 6.
   The last two stages the original's in `T_A2A` and, at 128 Hz, `SHIP1_LIVE`.
7. **The debriefing** (`sim`, `data`): the events kept in flight, `debrf.tmp`. Checked: byte for byte with the
   original's after the same track. Docs: `debriefing.md`.
   **Done** (2026-12-22): the original's file for every whole flight (13 recordings lack its length); the targets, units and map's hits kept are not its (M9).
8. **The picture and the sound** (`scene`, both renderers, `audio`): the outside view after a crash, the seat, the
   pieces' and effects' state words, the wide trails' fading, the shake, the sounds 14 to 16. Checked: `frame-*`,
   `modern-agree-*`. Docs: `scene.md`, `render-*.md`, `audio.md`.
   **Done** (2026-12-22), with M6c step 9; the shake and the views after a crash only read (no recorded frame has one).
9. **Everywhere, and the phones' budget**, as M6c step 10.
   **In part** (2026-12-23): Linux GCC and Clang, Symbian A and B in EKA2L1 and the VS solution pass (flights and
   pictures). **Done** (2026-12-25) with the Mac, Windows x64 and x86 and the E7; left: the 808.

Done when the five flights give their references' state to M6b's first difference and `KVOTCHUR` and `CAS_3` whole, the
debriefing's file is the original's byte for byte, and every flight that was whole stays whole.

### M6e: the cockpit's instruments, the views F3 to F11, the map; whole frames compared

What is there: the cockpit's pictures and their choice by the pan, the HUD in every mode, the views F1, F2 and the
padlock, the overlay list both renderers draw, the frames' comparison with a ratchet a flight. Missing: every other item
of the cockpit (about 20,000 pixels of a cockpit view's final picture), the views F3 to F8, F10 and F11.

What M6e needs from the original (**read** 2026-12-22; the facts in `scene.md` "The instruments"): the cockpit's items
in their order with their places and tables, three values only the instruments show (the warning panel's and the
switches' lamps, the g-meter's marks). The views and the map are read with their steps.

What needs something not built yet: the lamps of the stations, the decoys' counter and the radar screen's marks **in a
whole flight past the first release** (M6c step 5; to there they are compared now); the views that follow a weapon (F5, F7); the shake
of a hit (M6d step 5). Everything else needs only what is built.

The steps:

1. **The items' tables and their choice** (`data`, `scene`, `sim`): the tables from the player's `FSIM.LBB`, the items
   that show by the pan and the clip, the three values. Checked: units, the frames' first items. Docs: `scene.md`,
   `data.md`, `flight-model.md`.
   **Done** (2026-12-22).
2. **The dials, counters and bars** (`scene`): the needles by their tables, the clocks' two needles, the Mach number, the
   fuel and the leading edge's bars, the decoys and the range. Checked: the recorded primitives item by item; x86.
   **Done** (2026-12-22).
3. **The attitude ball, the HSI, the variometer, the compass and the readouts far off the front** (`scene`). Checked: as
   2.
   **Done** (2026-12-22).
4. **The lamps** (`scene`): the switches', the gear's and the flaps', the warnings', the radar warning's, the stations',
   blinking. Checked: as 2; every bit lit by x86.
   **Done** (2026-12-22): with 1 to 4 a cockpit view's `allow-final` is 17,159, the radar screen's place.
5. **The modern picture of 2 to 4** (`render/modern`): the lines as vectors, the glyphs traced, the ball's tape smoothed,
   the lamps on the smoothed panel, the instruments of the side pictures in a wide window. Checked: `modern-agree-*`'s
   `overlay` raised; captures at 4:3 and 16:9. Docs: `render-modern.md`.
   **Done** (2026-12-22); the needles' antialiased edges lower the `overlay` shares, measured anew (`decisions.md`).
6. **The radar screen** (`scene`, both renderers) with the fire control's points it draws (`fc.point*`). Checked: as 2;
   then a cockpit view's `allow-final` is 0. Docs: `scene.md`, `avionics.md`.
   **Done** (2026-12-24): the ground point is written only at the pictures that draw the screen (`SHIP1` whole), and
   the screen's frame, map and markers are drawn by both renderers, every item the original's in all ten flights with
   a cockpit frame; the cockpit views' `allow-final` fell from 17,159 to 2. What its camera draws of the world inside
   the scope's and the TV's frames is drawn too: classic through the original's own terrain for that camera, every
   colour and every primitive the original's and its vertices within a pixel (`PINPOINT` 5,895 → 1,455, that residue
   left); the modern renderer with its own ground, smooth meshes where classic has the original's coarse tiles, so it
   shows more than the original's and its `overlay` share was measured anew (Marek, `decisions.md`).
7. **The views F3 to F8** (`scene`): the tower (F3), the ground units (F4), the chase (F6), the ships (F8); the
   two that follow a weapon (F5, F7) with M6c step 5. Checked: `frame-*` of `AIR6`'s step 6,160 (F3) and of
   new recordings, a view each; what of a view the simulation reads by the trace. Docs: `scene.md`.
   **Done** (2026-12-22): `AIR6`'s, `CAS_1`'s and `GATTACK1`'s left-out frames compared again, the original's pixel for
   pixel; `GATTACK4` (F4, F3) and `SHIP1_LIVE-ship` (F8) recorded, every camera exact, the world apart where the
   units' antennas and guns aim (M6b step 10 lowered the ratchets 1,457 and 11,988 to 3 and 366).
8. **The map (F10) and the clock (F11)** (`scene`): their fixed palette, the object picked on the map that the views
   follow, the clock's faster time. Checked: as 7, the palette of each frame. Docs: `scene.md`, `app.md`.
   **Done** (2026-12-22): `SHIP1_LIVE-map` every picture the original's; `SHIP1_LIVE-clock` but its digits (the fast
   time's clock, ratchet 8 / 17,162); both renderers, the mouse on the map; `Views::elsewhere` gone.
9. **Whole frames compared** (`tests`): every `allow-final` 0 or its reason named; the attack flights past their first
   release once M6c step 5 is in. Docs: `frames.md`, `verification.md`.
   **In part** (2026-12-24): `AIR6`, `GATTACK4`, `SHIP1_LIVE-clock` 0 / 2, `SHIP1_LIVE-ship` 9 / 9 (classic smooth too); the 2 a panel's edge the original never draws; modern `until`s past the release.
   **Done** (2026-12-24): the radar screen's camera, the picture's own (the snapshot took the last one's); `PINPOINT` 1,455 → 34.
   **Done** (2026-12-24): the modern radar screen's patch and its camera (no dots, the cells' objects), a model's faces by its side, the eye in the smoke; every fall past the `until`s named (`verification.md`).
   **Done** (2026-12-25): the modern ratchets over the six attack flights whole, no `until` left, the status line's own (`status`); far plumes the modern picture left out drawn.
10. **Everywhere, and the phones' budget**, as M6c step 10.
    **In part** (2026-12-23): Linux GCC and Clang, Symbian A and B in EKA2L1 and the VS solution pass (flights and
    pictures). **Done** (2026-12-25) with the Mac, Windows x64 and x86 and the E7; left: the 808.
11. **The original's mirrors** (`data`, `scene`, the renderers; Marek, 2026-12-23): the option for them (`su27.ini`'s
    `+0x39`), the cockpit's pictures of the set with the mirrors, the three mirrors' files (`mirror1.bin` to
    `mirror3.bin`: the place, the spans, the eye's offset and angles), the scene drawn backwards from the player's pose
    into each mirror's own buffer and copied through its spans, the player's parts each mirror keeps (`scene.md` "The
    instruments", **read**). Classic flat the original's pixel for pixel, classic smooth as the original's OpenGL driver
    draws them, the modern picture a real one at the window's resolution in the mirrors' places (E16 with it).
    Checked: new recordings with the mirrors on (Marek's harness; a mirror's drawing is the frame's `target` 0), as 7;
    x86 for the files and the spans; everywhere as 10. Docs: `scene.md`, `data.md`, `render-modern.md`.
    **Done** (2026-12-24): every frame of the five recordings the original's but `CAS_1-mirrors-straight`'s craters
    (27 / 24); everywhere as 10 (2026-12-25).

Done when every recorded frame of every view, its final picture with it, is the original's pixel for pixel in the
classic renderer, and the modern one shows the same instruments at the window's resolution.

### M6f: the joystick and classic smooth

What is there: the sound whole (the engine's, the warnings', the weapons' and the hits': `audio.md`; Symbian's output
is M8); the keyboard's controls; the joystick's buttons' commands (the gun mode, the air brake) and the cursor's buttons
from a track; classic flat whole; the modern picture's own "smooth" look (`render-modern.md`), which is not classic
smooth. Missing: a joystick read as the original reads it, and the original's OpenGL driver's picture behind F12.

What M6f needs from the original (**read** 2026-12-23; the facts in `sim.md` "The joystick", `data.md` "The settings",
"The joystick's calibration", `platform.md` "The joystick", `render-classic.md` "Classic smooth: the original's OpenGL
driver"):

- **The joystick**: the reader's choice (`su27.ini`'s option, `joywin.ini` whole, a joystick that answers), the
  centring, the reader each step (the buttons' table, the deflection squared, the throttle's table, the keys for the
  axes the calibration does not read), what the device gives (four axes, four buttons, no hat). Not read: the editor's
  calibration dialog (`SU27.EXE`, M9).
- **Classic smooth**: the driver's routines, the scene's choices under it (the corners' colours of the sky's bands,
  the terrain's meshes and the models' lit faces; the patterns as alpha or stipple; the smoke's fans), the frame, the
  cockpit view's fallback to the software driver.

The boundary: touch, tilt and the phones' keys are M7 and M8 (`brief.md` "What the brief did not say yet" 6); the
menu's joystick dialog and the remapping of keys M9; the modern picture's looks stay `render-modern.md`'s.

**The references**: none recorded for either. The joystick's arithmetic is checked by the original's routines (x86); a
flight of the original with a joystick could be recorded by the developer's harness only with its readings scripted
(none so far). Classic smooth's: none (step 6, option (d)).

The steps:

1. **The calibration and the settings** (`data`): `joywin.ini`'s format, `su27.ini`'s option, the default calibration.
   Checked: units. Docs: `data.md`.
   **Done** (2026-12-23).
2. **The joystick's controls** (`sim`): the reader's choice at the placing, the centring (and Ctrl+C), the reader each
   step; the readings as the trace's `joy.*` controls and the head's joystick, `--joystick`'s script. Checked: units,
   x86 (the deflection, the controls' step with the joystick, the centring), the `sim-*` flights unchanged,
   `joystick-flight`. Docs: `sim.md`, `trace.md`, `app.md`.
   **Done** (2026-12-23).
3. **The device** (`platform`, `app`): SDL's first joystick, its axes made the original's readings, the settings
   `joystick` and `joystick-axes`, the window's readings into the trace. Checked: units of the mapping, a window's
   flight by its readings replayed byte for byte (`JoystickGameTests`), `app-window-joystick`. Docs: `platform.md`,
   `app.md`. **Done** (2026-12-23), tried with Marek's stick the same day: his axes `0 1 3 2`, the throttle and the
   rudder the right way, Ctrl+C's centring, the joystick pulled out and back.
4. **Modern devices** (`platform`, `app`): an axis turned round, the setting `joystick-invert` (Marek, 2026-12-23).
   Checked: units. Docs: `platform.md`, `app.md`. **Done** (2026-12-23); the gamepad, the hat, the buttons past four
   and a calibration of the program's own moved to M9.
5. **Classic smooth's primitives** (`render/classic`, `scene`): the scene's choices under the smooth driver (the
   corners' colours, the alpha, the stipple, the smoke's fan, the shadows' fill, the markers' colours) as primitives of
   their own; the cockpit view classic flat's. Checked: units; x86 (the scene's routines run with the original's table
   of drawing routines caught by the test: every call and its arguments). Docs:
   `render-classic.md`, `frames.md`.
   **Done** (2026-12-23): `PaintDriver`, the smooth kinds, `smoothLook`, `SmoothStipples`; the sky, meshes, models and
   smoke the original's call for call and its driver's GL calls the looks' (x86). The map polygons' convex cut: step 7.
6. **Its verification**: option (d), decided by Marek (2026-12-23, `decisions.md`): no recording, the routines'
   calls by x86 in this repository, the picture by eye; Marek's tool unchanged, (a) (the primitives handed to the
   OpenGL routines recorded by the developer's harness) possible later for whole flights' primitives.
   **Done** (2026-12-23) by what checks step 5.
7. **Drawn** (`render/classic`, `render/gl`): the primitives into a 640 x 480 picture through the GL layer (the
   original's projection, flat and smooth polygons, blending, the stipple by a shader: ES 2.0 has none), scaled into
   the window like classic flat; F12 cycles modern, classic flat, classic smooth (`decisions.md` 2026-12-17).
   Checked: the GL tests' captures, `app-window-f12` and by eye; no references of the original. Docs:
   `render-classic.md`, `app.md`.
   **Done** (2026-12-23): `SmoothPicture`, `SmoothRenderer`, the smoke's flag carried, the map's polygons cut convex
   (`ConvexTiles`, x86), `--renderer classic-smooth` (the window and the pictures), `smooth-<flight>`.
8. **Everywhere**: the joystick's tests and the smooth picture on Linux and the Mac; the phones have no joystick, and
   classic smooth needs only ES 2.0 (Symbian low-key: left out if it costs).
   **In part** (2026-12-24): Linux (GCC, Clang) and A and B in EKA2L1: the joystick's and classic smooth's units, the
   joystick's flight (`tests/joystick/T_FREEF.txt`) the same as Windows x64 Release's, every flight and picture
   whole (`verification.md` "Determinism across builds"). Classic smooth's drawing waits for a window there (Linux:
   no app; Symbian: M8). **Done** (2026-12-25) with the Mac and the E7; left: the 808.

Done when a joystick flies the aircraft as the original's arithmetic says and its flight replays, the settings and
the calibration are the original's, classic smooth's primitives are the original's as step 5 checks them and F12
shows them, and every flight that was whole stays whole.

### M6g: every set of reference flights the same, every mission flown, our own flights recorded and replayed

What is there (`verification.md` "M6g's survey", measured 2026-12-24): every track of the game (124) played to its end
and every mission (221) flown 64,000 steps headless without a fault or a hang; the 38 flights of the gate whole (22
tracks, the live flights); the 102 other tracks recorded by the developer's harness (twice at 8 times, cut short near
150 MB a trace: 50 whole, 52 to their cut) with their tests (`tests/tracks/survey/`, 105 with three again at the normal
speed, 115 with step 7's ten), each to the step this program agrees to: 61 to the recording's end, 6 to their pair's own first difference,
35 differ before. A flight flown here replays from its trace (`--controls-from`, `--clock-from`), not from a track.

What M6g needs from the original (to read, step by step; `verification.md` "M6g's survey" names each flight's field):
the player's record when no player is placed; the cockpit's look in a track (its keys, the controls' bit `0x20`); an
AI wingman's wheel brakes in a formation's take-off; an AI aircraft's speed in its destroyed dive; the flight model's
step for the player at rest after its flight's end; the missile of weapon type 3 (its seeker, the sun); the recorder
of a track (`*.TRK` written: its head, its step records).

**The boundary**: the ground radar's point (`fc.point*`) is M6e step 6's (built: `SHIP2` whole with it; the 9 other
flights whose first difference it is whole at their pictures' moments, step 7), the mirrors M6e step 11's; the menu and the editor M9. A first difference in a system of an
earlier part (M6a..M6f) is fixed in this part's step, its doc that part's.

**The references** (`verification.md` "M6g's survey"): the 102 tracks' recordings (`REBORN_TRACES_DIR`'s `m6g/`) and
`SCRAMBLE_N1`, `DUR_SWP_N1`, `DUR_ASHP_N1` at the normal speed, and since step 7 the 11 pairs that part at 8 times
again at the normal speed with each step's pictures (`<flight>_N1`); the 22 tracks and the live flights before. New
ones come with steps 8 and 9.

The steps (1 to 6 do not depend on each other; 7 can go beside them; 8 after 1 to 7; 9 and 10 beside any; 11 last):

1. **The player's record without a player** (`sim`): what the original's player's record holds when no flight group
   places a player (both engines' state `0xFF` and spinning, the fine path's axes, 32 decoys, the landing phase 0).
   Checked: the 16 flights (13 of `EMAILCAM`, `GAISAVEM`, `INCAP`, `DUR_RWY`) to their recordings' ends. Docs: `sim.md`
   "The player's aircraft".
   **Done** (2026-12-24): the 16 agree, 15 to their recordings' ends, `DUR_RWY` to its pair's 3,583.
2. **A track's look angles with its keys** (`sim`, `scene`): `SOS` at 2,256 (the original's elevation, this program's
   azimuth; no look record there: the grave key and the controls' bit `0x20`). Checked: `SOS` whole; x86 where the routine stands
   alone. Docs: `sim.md` "A track played", `mission.md`.
   **Waits for step 7** (read and measured 2026-12-24): no look slip. The contact button in БВБ presses the padlock key
   (numpad *); the padlock's choice reads the camera of the last picture and the drawn poses (predicted by the
   picture's ms below `FM15`). At 2,256 the original's camera is of the picture before step 2,255 (two steps a picture
   at 8 times), so it chooses no aircraft and the pan writes the look (0, 2,752); this program's picture after each
   step turns the camera a step further, aircraft id 8 comes in the cone (cosine 14,220 against 14,188) and the
   padlock keeps the track's look. With the recording's moments (a trial of `--clock-from` for `--play`, not kept)
   `SOS` agrees whole, 9,261 steps: its test takes `--clock-from @reference` with step 7.
   **Done** (2026-12-24) with step 7: `SOS` whole, 9,261 (no routine alone: no x86).
3. **An AI wingman's wheel brakes in a formation's take-off** (`sim`): `AIRSHOW2` at 192 (the brakes let go, its AI
   flags `0x8`). Checked: `AIRSHOW2` whole; x86. Docs: `sim.md` "AI aircraft".
   **Done** (2026-12-24): the drawing's switches. The pictures move on the switches of the AI aircraft the camera
   draws as models (`Views::moveDrawnSwitches`); `AIRSHOW2` whole, 7,847 (no routine alone: no x86).
4. **An AI aircraft's destroyed dive** (`sim`, mode 10): `DUR_ASHP`'s speed at 2,368, the same at both speeds in the
   original. Checked: `DUR_ASHP`, `DUR_ASHP_N1` to their cut; x86. Docs: `sim.md`, `weapons.md`.
   **Done** (2026-12-24): below the height 0 the band of the largest speeds is negative and the words before the
   table are read (`belowMaxSpeeds`); both to their cut, 3,754 (the routine does not stand alone: no x86).
5. **The player at rest after its flight's end** (`sim`, `flight-model`): the step its cockpit word changes, the
   pressure per mass and the controls a step later in the original (`6DONE` 11,096, `SPEED` 14,806). Checked: `6DONE`
   whole, `SPEED` to its pair's 14,807. Docs: `sim.md` "The flight's end", `flight-model.md`.
   **Done** (2026-12-24): the cockpit's change is the ejection; its end code ends the player's update in НАВ after the
   navigation's step (the original's check there). `6DONE` whole, `SPEED` to 14,807 (no routine alone: no x86).
6. **The missile of weapon type 3** (`sim`): its place a unit off (`SCRAMBLE_N1` 3,312 with the pair the same,
   `DUR_SWP` 3,381, `TB_SRUN` 15,201, `SM_MB1-0600` 5,634): read whether the seeker's sun (the picture's) or its own
   step. Checked: `SCRAMBLE_N1` whole, the others to their pairs' steps; x86. Docs: `weapons.md`.
   **Waits for step 7** (read and measured 2026-12-24): the sun. Each is an infrared missile that took the sun
   (`kAtSun`): it flies along the sun's direction, which the picture refreshes every 9th picture; at 8 times the
   original draws a picture every two steps or so, headless one after each step, so the refresh comes at other steps.
   With the recording's frames (a trial of `--clock-from` for `--play`, not kept) `SCRAMBLE`, `DUR_SWP`, `TB_SRUN` and
   `SM_MB1-0600` agree with run a to their recordings' ends, and `SCRAMBLE` and `TB_SRUN` with run b by b's frames
   too: their pairs part by the same refresh. At the normal speed `SCRAMBLE_N1` and `DUR_SWP_N1` still part, a step
   later (3,313; 3,425): the original draws pictures that run no step there, which the recording does not hold, and
   they count for the refresh. Needed: step 7's `--clock-from` for `--play` (the 8 times flights), and for the normal
   speed a recording that holds each step's count of pictures (the harness, a new recording: Marek's yes).
   **Done** (2026-12-24) with step 7: the four at 8 times and `SCRAMBLE_N1`, `DUR_SWP_N1` (recorded again with each
   step's pictures) to their recordings' ends, with either run (no routine alone: no x86).
7. **The pictures' moments of a track** (`app`, `sim`, tools; the measure, no simulation change): a track replayed
   with its recording's frames (`--clock-from` for `--play`, now a mission's alone), so what the picture writes (the
   sun, the ground point with M6e step 6, the shake, the padlock's camera and the drawn poses: steps 2 and 6) comes at
   the original's moments; the 11 pairs that part at 8
   times recorded again at the normal speed (the harness, Marek's yes: `decisions.md`). Checked: those flights past
   their pairs' steps; the nine survey flights' `fc.point*` compared again (their skips gone, `decisions.md`). Docs: `app.md`, `verification.md`.
   **Done** (2026-12-24): `--clock-from` for `--play`, with the recorder's `pictures` the pictures that ran no step too;
   the ten ground points' flights whole without their skips; the 11 pairs at the normal speed (`<flight>_N1`): 5 whole,
   6 to their pairs' steps, `KH-35_N1` to 6,744 (a hit's effect a unit off: its own first difference; its cause the
   crater's heading the original never sets, unknowable, `weapons.md` "Hits": it stays).
8. **The survey whole** (the harness, `tests`): the 52 tracks cut near 150 MB kept so; one recorded further only where
   a fixed first difference reaches its cut (Marek, 2026-12-24, `decisions.md`); every `until` of
   `tests/tracks/survey/` raised; their debriefings (`debriefing.md`) with them. Docs: `verification.md`.
   **Done** (2026-12-24): the 48 that agreed to their cut and `MB2_ML_N1` recorded further (21 to the end); this
   program whole or to the pair's step in all 49, the 19 whole ones' debriefings the original's.
9. **Missions flown live by the original** (the harness; about 30, Marek 2026-12-24, `decisions.md`): the three `FM15`
   files, a mission of each folder of `New missions` flown live with `H@8` (as `SHIP1_LIVE`), the branches no live
   flight reached (a reload to its end, a tail gunner, the rockets' waypoint). Checked: each pair, then `sim-*` to their
   first difference, a step of its own where one shows. Docs: `verification.md`.
   **Done** (2026-12-24): 30 recorded (`m6g-live/`; the three `FM15` files, one of each folder, `T_CAP_1`, `GENERAL4`
   for the reload, the tail gunner, the rockets' waypoint), all whole with their debriefings; `MA2A16_LIVE`'s pair parts
   at a missile at the sun (1,809), whole by its pictures (`--split 0 --clock-from`). No first difference found.
10. **Our own flights recorded as tracks** (`data`, `sim`, `app`): a flight flown here written as the original's
    recorder writes a track (`FM15`, the head with the callsign record, the step records: the keys, the controls that
    changed, the look angles; `mission.md`), played back by this program and by the original (the harness, the split
    forced 0) to the same trace as the flight's own. Checked: units of the writer (every record kind, steps of 255
    and more), `app-window-press`'s flight written and played back headless, its track played by the original.
    Docs: `mission.md`, `sim.md` "A flight in a window", `app.md`, `verification.md` "Record and replay".
    **Done** (2026-12-24): `data::TrackStepWriter`, `--record`, the setting `record`; `app-window-record`, and
    `sim-OWN_FTOFF`, `sim-OWN_FREEF` against the original's playing of the same tracks (no routine alone: no x86).
11. **Everywhere**: the survey's `sim-*` on Linux and the Mac (`tools/check.sh`), a part of them on Symbian
    (`run-flights.sh` with `REBORN_FLIGHTS`; Symbian low-key, left out if it costs). `tools/check-mac.sh` copies the
    whole references' folder each run, now with the survey's 19 GB: copied once and kept there, or the survey's tests
    skipped without their recordings. Docs: `verification.md`, `build.md`.
    **Done** (2026-12-25): Linux (GCC, Clang), the Mac, a part on the E7.

Each step updates the docs of what it builds; a change in `sim` runs the `sim-*` tests (the survey's too), before it
lands.

Done when every track of the game agrees with its recording to the recording's end or to its pair's own first
difference (the ground point's ten with M6e step 6), the missions chosen in step 9 agree live, every mission of the
game flies, a flight flown here written as a track replays the same in this program and in the original, and every
flight that was whole stays whole.

## R1: the first version for Windows

Marek, 2026-12-24: a version to hand to a player once M6 is done (its parts e, f and g; M6h is not needed). Windows
11 x64 only; the simulator without the menu (`brief.md`: the original's missions started the way `SU27.EXE` starts
`FSIM.LBB`); the player's own SCE 1.5 game required, never shipped.

1. **The version**: a number of the program's own (the window's title, `--version`, the log's first line, the trace's
   head), set in one place by CMake. **Done** (2026-12-25): `--version`, the titles, the version resource of
   `reborn.exe` (`app.md`, `build.md`).
2. **A start without the console**: the game folder asked once in a folder dialog (SDL3's) when none is set, kept in
   `reborn.ini`; a mission or a track chosen in a file dialog when none is given (`*.MIS`, `*.TRK`), the stand-in for
   M9's menu; the game folder's check (`data.md`) said in a message box, not only in the log. **Done**
   (2026-12-25): `app.md` "The start", `platform.md` "The console and the log"; `app-window-start`.
3. **The classic picture filling the screen's height**. **Done** (2026-12-25): the setting `classic-size` (`height` the
   default, `whole` as before), scaled sharply in two passes (`render-classic.md` "The frame presenter").
4. **The package**. **Done** (2026-12-25): `tools/package.sh` makes the zip (`reborn.exe` alone: SDL3 is linked in, no
   `SDL3.dll`; the readme, the licences) (`build.md` "The package").
5. **Checked**: the zip unpacked on a clean Windows 11 (Windows Sandbox) with Marek's game, a demo and a New missions
   track played, a mission flown, F12; the whole gate on the build the zip holds. The joystick is not tried again
   (Marek, 2026-12-25, away from it): his stick worked on 2026-12-23, and the joystick's tests run in the gate. Docs:
   `app.md`, `build.md`.

6. **The outside views' camera moved smoothly by the keys** (Marek, 2026-12-25: into this version, for the first
   impression). **Done** (2026-12-25): the modern picture follows the numpad's steps evenly, classic keeps the original's
   (`scene.md` "The numpad's steps followed"); the zip made again and tested. Without a numpad too, by `,` `/` `;` `.` and
   `=` `-` (`scene.md` "Without a numpad").

Done when Marek takes the zip as the first version.

## R1's video

Marek, 2026-12-25: after R1 and before the next milestone, a video of the first version on YouTube: the same flight in
classic flat (the whole height) and in the modern picture, compared.

**The order** (Marek, 2026-12-25): first the content, a rough sketch of the proposed shots (very low resolution, 10
pictures a second, one renderer, the flight's sound, no comparison) on which he chooses; then where the old and the new
picture change; only then the final video rendered, **with the flight's sound**.

1. **What is better than the original**, a list where every line is measured or checked: the resolution, the wide
   window, the smooth motion at the display's rate (the original: at most 32 pictures a second), the ground's detail and
   the view distance, antialiasing, the HUD as vectors, and the rest. In `README.md` and in the
   video's description. **Done** (2026-12-25): `video.md`.
2. **The flight**: one of the game's demo tracks or a new one (`--record`) that shows as much of 1's list as it can,
   the smooth motion first; a shortlist with sample pictures, chosen by Marek. **The shortlist made** (2026-12-25,
   six tracks of 124, outside the repository; `video.md` "A flight shown in the video"); the choice waits for Marek.
   **Chosen** (Marek, 2026-12-25): shots from several missions, not one flight whole; `AEROS_D` the main one, `CAS_1` for
   the attack, others where they show something new. Of `KVOTCHUR` nothing after 1:50: its fourth aircraft flies into
   the ground at 1:56, as in the original (`verification.md`), which looks like a fault to a viewer.
3. **Two videos of it**, not captured from the screen: each video frame drawn at its own exact time (60 a second, or
   as chosen), written to disk however long it takes, so nothing stutters and the two agree frame by frame; the sound
   from the same flight. The modern one by the smooth motion between the steps, classic flat at the original's pace.
   **Done** (2026-12-25): `reborn --video`, `tools/video` (`app.md` "The flight's video", `video.md` "The encoder").
   The first sketch refused by Marek (2026-12-25): no story, one aircraft type. **The content now**: one mission with a
   beginning and an end, `T_DSHIP` (the take-off at dawn, the A-50 shot down, the ships, the fight with MiG-27 and
   MiG-23, the landing with the brake parachutes, the shelter), 22 shots, about 4 minutes; in place of 2's several
   missions. The text sent to him; the second sketch after his yes.
4. **The comparison**: Marek's idea, a vertical line that moves from side to side, classic on its left and modern on
   its right; made whole by a script from the two videos, so that Marek edits nothing.
   **Labels** (Marek, 2026-12-25): whenever both pictures are shown, a small one at the top of each side says what it is,
   readable on a phone, not large, clear of the HUD and the status line. Each label belongs to its own picture: the line
   covers and uncovers it together with the picture, so that none stays over the other one. Not "Original game": the left side is this program's classic flat (its 3D world the
   original's pixel for pixel), not the original program; "Classic look" and "Modern look".
   **The pace** (Marek, 2026-12-25): the new picture is what is shown; the old one only in a few shots. Such a shot is
   calm: about 3 s and more in one picture, the line's passage of about 4.5 s, then some seconds in the other before the
   next cut. In some shots the line stands in the middle for about 5 s, classic on the left and modern on the right.
   No shot shorter than about 8 s. The second sketch's content is right (Marek: "100x better"); the third has these.
   **The take-off** (Marek, 2026-12-25): after the cockpit, from outside and from a standstill, where the smooth motion
   shows best: modern first, the run begins, the line comes to the middle and stands there while both run side by side
   and the aircraft leaves the ground, then the passage is finished to the modern picture. The shots with the line are
   drawn at 60 pictures a second in the sketch too: at 10 the difference cannot be seen.
   **The markings and the camera** (Marek, 2026-12-25): no flags of real countries against each other, one colour a
   side (`--side-marks colours`). The camera smooth in every outside shot: the track's own turns are taps 5 to 7 a
   second, which the usual easing leaves as stops; `--outside-ease 300` makes one motion of them (a turn of 40 steps:
   39 stops before, none after). **The full quality rendered** from the third sketch with these (2026-12-25: 2560 x 1440
   at 60 a second, 290.4 s, 1.1 GB) and **taken by Marek** (2026-12-25), with the thumbnail (`OFAB-250` at 0:21,
   the take-off, half classic, half modern), the texts for YouTube (no links: he cannot have them there) and for the
   release, the readme for those who come from the video. **Done** (2026-12-25): the release 0.1.0 and
   the video published by Marek, its link in `README.md`.
5. **A sketch first** (Marek, 2026-12-25): the whole comparison in a low resolution and at a low frame rate, quick to
   make, on which the cuts, the line's movement and the timing are settled with Marek; the full quality is rendered only
   after Marek approves the sketch. The same script and the same flight make both, and every cut and move is written in
   seconds of the flight, not in frames, so that it falls at the same moment in both. The sketch does not show the
   smooth motion: a few seconds of it are rendered in full quality beside the sketch.
6. **The camera by the keys in the comparison** (Marek, 2026-12-25): a part of the flight in F2 with the camera turned
   and zoomed by the numpad (`--keys`), so that the line shows the original's steps on its left and the smooth camera
   (R1 step 6) on its right.

Done when Marek takes the videos and the description. What comes next is decided after it.

## Later, each with its own plan

**The order** (Marek, 2026-12-25; the numbers are names, not the order): M7, M10 the network game, the controls on
Symbian, M9 the start menu and the mission editor, Android (before the rest of M8 since 2026-12-26), the rest of M8,
then the last line's.

- **M7: the Mac, then the iPad and the iPhone**: its own plan `m7-apple-plan.md`; built, flown and checked on the
  Mac, an iPad Pro and an iPhone 15 Plus (2026-12-25). Left: a real gamepad, and what only Marek's hands can try on the Mac.
- **M10: the network game**. Not built: the reader walks past a track's packets and refuses a recorded network game
  (`mission.md`), the settings give the callsign (`data.md`). The original's (**read**; a game of two on one computer
  **verified** 2026-12-15): up to 16 players, one of them the host, over UDP (port 10325) or IPX; every computer
  simulates its own objects, the host the AI aircraft and the ground units too, and sends their states; the others'
  copies are run on by the packets' lag. Here the same protocol over UDP, IPX left out, so that the original itself can
  be the other player. Checked by two flights in one test over a network the test makes (late, lost and swapped
  packets), two windows on one computer, a game with the original there, then Windows with the Mac and the iPad.
- **The controls on Symbian** (M8's first part): built (2026-12-26): a mission flown in the player by the E7's keyboard
  and by fingers (`player.md` "Flying"), checked on the desktop, in EKA2L1 and by a flight by fingers on the E7. Put
  aside by Marek the same day: on the E7 it is slow and lags (about 7 pictures a second), and it was a side trip.
  Not tried: the E7's keyboard, the gun on the phone, the 808.
  **To make it faster, when Symbian is taken up again** (Marek, 2026-12-26; all of Symbian is low priority). Both builds
  are optimised for speed but compiled for the least processor; none of the three is tried or measured yet, each is
  measured alone on the E7 (pictures a second of the same flight):
  1. ARM instructions in place of Thumb (`-mthumb`) for the drawing and the simulation: larger code, faster loops.
  2. The processor's own set, ARMv6 (the E7's is an ARM11), in place of `-march=armv5t`.
  3. Its floating-point unit in place of `-mfloat-abi=soft`, where the system lets a program use it; the flights then
     compared with the PC's again, step by step.
- **M9: the start menu and the mission editor.** Marek, 2026-12-25: first of all what comes up when the game starts and
  where the flight is started from, on every device (perhaps with the settings; on the iPhone and Symbian probably a
  simpler one), and a flight ends there; then a whole mission editor, on Windows, the Mac and the iPad only, made for
  fingers too. In the original both are one window (`SU27.EXE`). **Before anything of it is designed or built** what
  others made is looked through: the community's tools (the mission managers, the payload editor, the merger, the
  random missions, the campaigns, and whether anyone made an editor with a map; the start:
  <https://www.tales-from-darkenedroom.com/post/su-27-flanker-part-4-tool-assisted-flanking>), and the menus, the
  settings and the editors of Flanker 2.5 and DCS World; Marek chooses what this one takes over (ideas only, no code
  and no pictures of theirs). Then the menu, the original editor's behaviour mapped, the editor; after it the
  joystick's modern devices (the hat, the buttons past four, a calibration of the program's own; M6f step 4).
- M8 (low priority, Marek 2026-12-26): Symbian: the native platform backend on the toolchain M0 chose; the E7 first, then the 808, N8 and X7 with
  touch; the budgets checked on the whole flight.
- **Android, the tablet and the phone**: its own plan `android-plan.md`; the next step after M10, the controls on Symbian
  and M9 (Marek, 2026-12-26). In the emulator first, then on Marek's tablet; no phone at hand. Steps 1 and 2 begun
  2026-12-26, when the controls on Symbian were put aside; its step 3 waits for M10 in `main`.
- The fixes of the original's simulation bugs as options; videos; help.
