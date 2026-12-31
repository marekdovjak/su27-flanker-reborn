# Performance: how fast it is, measured

## Overview

The times measured on every device the program was tried on, each with its date, its device and how it was measured: the
simulation's step, the renderers' pictures, the menu and the editor. A number holds for its day and its version; a later
one beside it says what changed. How a time is taken: `--frame-times` (`app.md` "The command line"), the headless program's
`--time` (`build.md` "Building for Symbian").

## Scope

Owns: the reference machines, the budgets as they are checked, the measured times. Does not own: how the budgets were
set (`architecture.md` "The budgets"), whether the results are right (`verification.md`), what makes a renderer fast
(`render-modern.md`, `render-classic.md`, `render-gl.md`), what a phone's driver wants (`player.md`), the settings chosen
from these numbers (`app.md` "The settings", `menu.md` "The settings").

## Key Files

- `tools/smooth-measure/` — the smooth motion measured on a recorded flight's steps against the truth between them
  ("Smooth motion").

## What is measured

- **Reference machines**: the slowest target phone (an ARM11 at 680 MHz), a faster one (1.3 GHz), a Windows PC.
- **Measured**: the time of one 1/16 s step of the simulation (the worst over a flight, headless), the frame time of
  each renderer, the peak memory.
- **Budgets** for the phones are set in M0 from measurements there and checked at M3, M4, M6 and M8: the simulation's
  step within a quarter of its 62.5 ms (15.6 ms, `architecture.md` "The budgets"), in a thread with 256 KB of stack
  and a heap of up to 64 MB.

## The phones with Symbian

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
  beside the simulation's 8 MB). Classic flat as the player draws it: the next point.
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
  one program for every kind of ground (`player.md` "What the E7's and the X7's driver wants").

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
- **M6a, measured** 2026-12-22 on the 808 (the E7 did not answer that night: "The E7
  measured" below) by the headless program's `--time` (`run-flights.sh`), builds A and B. The reference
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
  No gate hangs on it: Symbian is a hobby here and its budgets hold nothing up (`decisions.md` 2026-12-31).
  The heap at most 30.7 MB, with pictures.
- **M6b step 11, `T_DSHIP` measured** 2026-12-23 (no phone: the E7 and the 808 to come) by the headless program's
  `--time`: the whole track (26,206 steps; the AWACS, ten aircraft's air combat, two ships) on this PC in 0.13 s, on
  average 0.005 ms a step, its slowest 0.49 to 0.72 ms, in step 3,905 with MSVC x64 Release (three runs) and Clang on
  Linux, 3,189 with GCC. In EKA2L1 (`run-flights.sh`, to step 7,156, the track's `until` then; it is compared whole since): the slowest again step 3,905, 2.7 ms with A and
  1.9 ms with B, on average 0.10 and 0.11 ms; the `TB_VS_MB` tracks there 0.07 to 0.24 ms a step on average, their
  slowest 4 to 114 ms (the emulator's pauses, not a measure of the phones). The phones' worst step of `T_DSHIP`: to be
  measured with `--phone`.

## Smooth motion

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
  steps). **After a hitch** (`--hitch <ms>@<s>`: the loop stands so long; **measured** 2026-12-31, 144 Hz, prediction,
  both pacings): the picture's moment ran ahead of the wall clock for a frame and then stood until that caught up,
  for a hitch of 100, 200 and 260 ms 72, 169 and 231 ms ahead and 9, 23 and 32 refreshes standing; with the frame's
  moment carrying the pacing's lateness 8 to 19 ms and 0 to 2 refreshes. Run from the build folder: `tools\smooth-measure\Release\smooth-measure.exe --game <game> --trace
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

  **The world at 128 Hz and at 256 Hz, modelled** (Marek's candidates 128+128 and 256+256; `--rates` runs them for
  measurements only, `sim.md` "The rates"; the truth sampled at each 1/128 s or 1/256 s step, its velocity the next step's move, as a world stepped so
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
  player and the mission's still objects; measured before M6, so without the AI and the moving objects): 45 µs of the PC's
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

## The modern picture on a PC and the Mac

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

  **The defaults** (`app.md` "The settings") are the highest that hold 144 Hz with room: the 99th percentile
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
- **M9 step 8, three levels of detail** (2026-12-26; the program has no levels, each setting has its own row:
  `menu.md` "The settings"), on the notebook (Intel Iris Xe, GL 3.3 core; Release, `--hidden-window --size 1920x1080 --display-clock 60`,
  MSAA 4x, the flights and controls of M5 step 11, 800 steps in F1). The modern refreshes after the first second, in ms, average / 99th percentile, and the models drawn on average:

  | Level (`ground-distance`, `object-distance`, `detail`) | `T_FREEF` CPU | GPU | models | `T_FTOFF` CPU | GPU | models |
  |---|---|---|---|---|---|---|
  | high (64, 8, 8) | 3.1 / 9.3 | 1.7 / 2.4 | 1,039 | 4.5 / 16.1 | 2.0 / 4.5 | 1,795 |
  | medium (16, 4, 4) | 1.6 / 4.6 | 1.5 / 2.2 | 105 | 3.3 / 6.6 | 1.6 / 2.6 | 1,127 |
  | low (4, 2, 2) | 1.1 / 4.5 | 1.6 / 3.1 | 11 | 1.9 / 3.5 | 1.3 / 2.1 | 350 |

  The slowest refresh was 28 to 44 ms at every level (other programs were running). A hidden window shades no pixel,
  so the GPU's whole cost is **not measured** here: a fullscreen run on the notebook and the iPad are left.

## The tablets and the phones

- **The iPad and the iPhone, measured** 2026-12-25 (the first 26 s each of `T_CAS_1`, `T_FTOFF` and `T_FREEF` flown by scripted
  fingers, the modern picture at 64, 8, 8, as the log counts the refreshes): an iPad Pro with the M4 at 120 Hz misses 30 of
  9,461, the processor's part of a picture 3 ms (at most 4.8) of the 8.3 there are; an iPhone 15 Plus at 60 Hz (2796 x 1290,
  `T_CAS_1` and `T_FTOFF`) 10 of 3,150, 5.6 ms (at most 8.0) of 16.7. Not measured: an older iPad.
- **Android's level of the graphics, measured** 2026-12-27 on Marek's tablet, a HONOR Pad 9 (Adreno 710, OpenGL ES 3.2,
  2560 x 1600, the display at 60 Hz, in a few runs at 90), the package of tests (Release), the cockpit of the track
  `CAS_1.TRK` over a town, `--frame-times`. `ground-distance` is 64; the pictures of the first half second are left out.
  The pictures a second and the GPU's median time, against 16.7 ms. High, Medium and Low, here and below, name sets of the
  settings (`object-distance`, `detail`, `antialiasing`), no choice of the menu; a tablet and a phone begin with Medium's:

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

## The menu, the encyclopedia and the editor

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

## The ground and the towns

- **The whole ground before a flight's first picture** (2026-12-30, `app.md` "A flight in the window"; the desktop PC, a hidden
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

## The hills' relief and the sea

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

## The soft smoke and the shadows on the ground's shape

2026-12-30 (`render-modern.md`), the PC with the RX 6800, Release, a hidden window of 2560 x 1440 with the world in a target of its
own (`render-scale = 99`, so that its pixels are shaded), 4 samples, no limit of pictures, the display clock 60 Hz, the outside
view of tracks of the game; `smoke` and `ground-shadows` both at the same setting, two runs of each, the second in the
other order. The median, ms (the two runs within 0.02):

| | GPU `off` | `soft` | `strong` | CPU `off` | `soft` | `strong` |
|---|---|---|---|---|---|---|
| `CAS_1`, the steps 840 to 905: the smoke over a third of the picture | 0.44 | 0.51 | 0.54 | 0.58 | 0.53 | 0.53 |
| `CAS_3`, 1160 to 1195: fires and columns near by | 0.37 | 0.37 | 0.40 | 0.31 | 0.34 | 0.35 |
| `GATTACK1`, 270 to 320: an explosion | 0.38 | 0.38 | 0.39 | 0.36 | 0.36 | 0.35 |
| `AIR4`, 20 to 400: an airfield, its shadows on the ground | 0.33 | 0.33 | 0.33 | 0.31 | 0.32 | 0.33 |
| `GATTACK4`, 225 to 260: a bridge | 0.38 | 0.37 | 0.37 | 0.22 | 0.24 | 0.23 |

So on a PC neither shows: at most 0.1 ms of the GPU where the smoke fills much of the picture, and hundredths of a
millisecond of the processor for the shadows. `off` is the program before it, in time as in every pixel. A shadow's faces of the
ground take 0.005 ms to find, 0.16 ms where the map's blocks are read for it first. A hidden window's times compare the
settings, they are not a fullscreen flight's. **Not measured**: a tablet, a phone, the Mac; the sea costs the Android
tablet about ten times what it costs the notebook (above), and the smoke over the whole picture may too.

## The clouds and the flames

2026-12-31 (`render-modern.md`), the same PC and settings but for the world's own target (none here): the outside view of two
tracks from their beginning, 6,300 and 11,600 pictures, `smoke` alone changed, two runs of each in turns. The median and the
99th percentile, ms (the medians of the two runs within 0.06):

| | GPU `off` | `soft` | `strong` | CPU `off` | `soft` | `strong` |
|---|---|---|---|---|---|---|
| `SWEEP96` | 1.15 / 1.55 | 0.36 / 0.54 | 0.36 / 0.53 | 1.08 / 1.30 | 0.63 / 0.85 | 0.62 / 0.83 |
| `INTERCEP` | 1.18 / 1.85 | 0.34 / 0.92 | 0.34 / 0.90 | 1.15 / 1.46 | 0.69 / 1.11 | 0.68 / 1.01 |

So under a layer of clouds the soft ones are the cheaper: with `off` each cloud is a model of the original (some 3,470 models a
picture in place of 720 to 950), to four times the original's distance. On this PC neither is felt. **Not measured**: a tablet,
a phone and the Mac, where `off` under clouds may be the slow one.
