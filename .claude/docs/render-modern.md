# The modern renderer

## Overview

`render/modern` draws a flight's picture from the frame snapshot with OpenGL (ES 2.0's features, `render-gl.md`) at the
window's own resolution: the picture F12 shows by default (`app.md` "The modern picture"). It reads only the snapshot;
nothing it does reaches the simulation but the scene's overlay list it draws. State: the
camera, the sky's and the ground's bands as a backdrop in two looks, the sun's picture, the depth's passes, the map's
ground (its tiles' polygons, points and dots, its meshes) as far as the ground's distance multiplies the original's
reach, the objects (the object list's and the map's cells', their models as GPU meshes with their parts, shadows,
light points and marks) as far as the objects' distance multiplies theirs, the smooth motion between the simulation's
steps in three ways (off, interpolation, prediction; prediction by default), the 2D overlay (the
cockpit, the HUD, the status line) at the target's resolution, the cockpit's pictures beside the panel in a
window wider than 4:3; and, in the smooth look, each with a setting to switch it off, the night's lights, the fade, the hills'
relief, the sea, the soft smoke, flames and clouds, the shadows on the ground's shape. Each step is measured against classic flat by the share of the
view's pixels whose colours agree (`verification.md` "The modern picture against classic flat"); its pictures in
OpenGL ES 2.0 against those of desktop GL 3.3 (`verification.md` "The modern picture in OpenGL ES 2.0"). Its parts
without GL (the camera, the backdrop's geometry, the smooth motion, the overlay's layout, the models' meshes and the
objects) are portable code built and tested on every platform, Symbian included; the parts that draw (the ground's
cache, the objects' painter, the overlay, the renderer) with the app, with the tests, and on Symbian for the menu's live scene
and the modern look's flight (`build.md` "The libraries and their rules").

**For a small graphics chip** (the Symbian phones' menu and flight, `player.md` "The live background", "The modern look")
the renderer has these choices, off elsewhere but for the gathering (on Android and the iPhone too): `create`'s `Parts::Smooth` (the ground's and the objects' shaders without
what only the flat look needs, `REBORN_SMOOTH_ALONE`) and `Parts::SmoothWorld` (the same without the overlay), the
overlay's `kSmallOverlay` (below, "On a small graphics chip"), `setModelsAsNeeded` (below, "The meshes"), `setGroundBudget`
(below, the ground's building), `setGathering` ("The objects gathered"),
`setMirrorsInTurn` and `setScreenSteps` ("Before the picture itself"), `setGroundCells` ("The ground in cells"), `setRange` (the nearest and the farthest the
world is drawn, where a picture's own are known: fewer passes of the depth) and distances shorter than the settings offer.

## Scope

Owns the modern picture: its camera, the backdrop, the sun, the depth's passes, the ground's cache on the GPU and its
drawing, the objects (the models' meshes, which objects are drawn and how, their shading), the smooth motion (the steps kept, the poses and the camera made for a refresh's moment), the 2D overlay's
drawing, its shaders and the pictures it captures for the comparison. The smooth motion's math on single poses is
`scene`'s (`scene.md` "The smooth motion's math"). Not here: the view's camera, the palette, the bands' tables and
their colours, the models' format, their parts' commands and colour words, the overlay's list, its parts and the HUD's
world-bound parts made again (`scene.md`, `models.md`), the
ground's triangles made from the map's blocks (`scene.md` "The ground's meshes"), the blocks themselves (`map.md`), the
glyphs traced (`pictures.md` "The glyphs traced"), the GL layer (`render-gl.md`), the classic
renderer the comparison is made with (`render-classic.md`), the window's loop and the modern pictures' run (`app.md`),
the RGB comparison (`frames.md` "frame-diff").

## Key Files

- `src/render/modern/ModernCamera.h`, `src/render/modern/ModernCamera.cpp` — the camera on a target: the original's
  projection, the field of view, positions relative to the camera, the matrix, the depth's passes.
- `src/render/modern/SkyBackdrop.h`, `src/render/modern/SkyBackdrop.cpp` — the elevation over the target, the bands'
  slices, the backdrop's triangles in both looks, the sun's place.
- `src/render/modern/ModernGround.h`, `src/render/modern/ModernGround.cpp` — the ground: the chunks wanted around the
  camera, built a little each picture and kept on the GPU, the dots near the camera, drawn in each depth's pass.
- `src/render/modern/PackedCorners.h`, `src/render/modern/PackedCorners.cpp` — the ground's corners in the smallest types
  that hold them ("The corners packed"; portable).
- `src/render/modern/HillRelief.h`, `src/render/modern/HillRelief.cpp` — the hills' relief: the pieces' normals and
  shades joined over their borders, the finer looks' tile ("The hills' relief"; portable, no GL).
- `src/render/modern/SeaLook.h`, `src/render/modern/SeaLook.cpp` — the sea's look: the styles that are water, the numbers
  of a picture, where the whole map has sea, the waves' tile ("The sea"; portable, no GL).
- `src/render/modern/SmokeLook.h`, `src/render/modern/SmokeLook.cpp` — the soft smoke: a picture's billows, sorted, an
  effect's puffs between two steps, their light, the billows' tile ("The soft smoke"; portable, no GL);
  `src/render/modern/SmokePainter.h`, `src/render/modern/SmokePainter.cpp` — they drawn.
- `src/render/modern/CloudLook.h`, `src/render/modern/CloudLook.cpp` — a cloud's model as soft pieces ("The soft
  clouds"; portable, no GL).
- `src/render/modern/FlameLook.h`, `src/render/modern/FlameLook.cpp` — which models are a flame, a flame as a soft body
  along its axis ("The soft flames"; portable, no GL).
- `src/render/modern/TileNoise.h` — the noise the hills' and the smoke's tiles are made of (portable, no GL).
- `src/render/modern/ShadowGround.h`, `src/render/modern/ShadowGround.cpp` — which faces of the ground a shadow lies on
  and where it is cut ("The shadows on the ground's shape"; portable, no GL).
- `src/render/modern/GroundCells.h`, `src/render/modern/GroundCells.cpp` — a region's triangles sorted into cells, the
  ranges a view may show (portable, no GL).
- `src/render/modern/ModernRenderer.h`, `src/render/modern/ModernRenderer.cpp` — the renderer: its programs, the
  tables, the sun's picture and the map's files given, the frames handed over, a picture drawn, a picture captured.
- `tools/smooth-measure/` — the smooth motion measured on a recorded flight's steps (`performance.md`).
- `src/render/modern/SmoothMotion.h`, `src/render/modern/SmoothMotion.cpp` — the smooth motion: the latest steps
  kept and paired, the picture's moment, the three ways, the camera composed, the report for the frame times.
- `src/render/modern/OverlayLayout.h`, `src/render/modern/OverlayLayout.cpp` — the overlay's mapping onto a target,
  the HUD's anchor at the nose and its attitude at the picture's moment (portable, no GL).
- `src/render/modern/ModernOverlay.h`, `src/render/modern/ModernOverlay.cpp` — the 2D overlay drawn: the vectors, the
  glyphs' atlas, the cockpit's pictures kept and smoothed, the cockpit's sides in a wide window, the HUD's world-bound parts, the status line.
- `src/render/modern/PictureTiles.h`, `src/render/modern/PictureTiles.cpp` — a picture's region in tiles: which show nothing,
  which hide all under them ("The cockpit's tiles"; portable, no GL).
- `src/render/modern/ModelMeshes.h`, `src/render/modern/ModelMeshes.cpp` — a model and its nested ones as meshes: the
  polygons cut into triangles, the lists, the levels, the colour entries, the decals' layers, the parts, the shadow.
- `src/render/modern/ModernObjects.h`, `src/render/modern/ModernObjects.cpp` — a picture's objects: which are drawn,
  their level of detail, their parts posed, their colours resolved, the shadows and the marks (portable, no GL).
- `src/render/modern/GatheredObjects.h`, `src/render/modern/GatheredObjects.cpp` — the map's objects that stand still put
  into one list of triangles; no GL.
- `src/render/modern/ObjectPainter.h`, `src/render/modern/ObjectPainter.cpp` — the meshes on the GPU, the models'
  and the marks' programs, the objects drawn in a depth pass.
- `src/render/modern/Stars.h`, `src/render/modern/Stars.cpp` — the night sky's stars: the catalogue, how strongly they
  show; `src/render/modern/LampGlow.h` — a lamp's round point, its sizes, its light and the shaders' part (portable, no
  GL).
- `src/render/modern/PictureFade.h`, `src/render/modern/PictureFade.cpp` — the soft change of detail: how much of a
  thing shows by its distances now and then, where the eye was then, the shaders' part (portable, no GL).
- `src/render/modern/CMakeLists.txt` — the library `reborn::render_modern` (`scene`, `sim`; with the app `render/gl`
  and the parts that draw).
- `src/app/ModernPictures.h`, `src/app/ModernPictures.cpp` — the renderer set up from the settings (the distances,
  the detail and the objects' detail among them), the game's `sun.img`, the flight's map files and the objects'
  models; the modern pictures beside the classic frames
  (`app.md`).
- `tests/gl/ModernTests.cpp`, `tests/gl/GlTestContext.h` — its tests with a context in `reborn_gl_tests`.
- `tests/unit/render/ModernCameraTests.cpp` — the camera, the depth's passes and the bands' slices (no context).
- `tests/unit/render/SmoothMotionTests.cpp` — the smooth motion on snapshots the tests write (no context).
- `tests/unit/render/OverlayLayoutTests.cpp` — the overlay's mapping and the HUD's anchor (no context).
- `tests/unit/render/StarsTests.cpp` — the stars' catalogue and strength, a lamp's sizes (no context).
- `tests/unit/render/PictureFadeTests.cpp` — the fade's shares and the eye's history (no context).
- `tests/unit/render/PackedCornersTests.cpp` — the corners packed and read back as the shader does (no context).
- `tests/unit/render/HillReliefTests.cpp` — the hills' pieces joined, the relief's tile (no context).
- `tests/unit/render/SeaLookTests.cpp` — the waves' tile, the map's sea, the sun's glint (no context).
- `tests/unit/render/SmokeLookTests.cpp` — the billows' tile, the pieces' order and places, an effect between two steps
  (no context).
- `tests/unit/render/CloudLookTests.cpp` — a cloud's outline filled, its pieces' shades, near and far (no context).
- `tests/unit/render/FlameLookTests.cpp` — a flame's layers, its density from the side and from behind (no context), on
  the model `tests/unit/render/FlameSample.h` writes.
- `tests/unit/render/ShadowGroundTests.cpp` — the faces a shadow lies on, on a ridge the test writes (no context).
- `tests/unit/render/GroundCellsTests.cpp` — the ground's cells: nothing seen is left out, the order kept (no context).
- `tests/unit/render/PictureTilesTests.cpp` — a picture's tiles (no context).
- `tests/gl/ModernOverlayTests.cpp` — the HUD's angles and attitude, the overlay drawn.
- `tests/gl/MapObjectsTests.cpp` — the gathered objects' picture against each drawn by itself (its other cases:
  `render-map.md`).
- `tests/unit/render/ModernObjectsTests.cpp`, `tests/unit/render/ModernObjectsGameTests.cpp` — the meshes and the
  objects without GL (in `reborn_unit_tests` where the app's libraries are built), with the game every model and the
  levels of detail against classic flat's.
- `tests/modern/`, `tests/tools/ModernAgree.cmake` — the comparison with classic flat per reference flight.
- `tests/tools/ModernEs2.cmake` — its pictures in OpenGL ES 2.0 against desktop GL 3.3 per reference flight.

## The camera

`ModernCamera::place` takes the view's camera (`scene.md` "The views": the pose, the view's rectangle, its corners at
a distance) and the target's size:

- **The original's projection**: the view's centre from the corners and its half sizes as the classic camera's
  prepare makes them (`render-classic.md` "The camera"); the pixels per unit of tangent `half × distance / corner`.
- **On the target**: scaled by the target's height over the view's (the original's vertical angle kept), the view's
  middle across in the target's middle; a wider target shows more at the sides. The original's pixel `i` is the
  target's continuous `(i + 0.5) × scale`: at 640 x 480 the modern camera projects where the classic one does.
- **The axis** (`CameraTarget::axis`, `ModernRenderer::setAxis`; 0 in a flight): pixels the picture slides to the right,
  unstretched; the menu's scene has its aircraft beside the buttons by it. `setGroundWhole` has that scene's ground
  made whole before a picture is drawn, not a part a picture, and that of a flight's first picture on a PC and the Mac
  (`app.md` "A flight in the window").
- **The field of view** (`field-of-view` in the settings, `app.md`): 0 the original's; else the vertical angle in
  degrees over the target's height, the view's axis in the target's centre, the pixels' shape the original's.
- **Positions**: the camera's position the simulation's integers; every other position relative to it, the
  difference in 64 bits, then a float (`relative`); the axes normalised. The matrix (`matrix`, column-major) takes a
  relative position to clip space: the projection above, the near plane to -1, the far one to 1.
- **The depth's passes** (`depthPasses`): from 8 units to 400 km, more than one depth buffer holds at its bits. The
  range is split geometrically, each pass at most `2^bits / 1024` far over near (24 bits: 2 passes; 16 bits: 4), the
  farthest first, each beginning with the farthest depth everywhere. The window's depth bits are its own
  (`platform.md`); a capture's passes are 16 bits' (its target's depth has 16, or 24 where the driver packs it with the
  stencil; the picture may not depend on which, "The ground", the contested faces). The ground and then the objects are
  drawn in each (below).
  **Between two passes the depth is drawn, not cleared** (`ModernRenderer::forgetDepth`): one rectangle over the
  viewport at the farthest depth, without a colour. For a chip that draws in tiles a clear in the middle of a picture
  ends all its tiles and begins them again (`player.md` "What the E7's and the X7's driver wants"). The same on every
  platform: on the PC (2026-12-29, some 2,900 pictures of 25 sets) the pictures are what the clear gives, in no more
  time. The passes do not share the depth's range out between them (`depthRange`): on the E7 and the X7 the ground of
  the far pass then covered an aircraft near by, and that of the near one a hill farther off (as if the chip did not cut
  at the ends of such a range).

## The backdrop: the sky's and the ground's bands

The bands (`models.md` "The picture's tables") behind everything, without depth, as triangles made on the CPU:

- **The elevation** of each point of the target is affine in its position: the original's numbers (the horizon's dip
  from the altitude, the corners' offsets from the axes' climb, `render-classic.md` "The sky's and the ground's
  bands") computed exactly as the original does (the x86 layer: 32-bit divisions, 16-bit sums), then spread over the
  target by the camera's tangents. The corners' highest and lowest elevations are the original's at its own size and
  their multiples on a wider target. A boundary lies half of the original's pixel higher than the line: the original
  fills the pixels its slices' edges run through and draws the lower slice over the upper (measured: the most pixels
  agree with classic flat so). **The smooth look leaves the dip out** (`skyElevation`'s `dipped`): its horizon at the
  eye's level, where the drawn flat world's ground meets the sky. With the dip (about `sqrt(altitude in m) / 1500`
  radians, 1.2 degrees at 940 m) the ground's far end and every far hill's foot lie above the dipped horizon, so the
  hills beyond `altitude / dip` (about 50 km at 940 m) stood on the sky's band below them: floating (Marek,
  2026-12-20, T_FREEF_TURNS). The original lowers nothing to meet its dip (its tiles only `0x200` units, render-classic
  "The tiles' tree"), and the flat look keeps the dip as classic flat has it.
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
    thin merged into the next), a gradient down, the last band's below; the horizon itself sharp. A program of its own,
    a corner's colour alone: finding a pattern at every pixel is dear for a small chip.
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

The picture (45 x 45) is a yellow ring, a checkerboard of yellow and white inside it and one of yellow and gaps at its
edge (with a few grey and blue-green pixels), meant to be seen as mixed colours at 640 x 480; enlarged, its squares show. **The smooth look** mixes them, as
it mixes every other pattern (2026-12-31, asked for by Marek): `mixedSunRow` takes each pixel with its neighbours (1 2 1
across and down: a checkerboard becomes its two colours' mean exactly), the colours times the alpha, into a texture two
pixels wider on each side, sampled linearly and blended. The renderer makes it again only when a colour of the sun
changes in the palette (the time of day, the fade, the glare). **The flat look** keeps the original's pixels. Off in the
renderer by default (`setSunMixed`): the game switches it on on every platform but Symbian (`setUpModern`), where the
smooth look too shows the original's sun.

## The ground

`ModernGround`: the map's ground (`map.md`) as `scene`'s chunks (`scene.md` "The ground's meshes": a region's tile,
its 16 sub-blocks and their cells as triangles, metres from the region's centre) kept on the GPU.

- **The cache**: at most `kChunks` (320) chunks, each in at most 8 parts of at most 65,536 vertices (16-bit indices,
  `render/gl`'s `nextMeshPart`), the sea level's parts and the meshes' apart. Each picture (`prepare`) wants the
  regions around the camera's: smooth, those whose square comes within the haze's end (below); flat, the original's
  rings (1 to 4 by the altitude, `render-classic.md` "The tiles' tree") times the ground's distance; at most 8 rings.
  A chunk not wanted is kept until its slot is needed (the least recently wanted, never one of this picture).
- **The building**, a little each picture: the nearest chunk wanted and not built first, in up to 35 steps (the region's
  block read and added, each sub-block's and then its faces' rivals, the layers sorted, the upload); a step that reads
  a block or uploads, or finds the rivals among more than 300 faces, is heavy, and a picture does at most `kHeavySteps`
  (1) of them (the cheap steps, absent blocks, up to 256), and with
  the renderer's clock (`setClock`) begins none past `kBuildBudgetUs` (0.5 ms; `setGroundBudget`) of the picture's building. A block is
  read through `scene`'s `TerrainBlocks` from the flight's map files (`sim::MapFiles`, the classic renderer's, the
  library read once). `capture` builds all of it first. Measured on SCE 1.5's map: a chunk is made in at most 15 ms,
  about half of it the rivals'
  (the largest 46,413 vertices, 64,779 indices, its skirts included), a heavy step takes at most about 1.6 ms (the upload), T_FREEF_TURNS
  at 144 Hz misses no refresh by it.
- **The horizon** the sea level's cut and the haze's colour are taken from is the backdrop's: the view's camera the
  picture's camera was placed from (`prepare`'s `view`: the smooth motion's at the picture's moment, never the
  snapshot's own), computed once a picture (`GroundReport::horizon`); with prediction the two would differ by the
  altitude and the turn of a step's part.
- **What a picture draws**, chosen per vertex by the vertex shaders ("The ground's programs"; a vertex left out goes
  beyond the far plane, its triangle with it):
  - The tiles' polygons, points and style 1 dots (`GroundKind` -1 to 2) when their tile's centre is within the
    original's reach of its level (region, sub-block, cell: `scene`'s `groundReach`, the altitude's share and
    distances) times the ground's distance; the polygons by the camera's flags (with `0x4` only those of kind -1,
    style 8; style 5 makes none; the shader leaves the style's number unread: `player.md` "The live background"), the points by `0x8`, the style 1 dots by `0x10` (`models.md` "The time of day").
  - The meshes within the meshes' reach: the sub-blocks' reach times the ground's distance (so no mesh disappears
    while its ground is drawn; the original's own limit `0x4650` is not used). Near faces within `4000 m` beyond its
    radius and `5000 m` (both times the ground's distance), else the far set with the far style by `1750 m` steps,
    the low set when the camera's flag `0x2000` is off; the meshes only with the flag `0x1000`. The smooth look draws
    the near faces always and also the meshes' **skirts** (`scene.md` "The ground's meshes": each near face's outer
    edge above sea level carried straight down to it), so a mesh whose edge stands above the ground at 0 m (a quarter
    of SCE 1.5's meshes start 1 to over 200 m up) shows no backdrop under its edge; the flat look leaves them out.
  - **The sea past the map's last regions** (smooth only, `decisions.md` 2026-12-20 "The map's edge in the modern
    mode"): past them the simulation's ground is the sea at 0 m (`map.md` "The ground's heights"), so each square of
    the regions wanted whose chunk is built and has no block of the map (no region, no sub-block) gets one quad of the
    sea's style (`scene`'s `seaBeyondMap`, `scene.md` "The ground's meshes": style 0, the style of every region's tile's
    polygon in SCE 1.5) from corner to corner, made each picture on the CPU relative to the camera as a region's tile's
    polygon (level 0, its tile's centre the square's): the same reach, style flags, colours (the two mixed by the
    pattern's share, unlit as the map's sea) and haze as the map's own sea, so the map's polygons end in nothing that
    shows. A square not yet built gets none (it is drawn when its chunk is). The flat look keeps the original's edge
    (past the regions the ground's band, as classic flat). In SCE 1.5 the map's edge lies at least about 230 km from
    every mission's start: at a ground's distance of 4 no square of the sea is drawn at any mission's first
    picture, at 64 (the default) some 20 to 45, far in the haze (measured 2026-12-20); it shows when a flight nears the edge.
  - The dots near the camera (flag `0x200`): made each picture on the CPU as the original makes them
    (`render-classic.md` "The tiles' items": the level 6 tiles the tree reaches unprojected, 24 points or 8, the
    symbol's side by the distance), the original's reach, not multiplied; light grey when the colour under the first
    dot is one of the day's two (the topmost polygon there or the ground's band), else black.
- **The order**: in each depth's pass, the sea past the map's last regions (only where no region is, so it fights
  nothing), then the sea level's parts without the depth test (nothing lies below sea level, so the layers' painter's
  order alone is right and nothing fights), the dots, then the meshes with the depth
  test (less) and writes, their contested faces last (below). The sea level's fragments above the horizon's level are
  discarded (the original's sky bands
  are drawn over its ground there). A chunk is drawn in a pass when its sphere (its highest point) meets the pass's
  depths and the view's four sides.
- **The contested faces** (`scene.md` "The ground's meshes": faces of the map in almost one plane, where a depth buffer
  of 16 bits and one of 24 would each show another): a part of their own in each chunk, its indices sorted by the
  faces' layers (`scene`'s `contestedLayers`) and drawn from the topmost, each layer `kLayerShare` (1/2048) of its
  distance farther in depth only (the uniform `under`; its place on the target unmoved). The face on top keeps its true
  depth, so what stands on the ground and the shadows meet it as before; the others go under it by more than a
  16-bit buffer's step at any distance. The flat look takes the original's order from the eye, looked at once a
  picture for the chunks drawn and sent again only when it changed (`GroundReport::contestedOrdered`); the smooth
  look the file's order, the simulation's ground, the same from everywhere (no face changes as the eye moves).
- **The looks**: flat, the original's colours from the frame's palette (frame indices `10 +` the game's), each
  pattern chosen per pixel 4 x 4 as the backdrop's, the far styles by distance; smooth, every mesh its near faces
  shaded by height as the original's OpenGL driver does it (`scene.md` "The ground's meshes": the colour per corner),
  far ones in the far styles' colours (below), lit by the sun through the vertex's normal (ambient + sun light × the normal toward the sun, over the same for flat
  ground, kept between 0.5 and 1.5), the polygons' two colours mixed by the pattern's share, and a haze from 15 % of
  the haze's end to its end toward the ground's colour at the horizon (`groundHorizonColour`): the haze's end is the
  meshes' reach, so the ground's end is never an edge.
- **A far hill's colour** (smooth; `decisions.md` 2026-12-27): the original draws a mesh past `radius + 4000 m` in its
  far styles, whose colours go toward the ground's in the distance, and none past `0x4650` m; near shades kept to the
  haze (57 km at the ground's distance 64) would make a dark strip under the horizon. So a vertex keeps its near shade
  to 5,000 m (the original's most for the near set), then goes over the far styles 1 to 8, one each 1,750 m, blended
  without steps, and stays at the last from 19,000 m; a style's colour is its two of the frame's palette by its
  pattern's share, so it follows the hour. The metres are the original's, not times the ground's distance, and the
  vertex's own, not its mesh's, so neighbouring meshes show no edge. The sun's factor lies over it, so the relief
  still reads: with a low sun (19:30) the lit sides are lighter than the ground around them. **At night** such a
  colour is held to at most 1.35 times the lightness of the ground at the horizon (`farHillColour`, its hue kept): the
  last far styles are up to seven times as light as the low ground then (22:00: `15 42 40` over `5 12 6`), at
  distances where the original draws no hill, and they would glow. From 5:00 to 21:00, and from high up at any hour,
  the colours are under that by themselves. The uniforms `farStyles` and `meshes` carry it (the flat look's own
  numbers else), so it costs no uniform and no texture read.
- **The models' shadows** are the objects' ("The objects").

### The ground's programs

A small chip pays for all that a program holds at each corner and each pixel, and one with a `discard` anywhere in it
looks at the depth only after the pixel's work (`player.md` "What the E7's and the X7's driver wants"). So each part of the
ground has a program with what it needs and no more (`ModernGround::ProgramKind`):

| Program | What it draws | `discard` |
|---|---|---|
| `Flat` | the flat look, all of it; not made for a picture of the smooth look alone (`Parts`) | the sea level above the horizon |
| `Level`, `LevelPoints`, `LevelLamps` | the smooth look's sea level: without points, with them as squares, with them glowing | above the horizon; a lamp outside its circle |
| `Meshes` | the meshes that neither come nor go, and the contested faces | none |
| `MeshesCome` | those that may ("The fade") | in the pixels not theirs |
| `Dots` | the dots near the camera | none |
| `Hills`, `HillsCome` | the two of the meshes with the hills' relief (below); made only while it is on | as theirs |
| `Sea`, `SeaPoints`, `SeaLamps` | the three of the sea level with the sea's look ("The sea"); made only while it is on | as theirs |
| `FarSea` | the sea from the ground's reach to the horizon, with them | above the horizon |

The smooth look's have the same numbers one by one, from texts they share; the vectors a program does not read are off while
it draws. The sea past the map and the dots are the same in each depth pass and sent once a picture.

### The hills' relief

This program's own addition (the setting `hill-relief`; only in the look `smooth`). The map's hills are pieces (a mesh each,
834 in SCE 1.5), and each has normals and a colour by height of its own, so where two meet the light and the colour jump:
only about a sixth of their corners lie on a corner of another piece. Four settings (`Relief`; the game's default `smooth`):

| Setting | What |
|---|---|
| `off` | each piece by itself, lit at its corners, by the programs `Meshes` and `MeshesCome`: every pixel as without the relief |
| `smooth` | the light and the colour go over the pieces' borders; lit at each pixel |
| `fine` | the same, with gullies and ridges in the light and a little in the colour, half as strong as `strong` |
| `strong` | the same at full strength |

- **The borders** (`HillSeams`): each corner of a near face takes the normal and the shade of the triangles of other
  pieces within 96 m, the nearest the most, together at most as much as its own. The shape and what lies over what
  stay. A region's border is one as any: before a region is built, its 20 sub-blocks around are looked at
  (`GroundChunkBuilder::addNeighbour`, near faces alone). On SCE 1.5's map the normals of the 301 corners at the
  regions' borders are 0.21 apart before and 0.02 after (`GroundMeshesGameTests`).
- **The building** gets 20 steps before the region's own (a block read each, most of them kept from the regions
  beside) and up to about ten before its upload, `kJoinedAtOnce` indices each. Only a block really read
  (`TerrainBlocks::holdsSubBlock`) and a slice over `kFewJoined` indices count as heavy steps, so the ground is whole
  about as soon as without the relief.
- **Gullies and ridges**: a tile of 256 x 256 slopes and shades (`makeReliefTile`, made by numbers when the relief is
  first on; nothing of it from the game or another source), laid from above twice, its sides 2.6 km and 620 m, whole
  times in a region. It turns the normal; nothing of the ground moves. None at sea level (it grows to 120 m), a
  third on gentle ground, all of it on a slope, and less again past 40 degrees.
- **The light**: the sun's and the ambient of "The looks"; in `fine` and `strong` the ambient a fifth more
  toward the sun and what is brighter than flat ground held back, so that the relief reads in the shade too. The hills are
  up to about 6 % lighter by it.
- **What it costs**: a pixel of a hill two texture reads and the light; more bytes for a corner, since a shade between
  two is no whole number ("The corners packed"). On this PC's integrated chip little (`performance.md`, the hills' relief);
  an Android tablet's GPU takes 1.1 ms more for `fine` and 0.3 for `smooth` and holds its 60 pictures a second (the same place), so a weaker device begins with it too. No phone is measured.
- Between off and another setting every region is made anew, the nearest first and what is not made at all before it;
  each is drawn as it was until it is, so the ground stays whole (`Chunk::again`). Between the others only the programs
  change. Without its
  programs (a driver that refuses them) it is off and the log says so. The renderer's own default is off: Symbian's
  picture, the editor's map (`render-map.md`) and the radar's screen have none of it, but for the joined
  borders in the radar's.
- **Known**: down a steep slope seen from the ground the gullies are drawn out, since the tile is laid from above. Tried
  2026-12-29 and left: taken from the slope's sides too they are not, but it doubles the texture reads and softens the
  gullies everywhere, which is not the look chosen.

### The sea

This program's own addition (the setting `sea`; only in the look `smooth`). The map's water is flat polygons of one colour a
style; here the sky is seen in it and the sun glints on it. The shape, the place and the order of what is drawn stay. Four
settings (`Sea`; the game's default `soft`, Marek chose it and the others from pictures, `decisions.md` 2026-12-29):

| Setting | What | Texture reads a pixel besides |
|---|---|---|
| `off` | one colour, by the programs of the sea level: every pixel as without the look | none |
| `soft` | the sky in the water and the sun's glint, the water as rough everywhere | none |
| `waves` | waves of two sizes besides, and the dots near the camera left out over water | 2 |
| `strong` | patches of wind that make the waves higher and lower, and a little foam on them | 4 |

- **Which polygons are water**: those of the styles 0, 3, 4 and 6 (`map.md` "The format", the water). A corner does not
  say its style, so the shader knows them by their colour's place in the palette, one for each style.
- **The colour**: the water's own from the frame's palette, and the more of the sky the flatter it is looked at
  (Fresnel, less for a rough sea, as a wind's slopes average it). The sky is two of its bands' colours, the lowest one and one
  high up, by where the pixel's mirrored line goes. So it follows the hour and the pilot's sight by itself.
- **The sun's glint**: how many of the small slopes turn the sun to the eye (a normal spread of them), only where the sun
  is seen (`sunSeen`: the camera's flags, no clouds above the eye), warmer and weaker toward the horizon, held to a
  share a setting has, so that a low sun makes no white column. It fades to black or red as the palette does.
- **The waves**: a tile of 512 x 512 slopes (`makeWavesTile`, made by numbers when they are first on; nothing of it from the
  game or another source), laid twice, its sides 190 m and 840 m, drifting with the flight's time (`setMoment`, the smooth
  motion's). Each level of the texture keeps how steep the level before was, and what no longer shows as a wave makes
  the water rougher: far away the glint is wide and calm, and nothing flickers. The patches of wind are the same tile's
  noise, 12 and 28 km, turned against one another and weaker with the distance, so that they do not repeat to the eye.
- **The far sea**: past the ground's reach the picture has the ground's band alone, land's colour. With the look on, a wall
  round the eye drawn first in the farthest pass shows the sea there up to the horizon, in the colour the sea's haze ends
  in (its own and the sky's): each pixel's place on the ground is looked up in `SeaMask`, the whole map in
  squares of 4 km by the regions' own polygons. The mask is made from the map's file, a region at each picture (all at
  once for a captured one), so the far sea comes in a few seconds after the start, over a second.
- **What it costs**: `performance.md`, the sea: little on a PC, 2.8 ms of the GPU for `soft` on the
  Android tablet, which keeps its 60 pictures a second; no phone is measured, and a weaker device begins with it too. **Between two pictures** (`setSea`, the page of a flight) another setting makes its programs
  and, with waves, their tile; what is known of the map's water stays but for off, nothing of the ground is made anew,
  and the same setting again makes nothing. Without its programs (a driver that refuses them) it is off and the log says
  so; the flight's page does not try them again until its row is changed (`setModernSettings`' `before`). The renderer's
  own default is off: Symbian's picture has none of it, nor has the radar's screen or the editor's map (`render-map.md`).
- **Known**: the sky in the water is two colours, not the picture of the sky: no clouds, no hills and no lamps in it.

### The ground in cells

Off by default (`ModernRenderer::setGroundCells`, before the map's files are given); for a chip that is slow over corners it
then throws away. A region has tens of thousands of them and a view shows about a tenth. On a PC the processor's time for
the lists is as much as the chip saves, and some tens of pixels in a picture are a shade apart, the most 9 of 255 (the styles' colours
come from a texture of 8 bits, below; measured 2026-12-29).

- When a region is built, the triangles of each part are sorted by where they lie (`GroundCells`, 8 x 8 cells of a
  region), a range of indices with its box for each cell. Only triangles of one style change places among themselves, so
  what lies over what stays the builder's.
- For each pass a view's ranges are chosen by the view's six sides, the reach of their tiles' level and of the meshes, and
  what the camera draws at all (dots, points, the far sets), and their indices are sent anew. A range that may show is
  never left out. Of the meshes the ranges that certainly neither come nor go are
  first in the list (`GroundCells::chooseMeshes`), for the program without a `discard`.
- In the smooth look **the contested faces** are drawn with the meshes' other faces, each corner carrying its face's
  layer, instead of a draw a layer. The layers are made in the look the region was built in, so a change of the look
  builds the regions again.
- The colours of the styles are in a texture of the palette, one for the view and one for the radar screen's look, so
  neither is sent again at every change between the two.

### The corners packed

A corner (`GroundVertex`) is 20 floats when it is built; on its way to the chip (`PackedCorners`, on every platform) each
of its five vectors takes the smallest type that holds it, by what a part's corners have: whole numbers in bytes or 16 bits, a
normal as shares in 16 bits, else floats; what the shader does not read is left out. The whole map takes 6.1 MB instead
of 15.7.

- **The places** at sea level are counted from their tile's centre in its level's steps (4 m, 1 m, a quarter of a metre), as the
  map's files have them: a region is too wide for 16 bits in the finest. A mesh's that crosses the region's edge are counted
  from the mesh's own centre in metres. The shader puts them back (`tiled`), so nothing is rounded.
- With the hills' relief a mesh's shade is a share between two, so its colours are floats, 12 bytes more a corner.
- Every number but a normal's stays exact; the pictures with and without (`ModernRenderer::setGroundPacked`) are the same.

## The objects

`ModernObjects::build` decides a picture's objects on the CPU (portable: it is tested without a context);
`ObjectPainter` draws them. The original's rules are `render-classic.md` "The objects" and `models.md`; what differs
here is how they are drawn and the multipliers.

- **The meshes** (`ModelMeshes`, built once when the models are given, `ModernRenderer::setObjectModels`; with
  `setModelsAsNeeded` one at each picture from the first that asks for it, and the objects drawn without it till then): every
  kind's model and the models nested in it (by their bytes' place: one mesh each), vertices in the model's units.
  Polygons are cut into triangles by ear clipping in the plane they face most (up to 128 corners, concave ones and
  corners repeated; a fan where the ears fail). Five lists: the faces, the detail faces (drawn where the level's flag
  1 says), the lines and loops (flag 2), the light points, the shadow's faces. A level is the ends of the lists its
  faces reach (the original's face counts; a model without levels one level of all its faces, lines and lit). Each
  vertex holds its face's plane, its front and back colour entries (none: not drawn from that side; the side is the
  eye's, per draw, as the original's), a patterned face's second colour and pattern, and a smooth face's corner normal.
  A model's sides (`models.md` "The tables") choose its faces as the original's: each vertex holds the sides whose
  face lists name its face (a bit each, up to `kMaxMeshSides`), a part the same; a draw takes the side whose normal is
  most toward the eye in the model's frame and its vertex shader leaves out every face that side does not name, its
  parts too; with no side toward the eye nothing of the model is drawn (its shadow still is). Within the side every
  face of the level is drawn and the depth hides the far ones. With every face drawn `GATTACK1`'s
  tower view at step 2,160 shows a wall of a large object near the tower, 300 m away, that its side's list leaves
  out (the original's sides are chosen from the model's middle, for a viewer far off). A face lying on an earlier overlapping face of the same plane is a decal a layer over it; a mesh whose polygons are
  all in one plane is planar (a marking).
- **A model whose parts only stand is one mesh** (`ModelMeshes::joinParts`, since 2026-12-30): the map's groups of trees
  (`DEREVO0` to `DEREVO2`, 3 to 11 times one nested tree; most of the map's objects) are one draw where they were 4 to
  12. The parts' faces go into their model's lists at their pivots, their colour words into its entries. Its levels are
  the steps between the distances at which the model or a part changes its own (`MeshLevel::own` is the model's, the one
  compared with classic's), each with all the flags set: what a step draws is said by its lists' ends, and a polygon that
  no level lights is a flat entry. The parts of any other model stay draws of their own: one hidden by a slot, or moved, turned or
  coloured by a command; a model or a part with sides, a shadow or light points; a part that is a marking; a model with
  lines of its own (joined, they come after the parts' faces that lie on them: seen on a crane); more parts than
  `kMaxPieces`, more entries than a draw's; and levels that ends cannot say (a part seen from farther than its model, one
  that draws less of a list near than far, a list lit at some of the levels only). So the houses with parts (sides) and the power
  line's masts (turned parts) are as they were: the goal was reached without them (`performance.md` "The trees as one mesh").
- **The colour entries**: the model's colour words, each once by its use (a polygon's, a flat one's, a light's),
  resolved per draw with the object's state words and the scene's slots (`scene`'s `resolveColour`) into a ramp, a
  base and a light: own colours fixed, flat ones by the ambient, lit ones by the ambient and the sun per normal, as
  classic's shading (`shadeEntry`); the shader takes the shade continuous in the smooth look and in the original's
  steps in the flat one: the light (the ambient, lit ones plus the sun's light times the normal toward the sun) times
  the brightness, held to 0..255, times the ramp's shades per unit (1/8 grey, 32 shades; 1/16 the others); smooth,
  that less half a shade held between the ramp's base and its top (base + 256 × scale - 1, so the brightest light
  reaches the top, classic's white); flat, its whole part (classic's index). `entryShade` is the same arithmetic on
  the CPU, the tests' reference. The normal meets the sun turned by the model's axes as they are, their scale too, as
  the original's: a part drawn at half its size (the Su-27's number, a flag) gets half the sun's light. The ambient and
  the sun's light are added in floats, where the original adds them in 16 bits (a sum past `0x7FFF` would wrap; the game's lights stay below). A patterned face: the flat look its 4 x 4 pattern by the target's pixels, the smooth look its two colours
  mixed by the pattern's share (a clear bit transparent).
- **Which objects** (as classic's, `render-classic.md` "The objects"): the object list's (not those on the ground,
  the cells hold them; the cockpit's subject not in the cockpit view) within their kind's draw distance times the
  objects' multiplier; the map's cells' objects within the original's cells' reach (the tiles' tree at level 4, by
  the altitude; the cell's centre lowered `0x280` as the tree lowers it and measured in the camera's axes, as the
  original's `approxLength3` is not the same turned: **verified** 2026-12-22 by `GATTACK4`'s tower and
  `SHIP1_LIVE-ship`'s ship views, whose cells at the reach's edge a world-axes measure left out) times the multiplier
  (capped, `kMaxCellReach`), each within its kind's draw distance and 1 more (the original's eye in the cell's frame
  rounds by a unit or two of 8: an object of `GATTACK4`'s step 480 at its draw distance came out 1 farther here),
  kept by the flight's object detail, the simulation's own (`sim.md` "A flight's object detail"; `ObjectSettings::cellDetail`,
  which the application sets to it), so a cell the flight changed, drawn as the simulation has it, holds what its neighbours do; each outside the view's
  frustum (its sphere, widened by half) left out, but an
  object of the list that the original's own test keeps (`inOriginalView`: in the camera's space scaled so that the
  wider half tangent is 1, in front by its kind's radius and within three radii past the depth across and up; wider
  near the view's sides, **verified** 2026-12-22 by `KVOTCHUR_TURNS-outside`'s leader at the view's side, which classic
  draws).
- **The cells' cache** (`ModernObjects`): a cell's kept objects (place, model, heading, reach) are read from the map
  once and kept from picture to picture in a ring of 64 x 64 cells' slots (wider than the widest reach) over a pool
  of objects, emptied when full (a cell that alone does not fit is read from the map each picture) and when the
  models, the map or the objects' detail change; each slot also keeps a sphere around its objects' spheres, so a cell
  wholly outside the view's frustum is skipped without looking at its objects, and so is an empty one and one whose
  objects are all farther than they are drawn (each slot keeps the farthest draw distance of its objects; the original's
  `approxLength3` is never less than the longest of the three axes, so that axis alone proves it). An object of a cell that
  is looked at is first tried by the same axis in whole numbers, then by its full distance and the frustum. The cells are walked
  in rings from the camera's cell outward, after the object list's objects: when the draws' table is full, what is left out is
  the farthest cells' (by the ring, a cell 4 km wide), never an aircraft or a thing near the camera. The order and each
  object's tests are the same as without the cache: the picture is the same (tested over every reference frame: emptied,
  kept and read again, the same draws and marks, each build from the drawing's generator where the picture's began,
  `repeatDrawSeed`: a part's flutter, as the drag chute's, draws from it). `ObjectsReport` counts the cells skipped (`cellsOut`) and read
  (`cellsRead`).
- **The colours of one mesh** (`resolveEntries`) that depend on nothing of the object but its light are resolved once a picture and
  taken again for the next object alike.
- **The level of detail** from the original's distance over the size factor: the target's pixels per unit of tangent
  over the original's view's, times the detail multiplier. At 640 x 480, the original's field of view and the
  multipliers 1 the factor is 1 and the original's integers are used: the level, the model or glyph of a cell's
  object and the far kinds' marks are classic's (tested at every reference frame). A larger target or detail draws
  each level and model nearer to the camera's pixels as the original would at its size.
- **Marks**: an aircraft beyond half its kind's draw distance (a kind nearer than 20,000) a point, past three
  quarters a pixel's, else the far glyph's size times the target's scale; a cell's object too small for its model
  the same. Points of the palette's colour, at least a pixel.
- **The parts** (of a model not joined) posed each picture: the tree of nested models, object kinds and colour slots'
  kinds (`models.md` "The parts"), each part's pivot, then its commands decoded by `scene`'s `PartCommands` (the state
  words, the slots, the random values; the same seed as classic's) composed in floats with the game's sine table; a flipped axis
  mirrors. A part past the level's faces is not drawn. A planar part's model (a flag, a number) is drawn
  `kFlatPartLayers` layers over what it lies on, and the same again over each flat part drawn before it in the same
  plane (the original draws a model's faces and parts in order, the later over the earlier; with depth they would
  fight).
- **A marking over the faces it lies on**: a flat part is one plane and the hull under it is not, so part of it lies
  under the hull (the Su-27's number under the canopy by up to 7 of its 48 units' height), where the depth would hide
  it near the eye. The original draws it after the hull, so whole. `coverFlatPart` finds the faces of the part's own
  model that the original draws before it (the side's list up to the part, or the faces' numbers) and that stand above
  it where the eye sees the two overlap (within the part's rectangle, `ModelMesh::planeCorners`): near parallel to it,
  above it by at most a quarter of its shorter side (a face farther above is not one it lies on), and by more than its
  layers already hold (so none far off). A face whose corners are not in one plane is looked at by its triangles, as it
  is drawn. The painter (`drawOverCovers`) draws the part with its layers, then those faces again without colour, which
  marks in the stencil the pixels where they are what is seen, then the part once more over the marked pixels alone, its
  depth neither tested nor written. So whatever is nearer than the hull (the MiG-29's wing over its number) still hides
  it. Without a stencil (the radar screen's picture) the layers alone.
- **The faces seen through** (patterned ones whose clear bits are clear: the vapour over a wing at a high angle of
  attack, an engine's flame; `kListSheer`, a list of their own in each mesh) are drawn after every other face of every
  object and after the shadows. They write their depth, so what stands behind them and came later would be missing
  there: in the original's order, where the later is drawn over the earlier, the vapour's part comes before the wing.
- **Light points** at night (the scene's slot 0): a pixel beyond the model's half size, else the dot symbols' sizes by
  the distance, times the target's scale; with the night's lights small round points instead ("The night's lights").
- **Shadows** by day (the camera's flag 1): the model's shadow faces (and its shadow list's parts; a part without a
  shadow of its own flattened whole) flattened along the sun onto the ground's height under the object (`sim`'s
  `Ground`; a cell's object its own height), the sun at least `0x251E` high, black by pattern 8, a few layers over
  the ground, all of it in one layer (the faces' decal layers left out: a flattened part's decal would stand above
  the rest and darken it twice); within the shadow's distance. In the smooth look the setting `ground-shadows` lays
  them on the ground itself ("The shadows on the ground's shape").
- **The layers**: a decal's pull towards the camera, a small share of its distance per layer (the faces' decals, the
  planar parts, the ground's flat kinds, the shadows): the original draws them in order; here the depth decides.
- **Drawing** (each depth pass after the ground, `ObjectPainter::draw`): the models with depth (`LEQUAL`), then the
  shadows, then the faces seen through (below), then the marks, in the objects' order (a marking over its faces right
  after its own draw; a draw binds its model's buffers and sets the shadow's, the layers' and the light points' values
  and its colour entries only when they differ from the draw before: a draw whose resolved entries equal the draw's
  before shares their range in `entries()`); blending for the smooth look's patterns and shadows. **Each pixel a shadow
  covers is darkened once**, as classic's even pattern, wherever the shadows' triangles overlap (a model's faces, its
  parts flattened, two objects' shadows): with a stencil (the window's, `platform.md`; a capture's target's,
  `render-gl.md`) every shadow fragment that passes the depth test (`LEQUAL`, no depth written) marks its pixel and none
  passes one with this pass's mark; without a stencil the shadows write depth and test `LESS`, which keeps most overlaps
  in one plane to once (their depths differ only by the rounding). **The marks** (the shadows' and the covered
  markings') go up by one through all of a picture's passes from the target's clear, which clears its colour, depth and,
  when the picture before had marks, its stencil at once (by night there are none, and with four samples a pixel
  clearing it is half a millisecond at 2560 x 1440 on a PC's card); else the first mark clears it, as when the 255 marks
  run out. The palette is the frame's (a texture; the frame index looked up in the shader).
- **The flight's cells** (M6a step 9): a cell the flight changed (the mission's ground objects, `scene.md` "The frame
  snapshot") is drawn from the snapshot instead of the map or the cache, all its objects, a unit's model with its
  state words (its antennae turned, its side's markings); the cache keeps the map's cells.
- **An AI aircraft's model** is turned by its sideslip and its angle of attack after its pose, as classic's
  (`render-classic.md` "The objects"; the snapshot's `modelTurned`), in floats with the game's sine table.
- **The trails** (M6a step 9; `render-classic.md` "The trails"): within the original's reach (its unit below 5, about
  16 km: `kTrailReach`) times the objects' multiplier, the ring's places to where classic's measure
  fades (`0xF0`) and the same widths (the measure over 2 to the width's shift, not rounded down, so the ribbon widens
  evenly from its beginning), as a ribbon of two triangles
  between neighbouring places, each place's across the trail's own direction there crossed with the eye's (classic
  takes one across for the whole trail) so it faces the eye along its bends, at least a pixel wide at its distance (a
  thinner ribbon falls between the pixels' centres and breaks into dashes where classic's rasteriser draws a line; the
  smooth look's share thinned by as much as it was widened); in the trail's flat shade (`scene`'s
  `trailShade` through the colour entries' arithmetic). The smooth look translucent by its pattern's share (the
  pattern's set bits over 16, varying along the ribbon as classic's pattern steps), the flat look classic's 4 x 4
  pattern by the target's pixels; a short trail ends where its pattern runs out. Drawn after the marks with depth
  tested, none written (`ObjectPainter`'s trail program), at most 64 trails' vertices a picture. With the setting `smoke`
  the smooth look draws billows at the same places ("The soft smoke"), the plumes' and the explosions' too.
- **The smoke plumes** (M6c step 9; `render-classic.md` "The smoke plume"): the same puffs at the same places, each
  facing the eye: in the smooth look a soft disc, in the flat one classic's polygon of eight corners in its 4 x 4
  pattern. Between the original's 8 steps the column rises smoothly, its farthest puff coming in; a dark puff is its under
  colour and its pattern's share over it. The farthest first, after the marks, depth tested, none written, each drawn
  4 of its sizes nearer (as classic's order); a plume that rises from an object from where the smooth motion has it.
  Seen within 256 times its size by the depth in the original's scaled camera space (its scale below 1, so farther
  than that by the straight way), times the objects' multiplier; and since that is a rule of how large a puff is on the
  target, times how much larger than the original's this target is, by the multiplier once more at most (`plumeFactor_`:
  at `object-distance` 1 the original's reach).
  **The eye in the smoke**: a puff whose sphere is not wholly before the eye but in the view (the original's test in
  its scaled camera space, `originalSphereSeen`) the original draws at the eye, its largest, over the whole view,
  while the plume's own sphere (32 sizes) is not wholly before the eye; here a quad over the view just past the
  nearest depth in the puff's colour and pattern (the smooth look's disc at its middle), as in
  `CAS_1` at step 1,520, the cockpit in a plume's thin smoke.
- **The bodies in the air** (M6c step 9) are objects as any other, with their state words (`scene.md` "The bodies'
  state words"), an effect's model times its scale, a guided missile's mark far away. An effect has no mark, so beyond
  half its kind's draw distance, where a model as small as the detail says would be one, it is drawn by the objects' multiplier
  whatever the detail: an explosion is seen as far with `detail` 1. The random shapes (an
  explosion, a canopy's flutter) are drawn new every half step, about as often as the original's machine drew: at every
  refresh of the window they would blur. An explosion's translucent smoke near an aircraft lies before or behind it by
  the depth of each pixel, where classic puts the whole model before or behind.
- **Where a trail begins**: the original's ring has the T key's smoke begin a step's way ahead of the wingtips
  (`sim.md` "Trails"), and classic draws it so. Here, while a trail follows its object (`DrawnTrail::followed`), its
  first point is its offset's place on the object as drawn (`trailStart`: the smooth motion's pose, every way), and the
  ring's newest places are left out until one lies behind that point by `kTrailJoin` of a step's way; a trail without an
  offset (a missile's, a decoy's) begins at its object's position the same way. The start is a point (the newest place's
  measure), seen from its beginning (its share its first place's). Every place is put back by the mean of its
  rounding down (its position's; at an offset also the velocity's and the offset's), else the ribbon steps down by about half a metre behind the
  start. A trail let go, or whose object is gone, begins at its newest place as the ring has it. Not followed: a trail
  let go keeps a place up to a step ahead for the moment until the object as drawn has passed it (with interpolation,
  or cut by the speed); an AI aircraft's model turned by its sideslip (none has a trail at an offset yet).
- **With the smooth motion** the object list's objects are drawn at its poses (their distances from the position
  rounded to the integers), the scene's slots and the time of day at its moment; the cells' objects do not move; a
  trail's places are its step's, its beginning its object's drawn pose.
- **Settings** (`app.md` "The settings"): `object-distance` multiplies the reach, `detail` the size factor,
  `object-detail` is the flight's object detail (`sim.md`). `ObjectsReport` counts what a picture drew. What they
  cost a tablet's graphics card, and what a weaker device begins with: `performance.md`, `menu.md` "The
  settings". They can be set between any two pictures (`setModernSettings`); nothing is made anew for them.

### The objects gathered

Off by default (`ModernRenderer::setGathering`, before the models are given); for a driver that takes its time over
every draw: on in Symbian's player, on Android and on the iPhone (`platform::drawsAreDear()`, given by `setUpModern`): a
tablet's GPU needs 6.2 ms a picture with it and 9.3 without, an iPhone's processor 1.9 and 3.3 to 3.8. Off on a PC, which only
loses by it, on the iPad, which gains little at Medium and loses a little at High, and on the Mac, where it is not
measured (`performance.md` "The phones' ways of drawing on the tablet", "The gathering on the iPad and the iPhone"). `--gathering on|off`
(`app.md`) turns it for a comparison. In the smooth look the draws of the map cells' objects without states of their own (`ModelDraw::still`) are
put into one list of triangles, the lines, the shadows and the faces seen through behind them (`GatheredObjects`), and
drawn by one call each:

- **What is gathered**: a draw that is the same as in the picture before (its model, level, place from the camera, colour
  entries), when all but a few of such draws are the same. So while the camera moves nothing is gathered and each object is
  drawn by itself. The few that changed (a turning aerial) are drawn by themselves until they have been the same in
  `kRestPictures` pictures, else each of their turns would take the list apart.
- **While the camera moves too**, with `setGathering(true, corners)` (the phones' and Android's flight, `kSmallDraw`): every
  object of at most so many corners a draw, one of its own states too, the list made anew for each picture that is not the
  one before: over an airfield some 450 to 770 draws become 8 to 70. A larger model stays a draw of its own, sooner taken
  by the driver than counted by the processor. A group of trees, one draw, is in the list but for the nearest level of the two
  larger ones (452 and 505 corners).
- **Never gathered** (`mayBeGathered`): a draw that fades, has square lights, a marking drawn over what covers it, a
  shadow cut at the ground's edges, or see-through faces drawn as soft puffs (a burst: in the list they would be drawn
  as they are, over the billow).
- **An object's parts together or none** (`keepWhole`, since 2026-12-29): all of them when they have at most so many corners each
  on the average (an aircraft near by: 46 parts, some 3,100 corners), else each by itself. With the small ones alone in the
  list single pixels of what is behind showed through along the seams (up to 18 in a picture of the player's aircraft from
  outside): a corner that the processor places and one that the GPU does are not the same to the last bit. Its shadows and a
  marking drawn over what covers it have no such seam and stand for themselves; a part with nothing to draw does not count.
- **When few move**: when at most `kFewMoving` draws changed (the aircraft stands, a few things move) all the others
  are gathered whatever their size, the shadows too, but for the parts of an object of which one moves. The mirrors' and the radar screen's objects are gathered the same
  way, each view for itself.
- **Never gathered**: an object that fades, one with square lights, a marking drawn over the
  faces that cover it, a shadow cut at the ground's edges, and what the list has no room for.
- **The corners** are what the models' vertex shader would make of them, counted once by the processor: the place with the
  layer's pull, the two shades, the pattern's share; faces that show their other side are left out. Whoever changes
  `kModelVertex` changes `GatheredObjects::add` too.
- **The light**: shaded again when it has changed by more than `kLightSlack`.
- **Kept for it**: a copy of each mesh's vertices and indices, which else only the GPU has.

`tests/gl/MapObjectsTests.cpp` compares the pictures with and without it at three places of the game's map.

### The soft smoke

This program's own addition (the setting `smoke`, which the flames and the clouds go by too; only in the look `smooth`): the trails, the smoke plumes and the
explosions as billows in place of ribbons, discs and flat faces of eight corners. Where each puff is, how large, of what colour and how
dense stays the original's course; only how it is drawn changes. Three settings (`Smoke`; the game's default `soft`):

| Setting | What | Texture reads a pixel |
|---|---|---|
| `off` | the discs, the ribbons and the faces: every pixel as without the look | none |
| `soft` | billows with a side lit by the sun, as dense as the original's smoke | 1 |
| `strong` | deeper billows, a plume's column closed between its puffs, a fire's light in the air around it | 2 |

- **A billow** is a square facing the eye: a round body whose rim is eaten into by a tile of 256 x 256 (`makeBillowsTile`,
  made by numbers when the look is first on; nothing of it from the game or another source), its slopes lit from the sun's
  side, by night hardly. What glows adds its light. Which part of the tile a puff has goes by what it is, not by the
  picture, so its shape stays with it; it drifts up in it with its age.
- **An explosion** (and every other effect whose model has see-through faces of 8 to 12 corners about its origin; which
  kinds do is looked at once, `softMesh`): each model of such faces is one puff, larger flat faces a patch on the ground, all
  its other faces are drawn as they were. The model is posed at its age and a step later, and each puff goes evenly between the two, so it
  moves at every refresh and not once a step. The original's draws of chance are made by the puff's place in the
  model, the same in both. A guided missile that went off is its own explosion for its last second, no effect
  (`DrawnObject::stepsLeft` is of both). The smoke's grey is the mean of the original's white and black faces. It thins out over its last half second, where
  the original's is there until it is gone; what a burst sends under the ground comes up from it.
- **A plume**: the dark puffs near its source are fire that turns to smoke as it thins. **A trail**: one ribbon with the
  billows along it, which stay where they were laid.
- **The end of their reach**: a plume and a trail thin out over its last quarter (`thinning`), as the clouds do, instead of
  going at once.
- **The order**: every piece of a picture from the farthest by the straight way from the eye (a cloud's, a puff's and
  a trail's alike, so a trail behind a cloud is behind it at the view's sides too and no turn of the view changes the
  order), in each depth pass after the marks, the depth tested, none written; at most
  8,192 pieces (`kMaxPieces`, the rest counted in `ObjectsReport::leftOut`). A puff thins toward the ground under it, so it has no
  straight edge there.
- **The eye in a puff**: it gives way to a haze over the view as the eye comes into it, so nothing jumps.
- **Between two pictures** (`setSmoke`) another setting makes its program and the tile; without its program (a driver that
  refuses it) the look is off and the log says so. The renderer's own default is off: Symbian's picture has none of it,
  nor has the radar's screen. About 1.7 MB of memory where it is on.
- **Known**: a billow has no thickness, so what is in the middle of it stands before or behind it as a whole; it throws no
  shadow, and a fire lights the air around it but not the ground.

### The soft flames

A part of the look above (the setting `smoke`; `off`: the model's faces as they are): the flame of an afterburner and of
a motor as one soft body along its axis. How long, how wide and how dense it is stays the model's.

- **The original's flame** (**verified** 2026-12-31, the models of `SHPLIB.LBB`): a part of see-through patterned faces in
  the picture's own white, yellow or red, from the model's origin backwards along x. An aircraft's is two shells of eight
  sides, a longer yellow one with an eighth of its pixels drawn and a shorter white one with a quarter; a motor's two or
  three crossed pairs of blades. Its part grows with the state word 13 (`scene.md`) and rolls by chance at each picture.
- **Which model is one** (`flameShape`): every face of it see-through in those three colours, its length backwards over
  1.5 times its half width, hardly anything before its origin; at least four faces, or any number within another flame.
  Smoke's grey faces, a lamp's beam and the effects ("An explosion", above) are none. Looked at once a mesh.
- **Drawn** (`addFlame`): each colour a row of round pieces on the axis, 8/15 of their radius apart, as wide as the faces
  are there and dense enough that together they cover about what the two sides of the shell do, the same from the side
  and from behind. No piece is finer than a pixel: farther off there are fewer, and what would be finer thins out. They flicker a
  little; the yellow turns redder towards the end. They are pieces of the soft smoke: its order, its room, its depth test.
- **`strong`**: denser, with its light in the air around it.
- **Known**: it lights nothing but the air. The radar's screen and the flat look keep the faces.

### The soft clouds

The original's cloud layer (`render-classic.md` "The cloud layer") is in every look: `ModernObjects::cloudLayer` lists its
clouds as objects, by `object-distance` farther than the original, four times at most (`kMostCloudReach`, 120 km), with as many more
squares around the camera. In the look `smooth` the setting `smoke` makes them soft; `off` and
the look `flat` have the models' faces.

- **The shape stays the model's** (`cloudShapeOf`, once a kind): a round piece for each of its half domes, where it stands
  and as large, and flat eggs filling its outline between them (`fillCloud`), so that the domes stand out over the
  middle. At most 96 pieces (`CloudShape::kMostPieces`); the game's have up to 39.
- **Its two shades stay the model's** too: the dark one on the flat side, the light one a little above it; from right below a
  piece is dark, from above light. Cut softly at the flat side. By night the palette's.
- **Seen through** (Marek, 2026-12-31): a piece hides under a half of what is behind it, several over one another in the
  middle most of it; the least at the rim. Drawn by `SoftSmoke::cloud` and the smoke's program as its pieces, sorted with the smoke.
- **A piece stands upright** in the world whichever way the eye is turned or banked, so nothing in it turns with the view;
  from below and above it is as high as it is wide.
- **Far off** every second piece thins out, then every second of the rest, the others growing wider and denser: nothing
  jumps. Over the last quarter of its reach a whole cloud thins out.
- **The eye in a cloud**: the haze over the view, as in a puff.
- **`strong`**: deeper billows, a stronger light and dark, a little denser.
- **Known**: a cloud throws no shadow and dims nothing under it; the sun is hidden by the layer as the original has it,
  by the height alone, not by a cloud before it.

### The shadows on the ground's shape

This program's own addition (the setting `ground-shadows`; only in the look `smooth`). The original lays an object's shadow
on a level plane: under an object of the list at the ground's height below it, under one of the map's at its own height. So on a slope it sinks into
the hill or hangs over it, and a bridge, a tower or a parked aircraft has its shadow on its own deck, roof or wings. Here
the same faces are laid on the ground they fall on. Three settings (`GroundShadows`; the game's default `soft`):

| Setting | What |
|---|---|
| `off` | the original's plane: every pixel as without the look |
| `soft` | on the ground's faces, as dark as the original's pattern |
| `strong` | the same, darker (`kStrongShadowShare`) |

- **Which faces**: `ShadowGround` follows the sun's line from the object to the ground, takes the near faces of the map's
  meshes in the shadow's reach (as the ground is drawn: `scene::OutlineCutter`, `scene.md` "The ground's meshes") and makes a piece
  of each: the face's plane and up to four of its edges to cut at. Where no face lies the sea level is one more piece. At most 24
  pieces (`kMaxPieces`); of a flat ground there is one, and nothing is cut.
- **Drawn**: the model's shadow faces once a piece, flattened along the sun onto its plane, cut at its edges by the pixel
  (`ObjectPainter`'s program for them). Each pixel is darkened once over all the pieces, as over all shadows; without a
  stencil ("Drawing", above) a few along an edge where two pieces meet are darkened twice.
- **A face the sun only grazes** (`kLeastFacing`) takes none: it would be drawn out over all of it, and the face is dark by itself.
- **Kept**: the near faces of 32 sub-blocks, read from the map's file as they come near.
- **What it is not**: a shadow map. Nothing falls on another object (a hangar's shadow on an aircraft), an object throws none on
  itself, a hill none on the ground. The renderer's own default is off: Symbian's picture has none of it, nor has the
  editor's map.

## The night's lights

This program's own addition (the setting `night-lights`, on by default; only in the look `smooth`, so `flat` and both
classic renderers stay as they are; `ModernRenderer::setNightLights`, off until the program turns it on, so the
renderer's other tests draw without it):

- **The lamps**: every light point the original draws at night as a square dot is a small round point: the objects'
  (`ModernObjects::addLamps`, drawn by `ObjectPainter::drawLamps` after the marks: tested against the depth, never
  written), the map's points (the runways' edges) and the dots of the style 1 polygons (the towns' street lamps), these
  two by the ground's own shaders. One look for all (`LampGlow.h`): a radius of 40 world units, never under 1.15 nor
  over 3 of the original's pixels (nor under 1.5 of the target's), so far lamps keep their size; only the edge soft, no
  circle of light around it (0.4.1 had one; Marek, 2026-12-27: out again, with no setting of its own); the light falling
  to a half at 16 km, so that far towns are fine points and not a solid line as the original's dots make; the colour the
  palette's, the middle a little whiter. A blinking lamp's dark colour shows nothing. A model's lamp is raised by half
  its radius, for the ground before it would cut it.
- **Farther than their objects**: the lamps of the map's objects (the cells') are drawn at least 6 times their kind's
  draw distance away whatever `object-distance` says, alone (of the farthest level) where the object itself is too far
  or too small, their light going out over the last fifth of that reach. The object list's lamps (aircraft, ships) are
  drawn only while their model is: from farther they would show an opponent sooner than the original does.
- **The stars** (`Stars.h`; the original has none): 2400 made by a generator of this program's own from a fixed seed,
  the same sky every night, standing still; few bright, many faint. Drawn over the backdrop before the sun, the ground
  and the objects, added to the sky, fainter near the horizon. They come out with the day's own colour of the sky's
  highest band (`starStrength`: from about 21:15, whole about 22:45, gone by 4:45), go with the palette's fade, and are
  not seen under the clouds' top (as the sun). A blackout by day brings out none: the day's colours are read, not the
  frame's palette.
- The mirrors show both; the radar screen neither.
- **Cost** (2026-12-26, this notebook's Intel Iris Xe, a hidden window 1920 x 1080, `PILOT_7` and `PILOT_2` at night, 734
  pictures twice each): the CPU's median at most 0.1 ms more a picture, the GPU's within the runs' own differences.

## The fade

This program's own addition (the setting `detail-fade`, on by default; only in the look `smooth`;
`ModernRenderer::setFade`, off until the program turns it on): what comes into its reach, leaves it or changes its level
of detail does so over a quarter of a second (`kFadeUs`), not between two pictures.

- **How much shows** (`fadeShare`): the part of the last quarter of a second a thing was within its reach, its distance
  taken as going evenly from what it was then to what it is now. So nothing is kept of the things themselves: 1 when it
  was and is within, 0 when neither, and a thing at rest is whole or not there. What is kept is where the eye was
  (`EyeHistory`: its place, its axes and the simulation's moment at most every 8 ms); an object of the list was then as
  far back as its velocity says, so a wingman beside the player does not fade.
- **Begun anew** (nothing fades in the first picture then) in another view or of another object, by a jump of the eye
  (300 m and 8 km/s), by half a second without a picture and by a time that goes back. The time is the window's
  (`setPictureTime` before each picture, the display clock's when one is set); a picture given none does not fade.
- **The objects**: a level of detail that changed is drawn beside the one before it, each in its own part of the pixels
  (`ModelDraw::from`, `to`: a pixel's number from its place on the target, `REBORN_FADE_NOISE`), so that together they
  fill what either fills alone, and each writes its depth; each with its own parts. An object at its draw distance, its
  mark (whose opacity is the share), a cell at the cells' reach and a shadow at its own come the same way. Without
  blending, since the models have a depth and no order.
- **The ground** (in its vertex shader, by each tile's and each mesh's middle): the sea level's polygons see-through by
  their share (they have an order and no depth), the hills' faces in their part of the pixels; the reach at the eye's
  height then beside the one now. A region made while one flies comes in from the moment it is made.
- The mirrors fade by the view's eye; the radar screen, the menu's background and the editor's map do not.
- **Cost** (2026-12-26, this notebook's Intel Iris Xe, a hidden window 1920 x 1080, two flights low and at 1 km, 378
  pictures, off and on twice each): the objects' CPU time 0.1 to 0.2 ms more in the low flight's median and about 0.5 ms
  more in the slowest hundredth; a whole picture's median within the runs' own differences. Its pixels (2560 x 1440, the world
  in the target of "The render scale" at 99, since a hidden window shades none; three times each): the GPU's median 3.5
  to 3.7 ms off and on alike.

## The render scale

This program's own addition (the setting `render-scale`, 25 to 100 % of the window's width and height, 100 by default;
`ModernRenderer::setRenderScale`), for a graphics card that does not keep up with the window's pixels (a phone, 4K):

- **At 100** nothing is different: the world straight into the window, the picture of every other test.
- **Below** the world (the backdrop, the stars, the sun, the ground, the objects) is drawn into a target of its own of
  so many percent of the width and the height (`startScaled`; kept while the size stays), through a camera placed on that
  size, with the window's samples, a depth and a stencil of its own; then resolved and laid over the window by linear
  sampling (`showScaled`). The mirrors' pictures are smaller by the same share.
- **At the window's own pixels stay** the cockpit's pictures, the HUD, the instruments, the radar screen, the status line
  and what the program draws over the picture (the touch controls, the notices): the overlay is drawn after it, through
  the camera of the full size.
- **Without multisampled framebuffers** (OpenGL ES 2.0 without the extension) the scaled world has no antialiasing.
  When a driver cannot make the target the world is drawn at 100.
- **What it saves** (2026-12-26, this notebook's Intel Iris Xe, 2560 x 1440, 4 samples, `CAS_1` low over a town, 378
  pictures twice each; against 99, since a hidden window shades only the target of its own): the GPU's median from
  3.7 ms at 99 to 2.6 at 60 and 2.1 at 40, the CPU's from 5.3 to 4.1 and 3.5 (fewer pixels choose coarser levels).

## The world's own samples

`ModernRenderer::setWorldSamples`: the world drawn with another number of samples than the window has, for a change in
a flight (`menu.md` "The settings in a flight"), since a window's are settled when it opens. Where the two differ the
world goes through the render scale's target at the window's size (at 100 % too), with so many samples, cut to what the
driver has; the overlay over it keeps the window's. The same number as the window's is the picture of every other test
(`kWindowSamples`, the default, asks nothing). Without multisampled framebuffers the window's stay.
`setModernSettings` never calls it: a flight begins with a window of the settings' samples.

## Smooth motion

The simulation's state moves once a step (1/16 s; our live flights' split is 0, `decisions.md` 2026-12-19) and its
frames come at most 32 times a second; a display refreshes 60 to 240 times. The smooth motion draws each refresh at
its own moment, every object and the camera alike, by one of three ways (`smooth` in the settings, `--smooth`;
`app.md`). Prediction is the default (Marek, 2026-12-20, after M5 step 8's measurement: `decisions.md`; the numbers in
`performance.md`).

- **The hand-over** (`takeFrame`): the window gives each simulation frame's snapshot as it ran, whatever is shown
  (`app.md` "A flight in the window"). A frame with a new step is kept beside the latest steps (`kKeptSteps`), its
  objects paired by id with the step before (the same place in the list first, else searched); a frame without a
  step replaces the latest (the same state; its view, camera and palette); steps farther apart than
  `kMostStepsApart` (or at another rate of steps) are a jump of the clock: the steps kept are dropped. Each frame's
  advance of the flight's time is kept (the frames' spacing: the largest of the latest `kFrameSpans`), and each new
  step's lateness (the frame's time past the step's moment: the largest of the latest `kStepLags`).
- **The steps' lateness bound** (the reach below): a step's state is known only from the first frame after its
  moment. While the steps' lateness stays within `kAlignedLagUs` (the window's frames on the steps' moments, `app.md`
  "A flight in the window": the ms's rounding) it is the bound; else the frames' spacing is (a step comes at the
  latest a frame after its moment). The bound is taken at once when it grows and followed down by `kLagFall` of the
  picture's time when it falls, so the delay it sets stays even (a late frame lengthens it for a few seconds).
- **The picture's moment** (each refresh, `refresh`): the latest frame's time plus the loop's clock since that frame
  was due (the pacing's moment, so the frame's time and the loop's clock go on together; `app.md`) times the clock's
  speed (0 stopped: the moment stays). It never goes back from the refresh before unless it moved more than
  `kClockJumpSteps` steps (`scene`'s `PictureClock`).
- **Off**: the snapshot as it is: the drawn poses (with the original's own prediction of the files below `FM15`) and
  the view's camera; the picture of the classic modes.
- **Interpolation**: the moment a step and the lateness bound earlier (with less the picture would wait at every step:
  63 ms with the frames on the steps, 94 ms by the original's pacing), between the two kept steps around it, positions
  on the Hermite curve by the steps' speeds, orientations by the shortest turn; never back from the refresh before
  (held instead, as when the delay grows with the time sped up). Behind the newest state by that delay; nothing
  ahead of the simulation.
- **Prediction**: from the latest step, positions on by its speed (the two latest steps' move where the speed does
  not describe it), orientations on by the turn of the two latest steps, at most a step and the lateness bound ahead
  (then held until the next frame). When the next step comes, the pose shown at the refresh before is compared with
  the new prediction at the moment it stood for (back to the step before the latest: several steps can come between
  two refreshes) and the difference eased away: by default over a step's length of the picture's moment from the pose
  shown (the same time at every refresh rate; `setEaseUs` another time, `setEaseRefreshes` over so many refreshes),
  every refresh's share falling with it, the first refresh's included, so a correction made at every refresh (steps
  as often as refreshes) still fades. Only for objects the last refresh drew (not after classic flat was shown, nor
  after a jump of the clock) whose pose shown was predicted from two steps: an object's first step after it came (a
  flight's start, where the aircraft just placed has no speed yet) is taken at once, as a reset.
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
- **The outside view's look** (`setOutsideLook`, the mouse's and touch's eased look the window gives each refresh;
  `scene.md` "The outside view by the mouse and touch"): after the camera is composed (or taken as it is, with the
  smooth motion off), the outside view's camera is turned from the look the views placed it with to the look shown
  (`scene`'s `turnOutsideCamera`: the difference of the two looks' cameras added, the eye kept at the placed floor),
  with every way of the smooth motion; the look shown equal to the placed one changes nothing (the classic modes'
  camera, the modern pictures' and the reference comparisons' as before). Beside it the lag of the numpad's steps
  followed (`scene.md` "The numpad's steps followed"), its shift turned from the subject's axes into the world's; none
  but in the window. An object that left the world (the player's aircraft after a crash, its smoke at last) is looked at
  where it was: its number is 0 and the snapshot's list is without it, so its place is the placed eye less the subject's
  offset, and the look and the lag's turn go on at every refresh (the lag's shift, in the object's axes, is left out). A camera so made (`cameraMade`) is refined as a smoothed one.
- **The chase camera** (`CameraSubject::lags`, `scene.md` "The chase view") has a place and a look of its own at each
  step: they go between the two steps the poses are drawn between (`lagCamera`: the place straight, the look the
  shortest turn); with prediction, from the step before to the latest while the poses go on. A camera placed from
  a subject is never taken in the cockpit view.
- **The tower's camera** (`CameraSubject::watches`, `scene.md` "The tower view"): its eye at the tower's place, or with
  its zoom the way to the subject's smoothed position shortened by the zoom's halvings, its look along the line to that
  position with the world's down as the camera's (squared to it), so the subject stays in the middle between the steps.
- **The moment's other uses**: `momentSteps` and `momentFraction` give the scene's turning and blinking slots at the
  poses' moment (`scene`'s `SceneSlots::set` with a fraction, `models.md` "The scene's slots"); `timeOfDay` is the
  time of day of the step the moment lies in (the palette stays the latest frame's).
- **The report** (`SmoothReport`, the frame times' columns, `app.md` "The frame times"): the moment, the moment the
  poses stand for, how far behind the picture's moment they are in the wall clock's µs, the reach, and prediction's
  correction when a step came (the camera's subject's in units and degrees, the largest of any object, how many).
  M5 step 8 measures by it and by `tools/smooth-measure` (the same `SmoothMotion` fed a recorded flight's steps,
  `performance.md`). The player's eight 128 Hz poses of a step are not handed over: they lie on the
  line between two steps, and interpolation's curve is within 0.02 m of them (measured).
- **The time sped up** (Ctrl+A, speed 2 to 12): the moment goes on by the clock's speed, the steps a few apart a frame,
  so the smoothing goes on (the delay in the wall clock's time the steps' over the speed); the window's frames are by
  the original's pacing then (moved onto the steps only at the normal speed). The clock view's fast time (a second or
  more a frame, steps farther apart than `kMostStepsApart`) draws the latest frame at once at every frame.

## The overlay

The scene's overlay list as each picture makes it (`scene.md` "The 2D overlay"; the app gives it with
`setOverlay(list, data)`, `render/classic`'s `FlightPictures::overlay()`), drawn over the world at the target's
resolution, after the depth's passes; without a placed camera (no tables, no view) alone, the HUD unmoved.
`overlayReport()` says what it did (items, pictures made and drawn, glyphs traced and missing, the HUD's anchor).

- **The mapping** (`OverlayLayout`): the original's 640 x 480 frame scaled to the target's height and centred across
  (`decisions.md` 2026-12-17), the world on both sides; the frame's pixel `i` spans `left + i × s` to
  `left + (i + 1) × s`. The outside views' status line (part `StatusLine`) runs from the target's left edge, its
  places from the frame's last column on kept at the target's right edge, so its bar spans the width (the shim's
  widescreen status line, its knowledge base 5.15). Each item is clipped by its clip rectangle, mapped (a scissor).
- **The radio's boxes** (`scene.md` "The radio's boxes", part `None`): within the frame's 4:3 at its top, their
  frames and boxes as vectors, their texts as traced glyphs, sharp at the target's resolution.
- **Outside the view's rectangle** (the cockpit's panel rows) the frame is black first, as classic's frame there;
  the cockpit's pictures cover it.
- **Lines and rectangles** as vectors: a line a quad around its ends' pixel centres, its length plus a pixel, its
  width (1, or the HUD's 2 and 3) a pixel across its run (rows when flatter than 45 degrees, columns when steeper,
  the rasteriser's; an instrument's thick line drawn once over its whole width, from its ends unrounded), a pixel more
  round it; the fragment's cover the box filter's on each axis (analytic, no
  multisampling needed). A rectangle the box of its corners (columns both included, the last row not), solid. At 640 x
  480 a level line and a rectangle fill exactly classic's pixels. **A polygon that is not a box** (`OverlayLayout`'s
  `overlayTrapezoids`; the radar screen's patch) as the original fills it (`render-classic.md` "The polygon": the
  sides that are not across, each row's in pairs by x, a span from the first's column to the second's, both
  included, the last row not; so a polygon that is not convex too), as trapezoids between the corners' rows and where
  two sides cross: a side's line through its corners at their rows' middles, the right one of a pair a pixel further
  right, so each row's middle has the original's span. Each trapezoid smoothed across its two sides by the same box
  filter (the fragment's distances to them), a pixel more beyond each; its top and bottom hard, so the trapezoids join
  without a seam. Solid, as the rectangles.
- **Texts and symbols** as outlines: each glyph (a font's character, a HUD symbol) traced once (`scene`'s
  `GlyphTracer`), its triangles drawn into a 2048 x 2048 atlas at up to 8 texels per pixel with a pixel's border,
  then its mipmaps made; a glyph drawn as a quad of its cell, sampled trilinearly. A symbol's hot spot at its place;
  a text's characters at the font's width apart. Each cell goes where it ends lowest over the cells there, so a tall narrow
  glyph (the HUD's vertical scale) leaves its neighbours their room. The atlas starts again when full; when that happens within a picture,
  the picture's glyphs are all made again from the empty one, so none is missing. A glyph
  whose cell would take more than 512 x 512 texels has half as many a pixel (the helmet's sight and the HUD's widest
  marks 4): at 8 the HUD with the helmet's sight had no room in one atlas.
- **Gathered, sent once, drawn in few calls**: the corners of the lines, boxes, glyphs and kept pictures are gathered in one
  store, each corner with its colour (and a glyph with how far its places lie apart), so neighbours of one kind, clip and
  texture are one draw whatever their colours. All is sent at once when the list ends, before the radar screen's world or
  a mirror is drawn straight into the target (`ModernOverlay::send`), or when the store is full, then drawn in the
  list's order (`OverlayReport::draws`): a small chip's driver waits at every sending. An item also joins an earlier draw
  (`gather`) when all gathered since has its colour: one colour over itself is the same in any order, to the last bit of
  a channel. The HUD, whose lines and letters take turns in one colour, takes so 15 to 22 draws a picture with the cockpit instead
  of 20 to 27 (**measured** 2027-01-01, nine cockpit pictures). `send` then puts each draw's corners together first (`inOrder`).
- **The cockpit's pictures** (`IMG`, their colours mapped in the cockpit's light): each drawn once into a kept target
  the size of its region on the window (the picture within its clip), through the frame's palette; enlarged, its
  edges smoothed by the shim's `smooth_pixels` shader (ported to GLSL ES 1.00: stairs of an edge made slopes, corners
  kept, neighbours of nearly the same colour blended), at 640 x 480 or `PictureScaling::Nearest` the nearest pixel, by
  a program of its own of two texture reads; "The edges in three draws" below;
  composited premultiplied. Up to 6 kept, by their bytes, light, place, clip, target size and the palette's colours they hold; a picture the
  list gives twice at the same place (the original draws a chosen one again) drawn once. In a window wider than 4:3
  the cockpit's pictures are drawn with their sides instead ("The cockpit's sides").
  A picture that only moves (the attitude ball's tape) keeps its place among them and its indices, and is drawn into
  its target again at its unrounded row.
- **The edges in three draws**: a palette that changes makes the enlarged pictures again at every step (the blackout, the
  sun's glare), so their smoothing is parted by how often its answer changes. First the picture in its colours at its own
  size, a texel of nothing around it (`colourPicture`); then for each of its pixels and each of its four sides how far
  the edge there goes both ways and where the next stair ends, four whole numbers in a texel (`findEdges`, a quarter of
  one target a side): the long search, the same for all the target's pixels within one of the picture's; then the
  target's pixels by four pixels of the picture and those numbers. The two targets on the way are one each for all the
  pictures and only grow. The pixels are those of the search made at each of the target's pixels, to the last bit
  of a colour (`performance.md` "The hitches in a hard pull"). In ES these shaders ask for their textures in high precision
  (`precision highp sampler2D`): a sampler is `lowp` there by itself, and where an edge lies between colours nearly as far from
  both sides the lost bits decide it another way (seen on both of the notebook's cards, up to 113 of 255 in a pixel). A kept picture cannot be darkened instead: which neighbours are blended and what is an
  edge is decided by how far the colours lie apart, which the fade changes.
- **A symbol's straight strokes as lines** (`OverlaySettings::strokesAsLines`, on in `kSmallOverlay` alone): the parts of a
  symbol that are straight lines a pixel wide and nothing else are taken out of it when it is first drawn
  (`GlyphTracer::takeStrokes`, `pictures.md` "The glyphs traced") and drawn as the list's lines are, at the same places; what
  is left, if anything, comes from the atlas as before. So no symbol is named and nothing is written by hand. What it takes of the HUD's layout:
  - the range scale (5 x 146 pixels) and the landing's scale (23 x 147; its numbers, a part of the symbol, stay in the atlas);
  - the heading tape's line with its ticks (394 x 4), the long level line under the heading;
  - the marks below the boresight (127 x 53, twelve straight marks), the boresight's cross and the two frames of a contact.

  The line at the aircraft's pitch and the aircraft's symbol are lines of the list itself and never were in the atlas; the
  helmet's sight (103 x 101) is a thick ring, no strokes, and stays. On a phone these had cells of 28 x 592 (the range scale), 50 x 298, 396 x 6
  (the tape's line, one texel a pixel) and 258 x 110 texels. **Measured** 2027-01-01 at 640 x 360: the cells take a third to two
  fifths fewer texels (65,408 instead of 103,472 in `AIR1.TRK`, 119,728 instead of 180,624 in `CAS_1.TRK`), for one or two draws more
  than without (16 to 23, still fewer than before the joining). The picture is nearly the same: 490 to 770 pixels differ, 60 to 290 of them by
  more than 8 of 255, at most 52, all along those strokes. A level or upright line between two rows or columns of the target is still
  drawn over both, dimmer: that comes of its place, not of the atlas. With the defaults at 1920 x 1080 and 2560 x 1440 the
  strokes would change up to 84 of 255 in a pixel, so they stay off there.
- **On a small graphics chip** (`OverlaySettings`, given to `create`; `kSmallOverlay` for a phone of 640 x 360): an
  atlas of 704 x 704 of 16 bits (32 where the driver draws into no 16) with 4 texels a pixel, the largest glyphs with
  fewer (`largestCell`), the symbols' straight strokes as lines (above), without mipmaps (made anew they would cost a picture some ms whenever a glyph comes; EKA2L1
  makes none): a pixel is the mean of four places of it; no `smooth_pixels` program, which such a chip can refuse and
  which no target of 480 rows or fewer uses; a picture made smaller is the mean of the pixels it covers instead of the
  nearest, in two steps (`reducedInTwo`): first in its colours at its own size, into one target kept for all of them,
  then made smaller by one read between the texels (all in one program came out wrong on the E7 and the X7, a target
  made anew for each picture left EKA2L1's screen standing: `player.md` "What the E7's and the X7's driver wants").
  **Where the driver draws into no 16 bits, it is all in one program**: that is the 808's, whose chip the two steps stop
  for good (`player.md` "What the 808's driver wants"). The defaults are what every other platform draws with.
- **For a chip that draws in tiles** ("Before the picture itself", below).
- **The instruments and the lamps** (`scene.md` "The instruments"; parts `Instrument`, `Lamp`): needles, bars, glyphs and
  texts as above, at the frame's places (not moved with the HUD's anchor), from the latest step's values (the smooth
  motion does not turn a needle). A lamp, which classic draws as its box's pixels of the unlit colour recoloured, is
  that shape traced as a glyph (`colourGlyph` of the front picture, kept in the atlas) and drawn in the lit colour over
  the smoothed panel; the unlit colours are the same in every light, so a shape is traced once.
- **The radar screen** (`scene.md` "The radar screen"; part `Instrument`, as the items it is drawn among): its frame,
  grid, scale, map, route, airfields, emitters, contacts and texts are the same lines, polygons, glyphs and texts as
  classic's, so they come out as vectors and traced glyphs at the window's resolution with no work of its own. Its
  five-cornered patch over the scope's lower corners (outside the radar's sector: two triangles that meet at the
  lowest corner, where the aircraft is) is a polygon that is not a box, filled as the original fills it (above, "Lines
  and rectangles"; the box of its corners would hide the scope's whole lower part).
  **Its camera's picture** is drawn where the list's marker stands (`OverlayKind::Scene`), between the items before it
  and those after: the overlay's drawing calls the renderer back (`ModernOverlay::SceneDraw`) with the marker and the
  screen's camera, and the renderer sets a viewport over the screen's box on the target and a scissor over what is seen
  of it, places a camera on that box from the screen's camera and draws the ground and the objects through it in the view's depth passes (the screen
  looks at the ground from far, where one pass from near to far would hide an object in the ground), then puts the viewport, the depth test and the scissor
  back. **The box is the marker's** (`screenPlace`): about its view centre, which the pan and the shake move with the
  panel, cut by its clip and the target, so the camera's picture stays in the screen when the pilot looks aside. **The camera is the one of the
  instruments drawn**: with the cockpit's sides shown, the side list's (`makeSideInstruments`), not the snapshot's:
  where the pan takes the screen out of the 4:3 frame the original draws none and its camera stands still, while a
  window wider than about 2:1 still shows it. The ground is this renderer's own, so the screen shows **more than the original's**: its smooth meshes and
  its reach and detail settings where classic has the original's coarse tiles. The look's colours come from the
  ground's palette: where a chunk holds the view's style colour, the look's colour is shown instead
  (`ModernGround::setScreenLook`), so the chunks keep the colours they were built with. The ground reads the screen
  camera's own flags (`scene::kScreenCameraFlags`), not the view's: no dots near the camera (the view's were drawn
  black there, which the original's screen has not: Marek, 2026-12-24), no points, no style 1 dots, every style
  filled; the view's meshes' flags are kept (this renderer's more detail). Then **the cells' objects** (the mission's
  ground objects and the map's), which the original's terrain draws in its tree (`ModernObjects::setScreen`, built
  again after the view's, as a mirror's): none of the object list and no smoke (the original's chain is the terrain
  alone), no kind whose flags say no more than that it stands on the ground (`0x800`, as classic's), the cells within
  the screen tree's reach (`0x5DC` at every level) of the screen's centre (the scope's ground point, the TV's aim
  point) — more than the original's branch on the way there from the eye —,
  the distances by the screen camera's own shift (`RadarScreenCamera::distanceShift`: the TV's 7, the scope's by the ground step),
  the size factor by its corners, the scene's slots by its flags (no shadows), its light and sun, and the
  colour entries through its tables: the radar's colour ramps in force and remapped as classic's
  (`scene.md` "The ramps remapped": a light scaled by its ramp's brightness, the ramp
  through the table again; `shadeEntry`).
- **The mirrors** (`scene.md` "The mirrors"; **built** 2026-12-24, M6e step 11; part `Instrument`): real mirrors at
  the window's resolution. Where a mirror's item stands (`OverlayKind::Mirror`, `SceneDraw::drawMirror`) its picture
  is made the first time in the picture (`ModernRenderer::drawMirror`): the world through its own camera into a
  picture of its own (`gl::Target` with a depth and a stencil, as many samples as the picture it is shown in: the
  window's antialiasing, one in a capture) at the target's scale, its width and height times the overlay's scale; then
  the overlay's target, viewport and state put back. Its camera is the snapshot's mirror camera (`MirrorCamera::made`:
  every mirror's in the cockpit view), moved between the steps with the player's pose of the moment when the poses are
  smoothed (`SmoothMotion::subjectCamera`: the eye and the look in the player's axes, as the cockpit's camera is);
  through it the backdrop and the sun, the ground (`ModernGround::prepare` with its camera) and the objects (the
  player's own aircraft left out where the file says, `ModernObjects::setHidden`) in their depth passes, as the view's
  world. The picture is shown through the file's spans (`showMirror`): a rectangle a span, each the span's part of the
  picture, over the mirror's whole box at the item's place; the frame's clip is not applied. In a window wider than
  4:3 the side list's instruments chose the mirrors again in the widened clip (`scene::showMirrorsIn`), so the side
  mirrors are shown in the cockpit's sides too, where the original's choice (the 4:3 view) leaves them out. More than
  the original's: its own reach, detail and smooth motion; its rows at their own places (classic's copy slips the rows
  after a row without a span: none in SCE 1.5's files). Checked by `modern-agree-` and `modern-es2-T_FREEF_TURNS-mirrors`
  and `-T_FTOFF_CLIMB-mirrors` (the panned cockpit, the mirrors in the overlay's share).
- **The HUD**: anchored at the nose: its items (part `Hud` and the world-bound parts) moved so the HUD's centre pixel's
  centre lies where the subject's axis 0 is projected (`noseOnOverlay`, half a pixel higher as the backdrop draws its
  horizon; `hudShift`), so the pitch line at 0 lies on the drawn horizon at any aspect and field of view (the
  original's own is about 1.4 pixels off: at 640 x 480 the shift is that much). Its glass (the clip) stays. The
  world-bound parts (`scene`'s `drawHudWorld`: the waypoint circle, the heading tape, the aircraft symbol by bank, the
  pitch line) are made again each refresh from the attitude at the picture's moment at sub-pixel places and drawn
  where the list began them; the list's own items of those parts left out; the numbers stay the step's. The attitude
  is the step's (`hudAttitude` of the HUD's inputs), moved, while the smooth motion makes the poses, by the subject's
  turn from its step pose to its pose at the moment (`attitudeAt`: the heading, pitch and bank of both poses' axes as
  the simulation takes them from its axes, their differences added); the nose the anchor is taken from is the
  subject's pose at the moment too.

### Before the picture itself

What is drawn into a picture of its own (the mirrors, the radar screen's
camera picture, the cockpit's pictures, the glyphs of the atlas) is drawn before the frame's own target is cleared
(`ModernOverlay::prepare`, which goes through the list as the drawing will), not where the list has it. A chip that draws
in tiles puts the unfinished frame away and takes it back at every such change, and a PC's driver takes its time over it too
(`performance.md`). `ModernRenderer::setApartFirst(false)` draws each where the list has it, for a comparison: the
pixels are the same but for a few in the radar screen's camera picture, at the edges of what it shows (a target of its own rounds them
another way). So:

- **The radar screen's ground** is built as the view's own: within the picture's budget in a flight, whole where the
  view's is whole (`setGroundWhole`: the first picture, a capture). So ground the scope's point or a TV-guided object's
  camera newly comes over fills in over a few pictures on the small screen and holds no picture up.
- **The radar screen's camera picture** is kept (`keepScreen`) and drawn again when the simulation's step, the place of the screen's
  camera (its direction is not compared) or the palette is another; `setScreenSteps` keeps it for more steps. Only in a picture without samples: in one with
  several a pixel (the window's antialiasing) it is drawn at every picture, straight into its box where the list has it.
- **One blending for all the pictures** (`ObjectPainter::setCovering`): the objects are blended in the view as in the radar
  screen's picture, whose alpha is read. Some drivers compile a shader anew for each blending (`player.md` "What the 808's
  driver wants").
- `setMirrorsInTurn` (apart from it, off by default): one mirror is drawn anew in a picture, in turn; the others are shown as
  they were up to `kCockpitMirrors` pictures ago. One seen for the first time is drawn at once.

**A kept cockpit's picture** is made again only when a colour it holds changed in the palette (`Kept::has`), on every platform:
the night's palette moves other colours at almost every step.

### The cockpit's tiles

The panel hides half of the world by day and shows nothing in most of the rest of its picture. So the large kept picture (the cockpit's
sides, or a single picture over at least a quarter of the target) is looked at once, when it is made, in square tiles
(`pictureTiles`), each of them one of three:

- **Shows nothing**: not drawn. The others are drawn as triangles with the picture's own texture places, so each pixel is the
  one the whole picture would give.
- **Hides all under it** (every texel opaque, those its edge pixels blend with too): before the world its region is put at the nearest depth
  without a colour (`ModernOverlay::cover`), again after each clear of the depth, and the sky, the stars, the sun and the sea level,
  which else ask no depth, ask for it then without writing any (`drawWorld`'s `covered`). Nothing of the world is drawn there.
- Else drawn over the world.

Not with a scaled world (its picture has another size), a mirror or the radar screen's camera (their targets are their own), nor
with `setApartFirst(false)`: the pictures are not known before the world then. The picture is the same to the pixel
(`ModernOverlayTests.cpp`: a panel with gaps, with and without). `OverlayReport::covering` counts the pictures that hide something.

## The map and the clock

The map F10 and the clock F11 (`scene.md` "The map and the clock") have no world here: the target is cleared to
black and the overlay drawn alone, over their kept picture of classic flat's (`render-classic.md` "A flight's
pictures": the map's world from above with the clock's face, the clock's face on black), given by
`setBackground(indices, version)` (the app's `FlightPictures::background`). It is drawn as a kept cockpit picture
("The overlay"): its 640 x 480 indices through the frame's palette (the map's fixed palette), smoothed at the
target's scale over the frame's 4:3 at the target's height, under the overlay's items (the marks, the cursor, the
label and the digits as vectors and traced glyphs); made again when its version, the target's size, the scaling or
the palette change. Its sides beyond 4:3 stay black. Looked at 2026-12-22 at 1280 x 720 (the map turned and clicked,
the clock).

## The cockpit's sides

In a window wider than 4:3 (at least a whole pixel beside the centred frame on each side) the cockpit fills the sides
beside the panel with the pictures the pilot's pan would bring there (`scene.md` "The cockpit's sides"), as the
remastered shim does for its wide frames (its knowledge base 5.15): the cockpit's record in the list (all five
pictures in the cockpit's light, the pan's offset, the clip) and the clip widened by the columns beside the frame
(rounded up); `scene`'s `composeCockpit` lays every picture that meets it into one picture of frame indices, and that
one is drawn as a cockpit's picture is (through the frame's palette, its edges smoothed by the same shader, kept while
its pictures, light, pan, clip, target and palette stay), where the list's cockpit begins, in place of the list's own
cockpit pictures. Smoothed as one picture, the panel and its neighbours join without a seam: the stairs of an edge
that crosses from one picture into the next are made one slope. The sides move with the pan as the panel does (a
column of the pan moves all of them by 320 of the frame's columns). At 4:3 or narrower, without a cockpit (the outside
views, ejected) or when the composition fails, the list's own pictures are drawn as they are, so 4:3 is unchanged.

What the sides show (SCE 1.5's pictures): straight ahead the left and right pictures (320 columns each, from the
frame's rows 51 and 46 down past its bottom) fill the sides to 8:3 (21:9 included), the canopy's arches and the side
consoles continuing the panel; the world shows above them (beside the canopy's top) and through their glass, as it
does through the front's. Wider than 8:3,
beyond them is the world (drawn across the whole window: the view out of the canopy with no frame), and at the bottom
the far ends' lower pictures where they lie. Looking up or aside, the parts of the sides no picture covers show the
world, as the original's frame shows it above the panel.

The instruments beside the panel: with the sides shown, the list's instruments are left out and drawn again from what
the cockpit's record holds of them, chosen by the widened clip at the pan's offset (`chooseInstruments`), so a dial
that the pan has moved past the 4:3 frame's edge shows its needle, and the radar screen its camera's picture of now; the slip balls stand where the pictures so far moved
them. All of the instruments lie on the front picture; the side pictures have none of their own.

## Drawing and capturing

`ModernRenderer::draw(snapshot, sinceStepUs, width, height)`: the smooth motion's refresh (its poses and camera; the
snapshot's own when off or not handed over; every part of the picture, the backdrop, the sun, the ground, the objects
and the HUD's anchor, from that one camera), the viewport, the clear (all the target has, at once), the camera placed from the smooth motion's (only
the overlay without tables, a view or a projection: `DrawReport::placed`), the backdrop, the sun, the depth's passes
(the ground in each, then the objects, built once at the smooth motion's poses: `motion().object(i)` of the
snapshot's object i), the overlay; what it did in `report()` (the ground's: `GroundReport`, the chunks wanted,
pending, built and drawn, the dots, the reach, the counts made, the building's CPU time; the objects' counts:
`ObjectsReport`; with a clock given (`setClock`, the app's µs) the CPU time of the ground's choice and building, the
objects' decision, the depth passes' drawing and the overlay's), the overlay's in `overlayReport()`, the smooth
motion's in `motion().report()`; the app writes the parts' times into `--frame-times` (`app.md` "The frame times"). The parts' times count the driver's waits too (a framebuffer switched in the
overlay can wait for the GPU).
`capture` builds the ground completely first, then draws into a target of its own (`render-gl.md` "Drawing with the
layer") and reads its RGBA pixels back, the bottom row first; the app writes them as a 24-bit BMP (`app.md` "The
flight's pictures"). The shaders are GLSL ES 1.00, high precision where the fragment shader has it.

## Tests

The tests without a context are portable (`tests/unit/render/`, in `reborn_unit_tests` on every desktop and, but
the `*GameTests.cpp`, in the Symbian unit program, `build.md` "The tests"); those with one are in `reborn_gl_tests`
(with the app's build; skipped where no window with that context opens). For Symbian the large tables are blocks of their own, none above about 4 MB (`build.md` "Traps"):
`ModelMeshes` (about 3.7 MB on x64) makes its build scratch at its first mesh (the vertices, 2 MB, and
the indices and faces, about 1 MB), `ModernObjects` (about 4.5 MB on x64, 3.7 MB on ARM, its trails' vertices the
smoke's too, but not the soft smoke's own block of 1.7 MB) its cells' cache with the map (about 2 MB) and its round lamps' list when they are turned on (0.3 MB), and
the tests make each on the heap, a case's own (gone with
it) and first in Symbian B's program.

`tests/unit/render/ModernCameraTests.cpp`: the camera (the classic projection at 640 x 480, the vertical angle kept at
16:9, the field of view's setting, positions far apart relative in 64 bits, the matrix against the projection, the
near and far planes), the depth's passes at 24 and 16 bits and fewer places than passes, and the bands' slices (the
thin bands skipped, a level view). `tests/gl/ModernTests.cpp` in `reborn_gl_tests` (`render-gl.md` "Tests"): with the
hidden window's context the backdrop flat (each pixel its slice's colour and pattern) and smooth (the colours at their levels, the gradient
between, the horizon), the sun (its pixels at the hot spot, a gap, hidden by the flags, the clouds and behind the
camera; its checkerboard's own pixels by default and in the flat look, one even colour when mixed in the smooth look, in the
palette's new colours too), the night's stars (over the sky alone, nothing darker by them, none by day nor in the flat look), a light point
alone as a small round point in its colour and its dark moment as nothing, the depth's passes reported; with prediction and a climbing subject, the ground's horizon (its cut and
haze) the one of the smooth motion's camera, not the snapshot's; a shadow alone (a model turned
about every axis whose shadow's faces overlap, one above the other and a flattened part with a decal on it, the sun to one side, looked at from above):
every pixel of the picture as without the day's flag or darkened by the shadow's share exactly once; a marking half under
the sloping face it lies on the same in every pixel as with that face wholly under it, the later plate over its corner
too; a face flat by
the ambient in both looks: at the brightest light the grey ramp's top, at a middle light classic's index (flat) and
half way between its neighbours (smooth), as `entryShade` says. ctest's `modern-agree-<flight>` (`verification.md`) compares whole flights at
the original's reach (the user's settings with the distances at 1): the world's share and the overlay's (`overlay`,
`overlay-average`, the status line's alone `status`, `status-average`); `modern-es2-<flight>` the same pictures in OpenGL ES 2.0 against GL 3.3 core (`verification.md`
"The modern picture in OpenGL ES 2.0"); `modern-agree-depth24-<flight>` the first with the depth packed at 24 bits and
the same ratchets. The ground's triangles: `scene.md` "Tests". On a map written there (three walls at 3, 9 and
22 km) the radar screen's camera picture: a wall inside the screen straight ahead, the same pixels where the pan has the
screen, beside the 4:3 frame at 21:9 as its camera is now, and no pixel outside the screen changed by it; a far hill's colour in the smooth look: near, between two far styles, the last one, that one over dark ground
at night, the same at the ground's distances 64 and 24, and in the flat look at 64 the near face's own.
On another (a valley of two pieces in one colour) the hills' relief: a jump of the light at their border before, none after
it, a slope uneven in `fine` and more in `strong`, none of it in the flat look, and off again every byte as at first.
Switched between two pictures of a flight: the same regions drawn at every picture until each is made anew, then nothing
more made. The world's own samples: as many as the window's the same picture to the byte, four in a target of none next to a
target of four, a target of four with a world of none another picture.
On a third (a coast, no region round it) the sea: in each setting the glint on the water, the land as it was, the far sea up to
the horizon; none of it in the flat look, and off again every byte as at first. Switched between two pictures of a
flight, from each setting to each: the next picture's water the new one's, the whole picture the same bytes whatever was
before, the same setting again no program and no texture made; a driver that refuses the programs: said, and the picture
the one of off.

The render scale in `ModernTests.cpp`: at 100 the picture the same to the byte, at 50, 25 and below the least the world
in its place (at most one colour in 50 off by more than 12), and 100 again the first one.

`tests/unit/render/PictureFadeTests.cpp` (no context): the shares with and without a crossing, the eye a quarter of a
second ago in a steady flight at 30 to 1000 pictures a second and after standing, begun anew by a jump, a pause, another
view and a time that goes back. The fade drawn: `ModernObjectsTests.cpp` (a level between two distances as two draws
whose parts of the pixels meet, the part of the nearer level with it, an object flying along whole, a mark and the reach
by their shares, none in the flat look) and `ModernTests.cpp` (half way between two levels the nearer one's face in 45 to
55 % of its pixels and no pixel of either left empty).

`tests/unit/render/ModernObjectsTests.cpp` (no context) on a model
and tables written there: a concave polygon and one of 128 corners cut into triangles; a model's lists, levels,
colour entries, part, shadow and planar flag; its vertices' decal layer, back colour and smooth normals; the faces a
flat part is drawn over (a sloping one and a bent one before it; not one far above it, under it, turned away or after
it, by the side's order too; none far off); a part drawn at half its size in classic's shade; an object at
its level with its part posed where classic's 16-bit transform puts it, its colours, its light points at night,
farther a mark, past its reach nothing, the detail and the distance multipliers and a larger target moving them; the
light points as round lamps (their places, sizes, light and colour; none by day, in the flat look or with the setting
off, where the dots stay); the
cockpit's subject and the objects on the ground not drawn; a trail's beginning at its object's offset point in the four
phases, at the smooth motion's pose, without an offset, let go and on an object standing still; a smoke plume's puffs by
its age and distance; more of the cells' objects than the draws' room, looked at along each axis: the farthest cell's left out,
all of the list's and the nearer cells' drawn; groups of one model three times, with levels as the game's trees have them, as
one draw that shows at 69 distances the triangles and lines, in place and colour, that the same group with its parts apart
shows, and each kind of group whose parts stay apart. Every colour word (16 brightnesses, 32 ramps) flat
and lit at lights from none to past the brightest: the flat look's shade classic's index (`render/classic`'s
`flatColour` and its lit arithmetic; lit within 1, the floats' rounding), the smooth look's within the ramp and within
half a shade of classic's, both at the ramp's top at the brightest light. `tests/unit/render/ModernObjectsGameTests.cpp` with the
game: every model of `SHPLIB.LBB` builds (no mesh short of room); at night before each airfield of the map the lamps
drawn past 5 km with the same models as without them; with the reference frames, the six reference
flights flown headless and at each frame's step classic flat's world drawn (its levels told by
`WorldDraw::setLevelFunction`) and the modern objects built at the original's settings: every model classic drew is
among the modern objects (the list's by kind and distance, the cells' within 2 m, or up to 4 m above where classic's
16-bit products cut its distance down in a turned view: the cockpit panned to the mirrors) at the same level; every model's
shaded colour at the frame's light within its ramp in the smooth look from facing away to facing the sun, and where
classic's facing the sun is the ramp's top (the Su-27's white by day: hundreds in the outside flights) the smooth
look's within half a shade of it. Its last case (M6a step 9): `SHIP1.MIS` flown headless to step 40 and a camera
placed 600 m from a unit with state words: the snapshot holds the flight's changed cells (5, 174 objects, 3 units with
state words), and classic's world and the modern objects each draw more models with them than without (20 and 17
each, **verified** 2026-12-22): the mission's ground units drawn by both.

`tests/unit/render/SmokeLookTests.cpp`: the billows' tile repeating, from its creases to its tops; a puff facing the eye, the
farthest first, none behind or beside the view; the haze as the eye comes in; what a burst sends into the ground; an
effect's puffs between two ages; more pieces than the room, counted. `ModernObjectsTests.cpp` has a plume, a trail and an explosion (an effect, a missile that went off) with the look, a plume thinner towards the end of its reach, a far explosion with a low detail, in the
smooth look only, and a flame. `FlameLookTests.cpp`: what is a flame and what is none, its layers' ends and widths; the same
density from the side and from behind, even along it, none past its rim; fewer pieces farther off. `CloudLookTests.cpp`: an outline filled, nothing outside it, an end with bulges far too small;
a piece's shades from beside, above and below; far off fewer pieces, their shares together without a jump. `ModernObjectsTests.cpp` has the layer by the
objects' reach, four times at most, soft with the look only; `ModernObjectsGameTests.cpp` each of the game's eight clouds. `ShadowGroundTests.cpp`, on a ridge it writes: without a mesh one piece at sea level, over one slope one
piece in its plane, over the crest and the foot every ray along the sun on the ground, a slope turned away from the sun
or above what throws the shadow left out. `GroundMeshesGameTests.cpp` lays shadows on the hills of the game's map: the rays
end on the ground as it is drawn (all but a few in ten thousand, at its folds). `ModernTests.cpp`: smoke over the
picture, brighter toward its fire; a flame brightest at its middle, fading without a step to its rim; a cloud's piece dark below, light above, nothing under its flat side; a shadow over a ridge's crest darkening each pixel of both slopes once; each of the two off
the same in every pixel.

`tests/unit/render/OverlayLayoutTests.cpp`: the overlay's mapping (centred, the status line across), the radar screen's
box under the pan and its part within the clip (4:3, 16:9, 21:9), the HUD's pitch
line at 0 on the drawn horizon within a pixel at 640 x 480, 1920 x 1080 and 2560 x 1080 (computed: the cockpit's look
pitch, the nose's place against the backdrop's elevation 0). `tests/gl/ModernOverlayTests.cpp`: without a context the
HUD's angles of axes as the simulation's and its attitude moved by a turn (its sine and arctangent tables made with
`<cmath>`, so desktop only); with the context, at 640 x 480 a rectangle and a level line on
classic's pixels, outside the view black, a text's glyph traced once, the status line's bar across 1920 x 1080; an enlarged staircase a straight edge, the same after a larger picture; a lamp recolouring the
panel's pixels where the pan has it, at 1440 x 1080 and beside the sides at 1920 x 1080; a thick line over its whole
width once; a picture whose glyphs start the atlas again
the same in every pixel as one from an empty atlas; lines and letters of one colour two draws, one of another colour between them
in its place; with a small chip's settings a scale the test writes exactly on classic's pixels without the atlas, at 640 x 360 as from
an atlas of 8 texels a pixel, and a symbol's stroke kept when the atlas starts again with it; the
cockpit's sides at 1920 x 1080 and 2560 x 1080 (a front and its two neighbours the test writes, an edge slanting across
them) the same in every pixel as the three drawn as one picture (no seam), the sides covered, and at 1440 x 1080 the
picture the same with the cockpit's record as without it; a panel with gaps over a world, the same in every pixel with the
world left out where it hides it as with the whole world drawn. `tests/unit/render/PictureTilesTests.cpp`: the tiles that show nothing and
those that hide all, at a region's edges, moved and larger than their picture.

`tests/unit/render/SmoothMotionTests.cpp` (no context) on snapshots the tests write, at steps of 1/16 s and of 1/128 s: off
draws the snapshot as it is; interpolation exact at the steps' times, half way at half way, held at the latest; the
cockpit's eye and look composed in the subject's axes; prediction exact for a constant motion, held at its reach, a
slower step's correction eased with each refresh's jump within the correction's share (over refreshes, and over a
step's time: the share at each moment), an object's first step taken at once; a new object, a jump of the clock and a
snapshot not handed over drawn as they are; frames paced every 31 ms, or on the steps' moments, with refreshes at
144 Hz: every refresh moves a constant motion by the same distance in both ways (no hold, no jump), interpolation a
step and the frames' spacing behind, or a step when on the steps; the outside view's camera turned half round to the
look shown (off and interpolating), the look none the snapshot's camera, the cockpit's never turned. The math itself:
`tests/unit/scene/SmoothingTests.cpp` (`scene.md` "Tests"). The same trace with each way: `app-window-smooth-*` and
`app-window-independence-smooth-*` (`app.md` "Tests").

## Traps

- **A palette that changes makes the cockpit's pictures again**, each step while it does: the blackout and the redout
  by the player's g, the sun's glare. They are smoothed over the whole window, so what is done there for each of the
  target's pixels shows as a stutter in a hard pull on a tablet ("The edges in three draws"; `performance.md` "The tablets and
  the phones"). Tried and left out, as neither gained a tenth of a millisecond on a PC: the search begun past the pixels
  alike beside it (told once from the picture's indices), and only the tiles drawn that show anything.
- `near` and `far` are macros of the Windows headers: no name of that spelling in a header a Windows file includes
  (nor as a local in a source file that includes them).
- A model's flat parts in one plane (the fin and its flag) need the ranking of "The objects": a fixed layer for all
  of them leaves the later one hidden in the earlier.
- More layers do not mend a marking its hull hides: what it needs grows without end as the eye comes near the hull's
  plane, and pulled that far it shows through whatever is near above it (the MiG-29's wing, seen from above).
- The meshes' tables are fixed arrays of several megabytes: `ModelMeshes` and `ModernObjects` live on the heap.
- A picture draws at most `ModernObjects::kMaxDraws` (8,192) models (more counted in `leftOut`); over the densest town
  found 16 and 16 ask for at most 4,779 (16,650 while a group of trees was 4 to 12 draws). The farthest are left out, at
  once and without a fade ("The cells' cache").
- A hidden window's GPU time (`--hidden-window`, timer queries) leaves out most of the pixels' cost (none of its pixels
  is shown): measure a setting's GPU time fullscreen, the hidden window for the CPU's.
- The renderer holds the backdrop's corners, the tables and the smooth motion's kept steps (about a megabyte): make
  it on the heap. The overlay's tracer and pictures' buffers are its own heap blocks (megabytes).
- The ground's scratch (a chunk's vertices and indices, about 15 MB) and the chunks' table are on the heap; a chunk
  that does not fit is drawn in part (`GroundCounts::full`): the room is the measured largest chunk's with margin.
- The sea level's ground has no depth: anything drawn after it in a pass must be above sea level or be depth tested
  against what was drawn with depth only.
- GLSL ES 1.00: `half` is reserved, a loop's index is an `int` with a constant bound (the shim's `for (next ...)` with
  a float made an `int` loop and a `break`).
- The overlay draws into the bound framebuffer: drawing a glyph into the atlas or a picture into its kept target binds
  their own; the one bound before (`GL_FRAMEBUFFER_BINDING`, a capture's target) and the viewport are put back.
- `ModernCamera::relative` of a braced position is the integer one; a smoothed position goes to
  `relativeSmoothed` (an overload of the same name would make `relative({x, y, z})` ambiguous).
- The pattern's rows go by the target's rows from its top (`gl_FragCoord` counts from the bottom): the fragment
  shader counts them from the target's height.
