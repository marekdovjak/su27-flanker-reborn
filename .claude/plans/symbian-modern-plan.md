# Symbian: the flight in the modern look, by the graphics chip

The flight on the Nokia E7, X7 and 808 drawn by the modern renderer on the phone's graphics chip (OpenGL ES 2.0), not
by classic flat on its processor (Marek, 2026-12-28). What is still to do and how each step is checked; what is learned
goes into the docs (`player.md`, `render-modern.md`, `render-gl.md`), what is done gets one or two lines here.

## Status
_Last updated: 2026-12-29_

- The plan written. The menu's live scene (`symbian-menu-plan.md`, a session of its own) brings the modern renderer's
  smooth world on these phones; this plan starts from its commit.
- 1 and 2 (2026-12-28): the world and all the 2D by the chip; in EKA2L1 the held pictures of seven recordings are the PC's
  modern ones (`player.md` "The modern look", "Checking it"). The map's page stays classic flat's picture, as everywhere.
- 3 to 5 (2026-12-29): the controls, the menu's flights, the phones' own page GRAPHICS, a picture's times in the log; the
  modern look is the default, `--renderer classic` in `player.txt` the other.
- 6 on the 808 (2026-12-29): every program drawn, no stop; 31 to 32 pictures a second on its lit screen
  (`verification.md` "Performance", `player.md` "What the 808's driver wants"), its screen looked at in pictures.
- 6 on the E7 and the X7 (2026-12-29): every program drawn, no stop; the chip's 32 MB held (the ground's corners packed,
  smaller textures), the cockpit's and the sky's faults corrected; 12 to 16 pictures a second (`player.md` "What the E7's
  and the X7's driver wants").
- 7 (2026-12-29): the cause measured ("The speed on the E7 and the X7"), the picture's own work and its sending cut:
  31 to 32 pictures a second on the E7 and the X7, the pacing's most (`verification.md` "Performance").
- 8 (2026-12-29): pictures between the simulation's frames, nothing drawn under the cockpit, the cells' objects tried sooner:
  38 to 48 pictures a second on both ("After"). What has a picture of its own first and the cockpit's tiles
  are on everywhere: on this PC the renderer's CPU time is about half (`verification.md` "Performance"), the pictures the same.
- 9 (2026-12-29): three faults seen by Marek put right: the garbled cockpit that stopped the 808 (`player.md` "What the 808's driver
  wants"), a hill drawn over the aircraft on the E7 and the X7 (`render-modern.md` "The camera"), and on every platform the
  vapour over the wings that cut a hole into the aircraft (`render-modern.md` "The objects"). The depth drawn between the
  passes costs the E7 and the X7 2 to 4 ms a picture against the one they shared: 34 to 38 pictures a second.
- 10 (2026-12-29): the least detail by default (Marek), the outside view turned and brought nearer by the fingers as on the
  other platforms; the game on the N8, the E6 and the 701 with no driver's stop, 28 to 46 pictures a second on the first two
  (`verification.md` "Performance"; the 701 since then too).
- 11 (2026-12-29): larger letters in the menu, the pictures at the original's pace, the E6's whole display, the keyboards of the
  E7 and the E6 and one connected (`player.md` "The keyboard").
- 12 (2026-12-29): the sound and the phone's volume keys (`player.md` "The sound").
- Open: the HUD's vertical scale and the horizon's line as lines, not from the atlas (Marek's idea); the phones' keyboards by hand, the mirrors on the E7 and the X7; the 808 with the corrected sky.

## What holds for all steps

- **Who draws what is said plainly**: the simulation, the 2D list (what the HUD and the instruments show) and the touch
  controls' shapes are made by the processor; the world, the cockpit, the HUD, the instruments and the controls are
  drawn by the chip. Classic flat (all by the processor) stays in the player until the modern flight runs on the real
  phones.
- **Symbian never bends the engine**: an option with the old behaviour as its default is fine; every other platform's
  picture stays the same to the pixel (`reborn_gl_tests`, the pictures of `reborn`, before and after).
- **The simulation is not touched**: the traces stay the same.
- **EKA2L1's times are not the phones'**, and a build goes to a phone only after it has run there.
- **All GL in the window's thread** (its context is current there), the simulation in the flight's thread.

## The design

- **A picture's way**: the flight's thread runs the frame and hands over the snapshot, the 2D list and the data; it waits
  until the window's thread has given the chip its draw calls, not until the chip has drawn them, and goes on with the
  next step. Nothing is copied, and the map's blocks, which the ground's meshes are built from, are never read by two
  threads at once. One processor: nothing is lost by the waiting.
- **The 2D list in the original's 640 x 480** (`PictureSize::Full`), as the modern renderer takes it, while classic flat's
  own picture is not drawn (`drawEveryPicture(false)`).
- **The picture**: the world and the cockpit into a texture of 640 x 360 with a depth of its own, shown turned as the
  window lies; the controls over it.
- **The smallest programs**: at 640 x 360 the cockpit's pictures are made smaller, never larger, so the shader that
  smooths them large is never used there. A program without it, made for all; the large one only when a picture is
  drawn larger than its own size.

## The programs a phone's driver has seen

The 808's chip stops for good at one thing found: the ground's vertex shader reading the fourth number of
`normalStyle` beside its other attributes (`player.md` "The live background"; taken out in 7aba343, which this branch has).
Reads of a uniform array by a number the shader works out are not it: the menu's scene draws there with them. The
shaders as Symbian builds them (`REBORN_SMOOTH_ALONE`), all drawn on the 808, the E7 and the X7 on 2026-12-29:

| Program (its attributes) | A uniform array read by a worked-out number | Fourth numbers of attributes | Drawn on all three |
|---|---|---|---|
| the ground (`place normalStyle colours centre corner`) | `farStyles`, `shades`, `patternShare` | `place`, `centre` | yes |
| the models (`position normal plane colours extra`) | `entries`, `shares` | `plane`, `colours` | yes |
| the gathered objects (`position shades`) | none | none | yes |
| the sky's bands (`position colour colour2 rows`) | none | `rows` | yes |
| the stars (`direction kind`), the lamps and the marks (`position info`), the smoke (`position info across`) | none (the smoke's `patterns` are the flat look's alone) | none | yes |
| the sun and the mirrors (`position texel`) | none | none | yes |
| the overlay: lines (`position local extent`), glyphs (`position texel`), the atlas's (`position`), the cockpit's pictures plain and made smaller (`position spot`), the pictures kept (`position texel`) | none | none | yes |
| the overlay: the cockpit's pictures' colours for the two steps (`position spot`) | none | none | E7 and X7 yes; **the 808's chip stopped for good at the two steps** |
| the touch controls (`position place edge fill line`) | none | `place`, `fill`, `line`, handed on whole | yes |

Why the driver stops is not known, so on another phone each program is first drawn with `User\first-draws.txt` on the card
(`player.md` "The first draws").

## Steps

1. **The world in the flight**: the modern renderer made in the window's thread at a flight's start, given back at its
   end; the views F1 to F9 without the 2D. Models and ground made within a budget. *Check*: a mission and a recording
   in EKA2L1; the held picture of `--pacing steps` beside the PC's modern one of the same step.
2. **The 2D over it**: the cockpit, the instruments, the HUD, the mirrors and the radar's screen, the map and the clock, the
   outside views' status line. A smaller atlas; no stop at a change of the light. *Check*: every view beside the PC's.
3. **The controls and the keys**: `render/touch` over it; a flight after a flight, the menu after a flight, the memory
   given back. *Check*: `run-flight.sh` and `run-menu.sh` in the modern look, the traces the PC's.
4. **The phones' own settings**: the render scale, the reach, the detail; no smoothing of edges (Marek). The time of a
   picture in its parts in the log, on the processor and on the chip. The aim: 30 pictures a second.
5. **The modern look by default**, classic flat by a word of `player.txt`. *Check*: both compilers, the whole suite.
6. **On the phones**: the 808 (its driver is the strictest; done but for a flight by fingers), then the E7 and the X7.
   *Check*: first with `User\first-draws.txt` on the card ("The programs a phone's driver has seen"): a recording by
   day, one by night, a mission; then without it a recording, a mission; in the log `player.orders=`, `player.chip=`, `player.picture=` and
   the pictures a second in `player.played=`; the head turned to the mirrors (the most draws); a flight after a flight.
7. **30 pictures a second on the E7 and the X7** (Marek, 2026-12-29: 13 are choppy). "The speed on the E7 and the X7", below:
   first the trials that say what a picture's time goes into, then the change. *Check*: the same three flights on both phones,
   unlocked; the 808's and every other platform's picture as it is.
8. **As many pictures as the phones can draw** (Marek, 2026-12-29: no upper limit, but no complicated code for a percent):
   pictures between two frames of the simulation by the smooth motion, as in a window; then what of a picture's time is left
   to save. What gives the same picture goes to every platform. *Check*: as 7.

## The speed on the E7 and the X7

### Measured (2026-12-29, build B, both phones lit and unlocked)

Each line is the average of 5 s, once the flight is under way (the first 5 s, with the start's long picture, are 70 to 95 ms).
"A picture" is the time from one to the next. "Orders" is the window's thread giving the chip its orders, waits of the driver
included; "2D" its part. "Chip after" is `glFinish` after the orders at one picture of 64, so what is still queued then, not
what one picture costs. Two depth passes in all.

| Flight, view | Objects, 2D items, draws | A picture, E7 | X7 | Orders (2D), E7 | X7 | Chip after, E7 | X7 |
|---|---|---|---|---|---|---|---|
| `AIR1`, outside, day | 92, 3, 24 | 63 to 67 ms | 77 | 20 (1) to 53 (28) | 60 (32) | 34 to 163 | 38 |
| `AIR1`, the cockpit, day | 103, 85 to 87, 46 | 58 to 63 | 68 | 25 to 27 (3 to 7) | 24 (2) | 149 to 159 | 207 |
| `AIR1`, down at the panel, day | 2, 111 to 113, 43 | 65 to 68 | 67 to 74 | 29 (13) to 54 (39) | 30 (14) to 56 (40) | 68 to 156 | 74 to 157 |
| `PINPOINT`, the cockpit, night | 5 to 8, 66 to 74, 47 to 63 | 65 to 70 | 69 to 77 | 60 to 63 (38 to 44) | 65 to 72 (44 to 53) | 35 to 44 | 27 to 50 |
| `T_FTOFF`, the runway, touch controls | 133, 85, 54 | 74 to 76 | 85 to 88 | 69 (35) | 80 (45) | 24 to 26 | 26 to 36 |

(The view in a line is the one at its end; an interval may hold two.) The menu's live scene: 45 pictures in 5.5 to 5.9 s,
some 125 ms each, with 23 ms of orders. The number of corners a picture draws is not in the log: put it there.

### The trials (2026-12-29, the picture of `AIR1` at step 60 standing, no pacing, 30 pictures each)

The cockpit by day, 46 draws, 17,226 corners. Milliseconds from picture to picture; the middle one where two values are
given as "average (middle)". An average holds one to three pictures of over 100 ms right after a change of the trial. Some of
these pictures stood partly in the outside view (its bench began before the cockpit's), so only values beside each other compare.

| Trial | E7 | X7 |
|---|---|---|
| The picture as it was | 65 to 67 (62) | 72 to 78 (63 to 76) |
| Nothing drawn, shown | 17 (the display's 60 Hz) | 20 |
| Nothing drawn, not shown, `glFinish` | 8 | 10 |
| The cockpit alone (the sky under it) | 25 | 26 |
| The cockpit alone, the sky in one colour a corner | 17 | |
| The world alone | 44 (47) | 51 (48) |
| No ground; no sky; no objects | 43; 58; 61 | 50; ; |
| The world's corners without its pixels (16 x 16 cut out) | 38 (36) | 50 (47) |
| The world's upper half alone | 48 (48) | 52 (49) |
| The depth not cleared between the passes | 55 | 62 |
| The sky without its pattern | 58 (51) | |
| The same, the depth not cleared between | 41 (42) | |
| The ground's pixels in one colour | | 62 (52) |
| The same, the depth not cleared between | | 49 (48) |
| The world at half its sides (one more target) | 47 | |
| Straight into the window, no texture | 64 (69 beside it) | 81 (79 beside it) |
| The same, the depth not cleared between | 51 | 56 |
| **All four: the sky's and the ground's simple pixels, no clear between, straight** | **45 (37)** | **41 (33)** |
| The same through the texture | 41 (41) | 46 (47) |
| Uploads in one call; 12 buffers in turn | | 82; 71 |
| Not swapped; the strip left out; the depth thrown away at the end | | 75; 70; 83 |
| The window in the display's own orientation | 67 | 79 |

### The cause

- **The chip works the whole time**: some 55 to 65 ms a picture. Without any pacing the time is the same, and the swap returns
  in 1 ms: neither the frame clock, nor the threads, nor the display holds it.
- **What the chip does for nothing**: the sky's program finds the flat look's pattern at each pixel, also in the smooth look where
  every bit is set (about 10 ms); the depth is cleared twice in the middle of a picture, and a chip that draws in tiles then
  ends its tiles and begins again (about 10 ms, more on the X7); the picture goes through a texture (5 to 14 ms); one long
  program places every kind of the ground's corners (about 11 ms for the world's corners).
- **The driver waits for the chip at every sending** (`glBufferData`, `glBufferSubData`; 42 of 57 ms of orders on the E7), and the
  chip then stands until it is given more: a dozen sendings a picture, whatever their size, 8 to 10 ms more.

### After

The three flights on both phones, unlocked, from picture to picture by 5 s (the first 5 s of step 7, the first 10 of step 8 left
out: the start's picture, and the second 5 s of `PINPOINT` 25 to 29 ms):

| Flight | E7 before | step 7 | step 8 | X7 before | step 7 | step 8 |
|---|---|---|---|---|---|---|
| `AIR1.TRK` | 58 to 68 ms | 31.4 to 34.5 | 20.8 to 24.9 | 65 to 76 | 31.4 to 35.2 | 20.8 to 26.0 |
| `PINPOINT.TRK` | 65 to 70 | 31.4 to 32.2 | 22.8 to 25.8 | 69 to 84 | 31.5 to 32.0 | 23.9 to 26.5 |
| `T_FTOFF.MIS`, the touch controls | 73 to 77 | 31.4 to 32.1 | 24.8 to 25.3 | 85 to 88 | 31.5 to 33.1 | 24.6 to 25.0 |

After step 9 (`verification.md` "Performance"): 26 to 29 ms, with the least detail 19 to 26; on the 808 16.2 to 16.6.
31 ms in step 7 is the simulation's own pacing. The bench's picture (`AIR1`, no pacing; the display's least is 16.7 ms) on the E7 and
the X7: 62 and 76 ms before, 21.2 and 20.9 after step 7, 17.6 and 18.2 after step 8. The processor's part on the X7: `PINPOINT` 18.7 to
14.9 ms, `T_FTOFF` 18.3 to 17.1.

### Left

- Not tried: 16 bits a pixel, a depth of 16 bits.
- Measured and not worth their code: the ground's pixels in one colour (2 ms at most), blending only where a region of the ground
  comes (nothing).
- What is left of a picture: the ground (7.5 ms of the chip on the runway), the lists of the cells' indices (5 ms of the processor by
  night, some 30,000 a picture), the models' parts over an airfield (4 ms).
- Only on the phones, since the picture is another: a
  mirror in turn, the radar screen's camera every second step, the small overlay, the ground in cells (some pixels a shade apart,
  nothing saved on a PC). Since the PC is slower with it: the objects
  gathered (`setGathering`: up to 0.8 ms more of the CPU, the GPU the same). On Marek's Android
  tablet it takes the GPU's time from 9.4 to 5.4 ms (2026-12-29, `verification.md` "The phones' ways of drawing on the tablet"); on for Android since then, and for the
  iPhone, not for the iPad ("The gathering on the iPad and the iPhone" there). The same day an object's parts came all together or none into the list (`render-modern.md` "The objects
  gathered"), fewer draws and more corners from outside: not measured on the phones.
- The menu's live scene: 82 ms a picture on both, 125 before step 7, where the simulation it shows makes one in 62.5. The page's
  shapes sent through standing buffers (`StreamBuffer` in `UiPainter`) changed nothing; what holds it is not measured.
