# The modern renderer

## Overview

`render/modern` draws a flight's picture from the frame snapshot with OpenGL (ES 2.0's features, `render-gl.md`) at
the window's own resolution: the picture F12 shows by default (`app.md` "The modern picture"). It reads only the
snapshot; nothing it does reaches the simulation. State (M5 step 5): the camera, the sky's and the ground's bands as a
backdrop in two looks, the sun's picture, the depth's passes, the map's ground (its tiles' polygons, points and dots,
its meshes) as far as the ground's distance multiplies the original's reach. The objects and models, the overlay and
the cockpit come with M5 steps 6 to 9 (`roadmap-plan.md`). Each step is measured against
classic flat by the share of the view's pixels whose colours agree (`verification.md` "The modern picture against
classic flat").

## Scope

Owns the modern picture: its camera, the backdrop, the sun, the depth's passes, the ground's cache on the GPU and its
drawing, its shaders and the pictures it captures for the comparison. Not here: the view's camera, the palette, the
bands' tables and their colours (`scene.md`, `models.md`), the ground's triangles made from the map's blocks
(`scene.md` "The ground's meshes"), the blocks themselves (`map.md`), the GL layer (`render-gl.md`), the classic
renderer the comparison is made with (`render-classic.md`), the window's loop and the modern pictures' run (`app.md`),
the RGB comparison (`frames.md` "frame-diff").

## Key Files

- `src/render/modern/ModernCamera.h`, `src/render/modern/ModernCamera.cpp` — the camera on a target: the original's
  projection, the field of view, positions relative to the camera, the matrix, the depth's passes.
- `src/render/modern/SkyBackdrop.h`, `src/render/modern/SkyBackdrop.cpp` — the elevation over the target, the bands'
  slices, the backdrop's triangles in both looks, the sun's place.
- `src/render/modern/ModernGround.h`, `src/render/modern/ModernGround.cpp` — the ground: the chunks wanted around the
  camera, built a little each picture and kept on the GPU, the dots near the camera, drawn in each depth's pass.
- `src/render/modern/ModernRenderer.h`, `src/render/modern/ModernRenderer.cpp` — the renderer: its programs, the
  tables, the sun's picture and the map's files given, a picture drawn, a picture captured.
- `src/render/modern/CMakeLists.txt` — the library `reborn::render_modern` (`scene`, `render/gl`).
- `src/app/ModernPictures.h`, `src/app/ModernPictures.cpp` — the renderer set up from the settings (the ground's
  distance among them), the game's `sun.img` and the flight's map files; the modern pictures beside the classic frames
  (`app.md`).
- `tests/gl/ModernTests.cpp`, `tests/gl/GlTestContext.h` — its tests in `reborn_gl_tests`.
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
  target has 16. The ground is drawn in each (below); the objects come with M5 step 6.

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

## The ground

`ModernGround`: the map's ground (`map.md`) as `scene`'s chunks (`scene.md` "The ground's meshes": a region's tile,
its 16 sub-blocks and their cells as triangles, metres from the region's centre) kept on the GPU.

- **The cache**: at most `kChunks` (320) chunks, each in at most 8 parts of at most 65,536 vertices (16-bit indices,
  `render/gl`'s `nextMeshPart`), the sea level's parts and the meshes' apart. Each picture (`prepare`) wants the
  regions around the camera's: smooth, those whose square comes within the haze's end (below); flat, the original's
  rings (1 to 4 by the altitude, `render-classic.md` "The tiles' tree") times the ground's distance; at most 8 rings.
  A chunk not wanted is kept until its slot is needed (the least recently wanted, never one of this picture).
- **The building**, a little each picture: the nearest chunk wanted and not built first, in 19 steps (the region's
  block read and added, each sub-block's, the layers sorted, the upload); a step that reads a block or uploads is
  heavy, and a picture does at most `kHeavySteps` (1) of them (the cheap steps, absent blocks, up to 256). A block is
  read through `scene`'s `TerrainBlocks` from the flight's map files (`sim::MapFiles`, the classic renderer's, the
  library read once). `capture` builds all of it first. Measured on SCE 1.5's map: a chunk is made in at most 7 ms
  (the largest 34,297 vertices, 46,605 indices), a heavy step takes at most about 1.6 ms (the upload), T_FREEF_TURNS
  at 144 Hz misses no refresh by it.
- **What a picture draws**, chosen per vertex by the vertex shader (a vertex left out goes beyond the far plane, its
  triangle with it):
  - The tiles' polygons, points and style 1 dots (`GroundKind` 0 to 2) when their tile's centre is within the
    original's reach of its level (region, sub-block, cell: `scene`'s `groundReach`, the altitude's share and
    distances) times the ground's distance; a style by the camera's flags (with `0x4` only style 8 filled, style 5
    never), the points by `0x8`, the style 1 dots by `0x10` (`models.md` "The time of day").
  - The meshes within the meshes' reach: the sub-blocks' reach times the ground's distance (so no mesh disappears
    while its ground is drawn; the original's own limit `0x4650` is not used). Near faces within `4000 m` beyond its
    radius and `5000 m` (both times the ground's distance), else the far set with the far style by `1750 m` steps,
    the low set when the camera's flag `0x2000` is off; the meshes only with the flag `0x1000`.
  - The dots near the camera (flag `0x200`): made each picture on the CPU as the original makes them
    (`render-classic.md` "The tiles' items": the level 6 tiles the tree reaches unprojected, 24 points or 8, the
    symbol's side by the distance), the original's reach, not multiplied; light grey when the colour under the first
    dot is one of the day's two (the topmost polygon there or the ground's band), else black.
- **The order**: in each depth's pass, the sea level's parts first without the depth test (nothing lies below sea
  level, so the layers' painter's order alone is right and nothing fights), the dots, then the meshes with the depth
  test (less) and writes. The sea level's fragments above the horizon's level are discarded (the original's sky bands
  are drawn over its ground there). A chunk is drawn in a pass when its sphere (its highest point) meets the pass's
  depths and the view's four sides.
- **The looks**: flat, the original's colours from the frame's palette (frame indices `10 +` the game's), each
  pattern chosen per pixel 4 x 4 as the backdrop's, the far styles by distance; smooth, every mesh its near faces
  shaded by height as the original's OpenGL driver does it (`scene.md` "The ground's meshes": the colour per corner),
  lit by the sun through the vertex's normal (ambient + sun light × the normal toward the sun, over the same for flat
  ground, kept between 0.5 and 1.5), the polygons' two colours mixed by the pattern's share, and a haze from 15 % of
  the haze's end to its end toward the ground's colour at the horizon (`groundHorizonColour`): the haze's end is the
  meshes' reach, so the ground's end is never an edge.
- **Not yet**: the map's own end (the original's sea polygons end with the map's regions, past them the ground's band:
  as classic flat shows it), the shadows of models on the ground (M5 step 6).

## Drawing and capturing

`ModernRenderer::draw(snapshot, sinceStepUs, width, height)`: the viewport, the clear, the camera placed (nothing more
without tables, a view or a projection: `DrawReport::placed`), the backdrop, the sun, the depth's passes (the ground in each); what it did
in `report()` (the ground's: `GroundReport`, the chunks wanted, pending, built and drawn, the dots, the reach, the
counts made). `capture` builds the ground completely first, then draws into a target of its own (`render-gl.md`
"Drawing with the layer") and reads its RGBA pixels back, the bottom row first; the app writes them as a 24-bit BMP
(`app.md` "The flight's pictures"). The shaders are GLSL ES 1.00, high precision where the fragment shader has it.

## Tests

`tests/gl/ModernTests.cpp` in `reborn_gl_tests` (`render-gl.md` "Tests"): without a context the camera (the classic
projection at 640 x 480, the vertical angle kept at 16:9, the field of view's setting, positions far apart relative in
64 bits, the matrix against the projection, the near and far planes), the depth's passes at 24 and 16 bits and fewer
places than passes, and the bands' slices (the thin bands skipped, a level view); with the hidden window's context
the backdrop flat (each pixel its slice's colour and pattern) and smooth (the colours at their levels, the gradient
between, the horizon), the sun (its pixels at the hot spot, a gap, hidden by the flags, the clouds and behind the
camera) and the depth's passes reported. ctest's `modern-agree-<flight>` (`verification.md`) compares whole flights at
the original's reach (the user's settings with the distances at 1). The ground's triangles: `scene.md` "Tests".

## Traps

- `near` and `far` are macros of the Windows headers: no name of that spelling in a header a Windows file includes.
- The renderer holds the backdrop's corners and the tables (hundreds of KB): make it on the heap.
- The ground's scratch (a chunk's vertices and indices, about 15 MB) and the chunks' table are on the heap; a chunk
  that does not fit is drawn in part (`GroundCounts::full`): the room is the measured largest chunk's with margin.
- The sea level's ground has no depth: anything drawn after it in a pass must be above sea level or be depth tested
  against what was drawn with depth only.
- The pattern's rows go by the target's rows from its top (`gl_FragCoord` counts from the bottom): the fragment
  shader counts them from the target's height.
