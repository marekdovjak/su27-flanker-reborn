# The roadmap

What is still to do, milestone by milestone; each ends with something to run. A milestone gets its detail (and a plan
of its own) when it comes. What was learned goes into `.claude/docs`, never here. Design:
`.claude/docs/architecture.md`; checks and the gate of each stage: `.claude/docs/verification.md`.

## Now

- **Next, in this order** (Marek, 2026-12-30: of all that is left only these interest him now):
  1. The original's mistakes put right as options: eight built, off, by `--corrections` (`corrections.md`). Measured: a
     player hardly notices any, so no setting in the menu unless he wants one (`decisions.md` "Waiting for Marek"), and
     no more of them are looked for.
  2. Soft smoke and explosions in the modern picture (E17, "The modern picture's extras").
  3. The shadows on the ground's shape (E11): laid on the meshes first; real shadows only after that.

  2 and 3 are a new look: into `main` only after he has seen it and said yes; never on Symbian.
- **Put off by that** (the order of 2026-12-29), each in a session and on a branch of its own:
  1. Android: the blackout's pictures and the package for a player are built (2026-12-29); on Marek's tablet since
     that evening and measured there; left: step 10 (`android-plan.md`).
  2. The releases 0.5.0 and 0.5.1 for Windows and the Mac: 2026-12-30 (`decisions.md`).
  3. The controls assigned by the player: built (2026-12-30); left by hand: a real gamepad in the table, the Mac
     (`controls-plan.md`).
  4. The mission editor: several things selected by a box (`m9-editor-plan.md`, step 15).
  5. Android's Visual Studio solution (`android-plan.md`, step 11).

  Done since: the relief, the sea (E1 and E3, "The modern picture's extras") and the graphics' settings in a flight, all in
  `main` with Marek's yes (2026-12-29 and 2026-12-30). A new look comes into `main` only after he has seen it and said yes.

  Beside it Marek tries by hand what is built: done on the iPad and the iPhone (2026-12-29); left: the Android tablet with
  its new package (the editor, sharing: `sharing-plan.md`), what is left on the Mac, a real gamepad.
- **M9** is done (2026-12-29); its small open points: `m9-editor-plan.md` "Status".
- **Left from what is done**:
  - The towns' speed (2026-12-30, in `main`; `verification.md` "The trees as one mesh"): measured on the PC alone. Compare
    the version before it (`a9601340`) with it on an iPad and on the Android tablet over a town (`CAS_1.TRK`, the steps 30 to
    199); there also `kSmallDraw` at about 510 against 300 (`GatheredObjects.h`: the nearest trees have up to 505 corners and are
    drawn by themselves now). On the Mac the whole ground before a flight's first picture: how long it takes.
  - Single stalls of 100 to 210 ms in some hidden runs, before and after it, none fullscreen: the cause is not known.
  - The Nokia 808: the flights and pictures of M6b to M6f there, with `T_DSHIP`'s worst step (`verification.md`
    "Performance"); every other platform has them.
  - A run on an N8 (Symbian Anna) once Marek has the phone; B leaving out of system code; A on Linux, without the VM.
  - EKA2L1's stall while the demo-track player runs (`player.md`).
- **M6h, put off** (Marek, 2026-12-26; an idea, nothing is built until he says): the world's rate, the player and the world
  at 128+128 or 256+256 steps a second, every quantity a step scaled to the step's length (`sim.md` "The rates"), the
  original's 128+16 the default, a gate of its own (no recordings of the original at those rates).
  Also a key that switches the simulation's style during a flight (Marek, 2026-12-20): at a step's boundary, the
  state kept and every quantity a step rescaled to the new step's length; the moment and the new rates written
  into the flight's own track so a replay switches at the same step (such a track no longer plays in the original).

## Done

One line a milestone; what was learned is in the docs named, the decisions in `decisions.md`. The steps as they were
written and closed: `git show f26c2b3:.claude/plans/roadmap-plan.md`.

| Milestone | Done | Docs |
|---|---|---|
| M0: the Symbian question (toolchains A and B, the phones' budgets) | 2026-12-18 | `architecture.md` "Building for Symbian" |
| M1: the skeleton: the build, `core`, the window, the local check | 2026-12-18 | `build.md`, `core.md`, `app.md` |
| M2: the game's data, the trace, the reference flights | 2026-12-19 | `data.md`, `lbb.md`, `pictures.md`, `trace.md`, `verification.md` |
| M3: the headless simulation: the player's flight the original's at every step | 2026-12-19 | `sim.md`, `flight-model.md`, `mission.md`, `map.md` |
| M4: classic flat: the 3D world the original's pixel for pixel | 2026-12-20 | `render-classic.md`, `frames.md`, `scene.md`, `models.md` |
| M5: the modern renderer, 144 Hz, F12 | 2026-12-21 | `render-modern.md`, `render-gl.md` |
| Small steps after M5: the engine's sound, the outside views by mouse and touch; the demo-track player on Symbian | 2026-12-21 | `audio.md`, `scene.md`, `player.md` |
| M6a: the world, its objects, the AI aircraft flying their routes | 2026-12-22 | `sim.md`, `scene.md` |
| M6b: the computer's opponents | 2026-12-23 | `ai.md` |
| M6c: avionics and weapons, with the hits on the ground | 2026-12-22 | `avionics.md`, `weapons.md` |
| M6d: aircraft hit and destroyed, the seat, the debriefing | 2026-12-22 | `weapons.md`, `debriefing.md` |
| M6e: the cockpit's instruments, the views F3 to F11, the mirrors | 2026-12-24 | `scene.md`, `render-modern.md` |
| M6f: the joystick and classic smooth | 2026-12-25 | `sim.md` "The joystick", `render-classic.md` |
| M6g: every track and mission of the game, our own flights as tracks | 2026-12-25 | `verification.md` "M6g's survey", `mission.md` |
| R1: the first version for Windows (0.1.0), and R1's video | 2026-12-25 | `app.md` "The start", `build.md` "The package", `video.md` |
| R2: 0.2.0, the Mac, the gamepad and the touch controls | 2026-12-25 | `build.md` "The package", `gamepad.md`, `touch.md` |
| R3: 0.3.0, the start menu, the network game and the mission editor's first part | 2026-12-26 | `menu.md`, `network.md`, `mission-editor.md` |
| R4: 0.4.0, the mission editor | 2026-12-26 | `mission-editor.md` |
| R5: 0.4.1, the debriefing's page, the encyclopedia, games on the home network found, the night's lights | 2026-12-27 | `menu.md`, `encyclopedia.md`, `network.md`, `render-modern.md` |
| R6: 0.4.2, missions and recordings shared and received, the page GRAPHICS | 2026-12-27 | `sharing.md`, `menu.md` |
| R7: 0.5.0, the controls assigned, the pause's menu, the graphics in a flight, the hills and the sea | 2026-12-30 | `controls.md`, `menu.md`, `render-modern.md` |
| R8: 0.5.1, the modern picture smooth and whole over the towns | 2026-12-30 | `render-modern.md`, `verification.md` |

## The modern picture's extras: optional

**Done** (2026-12-26): E4, E2, E6 and E5's scale (E6 and E5 in `main` since 2026-12-27, after 0.4.2). After them, in a
session of its own, E3 and E1 (of E1 only what the ground's light has not yet: `render-modern.md`).

Common remaster features and other ideas, each picture-only (no trace moves; the ground's drawn shape stays the
simulation's, so finer ground only in its look, never its height), from the original's data only (anything new made by
this program's own code: generated, not drawn by hand or taken from elsewhere), on the ES 2.0 base with any extra
optional per platform. Value for the player, cost of the work, risk; Marek chooses which and in what order
(`decisions.md` 2026-12-20 and 2026-12-26); the others later.

| # | What | Value | Cost | Risk |
|---|---|---|---|---|
| E1 | **The relief lit by the sun**: the meshes' normals smoothed over the tiles' edges, lit by the time of day's sun and ambient (dawn's long light on the hills), the shape unchanged. Done: the far hills' colours (2026-12-27); the setting `hill-relief` in three strengths (2026-12-29, liked by Marek on his iPad; `fine` costs the Android tablet 1.1 ms and stays in every level of the graphics; no phone is measured; the default is `smooth`, Marek's choice) | high: the hills read at once | low | low |
| E2 | **Lights at night**: the light points, the runways' and the objects' lamps as small round points that keep their size far away; stars in a night sky (generated). Done 2026-12-26, the glow around the lamps taken out 2026-12-27 (`render-modern.md` "The night's lights") | high at dusk and night | low | low: too bright, a setting |
| E3 | **Water**: the sea's styles drawn with the sun's glint and the sky's colour by the angle (Fresnel), small waves from generated normals. Done 2026-12-29: the setting `sea` in three strengths, `soft` by default (`render-modern.md` "The sea"); on the Android tablet `soft` costs the GPU 2.8 ms and `strong` 4.5 with 60 pictures a second kept, the iPad keeps 120 (2026-12-30); left: the levels of the graphics | high: much of the map is sea | medium | low: which styles are sea is checked in the data |
| E4 | **Frame pacing for 144+ Hz and VRR** (G-Sync, FreeSync). Done 2026-12-26: the limit of pictures a second (`app.md` "The pictures' pace"); not tried on a display of a variable rate. Showing through DXGI left out: a large change | high on such displays | low to medium | low |
| E5 | **A render scale and a fixed resolution**: drawn at a share of the window's pixels (weak GPUs, 4K) or at a fixed size scaled by whole factors with square pixels and bars; screenshots at full or larger resolution (a key, PNG). The scale done 2026-12-26 (`render-modern.md` "The render scale"); the fixed resolution and the larger screenshots not begun | medium | low | low |
| E6 | **No popping**: the models' levels and the ground's tiles faded in over a few refreshes (dithered, ES 2.0) instead of switching. Done 2026-12-26 (`render-modern.md` "The fade") | medium | medium | low |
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

## Later, each with its own plan

**The order** (Marek, 2026-12-25; the numbers are names, not the order): M7, M10 the network game, the controls on
Symbian, M9 the start menu and the mission editor, Android (before the rest of M8 since 2026-12-26), the rest of M8,
then the last line's.

- **M7: the Mac, then the iPad and the iPhone**: its own plan `m7-apple-plan.md`; built, flown and checked on the
  Mac, an iPad Pro and an iPhone 15 Plus (2026-12-25). Left: a real gamepad, and what only Marek's hands can try on the Mac.
- **M10: the network game**: its own plan `m10-network-plan.md`; built and checked on one computer, with the original
  too, and by hand at home (2026-12-26). The original's (**read**; a game of two on one computer
  **verified** 2026-12-15): up to 16 players, one of them the host, over UDP (port 10325) or IPX; every computer
  simulates its own objects, the host the AI aircraft and the ground units too, and sends their states; the others'
  copies are run on by the packets' lag. Here the same protocol over UDP, IPX left out, so that the original itself can
  be the other player. Checked by two flights in one test over a network the test makes (late, lost and swapped
  packets), two windows on one computer, a game with the original there, then Windows with the Mac and the iPad.
- **The controls on Symbian** (M8's first part): built (2026-12-26): a mission flown in the player by the E7's keyboard
  and by fingers (`player.md` "Flying"), checked on the desktop, in EKA2L1 and by a flight by fingers on the E7. Made
  fast 2026-12-28 (the processor's own instructions, the drawing's loops, the picture shown by the graphics chip): 32
  pictures a second on the E7 and the 808, 7 and 13 before (`verification.md` "Performance").
  Not tried: the E7's keyboard by hand, the gun on the phone.
  - **Next, in a session of its own (Marek, 2026-12-28)**: `symbian-menu-plan.md`: first the game's menu on the phones,
    then the picture drawn at their own 480 x 360 at once.
  - **The flight in the modern look by the graphics chip** (Marek, 2026-12-28): built and the player's default
    (2026-12-29), at the original's pace on six phones (E7, X7, 808, N8, E6, 701), with the sound, the phones' keyboards and
    volume keys (`symbian-modern-plan.md`); the keyboards tried by hand are left.
- **M9: the start menu and the mission editor**: its own plan `m9-editor-plan.md`. Marek, 2026-12-25: what comes up when
  the game starts and where a flight is started from, on every device, and a flight ends there; then a whole mission
  editor, on Windows, the Mac and the iPad only, made for fingers too. In the original both are one window (`SU27.EXE`).
  What others made was looked through first (2026-12-26: the community's tools, Flanker 2.0 and 2.5, DCS World; ideas
  only, no code and no pictures of theirs). After it the joystick's modern devices (the hat, the buttons past four, a
  calibration of the program's own; M6f step 4).
- M8 (low priority, Marek 2026-12-26): Symbian: the native platform backend on the toolchain M0 chose; the E7 first, then the 808, N8 and X7 with
  touch; the budgets checked on the whole flight.
- **Android, the tablet and the phone**: its own plan `android-plan.md`; the next step after M10, the controls on Symbian
  and M9 (Marek, 2026-12-26). In the emulator first, then on Marek's tablet; no phone at hand. Steps 1 and 2 begun
  2026-12-26, when the controls on Symbian were put aside; its step 3 waits for M10 in `main`.
- **A Visual Studio solution for Symbian** (Marek's idea, 2026-12-26; low priority as all of Symbian), its own as
  Android's (`android-plan.md` step 11). `../symbian-vs-devkit` builds with GCC 14.2 on Windows and debugs by F5 on the
  E7 and the 808 through CODA (its readme; in EKA2L1 without single step). To find out: whether the player builds with it.
- **Sharing missions and recordings** (Marek's idea, 2026-12-26: more important than the modern picture's extras;
  confirmed and begun 2026-12-27): one button SHARE at a mission and at a recording, the same everywhere, in three parts:
  at home over the network, by the system's own sharing, received as a file. The plan: `sharing-plan.md`.
- The fixes of the original's simulation bugs as options; videos; help.
