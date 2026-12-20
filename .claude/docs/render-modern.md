# The modern renderer

## Overview

`render/modern` draws a flight's picture from the frame snapshot with OpenGL (ES 2.0's features, `render-gl.md`) at
the window's own resolution: the picture F12 shows by default (`app.md` "The modern picture"). It reads only the
snapshot; nothing it does reaches the simulation. State (M5 step 4): the camera, the sky's and the ground's bands as a
backdrop in two looks, the sun's picture, the depth's passes (empty so far). The ground's tiles and meshes, the objects
and models, the overlay and the cockpit come with M5 steps 5 to 9 (`roadmap-plan.md`). Each step is measured against
classic flat by the share of the view's pixels whose colours agree (`verification.md` "The modern picture against
classic flat").

## Scope

Owns the modern picture: its camera, the backdrop, the sun, the depth's passes, its shaders and the pictures it
captures for the comparison. Not here: the view's camera, the palette, the bands' tables and their colours (`scene.md`,
`models.md`), the GL layer (`render-gl.md`), the classic renderer the comparison is made with (`render-classic.md`),
the window's loop and the modern pictures' run (`app.md`), the RGB comparison (`frames.md` "frame-diff").

## Key Files

- `src/render/modern/ModernCamera.h`, `src/render/modern/ModernCamera.cpp` — the camera on a target: the original's
  projection, the field of view, positions relative to the camera, the matrix, the depth's passes.
- `src/render/modern/SkyBackdrop.h`, `src/render/modern/SkyBackdrop.cpp` — the elevation over the target, the bands'
  slices, the backdrop's triangles in both looks, the sun's place.
- `src/render/modern/ModernRenderer.h`, `src/render/modern/ModernRenderer.cpp` — the renderer: its programs, the
  tables and the sun's picture given, a picture drawn, a picture captured.
- `src/render/modern/CMakeLists.txt` — the library `reborn::render_modern` (`scene`, `render/gl`).
- `src/app/ModernPictures.h`, `src/app/ModernPictures.cpp` — the renderer set up from the settings and the game's
  `sun.img`; the modern pictures beside the classic frames (`app.md`).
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
  target has 16. Nothing is drawn in them yet (the ground and the objects, M5 steps 5 and 6).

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

## Drawing and capturing

`ModernRenderer::draw(snapshot, sinceStepUs, width, height)`: the viewport, the clear, the camera placed (nothing more
without tables, a view or a projection: `DrawReport::placed`), the backdrop, the sun, the depth's passes; what it did
in `report()`. `capture` draws into a target of its own (`render-gl.md` "Drawing with the layer") and reads its RGBA
pixels back, the bottom row first; the app writes them as a 24-bit BMP (`app.md` "The flight's pictures"). The shaders
are GLSL ES 1.00, high precision where the fragment shader has it.

## Tests

`tests/gl/ModernTests.cpp` in `reborn_gl_tests` (`render-gl.md` "Tests"): without a context the camera (the classic
projection at 640 x 480, the vertical angle kept at 16:9, the field of view's setting, positions far apart relative in
64 bits, the matrix against the projection, the near and far planes), the depth's passes at 24 and 16 bits and fewer
places than passes, and the bands' slices (the thin bands skipped, a level view); with the hidden window's context
the backdrop flat (each pixel its slice's colour and pattern) and smooth (the colours at their levels, the gradient
between, the horizon), the sun (its pixels at the hot spot, a gap, hidden by the flags, the clouds and behind the
camera) and the depth's passes reported. ctest's `modern-agree-<flight>` (`verification.md`) compares whole flights.

## Traps

- `near` and `far` are macros of the Windows headers: no name of that spelling in a header a Windows file includes.
- The renderer holds the backdrop's corners and the tables (hundreds of KB): make it on the heap.
- The pattern's rows go by the target's rows from its top (`gl_FragCoord` counts from the bottom): the fragment
  shader counts them from the target's height.
