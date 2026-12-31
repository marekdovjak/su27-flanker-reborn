# scene

## Overview

The picture's side of a flight, between the simulation and the renderers (`architecture.md` "The simulation and the
picture"): which view is shown and where its camera is each picture, the palette the frame shows (the time of day's
day colours, the fade by the player's g, the sun's glare), the cockpit's pictures in the cockpit's light, and the
frame snapshot a renderer draws from, the 2D overlay drawn over the 3D world, and the picture's data both renderers
read ("The picture's shared data", M5 step 1). State: the cockpit view
F1, the outside views F2 (the aircraft), F4 (the ground units) and F8 (the ships), the tower F3, the chase view F6 and
the two views that follow a weapon, Outside+ F5 and Chase+ F7, the map F10 and the clock F11, with their cameras,
keys and commands, the peek; the cockpit's shake; the palette and the glare; the cockpit's
pictures mapped by the time of day's light; the frame snapshot and the reference frames' inputs written from it; the
2D overlay: the cockpit's pictures, the HUD in every master mode, the instruments and the radar screen, the helmet's
sight and the outside views' status line; the outside
view turned and zoomed by the mouse and by touch, the picture's own look over the original's camera (after M5). The
views'
cameras, the time of day and the palette agree with every recorded reference frame's inputs, the overlay's primitives
and pixels with every frame's (**verified** 2026-12-20, "Tests"). The
padlock is built ("The padlock"); the map and the clock ("The map and the clock", **verified** 2026-12-22 by their
reference frames); the radar screen with its camera's picture ("The radar screen", **verified** 2026-12-23 and
2026-12-24); the rear-view mirrors ("The mirrors", **verified** 2026-12-24); the radio's messages ("The radio's
boxes", **read**). The drawing itself is the renderers' (`render-classic.md`, `render-modern.md`).

## Scope

Owns: `src/scene/` (but for the touch controls, `touch.md`; the gamepad, `gamepad.md`; the glyphs' tracing,
`pictures.md`; `LateFlight`, `app.md` "A flight that comes later"; `Notice`, `network.md`); the views and their
cameras' poses, rectangles and corners; the palette's fade and glare; when the cockpit's pictures are mapped again; the
frame snapshot; the frames' inputs as this code writes them; the 2D overlay's list, the HUD, the instruments, the
status line and the texts' formatting, the overlay's tables read from `FSIM.LBB` (`src/data/OverlayTables.*`,
`src/data/InstrumentTables.*`) and the HSI's file; the picture's shared data (the objects' models loaded, the map's
blocks a renderer keeps, the scene's slots, a colour word's resolution and shade, a part's commands decoded, the bands
and the styles); the smooth motion's math on poses ("The smooth motion's math"; the steps kept and the ways are the
modern renderer's, `render-modern.md` "Smooth motion"). Does not
own: the time of day's computation and the drawn poses' prediction, which the simulation keeps (`sim.md` "The time of
day", "The drawn poses"), the view keys' way through the key handler (`sim.md` "The keys"), the renderer's camera and
its projection, the poses each renderer composes and the shades' frame indices (`render-classic.md`), the overlay's drawing by the rasteriser (`render-classic.md` "The 2D
overlay"), the pictures' mapping itself and the fonts (`pictures.md`), the HUD's layout file (`models.md` "The HUD's
layout"), the frames' file (`frames.md`).

## Key Files

- `src/scene/Views.h`, `src/scene/Views.cpp` — the views: the subject, the wanted and current view, the cockpit view's
  pan and the outside view's object, their commands, the peek, the camera of each picture; the outside camera placed
  with the mouse's look (`placeOutside`); the drawn AI aircraft's switches moved on (`moveDrawnSwitches`), the view's
  sphere test (`sphereInView`).
- `src/scene/Mirrors.h`, `src/scene/Mirrors.cpp` — the rear-view mirrors' cameras: the eye and the corners from a
  mirror's file, each picture's mirror cameras and the AI aircraft they draw moved on ("The mirrors").
- `src/scene/ChaseView.cpp` — the chase view's camera and commands (members of `Views`; "The chase view").
- `src/scene/TowerView.cpp` — the tower view's place, zoom and camera (members of `Views`; "The tower view").
- `src/scene/MapView.cpp` — the map F10 and the clock F11 (members of `Views`): the map's commands, its camera, its
  marks and the click's pick, the clock's digits, the fast time ("The map and the clock").
- `src/data/MapTables.h`, `src/data/MapTables.cpp` — the map's and the clock's tables in `FSIM.LBB`: the fixed palette
  read from the code that writes it, the map's symbols, the aircraft's, the big digits, the clock's face, the label's
  formats.
- `src/scene/Padlock.cpp` — the cockpit view's padlock (members of `Views`): numpad *'s choice, the look turned to it
  at each picture ("The padlock").
- `src/scene/MenuScene.h`, `src/scene/MenuScene.cpp` — the scene behind the menu's pages: the mission's bytes changed, its
  camera, the night's light (`menu.md` "The live background").
- `src/scene/OutsideLook.h`, `src/scene/OutsideLook.cpp` — the outside view by the mouse and touch: the look, its
  target moved by the gestures and the look shown eased, the fingers' drag and pinch, the placed camera turned to the
  look shown (`turnOutsideCamera`).
- `src/scene/ScreenPalette.h`, `src/scene/ScreenPalette.cpp` — the palette's fade and glare, the frame's 256 colours;
  the sun's glare.
- `src/scene/FrameSnapshot.h`, `src/scene/FrameSnapshot.cpp` — the frame snapshot and the reference frames' inputs.
- `src/scene/Scene.h`, `src/scene/Scene.cpp` — the scene of a flight: told of each picture by the frames' loop
  (`sim::PictureListener`), the cockpit's pictures in the cockpit's light.
- `src/scene/FlightViews.h`, `src/scene/FlightViews.cpp` — the views alone, for a flight whose pictures nobody draws
  (`reborn-headless`, `reborn --headless` without `--pictures`, Symbian's headless program): the view keys and the
  pan leave the steps the same look angles as in a drawn one.
- `src/scene/Overlay.h`, `src/scene/Overlay.cpp` — the overlay list: its items and the drawing state each keeps.
- `src/scene/Overlay2D.h`, `src/scene/Overlay2D.cpp` — a picture's overlay: the cockpit's items, the status line,
  the HUD's inputs from the world.
- `src/scene/Hud.h`, `src/scene/Hud.cpp` — the HUD, its tape, the aircraft symbol's turn, the heading's label; its
  world-bound parts made again from an attitude (`drawHudWorld`).
- `src/scene/HudModes.cpp` — the HUD's parts of the master modes with the fire control, the range scale, the target's
  data, the weapon; the helmet's sight; `src/scene/HudDraw.h` — what the HUD's two files share.
- `src/scene/HudInputs.h` — the HUD's inputs (what the HUD's record keeps).
- `src/scene/GlyphTrace.h`, `src/scene/GlyphTrace.cpp` — a glyph's bitmap from a font or a symbol, its outline traced
  (`pictures.md` "The glyphs traced").
- `src/scene/OverlayData.h`, `src/scene/OverlayData.cpp` — what the overlay draws with, loaded once: the tables, the
  HUD's layout, the gun's range rings, the helmet's glyph, the fonts, the cockpit's pictures.
- `src/scene/TextFormat.h`, `src/scene/TextFormat.cpp` — the texts as the original's C library formats them.
- `src/scene/Instruments.h`, `src/scene/Instruments.cpp` — the cockpit's instruments: which show, their drawing, what
  they read of the world; `src/scene/InstrumentInputs.h` — what they read and keep.
- `src/scene/RadarScreen.h`, `src/scene/RadarScreenInputs.h`, `src/scene/RadarScreen.cpp` — the cockpit's radar
  screen: what it reads and keeps, the heading-up map, the frame's marks, the map's items, the scope and the TV
  picture ("The radar screen").
- `src/data/OverlayTables.h`, `src/data/OverlayTables.cpp` — the overlay's texts, formats and values in `FSIM.LBB`, the
  radio's texts ("The radio's boxes").
- `src/data/InstrumentTables.h`, `src/data/InstrumentTables.cpp` — the instruments' tables in `FSIM.LBB`, a needle's
  curve, the HSI's file `hkurs.dat`.
- `src/scene/ObjectModels.h`, `src/scene/ObjectModels.cpp` — every object kind's numbers and model loaded as the
  original's start loads them (`loadObjectModels`).
- `src/scene/TerrainBlocks.h`, `src/scene/TerrainBlocks.cpp` — the map's blocks a renderer keeps, its own cache.
- `src/scene/ModelColours.h`, `src/scene/ModelColours.cpp` — the scene's slots, a model's colour words, a colour word
  resolved, its shade (ramp, brightness, lighting), the drawing's random numbers.
- `src/scene/ModelParts.h`, `src/scene/ModelParts.cpp` — a part's visibility and its commands decoded.
- `src/scene/PictureLooks.h`, `src/scene/PictureLooks.cpp` — the sky's bands with the ground's levels, the ground's
  and the meshes' styles.
- `src/scene/GroundMeshes.h`, `src/scene/GroundMeshes.cpp` — the ground's meshes for the modern renderer: a chunk of
  the map as triangles, the layers' order, the meshes' colour by height, the original's reach by the altitude, the
  drawn surface's height; `OutlineCutter`, a face's outline cut into triangles (the shadows' too, `render-modern.md`
  "The shadows on the ground's shape").
- `src/scene/CockpitSides.h`, `src/scene/CockpitSides.cpp` — the cockpit's sides in a wide window: the clip widened,
  the cockpit's pictures that meet it composed into one.
- `src/scene/PoseSmoothing.h`, `src/scene/PoseSmoothing.cpp` — the smooth motion's math: the square root and the
  trigonometry, quaternions, interpolation, prediction, the correction eased, the picture's clock.
- `src/scene/CMakeLists.txt` — the target (`build.md`).
- `tests/unit/scene/ViewsTests.cpp` — the cockpit's command and pan, its corners, the fade, the blend, the glare, the
  time of day's cadence and cockpit light, the drawn poses' shift, the view keys (every platform).
- `tests/unit/scene/WeaponViewsTests.cpp` — the views that follow a weapon, the chase camera's lag, the seat's and the
  flight's end, the shake (every platform).
- `tests/unit/scene/OtherViewsTests.cpp` — the tower F3, the ground units' F4 and the ships' F8 with a ship's camera
  place, the chase view F6, F9's target (every platform).
- `tests/unit/scene/MapViewTests.cpp` — the map F10 and the clock F11 (every platform).
- `tests/unit/scene/MenuSceneTests.cpp` — the scene behind the menu's pages (every platform).
- `tests/unit/scene/ReferenceFramesGameTests.cpp` — every reference frame's inputs and palette against a headless
  flight with the scene (the desktop, with the game and the frames).
- `tests/unit/scene/OverlayTests.cpp` — the texts, the tape's label, the symbol's turn, the list, the HUD's box, the
  list drawn (every platform).
- `tests/unit/scene/HudModesTests.cpp` — the HUD's parts of the master modes and the helmet's sight on a
  layout the test writes (every platform).
- `tests/unit/scene/HudWorldTests.cpp` — the HUD's record and its world-bound parts made again (every platform).
- `tests/unit/scene/InstrumentsTests.cpp`, `tests/unit/fsimcode/InstrumentsOriginalTests.cpp` — the cockpit's
  instruments by hand and against the original's own (Windows x86).
- `tests/unit/fsimcode/RadarScreenOriginalTests.cpp` — the radar screen's camera and map against the original's own
  routines (Windows x86).
- `tests/unit/fsimcode/MirrorOriginalTests.cpp` — the mirrors against the original's own (Windows x86).
- `tests/unit/scene/PictureDataTests.cpp` — the scene's slots, the colour words and shades, the random numbers, a
  part's visibility and commands, the bands' levels and the styles (every platform).
- `tests/unit/scene/SmoothingTests.cpp` — the smooth motion's math on poses the tests give, the scene's slots between
  the steps (every platform).
- `tests/unit/scene/CockpitSidesTests.cpp` — the cockpit's sides composed on pictures the test writes (every
  platform).
- `tests/unit/scene/OutsideLookTests.cpp` — the outside view by the mouse and touch, and the numpad's steps followed, on
  inputs the tests give (every platform).
- `tests/unit/scene/OutsideLookGameTests.cpp` — the game's flights turned and zoomed: the eye above the ground, the
  trace unmoved (the desktop, with the game).
- `tests/unit/scene/OverlayFramesGameTests.cpp` — the overlay's primitives and pixels against every reference frame
  (the desktop, with the game and the frames).
- `tests/unit/scene/GroundMeshesTests.cpp` — the ground's meshes on blocks written by the test (every platform).
- `tests/unit/scene/GroundMeshesGameTests.cpp` — every chunk of both maps made, the drawn surface under the
  references' player against `sim`'s ground (the desktop, with the game and the traces).
- `tests/unit/fsimcode/CockpitViewOriginalTests.cpp`, `tests/unit/fsimcode/SunOriginalTests.cpp` — the cockpit
  view's command and the original's once-a-picture sun and palette against the original's own routines (Windows x86).
- `tests/unit/scene/PadlockTests.cpp`, `tests/unit/fsimcode/PadlockOriginalTests.cpp` — the padlock by hand and
  against the original's own.
- `tests/unit/fsimcode/HudDrawOriginalTests.cpp` — the whole HUD and the helmet's sight against the original's own
  drawing (Windows x86).
- `tests/unit/fsimcode/HudOriginalTests.cpp` — the symbol's turn, the tape's label and the texts against the
  original's routines and its C library (Windows x86).
- `tests/unit/fsimcode/AiOriginalTests.cpp` (its last case), `tests/unit/fsimcode/SensorsOriginalTests.cpp` (its last
  case) — an AI aircraft's state words and a unit's antenna's words against the original's drawing (Windows x86).
- `tests/unit/fsimcode/UnitFireOriginalTests.cpp`, `tests/unit/fsimcode/EffectOriginalTests.cpp` (the last case of
  each) — a ground unit's and the bodies' state words against the original's drawing (Windows x86).

## A picture

**Read**, and **verified** 2026-12-20 by the reference frames. The original's frame, once a picture:

1. The simulation's steps the time reaches (`sim.md` "The time loop"), then every object with `0x4000` its drawn pose
   predicted (`sim.md` "The drawn poses").
2. **The view** (`Views::frame`): the player followed once its aircraft is placed (F1 the cockpit, the cockpit
   wanted, the player the subject); the subject gone, F1 becomes the outside view (the cockpit no longer wanted) and
   the first object with flag `0x10` the subject (none: the dead one stays the subject; without any nothing is drawn);
   the wanted view entered when it is not the current one (the current one left, the eye's height and the g cleared);
   the current view's camera placed. Its drawing writes the eye's height and the g the palette fades by.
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
  or, the player gone, the outside view; F2 the outside view; F3 the tower; F4 the ground units' outside view; F5
  Outside+; F6 the chase view; F7 Chase+; F8 the ships' outside view); its key again: the view's next object (the
  tower's: its place found again; F10 the map, again with a modifier but the Shifts the fast time on or off; F11 the
  clock; "The map and the clock"). The view keys turn only the current view: in
  `GATTACK4`'s F4 (from step 55) the numpad turns its camera, so the cockpit's look stays 0, which the seat made at step
  442 tells the fire control (**verified** 2026-12-22 by its trace, with each view this program's own since M6e step
  7).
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
command 0. Left: the rectangle's bottom `0x1CD` (the status line's top). Another view entered before any cockpit was
(the player's flight still to come, `app.md` "A flight that comes later") gets the same rectangle and corners here;
what the original's camera holds then was not read. Its commands (`cockpitLookKey`): 4/6 the pan
across by `0x140`, 8/2 up and down by `0xA0` (with a padlock on: the padlock let go and the pan `0, ±0xA0`), 7 9 1 3
both, 5 ahead, 0 `(0, -0x190)`, . `(0, -0xF0)`, / the padlock let go, * the padlock ("The padlock"), 0 and 1 (the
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
- With a padlock on: across evened to 4, up to 2, and up raised to the padlock's floor instead ("The padlock"); the
  fire control's look is then not written here.

Its camera each picture: the subject's drawn pose with its axes reordered (axis 0 the aircraft's axis 2, axis 1 its
axis 1 reversed, axis 2 its axis 0), the pilot's eye (`561, 74, 0`, through the player's drawn axes) added unless
ejected, turned by the look's heading and pitch; the g the player's `accel.y` (1 for 0; 2 ejected), the eye's height
the player's drawn height. The camera relative to its subject (`CameraSubject`, for the modern renderer's smooth
motion): the subject's id, the eye (the pilot's eye, 0 when ejected) and the look (the reordered axes turned by the
same heading and pitch, so the camera's axes in the subject's axes, 1.14).

**The outside views** (F2 the aircraft, F4 the ground units, F8 the ships; the original's `ExternalView`, Outside+ F5
too). The object must have flags `0x1010` and not `0x100` (F2), `0x810` and not `0x200` (F4), `0xA10` (F8); its
distance `0x40` (in 1/64 of the object's kind's radius; the whole kind indexes the kinds here), heading `-0x555`, pitch
`0x1C7` at the start, each view's own (F4 **verified** by `GATTACK4`'s frames, turned by the numpad and its next unit;
F8 by `SHIP1_LIVE-ship`'s, below). Entered:
the object followed when alive, else the next. The next: a dead or missing object gives the subject (or the list's
first alive), taken when it fits; else the list searched round from the object for one alive that fits (with a Shift:
the right one the player's side, the left one the other's; with the other modifiers the last one found). Its commands:
8/2 the pitch by `0x44` (`0x111` with a modifier) within `±0x1000`, 4/6 the heading by `0x80` (`0x200`), * nearer
(`× 0x3333 >> 14`), / farther (`× 0x5000 >> 14`), NumLock the object let go, F9 the next target (below), 7 9
1 3 5 a ship's camera place (below), the code 1 the object let go, the code 3 the subject; any other key
nothing. Then the least distance (`0x12` a
ship, `0x80` a ground unit, else `0x20`), the direction from the angles (`y = -sin(pitch + 10)`, `x, z = cos, sin
(heading + 4) × -cos(pitch + 10) >> 14`), the distance × the radius at most 96,000 and the offset the direction × it
(64-bit products `>> 14`); a ground unit's camera raised by the radius × `(distance / 6 - 8)` (none below 0).

**A ship's camera place** (**verified** by `SHIP1_LIVE-ship`'s frames, the camera's every input through the keys 7,
9, 3, 1, 5, F8 again and the zoom; the box's back-out by the unit tests by hand): three values every outside view shares, along, up and
across the ship in 1.14 of its half length, height and width. While the object is a ship (flag `0x200`) 7 and 1 move
along by `±0x3FF` while below `0x2000` (above `-0x2000`), 9 and 3 up the same, 5 sets all three to 0 (across is never
moved). The camera then shifts in the ship's axes by `halfLength × along >> 14`, `(halfHeight × up >> 14) + (distance /
6) × radius` (16 bits), `halfWidth × across >> 14`; at a distance of `0x40` or less, while the eye (the offset's negation
turned into the ship's drawn axes, plus the shift, 16 bits) lies inside the box (`|x| < halfLength + halfLength / 16`,
`|y| < 3 × halfHeight`, `|z| < halfLength / 2`: the length's, not the width's), the distance grows by 1 and the camera
is placed again. Each picture: the eye
the object's drawn position less the offset; below `0x20` the pitch is raised (numpad 8) while below `0xE38`; the camera
looks along the direction with up `(0, -0x4000, 0)` (`core::fixed::lookAlong`, flags `0xFF`). The camera relative to
its subject: the object's id, the eye less the object's drawn position (in the world's axes) and the camera's own
axes. A dead object is looked at for `0x120` steps more (its command 0: from `0x200` of its radius; a missile that
leads its target `0x30` steps), then the next. The view holds its object (`sim::ObjectHold`), so one that left the list
is still looked at until then.

**The target** (F9; **read** 2026-12-23, built the same day; `Views::outsideTarget`, one for all the outside views as
the original's): F9 takes the next object after the last target in the list (from the list's first without one; round
once more from the first when none is found) that is an aircraft (`0x10000`) and a target (`0x8`), not the object
itself, whose drawn place is nearer than 320,000 (10 km, `approxLength3`) to the object's; with a Shift only one of
the object's side (the right one) or of the other side (the left one); none found: the target kept. Entering a view
that follows an object, its command 0 and the weapon's 2 let it go; the peek let go keeps it for F2. Each picture
while it is alive and within `0x5DC00` of the object (`directionTo` from the object's drawn place, else it is let go)
the camera looks along that direction moved a quarter towards the object's axis 0 × it (`cross14`, normalised, `>> 2`
added, normalised again), from the view's distance (`mulShift14Wide`) behind the object, the eye kept at `0x20` at
least; the angles, the ship's place and the look by the mouse are not followed then (`camera.outside.placed` false).

### The tower view

F3 (`TowerView.cpp`, the original's `TowerView`). **Verified** by the frames recorded in it (`AIR6`, `CAS_1`,
`GATTACK1`, `GATTACK4`: the camera's every input and the picture); the zoom's keys **read**, the unit tests by hand.

- **Its place**, found when it is first entered (later enters keep it) and at F3 again: the nearest object of the map's
  cells within 6.5 km (`0x32C80`) of the subject's pose with a kind of flag `0x20` (the airfields' towers, the
  lighthouse; `sim::findNearestGround`, the original's `FindNearestGroundObject`), its pose's place raised by `0x20` of
  its kind's radius (a map's own object without a ground object: its entry's place, where the original's passing object
  would stand). None: beside the subject's path, its position plus its axis 0 (one 1.14 unit as world units) less its
  axis 1 `>> 5`, at least `0x40` high. The search reads the map's cells as any query does (their sub-blocks read on the
  way), as the original's, in a flight nobody draws too (`FlightViews`).
- **Its zoom** (0 at the first enter): * adds one (at most 10), / takes one away; no other command.
- **Each picture**: the way from the place to the subject's drawn position; with a zoom of 1 or more the way shifted
  right by it (arithmetic, each part), and while that leaves `0x500` or less (`approxLength3`) the zoom goes down by one
  for good and it is tried again. The eye is the subject's position less the way (the place itself at zoom 0), looking
  along the unshifted way brought to 14 bits, up `(0, -0x4000, 0)` (`lookAlong`, flags `0xFF`); the eye's height is the
  eye's. The camera relative to the subject (`CameraSubject::watches`): the place and the zoom, so the modern renderer
  looks from there at the subject's smoothed position at every refresh (`render-modern.md` "Smooth motion").
- Its status line names the subject.

### The views that follow a weapon

Outside+ (F5) and Chase+ (F7): objects as F2's, and the weapons of the one watched followed. **Verified** 2026-12-22 by
the frames recorded in them (`PINPOINT` step 1,040 in F5; `GATTACK1` step 1,040 in F5, eight frames from 1,200 to
2,080 in F7): the camera's pose and every pixel; what happens where no frame lies is **read**.

- The steps tell the views each dropped and each guided object an aircraft's station lets go
  (`ViewKeys::weaponReleased`; not the barrel's, not an unguided one with a motor, not a decoy, not a store
  jettisoned). The view keeps the last one released by the aircraft it watches (`weaponsOf`) and takes it at its next picture when it is still alive: the same distance in world units, now in the
  weapon's own radius; the view's distance before is kept.
- In a network game the views are told of another computer's guided object too, when it first comes, by its owner
  (`net::ObjectStates::make`, as the original's reader of its state; **read**); of another computer's dropped object
  nothing tells, in the original either.
- While a weapon is watched alive the ones released after it by the same aircraft are taken too. While its end is
  looked at none is (F5: the view's drawing follows a release only of a live object, **read**); the view then goes
  back to the aircraft and that release is forgotten.
- The weapon gone: looked at as any dead object (above; the chase view `0x30` steps, "The chase view"), then back to
  the aircraft that released it when that is alive, at the distance before; else the next object.
- Left for another view, both forget the weapon and its aircraft.

**For a video alone** (`--watch-incoming`, `World::watchIncoming`; not the original's): F5 and F7 while they look at the
player take a missile of another side whose target the player is, and go back as above at its end.

F2 never follows one. The mouse's and touch's look ("The outside view by the mouse and touch") turns Outside+ too (and
F4 and F8, the same camera), not the chase views and not the tower.

### The chase view

The chase view F6 (its object as F2's: `0x1010`, not `0x100`) and Chase+ F7 (`ChaseView.cpp`; F7 follows the weapons,
"The views that follow a weapon"). **Verified** by `GATTACK1`'s F6 and F7 frames and `CAS_1`'s F6 (the camera's pose and
every pixel); the numpad's commands and the ground's floor **read**.

- **Where it wants to be**: behind the object in the object's own axes (an aircraft's flight path, another's pose),
  at the angles (heading + 4, pitch + 5) and the distance times the radius (doubled for one that does not move, halved
  for a weapon; brought nearer until under `0x4000`), at least `0x3A` high; looking along the object's nose, its down
  axis the camera's.
- **The lag**: at each picture that comes after some time, the camera's axes go a quarter of the way; its position goes
  on by a velocity, each 1/128 s corrected by the way left over twice the sub-steps left (`>> 7`) and by the object's
  own velocity (`>> 5`); after a command for `0x180` sub-steps faster (`>> 5`, `>> 4`). (The original's slip, kept: that
  moment is in sub-steps, compared with the clock in whole steps.) Never lower than `0x1D0` eighths.
- **Its commands**: 8 2 the pitch and 4 6 the heading by `0x80`, at most `0x555` to each side; 5 straight behind
  (`-0x88`, `-0x5B`); * and / nearer and farther (`0x28` to `0x100`); NumLock lets the object go.
- **Its object dead**: the camera the look axis' whole length (`0x4000` units) back from where it ended, up straight, still for `0x30` steps, then
  the next object.
- **Between the steps** (`CameraSubject::lags`): the modern renderer moves its place and look from step to step
  (`render-modern.md` "Smooth motion").

### After an ejection and a crash

**Read**; the unit tests by hand, looked at in both renderers.

- **The pilot's seat made** (`ViewKeys::seatMade`), and later its parachute: it becomes the views' subject, every view
  of the original's table before F9's empty slot (F1's, the cockpit or the outside view once the player is gone, then
  F2 to F8) lets go of its object; the cockpit view goes on from it, the others look at it next.
- **The flight over** (`ViewKeys::flightOver`: the end after a crash, not after an ejection): the outside view F2 at
  once on the subject; the g and the eye's height 0.

### The cockpit's shake

**Read** (`flight-model.md` "The cockpit's shake" says what sets it). The player's count of pictures goes down by one at
every picture in any view; while it is odd the cockpit's items (pictures, HUD, instruments) are drawn a pixel
lower, the world is not. A strong hit seen from the cockpit view also sets the palette's fade to `-0x200` at once (far to
the red), from where it comes back as after a g. The modern renderer shows both, its cockpit moved by the same pixel of
the original's 640 x 480. No recorded flight with frames has a hit: the frames show only that nothing shakes where the
original does not.

### The map and the clock

**Read**; **verified** 2026-12-22 by the reference frames `SHIP1_LIVE-map` and `SHIP1_LIVE-clock` (`verification.md`
"M6e's references") and by the unit tests.

**The map F10** (`Views::mapEnter`, `mapNext`, `mapDraw`, `mapLeave`; its state `MapViewState`, kept for the flight):

- **Entered**: the rectangle the whole 640 x 480, the corners `(±0x4000, ±0x3000)` at `0x4000`, the camera's flag
  `0x8000` (the fixed palette, "The palette"), the map shown and to be drawn again, the cursor in the middle
  `(320, 240)`; all objects marked when the mission's options have `8` (`data::kOptionMapShowsAll`), else only what
  the player's side knows. **Left**: the flag cleared, and at once a picture's end (`World::endPicture`, the time of
  day's countdown, then the scene's `pictureEnd` through `Views::pictureEnds`: the palette back before the next view
  draws, as the original brings the sun up to date there).
- **Its key again** (`mapNext`): with a modifier but the Shifts (`0x3C`) the fast time on or off
  (`FrameClock::fastTime`, `sim.md` "The time loop"), but not in a network game; without, nothing.
- **The commands**: the camera's place `(x, height, z)`, from `(0xEE096, 0x4F5857, 0x14BD67)`; numpad 8 / 2 move `x`
  up and down, 4 / 6 `z`, `*` down and `/` up, each by the height `>> 5` (`>> 3` with a modifier but the Shifts),
  held within `x` -4,500,000..7,000,000, `z` -8,500,000..10,000,000, the height `0x41A`..6,000,000; 5 the start
  again. Every key asks for the world to be drawn again.
- **A picture** (`mapDraw`): when asked, the world drawn from above (the camera's axis 0 down, `-x` up; the camera's
  flag `4` cleared: the ground filled), the eye's height the camera's; above 200,000 it is drawn once and kept, the
  next pictures only the marks over it (`render-classic.md` "The map's and the clock's kept picture"). Then the marks:
  every live object (all shown), or the enemies of the player's fire-control contacts while it searches (else its
  target), its radar warning's radars, its side's reported contacts, then every object of its side. A mark is placed
  by the map's projection (`× 0x3000`, `0x4000`, `0x3000 >> 14`, `>> 5`, the half sizes 321 and 241 about
  `(320, 240)`), not nearer than 10,000 and in the view (the kind's radius `<< 5`), none in the clock's corner
  (`x > 0x212` and `y > 0x194`); its colour the side's (7, `0xD`, `0xE`, `0xC`, 3); a guided body the map's symbol
  0, an aircraft its class's (1..6 of its type's flags) of eight headings by its velocity, a ship (`0x200`) and a
  ground unit by its kind (the air defence's guns and launchers with their radars, the radars, the soldiers'
  launchers, the boats and the larger ships; any other none). At most 1,024 marks.
- **A click** (`mapClick`, the app's mouse and touch, `app.md`): at the next picture an aircraft, a guided body or a
  ground object whose mark lies within 10 pixels across and up, the last such one in the order of the marks, is
  picked (`pickedId`); a click on nothing picks nothing. The views F2 and F4 to F8 entered next start at the
  picked object when it is alive and fits the view (`objectEnter`).
- **The overlay** (`buildOverlay`): the marks, the cursor (symbol 1, white) at the pointer, the picked object's label
  when its mark is on the map (the name as the status line's, the side: the player, its side, the enemy; the heading;
  for an aircraft or a guided body the speed, the height and the climb; at the mark's right or left by its width, above
  or below it, a line to it and under the first line), the clock's digits in its corner.

**The clock F11** (`clockEnter`, `clockLeave`): entered, the fast time on (not in a network game) and the camera's flag
`0x8000`; left, both off. Its picture is no world: its face, `FSIM.LBB`'s picture of 104 x 72 (the index `0xFF`
see-through) at `(269, 204)`, on a cleared frame (`render-classic.md`), and its eight big digits over it from the
steps' time: the day (its tens not wrapped: from the 100th day none), the hour, the minutes, the seconds
(`clockDigits`). The map's face lies at `(534, 408)`, its digits likewise.

The step loop still runs (the simulation does not stop in either view), and the time of day goes on: the map and the
clock's fixed palette hides it until the view is left. In the fast time the steps' time runs ahead of the steps by
advances the wall clock sets (`sim.md` "The time loop"), so a recording's frames show a time no headless flight
reaches; a frame flight given each frame's time (the manifest's `time`, `frames.md` "The manifest") shows that time
at that picture (`FlightPictures` sets the frame clock's steps for it and back after it).

## The padlock

The cockpit view's look following an aircraft, an airfield or a point of the ground (`src/scene/Padlock.cpp`,
`Views::padlock`, the bits 1, 2 and 4 of the cockpit's state). **Verified** 2026-12-22 against the original's own
routines, every part below ("Tests"). A flight nobody draws has it too (`FlightViews`), as it writes the fire control's
look. The hold is the one part that counts pictures ("Each picture"), so the flight depends on how many the clock makes,
as the original's does, but not on what draws them: **verified** 2026-12-22 with `1V1TWIST.MIS`, the aircraft turned
away from: the window's traces the same at 60, 144 and 240 Hz, in both renderers and with F12; headless (a picture a
step) the hold's end comes 40 steps later than in the window (32 pictures a second), and `fc.look.*` differ in those
steps, nothing else. While the padlock is not lost to sight, headless and the window agree whole. The independence
tests' flight has no aircraft to padlock.

**What numpad * chooses** (the fire control presses it too: the contact button in the radar's close combat,
`avionics.md`), distances from the view's subject as drawn; no bit takes another's away:

- in НАВ, returning or landing: the nearest airfield, nearer than 480,000 (15 km); else nothing;
- in ЗЕМЛЯ with the aim of the gun and rockets, of the bombs, or none: the point where the aim mark's direction from
  the player's drawn pose meets the ground, nearer than `0x46500` (9 km). The original's slip kept: a point too far is
  not chosen but written, so a padlock already on the ground's point moves to it;
- otherwise the next aircraft of the object list after the one held (from the list's start without one), round the list
  once: flags aircraft and target, within 9 km (12 km for a kind longer than `0x460` from its middle), within about
  30 degrees of the camera's middle (the cosine above `0x376C`). None: what was held stays.

**What ends it**: / and the view's let-go (command 1) drop the padlock and the aircraft held; 5, 0, `.` and 8 or 2
only the padlock, so the next * goes on from that aircraft.

**Each picture**, before the camera, with a padlock on or an aircraft held: the target's place (the aircraft while
alive, else the airfield's or the ground's point; none of them: let go), its direction in the player's drawn axes.

- In sight: within 120 degrees across (`0x1555`), not lower than 20 degrees (`-0x38E`), within 9 km. The hold is then
  `0x50` pictures, `0x960` for the ground's point: pictures, not steps, as the original counts.
- Out of sight, tracks before `FM12`: the look stays (the ground's point: straight ahead) and the hold counts down;
  from `FM12` on the look follows, the hold counting only beyond 150 degrees (`0x1AAA`). At 0 all is let go and the look
  goes ahead (command 5).
- Following: the fire control's look is the direction's angles (from `FM12` on cut to 120 degrees across and 20 down);
  the pan `azimuth × 0x500 / 0x1555`, `elevation × 0x30C / 0xE8F`, within the pan's limits, evened to 4 and 2, then the
  command 0 when it changed. The original compares it without its sign, so a pan to the left or down is set again at
  every picture (nothing else comes of it).

**The floor**: the lowest pan up by the pan across, `FSIM.LBB`'s five points at `0x4631C8` with straight lines between
(`ViewTables::padlockFloor`), so the look does not go into the panel.

## The outside view by the mouse and touch

After M5 (Marek, 2026-12-21, `decisions.md`): in the outside view (F2; and in the views with its camera, F4, F5 and F8)
a drag of the mouse or of one finger turns the
camera round its object, the wheel or two fingers' pinch bring it nearer or farther, beside the numpad's steps, which
work as before. Picture-only: no step goes by it (the steps read only the cockpit's look angles, `sim.md` "What
the simulation reads from the picture"). One thing of it reaches the world: the AI aircraft the turned camera draws have
their switches' parts moved on, which can drop a wingman's bits of the wheel brakes and the refuelling (the table there),
and no step of an AI goes by those; the independence tests' `mouse` ways prove it (`verification.md`).

The player on Symbian takes its fingers by the same code (`player.md` "Flying").

**Where it lives.** The mouse's turn and distance are the picture's own input, kept apart from the original's state:
`OutsideLook` (`OutsideLook.h`), a heading and a pitch in the original's angles (`0x4000` a turn) added to the outside
view's and a factor on its distance; none (0, 0, 1) is the original's camera exactly. The window gives the look's
target to the views before each simulation frame (`Views::outsideLook`) and reads it back after it, as the views
limited it. The views add it only where the original places its camera (`placeOutside`, the end of the outside view's
command): the original's state (its object, heading, pitch and distance), its commands (the numpad's steps, `*` and
`/`) and its own limits stay the original's; the look's heading added, its pitch added with the sum held within the
original's `-0x1000..0x1000` (the look's pitch cut so), the distance (the original's, its least and its most applied
to the state as the original applies them) times the look's zoom within the least (its kind's least × the radius) and
the most (96,000), the look's zoom cut so; its angles in whole units. The camera is placed again at a picture when
the look's whole parts changed since. With the look none every number is the original's (tested over angles and
distances, and by the reference frames' tests).

**The camera kept above the ground** with the look too. The original's loop at each picture (below `0x20` raise its
pitch while it is below `0xE38`) runs on the pitch with the look's added, the eye's floor `0x20`; with a look that
is not none the floor is also the ground's height under the eye plus `kLookAboveGround` (2 m), from a ground of the
pictures' own (`Views::lookGround`: `sim`'s `Ground` over the classic pictures' map files, made when a look is first
given; never the simulation's, whose blocks' cache is the simulation's). Below the floor: under the original's lowest
with the look's pitch not below 0, the original's raise (its pitch, as numpad 8); else the look's pitch raised by
`0x44` (to 0 at most while the eye is under the original's lowest, then the original's). So the original's own rule
holds unchanged with the look none (it keeps the eye only above 1 m over the sea's level: the numpad can still put
it into a hill, as in the original), and the look never takes the eye into the ground, unless the camera stands as
high as the original raises it (80 degrees) and the ground is higher still.

**The gestures** (`OutsideLookControl`, `TouchGestures`; the settings `outside-*`, `app.md` "The settings", taken by
`outsideLookSettings`): a drag
across the window's height turns by `outside-turn` degrees (180); to the right the heading grows (the camera to the
left round its object and the view to the right, as numpad 4: the object turned as if held), down the pitch grows
(the camera higher, as numpad 8), each way inverted by `outside-invert`. A notch of the wheel away from the player
brings it `outside-wheel` percent (15) nearer, towards the player farther (a fine wheel's parts in proportion); two
fingers apart by a ratio bring it nearer by that ratio. One finger drags, two pinch, a third does nothing until fewer
are down. The look's zoom stays within `outside-nearest` and `outside-farthest` percent (10, 1000) of the numpad's
distance (and the original's least and most), its pitch within half a turn between frames, its heading within
`-0x2000..0x2000`; the views' limits come back after each frame, so a drag past a limit builds nothing up. The middle
button sets the target none (the numpad's camera again). The gestures are taken only while the outside view is shown
and the setting of the picture shown is on: `outside-mouse` in the modern picture (on), `outside-mouse-classic` in
the classic ones, flat and smooth (off: the original's style keeps the original's controls unless the player chooses). The look stays
across F12 (both renderers show the same camera: F12 changes the picture, not the camera), across F1 and back, and
across the next object.

**The pace.** The views take the target at each simulation frame: classic flat shows it at the frames' pace (at most
32 a second), as the numpad's steps and everything else of the original's picture, so the original's style moves
as the original's picture does. The modern picture eases: the look shown follows the target by the time constant
`outside-ease` (60 ms; 0 at once), a share of `1 - e^(-t/τ)` of what is left at each refresh (the same at any
refresh rate), the heading the shortest way round, taken as the target within 0.01 units; at each refresh the
outside camera of the snapshot is turned from the look it was placed with to the look shown (`turnOutsideCamera`,
`render-modern.md` "Smooth motion"): the eye and axes the placed ones plus the difference between the two looks'
cameras (in doubles, the original's direction from the angles and the up `(0, -1, 0)`), so the look shown equal to
the placed one gives the snapshot's camera exactly; the eye kept at the placed floor by raising its pitch where the
eased way dips below it. The snapshot carries what the camera was placed from (`ViewCamera::outside`: the angles
with the look's, the look's whole parts and zoom, the distance with and without it, the least and the most, the
floor, the eye's shift in the object's axes).

**The numpad's steps followed** (Marek, 2026-12-25; F2, and F4, F5 and F8 with its camera). The numpad's turns, raises
and zooms are the original's: whole steps of its state at the simulation's frames. The classic pictures show them as
they are. The modern picture follows them (`OutsideFollow`): at each refresh the camera shown, two followers in a row
of the view's own camera (its angles, its distance, its shift over a ship or an object on the ground), each by the time
constant `outside-ease`, exactly over the time passed (the same at any refresh rate); two, because one alone starts anew
at each step and its speed jumps with it. By the followers alone a held key's motion is even within 15 % at 60, 144
and 240 Hz (the unit tests; in the window, whose frames come 62.5 ms apart with two steps each, within 13 % at 144 Hz and
17 % at 60 Hz); with the key's part of a step between the frames ("A held key") within 1 % in the window at 60 Hz
(measured 2026-12-25, about 90 degrees a second). It is about two time constants behind. What is left (`OutsideLag`) goes to `turnOutsideCamera` beside the mouse's
look; none is the placed camera exactly, and the followers end there. Taken at once: the first picture of an outside
view (also after F12), another view, another object, a target looked at (F9), `outside-ease` 0. Not followed: the
cockpit's pan (F1: the original evens it to its pictures' columns), the tower's zoom (F3, halvings).

**A held key** in the window while the modern picture shows one of these views (`CameraKeysHeld`): given again at the
frames by the clock, one step each 31.25 ms from 110 ms after its press, in place of the keyboard's own repeat, which
waits up to half a second and then comes unevenly to the frames. The steps are the original's, about as many a second as
the keyboard's fastest repeat gives. Between the frames the part of a step the clock has come to
(`CameraKeysHeld::ahead`, 4 6 8 2 * /, within the views' limits) moves the camera that is followed, so a held key turns
it evenly though its steps come at uneven frames (the unit tests: within 2 % at 60 and 144 Hz; in the window at 60 Hz
within 1 %, by the steps alone within 20 %). The zoom's steps (0.8 and 1.25 times the distance) come each 200 ms, 1 : 3 a second
(Marek, 2026-12-25: at 62.5 ms too abrupt); each is given as it begins and the camera comes to it, so let go it glides
to the end of its step and never back. In the classic pictures and with `outside-ease` 0 the keyboard's repeat stands, as
in the original. The views alone read these keys, so the simulation's state is the same (`verification.md`,
`app-window-independence-camera-keys`).

**Without a numpad** (Marek, 2026-12-25, a notebook; the window, the modern picture, the same views): `,` `/` `;` `.`
stand for the numpad's 4 6 8 2, `=` and `-` for its `*` and `/` (`CameraKeysHeld::standsFor`), beside what they do in
the game. In the original the first four are the cursor's buttons, which turn the view by one step at the press only
(`sim.md` "The cursor buttons"), and `-` and `=` the radar's zoom; the outside view has no zoom without a numpad. The
cursor's first step is the original's own in a mission; the held key's others, all of the zoom's and all of them over a
track are given as the numpad's codes. Not with a Ctrl held (they trim the aircraft), nor in a frame that takes another
view. In the classic pictures they do what they do in the original (`app-window-independence-camera-letters`). In every
picture and view, the cockpit's too, an Alt held gives the numpad's keys themselves (`app.md` "Without a numpad").

## The palette

**Read**; **verified** 2026-12-20 (1,000,000 calls of the original's once-a-picture sun, "Tests").

`ScreenPalette::update`, at each picture's end after the time of day's countdown: with the camera's flag `0x8000`
(the map, the clock) the fixed palette once (**verified** 2026-12-22, its 236 colours `data::MapTables::fixedColours`),
nothing else. Else the game's colours again when the
fixed palette was on; the fade level follows its target (the g the view wrote; 0 sets the level to 0): rising, by a
half of the gap above 0 or a sixteenth below, falling by an eighth above 0 or a quarter below; the fade from the level:
none from `-0x100` to `0x380`, towards black up to `0x2666` at `0x480`, towards red down to `-0x2666` at `-0x1C0`.
When the day's colours, the fade or the glare changed, the game's 236 colours (the day's colours the time of day's)
are blended towards `(0xFF, 0xFF, 0)` by the glare, then towards black or red by the fade (`c - ((c - target) ×
amount >> 14)` in bytes) and set as the frame's entries 10..245.

## The cockpit's pictures

`CockpitPictures`: the cockpit's pictures and the ADI's tape mapped as the original loads them, then again with the
time of day's cockpit light whenever it changes (7 kept colours, the tape 1: `pictures.md` "The cockpit's light").

## The 2D overlay

**Read**, and **verified** 2026-12-20 by the reference frames. After the 3D world the original draws, through the
same driver and in the same frame, the cockpit's items or the status line: lines, polygons, symbols, texts and
pictures in the original's 640×480 coordinates, each relative to the view centre and cut by the clip rectangle.
`buildOverlay` (`Overlay2D.h`), called by `Scene::picture` after the snapshot when the scene has its `overlay` and
`overlayData`, writes them into an `OverlayList` as the original calls its driver; each item keeps the whole drawing
state of its call (centre, clip, colours, fill mode and pattern, bitmap mode, font), so a renderer draws it alone
(`render-classic.md` "The 2D overlay"). The list starts from the state the 3D world left (`Scene::overlayStart`: the
second colour, the fill mode, the pattern and the bitmap mode are not set again by the overlay; the centre is `(0, 0)`
and the clip the whole frame; the font the 8×8, as every picture before left it). Colours are given in the engine's numbers, the frame's index 10 above them. Nothing is
drawn while no view is drawn. The app's written pictures (`app.md` "The flight's pictures") leave the scene's `overlay` unset and call
`buildOverlay` themselves at every picture, after the world of a picture they write is drawn, from the state its last
primitives left.

For the modern renderer (`render-modern.md` "The overlay") the list also keeps:

- **Each item's part** (`OverlayPart`, set by `setPart` while it is drawn): `Cockpit` (the pictures), `Hud`, the HUD's
  world-bound parts `HudWaypoint` (the waypoint's circle), `HudTape` (the heading tape's frame, ticks and labels),
  `HudAircraft` (the aircraft symbol), `HudPitch` (the pitch line and its number), `StatusLine`, `Instrument`, `Lamp`;
  `None` for the rest.
  The classic renderer does not read it.
- **Sub-pixel places** (`fx1` .. `fy2`) and a line's width: the integers' values for the original's calls.
- **The HUD's record** (`hud()`): whether it was drawn, its inputs, the cockpit's subject (its id), the HUD's centre,
  and for each world-bound part the item it began at and the drawing state then (`beginHudPart`); the cockpit's light
  (`cockpitLight`).
- **The cockpit's record** (`cockpit()`): whether the cockpit was drawn, the item its pictures begin at, the drawing
  state then (the pan's offset as the centre, the clip) and all five pictures' bytes in the cockpit's light, chosen
  or not ("The cockpit's sides").

`drawHudWorld(list, data, record, attitude)` makes the world-bound parts again from an attitude (`hudAttitude` of the
inputs: the heading, the pitch, the bank, the director's bank and pitch as floats) into another list, each with its
recorded state: the waypoint's circle at the director's place unrounded, the tape's ticks and labels slid by the
heading's part of a step unrounded (the same labels), the aircraft symbol turned by the bank without the original's
dead zone below `0x2D`, a line of its width from each point to the next, the pitch line at `70 × p / 128` unrounded
with its number. At the step's own attitude each part lies within a pixel of the original's.

| View | The overlay |
|---|---|
| F1 the cockpit | the panel ejected: nothing; else the cockpit's pictures and the HUD, then the instruments |
| F2 the outside view | the status line |
| F3 the tower | the status line, of the subject |
| F4, F5 Outside+, F6, F7 Chase+, F8 | the status line |
| F10 the map | the marks, the cursor, the picked object's label, the clock's digits ("The map and the clock") |
| F11 the clock | the clock's digits |

In every view the radio's boxes come after the view's items and before the status line ("The radio's boxes").

### The cockpit's items

The cockpit's items are drawn at the cockpit picture's offset (`pictureX`, `pictureY` of the pan; a shake moves
it a pixel down: "The cockpit's shake"). Whenever the pan sets the choice's bits (`0x30` of the cockpit's state), the items are
chosen again and the bits cleared: each of the five cockpit pictures (`sw00.img`..`sw04.img`, in the order their
names count up) is chosen when its box (from its hot point, its width and height, sums in 16 bits) meets the clip;
a chosen picture is drawn once while chosen and again with the items, so the first picture after a choice draws it
twice (**verified**: the frames record it so). The HUD is chosen when its box (`-0x7F, -0x7F` to `0x7F, 0x74` around
`(0x13F, 0xB0)` from the centre, sums in 16 bits) meets the clip. In SCE 1.5 the five pictures lie side by side
(their heads, **verified** 2026-12-20 on the files; the columns and rows from the pan's offset):

| Picture | Size | Columns | Rows | What |
|---|---|---|---|---|
| `sw00.img` | 640×775 | 0 .. 639 | -53 .. 721 | the front: the panel, the HUD's glass, the canopy's front |
| `sw01.img` | 320×671 | -320 .. -1 | 51 .. 721 | left of it: the canopy's arch, the left console |
| `sw02.img` | 320×676 | 640 .. 959 | 46 .. 721 | right of it: the canopy's arch, the right console |
| `sw03.img` | 640×168 | -960 .. -321 | 554 .. 721 | below, at the far left |
| `sw04.img` | 640×170 | 960 .. 1599 | 552 .. 721 | below, at the far right |

Straight ahead the pan's offset is `(0, 0)`: the frame shows the front from its row 53 on (`pictures.md`), the
neighbours would begin at the frame's rows 51 and 46; a column of the pan across moves them all by `0x140` (320).

### The cockpit's sides

The modern renderer in a window wider than 4:3 (`render-modern.md` "The cockpit's sides") shows the cockpit beyond the
frame's 640 columns: the pictures the pilot's pan would bring there. The original's own cockpit does it when given a
wider frame (the remastered shim's knowledge base 5.15): its choice by the clip picks the neighbours. Here the list
stays the original's; the cockpit's record keeps all five pictures, and `composeCockpit` (`CockpitSides.h`) does the
choice with the clip widened (`widenedClip`: the clip's edges at the frame's edges moved out by the columns beside it):
every picture whose box meets the wider clip is laid, in the original's order, into one picture of frame indices over
the region they cover within it, their gaps left undrawn. At the frame's own clip it holds exactly the pictures the
original chooses.

### The HUD

`drawHud` draws the HUD as the original does, from `hsu27hud.dat` (`models.md` "The HUD's layout"); nothing with the
HUD's failure (`0x2000` of the failures). The centre moves to the HUD's `(0x13F, 0xB0)` and the clip to its box cut by
the clip as it was; bitmap mode 0, the HUD's colour (`0xD5` in `FSIM.LBB`). In order:

1. **The master mode's part**, and its name (`НАВ`, `МАРШ`, `ВОЗВ`, `ПОС` in the navigation mode's modes, else the master
   mode's), below "The master modes' parts".
2. The cross near the ground (the cockpit's flag `0x2000`).
3. **The speed** (font 8×16, `%4d`): in the air no less than the speed of the least dynamic pressure at the air's
   density (`isqrt((0x1E << 18) / density)`), then `× 9 / 5` (km/h), less its last digit. **The altitude**: below 600
   units above the ground the height less the gear's contact height `>> 5`, no less than 0 (`%3dp`); else the smoothed
   altitude less its last digit (`%4d`).
4. **The heading tape** (font 8×8): the centre moved to the tape's place, the clip narrowed to its box (none left:
   nothing of the tape); its frame; the value `heading × -3600 / 0x4000` (in tenths of a degree) kept within the
   tape's limits; its ticks slid by the value's part of a label step; the labels each side, the first at the value's
   step, then lower to the left and higher to the right, each the value's tens brought into 0..36 (`%2.2d`; 36 is
   kept).
5. The boresight, the fixed lines; **the aircraft symbol**: its points turned by the bank with the screen's aspect
   (below `0x2D` of angle a copy), a thick line of its width from each point to the next.
6. **The letters** (font 8×16) at the left edge: `А` while the radar or the EOS holds a target; `И` while the radar
   searches, else `Т` while the EOS does; `С` with the symbol `0x800`; below the centre, with the symbol `0x1000`, `ПР`
   blinking (4 of 8 steps) while the weapon can fire outside the gun mode, else `ПР` with `0x10` and `ОТВ` with `0x100`.
7. **The pitch line** (font 8×8): `pitch >> 5` (16 bits), the line at `y = 70 × p >> 7` and its number
   `|p| × 0x5A >> 7` (`%2d`) beside it.
8. **The range scale** (the modes with it): its bar; then, unless the mode set its length, the length chosen by the
   distance `>> 8` (16 bits): up to 625, 1,250, 3,125, 6,250, 12,500 a scale of 5, 10, 25, 50, 100 km that long, beyond
   them 150 km (18,750); the distance's mark on it (a value `v` at `(v << 14) / full`), the weapon's least and most range each a
   mark while above 0, the least one beyond the scale at its end, the most one beyond it left out (the original's slip:
   its test before keeps it from its own branch for the end). While `ПР` blinks (`0x1000`) 50 km and no distance's
   mark. Its length in km last.
9. **The target's data**, none while `ПР` blinks: the aspect arrow (the modes with it), a line from its place along the
   target's aspect, its height by the screen's aspect, two short lines back from its end; the locked target's speed
   (`× 9 / 5`, less its last digit) and altitude (`/ 0x140`, tens of metres); with the symbol `0x80` or the mode's
   element the weapon's time of flight (`%2d.%d`, seconds and tenths).
10. The waypoint's distance in tenths (`/ 0xC80`, `%3d.%1d`, the navigation mode); the mode's name, its five bytes
    drawn (the last a zero, a glyph of the font).
11. **The weapon** (every mode but the navigation) while a station is selected: a gun's rounds; else, when the station
    it was chosen at is not 0, the rounds and the weapon's short name (`%2d %s`) 12 pixels further left, in a frame of
    four lines with the ripple on. (The original then draws a glyph per station, which the file has not.)

**The master modes' parts.** An angle is drawn at `angle × scale / 0x472`, the scale 246 pixels both ways for 25
degrees (`0x4000` a turn). The modes but the navigation's draw from the fire control's state (`avionics.md`), copied by
`hudInputs`.

| Mode | What it draws of its own | Also |
|---|---|---|
| 0 `НАВ` | in the landing mode the sink rate's scale and its mark; the waypoint's circle at the director's bank and pitch and the route's speed and altitude when the symbols ask for them; in the landing's last phase the landing cross (the localizer and the glide path) instead of the pitch line | the aircraft symbol, the fixed lines, the boresight; the waypoint's distance but in the navigation's mode 0 |
| 3 `ЗЕМЛЯ` | the dotted circle at the aim mark; while the radar searches a diamond at the ground radar's point, or, when either angle is beyond 500, the crossed one with each angle kept within 500 | the range scale by the distance, the weapon, the pitch line, the aircraft symbol, the fixed lines, the boresight |
| 1 `ДВБ` | the search's contacts on the range scale: across by their place in the scan, up by their distance `>> 8` of the scale's 18,750, the current one framed (one frame while the radar searches, another otherwise) | the range scale of 150 km without marks, the weapon |
| 2 `БВБ`, 5 `ШЛЕМ` | the circle at the aim mark while a station is ready | the range scale of 25 km without marks, the weapon, the pitch line, the aircraft symbol, the fixed lines, the boresight |
| 4 `ФИ0` | in the seeker's aim mode (2) the circle at the aim mark, or the big circle in the middle while no station is ready | the weapon, the pitch line, the aircraft symbol, the fixed lines, the boresight |
| 1, 2, 5 with a target held (the radar or the EOS) | the target's circle at the aim mark and the blip at its place in the scan zone, both on the scan's scale | the range scale by the distance, the weapon, the pitch line, the aircraft symbol, the boresight, the aspect arrow, the target's speed and altitude |
| the same, or 4, in the gun mode with a target held | the circle at the target's direction, each angle kept within 500; nearer than 1,400 m (`0xAF00`) the range ring at the gun's mark, one glyph of thirteen of `hrdist.dat` (`models.md`): the first up to 200 m, the last near 1,400 m | the weapon, the target's speed and altitude; from 1,400 m on the range scale, the time of flight and the aspect arrow |
| 1, 2, 4, 5 in the gun mode without a target | **the funnel**: two lines of five pieces through six ranges, 200 to 700 m | the weapon, the pitch line |

The scan's scale is `scale × 8 / 25` pixels (78) for `0x4000`. While the lock button is held in the search of `ДВБ`,
`БВБ` or `ШЛЕМ` the letter `А` blinks (4 of 8 steps). The funnel: a shell's time to the range at `0x6B8` / 16 m/s, in
sixteenths of a second, by `0x4E7A` `>> 9` the way fallen for an acceleration of 1; the acceleration across and up
(`× 4`, less the path's own axes' part `>> 5`) times it against the speed gives the angle, and 15 m at the range the
half width between the two lines.

**Verified** 2026-12-22: the ground mode by every recorded cockpit frame of `CAS_1` and `PINPOINT` before their first
releases (steps 702, 722), the primitives and the pixels the same; every mode, the search's, the lock's, the gun's and
the funnel among them, by the original's own drawing over 120,000 random states ("Tests"): every call of its driver
the same, its place, colour, font, clip, glyph and characters.

The HUD's inputs (`hudInputs`) come from the player's state, the keys' master mode and the navigation computer
(`avionics.md` "The navigation": its mode, the HUD's symbols, the director's bank and pitch, the route's speed and altitude,
the waypoint's distance, the landing's phase, localizer and glide path; **verified** 2026-12-22 by `AIR6`'s frames)
and the fire control (`hudFireControl`: the sensors, the contacts, the marks, the zone, the weapon). The route's speed and altitude are written in the font the picture before
left set: the original sets none for them, and every picture ends with the 8×8 font (the pitch line's, the status
line's), so the overlay's list starts with it (**verified**: `AIR6`'s frame of step 80).

### The helmet's sight

In `ШЛЕМ` outside the gun mode and without its failure (`0x400` of the failures), after the cockpit's items and outside
the HUD's clip (`drawHelmetSight`): the glyph of `hhelmet.dat` (`models.md`) in the HUD's colour + 1 where the pilot
looks (the fire control's look angles), at `0x140 + azimuth × 0x500 / 0x1555` across and
`0xB0 - elevation × 0x30C / 0xE8F` down from the cockpit picture's offset. With the head turned the offset moves the
other way by the same angles, so it stays in the middle of the screen. The glyph blinks while the weapon can fire (4
of 8 steps not drawn). With a target held by the radar or the EOS a cross round it: four arms from `0x1C` to `0x48`
pixels, two pixels wide, blinking with the symbol `0x1000`. In the modern picture it is no part of the HUD (the nose's
anchor does not move it). **Verified** 2026-12-22 by the original's own drawing ("Tests").

### The instruments

`drawInstruments` (`Instruments.h`) draws the cockpit's instruments after the HUD and before the helmet's sight, each at
its place from the cockpit picture's offset, in the original's order. What they read is in `InstrumentInputs`
(`instrumentInputs` from the world), what they keep from picture to picture in `InstrumentState`; their colours, lamps,
curves, small glyphs and formats are read from `FSIM.LBB` (`src/data/InstrumentTables.*`, an address each), the places,
boxes and lengths are named constants. **Verified** 2026-12-22 (whether each shows, and every drawing call: by the
original's own items over 120,000 random pictures; the pictures: by every recorded frame of the cockpit, "Tests").

**Which show** (`chooseInstruments`), chosen again with the cockpit's pictures: an instrument whose box meets the clip;
the readouts and the lamps always (the clip cuts them); with a padlock only the readouts and the compass. A counter
chosen again forgets its old text's length (the Mach number's does not).

**When they are chosen** (`chooseCockpitItems`, `Overlay2D.h`): at every picture of a flight whose cockpit's state asks
it (the pan moved, the padlock changed), drawn or not, so the radar screen's choice — and with it the ground point
(`sim.md` "What the simulation reads from the picture") — is the same in a flight nobody draws. The cockpit's pictures
need their own bytes, so the picture that does draw chooses them, and the instruments and the HUD's box with them, from
the `chosenNow` the ask left; each cockpit picture it chooses is drawn once more then, as the original's.

In order, the place its middle from the offset; a needle's angle comes from its curve (`curveAngle`: straight between
the points, cut towards 0; the ends' angle beyond them), 0 to the right, a quarter down:

| Instrument | Place | What it draws |
|---|---|---|
| the readouts | beside the front | only while the look is far off the front (the cockpit's state `8`, "The views"): "The readouts" |
| the compass | `(0x23F, 0x44)` | its window black, the card `heye.dat` slid by the heading (120 columns a turn, its own offset `0x44`) |
| alpha and the load | `(0x47, 0x1AB)` | alpha's needle; the marks of the least and the most load; the load's needle |
| the radar altimeter | `(0x47, 0x210)` | the height above the ground's needle |
| the warning panel's lamps, the selected and the ready stations' | on the panel | "The lamps" |
| the attitude ball | `(0x106, 0x1A4)` | "The attitude ball" |
| the variometer | `(0x15D, 0x1A2)` | the slip ball, the turn needle (the rates along the path's up axis), the climb's needle |
| the decoys left | `(0x22D, 0x1F1)` | a counter |
| the airspeed | `(0xA5, 0x1AB)` | the Mach number (`d.dd`, cut) and the indicated airspeed's needle |
| the engines' rpm | `(0x1AC, 0x1B6)` | the left engine's needle, the right's |
| the altimeter | `(0xA5, 0x20F)` | the metres' needle (1,000 a turn), the kilometres' (30 a turn), from the smoothed altitude; 0 up |
| the HSI | `(0x111, 0x21D)` | "The HSI" |
| the gas temperatures | `(0x178, 0x212)`, `(0x1BC, 0x212)` | an engine each: a needle by the curve, a small one of 100 degrees a turn |
| the switches', the right flap's, the radar warning's lamps | on the panel | "The lamps" |
| the fuel's two bars | `(0x206, 0x265)`, `(0x20D, 0x255)` | up: 0 to 5,800 kg in 82 rows, 5,000 to 9,600 kg in 66 |
| the leading edge's flap | `(-1, 0x217)` | a bar down, 35 rows for `0x222` |
| the range left | `(0x1FC, 0x204)` | a counter: a kilometre for 2 kg of fuel, 999 at most |
| the flags' lamps, the ground's right lamp | on the panel | by the cockpit's flags |

The clock's face on the panel is its picture's; the clock itself is a view (F11, "The map and the clock"). Between the compass and
the first dial the original has three mirrors, shown only with its option for them ("The mirrors"), and the
radar screen ("The radar screen").

**A needle** is a thick line (1 or 2 wide) from its start to its length along the angle, the height by the screen's
aspect, each end `>> 14`. **A counter** clears its old text's cells with its background when that is not its own colour,
then writes in the 8×8 font.

**The lamps** are not drawn but recoloured: a lamp is a box and two colours, and while its bit is set the box's pixels
of the unlit colour take the lit one (a rectangle in fill mode 3); so the panel's picture holds the lamp's shape. The
unlit colours are among those the cockpit's light keeps. A lamp whose two colours are the same is none. The words, bit
0 the table's first lamp:

| Lamps | Address | Word |
|---|---|---|
| the switches' 4, the right flap's 2 | `0x462DC0`, `0x462DE8` | the parts that are out, a moving one blinking (2 of 4 steps) |
| the warning panel's 15 | `0x462E00` | the systems failed (bits 0..5; bit 5 the flight control's failure too), the autopilot's and the engines' status lamps, bit 13 a missile's launch (4 of 8 steps), bit 14 the round lamp (8 of 16 steps: the master warning, the caution, a radar locked on) |
| the radar warning's 16 | `0x462E98` | its own (`sim.md` "The radar warning") |
| the selected and the ready stations' 11 each | `0x462F38`, `0x462FA8` | the fire control's (`avionics.md`) |
| the flags' 4, the ground's right 1 | `0x463018`, `0x463040` | the cockpit's flags |

The blinking is the step's (`flight-model.md` "The warnings"), so it goes by the simulation's clock.

**The attitude ball**: in its window of 28 × 56 the tape `htan.img` (in the cockpit's light) moved by the pitch, 180
rows a quarter; the pitch director's bar; the fixed scale; the bank's symbol, ten points turned by the bank and joined
by eight lines; the bank director's pointer from the foot (twice the bank wanted less the bank, within `0x555`); the
course's mark at the top (the course error within `0xE3`, 14 pixels) and the altitude's at the left (within 200 m of
the altitude held, else of the route's in the navigation mode: 16 pixels). Without a navigation mode the course and
the bank stand in the middle and the pitch's bar at the foot. Last its slip ball.

**The slip balls** (the ball's column by the slip, its row by a table) move a sixteenth of the way to the slip (within
`0x222`) **at every picture**, so their place depends on how many pictures the original drew: about two a step in the
recordings (161 in 80 steps), one here. The attitude ball's goes the last sixteenth at once from above and never from
below (the original's slip, kept); the variometer's stays up to 15 below. A frame flight paced as its recording (the
manifest's `pictures`, `frames.md` "The manifest") moves both balls on by the pictures the original drew beside each
one first, at the step's slip, before the picture's own move (`CockpitShown::slipPicturesBeside`, which `buildOverlay`
takes back to 0): the pictures counted straight between the frames, as the unit case on the reference frames counts
them ("Tests").

**The HSI** from `hkurs.dat` (64 words, then glyphs, shapes and two tables of bytes by offsets counted from 4 bytes
before the file): the card turned in steps of 2.5 degrees (`0x71`), one of six glyphs of ticks and four numbers a
quarter apart; the leg's course, the wanted course (in the mark's colour), the drift, each a shape turned; the
localizer's and the glide path's bars, on the approach (the navigation mode, the landing's phase 2) by the deviation
within `0x111`, else a pixel off the middle, each as long as its table gives for its place; the distance in km (999 at
most).

**The readouts**: their middle at `(0x140 + 0xD0 × x / 0x500, 0xF0 + 0x82 × y / 0x30C)` for the offset `(x, y)`: the
frame's glyph `hminihud.dat`, a small aircraft turned by the bank, the pitch's line and number, the speed (km/h, less
its last digit), the height above the ground below 600 m (less the wheels') or the altitude (less its last digit), both
engines' rpm in per cent; all in the HUD's colour.

For the modern renderer the list keeps each needle's ends unrounded, the whole width on a thick line's first line (0 on
its others: `thick`), the tape's row unrounded, the parts `Instrument` and `Lamp`, and in the cockpit's record what the
instruments read and kept, so a wider window draws them again (`render-modern.md` "The cockpit's sides").

### The radar screen

The cockpit's multifunction screen, the item between the compass and the angle of attack's dial: its place
`(0x223, 0x193)` from the cockpit picture's offset and its box `-0x42, -0x40 .. 0x42, 0x40`, so 133 x 129 pixels of the
frame. Every item of it is drawn with the view centre at that place and the clip narrowed to that box. **Read**
2026-12-23 from the analysis of the program. **Built and verified** 2026-12-23 (M6e step 6): every item of the map and
of the two frames, in both renderers; what its camera draws of the world inside the scope's and the TV's frames
since 2026-12-24 ("Its camera's picture" below). Its fire control is `avionics.md`.

**When it is drawn**: in the cockpit view (F1), with the cockpit shown (not ejected), the screen among the items chosen
("The instruments": its box meets the clip at the pan's offset, so the pan and the shake decide, and a padlock leaves
it out). With the screen's own failure (`0x4000`) only its background is drawn and nothing else of it happens. The
ground point the steps read is written by its drawing and so only at these pictures (`sim.md` "What the simulation
reads from the picture").

**Its zoom** is the keys' (`-` and `=` outside the ground radar's search, `sim.md` "The keys"), which the drawing
clamps there, as the original clamps its own global: within 3..8, and within 4..8 in НАВ. The scale text is
`1 << zoom`. A flight starts at 0, so the first picture that draws the screen puts it at 3 (4 in НАВ). The drawing
itself always has the zoom held so (`radarScreenInputs`), also where only a wide window shows the screen, beside the
frame; the keys' own value is held only by a picture that shows the screen in the frame, as the original's.

**Its three looks**, by the master mode:

| Master mode | What it shows |
|---|---|
| НАВ | the map: the route's waypoints with МАРШ, the airfields and the approach always |
| ДВБ | the map: the contacts; with a sensor on the locked target's data, else the radar's cursor on the edges |
| БВБ, ШЛЕМ, ФИ0 | the map centred on the own aircraft (with a sensor on, ahead as the others): the contacts, with a sensor the locked target's data |
| ЗЕМЛЯ | with the radar searching the scope; with the aim modes 3 or 10 the TV picture; else the map with the route |

The map's emitters (the radar warning's) are on every one of the looks that draw a map, unless the radar warning
failed.

**The map** (`RadarMap`): heading up, the heading evened to steps of 64, the scale `0x3E << zoom` world units `>> 9`
across its 0x84 x 0x80 pixels; the centre the player, or `scale << 7` ahead of him. A world point becomes
`x = xFromX × dx + xFromZ × dz`, `y = yFromX × dx + yFromZ × dz` with the offsets `>> 9` and each product a 14-bit
fraction, the sums in 16 bits. The own aircraft's glyph sits at `(0, 0x21)` with the centre ahead, at `(0, 0)` without.

**Its items** in the map's look, in this order: the frame's background, grid and scale; the own aircraft; the route
(its waypoints joined by one polyline in the route's colour, then each waypoint's number glyph and its own glyph, and
the current waypoint's mark with a line from the own aircraft); the airfields (each runway a thick line 2 x 7 pixels
along its heading through its place, the height by the screen's aspect) and, in ВОЗВ or ПОС, the home approach's mark,
in ВОЗВ through the point before it; the radar warning's emitters; the locked target's letter, name, altitude, speed,
distance and closing speed; the contacts, each a glyph by its kind with a line along its heading, and the current one's
mark. The original's slips, kept: a route of more than 32 waypoints writes past the array of 32 points, and a waypoint
of kind 3..8 has its drawn y moved up by 2 in that array, so the current waypoint's mark and line use the moved y when
it is such a waypoint.

**The frame** (`drawFrame`) by flags (the box's y grows down): the background (colour `0x44`, or `0x45` under a
camera's picture), a five-cornered patch (`0x43`) over the lower corners, outside the radar's sector — its corners the
bottom edge's middle (where the aircraft is), the left edge at `0x20`, the two bottom corners, the right edge at `0x20`,
so the original fills two triangles that meet at that middle (the scope's picture shows between them what the radar
sees) — the grid of thirds (`0x4C`); then in the screen's colour the scale at the bottom right, a number at the bottom
left, the marker glyph at the marker's place (14-bit fractions of the half box), a square of ±20 in the middle, the
marker's place on the top and the left edges, and the marker glyph in the middle.

**Its camera's picture** (built in the classic renderer 2026-12-24): the
camera's own ground styles of each look and its colour ramps (`data.md`), the terrain alone through it (its chain is the
terrain, so no sky, no sun and none of the object list; the cells' objects its tree draws, but no kind whose flags say
no more than that it stands on the ground, `0x800`), the tile tree's own branch (the tiles around the centre its
drawing gives, the focus the way to it from the eye, one ring below 5,000 m and two above, every level's reach 0x5DC),
and the ramps remapped while it draws ("The ramps remapped"). Its placement is **verified** 2026-12-24 against the
original's own routines (400 placements of both looks: the view rectangle, the origin, the corners, the scale, the pose
and its inverse; 2,000 tile transforms through it). Against `PINPOINT`'s frames its 222 primitives come out in the
original's order with its colours, patterns and point counts, and in 8 of the 11 frames with the camera's picture
the box is the original's pixel for pixel, 12, 6 and 32 pixels of it differ in the other three (**verified** 2026-12-24,
M6e step 9). The modern renderer draws it too, at its own detail (`render-modern.md` "The radar screen"); classic smooth in
the cockpit's software picture, with the tiles cut convex (`render-classic.md` "Classic smooth: the map's polygons cut
convex").
**The camera is this picture's**: the overlay's drawing of the screen places it (`cameraPicture`), and the scene's
`takeScreenCamera` puts it into the frame's snapshot (`radarScreenView`) after the picture's overlay is built, before
the renderers draw the box's world at the list's marker. The modern renderer takes the camera of the instruments it
draws instead, which in a wide window can show the screen where this choice leaves it out (`render-modern.md`). Taken
before the overlay it would be the picture before's camera, the player's place and the fire control's direction a step
old (81 to 1,455 pixels of `PINPOINT`'s box, **verified** 2026-12-24).

**The ramps remapped** (`render/classic/Shading.cpp`): while the ramps in force are not the identity table — which is
the radar camera's case alone — a shade is scaled by its ramp's own brightness (the byte `<< 6` against `0x4000`, the
product in 32 bits of two 16-bit values) and the ramp is taken through the table, before the shade becomes a colour.
Both the lit and the unlit shading do it, the unlit one after its own first look-up, so its ramp goes through the table
twice (the original's own).

**The scope** (ЗЕМЛЯ, the radar searching): the ground point's angles computed first, its distance `>> 15` as the
frame's number, its place on the scope as the marker; beyond the scope's half width the marker goes to that edge and
the picture is dropped (the original's slip, kept: beyond the top or the bottom the marker goes to the opposite edge).
With a picture the radar camera stands above the ground point at a quarter of its distance looking down, its half width
400 and its distance by the ground step, and draws the world with the scope's palettes. The frame's flags come from a
table by the ground step (`data.md`).

**The TV picture** (ЗЕМЛЯ, aim mode 3 or 10): the fire control's direction as the marker (its limits `0x38E` each way,
the KAB's `0x2AA` across and `0x555` up); with the picture on, the radar camera at the player looking along that
direction, half width 100, and the frame a square with the edge marks when a ground target is held, else the edge
marks and the centre.

**The screen's contacts** (at most 30): the fire control's contacts while a sensor searches, else its target alone,
then the side's reported contacts within 150 km (`0x493E00`) that are not the player and not listed yet. They are taken
again by the radar's search step and by a drawing whose own clock has run out (`0x48` steps), which the choice of the
items sets to now (**read**). The drawing's part is `sim::RadarScreenContacts::picture`, called by `scene` at every
picture, drawn or not (`screenContactsPicture`), before the overlay is made: only where the screen is drawn and shows
the map with the contacts (ДВБ, БВБ, ШЛЕМ, ФИ0; not failed). So a locked target's neighbours, a side's reported
contacts with the radar off, and the target of the close-combat modes move on the screen every 4.5 s.

**Its code**: `src/scene/RadarScreen.h` with `RadarScreenInputs.h` (what it reads and keeps, which the instruments'
inputs carry) and `src/scene/RadarScreen.cpp`; its tables come from `FSIM.LBB` with the other instruments'
(`data.md`), its glyphs from `tv.dat` through `OverlayData::screenGlyph`. The screen's contacts live in the simulation
(`src/sim/RadarScreenContacts.*`), because the radar's search step writes them too.

**Its glyphs** are `tv.dat` of `FS.LBB` (1,229 bytes): 48 offsets of 16 bits, counted from 4 bytes before the file, then
the symbols. `[0]` the own aircraft, `[1 + n]` a contact by its marks' low three bits `n`, `[9]` the marker, `[0xA]`
the left edge's mark, `[0xB]` the top edge's, `[0xC]` the current waypoint or contact, `[0xD]` an emitter, `[0xE]` a
waypoint, `[0xF]` a waypoint of kind 3..8, `[0x10 + n]` waypoint `n`'s number.

### The mirrors

**Built and verified** 2026-12-24 (M6e step 11; `verification.md` "M6e step 11's references"). With the option
"Rearview mirrors" (`su27.ini`'s block `+0x39`, `data.md` "The settings"; this program's `mirrors` setting and
`--mirrors`, `app.md`, give it or override it: `World::mirrors`) the cockpit has three more items and the other set of
pictures (`SW03` .. `SW07`, `pictures.md`; `OverlayData::load`'s `mirrors`), whose panel has the mirrors' frames.

- **The files** (`data.md` "The mirrors' files"): each mirror's place on the cockpit's picture, its size, its spans,
  its eye in the aircraft's axes (an offset, a pitch and a heading), its field's half size and whether the player's own
  aircraft is drawn in it. In SCE 1.5 the top one (338 × 73) looks straight back and hides the player's aircraft; the
  two side ones (131 × 297, 130 × 296) look back and out, turned by ±1,137, and show it.
- **The choice** (`chooseMirrors`, among the instruments' choice): a mirror is shown when its box at its place is in
  the cockpit's view (the instruments' `inView`), and takes the light, the sun and the camera's flags of the time of
  day then; kept as the instruments are between the choices.
- **The item** (`InstrumentDraw::draw`, after the compass): at the mirror's place, the clip narrowed to its box, a
  `Mirror` item (`OverlayList::mirror`), whose drawing is the renderer's: the world through the mirror's camera, copied
  through the spans. The items after it inherit what that drawing left of the drawing state (`OverlayState::inherited`:
  the second colour, the fill mode, the pattern, the bitmap mode), as the original's mirrors leave them in the
  software's state.
- **The camera** (`drawMirrors`, `Mirrors.cpp`, each picture after the snapshot): only in the cockpit view F1 with
  the cockpit shown, the player not ejected. The eye (`mirrorEye`): the axes looking back (axis 0 `-0x4000` x, axis 1
  `-0x4000` y, axis 2 `+0x4000` z) turned by the pitch, then by the heading, at the file's offset. The pose: the
  player's drawn pose composed with the eye, its axes 0 and 2 swapped (the picture mirrored: the original's
  the camera's pose given them the other way round). The view rectangle its own picture's (`0, 0, width, height`); the
  corners (`mirrorCorners`) at the distance `0x43A8`, the longer side's half the file's half size, the shorter in
  proportion and by the screen's aspect, the original's integer divisions. A mirror the choice shows is drawn
  (`MirrorCamera::drawn`), and the AI aircraft it draws have their parts moved on, as the view's
  (`moveDrawnSwitches`); every mirror's camera is made in the cockpit view all the same (`made`, no part moved), for a
  renderer whose window shows more than the 4:3 view (`showMirrorsIn`: the modern cockpit's sides).
- **The ground's first style** is drawn in the colour `0xFF` while a mirror draws when the player's drawn pose is
  below `0x8C0` and within 96,000 of the place `(-0x173180, -0x13F880)` along x and z (the original's one place low
  over the ground, `firstStyleCleared`); after each mirror the style's colour is the second's less one.
- **The player's model** in a mirror is kept in the pose of its first drawing there (the original's saved parts): every
  later picture draws it in that pose (classic, `render-classic.md` "The mirrors").

How each renderer draws them: `render-classic.md` "The mirrors" (classic flat and smooth, the original's),
`render-modern.md` "The overlay" (real mirrors at the window's resolution).

### The status line

The outside views' status line, at the frame's bottom (**read**; **verified** in F2, F5 and F7): bitmap mode 0, colour 0, the
rule from `(0, 0x1CE)` to `(0x27F, 0x1CE)`, colour 7 a filled rectangle `(0, 0x1CF)`..`(0x27F, 0x1E0)`, colour 0 the
text at `(10, 0x1CF)` in the status font (`fint8x16.fnt`), then the font 8×8 set again. The text is the original's
format with: the view's name; the object's name (the player's aircraft unnamed in every reference: **guess**, its
callsign from the settings, none set; another aircraft its own name, none set, else its type's name from the type's
table, **verified** by `AIR6`'s frames, `Su-27`; a weapon its type's name, **verified** by `PINPOINT`'s and `GATTACK1`'s;
a ground unit, a ship among them, its unit type's name, **verified** by `GATTACK4`'s and `SHIP1_LIVE-ship`'s frames; a
still ground object the objects' own name, `FSIM.LBB`'s text at `0x4621D0`, **read**); its side (`Me`, `Friend` for the player's side, `Enemy`); its speed
`((speed × 9) & 0xFFFF) / 50 × 10`; its heading in degrees from its velocity (standing: its nose) as
`(-atan2(-v.z, v.x)) & 0x3FFF` × 45 / 2048; its altitude `y / 0x140 × 10`; its climb `v.y >> 1`; the time of day from
the steps' clock (`steps >> 4` seconds) as `hh:mm:ss`. No object, or one not alive: no name, no side, zeros.

### The radio's boxes

**Read** 2026-12-22, built 2026-12-23 (`drawRadio`, `Overlay2D.cpp`). The wingmen's radio (`sim::WingmenRadio`,
`World::radio`, `ai.md` "The player's orders, the radio and the tail gunner") is drawn in any view after the view's
own items and before the status line (the original's `ViewFrame`) while the radio's time is not 0 and the cockpit's
flag `0x800` is on (set as the player is placed, M with a modifier switches it): bitmap mode 0, the status font, then
for each of the three places side by side (`0`..`0xD5`, `0xD5`..`0x1AA`, `0x1AA`..`0x27F`) that shows a call
(`WingmenRadio::shown`: the radio's time above 0 and the place's not 0): colour 0 its frame from `(left, 0x12)` to
`(right, 0x12)`, `(right, 0)`, `(left, 0)` and back, colour 7 a filled rectangle `(left + 1, -1)`..`(right - 1,
0x11)`, colour 0 the call's text (`OverlayTables::radioTexts`, `FSIM.LBB`'s) at `(left + ((0xD4 - 8 × length) >> 1),
1)` (unsigned, as the original's); then the font 8×8 again. The modern renderer draws them as the other items (the
lines and the box as vectors, the text as traced glyphs). The original has no sound for it (`audio.md`).

### The texts

`formatText` formats as the original's C library does for the conversions its formats use: `%d`, `%i`, `%s`, `%%`
with the flags `-` and `0`, a width, a precision and the sizes `l`, `h` (**verified** 2026-12-20 against the C
library with the original's formats). The overlay's formats, names and texts are read from `FSIM.LBB`
(`readOverlayTables`), the HUD's Cyrillic bytes as the fonts number them.

## The picture's shared data

**Read**; **verified** 2026-12-20 by the reference frames (classic flat draws through it: `render-classic.md` "Tests").
What both renderers read of the world's picture lies here, so the modern renderer (M5) and classic flat take it from
one place; each computes as the original does, through `core`'s x86 layer, and neither keeps state the other sees:

- **The objects' models** (`ObjectModels`, `loadObjectModels`): every object kind's numbers and its model of
  `SHPLIB.LBB`, loaded once a flight as the original's start loads them (`render-classic.md` "The objects").
- **The map's blocks** (`TerrainBlocks`): the regions (32) and sub-blocks (96) kept, the oldest replaced; each renderer
  has its own, apart from the simulation's (`sim.md` "What the simulation reads from the picture"); which are kept
  changes no picture.
- **The scene's slots** (`SceneSlots`, `models.md` "The scene's slots"): `FSIM.LBB`'s, the eight the picture writes
  from the camera's flags and the simulation's steps, the last two the drawing's seed as it stands.
- **A model's colour words** (`ColourWords`): its own table (and the file's bytes after it), the 64 default colours
  or an object's state words ("The model's state words"); a word past them reads 0, counted (`SlotReads`) for the
  renderer's anomaly.
- **A colour word resolved and shaded** (`resolveColour`, `flatShade`, `litShade`, `colourLit`): bit 15 a slot (the
  scene's with bit 14, else the model's word); flat its ramp from the colour ramps, drawn in the ramp's own index
  when self-lit (bit 4) or without brightness; lit the low 5 bits as the ramp, the default brightness and ramp of the
  low 4 bits without its own; lit by the sun when bit 14 and the level's lit flag. The frame index of a shade, and
  the sun's light along a face's normal, are the classic renderer's (`render-classic.md` "The objects").
- **The drawing's random numbers** (`drawRandom`): `seed * 0x15A4E35 + 1`, bits 16..30 times the range `>> 15`; the
  seed is each renderer's own, from `FSIM.LBB`'s. It goes on with every picture drawn, so the explosions', the smoke's
  and the canopies' shapes of a recorded frame depend on how many pictures the recording's machine had drawn before:
  no frame holds that. `reborn-headless --find-random <most>` finds the count whose polygons are the recording's
  (`frames.md` "The manifest", `random`). **Verified** 2026-12-22: for 48 frames of seven flights the found count
  gives every polygon and pixel of the original's.
- **A part** (`partHidden`, `PartCommands`, `models.md` "The parts"): its visibility's slot bit; its commands in order,
  each value from the argument, a slot, a table (one point scales, more are interpolated; a value outside them: the
  part not drawn; a division fault: the model's item ends), the random numbers or kept (the colour words moved on),
  negated by bit 15; the operation (scale, move along an axis, turn about one by the value or a quarter either way;
  6 keeps its flips only while mirrored; any other: the part not drawn) and the axes flipped after it. Each renderer
  composes the part's pose from them: classic flat in 16 bits as the original, the modern one in `float`.
- **The bands and the styles** (`SkyBands`, `groundStyle`, `meshStyle`, `meshFarStyle`, `meshNearStyle`): the sky's
  and the ground's bands with the ground's levels written each picture from the altitude (`render-classic.md` "The
  sky's and the ground's bands"); the ground polygons' styles (5 never drawn, 1 with its dots, 8 always filled); the
  meshes' styles (the low faces' 0, the far faces' 1..8 by the distance beyond the near one, the near faces' 9..16 by
  the face's number). A number past a table: nothing (the renderer's anomaly; the original reads on). The sky's band
  just above the horizon (`horizonSkyBand`: the last before the ground's) and a band's colour seen as one
  (`bandColour`: its two colours mixed by its 4 x 4 pattern's share of set bits, through the frame's palette, each
  channel rounded): the modern picture's sky colour (`app.md` "The modern picture").

### The sides' markings

An aircraft's and a ground unit's markings are models of their own, named by its side ("The model's state words",
words 10 and 11; `data.md`, the sides' kinds): the flags on the fins, the emblems. With the option `side-marks =
colours` (`--side-marks`, `app.md`; Marek, 2026-12-25, for the first version's video: no real countries' flags against
each other) `paintSideMarks` writes one colour into every face of those models once they are loaded: blue for the
player's side, red for the others, the ramps and the brightness the original's flags have. The same models serve both
renderers, so every picture shows it, the shapes and their places stay the original's. A picture's option alone: the
simulation reads no model's colour. The default `flags` changes nothing. Test: `ModernObjectsGameTests` (every face of
the markings painted, no other byte of the models changed).

## The ground's meshes

**Implemented** (M5 step 5); the colour by height **read** from the original's OpenGL driver. `GroundMeshes` makes the
map's ground into triangles for the modern renderer (`render-modern.md` "The ground"), portable and without GL; the
renderer keeps them on the GPU and chooses per picture what it draws.

- **A chunk** (`GroundChunkBuilder`): a region (65.5 km) with its 16 sub-blocks and their cells (`map.md`): `begin`
  with the region's corner and the room given, `addRegion`, `addSubBlock` for each present, `finish`. Positions in
  metres from the region's centre (x east, y up, z the map's z), each tile's points in its level's units (the region's
  tile 4 m, a sub-block's 1 m, a cell's 1/4 m) from its block's centre. The ground lies at sea level: nothing is
  lowered as classic flat lowers its tiles (`render-classic.md` "The tiles' tree"), so the drawn ground is where the
  simulation's is (`sim::Ground`: 0 where no mesh face holds the point).
- **The tiles' polygons** (filled when the detail size is at least 2 and they have 3 corners): cut into triangles by
  ear clipping in integers (repeated and straight corners dropped; a polygon of no area makes nothing; one that has no
  ear left is closed as a fan and counted as forced: none in SCE 1.5); style 5, a style past the table or more than
  `0x400` corners left out; style 8, filled whatever the camera's flags, has a kind of its own
  (`GroundKind::FilledPolygon`). Each vertex keeps its tile's centre and level (the renderer's reach) and its style; the
  colours are frame indices (`10 +` the game's), a style's second colour and pattern (fill modes 1, 2, 4 and 5; the
  others solid). The **style 1 dots**: the first half of a style 1 polygon's corners, each a square of the dot
  symbol 3's side in colour `0xE`, drawn by the renderer when the camera's flag `0x10` is set (their polygon's layer +
  1). The **points** items: a square each of the symbol's side, its colour ramp's colour (`render-classic.md` "The
  tiles' items").
- **The layers** (`groundLayers`): the ground's ten styles ranked by their depths (`models.md`: the deeper first,
  equal ones by number), layer `2 × rank`, the style 1 dots `+1`, the points last (20). `finish` sorts the sea level's
  triangles by layer (a counting sort, stable); the renderer draws them in that order without depth: the original's
  painter's order of the ground, so coplanar layers never fight.
- **The meshes** (`render-classic.md` "The tiles' items": every face set): each face's triangles, a fan from its
  first corner, or cut by its ears as the tiles' polygons where a fan would turn back seen from above (a concave
  outline: 394 of `MAP.LBB`'s faces, 494 of `MAP0.LBB`'s; a fan would cover ground outside the face), with their own
  vertices per set (near; far and low), the kind telling which (`MeshNear`, `MeshFar` not low, `MeshLow` of
  both). A vertex's normal is the sum of its faces' normals in the set (Newell's, turned to the face's stored normal's
  side), made unit: the shape unchanged, the shading smooth across faces. A vertex keeps its mesh's centre and radius
  (the renderer's choice of the set and the far style). The near faces' colour (`meshShading`), as the original's
  OpenGL driver colours a mesh: over the near faces, the lowest and highest style colour and vertex height; a corner at
  height 0 its face's own colour, else `lowest + trunc((y - lowY) × (highest - lowest) / (highY - lowY))` (8-bit);
  one colour only: every corner its face's (the driver then fills the face flat, else smooth between its corners).
- **The contested faces** (`ContestedFace`, `FaceRivals`): the map's own data has faces that lie in almost one plane
  over a part of them: inside one mesh (a plateau's quad under the smaller faces on it) and in strips 32 to 64 m wide
  where two meshes of a sub-block meet. The original shows the one its draw list puts last; a depth buffer shows
  whichever its rounding favours, another with 16 bits than with 24. `findRivals` (a step of its own after each
  `addSubBlock`, else done by the next one or `finish`) finds the pairs of one set (near; far and low) whose triangles
  overlap from above at least 2 m wide and no more than 1 m apart in height. Their triangles come last among the
  meshes' (`contestedIndexCount`), a face's together. `contestedLayers` gives each face its layer under its rivals:
  from an eye the original's order (the nearer first corner over the farther by the original's approximate length; a
  far face by its mesh's distance and its number), equal ones and without an eye the earlier in the file over the
  later, which is also the face `sim::Ground` takes. SCE 1.5: 6,513 faces in 4,476 pairs in `MAP.LBB`, 4,390 in 3,254
  in `MAP0.LBB`, at most 10 layers. Not looked for: pairs across two sub-blocks, and a near face against another
  mesh's far one (which set is drawn depends on the distance); there the depth decides.
- **A region's neighbours** (`addNeighbour`): of a sub-block beside the region its meshes' near faces alone, in the
  region's own metres, without skirts or rivals, for who needs what the region's hills meet at its border
  (`render-modern.md` "The hills' relief").
- **The skirts** (`GroundKind::MeshSkirt`, `meshSkirts` counted): each near face's outer edge (used by that face only)
  with a corner above sea level, a quad straight down to sea level (a corner below it stays where it is) after the
  mesh's near faces: the corners' normals, the top's shade the corner's, the bottom's the face's colour by height at
  0, the mesh's centre and radius. Only the smooth look draws them (`render-modern.md` "The ground"); the drawn
  height (`drawnMeshHeight`) never takes them.
- **The reach** (`groundReach`): the original's numbers by the altitude (`render-classic.md` "The tiles' tree"): the
  rings of regions (1 to 4) and each level's reach in metres (a tile's centre at most so far): sub-blocks about
  35.6 km (19.6 km on the ground), cells 14.9 km, the dots' tiles 2.7 km.
- **The squares around the camera** (`GroundSquares`, `groundSquares`): the regions' squares from the camera's region
  out to `rings` (at most 8) each way, a square's region (block coordinates, wrapping in 16 bits), its centre (world
  units, not wrapped) and its nearest point's distance across the ground; the modern renderer's choice of the chunks
  wanted (`render-modern.md` "The ground").
- **The sea past the map's last regions** (`seaBeyondMap`, `kStyleSea`): over each square the renderer knows has no
  block of the map (`RegionState::Absent`) whose nearest point is within the reach, one quad of the sea's style
  (style 0: SCE 1.5's regions' tiles have polygons of no other style, checked on the game's map) from corner to corner,
  as a region's tile's polygon (kind `Polygon`, level 0, the tile's centre the square's, the style's colours and
  pattern), positions in metres from the camera across the ground; whole squares only, as many as fit.
- **The drawn height** (`drawnMeshHeight`): the near faces' surface under a point (the highest triangle holding it),
  for the test against `sim::Ground`.
- **Counts** (`GroundCounts`): polygons filled, left out and forced, points, dots, meshes and faces, sub-blocks,
  cells, the faces turning back and those of them cut by force; `full` when the room given was too small (the part left
  out).

## The smooth motion's math

`scene::smooth` (`PoseSmoothing`), portable and without `<cmath>`: what the modern renderer's smooth motion does to a
pose (`render-modern.md` "Smooth motion"), tested on every platform.

- **Numbers**: doubles; the square root (Newton's steps from the exponent's half), sine and cosine (the quarter turns
  taken out, then their series), the arc tangent of two (the argument halved twice, then its series).
- **A step's pose** (`stepPose`): the simulation's pose (1.14 axes, integer position) and velocity (world units a step)
  as doubles, the position exactly, the axes' quaternion (made square first; none for axes that mirror: such an
  object keeps its axes between the steps).
- **Interpolation** (`interpolate`): between two steps so many steps apart at a share of the interval; the ends exactly
  the steps' own integers and axes; the position on the Hermite curve whose tangents are the speeds times the steps
  (`hermiteTangent`: the move itself where the speed differs from it by more than a quarter and 2 units: a jump, the
  ground's contact), the orientation by the shortest turn (slerp).
- **Prediction** (`predict`): so many steps after the latest (0 gives it exactly), the position on by its speed (or the
  two steps' move where they disagree), the orientation on by the turn a step of the two latest steps (`power` of the
  turn between them); without the step before, the speed alone. A constant motion and a constant turn come out
  exactly; a turning flight leaves the speed's line by the circle's sagitta.
- **The correction** (`correctionFrom`, `applyCorrection`, `applyCorrectionShare`): the pose shown less the new
  prediction at the same moment (the position's difference, the turn between them), added to the new prediction by a
  share: over refreshes the share falls by 1/refreshes at each, the first refresh's included (each refresh's jump at
  most the correction over the refreshes, none left after the last); or a share the caller gives (the easing by time:
  `render-modern.md` "Smooth motion").
- **The picture's clock** (`PictureClock`): the estimate of a refresh's moment taken as it is when it moved more than
  a limit either way (a clock set anew), else never earlier than the refresh before.

## The frame snapshot

`FrameSnapshot`, taken after a frame's steps and filled at its picture's end: the step, the picture's number, the time,
the view and its camera, the eye's height, the g, the glare, the prediction, the time of day the picture draws with and
the one after its end, the fade, the frame's palette, the world's cloud layer, its height (the modern renderer
hides the sun below its top, `render-modern.md` "The sun") and its seven clouds (`DrawnCloud`; `cloudPlace` puts one into a square
of the world, `render-classic.md` "The cloud layer"), every object's drawn pose (at most 512) with its kind, flags and
the state words its model reads (`DrawnObject`). For the modern renderer's smooth motion (`render-modern.md` "Smooth
motion"): the latest step's time (`stepClock`, the world's clock; its state stands for `stepClock / stepsPerSecond`
s of the day: `stepTimeUs`, `stepLengthUs`), the steps a second (the simulation's rates) and the clock's speed; each
object's step pose (the drawn one without the original's prediction: an object with `0x4000` its pose, else its drawn
pose) and velocity in world units a step (the player's aircraft velocity, the others' velocity); the view's camera
relative to its subject ("The views"; the cockpit view's subject is left out of its picture by the modern renderer,
as classic's world does) and what the outside view's camera was placed from ("The outside view by the mouse and
touch"). `addFrameInputs` writes
the reference frames' inputs from it (`frames.md` "INPT: the picture's inputs"): the time of day's state (the sun, the ambient, the camera's
flags, the sun's height) as the picture drew with it, its refresh's step and countdown as they are after the picture's
end (**verified** 2026-12-20: the original's frames record them so). The camera's scale, half sizes and the world's
items are the renderer's. `worldDrawn` says whether the picture drew a world: not the clock's, nor the map's pictures
that keep the one drawn before; such a picture has no camera's inputs (`frames.md` "Frames without a world"), and the
glare is not made for it.

A smoke plume (`weapons.md` "The smoke plume") is an object of kind 0 with `plume` the index of its `DrawnPlume` (at most
128 a picture; more counted in `plumesLeftOut`): where it rises from (its object's position, else its own), its size and
age, whether it rises from an object, that one's velocity, axes and place in the snapshot. `farMark` marks what is drawn
as a mark far away (an aircraft, a guided missile), `modelScale` an effect's scale, `stepsLeft` the steps until it is gone (a guided body's too once it went off: its explosion is itself), `playerShownClock` the last
picture that drew the player's aircraft ("The bodies' state words").

A trail (`sim.md` "Trails") is in the snapshot as an object of kind 0 (no model) with `trail` the index of its
`DrawnTrail` (at most 64 a picture; more counted in `trailsLeftOut`): its position, kind, width's shift, colour, its
steps, age and width, `head`, `tail` and its 40 places, copied as they are at the picture (`render-classic.md` "The
trails"), and for the modern picture the object it follows (its place in the snapshot's objects; -1 once let go or its
object is out of the world) and its offset (`render-modern.md` "The objects"). The original's drawing writes the trail's `tail` back where it has faded; the snapshot keeps it read-only and
the renderers find the cut of the step before again (`render-classic.md` "The trails";
`sim.md` "What the simulation reads from the picture").

The flight's cells (`sim.md` "Ground objects and units"): the cells whose object lists the flight changed (the mission's ground
objects added, a hit, a crater; `CellList::changed`) are copied with their objects in their order (`DrawnCell`,
`DrawnCellEntry`: the place in the cell, the kind, the heading; at most 512 cells and 16,384 objects (the largest missions known need 10,451 with every map object kept; a window's flight logs once when more are), more counted in
`cellsLeftOut`), a ground unit's with its state words (`unitWords`, at most 8,192 words, "The model's state words").
The renderers draw a changed cell's objects from the snapshot instead of the map's file (`changedCell`), all of them
as the original's cells do (the map's own cells keep the original's object detail's choice).

### The model's state words

**Read**; **verified** 2026-12-20 by the reference frames (the player's Su-27 drawn in every outside picture). An
object gives its model 0x1C state words, read as its colour slots by its colour words and its parts' commands
(`models.md` "The parts"); no words (0): the model's own colours. The player's aircraft (`playerStateWords`):

| Word | Value |
|---|---|
| 0 | the lamps: 4 with the chute's switch on; then `0x11` (moving, intact), `0x112` with the ejection |
| 1, 2, 3 | the roll, pitch and rudder controls `<< 2` |
| 4, 5, 6, 9 | the moving parts 0, 1, 2 and 6 (`flight-model.md`) as their travel `<< 14` divided by their whole travel (`data.md` "FSIM.LBB as data") |
| 10, 11 | the side's two kinds (its markings; `data.md` "FSIM.LBB as data") |
| 12 | the aircraft's number `+ 0x68` |
| 13 | the first engine's rpm |
| 14 | the angle of attack when the speed is above `0x28`, else 0 |
| 15 | the angle of attack in the flight regime 0, else `0x400` |
| 16 | the leading edge's flaps `<< 14 / 0x222` |
| 17 | the Mach number |
| 18.. | the pylons' kinds of the stations 1 to the type's count of stations less one (0: empty) |

An AI aircraft (`aiStateWords`; the original's routine that writes an AI aircraft's state words for the drawing; **verified** 2026-12-22 by the original's own
routine, "Tests"): its switches' parts first moved on to the step's clock (a copy; the world's own of each AI aircraft
the view's camera draws as a model are moved on by `Views::moveDrawnSwitches` at the frame, as the original's drawing
does, since the steps read them: `sim.md` "What the simulation reads from the picture"; the copy gives the same for
those and the drawn look for one only the modern renderer draws), then the player's words 0, 4, 5, 6, 9 to 12 and 18..
from it, and:

| Word | Value |
|---|---|
| 0 | the chute's 4, then `0x10` when its speed is not 0, `1` when it is a target (`kObjectTarget`), else `0x102` |
| 1 | `-(roll rate << 3)` |
| 2 | `-((pitch rate << 5) + angle of attack)` |
| 3 | `yaw rate << 6` |
| 13 | the afterburner's part (5) as `travel * 500 / whole + 4000`: its flame grows from nothing at 4097 to whole at 4500 |
| 14 | the angle of attack when the speed is above `0x5A`, else 0 |
| 15 | the angle of attack |
| 16 | the part 4 `<< 14 / whole` |
| 17 | the Mach number |
| 26, 27 | a tail gunner's turret (its type's flag `0x40`, rounds at station 0): the azimuth and the elevation of its gun's lead at a target behind it, else 0, 0 (`AiAircraft::turretAim`, `ai.md`, verified by x86 against this drawing) |

Both aircraft's word 0 has `0x20` in the first picture that draws them after their gun fired (`Stations::gunFired`; the
original's drawing takes the bit back; **read**).

Its model is drawn turned by its sideslip (a heading's turn) and then its angle of attack (a pitch's turn) after the
pose's composition (`modelTurned`, `turnHeading`, `turnPitch`). Not followed (M6c): the model's flag `0x20` the
drawing clears (the stations changed, sent over the network).

Another computer's aircraft in a network game (`remoteStateWords`): as an AI aircraft's, but its word 0 has `1` unless
its pilot is out, the words 1 to 3 are `-8 ×` the roll rate, `-0x20 ×` the pitch rate and the yaw rate `<< 5`, it has no
words 26 and 27, and its model is turned by the angle of attack alone.

A ground unit (`unitStateWords`; the original's units' `drawState`; **read** 2026-12-22, built 2026-12-23,
**verified** by the original's own routines, "Tests"): each antenna turned towards its aim by at most `0x100` a step
since it last turned (`turnAntenna`; at most `0x7F` steps; the heading the shortest way in 14 bits), its bit 0 set
while it follows a target and cleared with the gun's `0x200` otherwise, its three words (bits, heading, pitch), the
antenna left so in the unit with `0x200` put out (the gun's fire shown once). The aim: a mount with a target its gun's
direction (`UnitMount::aimGun`, whether the gun may fire there or not) or its launcher's (`aimLauncher`), bit 0 on; a
fire channel its targets' (`UnitChannel::aim`), off; the heading `(atan2(-z, x) & 0x3FFF)` plus the unit's heading (16
bits), the pitch `atan2(y, length2(x, z))`; without a target heading 0, pitch `0x1C7`, as a sensor always. The turn is
the world's (the original's drawing writes it back; the steps never read it, `sim.md` "What the simulation reads from
the picture"): made by a picture that draws the world, for every unit of the flight's cells, where the original turns
only the units it draws as models (one not drawn for a while turns at once when it is drawn again, `0x7F` steps
allowing `0x7F00`: the two differ only where an aim moved faster than `0x100` a step meanwhile, and in the 16-bit
heading's multiples of `0x4000`).
The side's word is the third of the side's kinds' tables (`data.md` "FSIM.LBB as data") at the unit's side.

| Class | Words |
|---|---|
| combat | every mount's antenna, the sensor's, every channel's holding more than one target, the side's, three 0 |
| launcher | its first mount's, the side's |
| launcher with a radar | its first channel's, the first word kept the mount's, the side's |
| search radar, early warning | the sensor's, the side's |
| track radar, search and track | its first channel's, the side's |
| SAM site, plain object | none |

#### The bodies' state words

What a body in the air gives its model (`bodyStateWords`). **Verified** 2026-12-22 by the original's own routines (x86,
60,000 random states: the count, the words, the axes scaled) and by the frames of `CAS_1`, `GATTACK1`, `PINPOINT` and
`AIR6` that show them.

| Body | Words |
|---|---|
| a bomb | its state (its fins, its parachute) |
| a missile | 0, its age (its motor's flame) |
| a shell, a rocket | -1, the steps since it was made |
| an effect (an explosion, a decoy, a piece of an aircraft, a canopy) | 0, its age; its model scaled by its scale (none: as it is) |
| a store jettisoned | 0, 0, 0 |
| the ejection seat, its parachute | 1 while the parachute is still to come, else 0; the heading and the pitch it moves against in its own axes (the canopy's swing); its age |

An object destroyed shows it by its kind and its cell's (`weapons.md`); no word of its own.

A model may read more words than its unit writes (its nested models' colours moved on past them): the original reads
the bytes past its item in its draw pool, which are the item put on the list after it (the pool's items lie one after
the other, a model's `0x2A + 2 × words` bytes; `render-classic.md` "The draw list"). This program writes that item's
bytes there before the list is drawn (`WorldDraw::writePoolTails`) when it is a model's (its kind, sphere test,
distance, pose and state words) or the ground's dots (their count and dots); the item's first four bytes (an address of
the original's), any other item's and the last item's tail read 0. The Udaloy's (`SHIP1_LIVE-ship`) two dish antennae
do so (**verified** 2026-12-23: words past its 55 read, the picture differing whatever the unit's words; 2026-12-24,
M6e step 9: the item after it the ground's dots, written so, its 366 pixels to 9, the rest a polygon's point by 1 as the
two recordings disagree on too). Classic smooth the same (Marek, 2026-12-24, `decisions.md`): its `SHIP1_LIVE-ship`
picture then has a colour fewer, its ratchet 183.

## Tests

- `tests/unit/scene/ViewsTests.cpp` (every platform): the cockpit's corners for the whole screen; its pan down, up and
  across with the angles, the bottom, the fire control's look, the far right and the panel ejected; the fade by its
  level and the blend; the glare straight ahead, without the sun, below the clouds; the time of day's day time, the
  cockpit's light, the refresh every 9th picture; the drawn poses' shift; the view keys; the AI aircraft whose
  switches' parts the picture moves on (a model ahead, none behind, as a dot or beyond its distance, nor the cockpit's
  own).
- `tests/unit/scene/WeaponViewsTests.cpp` (every platform), a world without the game: F5 and F7 take the body the
  watched aircraft lets go and go back to it at its end, F2 does not; the chase camera behind its object, lagging after
  a jump; the seat taken by the views, the flight's end; the shake's pixel at every other picture until its pictures
  are out; a track's keys in the map are the map's.
- `tests/unit/scene/MapViewTests.cpp` (every platform), a world without the game: the map's commands and limits, the
  clock's digits, F10 entered (its rectangle, corners and flag), kept above 200,000 and drawn again, left with a
  picture's end; the marks' places and the click's pick, F4 starting at it; the clock's fast time and F10 with a
  modifier.
- `tests/unit/scene/OtherViewsTests.cpp` (every platform), a world without the game: the tower's place beside the
  subject's path, looking at it, its zoom by halves and the halving given back, its place kept and found again; F4's
  units in the list's order round it, the camera raised, the numpad's turn, a ship's place not moved for a unit, the
  seat's let-go; F8's ship, its place's keys and limits, the eye kept out of the ship's box when near; F6 behind its
  object following no weapon, its numpad; F9's target: only an aircraft that is a target and near, round the list,
  the Shifts' sides, the camera behind the player looking at it, let go when far and by the view's command. The state words: `tests/unit/fsimcode/EffectOriginalTests.cpp`, its last case (Windows x86, with the game).
- `tests/unit/scene/PadlockTests.cpp` (every platform), a world without the game: the next aircraft at each press, the
  look at 45 degrees, what the keys let go of; who is not chosen; the hold's 80 pictures before and from `FM12` on; an
  aircraft gone; the airfield, the ground's point; the pan's floor.
- `tests/unit/fsimcode/CockpitViewOriginalTests.cpp` (Windows x86, with the game): 2,000,000 calls of the original's
  the cockpit view's command (random pans, states with and without a padlock, keys but numpad *, the ejection, the HUD's
  height): the pan, its angles, the picture's offset, the state, the view's bottom and the fire control's look the same
  (**verified** 2026-12-20, with a padlock on 2026-12-22).
- `tests/unit/fsimcode/PadlockOriginalTests.cpp` (Windows x86, with the game): 12,000 runs of 120 pictures and keys
  (numpad * a tenth) by the original's own cockpit view over random aircraft, airfields, modes, versions and subjects,
  the state carried on: the look, the pan, the view's bottom, the fire control's look, the target, its point, the hold
  and the camera the same after each (**verified** 2026-12-22: 1,269,035 pictures, 170,965 keys).
- `tests/unit/scene/MenuSceneTests.cpp` (every platform): the menu's scene: which of a mission's bytes change, the aircraft
  in the middle of its room and farther away in a narrow one, the night lightened and the day left.
- `tests/unit/scene/OutsideLookTests.cpp` (every platform): a drag's turn by the window's height and its inversions,
  the pitch held, the heading wrapped; the wheel's notches (and a half notch) and the pinch zooming within the
  settings' limits, the views' limits taken back; e^-x, the angles wrapped; the look shown eased by its time constant
  the same in one refresh and in seven, the shortest way across the half turn, at once without easing; one finger's
  drag, two fingers' pinch, a third ignored, the finger left dragging on; the camera placed with the look none the
  original's exactly over angles and distances, a quarter turn of the look turning the direction a quarter round, the
  pitch and the zoom cut to the original's limits; the placed camera turned a quarter round at twice the distance (still
  looking at its object, its axes square), and raised to its floor; the numpad's steps followed evenly at 60, 144 and
  240 Hz (a key held for 3 s, the half turn crossed), the same in one refresh and in nine, to the view's own camera
  exactly, at once where the picture changes; the placed camera moved back by the lag the camera of the steps before;
  the camera's keys told from the others, a held one given again once a frame though the frames come up to 5 ms late.
- `tests/unit/scene/OutsideLookGameTests.cpp` (the desktop, with the game; skipped without): `T_FTOFF.MIS` on its
  runway and `T_FREEF.MIS` in the air, 600 steps headless in the outside view with the scene, a look before every
  picture round and round, far below the object (135 degrees down, cut to straight below), nearer and farther: no eye below the ground's
  height and the margin (or the original's lowest) unless raised as far as the original raises it, the look's pitch
  raised by the views (at every picture on the runway), and each flight's trace the same as without the look.
- `tests/unit/scene/CockpitSidesTests.cpp` (every platform), five pictures the test writes laid out as the cockpit's:
  the clip widened only at the frame's edges; at the frame's own clip only the front; widened, all five in their
  places, every pixel of the canvas the cockpit's at its place (the edges between them continuing, a picture's gap
  undrawn, the world above the sides); moved with the pan; nothing without a cockpit, with a damaged picture or too
  little room.
- `tests/unit/fsimcode/AiOriginalTests.cpp` "the AI aircraft's state words for its model" (Windows x86, with the
  game): 200,000 random AI aircraft (every type and version, switches on their way and the clock up to 0x60 steps on
  or a little back, random stores, speed, rates, flags, number and side) drawn by the original's
  the routine of an AI aircraft's state words into an item with random axes: the count and all 0x1C words, the item's axes after the
  model's turn and the switches the drawing moved on the same as `aiStateWords` and `Switches::advance` (**verified**
  2026-12-22).
- `tests/unit/fsimcode/SensorsOriginalTests.cpp` "a unit's antenna turned for its model" (Windows x86, with the game):
  1,000,000 calls of the original's turning of an antenna (random antennae, aims, clocks within and past the 0x7F steps and
  wrapping, on and off): the three words, the item's count and the antenna left turned the same as `turnAntenna`
  (**verified** 2026-12-22).
- `tests/unit/fsimcode/UnitFireOriginalTests.cpp` "a unit's state words drawn" (Windows x86, with the game): 12,000
  random units of every class with words (combat units, launchers and radars of SAM sites; mounts with targets or not,
  guns and launchers, channels with their targets, antennae turned lately or long ago) drawn by the original's
  `drawState` of their class into an item: the count, every word and every antenna left in the unit the same as
  `unitStateWords` (**verified** 2026-12-23).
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
- `tests/unit/scene/SmoothingTests.cpp` (every platform): the square root, sine, cosine and arc tangent against known
  values; quaternions from axes and back (a mirror refused, slerp and powers of a turn); interpolation exact at the
  steps' times (one and two steps apart), a straight constant motion along its line, a jump's straight line, a 9 g turn
  at 300 m/s followed within 0.05 units; prediction exact for a constant motion and turn (and two steps apart, and
  without the step before), the 9 g turn within its sagitta at 1/16 s and at 1/128 s steps; the correction eased
  over 1, 4 and 9 refreshes, each refresh's jump within its share; the picture's clock held and jumping; the scene's
  slots with a fraction of 0 the original's, half a step on half way.
- `tests/unit/scene/PictureDataTests.cpp` (every platform): the scene's slots by the camera's flags and the steps,
  the seed's slots and past the table; colour words resolved through the model's words and the scene's slots, words
  past them counted; the flat and lit shades; the random numbers; a part's visibility by the scene's slot and the
  model's inverted word; a model's part written by the test, its commands decoded (each source, the colours moved on,
  a table interpolated, negation, the flips, an unknown operation, a value before a table); the bands' ground levels
  at two altitudes; the styles past their tables.
- `tests/unit/scene/GroundMeshesTests.cpp` (every platform): the reach and rings by the altitude; the layers' order
  (equal depths by number); the near faces' colour by height (the lowest and highest, the share truncated, one colour);
  a chunk written by the test (a region with four polygons: style 3 deepest, style 5 and one too fine left out; a
  sub-block with a mesh of a near and a low face, a style 1 triangle, an L in a cell and a points item): the counts,
  the triangles' layers in order, the units of each level, the L's triangles covering its area, the dots' and points'
  squares, the mesh's centre, colours, normal and the drawn height on its slope, its two skirts (their corners, kind
  and shade, their walls' area, not the drawn height); polygons of no area, repeated and
  straight corners; too little room; an arrowhead face covering its own area only; two faces in one plane rivals and
  last, a neighbour by an edge and a face 5 m above them not; the rivals' layers from either side, without an eye, at
  equal distances and by the far faces' numbers; the sea past the map's edge over squares present, absent and unknown
  with the
  reach cutting the outer ring: a quad on each absent square's corners within the reach and none elsewhere, points
  across the rings under exactly one quad there and under none anywhere else, whole squares when the room is short.
- `tests/unit/scene/GroundMeshesGameTests.cpp` (the desktop, with the game, and `REBORN_TRACES_DIR` for the second
  case): every chunk of `MAP.LBB` and `MAP0.LBB` made (155 each, 525 sub-blocks, 14,383 polygons filled, none forced,
  4 left out; 834 and 929 meshes, 7,567 and 6,980 skirts; the faces turning back, the contested ones and their pairs as
  recorded), every region's tile's polygon of the sea's style, the sea level's triangles before
  the meshes', the largest chunk within the room
  (46,413 vertices, the skirts included); the player's points of the four references (8,961) under the drawn surface against
  `sim::Ground`: within 1.25 m everywhere (the simulation's heights are whole metres on a face's plane through its first
  corner); 16 points of T_FTOFF_CLIMB's climb lie over a face the original's own test refuses (its outline's test,
  `map.md` "The ground's heights"), drawn 100 m high where the simulation's ground is 0 m: the original draws it so
  too (**measured** 2026-12-20). Its other cases, the hills' light and the shadows laid on the ground, are
  `render-modern.md`'s ("The hills' relief", "The shadows on the ground's shape").
- `tests/unit/scene/OverlayTests.cpp` (every platform): the formats' texts, the tape's labels, the aircraft symbol's
  turn, the list's state and its thick lines, the HUD's box, the list drawn by the rasteriser.
- `tests/unit/scene/HudWorldTests.cpp` (every platform): a HUD drawn from a layout made by the test: its record (the
  parts, their first items, the subject); its world-bound parts made again at the step's attitude within a pixel of
  the list's, the same texts; at sub-pixel attitudes the pitch line, the tape's ticks and labels and the turned
  aircraft symbol where computed.
- `tests/unit/scene/GlyphTraceTests.cpp`, `tests/unit/scene/GlyphTraceGameTests.cpp`: `pictures.md` "The glyphs
  traced".
- `tests/unit/fsimcode/HudDrawOriginalTests.cpp` (Windows x86, with the game): the original's whole HUD drawn over
  120,000 random states, about 20,000 in each master mode (2.8 million calls of its driver, caught in the driver's
  table), and the helmet's sight as its cockpit view draws it over 60,000 (26,610 of them with the sight): every call
  the same as the list's items, none skipped (**verified** 2026-12-22). The inputs are written into both sides, so
  `hudInputs`' reading of the world is not covered here (the frames cover the ground mode's).
- `tests/unit/fsimcode/HudOriginalTests.cpp` (Windows x86, with the game): 40,000 random calls of the original's
  `RotatePoints` (random aspects, angles, points) and 20,000 of its heading label (its `sprintf` the C library's),
  and 112,000 texts of the original's HUD and status line formats against the C library's `sprintf`: the same
  (**verified** 2026-12-20).
- `tests/unit/scene/OverlayFramesGameTests.cpp` (the desktop, with the game and `frames/`; skipped without): each
  flight flown headless with the scene and its overlay; at each frame of the manifest, the overlay started from the
  state the frame's 3D world left, then against both runs: the primitives after `world.items` item by item and field
  by field (the symbols', fonts' and pictures' hashes as the recorder makes them; in F1 the radar screen's items,
  at its own centre, are put apart and counted), then our overlay drawn by the rasteriser over the frame's own 3D world
  against its final picture, wherever the runs agree and no primitive of the radar screen lies. The slip balls are
  moved by the recording's own number of pictures. **Verified** 2026-12-22 on all 18 flights: every item the same (of
  the cockpit's AIR1 1,012, T_FTOFF_CLIMB 4,456, AIR6 5,410, CAS_1 1,208, PINPOINT 1,152) and every compared pixel the
  same. With the mirrors (the flights `-mirrors`, the option on): the mirrors' own primitives (`target` 0) put apart,
  the items after them in the state they left, the mirrors' boxes left out of the pixels (their pictures are the
  world's, compared by `frame-*`).
- `tests/unit/fsimcode/MirrorOriginalTests.cpp` (Windows x86, with the game): the original's loading of a mirror of the
  game's three files and 2,000 random ones with random screen aspects (the item's place and box, the picture's row and
  size, the eye, the corners, the view rectangle and scale the same as `mirrorEye`'s and `mirrorCorners`'), and its
  its drawing of a mirror (the scene left out) copying a random picture through the spans from random centres and clips, 2,600
  times: the frame the same as `copySpans`' byte for byte (**verified** 2026-12-24).
- `tests/unit/fsimcode/InstrumentsOriginalTests.cpp` (Windows x86, with the game): the original's own instruments, made
  by its start's routines, asked whether they show and drawn over 60,000 random pans and padlocks, two random states
  each (7.0 million calls of its driver): the same, none skipped (**verified** 2026-12-22). `instrumentInputs`' reading
  of the world is not covered here (the frames cover it, but no recorded frame of the cockpit has a lamp of a
  failure, a warning or the radar warning lit, or more than 4,700 kg of fuel).
- `tests/unit/fsimcode/RadarScreenOriginalTests.cpp` (Windows x86, with the game): the radar screen's camera placed
  400 times as its two looks place it, 2,000 tiles' transforms through it, and the map's setup with points of the world
  through it at 20,000 random headings, places and zooms: the same as the original's.
- `tests/unit/scene/InstrumentsTests.cpp` (every platform): on tables and an HSI's file made by the test, which
  instruments show by the pan and the padlock, and each kind's drawing at values worked by hand.
- `tests/unit/data/InstrumentTablesTests.cpp` (every platform): the tables from a PE file made by the test, a needle's
  curve, the HSI's file; damaged ones refused. The lamps' words and the g-meter's marks by the state:
  `tests/unit/sim/WorldGameTests.cpp`.
