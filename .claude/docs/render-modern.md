# The modern renderer

## Overview

`render/modern` draws a flight's picture from the frame snapshot with OpenGL (ES 2.0's features, `render-gl.md`) at
the window's own resolution: the picture F12 shows by default (`app.md` "The modern picture"). It reads only the
snapshot and the scene's overlay list; nothing it does reaches the simulation. State (M5 steps 4 and 9): the camera,
the sky's and the ground's bands as a backdrop in two looks, the sun's picture, the depth's passes (empty so far), the
2D overlay (the cockpit, the HUD, the status line) at the target's resolution. The ground's tiles and meshes, the
objects and models come with M5 steps 5 and 6 (`roadmap-plan.md`). Each step is measured against
classic flat by the share of the view's pixels whose colours agree (`verification.md` "The modern picture against
classic flat").

## Scope

Owns the modern picture: its camera, the backdrop, the sun, the depth's passes, the 2D overlay's drawing, its shaders
and the pictures it captures for the comparison. Not here: the view's camera, the palette, the bands' tables and their
colours, the overlay's list, its parts and the HUD's world-bound parts made again (`scene.md`, `models.md`), the
glyphs traced (`pictures.md` "The glyphs traced"), the GL layer (`render-gl.md`), the classic renderer the comparison is made with (`render-classic.md`),
the window's loop and the modern pictures' run (`app.md`), the RGB comparison (`frames.md` "frame-diff").

## Key Files

- `src/render/modern/ModernCamera.h`, `src/render/modern/ModernCamera.cpp` — the camera on a target: the original's
  projection, the field of view, positions relative to the camera, the matrix, the depth's passes.
- `src/render/modern/SkyBackdrop.h`, `src/render/modern/SkyBackdrop.cpp` — the elevation over the target, the bands'
  slices, the backdrop's triangles in both looks, the sun's place.
- `src/render/modern/ModernRenderer.h`, `src/render/modern/ModernRenderer.cpp` — the renderer: its programs, the
  tables and the sun's picture given, a picture drawn, a picture captured.
- `src/render/modern/OverlayLayout.h`, `src/render/modern/OverlayLayout.cpp` — the overlay's mapping onto a target,
  the HUD's anchor at the nose (portable, no GL).
- `src/render/modern/ModernOverlay.h`, `src/render/modern/ModernOverlay.cpp` — the 2D overlay drawn: the vectors, the
  glyphs' atlas, the cockpit's pictures kept and smoothed, the HUD's world-bound parts, the status line.
- `src/render/modern/CMakeLists.txt` — the library `reborn::render_modern` (`scene`, `render/gl`).
- `src/app/ModernPictures.h`, `src/app/ModernPictures.cpp` — the renderer set up from the settings and the game's
  `sun.img`; the modern pictures beside the classic frames (`app.md`).
- `tests/gl/ModernTests.cpp`, `tests/gl/ModernOverlayTests.cpp`, `tests/gl/GlTestContext.h` — its tests in
  `reborn_gl_tests`.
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
- **Outside the view's rectangle** (the cockpit's panel rows) the frame is black first, as classic's frame there;
  the cockpit's pictures cover it.
- **Lines and rectangles** as vectors: a line a quad around its ends' pixel centres, its length plus a pixel, its
  width (1, or the HUD's 2 and 3) a pixel across its run (rows when flatter than 45 degrees, columns when steeper,
  the rasteriser's), a pixel more round it; the fragment's cover the box filter's on each axis (analytic, no
  multisampling needed). A rectangle the box of its corners (columns both included, the last row not), solid. At 640 x
  480 a level line and a rectangle fill exactly classic's pixels.
- **Texts and symbols** as outlines: each glyph (a font's character, a HUD symbol) traced once (`scene`'s
  `GlyphTracer`), its triangles drawn into a 2048 x 2048 atlas at up to 8 texels per pixel with a pixel's border,
  then its mipmaps made; a glyph drawn as a quad of its cell, sampled trilinearly. A symbol's hot spot at its place;
  a text's characters at the font's width apart. The atlas starts again when full.
- **The cockpit's pictures** (`IMG`, their colours mapped in the cockpit's light): each drawn once into a kept target
  the size of its region on the window (the picture within its clip), through the frame's palette; enlarged, its
  edges smoothed by the shim's `smooth_pixels` shader (ported to GLSL ES 1.00: stairs of an edge made slopes, corners
  kept, neighbours of nearly the same colour blended), at 640 x 480 or `PictureScaling::Nearest` the nearest pixel;
  composited premultiplied. Up to 6 kept, by their bytes, light, place, clip, target size and palette; a picture the
  list gives twice at the same place (the original draws a chosen one again) drawn once.
- **The HUD**: anchored at the nose: its items (part `Hud` and the world-bound parts) moved so the HUD's centre pixel's
  centre lies where the subject's axis 0 is projected (`noseOnOverlay`, half a pixel higher as the backdrop draws its
  horizon; `hudShift`), so the pitch line at 0 lies on the drawn horizon at any aspect and field of view (the
  original's own is about 1.4 pixels off: at 640 x 480 the shift is that much). Its glass (the clip) stays. The
  world-bound parts (`scene`'s `drawHudWorld`: the waypoint circle, the heading tape, the aircraft symbol by bank, the
  pitch line) are made again each refresh from the attitude (`hudAttitude` of the latest step's inputs; M5 step 7's
  smoothing feeds it later) at sub-pixel places and drawn where the list began them; the list's own items of those
  parts left out; the numbers stay the step's.

## Drawing and capturing

`ModernRenderer::draw(snapshot, sinceStepUs, width, height)`: the viewport, the clear, the camera placed (only the
overlay without tables, a view or a projection: `DrawReport::placed`), the backdrop, the sun, the depth's passes, the
overlay; what it did in `report()` and `overlayReport()`. `capture` draws into a target of its own (`render-gl.md` "Drawing with the layer") and reads its RGBA
pixels back, the bottom row first; the app writes them as a 24-bit BMP (`app.md` "The flight's pictures"). The shaders
are GLSL ES 1.00, high precision where the fragment shader has it.

## Tests

`tests/gl/ModernTests.cpp` in `reborn_gl_tests` (`render-gl.md` "Tests"): without a context the camera (the classic
projection at 640 x 480, the vertical angle kept at 16:9, the field of view's setting, positions far apart relative in
64 bits, the matrix against the projection, the near and far planes), the depth's passes at 24 and 16 bits and fewer
places than passes, and the bands' slices (the thin bands skipped, a level view); with the hidden window's context
the backdrop flat (each pixel its slice's colour and pattern) and smooth (the colours at their levels, the gradient
between, the horizon), the sun (its pixels at the hot spot, a gap, hidden by the flags, the clouds and behind the
camera) and the depth's passes reported. `tests/gl/ModernOverlayTests.cpp`: the overlay's mapping (centred, the status
line across), the HUD's pitch line at 0 on the drawn horizon within a pixel at 640 x 480, 1920 x 1080 and 2560 x 1080
(computed: the cockpit's look pitch, the nose's place against the backdrop's elevation 0), and drawn with the context:
at 640 x 480 a rectangle and a level line on classic's pixels, outside the view black; a text's glyph traced once, the
status line's bar across 1920 x 1080. ctest's `modern-agree-<flight>` (`verification.md`) compares whole flights:
the world's share and the overlay's (`overlay`, `overlay-average`).

## Traps

- `near` and `far` are macros of the Windows headers: no name of that spelling in a header a Windows file includes.
- The renderer holds the backdrop's corners and the tables (hundreds of KB): make it on the heap. The overlay's tracer
  and pictures' buffers are its own heap blocks (megabytes).
- GLSL ES 1.00: `half` is reserved, a loop's index is an `int` with a constant bound (the shim's `for (next ...)` with
  a float made an `int` loop and a `break`).
- The overlay draws into the bound framebuffer: drawing a glyph into the atlas or a picture into its kept target binds
  their own; the one bound before (`GL_FRAMEBUFFER_BINDING`, a capture's target) and the viewport are put back.
- The pattern's rows go by the target's rows from its top (`gl_FragCoord` counts from the bottom): the fragment
  shader counts them from the target's height.
