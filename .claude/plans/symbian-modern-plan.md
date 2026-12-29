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
- Open: 6, the phones: how many pictures a second, whether their drivers take every program.

## What holds for all steps

- **Who draws what is said plainly**: the simulation, the 2D list (what the HUD and the instruments show) and the touch
  controls' shapes are made by the processor; the world, the cockpit, the HUD, the instruments and the controls are
  drawn by the chip. Classic flat (all by the processor) stays in the player until the modern flight runs on the real
  phones.
- **Symbian never bends the engine**: an option with the old behaviour as its default is fine; every other platform's
  picture stays the same to the pixel (`reborn_gl_tests`, the pictures of `reborn`, before and after).
- **The simulation is not touched**: the traces stay the same.
- **Only EKA2L1** until the cause of the chip's hang on the real phones is known (`symbian-menu-plan.md`'s session looks
  for it); its times are not the phones'.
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

## The programs a phone's driver has not seen

The 808's chip stops for good at one thing found so far: the ground's vertex shader reading the fourth number of
`normalStyle` beside its other attributes (`player.md` "The live background"; taken out in 7aba343, which this branch has).
Reads of a uniform array by a number the shader works out are not it: the menu's scene draws there with them. Read
through on 2026-12-29, the shaders as Symbian builds them (`REBORN_SMOOTH_ALONE`):

| Program (its attributes) | A uniform array read by a worked-out number | Fourth numbers of attributes | Drawn on the 808 |
|---|---|---|---|
| the ground (`place normalStyle colours centre corner`) | `farStyles`, `shades`, `patternShare` | `place`, `centre` | in the menu's scene |
| the models (`position normal plane colours extra`) | `entries`, `shares` | `plane`, `colours` | in the menu's scene |
| the gathered objects (`position shades`) | none | none | in the menu's scene |
| the sky's bands (`position colour colour2 rows`) | none | `rows` | in the menu's scene |
| the stars (`direction kind`), the lamps and the marks (`position info`), the smoke (`position info across`) | none (the smoke's `patterns` are the flat look's alone) | none | not yet known |
| the sun and the mirrors (`position texel`) | none | none | no |
| the overlay: lines (`position local extent`), glyphs (`position texel`), the atlas's (`position`), the cockpit's pictures plain and made smaller (`position spot`), the pictures kept (`position texel`) | none | none | no |
| the touch controls (`position place edge fill line`) | none | `place`, `fill`, `line`, handed on whole | no |

So no shader of the flight needs a change for what is known. Why the driver stops is not known, so each program is
first drawn on the phone with `User\first-draws.txt` on the card (`player.md` "The first draws").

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
6. **On the phones** when their hang is solved: the 808 first (its driver is the strictest), then the E7 and the X7.
   *Check*: first with `User\first-draws.txt` on the card ("The programs a phone's driver has not seen"): a recording by
   day, one by night, a mission; then without it a recording, a mission; in the log `player.orders=`, `player.chip=`, `player.picture=` and
   the pictures a second in `player.played=`; the head turned to the mirrors (the most draws); a flight after a flight.
   Short of 30 a second: the mirrors off, a shorter reach, then the draws of the 2D.
