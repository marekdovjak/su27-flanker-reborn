# The modern renderer

## Overview

`render/modern` draws a flight's picture from the frame snapshot with OpenGL (ES 2.0's features, `render-gl.md`) at the
window's own resolution: the picture F12 shows by default (`app.md` "The modern picture"). It reads only the snapshot;
nothing it does reaches the simulation. State (M5 steps 4, 6, 7): the camera, the sky's and the ground's bands as a
backdrop in two looks, the sun's picture, the depth's passes, the objects (the object list's and the map's cells', their
models as GPU meshes with their parts, shadows, light points and marks), the smooth motion between the simulation's
steps in three ways (off, interpolation, prediction; Marek chooses after step 8's measurement). The ground's tiles and
meshes, the overlay and the cockpit come with M5 steps 5, 8 and 9 (`roadmap-plan.md`). Each step is measured
against classic flat by the share of the view's pixels whose colours agree (`verification.md` "The modern picture
against classic flat").

## Scope

Owns the modern picture: its camera, the backdrop, the sun, the depth's passes, the objects (the models' meshes, which
objects are drawn and how, their shading), the smooth motion (the steps kept, the poses and the camera made for a
refresh's moment), its shaders and the pictures it captures for the comparison. The
smooth motion's math on single poses is `scene`'s (`scene.md` "The smooth motion's math"). Not here: the view's camera,
the palette, the bands' tables and their colours, the models' format, their parts' commands and colour words
(`scene.md`, `models.md`), the GL layer (`render-gl.md`), the classic
renderer the comparison is made with (`render-classic.md`), the window's loop and the modern pictures' run (`app.md`),
the RGB comparison (`frames.md` "frame-diff").

## Key Files

- `src/render/modern/ModernCamera.h`, `src/render/modern/ModernCamera.cpp` — the camera on a target: the original's
  projection, the field of view, positions relative to the camera, the matrix, the depth's passes.
- `src/render/modern/SkyBackdrop.h`, `src/render/modern/SkyBackdrop.cpp` — the elevation over the target, the bands'
  slices, the backdrop's triangles in both looks, the sun's place.
- `src/render/modern/ModernRenderer.h`, `src/render/modern/ModernRenderer.cpp` — the renderer: its programs, the
  tables and the sun's picture given, the frames handed over, a picture drawn, a picture captured.
- `src/render/modern/SmoothMotion.h`, `src/render/modern/SmoothMotion.cpp` — the smooth motion: the latest steps
  kept and paired, the picture's moment, the three ways, the camera composed, the report for the frame times.
- `src/render/modern/ModelMeshes.h`, `src/render/modern/ModelMeshes.cpp` — a model and its nested ones as meshes: the
  polygons cut into triangles, the lists, the levels, the colour entries, the decals' layers, the parts, the shadow.
- `src/render/modern/ModernObjects.h`, `src/render/modern/ModernObjects.cpp` — a picture's objects: which are drawn,
  their level of detail, their parts posed, their colours resolved, the shadows and the marks (portable, no GL).
- `src/render/modern/ObjectPainter.h`, `src/render/modern/ObjectPainter.cpp` — the meshes on the GPU, the models'
  and the marks' programs, the objects drawn in a depth pass.
- `src/render/modern/CMakeLists.txt` — the library `reborn::render_modern` (`scene`, `sim`, `render/gl`).
- `src/app/ModernPictures.h`, `src/app/ModernPictures.cpp` — the renderer set up from the settings and the game's
  `sun.img`; the modern pictures beside the classic frames (`app.md`).
- `tests/gl/ModernTests.cpp`, `tests/gl/GlTestContext.h` — its tests in `reborn_gl_tests`.
- `tests/gl/SmoothMotionTests.cpp` — the smooth motion on snapshots the tests write (no context needed).
- `tests/unit/render/ModernObjectsTests.cpp`, `tests/unit/render/ModernObjectsGameTests.cpp` — the meshes and the
  objects without GL (in `reborn_unit_tests` where the app's libraries are built), with the game every model and the
  levels of detail against classic flat's.
- `tests/modern/`, `tests/tools/ModernAgree.cmake` — the comparison with classic flat per reference flight.

## The camera

`ModernCamera::place` takes the view's camera (`scene.md` "The views": the pose, the view's rectangle, its corners at
a distance) and the target's size:

- **The original's projection**: the view's centre from the corners and its half sizes as the classic camera's
  prepare makes them (`render-classic.md` "The camera"); the pixels per unit of tangent `half × distance / corner`.
- **On the target**: scaled by the target's height over the view's (the original's vertical angle kept), the view's
  middle across in the target's middle; a wider target shows more at the sides. The original's pixel `i` is the
  target's continuous `(i + 0.5) × scale`: at 640 x 480 the modern camera projects where the classic one does.
- **The field of view** (`field-of-view` in the settings, `app.md`): 0 the original's; else the vertical angle in
  degrees over the target's height, the view's axis in the target's centre, the pixels' shape the original's.
- **Positions**: the camera's position the simulation's integers; every other position relative to it, the
  difference in 64 bits, then a float (`relative`); the axes normalised. The matrix (`matrix`, column-major) takes a
  relative position to clip space: the projection above, the near plane to -1, the far one to 1.
- **The depth's passes** (`depthPasses`): from 8 units to 400 km, more than one depth buffer holds at its bits. The
  range is split geometrically, each pass at most `2^bits / 1024` far over near (24 bits: 2 passes; 16 bits: 4), the
  farthest first, the depth cleared before each. The window's depth bits are its own (`platform.md`); a capture's
  target has 16. The objects are drawn in each of them (the ground joins them with M5 step 5).

## The backdrop: the sky's and the ground's bands

The bands (`models.md` "The picture's tables") behind everything, without depth, as triangles made on the CPU:

- **The elevation** of each point of the target is affine in its position: the original's numbers (the horizon's dip
  from the altitude, the corners' offsets from the axes' climb, `render-classic.md` "The sky's and the ground's
  bands") computed exactly as the original does (the x86 layer: 32-bit divisions, 16-bit sums), then spread over the
  target by the camera's tangents. The corners' highest and lowest elevations are the original's at its own size and
  their multiples on a wider target. A boundary lies half of the original's pixel higher than the line: the original
  fills the pixels its slices' edges run through and draws the lower slice over the upper (measured: the most pixels
  agree with classic flat so).
- **The slices** (`sliceBands`): the original's loop, from the highest elevation down: the bands above it passed
  over, a band below the horizon skipped while the cut is less than `0x200` above its level, a level view one slice.
- **The pieces**: the target's rectangle clipped to a piece's elevations (two half planes), its corners' colours.
  At most `kMaxBackdropVertices` corners.
- **The looks** (`look` in the settings, `--look`):
  - **flat**: each slice in its band's two colours (the frame's palette, indices 10 + the band's) and its 4 x 4
    pattern, chosen per pixel by the target's row and column (`row & 3`, `column & 3`, as the software driver's fill
    mode 1): classic flat's look at any size.
  - **smooth** (the default, `decisions.md` 2026-12-20): bands independent of the view. Above the horizon each sky
    band's colour (its two mixed by its pattern's share, `scene`'s `bandColour`) at its level, a gradient to the next,
    the first band's above; below the horizon each ground band's colour at its top (the bands the original skips as
    thin merged into the next), a gradient down, the last band's below; the horizon itself sharp.
- The colours are the frame's palette after the picture's end: the time of day, the fade and the glare in it
  (`scene.md` "The palette"). The target is first cleared to the horizon's sky colour (`scene`'s `horizonSkyBand`).

## The sun

`sunPlace`: shown when the camera's flags have `2`, the camera is not below a cloud layer's top (its height +
`0x3200`) and the sun's direction lies ahead (more than about 5 degrees short of a right angle off the axis; the
original's `0x346C` ahead is not followed: the picture's place is the projected direction, and a target clips it).
`sun.img` (`pictures.md`) as a texture of its indices and its gaps, looked up in the frame's palette when drawn,
nearest sampling; its hot spot (forms 1 and 2; form 0's top left corner, `render-classic.md` "Pictures") at the
projected place, scaled by the target's pixels per the original's, its corner on whole pixels. The glare is the
palette's (`scene.md`).

## The objects

`ModernObjects::build` decides a picture's objects on the CPU (portable: it is tested without a context);
`ObjectPainter` draws them. The original's rules are `render-classic.md` "The objects" and `models.md`; what differs
here is how they are drawn and the multipliers.

- **The meshes** (`ModelMeshes`, built once when the models are given, `ModernRenderer::setObjectModels`): every
  kind's model and the models nested in it (by their bytes' place: one mesh each), vertices in the model's units.
  Polygons are cut into triangles by ear clipping in the plane they face most (up to 128 corners, concave ones and
  corners repeated; a fan where the ears fail). Five lists: the faces, the detail faces (drawn where the level's flag
  1 says), the lines and loops (flag 2), the light points, the shadow's faces. A level is the ends of the lists its
  faces reach (the original's face counts; a model without levels one level of all its faces, lines and lit). Each
  vertex holds its face's plane, its front and back colour entries (none: not drawn from that side; the side is the
  eye's, per draw, as the original's), a patterned face's second colour and pattern, and a smooth face's corner normal.
  A model's side lists (`models.md` "The tables") are not used: every face of the level is drawn and the depth hides
  the far ones. A face lying on an earlier overlapping face of the same plane is a decal a layer over it; a mesh whose polygons are
  all in one plane is planar (a marking).
- **The colour entries**: the model's colour words, each once by its use (a polygon's, a flat one's, a light's),
  resolved per draw with the object's state words and the scene's slots (`scene`'s `resolveColour`) into a ramp, a
  base and a light: own colours fixed, flat ones by the ambient, lit ones by the ambient and the sun per normal, as
  classic's shading; the shader takes the shade continuous in the smooth look and in the original's steps in the
  flat one. A patterned face: the flat look its 4 x 4 pattern by the target's pixels, the smooth look its two colours
  mixed by the pattern's share (a clear bit transparent).
- **Which objects** (as classic's, `render-classic.md` "The objects"): the object list's (not those on the ground,
  the cells hold them; the cockpit's subject not in the cockpit view) within their kind's draw distance times the
  objects' multiplier; the map's cells' objects within the original's cells' reach (the tiles' tree at level 4, by
  the altitude) times the multiplier (capped, `kMaxCellReach`), kept by the objects' detail (`object-detail`, the game's
  `su27.ini` by default) as classic's; each outside the view's frustum (its sphere, widened by half) left out.
- **The level of detail** from the original's distance over the size factor: the target's pixels per unit of tangent
  over the original's view's, times the detail multiplier. At 640 x 480, the original's field of view and the
  multipliers 1 the factor is 1 and the original's integers are used: the level, the model or glyph of a cell's
  object and the far kinds' marks are classic's (tested at every reference frame). A larger target or detail draws
  each level and model nearer to the camera's pixels as the original would at its size.
- **Marks**: an aircraft beyond half its kind's draw distance (a kind nearer than 20,000) a point, past three
  quarters a pixel's, else the far glyph's size times the target's scale; a cell's object too small for its model
  the same. Points of the palette's colour, at least a pixel.
- **The parts** posed each picture: the tree of nested models, object kinds and colour slots' kinds (`models.md`
  "The parts"), each part's pivot, then its commands decoded by `scene`'s `PartCommands` (the state words, the
  slots, the random values; the same seed as classic's) composed in floats with the game's sine table; a flipped axis
  mirrors. A part past the level's faces is not drawn. A planar part's model (a flag, a number) is drawn
  `kFlatPartLayers` layers over what it lies on, and the same again over each flat part drawn before it in the same
  plane (the original draws a model's faces and parts in order, the later over the earlier; with depth they would
  fight).
- **Light points** at night (the scene's slot 0): a pixel beyond the model's half size, else the dot symbols' sizes by
  the distance, times the target's scale.
- **Shadows** by day (the camera's flag 1): the model's shadow faces (and its shadow list's parts; a part without a
  shadow of its own flattened whole) flattened along the sun onto the ground's height under the object (`sim`'s
  `Ground`; a cell's object its own height), the sun at least `0x251E` high, black by pattern 8, a few layers over
  the ground; within the shadow's distance.
- **The layers**: a decal's pull towards the camera, a small share of its distance per layer (the faces' decals, the
  planar parts, the ground's flat kinds, the shadows): the original draws them in order; here the depth decides.
- **Drawing** (each depth pass, `ObjectPainter::draw`): the models with depth (`LEQUAL`), then the shadows (`LESS`:
  each pixel darkened once where the shadow's triangles meet exactly), then the marks; blending for the smooth
  look's patterns and shadows. The palette is the frame's (a texture; the frame index looked up in the shader).
- **With the smooth motion** the object list's objects are drawn at its poses (their distances from the position
  rounded to the integers), the scene's slots and the time of day at its moment; the cells' objects do not move.
- **Settings** (`app.md` "The settings file"): `object-distance` multiplies the reach, `detail` the size factor,
  `object-detail` keeps the cells' objects (0 to 3 or `game`). `ObjectsReport` counts what a picture drew.

## Smooth motion

The simulation's state moves once a step (1/16 s; our live flights' split is 0, `decisions.md` 2026-12-19) and its
frames come at most 32 times a second; a display refreshes 60 to 240 times. The smooth motion draws each refresh at
its own moment, every object and the camera alike, by one of three ways (`smooth` in the settings, `--smooth`;
`app.md`). Which is the default is Marek's choice after M5 step 8's measurement (`decisions.md` "Waiting" 1).

- **The hand-over** (`takeFrame`): the window gives each simulation frame's snapshot as it ran, whatever is shown
  (`app.md` "A flight in the window"). A frame with a new step is kept beside the latest steps (`kKeptSteps`), its
  objects paired by id with the step before (the same place in the list first, else searched); a frame without a
  step replaces the latest (the same state; its view, camera and palette); steps farther apart than
  `kMostStepsApart` (or at another rate of steps) are a jump of the clock: the steps kept are dropped. Each frame's
  advance of the flight's time is kept for the frames' spacing (the largest of the latest `kFrameSpans`).
- **The picture's moment** (each refresh, `refresh`): the latest frame's time plus the loop's clock since that frame
  was due (the pacing's moment, so the frame's time and the loop's clock go on together; `app.md`) times the clock's
  speed (0 stopped: the moment stays). It never goes back from the refresh before unless it moved more than
  `kClockJumpSteps` steps (`scene`'s `PictureClock`).
- **Off**: the snapshot as it is: the drawn poses (with the original's own prediction of the files below `FM15`) and
  the view's camera; the picture of the classic modes.
- **Interpolation**: the moment a step and the frames' spacing earlier (a step's state is known only at the frame
  after its moment; with less the picture would wait at every step), between the two kept steps around it, positions
  on the Hermite curve by the steps' speeds, orientations by the shortest turn; never back from the refresh before
  (held instead, as when the delay grows with the time sped up). Behind the newest state by that delay; nothing
  ahead of the simulation.
- **Prediction**: from the latest step, positions on by its speed (the two latest steps' move where the speed does
  not describe it), orientations on by the turn of the two latest steps, at most a step and the frames' spacing ahead
  (then held until the next frame). When the next step comes, the pose shown at the refresh before is compared with
  the new prediction at that moment and the difference eased away over `kEaseRefreshes` refreshes (each refresh moves
  the pose by at most the difference's share); only for objects the last refresh drew (not after classic flat was
  shown, nor after a jump of the clock).
- **The poses** are the step's own (`DrawnObject::pose`, without the original's prediction) with its velocity (world
  units a step); positions in doubles of world units, orientations as quaternions (`scene.md` "The smooth motion's
  math"). The step's length is the snapshots' (`stepsPerSecond`), never assumed: at 1/128 s steps the same. An
  object new (not in the steps paired), a jump of the clock or a snapshot the window did not hand over (a capture,
  the modern pictures) is drawn as the latest at once.
- **The camera** each refresh from its subject's smoothed pose and the view's camera relative to it (`scene.md` "The
  frame snapshot"): the cockpit's eye and look turned in the subject's axes, the outside view's offset added in the
  world's with the view's own axes; a view changed takes effect at once. The renderer places its camera from it twice:
  rounded to the simulation's integers and 1.14 axes for what is computed as the original's (the sky's elevations,
  `skyBackdrop`), then `ModernCamera::refine` with the exact pose (the position's part past the integers kept apart:
  `relative` and `relativeSmoothed` subtract it).
- **The moment's other uses**: `momentSteps` and `momentFraction` give the scene's turning and blinking slots at the
  poses' moment (`scene`'s `SceneSlots::set` with a fraction, `models.md` "The scene's slots"); `timeOfDay` is the
  time of day of the step the moment lies in (the palette stays the latest frame's).
- **The report** (`SmoothReport`, the frame times' columns, `app.md` "The frame times"): the moment, the moment the
  poses stand for, how far behind the picture's moment they are in the wall clock's µs, the reach, and prediction's
  correction when a step came (the camera's subject's in units and degrees, the largest of any object, how many).
  M5 step 8 measures by it. The player's eight 128 Hz poses of a step are not handed over (**planned** if step 8 asks
  for them: `sim` would give them to the snapshot as a record only, and interpolation would follow them for the
  player).

## Drawing and capturing

`ModernRenderer::draw(snapshot, sinceStepUs, width, height)`: the smooth motion's refresh (its poses and camera; the
snapshot's own when off or not handed over), the viewport, the clear, the camera placed from the smooth motion's
(nothing more without tables, a view or a projection: `DrawReport::placed`), the backdrop, the sun, the objects built
(at the smooth motion's poses, `motion().object(i)` of the snapshot's object i) and drawn in each of the depth's
passes; what it did in `report()` (the objects' counts in `objects`), the smooth motion's in `motion().report()`. `capture` draws into a target of its own (`render-gl.md` "Drawing with
the layer") and reads its RGBA pixels back, the bottom row first; the app writes them as a 24-bit BMP (`app.md` "The
flight's pictures"). The shaders are GLSL ES 1.00, high precision where the fragment shader has it.

## Tests

`tests/gl/ModernTests.cpp` in `reborn_gl_tests` (`render-gl.md` "Tests"): without a context the camera (the classic
projection at 640 x 480, the vertical angle kept at 16:9, the field of view's setting, positions far apart relative in
64 bits, the matrix against the projection, the near and far planes), the depth's passes at 24 and 16 bits and fewer
places than passes, and the bands' slices (the thin bands skipped, a level view); with the hidden window's context
the backdrop flat (each pixel its slice's colour and pattern) and smooth (the colours at their levels, the gradient
between, the horizon), the sun (its pixels at the hot spot, a gap, hidden by the flags, the clouds and behind the
camera) and the depth's passes reported. ctest's `modern-agree-<flight>` (`verification.md`) compares whole flights.

`tests/unit/render/ModernObjectsTests.cpp` (every platform that builds the app's libraries; no context) on a model
and tables written there: a concave polygon and one of 128 corners cut into triangles; a model's lists, levels,
colour entries, part, shadow and planar flag; its vertices' decal layer, back colour and smooth normals; an object at
its level with its part posed where classic's 16-bit transform puts it, its colours, its light points at night,
farther a mark, past its reach nothing, the detail and the distance multipliers and a larger target moving them; the
cockpit's subject and the objects on the ground not drawn. `tests/unit/render/ModernObjectsGameTests.cpp` with the
game: every model of `SHPLIB.LBB` builds (no mesh short of room); with the reference frames, the six reference
flights flown headless and at each frame's step classic flat's world drawn (its levels told by
`WorldDraw::setLevelFunction`) and the modern objects built at the original's settings: every model classic drew is
among the modern objects (the list's by kind and distance, the cells' within 2 m) at the same level.

`tests/gl/SmoothMotionTests.cpp` (no context) on snapshots the tests write, at steps of 1/16 s and of 1/128 s: off
draws the snapshot as it is; interpolation exact at the steps' times, half way at half way, held at the latest; the
cockpit's eye and look composed in the subject's axes; prediction exact for a constant motion, held at its reach, a
slower step's correction eased with each refresh's jump within the correction's share; a new object, a jump of the
clock and a snapshot not handed over drawn as they are; frames paced every 31 ms with refreshes at 144 Hz: every
refresh moves a constant motion by the same distance in both ways (no hold, no jump). The math itself:
`tests/unit/scene/SmoothingTests.cpp` (`scene.md` "Tests"). The same trace with each way: `app-window-smooth-*` and
`app-window-independence-smooth-*` (`app.md` "Tests").

## Traps

- `near` and `far` are macros of the Windows headers: no name of that spelling in a header a Windows file includes
  (nor as a local in a source file that includes them).
- A model's flat parts in one plane (the fin and its flag) need the ranking above: a fixed layer for all of them
  leaves the later one hidden in the earlier.
- The meshes' tables are fixed arrays of several megabytes: `ModelMeshes` and `ModernObjects` live on the heap.
- The renderer holds the backdrop's corners, the tables and the smooth motion's kept steps (about a megabyte): make
  it on the heap.
- `ModernCamera::relative` of a braced position is the integer one; a smoothed position goes to
  `relativeSmoothed` (an overload of the same name would make `relative({x, y, z})` ambiguous).
- The pattern's rows go by the target's rows from its top (`gl_FragCoord` counts from the bottom): the fragment
  shader counts them from the target's height.
