# scene

## Overview

The picture's side of a flight, between the simulation and the renderers (`architecture.md` "The simulation and the
picture"): which view is shown and where its camera is each picture, the palette the frame shows (the time of day's
day colours, the fade by the player's g, the sun's glare), the cockpit's pictures in the cockpit's light, and the
frame snapshot a renderer draws from. State (M4 step 5): the cockpit view F1 and the outside view F2 with their
cameras, keys and commands, the peek; the palette and the glare; the cockpit's pictures mapped by the time of day's
light; the frame snapshot and the reference frames' inputs written from it. The views' cameras, the time of day and
the palette agree with every recorded reference frame's inputs (**verified** 2026-12-20, "Tests"). Not yet: the other
views F3..F11 (M6e), the padlock and the targets (M6b, M6c), the 2D overlay list (M4 step 7 on), the drawing itself
(`render-classic.md`).

## Scope

Owns: `src/scene/`; the views and their cameras' poses, rectangles and corners; the palette's fade and glare; when
the cockpit's pictures are mapped again; the frame snapshot; the frames' inputs as this code writes them. Does not
own: the time of day's computation and the drawn poses' prediction, which the simulation keeps (`sim.md` "The time of
day", "The drawn poses"), the view keys' way through the key handler (`sim.md` "The keys"), the renderer's camera and
its projection (`render-classic.md`), the pictures' mapping itself (`pictures.md`), the frames' file (`frames.md`).

## Key Files

- `src/scene/Views.h`, `src/scene/Views.cpp` — the views: the subject, the wanted and current view, the cockpit view's
  pan and the outside view's object, their commands, the peek, the camera of each picture.
- `src/scene/ScreenPalette.h`, `src/scene/ScreenPalette.cpp` — the palette's fade and glare, the frame's 256 colours;
  the sun's glare.
- `src/scene/FrameSnapshot.h`, `src/scene/FrameSnapshot.cpp` — the frame snapshot and the reference frames' inputs.
- `src/scene/Scene.h`, `src/scene/Scene.cpp` — the scene of a flight: told of each picture by the frames' loop
  (`sim::PictureListener`), the cockpit's pictures in the cockpit's light.
- `src/scene/CMakeLists.txt` — the target (`build.md`).
- `tests/unit/scene/ViewsTests.cpp` — the cockpit's command and pan, its corners, the fade, the blend, the glare, the
  time of day's cadence and cockpit light, the drawn poses' shift, the view keys (every platform).
- `tests/unit/scene/ReferenceFramesGameTests.cpp` — every reference frame's inputs and palette against a headless
  flight with the scene (the desktop, with the game and the frames).
- `tests/unit/fsimcode/CockpitViewOriginalTests.cpp`, `tests/unit/fsimcode/SunOriginalTests.cpp` — the cockpit
  view's command and the original's once-a-picture sun and palette against the original's own routines (Windows x86).

## A picture

**Read**, and **verified** 2026-12-20 by the reference frames. The original's frame, once a picture:

1. The simulation's steps the time reaches (`sim.md` "The time loop"), then every object with `0x4000` its drawn pose
   predicted (`sim.md` "The drawn poses").
2. **The view** (`Views::frame`): the player followed once its aircraft is placed (F1 the cockpit, the cockpit
   wanted, the player the subject); the subject gone, F1 becomes the outside view (the cockpit no longer wanted) and
   the first object with flag `0x10` the subject (none: nothing drawn); the wanted view entered when it is not the
   current one (the current one left, the eye's height and the g cleared); the current view's camera placed. Its
   drawing writes the eye's height and the g the palette fades by.
3. **The sun** (`sunGlare`): drawn with the scene, it sets the glare: 0 unless the camera's flags show the sun (`2`)
   and the camera is not below the clouds (a cloud layer, and the camera lower than its height + `0x3200`); the sun's
   direction in camera space more than `0x3C23` ahead (about 20 degrees off the axis) gives
   `((ahead - 0x3C23) << 14) / 0x4AA × sunHeight >> 14`.
4. The picture's end (`World::endPicture`, then `ScreenPalette::update`): the time of day's countdown (a refresh at
   every 9th picture, `sim.md`), the palette, the cockpit's pictures when the cockpit's light changed.

The flight's first picture places the view before the first step's picture; the load refreshes the time of day once
(the original's first frame). Headless the frames' loop tells the scene of each picture (`sim::PictureListener`:
`firstPicture`, `picture` after each frame's steps, `pictureEnd`).

## The views

**Read**; the cockpit view's command **verified** 2026-12-20 (2,000,000 calls of the original's, "Tests").

**The keys** (`sim::ViewKeys`, handed on by the key handler, `sim.md` "The keys"):

- F1..F8, F10, F11 (only while the mission allows the view keys): the wanted view becomes the key's (F1 the cockpit
  or, the player gone, the outside view; F2 the outside view); its key again: the view's next object (the cockpit's:
  nothing). F3..F8, F10, F11: **planned** (M6e).
- The numpad (7 8 9 4 5 6 1 2 3 .), numpad * and /, NumLock, F9: the current view's command, the wanted view entered
  first.
- A view key in a played `FM10` track does not switch at once: the next picture enters the wanted view.
- Numpad 0, **the peek**: pressed while F1 is the cockpit, the look and the cockpit's state kept, the cockpit entered
  at once (a view's frame inside the key handler) and its command numpad 0; let go, the view before wanted again (its
  look and state back when it was the cockpit), entered, its command 0.
- The cursor buttons pressed (`,` `/` `;` `.`, or a track's buttons) turn the current view as numpad 4, 6, 8, 2 in the
  player's step (`sim.md` "The pilot's controls"): `AIR1`'s look down at its panel is its cursor's.

**The cockpit view** (F1). Entered: the view's rectangle `FSIM.LBB`'s (`0, 0, 640, 480`), its corners ±10,000 across,
the height `10000 × height / width` scaled by the screen's aspect (`100 / 100`), at the distance `0x43A8`; then its
command 0. Left: the rectangle's bottom `0x1CD` (the status line's top). Its commands (`cockpitLookKey`): 4/6 the pan
across by `0x140`, 8/2 up and down by `0xA0` (with a padlock on: the padlock let go and the pan `0, ±0xA0`), 7 9 1 3
both, 5 ahead, 0 `(0, -0x190)`, . `(0, -0xF0)`, / the padlock let go, * the padlock (**planned**, M6c), 0 and 1 (the
let go) the pan set again; any other key nothing. The pan set (`applyCockpitPan`):

- across within `-0x500..0x500`, up within `-0xF0..0x30C`; across evened to its column (`/ 0x140 × 0x140`), the view's
  bottom `FSIM.LBB`'s for the column (`368, 580, 662, 704, 724`); up below 0: at most `-0xA0` gives `-0xF0` (the
  panel), else 0 (`-0x50` straight ahead gives `-0x59`); up above: evened to `0xA0`; three columns and more across with
  up at most `-0xDC` gives `-0xDC`.
- The cockpit picture's offset `(-across, up)`; the view's bottom the column's + up, at most `0x1E0` (all of it when
  ejected), minus 1.
- The look's heading `across × 0x1555 / 0x500`, its pitch `(up - (0xF0 - 0xB0)) × 0xE8F / 0x30C` (32-bit products;
  `0xB0` the HUD's centre); the fire control's look the same, none ahead while up is at most `0x74` within a column of
  ahead, `0xCC` higher up to `0xE8`; the flag "look away" (8) when the pan is far enough off the front.
- (With a padlock on the pan is evened finer and kept above its floor: **planned**, M6c.)

Its camera each picture: the subject's drawn pose with its axes reordered (axis 0 the aircraft's axis 2, axis 1 its
axis 1 reversed, axis 2 its axis 0), the pilot's eye (`561, 74, 0`, through the player's drawn axes) added unless
ejected, turned by the look's heading and pitch; the g the player's `accel.y` (1 for 0; 2 ejected), the eye's height
the player's drawn height.

**The outside view** (F2). Its object must have flags `0x1010` and not `0x100`; its distance `0x40` (in 1/64 of the
object's kind's radius; the whole kind indexes the kinds here), heading `-0x555`, pitch `0x1C7` at the start. Entered:
the object followed when alive, else the next. The next: a dead or missing object gives the subject (or the list's
first alive), taken when it fits; else the list searched round from the object for one alive that fits (with a Shift:
the right one the player's side, the left one the other's; with the other modifiers the last one found). Its commands:
8/2 the pitch by `0x44` (`0x111` with a modifier) within `±0x1000`, 4/6 the heading by `0x80` (`0x200`), * nearer
(`× 0x3333 >> 14`), / farther (`× 0x5000 >> 14`), NumLock the object let go, F9 the next target (**planned**, M6b), 7 9
1 3 5 a ship's places (**planned**, M6a), the code 1 the object let go, the code 3 the subject; any other key
nothing. Then the least distance (`0x12` a
ship, `0x80` a ground unit, else `0x20`), the direction from the angles (`y = -sin(pitch + 10)`, `x, z = cos, sin
(heading + 4) × -cos(pitch + 10) >> 14`), the distance × the radius at most 96,000 and the offset the direction × it
(64-bit products `>> 14`); a ground unit's camera raised by the radius × `(distance / 6 - 8)`. Each picture: the eye
the object's drawn position less the offset; below `0x20` the pitch is raised (numpad 8) while below `0xE38`; the camera
looks along the direction with up `(0, -0x4000, 0)` (`core::fixed::lookAlong`, flags `0xFF`). A dead object is looked
at for `0x120` steps more (its command 0: from `0x200` of its radius; a lead-guided missile `0x30`: with the weapons,
M6c), then the next; one gone from the list gives the next at once.

## The palette

**Read**; **verified** 2026-12-20 (1,000,000 calls of the original's once-a-picture sun, "Tests").

`ScreenPalette::update`, at each picture's end after the time of day's countdown: with the camera's flag `0x8000`
(the map, the clock) the fixed palette once (**planned**, M6e), nothing else. Else the game's colours again when the
fixed palette was on; the fade level follows its target (the g the view wrote; 0 sets the level to 0): rising, by a
half of the gap above 0 or a sixteenth below, falling by an eighth above 0 or a quarter below; the fade from the level:
none from `-0x100` to `0x380`, towards black up to `0x2666` at `0x480`, towards red down to `-0x2666` at `-0x1C0`.
When the day's colours, the fade or the glare changed, the game's 236 colours (the day's colours the time of day's)
are blended towards `(0xFF, 0xFF, 0)` by the glare, then towards black or red by the fade (`c - ((c - target) ×
amount >> 14)` in bytes) and set as the frame's entries 10..245.

## The cockpit's pictures

`CockpitPictures`: the cockpit's pictures and the ADI's tape mapped as the original loads them, then again with the
time of day's cockpit light whenever it changes (7 kept colours, the tape 1: `pictures.md` "The cockpit's light").

## The frame snapshot

`FrameSnapshot`, taken after a frame's steps and filled at its picture's end: the step, the picture's number, the time,
the view and its camera, the eye's height, the g, the glare, the prediction, the time of day the picture draws with and
the one after its end, the fade, the frame's palette, every object's drawn pose (at most 512). `addFrameInputs` writes
the reference frames' inputs from it (`frames.md` "INPT: the picture's inputs"): the time of day's state (the sun, the ambient, the camera's
flags, the sun's height) as the picture drew with it, its refresh's step and countdown as they are after the picture's
end (**verified** 2026-12-20: the original's frames record them so). The camera's scale, half sizes and the world's
items are the renderer's.

## Tests

- `tests/unit/scene/ViewsTests.cpp` (every platform): the cockpit's corners for the whole screen; its pan down, up and
  across with the angles, the bottom, the fire control's look, the far right and the panel ejected; the fade by its
  level and the blend; the glare straight ahead, without the sun, below the clouds; the time of day's day time, the
  cockpit's light, the refresh every 9th picture; the drawn poses' shift; the view keys.
- `tests/unit/fsimcode/CockpitViewOriginalTests.cpp` (Windows x86, with the game): 2,000,000 calls of the original's
  `CockpitView_command` (random pans, states, keys but the padlock's, the ejection, the HUD's height): the pan, its
  angles, the picture's offset, the state, the view's bottom and the fire control's look the same (**verified**
  2026-12-20).
- `tests/unit/fsimcode/SunOriginalTests.cpp` (Windows x86, with the game): 1,000,000 calls of the original's
  `UpdateSunNow` (random keys, clocks, countdowns, camera flags, fades, glares, cockpit lights, game colours), the
  palette's routines captured: the time of day's results, the cockpit's light and its pictures' remaps, the fade, the
  palette set and its colours the same (**verified** 2026-12-20).
- `tests/unit/scene/ReferenceFramesGameTests.cpp` (the desktop, with the game and `REBORN_TRACES_DIR`'s `frames/`;
  skipped without): each flight of `frames/flights.txt` flown headless with the scene (a picture after each step, no
  prediction), each frame its manifest names compared with both runs: the inputs that do not follow the wall clock
  (the view, its rectangle, the camera's pose and corners, the eye's height, the g, the glare, the prediction, the step)
  exactly; the time of day refreshed at the run's own refresh step against the state the picture drew with (unless the
  refresh came at that picture's end); the palette made from the frame's own fade level and glare with those day
  colours, and our own flight's palette; the wall-clock inputs' agreement reported only. **Verified** 2026-12-20 on the
  six flights (`AIR1`, `T_FTOFF_CLIMB`, `T_FREEF_TURNS`, each also outside): every exact input of all 384 frames of
  the two runs, the time of day at the runs' refreshes and both palettes the same.
