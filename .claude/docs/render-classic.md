# render/classic

## Overview

The classic renderer (`architecture.md` "The renderer and OpenGL"): the original's picture made as the original makes
it. Its parts: the software rasteriser, its 8-bit target and every routine its software driver draws with; the 3D
pipeline, the camera, the transforms of points into 16-bit camera space, the vertex functions, the clipper and the
projection, the draw pool and the draw list with their limits and the original's sort; and beside them the frame
presenter, which shows an 8-bit picture through its palette in GL. State (M4 steps 3 and 6): the rasteriser draws the
same pixels as the original's own routines (**verified** 2026-12-19 over about 17 million random calls) and the
pipeline computes the same as the original's routines bit for bit through `core`'s x86 layer (**verified** 2026-12-20
over tens of millions of inputs), "Tests"; and the primitives the original drew in every reference frame, drawn
again by this rasteriser, give the original's 3D world and its final picture pixel for pixel (**verified** 2026-12-20,
384 frames, `frame-replay-*`: `frames.md` "frame-replay"). The world's sky, sun and ground make their draw items as the
original's do (M4 step 7), and the objects too, the object list's and the cells' (M4 step 8: their models, glyphs and
pixels, the models' levels of detail, faces, shading, shadows and parts): in every reference frame of the six flights,
both views, the world's primitives are the original's in their order and its 3D world is the original's pixel for
pixel (**verified** 2026-12-20, "Tests"). The scene's 2D overlay is drawn by it item by item (M4 step 9; "The 2D
overlay"). The trails (M6a step 9, "The trails"; `AIR6_ROUTE`'s outside frames with the T key's smoke the original's
pixel for pixel, **verified** 2026-12-22), the AI aircraft's and the ground units' state words and the flight's own
cells (the mission's ground objects) are drawn as the original draws them. The radar screen's frame and map are drawn item by item as the original draws them, and what its camera draws of the world by the original's rules (M6e step 6, 2026-12-23 and 24; `scene.md` "The radar screen"). The cloud layer is drawn ("The cloud layer").
Classic smooth's primitives are built (M6f
step 5, 2026-12-23): the scene's choices under the original's OpenGL driver and the driver's look of each call
("Classic smooth: the original's OpenGL driver"); its picture is drawn through the GL layer and shown by F12 (M6f step
7, 2026-12-23: "Classic smooth: the picture drawn").

## Scope

Owns: `src/render/classic/`: the rasteriser (its target, drawing state and routines, what it does where the original
fails), the camera, the transforms, the clipper, the draw list, the world's drawing (the sky, the sun, the tiles' tree
and its items, the ground's dots, the objects and their models: their poses composed in 16 bits, the shades' frame
indices), the primitives recorded as the frames name them, and the frame presenter. Does not own: the map's files and
their records (`map.md`), the picture's tables read from `FSIM.LBB` (`models.md`), the picture's data both renderers
read (`scene.md` "The picture's shared data": the objects' models, the map's blocks kept, the scene's slots, a colour
word's resolution and shade, a part's commands decoded, the bands and the styles), the pose math
under the pipeline (`core.md` "The pose math", the camera's inverse included), the GL layer under the presenter
(`render-gl.md`), the palette and what a frame index shows, the pictures' and fonts' formats (`pictures.md`), the
window (`platform.md`), the views that place the camera and the time of day that gives it the sun (`architecture.md`,
`models.md`), what the 2D overlay draws and in which order (`scene.md` "The 2D overlay"), the frames' files and their
comparison (`frames.md`).

## Key Files

- `src/render/classic/Rasteriser.h` — the target, the drawing state, the primitives, the anomalies.
- `src/render/classic/Rasteriser.cpp` — the state, the pixels, the lines, the clip rectangle.
- `src/render/classic/RasteriserFill.cpp` — the polygon: its edges, rows and spans in the six fill modes.
- `src/render/classic/RasteriserBlit.cpp` — the symbols, the text, the pictures.
- `src/render/classic/RasteriserMath.h` — the 16-bit register arithmetic through `core`'s x86 layer.
- `src/render/classic/Camera.h`, `src/render/classic/Camera.cpp` — `Camera`, `Transform`, `ScreenView`,
  `ViewCorners`, the vertex functions (`cornersThrough`, `pointsThrough`) and `sphereInView`.
- `src/render/classic/Clipper.h`, `src/render/classic/Clipper.cpp` — `clipAndProject`, `clipIndexed`, the corners'
  outcodes, `ClipResult`.
- `src/render/classic/DrawList.h`, `src/render/classic/DrawList.cpp` — `DrawPool`, `DrawList`, `sortDrawList`, the
  draw items' kinds and sizes.
- `src/render/classic/WorldDraw.h`, `src/render/classic/WorldDraw.cpp` — `WorldDraw` (the world's scene: the sky, the
  sun, the tiles' tree and items, the ground's dots, drawn), `terrainOutcode`, the anomalies.
- `src/render/classic/WorldObjects.cpp` — the objects: the object list's and the cells' items (the map's or the
  flight's), a model's item drawn (its model, its parts' poses from scene's decoded commands, the shading of its
  colours).
- `src/render/classic/WorldTrails.cpp` — a trail drawn ("The trails").
- `src/render/classic/WorldSmoke.cpp` — a smoke plume and its puffs drawn ("The smoke plume").
- `src/render/classic/Primitives.h`, `src/render/classic/Primitives.cpp` — `Painter` (the rasteriser's calls handed to
  a `PrimitiveSink` with their state, by its `PaintDriver`: software, smooth, the smooth driver's software fallback),
  the frames' kinds and records (classic flat's and the smooth driver's), an overlay item as its primitive,
  `smoothLook` (how the original's OpenGL driver draws a call).
- `src/render/classic/OverlayDraw.h`, `src/render/classic/OverlayDraw.cpp` — the scene's 2D overlay drawn.
- `src/render/classic/FlightPictures.h`, `src/render/classic/FlightPictures.cpp` — a flight's pictures drawn and
  written as frames with their digests, timed ("A flight's pictures").
- `src/render/classic/SpanCopy.h`, `src/render/classic/SpanCopy.cpp` — a picture copied into the target through a
  list of spans, as the original's mirrors are ("The mirrors").
- `src/render/classic/FramePresenter.h`, `src/render/classic/FramePresenter.cpp` — an 8-bit picture drawn through its
  palette, into the window or read back.
- `src/render/classic/PicturePlace.h`, `src/render/classic/PicturePlace.cpp` — where a classic picture lies in the
  window (`picturePlace`, by its `PictureFit`) and the sharp scaling's factor (`sharpFactor`), portable.
- `src/render/classic/PictureScaler.h`, `src/render/classic/PictureScaler.cpp` — the sharp scaling's two passes through
  GL ("The frame presenter"), the frame presenter's and the smooth renderer's (with the app).
- `src/render/classic/SmoothPicture.h`, `src/render/classic/SmoothPicture.cpp` — classic smooth's picture as GL draws
  it, portable: the smooth driver's calls of a picture made into vertices and draws (`SmoothPicture`), the state that
  outlives a picture (`SmoothDriver`), the original's projection (`smoothWindowX`, `smoothWindowY`), the entries past
  the palette (`smoothEntry`), a stipple's texels.
- `src/render/classic/ConvexTiles.h`, `src/render/classic/ConvexTiles.cpp` — the map's polygons cut into convex
  pieces as the original reads a tile under its OpenGL driver (`ConvexCut`), the tiles made of them and kept
  (`ConvexTiles`), portable.
- `src/render/classic/SmoothRenderer.h`, `src/render/classic/SmoothRenderer.cpp` — classic smooth's picture drawn
  through the GL layer into the original's 640 x 480 window, shown scaled into the window or read back (with the app).
- `src/render/classic/SmallOverlay.h`, `src/render/classic/SmallOverlay.cpp` — the 2D overlay drawn into a picture of
  480 x 360 ("The small picture"): the places, the small copies of the cockpit's pictures and the glyphs, the letters.
- `src/render/classic/ScreenPicture.h`, `src/render/classic/ScreenPicture.cpp` — that picture put on a small screen
  without a graphics chip.
- `src/render/classic/CMakeLists.txt` — the target: portable, the presenter and the smooth renderer only with the app
  (`build.md`).
- `tests/unit/render/` — the rasteriser's primitives on small frames, the pipeline on values worked out by hand, the
  world's and the objects' drawing on tables and models written by the tests; every platform.
- `src/render/classic/Shading.h`, `src/render/classic/Shading.cpp` — a ramp's shade, a colour word flat and lit as frame
  indices (the ramp and brightness from `scene`'s `ModelColours`).
- `tests/unit/fsimcode/RasteriserOriginalTests.cpp`, `tests/unit/fsimcode/PipelineOriginalTests.cpp`,
  `tests/unit/fsimcode/ShadingOriginalTests.cpp`, `tests/unit/fsimcode/SmoothOriginalTests.cpp` — against the
  original's own routines (Windows x86, with the game).
- `tests/gl/PictureScaleTests.cpp` — both classic pictures scaled into a window ("Tests").
- `tests/unit/render/ConvexTilesTests.cpp`, `tests/unit/fsimcode/ConvexOriginalTests.cpp` — the convex cut, the
  latter against the original's routine (Windows x86, with the game).
- `tests/unit/render/SmoothPictureTests.cpp`, `tests/gl/SmoothTests.cpp`, `tests/tools/SmoothPictures.cmake`,
  `tests/smooth/` — classic smooth's picture: its vertices, drawn and read back, a reference flight's pictures ("Tests").
- `tests/frames/`, `tests/tools/FrameFlight.cmake` — the pictures' ratchet of each reference flight (`verification.md`
  "M2's four", its item "The pictures' ratchet").

## The rasteriser

`render::classic::Rasteriser`: the original's software driver as one object. The world's and the overlay's drawing
set its state and call its primitives in the original's order; it draws into a target it does not own. The facts below
are the original's behaviour, **verified** 2026-12-19 by the comparison with its routines ("Tests") unless marked.

### The target and the drawing state

The original's state is a set of globals; here the members of the object, set by the caller:

| State | What it is |
|---|---|
| the target | where the bytes go, the row's stride; the original's frame is 640 x 480 frame indices from the top, its address divisible by 4 |
| the view centre | x and y (16 bits) added to every coordinate but the unclipped line's |
| the clip rectangle | x1, y1, x2, y2 in the target's pixels, both corners inside, signed 16 bits |
| the colours | two frame indices (the engine's colour + its base, `pictures.md`); the second is the patterns' clear bits and recolour's source |
| the fill mode | a word; its low 3 bits choose the fill (6 and 7 fill solid); a polygon that chooses its routines anew writes it back as `(mode & 7) \| 0x200` |
| the pattern | 8 bytes, a row each, bit 0 the leftmost column; read anew at each polygon |
| the bitmap mode | bits 2 and 3: a symbol's set bits set, xor, or or and the colour into the pixel; the game only sets (**read**) |
| the font | a converted font (`pictures.md` "The fonts") |

**Addresses**: the target's start plus `row * stride + column`, the row and the stride always unsigned, the column
signed or unsigned as each routine takes it (below). A clip rectangle left of the target's start (negative x) makes the
routines that take x unsigned write 65,536 bytes on.

### The primitives

The software driver's slots (`architecture.md` "The renderer and OpenGL"; the slot numbers are the original's table of
24) and the routines behind them:

| Primitive | Slot | What it draws |
|---|---|---|
| `pixel` | 16 (and the markers) | one pixel of a colour given, inside the clip rectangle; x and y unsigned |
| `readPixel` | | the pixel's index inside the clip rectangle, else the register as it is: x's high half and the target's x |
| `line` | 7 | a line in the target's pixels, neither clipped nor moved by the view centre, both ends drawn |
| `lineClipped` | 1 | a line clipped to the clip rectangle (Cohen-Sutherland in 16 bits, the outside end moved by `(side - b) * (a' - b') / (a - b)` with a 16-bit `idiv`), then drawn as `line` |
| `polyline` | 2 | count - 1 clipped lines, and the last point back to the first when closed |
| `thickLine` | 6 | a clipped line; with width 2 a second one a pixel down (a pixel right when \|dy\| >= \|dx\|), with 3 and up a third a pixel up (left) |
| `polygon` | 15, 11 | a filled polygon (slot 11, the smooth polygon, ignores its colours in software) |
| `rectangle` | | the polygon of its four corners: a rectangle of one row has no edge and draws nothing |
| `points` | 3 | the symbol at each point |
| `markers` | 8 | a pixel of a colour at each point |
| `symbol` | 12 | a one-colour symbol at its hot spot |
| `text`, `textBox` | 18 | characters of the font; the box's length 0 or less: up to the text's 0 |
| `picture` | 20 | an `I` picture of form 0, 1 or 2 at its hot spot (`pictures.md`) |
| `narrowClipRect` | 13 | the clip rectangle narrowed to a box + the view centre, never widened; true when not empty |

The slots of recording and replaying the cockpit's static part, the fonts' loading and the frame's clearing copy whole
frames; they are not here.

### Lines

A row (y1 = y2) is one run from the smaller x, its length in 16 bits. Otherwise from the upper end down: with |dx| =
dy a pixel a row (diagonal or vertical); steeper, a row each pixel and a column whenever the error (starting at dy / 2,
less |dx| each row) falls below 0, then + dy; flatter, the same with x and y swapped. Both ends are drawn. The row and
the stride are unsigned, x signed.

### The polygon

1. **Edges**: each pair of corners (the last with the first first) whose rows differ, from its upper corner, unless it
   ends above the clip rectangle or starts below it. Corners and the view centre are added in 16 bits. |dx| >= dy: a
   whole step of `(|dx| + 1) / dy - 1` columns a row (16-bit `idiv`), |dx| less `whole * dy`. An edge starting above
   the clip rectangle is moved down to it: its x moves `whole * rows` and `|dx| * rows / dy` more, and **one more with
   the error set to dy only when that division leaves no remainder** (the original's slip: an edge then lies a pixel
   beyond its line, and a span a pixel outside the clip rectangle or the target). A count of 1 or less draws nothing;
   only the count's low 16 bits count.
2. **The bounds**: the corners' smallest and largest x and y; a polygon wholly outside the clip rectangle draws
   nothing; its rows are cut to the clip rectangle's; a side the bounds cross marks the spans to be cut there, so a
   polygon whose bounds only touch a side is not cut on it.
3. **The rows**: the edges sorted by their top row, then x (equal ones in their order); the edges starting on the first
   row are active; rows are drawn until the first active edge ends or the next starts (that row included), then the
   ended ones leave, the starting ones join, and so on to the last row. A row: the active edges in pairs by x, each
   pair a span from the first's x to the second's (with an odd count the last is left out); after the row every active
   edge steps (x + the whole step, the error - |dx|, while below 0 a column more and + dy) and the active edges are
   sorted by x again. Fewer than two active edges after a step end the polygon.
4. **The spans** by the fill mode; the row's number is the target's row:

| Mode | A pixel of the span |
|---|---|
| 0 solid (6, 7) | the colour |
| 1 pattern 4 x 4 | bit `address & 3` of the pattern's byte `row & 3` (its low 4 bits): set the colour, clear the second colour |
| 2 the same, clear transparent | set the colour, clear kept |
| 3 recolour | the second colour becomes the colour, any other kept |
| 4 pattern 8 x 8 | bit `x & 7` of byte `row & 7`, the two colours |
| 5 the same, clear transparent | set the colour, clear kept |

The 4 x 4 patterns follow the address (the target starts on 4 bytes, so with a stride divisible by 4 the column), the
8 x 8 ones x. Above 8 pixels the 8 x 8 span stores by the address's alignment and reads 2 or 4 colours at once, so a
read starting late in a row of the table runs on into the next row's colours; in row 7 into the bytes after the table,
the masks of the last transparent 8 x 8 pattern drawn (kept as the original keeps them, from 0 at the start).

The loops are written for a phone's processor (a 32-bit ARM11; the pixels are the same, checked against the original's
routines as before): a span's range against the target is checked once, not at each pixel; the 4 x 4 patterns fill
four pixels at once as a word from the first address on four bytes; solid spans, pictures without see-through pixels
and whole frames go through `core`'s `setBytes` and `copyBytes` (`core.md` "Bytes"). Where a span does not lie whole
inside the target, the slow way pixel by pixel stays.

### Symbols and text

A symbol is a head of 5 words (the width, the height with bit 15 set once prepared, the hot spot's x and y, the bytes
of a row) and its rows. On its first drawing its bytes are reversed in place (so bit 0 is the leftmost pixel) and bit 15
set, as the original prepares it. The blit: the rows above the clip rectangle skipped (a 16-bit product of rows and
bytes per row), the whole bytes left of it skipped and the rest masked out of the first double word, the last double
word masked at the clip rectangle's right; each row read as double words, each set bit plotted in the bitmap mode. A row
within one double word is read as one, the bits past the width masked. With more double words to a row, the bytes per
row are lowered by those read and stay lowered: within a text every next glyph wider than 32 pixels steps its rows by
less (a slip no font of the game shows: theirs are 8 and 6 wide).

A text: the font's glyphs of `(width + 7) / 8` bytes a row, side by side from (x, y); the rows above the clip
rectangle skipped; the whole characters left of it skipped by a 32-bit division of the clip rectangle's left side
(taken unsigned) less x by the width; the count lowered by the overhang right of it / 8 whatever the width; at least one
character drawn. Glyphs past the right side are not drawn.

### Pictures

An `I` picture of form 0, 1 or 2 (`pictures.md`): forms 1 and 2 at their hot spot, 256 colours or more draw nothing.
Rows and columns cut at the clip rectangle; x and y unsigned. Forms 0 and 1 copy whole rows (at least one, even of a
picture 0 rows high); form 2 skips the columns left of the clip rectangle through the runs, cuts a run at the right
side and ends the row at a gap reaching it.

### Where the original fails

Where the original's routines would fault, run away or write outside their frame, this rasteriser does what the
original does inside the frame and drops the rest; each case is counted (`Anomaly`) and the first of each kind logged.
Deliberate deviations, none of which a picture of the game shows (decided 2026-12-19,
`decisions.md`):

| The original | Here |
|---|---|
| writes past its frame (a clip rectangle beyond the target, the polygon's slip, an x taken unsigned) | the bytes inside the target written as the original writes them, the others dropped |
| a 16-bit division faults (an edge whose rows wrap, a clip with wrapped differences) | the polygon or the line dropped |
| loops 2^32 times: a span of 0 or fewer pixels, a row of a line whose length wraps, a polygon's edge list without edges | the polygon or the line stopped there |
| a line's clip that never ends (ends past ±32,767 with the centre) | given up after `kMaxClipRounds` rounds |
| keeps a polygon's edges on its stack without a bound | at most `kMaxCorners` corners |
| reads past a symbol, a font, a picture or a text (a clip rectangle inverted across x makes a row of 65,535 pixels) | the bytes past those given read as 0 |

## The 2D overlay

`drawOverlay` draws the scene's overlay list (`scene.md` "The 2D overlay") after the 3D world, each item with the
drawing state it keeps: the view centre, the clip rectangle and the colour, then by its kind a clipped line; a polygon
with its second colour, fill mode and pattern; a symbol or a text with its bitmap mode (a text with its font, by the
text box's routine); a picture. The same calls as the original's driver makes, so the pixels are the original's
(**verified** 2026-12-20, `scene.md` "Tests"). The wingmen's radio's boxes too (**verified** 2026-12-23 by
`S_LEAD_LIVE-outside`'s frames, `verification.md` "M6b's references").

## A flight's pictures

`FlightPictures` (`FlightPictures.h`), a `sim::PictureListener`, is the same in every program that draws a flight
(`reborn`'s window and `--pictures`, `app.md` "The flight's pictures"; `reborn-headless --pictures`; the Symbian
headless program, `build.md` "Building for Symbian"): the scene told of each picture, the 2D overlay made at each, and
at each picture a frames' manifest names (or every picture, in a window while classic flat is shown:
`drawEveryPicture`) the world drawn (the objects from the snapshot, the cells' objects by `su27.ini`'s object detail,
else FSIM.LBB's) and the overlay over it, one rasteriser for both (the overlay goes on from the state the world left).
The scene and the overlay's list are made at every picture, drawn or not (the overlay's list then from an empty
start). The 3D world's rectangle is not cleared before it, as the original does not: where its world draws nothing (part
of the view's top row at some angles) the picture before stays, so before a picture that is written the 16 steps
before it are drawn too (`kLead`; **verified** 2026-12-22 by `PINPOINT`'s step 1,440). Below the rectangle it is
cleared. The manifest's words `random`, `refreshed` and `craters` (`frames.md` "The manifest") give a picture what the
original had there; `findRandom` looks for the first and the last of them against recorded frames. `drawLatest` draws the latest picture late when it was not drawn (classic flat shown again by F12 between two
frames): the world from the latest snapshot, the overlay's list as that picture made it (from the empty start, so
its items that inherit what the world leaves may differ from the original's for that one picture; the next frame's
is the original's again). `writeLatestFrame` writes the latest picture (drawn late as `drawLatest` when it was not)
as a whole frame into a sink, as the manifest's frames are written (the report key's frame, `app.md` "The report
key"); it fails with its reason (no picture yet, more primitives than kept) without failing the pictures. The window's loop reads the latest snapshot (`snapshot`) and the tables the world draws
with (`tables`) and the sun's picture it read (`sunPicture`) for the modern renderer (`app.md` "A flight in the
window"). Portable: every
object, buffer, map block and model it keeps comes from the flight's host's memory once (none per picture; about
10 MB with the models' 4 MB arena), its messages go to the host's log, and its frames to a `PictureFiles` the program
gives (a whole file by its name).

- **The map's and the clock's kept picture** (`scene.md` "The map and the clock"; **verified** 2026-12-22 by their
  reference frames): the clock's is made when it is entered, a cleared frame with the clock's face stamped at
  `(269, 204)` (the face's index `0xFF` see-through); the map's whenever its world is drawn (`Views::worldDrawn`), the
  world then the face stamped at `(534, 408)`. While the view keeps it, a picture copies it whole into the frame
  instead of drawing a world (`drawPicture`) and the overlay goes over it. The copy and the stamp are recorded as the
  primitives `Restore` (the kept picture's hash) and, for the map, `Stamp` (the face's place) ("The primitives recorded").
  `background()` and `backgroundVersion()` give it to the modern renderer, `setMapPointer` the map's cursor and click
  to the views (`app.md` "A flight in the window").
- **A frame** is written at the picture's end (`frames.md`): the final picture and its palette, the inputs, the 3D
  world's picture, the primitives of the world then of the overlay. The primitives are kept as they are handed over
  (their corners and texts copied; at most `kMaxPrimitives`, `kMaxCorners`, `kMaxTextBytes` a picture, past them the
  frame is not written: an error) and laid out as records only when the frame is written. A program that writes no
  frames asks for none of it (`keepForFrames(false)`, the Symbian player): the primitives' hashes and copies and the
  copy of the world's picture are left out, unless a manifest wants that picture; a late `drawLatest` or a frame of
  such a picture draws it again.
- **At the end** `manifest.txt` (a line per frame) and `digests.txt`: each frame's SHA-256 as `sha256sum` writes it,
  so two builds' frames are compared by their lists (`tools/compare-pictures.sh`, `verification.md` "Determinism
  across builds"), also where the frames stay on a phone.
- **Timed** (`timePictures`, with `--time`) by the host's counter, for the pictures written: the world (its list made,
  sorted and drawn, the primitives handed over) and the overlay (its list made and drawn); logged at the end as
  "Pictures timed: <n>, the world the slowest <ms> ms (step <s>), on average <ms> ms; the overlay ...". The steps'
  own times leave the pictures out (`sim.md`).

## The frame presenter

`render::classic::FramePresenter` shows an 8-bit picture as the classic modes show their frame (`architecture.md`
"The renderer and OpenGL"): the frame indices in a one-channel texture, the 256 colours of the frame's palette in a
256 x 1 RGBA texture, both sampled nearest; the fragment shader takes the index (`r * 255`) and reads the palette at
`(index + 0.5) / 256`, exact in `mediump` (the step between two indices is far above its precision). Rows are
uploaded with an unpack alignment of 1, so any width works (textures of any size are allowed in ES 2.0 when they
clamp and have no mipmaps, as these). Built only with the app (it needs `render_gl`).

- `draw` clears the window's area and draws the picture at `picturePlace`'s place, centred, its 4:3 shape kept (the app
  maps the map's mouse with the same place). Its size by the `PictureFit` (the setting `classic-size`, `app.md` "The
  settings"):
  - `Fill` (`height`, a flight's default): as large as fits, the area's whole height, or its whole width when it is
    narrower than 4:3. The original's 640 x 480 filled the monitor.
  - `Whole` (`whole`; the data viewer's always): by the largest whole factor that fits, every pixel of the picture as
    many of the window as the next, the bars all round; an area smaller than the picture: as large as fits, nearest.
- **The sharp scaling** (`PictureScaler`, classic flat's and classic smooth's): a place that is no whole multiple of
  the picture (1440 x 1080: 2.25 times) is drawn in two passes. The picture first goes with the nearest pixel into a
  texture of its smallest whole multiple not smaller than the place (`sharpFactor`: 3 at 1080 rows, 1,920 x 1,440; 2 at
  720; 5 at 2160, 3,200 x 2,400), then a linear filter takes that down to the place, by less than two times, so it
  reads every texel. A pixel of the picture keeps its exact colour in its middle and is blended only in the window's
  pixel its edge falls in; the columns' and the rows' widths are 2.17 to 2.33 of the window's pixels at 1080 (by the
  nearest pixel alone 2 or 3: some a whole pixel wider, which crawls over the instruments and the texts). A place that is a whole
  multiple (480, 960, 1440 rows) takes no second pass: `Whole`'s picture, pixel for pixel. An area smaller than the
  picture: the linear filter alone (factor 1); below half its size it leaves rows out. Where the driver's largest texture
  (`GL_MAX_TEXTURE_SIZE`; ES 2.0 promises only 64) does not hold the multiple, the largest that fits is taken, the
  edges a little softer; where it cannot draw into the texture, the nearest pixel alone.
- **Why two passes** and not one with a shader that reads linearly only at the edges: classic flat's texture holds
  indices, which no filter can mix, so one pass would look four texels and their colours up at every pixel of the window and
  needs the place in the picture to a small part of a texel, more than `mediump` has on a phone; the two passes leave the
  arithmetic to the texture unit, and both classic pictures share them. The cost: a texture of the multiple's size
  (7 to 31 MB) and its fill at each refresh.
- `capture` draws the picture at its own size into a texture of a framebuffer of its own and reads it back
  (`glReadPixels`, RGBA, the bottom row first); false when the framebuffer is not complete or GL reports an error.
  The data viewer writes it as its capture (`app.md` "The capture"); `ctest` compares it pixel for pixel with the
  converted picture, which checks the shader's lookup too.
- A flight in the window gives it each frame's picture and palette and draws it at every refresh of the display
  (`app.md` "A flight in the window"); `app-window-capture` compares its capture with the 8-bit picture it was given.

## The small picture

Classic flat drawn at 480 x 360 at once, three quarters of the original's size, for a screen of 360 rows: the Symbian
player's (`player.md`) and the headless programs' with `--small-pictures` (`app.md`), nobody else's. `FlightPictures` makes it when
it is given `PictureSize::Small`; the scene, its list of items and the simulation do not know of it (the same trace,
`PlayerFlightGameTests.cpp`), and every other picture stays the original's size, to the pixel.

- **The places** (`smallPlace`): the original's columns and rows 0, 1, 2, 3 at 0, 1, 1, 2, then three more every four;
  the frame's edges at the small frame's, places left of it by the same rule. A view's rectangle, a clip rectangle, the
  ends of a line and a polygon's corners go by it, the lines one pixel wide.
- **The world** takes any size: the views give the pipeline their rectangle at its small place (`placeView`), the
  corners, the scales and so the sight as they are. What is thin or far is drawn by the small size's own rounding.
- **The cockpit's pictures** (`shrinkPicture`) have a small copy each, made once when they are read. A small pixel
  covers parts of 2 x 2 of the original's: less than half of it drawn, a gap; else the picture's own colour nearest to
  the mean of what is drawn. The copy names the same colours as its original, so the cockpit's light maps it in the
  same way (`pictures.md`, `takeLight` before each overlay). **The kept colours** are not mixed: the light and the lamps
  (a polygon that recolours one index into another) look for exactly their indices, so a small pixel is one of them or
  none. The figures and the marks take it from 6 of its 16 parts on, so that no stroke of them is lost, the lamps' faces
  from 10, so that the letters on them stay, the dials' ground from half. The sun's and the faces' stamp likewise, all
  mixed.
- **The glyphs and symbols** (`shrinkSymbol`) are made small at their first use and kept by their bytes' place. A small
  pixel is set when half of what it covers is; a point or a stroke that would leave nothing sets its small place.
- **The letters** are not made smaller: the game's own small font `font6x8.fnt` (in `FS.LBB`; the original never loads
  it) stands in the cells of all three fonts. From the code `0x80` on, where that font has other letters than the
  game's texts use, the glyphs of `font8x8.fnt` and `font8x16.fnt` made smaller as symbols are.
- **The mirrors**: each mirror's own picture and its spans at the small places (`smallSpans`), a span for each small row.
- **Not there**: classic smooth, and a written frame's world and primitives (`frames.md`).

`ScreenPicture.h` (`showOnScreen`, portable) puts the small picture through the palette into 32-bit words
(`0x00RRGGBB`) of a target of the screen's size, in the middle, the rest black; optionally turned a quarter clockwise or
anticlockwise (a screen in portrait). A screen smaller than the picture as turned is refused. Only where the graphics
chip does not show the picture: with it the palette, the place and the turn are the chip's.

## Units and spaces

All **read** from the original's code, **verified** by the comparisons below.

- The world is in units of 1/32 m; a model's or a tile's vertices in units of `2^shift` world units (a model mostly 0,
  the terrain's levels 7, 5, 3 and 1).
- **Camera space** is 16-bit: x right, y up, z ahead, scaled by the camera's scale so that the view is the pyramid x =
  +-z, y = +-z. A transform's camera space is in units of `2^unit` (its shift, more when its position needs more than
  14 bits), so its unit cancels in the projection (x and y are divided by z).
- A pose's axes are the columns of the matrix the vertices go through (`core.md` "The pose math"): x = axis 0's x *
  v.x + axis 1's x * v.y + axis 2's x * v.z.

## The camera

`Camera` (the original's 0x105-byte record, **read**): the view on the screen, the flags, the distances' shift (5), the
scale, the half sizes, the current transform, its own transform, its pose in the world, the shadows' pose, the view's
corners at a distance, the sun's light, the ambient and the sun's direction (in the world and in camera space). The
draw chain and the draw list are not in it: the scene gives the chain, `DrawList` keeps the list.

| Routine | What it does |
|---|---|
| construct | the view the whole target (the software target's size), no own transform linked, distances `>> 5`, then init |
| init | the corners at distance 0x4000 from the view and the screen's aspect: the height made `height * aspectX / aspectY`, each side `(side << 14) / the larger`; the poses the identity; then prepare |
| prepare | the view's centre from the corners (`left + width * cornerLeft / (cornerLeft - cornerRight)`, a span of 0 taken as 1; the same down), the half sizes `size / 2 + 1`, the scale: 0x4000 on the narrower side, `(narrower << 14) / wider` on the wider, z `(narrower << 14) / distance`; its own pose the pose's full inverse (`core.md`, with its slip: the position 0x4000 times too large), and its own transform current |
| setCorners | the corners and the distance (one of 0 or less is -1), then prepare |
| setViewRect | the view's rectangle (left, top, width, height; right and bottom one less than the sums), then prepare |
| setPose | the position and the axes given from the last to the first; its own pose the rigid inverse (`invertRigid`) |
| lookAlong | the axes `core`'s `lookAlong` (axis 2 the direction, flag 1: normalised; axis 1 the up made square to it and normalised, flag 2, else kept; axis 0 their cross product), the position; its own pose the rigid inverse |
| distanceTo | the approximate length (`approxLength3`) from its position, `>> distanceShift`, at most 0x7FFF |
| sphereVisible | a sphere in camera space: -1 when its centre plus radius is not ahead or it lies beyond the view widened by 1.5 radii (the sides from `scale.z * z / scale.x or y`), else 0 when it lies farther than 1.25 radii + 1, else 0x1F |
| sphereInView | a sphere of the current transform's frame: its radius shortened by the transform's extra shift, its centre through the scaled pose (16 bits), -1 beyond the view widened by a radius, else 0 or 0x1F by the scaled radius (1.25 of it + 1). The free function `sphereInView`, the object list's test, widens the view by 3 radii |
| beginScene | the start of `DrawScene`: the sun's direction into camera space, with flag 1 the shadows' pose (its own pose times the camera's pose sheared along the sun onto y = 0: axis 1 `(-sun.x / sun.y, 0, -sun.z / sun.y)` with y at least 0x251E), the root transform (its own pose at shift 0) linked |

**The original's slips, kept**: prepare divides by 0 when the four corners are 0 (or the corners give a width of 0 with
any height); setCorners with a distance of 0 or less makes the distance -1 and the scale's z negative; prepare's inverse
of a pose whose determinant is 0 divides by 0; prepare makes its own position 0x4000 times too large, which the views'
setPose or lookAlong put right (**read**: they place the camera after its view and corners). A division that faults
returns its fault and leaves what the original had written by then.

## The transforms

`Transform` (the original's 0x79-byte record, **read**): the model's pose in camera space, projected or not, a short a
part copies from its parent (the model's sphere test), its camera and the camera's transform before it, the pose times
the camera's scale, the pose the vertex functions use, the shift, the unit, the extra shift and the eye. Linked into its
camera as the current transform (`link`, `unlink`: a stack).

- **prepare(shift)**: the position `>> shift`; when it needs more than 14 bits (`bitLength`), the eye is made from the
  position shortened by the difference (the extra shift), else from its low 16 bits; the eye is the negated position
  in the model's frame (`toInner`). The scaled pose: each axis component times the camera's scale of its row (`>> 14`
  in 16 bits), the position times it in 64 bits; when that position needs more than 14 bits, all of it shifted right
  by the difference and the unit raised by it. The applied pose is the scaled one.
- **projectToPixels**: the applied pose's x row times the half width, its y row times the half height (`>> 14`), the
  position's x and y times them with no shift (32 bits): the vertex functions then project.
- **The vertex functions** (the original's take the applied pose by its address):
  - into corners: each coordinate the 32-bit sum of the products `>> 14` plus the position's low 16 bits (2 coordinates
    for a tile's vertices, the third 0; 3 for a model's); the outcode: z <= 1 near, x and y against +-z; the result the
    AND of the outcodes `<< 8` and their OR (0xFF00 for none), so a polygon wholly outside one plane is left out;
  - projected: z as above, x and y the 32-bit sums with the whole position added, divided by z as a 16-bit `idiv` of
    `dx:ax` (faults when the quotient does not fit or z is 0; the points before it are written).
- **terrainPolygon** (`DrawTerrainPolygon`): projected, the vertex function's points; else the corners (at most 0x400,
  the original's buffer on its stack), none when all lie outside one plane, else clipped and projected.
- **polygonFromVertices**: fewer than 2 indices give none; projected, the points the indices name copied; else the
  corners they name clipped.
- **distanceTo**: from the eye to a point (both shortened by the extra shift), `approxLength3`, then shifted left by
  `shift + extraShift - the camera's distance shift` (5 without a camera) and held at 0x7FFF, or right; a shift of 0 or
  right is not held (the original's slip, kept).
- **facing**: `(eye - point) . normal >> 14` in 16-bit differences.

Two more vertex functions of the original (an orthographic pair) are set by no routine and not made here.

## The clipper

`clipAndProject` (`ClipAndProject`) and `clipIndexed` (`PolygonFromVertices`' clipping) walk a polygon's edges from
the last corner to the first (closed) or from the first (open), each edge from the corner the walk stands on (`esi`)
to the next (`edi`), as the original's hand-written routine does: its flow, label for label, its 16-bit arithmetic and
its working memory (**read**; **verified** by the comparison).

- **An edge cut** at the nearest plane among those a mask names: for each, in the order near, x = z, x = -z, y = z,
  y = -z, the distances `n` of the start and `d` along the edge (`z - 1` and the z's difference; `z -+ x` and `n - z'
  +- x'`; the same with y), the fraction `(n << 14) / d` (a 16-bit `idiv`: it faults when the edge does not reach the
  plane within twice its length), the smallest below 0x7FFF taken. The corner: each of x and y the start's plus the
  difference times `n / d` (16-bit `imul`, `idiv`; a negative `n` measured from the other end), z 1 on the near plane,
  else the x or y it lies on (negated for the minus sides); its outcode the one of its coordinates (z <= 0 near) within
  the two ends' codes; the planes still to cut: the mask AND (that code | the plane). The chosen plane's `n` and `d`
  stay from one cut to the next: the original reads them again when no plane is below 0x7FFF.
- **A corner emitted**: on a side of the screen (its code's side bits), that coordinate is the half size (negated on
  the minus sides), else the coordinate times the half size over z (16-bit `imul`, `idiv`). The side codes of the
  corners emitted since the last one inside are kept: when the last two and the new one share a side, the last one is
  replaced (taken back), and when the new one lies on a corner of the screen equal to the one before the last, it is
  not emitted at all.
- **The walk**: corners behind the near plane are passed over and the edges into and out of them cut there; an edge
  leaving the view is cut and its corner emitted; an edge outside on a side its end shares is passed, its end emitted
  when it lies on a corner of the screen other than the start's code; an edge from outside into the view is cut on the
  start's sides. Closed polygons that end behind the near plane go back to the first cut.
- **The count**: the points emitted, but 0 when no corner lay inside the view and at most 2 points came out.

**Where the original goes wrong** (**read**; the cases do not come up in the reference flights): it loops for ever on
a closed polygon of fewer than 3 corners whose walk ends behind the near plane, on a few larger closed polygons whose
walk ends behind it (about one in a million of the test's random polygons, **verified** 2026-12-20: the original never
returns where the bound here stops), and on outcodes that do not match their coordinates; the side codes have room for 76 corners before they run on into its three corners and then its own step
routines; it writes on past its output and, with indices, reads past them. Here each of those stops the polygon, which
is dropped (count 0), and the result says why (`ClipStatus`): the caller logs the first of each kind (the world's
drawing: `WorldAnomaly::ClipDropped`). The side codes running into the three corners are kept byte for byte (the clipper keeps that
part of the original's working memory as bytes); only past it is the polygon dropped. A loop is told by a bound on the
walk's rounds (32 per corner and 64, far above what a polygon that ends takes). A division fault stops the polygon too,
with the points written before it; in the original it raises the CPU's exception, caught only around the terrain's
levels ("The tiles' tree").

## The draw list

Nothing is drawn while a scene is walked (**read**): each object, tile or cockpit item makes draw items in the pool and
puts each on the list with a depth; the list is sorted, then drawn from its first entry (the farthest) to its last.

- **The pool** (`DrawPool`): 100,000 bytes, two counters (the next free byte, the bytes left). An item is allocated
  where the free bytes start only when more bytes are left than it asks (unsigned; never exactly the rest), and its
  bytes are taken only when it goes on the list, by its own size (a polygon asks room for 0x400 points and takes what
  the clipper gave).
- **The items' sizes** (`drawItemBytes`): the controls' indicator 4, the ground's dots 0x96, a polygon `(extra + 4) *
  count + 0xD` (`extra` bytes per point beside the two shorts), points `count * 4 + 0xB`, a picture 0xC, a glyph 0xD, a
  pixel 9, a model `words * 2 + 0x2A` (its state words), smoke 0xE.
- **The list** (`DrawList`): 2,000 entries (on `DrawScene`'s stack); an item past the last is left out and takes no
  bytes. An entry is the item and its depth (32 bits).
- **The sort** (`sortDrawList`): the original's quicksort, the largest depth first: the pivot the middle entry's depth
  (`(first + last) & ~1` halved), cut to 16 bits and sign-extended (the original's slip); the two scans, a swap while
  they have not crossed, again while the right one lies right of the left; then the left part, then the right. So
  entries of equal depth come out in the original's order. With depths beyond 16 bits a scan can run past its part (the
  original reads on into the rest of the list or beyond it) and then the part divides into itself and the original
  recurses until its stack is gone (`SortResult::Endless`: the list is left as it lies; **verified** 2026-12-20: the
  original overflows its stack on exactly these lists). The depths the original gives
  stay within 0..0x7FFF (**read**: distances held at 0x7FFF, the fixed depths of the sky, the ground and the far objects).
  The two parts can share an entry (the scans end on the same one), so their order counts: here they wait on a list of
  their own instead of the call stack (at most as many as the entries), the left one always first, which keeps the
  phones' short stacks out of it.
- **The kinds** (`DrawItemKind`): the controls' indicator, the ground's dots, a polygon, points, a picture, a glyph, a
  pixel, a model, smoke (what the world's draw: "The items drawn", "The objects", "The smoke plume").

## The world: the sky, the sun and the ground

All **read** from the original's code; **verified** 2026-12-20 by the reference frames ("Tests"). `WorldDraw::draw`
makes the view camera's scene for the world (the original's `DrawScene` with its world) from a `WorldView` (the
camera's pose, the view's rectangle and corners as the views placed them, the time of day's camera flags, sun and
light, the cloud layer and its clouds, the objects with their drawn poses and state words, the subject not drawn, the simulation's
steps, the object detail) and draws it through a `Painter`. `WorldView::objectsAlone`, which no flight sets, leaves out
the sky, the sun and the ground: one model over what the target holds (the encyclopedia on Symbian, `player.md` "The
menu").

### The scene

- The camera: its view rectangle, its corners (then prepared), the view's right and bottom as the view keeps them, its
  pose (axes 0 right, 1 down, 2 ahead); its scale and half sizes are what the frames record as `camera.scale.*` and
  `camera.half.*`.
- The clip state pushed: the view centre the view's origin, the clip rectangle narrowed to the view (relative to the
  centre); nothing is drawn when it is empty; both put back after.
- The list begun, the sun's direction into camera space, the root transform (the camera's own pose at shift 0); the
  cloud layer's clouds ("The cloud layer"); the world's own transform from the root; then the object
  list's objects (not those on the ground, `0x800`, which the cells hold, nor the smoke, the trails and the effects), the sky, the sun (the sky's chain: the sky first), the ground with
  the cells' objects, then the smoke, the trails and the effects; the list sorted and drawn from the farthest; the root
  unlinked. In the cockpit view the subject's kind is 0 while the scene is made: it is not drawn.
- The engine's colours are frame indices from the colour base 10 (set at the original's start); a polygon's outline
  sets its own colour and then 14, so every outline is drawn in 14 (the original's slip, kept).

### The sky's and the ground's bands

`FSIM.LBB`'s bands (`models.md` "The picture's tables") from the top down; the ground's bands' levels written each
picture from the altitude: the last one `0x8201` (below everything), the others from `-(y >> 1)` up, each next one
`level - (level >> 2)`, `0x8201` where the level is below `-0x4000`.

- **The view's corners' elevations**: the horizon's dip `(isqrt(y >> 5) << 14) / 1500` plus the view axis' climb
  (axis 2's y), the corners' offsets `bottom * axis1.y / distance` and `right * axis0.y / distance` (32-bit divisions,
  16-bit sums): the four screen corners (`±(width / 2 + 1)`, `±(height / 2 + 1)`) with an elevation each.
- **The slices**: from the highest corner down, each band from its level to the next band's cuts a slice of the view: a
  polygon whose sides are walked round both ways from the highest corner (a side's point where the elevation is the
  cut, interpolated in 32 bits), each slice's first two points the last slice's ends. The bands above the highest
  corner are passed over; a band below the horizon is skipped while the cut is less than `0x200` above its level. A
  level view (all corners at one elevation) is one polygon of the band there.
- **The items**: polygons in the band's colours and pattern, filled (the software driver's fill mode 1), no outline,
  at depth `0x7FFE` below the horizon (the cut below 0) and from `0x7FE0` one nearer each above it.

### The sun

Drawn when the camera's flags have `2` and the camera is not below a cloud layer's top (its height + `0x3200`). The
sun's direction in camera space at least `0x346C` ahead: the glare (`scene.md` "A picture"), and the sun's picture
(`sun.img`) at depth `0x7F9B`, its place `half × (scale × direction >> 14) / (scale.z × ahead >> 14)` across and up.
No reference frame shows it.

### The tiles' tree

The ground's transform: the map's axes (z, x, y) of the world's, at the camera's position. The camera's block (its
position `>> 17`, rounded to a region) and the square of regions around it: 1 ring up to 32,000 units of altitude, 2
above, 3 above `0x27100`, 4 above `0x55F00` (a map view: 8 above `0x138800`, 16 above `0x30D400`). Each level's reach
by the altitude (`0x57E4`, twice `3000` and twice `1500` times a share that falls below `0x2580` of altitude, twice
`0xFA`; a map view's `0xE947` and `0x5DC`), each plus `0x16B8 >> level`. The regions walked row by row, each tile's
tree from level 0:

- **The tests**: the tile's centre (its position `>> 8`) against the view by the camera's scale and the level's
  sphere (`FSIM.LBB`'s seven radii; outside: nothing); from level 3 on, its four corners' outcodes
  (`terrainOutcode`), all outside one side: nothing; its distance from the eye (`approxLength3`) past the level's reach:
  nothing.
- **Level 0**: the region's tile (none: its quarters), lowered by `0x200` units along up, at shift 7, projected when it
  needs no clipping; given up (and left lowered) when its unit is 9 or more above its shift; its items drawn, then its
  quarters. **Level 2**: the sub-block (none: nothing below it), lowered a quarter as much, at shift 5. **Level 4**: the
  cell's tile at shift 3, then the cell's objects ("The objects"; a fault in the tile leaves them out); its quarters
  only when the flags have `0x200`. **Level 6**: the
  ground's dots. Levels 1, 3 and 5 only divide.
- **The quarters**: from the corner, round: a quarter's edges are the region's `>> level`, the block coordinates move by
  `16 >> level`.
- **A fault**: a division fault in a tile's items ends that tile's items (the original's catch around the levels' draws):
  the lift is not undone and the quarters follow (`WorldAnomaly::Fault`).
- **The blocks**: read through `scene`'s `TerrainBlocks`, the drawing's own cache over the map's library (the original shares one
  with the simulation; which blocks are kept changes no picture). The original's detail of the ground is 0 (nothing
  sets it).

### The tiles' items

- **A polygon** (by its style, `models.md`): style 5 never; style 1 with the flags' `0x10` its first half of points as
  points of colour `0xE` and the fourth dot symbol at the style's depth; with the flags' `4` style 1
  ends there and of the others only style 8 goes on.
  Its detail size halved (and halved again above the ground's detail) chooses: an outline of its first half of points in
  the style's outline colour (none: nothing), or the polygon filled in the style's fill mode, colours and pattern; at
  the style's depth.
- **Points** (with the flags' `8`): each point the third dot symbol in the colour's ramp, at `0x7F9B`.
- **A mesh** (with the flags' `0x1000`): its distance (from the eye, the level's units) beyond `0x4650` or its sphere
  outside the view: nothing. Near (within `0xFA0` of its radius and 5,000): its near faces (from the far faces' end)
  with all vertices, each face facing the eye (`facing >= -5`) at its first corner's distance plus `facing >> 6`, in
  the mesh styles 9 to 16 by the face's number. Else its low faces (the flags without `0x2000`, style 0) or its far
  faces (style by the distance, 1 to 8), each one farther by 1 than the one before, from the mesh's distance + 1 (so
  the first ends on top). Filled, no outline.
- **The ground's dots** (level 6, not projected): 8 of `FSIM.LBB`'s 24 points beyond a distance of `0x3E`, else all;
  each in view a dot whose size grows as it nears (`6 - (length >> (shift + 10))`: a pixel at 0 or less, else that dot
  symbol), at `0x7E0B`. All drawn in light grey (7) when the pixel under the first is one of the day's colours `0xDC`,
  `0xE2`, else in black.

### The cloud layer

Which missions have one: `sim.md`, the weather record (none of the game's own folder `MISSION`; about forty of the later
ones, and any of a player's own). Drawn first in the scene, before the objects and the sky (`WorldDraw::drawClouds`):

- **Where** (**read**; **verified** 2026-12-31 below): seven clouds, each an object of its kind with the world's axes, at
  the layer's height; their places lie in one square of 32,768 m and repeat in every square of the world. Drawn are those
  of the camera's square and the eight around it (`scene::cloudPlace`), each by the ordinary rules of an object: its draw
  distance of 30,000 m, its level of detail, the draw list's sort. So on the map from its usual height none is seen.
- **The models** (`OBLAKO_1` to `OBLAKO_8`, the kinds 303 to 307 and 312 to 314; **verified** 2026-12-31): a flat outline of
  about 25 corners, dark below and light above, and at the nearer level of detail about 25 half domes on its rim, each a part turned and scaled by
  constants. No shadow, no colours of their own.
- **For whom**: the view's camera, the mirrors' too. The radar screen's camera and a model drawn alone have none.
- **Against the original** (**verified** 2026-12-31): the later mission's track `INTERCEP` from outside, recorded by the original at the
  steps 80 to 480, clouds in each picture: in five of six frames all 295,680 pixels of the world the same; in the sixth 23 of the
  aircraft differ, all 23 the same without the layer: not the clouds' (21 of them one shade apart; the original was recorded once, so its
  own noise is not known).

### The items drawn

A polygon sets its colours, fill mode and pattern and is drawn (unless its colour is `0xFF`), then its outline as
clipped lines; points are a symbol each in the item's colour (or a pixel each without a symbol); the dots as above;
the sun's picture. The pool and the list's limits are the original's ("The draw list"); where the original writes
through an item the full pool did not give, the item is left out (`WorldAnomaly::PoolNull`).

### The objects

All **read** from the original's code; **verified** 2026-12-20 by the reference frames ("Tests"). The kinds' numbers
(radius, draw distance, flags) and models are `scene`'s `ObjectModels`, loaded by `loadObjectModels` as the original's start loads
them (`data.md` "The object kinds", `models.md` "The models"); a kind whose model is missing or refused draws nothing.

- **An object of the list** (`drawObject`): its kind without a model: nothing. Its distance from the camera (the
  camera's units) beyond the kind's draw distance: nothing. Its place in camera space (64-bit, times the camera's
  scale `>> 14`) and the kind's sphere (radius `<< 5`) out of view: nothing. A trail: "The trails". A kind drawn nearer than 20,000 is, beyond
  half its draw distance, a dot, for an aircraft (`0x10000`) or a guided missile only: beyond three quarters a pixel, else the far glyph
  (the dots' fifth symbol), both in colour 8, at the place `half × x / z` (each `>> 5`). Else a model's item: the kind,
  the sphere test's result, the level of detail's distance (`distance - distance / 4`, 16 bits, `<<` the models'
  distance shift), its pose (the camera's composed with the drawn pose; an AI aircraft's then turned by its sideslip's
  heading and its angle of attack's pitch, as its drawing turns the item; an effect's times its scale), its state words (`scene.md` "The model's
  state words"). The item's depth is the distance. The pool asks 0x12A bytes for a model, 0xD for a glyph, 9 for a
  pixel.
- **A cell's objects** (`drawCellObjects`, the ground's transform at level 4): the kept entries (`map.md` "The cells'
  objects", the object detail of `data.md` "The settings"); a cell the flight changed (`scene.md` "The frame
  snapshot": the mission's ground objects live there, `sim.md` "Ground objects and units") is drawn from the snapshot instead,
  all its entries (the original's cells hold only those kept), a unit's with its state words (at most 128), and a
  sub-block the map has not but the flight has is drawn as an empty one with them. Each: no model: nothing; in the radar screen's camera (its flag `0x4000`) a kind whose
  flags have no bit but `0x800` (on the ground): nothing; its distance (16 bits) beyond the
  draw distance: nothing; its sphere (radius shifted by `5 - unit`) out of view: nothing. While the kind's radius is at
  least the distance `>> 7` a model's item: the distance `<<` the shift, the ground's axes reordered (1, 2, 0) turned by
  the entry's heading (negated), at its place `<< 3` (64-bit); a full pool ends the cell. Else a dot: a pixel when
  `distance >> 8` is beyond the draw distance, else the glyph. The depth: `0x7F9A` for the flat kinds (`0x40`),
  `0x7FFA` for the craters (`0x80`), else the distance.
- **A model's item** (`drawModelItem`): a transform of the item's pose, prepared at shift 0 with the item's sphere
  result; the model drawn with the item's state words as its colours (none: the model's own); a division fault ends
  the item (`WorldAnomaly::ModelFault`). Before the list is drawn the words past a model's own hold the pool's next
  item's bytes (`writePoolTails`, `scene.md` "The model's state words").
- **A model** (`drawModel`): an object's own model keeps half its size (the light points). Its colours: those given,
  else its own table (or the 64 default colours). Its **shadow** (an object's own model or one inside a part, the
  camera's flag 1, within the shadow's distance): the shadow's faces through the camera's pose sheared along the sun
  onto the ground, in black, fill mode 2, the shadow's pattern; its parts too (then the model's own faces are not
  drawn inside a part's shadow). Then at the model's shift, projected to pixels when no clipping is needed and the
  model is beyond 1.5 sizes. Its **level of detail** (`models.md` "The tables"; an object's own model's level, its
  kind and distance told to `WorldDraw::setLevelFunction`'s function when one is set: the modern renderer's tests
  compare their choice with it); its vertices; its **side** (the one
  the eye is most in front of, none: nothing). The faces: lines and loops at the levels with flag 2 (a polyline of
  clipped lines); a polygon (kind 4 only with flag 1) in its front or back colour by the side its first corner's
  normal faces, shaded lit (bit 14 and the level's flag 4: the sun's light along the normal turned into the camera's
  frame by the model's axes, so a part drawn smaller gets as much less of it, plus the ambient) or flat; a patterned
  face in its colour and pattern, transparent (fill 2), one colour (fill 0) or two (fill 1), then its outline with flag 2; light points at night only, by the distance against the half size
  markers, or the dots' symbols 0, 2 or 4; parts. A smooth polygon is drawn flat (the software driver).
- **The shading** (`Shading.h` with `scene`'s `ModelColours`; **verified** against the original's routines, "Tests"): a
  colour word resolved (bit 15: the scene's slots with bit 14, else the model's colours); flat:
  the ramp drawn of its low 5 bits; self-lit (bit 4) or no brightness: that ramp's base index; else the ambient times
  the brightness (bits 8..11 `<< 4`) `>> 14`. Lit: the default brightness and ramp of the low 4 bits when its own is
  0. A shade from a ramp and a light (0..255): ramp 0 grey, 32 shades from `0x10` (`light >> 3`), the others 16 from
  `(ramp + 2) << 4` (`light >> 4`; ramp `0xE` is 7, else the low 3 bits with 7 as 0); the fill solid.
  In the radar screen's camera the ramps are remapped before it (`scene.md` "The radar screen", "The ramps remapped").
- **A part** (`drawParts`, `models.md` "The parts"): hidden when its visibility's slot bit is set (the word inverted
  unless `0x80`); a transform of its own from the current one, its pivot moved in; the commands in order (decoded by
  `scene`'s `PartCommands`, `scene.md` "The picture's shared data"; their turns, moves and scales composed here in 16
  bits), the random numbers from the drawing's seed (`models.md` "The picture's tables"); an axis flipped toggles the mirrored
  flag; then its model: the nested one (detail 0), the kind's (below 363, detail 1) or the kind a colour slot names.

### The trails

**Read** from the original's `Trail_draw`; **verified** 2026-12-22 by `AIR6_ROUTE`'s outside frames (the T key's smoke,
steps 1,280 to 2,000: 0 pixels apart, "Tests"). A trail (`sim.md` "Trails", its ring in the snapshot: `scene.md` "The
frame snapshot") is drawn after the ground with the effects, in the object list's order:

- A transform from the camera's at the trail's position (`toOuter`), clip `0x1F`, prepared at shift 3 (the ring's
  places are world units `>> 3`); drawn only while its unit is below 5. No steps or an empty ring: nothing.
- Its colour: the trail's colour as a flat shade (`0xF` and 7 → `0xF0F`, `0xC` → `0xE04`, 9 → `0xE01`, 8 → `0xB0F`,
  else the colour itself; `scene`'s `trailShade`) at the ambient, as a frame index less the colour base.
- Across the line of sight: `half` = (the end's place − the newest's) `>> 1` (16 bits), the end where the drawing a
  step before found it faded; the way from the eye =
  (position − camera) `>> 3` + `half`, scaled to 14 bits; across = that × `half`, normalised.
- From the newest place along the ring (40 places, wrapping): each place two vertices, ± across × (measure `>>` the
  width's shift) `>> 14`; the measure starts at width + age and grows by the steps' low 2 bits + 1 after the newest,
  by 4 after the others; the place where it reaches `0xF0` is the ring's end (the original writes it back into the
  trail, "Not followed").
- The corners through the transform (all outside one plane: nothing). Every two neighbouring places a polygon (the
  pool asks `0x100D`; none: the trail ends) of the quad (0, 1, 3, 2) clipped, in fill 2, no second colour and no
  outline, its pattern `0xE − (m >> 4)` at least 1 (a short trail, kind's flag 2: `0xC − (m >> 3)`, below 1 the trail
  ends), m from the age and growing as the measure; its depth the first corner's z `>> (5 − unit)`.

So the T key's smoke begins ahead of the wingtips, beside the fuselage (its newest place: `sim.md` "Trails"): from near a
thin patterned line there, as the first piece has almost no width; from the outside view's first distance mostly not
drawn (thinner than a pixel). Seen 2026-12-22 in this renderer's picture with the outside view brought nearer by the
numpad; the original's own picture from there was not recorded.

The original writes the end it found faded back into the ring, and its next drawing takes `half` to it. Here the
snapshot stays as the simulation has it, and the drawing works out the end the picture a step before found
(`fadedEnd`: the measure at the age less 1). **Verified** 2026-12-22: the missiles', rockets' and decoys' trails in the
frames of `CAS_1`, `GATTACK1`, `PINPOINT` and `AIR6` are the same pixel for pixel. Only a trail let go fades: one still
followed is too narrow for its 40 places to reach the measure (**read**), so the ring's shift never meets a faded end.

### The smoke plume

`drawPlume`, `drawPuff` (`WorldSmoke.cpp`; the object's data: `weapons.md` "The smoke plume"). A standing plume
**verified** 2026-12-22 by the frames of `CAS_1`, `GATTACK1` and `PINPOINT` that show the fires after the hits, pixel
for pixel; one that rises from an object (a burning aircraft) **read**, looked at only.

- A column of puffs from its source on, seen within 256 times its size by its scaled depth, its sphere (its size `<< 5`) in view.
- The first puff stands at the source; then the column goes on by the age's part of 8 steps, and an eighth of the age
  is left as puffs, each farther along, larger (an eighth more, rising a sixteenth) and thinner.
- Dark smoke first (colours `0xE` over `0xC`, fill 1), the count-down 14 less 10 a puff (rising: 4); then thin grey smoke
  (colour 8, fill 2), 12 less 1 a puff, each puff aside by a quarter of the size (rising: half), the four ways in turn. The pattern:
  the count-down's `& 0xC` + 2.
- Standing: upward, leaning by a quarter of the size a puff; rising: against its object's velocity.
- A puff: a polygon of eight corners about its place, at most 540 pixels; its depth its own less 4 sizes.
- The original's slip, kept: the count is the age's low 16 bits, so a plume older than `0x7FFF` steps draws nothing.

### The mirrors

**Built and verified** 2026-12-24 (M6e step 11; `scene.md` "The mirrors"): every frame of the five recordings with the
mirrors on, each mirror's primitives (`target` 0) and the final picture, the original's (`verification.md` "M6e step
11's references"). `FlightPictures::drawMirror` at the overlay's `Mirror` item, as the original's `Mirror_draw`:

- The software target switched to the mirror's own picture (its rows its width rounded up to 4, made at the flight's
  first picture), the view centre 0 and the clip moved by the item's centre; the world drawn through the mirror's camera
  (`drawMirrorWorld`: its light, sun and flags of the choice, the player hidden where the file says, the painter's
  primitives `target` 0, `Painter::setOffscreen`); then the target, the centre and the clip put back (the original's
  `0x1E` bytes of the software state: not the colours, which stay as the mirror's world left them).
- The copy (`copySpans`): from the mirror's row at its clip's top into the frame's row at the item's clip top, at the
  item's centre's column; the spans above the clip's top passed, the copy ended at the first span below its bottom;
  a span of the row met copied within the clip's columns; the copy moves to the next row by one whenever the next
  span's row is past the one it is at (a row without a span would slip the rest up: none of SCE 1.5's files has one).
  **Verified** by x86 (`MirrorOriginalTests.cpp`): the game's three files and 2,000 random ones, from random centres
  and clips, the same frame as the original's `Mirror_draw` byte for byte.
- The player's model: the first drawing of it in a mirror keeps its pose in the mirror's camera, and every later one
  draws it there (the original's mirror parts, `WorldView::kept`); a picture not drawn keeps it too where it would be the
  first (`keepMirrorPoses`, the drawing's random numbers put back).
- The ground polygons' first style in the colour `0xFF` near the place the camera gives, then its colour the second's
  less one after every mirror (`WorldView::firstStyleCleared`, `scene.md` "The mirrors").
- What the mirror's world left of the drawing state (the second colour, the fill mode, the pattern, the bitmap mode)
  the items after it inherit (`OverlayState::inherited`, the overlay's `inheriting`): the lamps' rectangles take the
  pattern the mirror drew last, as the original's.

Classic smooth draws them the same way through its software fallback (`PaintDriver::SmoothSoftware`), as the cockpit's
world: the original's driver has its software flag set in the cockpit view.

### The primitives recorded

`Painter` hands each rasteriser call to a `PrimitiveSink` before drawing it, with the state it is drawn in (the view
centre, the clip rectangle, the colours, the fill mode's byte, the pattern's 8 bytes, the bitmap mode) and the depth of
the item that drew it (not recorded). `framePrimitiveRecord` lays it out as the frames' kinds (`frames.md` "KIND and
ITEM"): points as one symbol each, markers as one pixel each, a symbol's rows hashed in the order they are drawn,
`overlayPrimitive` an overlay item's; the kept picture's copy `Restore` and the face's stamp `Stamp` (the map and the
clock, "A flight's pictures") are written by `FlightPictures` itself; a cleared frame, `Clear`, is only in the
original's frames. So a picture of this
program is written as a frame and compared item by item.

The painter draws through one of three tables of routines (`PaintDriver`): the software driver's (classic flat, the
default), the smooth one's (`Smooth`: every call recorded, none rasterised) and the smooth one's fallback in the
cockpit view (`SmoothSoftware`: rasterised as the software driver draws, the scene's choices the smooth ones).
`WorldDraw` makes the smooth driver's choices whenever the painter's driver is not the software one ("Classic smooth").
Under `Smooth` the calls the software splits are recorded whole and the driver's own ones are kinds of their own:
`polygon.smooth` (a colour at each corner, slot 11), `polygon.smoke` (a polygon after the smoke's flag), `polyline`
(one call, its closing argument), `marker` and `point` (one per point); `framePrimitiveKinds(true)` gives classic
flat's kinds and these after them, so classic flat's frames are as before. `smoothLook` says how the driver draws each
(its shape, the palette's entry, the alpha, the stipple, the corners drawn, the move, the fan's middle) and
`SmoothStipples` which stipple a fill-6 polygon gets: what step 7 hands to GL.

## Classic smooth: the original's OpenGL driver

**Read** 2026-12-23 (the original's OpenGL 1.1 driver, "Smooth Shading", and the scene's code that decides by the
driver); its primitives **built and verified** 2026-12-23 (M6f step 5: the scene's choices and the driver's look of
each call, against the original's own routines, "Tests"; the way it is verified, option (d), Marek's 2026-12-23,
`decisions.md`); its picture **built** 2026-12-23 (M6f step 7, "Classic smooth: the picture drawn": checked by the GL
tests' captures and by eye, no references of the original). The same 3D pipeline and draw list hand the same 2D primitives to another table of drawing
routines; what differs is where the scene asks the driver for something else, and how the routines draw.

- **The frame**: 640 x 480, an orthographic projection with y down and the view's centre at the middle (its scale 639
  units over 640 pixels across, 479 over 480 down: the vertices drift from the pixels' edges at the sides to their
  centres in the middle); a pixel format of 24-bit colour, double-buffered, no depth, alpha or stencil bits asked. No
  depth test (the draw list's order paints), no fog, no textures, no lighting, never a clear: the sky's bands cover the
  whole view. A frame of fewer than six primitives is not swapped.
- **Only the outside views are drawn by it**: the cockpit view sets the software driver's flag before its scene, so
  in F1 every routine falls back to the software one (the 3D world too) and the 8-bit frame is shown as in classic
  flat; the map (F10) and the clock (F11) switch to the software driver. The original's display lists for the
  cockpit's static part and its overlay of the panorama's pieces are therefore never reached in SCE 1.5.
- **Colours**: a frame index's RGB from the palette as it is when the routine is called (the time of day's colours,
  the fades and the glare follow, each latched at its call); no colour outside the palette but what the shading
  between corners and the blending make.
- **A polygon**: flat in its colour. Fill mode 0 opaque; the patterned modes (1 to 5, 7) one colour blended over what
  is drawn, its alpha the count of set bits in the pattern's first two bytes times 17 (all 16 set: 16, a slip), the
  second colour of the two-colour patterns not used; fill mode 6 (only the models' shadows ask for it) a polygon
  stipple of the 8 pattern bytes repeated to 32 x 32 (anchored at the window's bottom left, the software's 8 x 8
  patterns at the top). The stipples are cached (16 places, then each new pattern in the last place): a new pattern
  is set at once, a cached one only when its place is not the one remembered as current, and only a cached pattern
  moves that one; so after a new pattern a polygon of the remembered one is drawn with the new one's stipple (a slip;
  `SmoothStipples`, the state lasting the whole run). The first corner is dropped when it lies on its neighbours'
  column (the second's x the first's and the last's the second's), else when on their row (the same by y). A polygon
  whose corners all lie beyond one side of the window (relative to the view centre: x below -320 or above 320, y
  below -240 or above 240) is skipped; so are a shaded polygon and a polyline.
- **Where the calls are moved**: to the window's middle by the view centre less (320, 240); but the polygons (not the
  smoke's fan), the shaded polygons, the polylines, the points and the markers are moved only when the view centre's x
  is not 320, so a view centred across but not down (an outside view above the status line: its centre's y 231) has
  them drawn 9 pixels off its lines and its smoke (a slip); a span is placed as given.
- **A polygon with a colour at each corner** (smooth shading), which the scene asks for only under this driver:
  - **the sky's and the ground's bands**: each band whose horizon is on the screen gets the next band's colour at the
    two corners of its new boundary and its own at the others (the software dithers between the band's two colours);
    a band that fills the screen, or below the horizon with no next colour, is flat;
  - **the terrain's meshes**: a first pass over the faces the mesh draws (the near ones only when they face the eye),
    of those whose clipped polygon has a corner, the least and the most style colour and the least and the most of
    each corner's height (the vertex's third coordinate in the file; -1 the start of both, so a least of -1 stays
    when no height is below it); a corner's colour the least colour plus the low byte of its height's share of the
    colours' span (`float(colours) / float(heights)` times the height above the least, truncated by `_ftol`: a span
    of 0 heights gives the indefinite integer, its low byte 0), a corner at height 0 the face's own colour, the
    corners the clipper adds the last one's colour; all one colour: flat in fill 0 (the software draws the style's
    two colours dithered);
  - **the models' smooth faces** (kinds 2 and 4 whose last two indices are equal; those of 2 corners or fewer are not
    drawn under this driver): the corners but the repeated last; unlit, flat; lit, each corner shaded by its normal,
    the vertex after the corner's (negated when the face is seen from behind), normalised by `core`'s fixed-point
    normalisation, through the same shading as a flat face; flat in fill 0 when every corner comes out the same. The
    corners' colours follow the polygon's corners before clipping: a clipped face of more corners than its own reads
    the colours earlier faces left in their place (a slip; kept here by depth, not compared).
  Under the software driver (the cockpit's fallback) such a polygon is drawn flat in the colour last set.
- **Smoke**: a fan from the puff's box's centre (each sum of its sides halved toward 0, the dropped first corner left
  out) to its octagon's corners (transparent) and back to the first, opaque at the centre, smoothly blended (the
  software draws the octagon in a pattern). The puff sets the driver's smoke flag under every driver; only this
  driver's polygon outside the fallback clears it, so a puff drawn in the cockpit view leaves it for the first
  polygon of the next outside view (`Painter::setSmokeMarked` carries it).
- **Lines, points, symbols, text**: lines in their colour without the software's clipping (the scissor only where the
  cockpit's flag sets it), a thick line by the line width; a polyline open whatever its closing argument; points 2
  pixels wide, a symbol drawn as such a point; a marker and a span 10 entries further in the palette than
  the software's (it takes their argument as an engine colour); a glyph a bitmap at a raster position (wholly lost when
  that position is outside the view); text by the font's bitmaps, the status line's band blended grey under a long
  text; the sun's picture as points in its colours at its first drawing (kept so after), the other pictures not shown.
- **Other choices the scene makes under it**, which then stay in the software fallback too: the sky flat without
  dither (fill 0 for a band that fills the view), the shadows solid (fill mode 6 is solid in software), the terrain's
  map polygons cut convex as their tiles are read (the polygon must be; built in step 7: "Classic smooth: the map's
  polygons cut convex"). The models' faces go through the driver's polygon routine, the software driver's own
  polygon routine under it: the same either way. A band's next colour after the last is `FSIM.LBB`'s record after the
  table (all zeros in SCE 1.5, `PictureTables::skyBands`).
- **What can be compared exactly**: the routines' calls, their arguments (the corners, the corners' colours, the
  colour, the fill mode, the pattern, the alpha), the state and the palette at each; the RGB each vertex gets. **Not
  exactly**: the pixels, which depend on the OpenGL implementation (the edges' and the lines' rules, how a polygon of
  more than three corners is cut into triangles for its shading, rounding of the blend and the interpolation,
  dithering in a 16-bit mode, the bitmaps' bit order on some drivers). Even the calls depend on the machine's speed
  where the frame's time picks the detail, unless the timing is pinned as the references pin it.

## Classic smooth: the picture drawn

M6f step 7 (**built** 2026-12-23). A flight's pictures made by the smooth driver (`FlightPictures::drawSmooth`: every
picture, the window while classic smooth is shown; `drawSmoothAtSteps`: the manifest's, `--pictures` with `--renderer
classic-smooth`, `app.md` "The classic smooth pictures") and drawn through the GL layer. What the driver does beyond the
calls' looks above is **read** 2026-12-23 (its present, glyph, text box and picture routines):

- **Which picture is shown**, per picture: the cockpit view's (F1) is drawn by the software routines with the scene's
  smooth choices (`PaintDriver::SmoothSoftware`) into an 8-bit frame of the smooth driver's own and shown through the
  palette after the picture's end, as classic flat's frame is (the frame presenter); the map's and the clock's are the
  software driver's, classic flat's picture itself; a view without a subject shows a black frame. Every other view is
  drawn by GL (`PaintDriver::Smooth`), its world then its 2D overlay. The driver counts the calls it draws (a polygon,
  a shaded one, the smoke's fan, a line, a polyline, a span, a glyph; a points or markers call once in the original,
  here once a point; not a text, not a picture): none and the 8-bit frame is shown, fewer than 6 and the picture
  before stays (no swap) (`FlightPictures::SmoothShown`: `Gl`, `Frame`, `Kept`).
- **The overlay's list** is made from the drawing state the smooth world leaves (the window); with `--pictures` from
  classic flat's, which draws the same picture first (its frames stay as they are; the smooth world is drawn from the
  same random numbers, `WorldDraw::randomSeed`, and they go on as classic flat's left them).
- **The window**: never cleared (the sky's bands cover the view; the first picture over black). GL clips to the window
  only: the scene's polygons run on below the 3D view's rectangle, where the software's clip rectangle stops them (in
  the outside views the ground's band reaches the status line's rows).
- **Colours**: each vertex's from the palette as it is at the call, the palette of the picture before's end (the time
  of day, the fades and the glare of this picture are set at its end). The driver's table starts at the palette's entry
  10: a colour below the base reads past the 256 entries, into the clear palette after it (**read** in `FSIM.LBB`'s data
  and its start: an entry 0 of a word 0, then its head {0x300, 256} as the entry (0, 3, 0), then its entries black;
  `smoothEntry`). The outside views' status line is a polygon of frame index 7 at rows 463 to 480 relative to a view
  centre of (0, 0): every corner beyond the window's half height, so the driver skips it; its black line is drawn.
- **A text** (the text box): a text longer than 10 characters (its length to its end, not the count given) first lays
  a grey band over the status line's rows (rows 221 to 239 below the middle across the window, (0.8, 0.8, 0.8) blended
  at 0.3: here the alpha 77, the nearest byte) unless the camera's flag `0x8000` is set; then the font's glyphs as
  bitmaps from the raster position (the view centre plus x, y less the window's middle), each moving it by the font's
  width; a raster position outside the projection's volume draws nothing of the text. The font's rows are a byte each,
  the least significant bit the left pixel (the converted font as it is).
- **A glyph** (a symbol): one bitmap of the symbol's rows, the most significant bit the left pixel, from the symbol's
  own bits (the original makes its display list at the symbol's first drawing, before the software routine reverses
  them; a symbol prepared by the software here has them reversed back), its top row at the raster position less the
  hot spot, in the colour set; counted as drawn even when the raster position is outside the volume and nothing shows.
- **A picture**: one of runs (form 2: the sun's) becomes points at its first drawing: drawn by the software routine
  into a rectangle cleared to 0xFF, each pixel neither 0xFF nor 0x0D a point of the palette's colour then (kept so for
  the whole run, `SmoothDriver`), drawn at the place less its hot spot, the point size 1; any other picture goes to the
  8-bit frame, which this driver does not show. Not counted.
- **The projection**: `glOrtho(-320, 319, 239, -240)` on 640 x 480: x goes to `(x + 320) * 640 / 639`, y (down) to
  `(239 - y) * 480 / 479` from the bottom (`smoothWindowX`, `smoothWindowY`), so the vertices drift from the pixels'
  edges at the sides to their middles in the middle.
- **Drawn** (`SmoothPicture`, portable): a polygon as a fan of triangles from its first corner (OpenGL's `GL_POLYGON`
  of a convex polygon), flat (each corner the one colour), shaded (each corner its colour), blended by its alpha, or
  stippled; the smoke's fan from its middle (alpha 255) to its corners (0) and the first again; lines as lines; points
  (2 pixels, a points call), markers and spans (1 pixel), glyphs, texts and the pictures' points as squares of whole
  pixels where OpenGL 1.1's rules put them (a point of an odd size on the pixel it falls in, of an even size around
  the pixels' corner nearest; a bitmap's lower left at its raster position less its origin, floored), the bitmaps' set
  bits in runs. The draws of one state merge (`SmoothCommand`: triangles or lines, blended, stippled with a pattern).
  The stipple's pattern is `SmoothStipples`' choice, the state lasting the run.
- **Through GL** (`SmoothRenderer`, with the app): the vertices into a target of 640 x 480 (`gl::makeTarget`), the
  window's pixels mapped by the vertex shader, no depth test; blending by the source's alpha; the stipple by the
  fragment shader: the fragment's pixel (`gl_FragCoord`, `highp` where the platform has it) in its 8 x 8 cell looked up
  in a texture of the pattern's bits (`smoothStippleTexels`: the pattern's first byte the cell's bottom row, its bit 7
  the left pixel), discarded where clear. Shown scaled into the window as the frame presenter shows classic flat
  (`picturePlace`, `PictureScaler`), or read back (the capture, the pictures).
- **Not drawn**: the thick lines (`Gl_thickLine`, the HUD's: the cockpit view's only), the scissor (set only while
  the cockpit's flags are, so never in a view GL draws); the cockpit's display lists and the 8-bit overlay of the
  panorama (never reached in SCE 1.5, above). The smoke's flag is carried between the pictures the smooth driver
  makes (`FlightPictures`), not through classic flat's.

## Classic smooth: the map's polygons cut convex

**Read** 2026-12-23 (the tile reader `TerrainTile_read`, the cut `ConvexDecompose` with its start and its split);
built and checked against the original's routine on x86 the same day. The original's tile reader looks at the driver
chosen when a tile is read: under the software driver (mode 1) the tile's items are kept as the file has them; under
any other (its OpenGL driver) each polygon item is cut into convex pieces first, because OpenGL's `GL_POLYGON` draws
only convex polygons. Here the smooth driver's pictures (`PaintDriver::Smooth`, and the cockpit's software picture
`SmoothSoftware`, the radar screen's camera in it too: the tiles are read so whatever draws them) take the tiles cut (`WorldDraw::setConvexTiles`), classic
flat the tiles as the files hold them; the original's tiles read before a switch of the driver stay as they were read,
which no flight here repeats (as if the game had run under OpenGL from the start).

- **A tile**: its items in their order; a polygon item cut into n pieces is replaced by n polygon items in the pieces'
  order, each with the polygon's style, word and detail size and the polygon's corners the piece names; a polygon the
  cut leaves whole (0 pieces), and every points and mesh item, as it is (`ConvexTiles`; the original's case of a
  negative count, dropped, never happens). A polygon of 202 corners is cut without its corners 101 to 111 (the later
  ones moved down): the original's slip, whose pieces then take, from corner 101 on, the polygon's corner 11 before the
  one cut against (one polygon of the map has 202 corners; kept as the original).
- **The cut** (`ConvexCut`), in doubles (the corners' z and x), with a tolerance of 1 × 1e-6 (the program's two
  numbers: 1.0 and the single-precision 1e-6 read as a double) on every test; no fused products, and the diagonal's
  length's square root rounded to the nearest double as the x87's is (its squared length a whole number below 2^34:
  computed on whole numbers, the portable code has no `<cmath>`):
  - The twice signed area from the first corner with the last before it (`x_i z_{i-1} - x_{i-1} z_i` added up): within
    the tolerance of 0 the polygon stays whole; below it the cut works on the polygon mirrored (z negated).
  - A piece of fewer than 4 corners stays. Its reflex corners: the turn `(b - c) × (a - c)` (z then x) below minus
    the tolerance, `a` the corner before, `b` the one after; none: convex; more than the piece's corners less 3: it
    stays (the original's list has no room).
  - The diagonals between two reflex corners `a` before `b` (not neighbours in the ring), from each `a` to the later
    `b` in turn: blocked when a side of the ring not touching either end meets the line (both tests within the
    tolerance; the closing side from the last corner to the first is not tested, the original's slip). Rated even
    when blocked, when both ends see it inside their angle (the neighbours' distances along the diagonal's unit normal):
    it leaves `a` reflex: class 2 for `a` and, when it leaves `b` reflex too, class 2 for `b` (only when it has none),
    else class 4 for `b`; it leaves only `b` reflex: 4 for `a`; it makes both convex: 5 for both, 6 when they are next
    to each other in the list of reflex corners (the last and the first too). A higher class replaces a lower one, the
    same class a shorter diagonal. A blocked diagonal, or one of class 5 or 6, ends the search from `a`.
  - Only when no class above 2 was found: from each reflex corner to each corner that is not reflex: class 1 when it
    leaves the corner reflex on one side, else 3 (the shorter replacing); with exactly two reflex corners, a diagonal
    of class 3 from the first to a corner the second one's angle also sees takes class 4 at once and ends the search.
    The original passes over the reflex corners by walking its list of them beside the ring and, past the list's
    last, reads one entry beyond it: what the C library's heap left there; here nothing lies there (a slip whose
    effect depends on the heap: the x86 test gives the original's routine zeroed memory, where the two agree).
  - The best class's shortest diagonal (the first of equal length) cuts: a new piece from the lower end to the higher
    one in the ring, the old piece keeps the rest; the new piece is cut again first, then the old one. The pieces come
    out in the order they were made, the polygon's own piece first. No class found: the piece stays.
- **Kept**: a tile made at its first drawing is kept by the place of its bytes (the map's files are read once for the
  flight), in 1 MB of tiles and 8,192 entries (SCE 1.5's map: 2,165 tiles, 616 with a polygon cut); full, it starts
  again.
- **Checked**: every one of the 14,387 polygons of each map (892 cut into 5,430 pieces) and 39,550 random polygons
  (36,230 cut) the same pieces as the original's routine (`tests/unit/fsimcode/ConvexOriginalTests.cpp`).

## Tests

- `tests/unit/render/SmallOverlayTests.cpp` (every platform): the small picture: the places, a cockpit's picture mixed
  and its gaps, the kept colours whole, no point and no stroke of a glyph lost, the mirrors' spans, what is refused.
  With the game, on the desktop (`tests/unit/player/PlayerFlightGameTests.cpp`): the cockpit and the outside view at both
  sizes, 97 % of the small pixels nearly a colour of the large picture at their place, the flight's trace the same.
- `tests/unit/render/ScreenPictureTests.cpp` (every platform): that picture on a small screen: the colours, the bars,
  both turns, what is refused.

- `tests/unit/render/PicturePlaceTests.cpp` (every platform): the picture's place in windows of 1080, 1440, 2160 and 720
  rows, a narrow one and one smaller than the picture, both ways, and the sharp scaling's factor with its limit.
- `tests/gl/PictureScaleTests.cpp` (`gl`, `gl-es2`, `gl-no-optional`): the frame presenter and the smooth renderer drawn
  into a target in the window's place and read back: in 1920 x 1080, 1280 x 720 and 3840 x 2160 the picture fills
  the height, every one of its pixels' middles in its exact colour, the bars at the sides only, no column and no row more
  than 0.3 of a pixel off the factor; at 2560 x 1440 both ways the nearest picture exactly; `Whole` at 1080 as before;
  at half its size each pixel the mean of its four.
- `tests/unit/render/RasteriserTests.cpp` (every platform, Symbian with A and B included): on frames of 16 x 12 made
  by the test, the pixels of each primitive where the original's rules decide them (a line's steps, a row either way
  round, the clip, a rectangle of one row drawing nothing, each fill mode and its anchoring, a symbol prepared once and
  drawn again, xor, a text cut at the clip rectangle, both picture forms with their transparent gap, the clip
  rectangle narrowed) and the anomalies (too many corners, too few given, a faulting division, no pattern), each
  logged once.
- `tests/unit/fsimcode/RasteriserOriginalTests.cpp` (Windows x86 with MSVC and the game folder, as `core.md` "Tests"):
  the software driver's routines run from the player's `FSIM.LBB` beside this rasteriser, each call with its drawing
  state set in both by the test (the view centre, a clip rectangle mostly inside the target, sometimes past its edges,
  thin, empty or inverted, the colours, the bitmap and fill modes with high bits, the patterns, the fonts), in threads
  that each map an image of their own and draw into a frame of their own (strides 640, 644, 1000, 321, heights up to
  480) inside a reservation without access; after every 48 calls the frames are compared byte for byte, and after each
  call a read pixel, the clip rectangle and its answer, a symbol's prepared bytes, the fill mode's word and a division
  fault (the original's exception, an anomaly here). Pixels and reads (4 million), lines clipped, unclipped and thick
  (3 million), polylines and markers (600,000), polygons of 2 to 60 corners of every size and shape with rectangles and
  the smooth polygon's slot in every fill mode (3 million), symbols of up to 200 pixels and points (2 million), texts in
  the game's five fonts and random ones up to 48 pixels wide (1 million), pictures of the three forms and the game's
  (600,000), the clip rectangle narrowed (1 million), all of them in one sequence (2 million) and a faulting polygon:
  about 17 million calls, 25 to 40 s in Release (a twentieth in Debug). A deliberate fault (the edge's move to the clip
  rectangle with the remainder's test the right way round, the 8 x 8 span's read wrapping in its row, the lowered bytes
  per row not kept between glyphs) fails them. The comparison leaves out what the original reads past its data
  (above): a clip rectangle inverted across x for symbols, texts and pictures, one left of the target for texts; its
  fonts have room before and after them (a wide glyph's rows read backwards). `REBORN_RASTER_BATCH=1` compares after
  every call, to find the one that differs.
- `frame-replay-<flight>` (`tools/frame-replay`, with the game and the reference frames; `frames.md` "frame-replay"):
  every reference frame's recorded primitives drawn by this rasteriser in their order, from the frame's start: those
  of the 3D world equal to the original's world inside the view, all of them to its final picture (the cockpit's
  picture, the HUD's symbols and texts, the status line), every pixel, in all 384 frames of `AIR1`, `T_FTOFF_CLIMB`,
  `T_FREEF_TURNS` and their `-outside`, both runs; no anomaly in any of them.
- `tests/unit/render/`, every platform: the camera made for 640 x 480 at 4:3, its scale from the corners the views use,
  its faults, placed and looking along; a transform prepared (the eye, the extra shift, the unit), its corners and
  projected points, linked and unlinked; the sphere tests; the clipper on polygons inside, across a side (cut at both
  edges), outside, behind, two corners, indexed, and where the original goes wrong (past the input, a full output, a
  division by 0); the pool's limits, the list's 2,000, the sort's order of equal depths and an endless part.
- `tests/unit/render/WorldDrawTests.cpp`, every platform: the primitives' hash, kinds and records; a painter's calls
  with their state; the map's blocks read once each; the bands cover a level view, far to near; a tile's polygon by its
  style nearer than the bands; the sun straight ahead, its glare and picture, none below a cloud layer.
- `tests/unit/render/WorldObjectsTests.cpp`, every platform: an object near as its model, farther a glyph and a
  pixel (an aircraft only), nothing past its draw distance, the cockpit's subject and the objects on the ground left
  out; a colour word shaded flat by the ambient and its ramp, grey, self-lit, the scene's blinking slot, a face not
  drawn; a patterned face transparent, of one colour and of two; a part drawn and hidden by its slot's bit (inverted or
  not); the shadow by day only, black in the shadow's pattern (fill 6 under the smooth driver); a smooth face shaded
  by its corners' normals, flat when they agree or unlit; the smoke's puffs as fans; the clouds' places in the squares
  of the world, past its end too, drawn while there is a layer, none beside a model drawn alone.
- `tests/unit/render/WorldDrawTests.cpp` also, every platform: the smooth driver's kinds and records, its calls not
  rasterised and its fallback's rasterised, `smoothLook` on each kind (the alpha, the stipple, the dropped corner, the
  skip, the entries, the move and its slip, the fan's middle), `SmoothStipples`' slip, the bands' next colours.
- `tests/unit/fsimcode/SmoothOriginalTests.cpp` (Windows x86 with MSVC and the game folder, in `unit-original-math`):
  the original's scene routines run from the player's `FSIM.LBB` with its driver's mode the OpenGL one (8) or the
  software one (1), its table of drawing routines caught by the test (every call, its arguments, the colour, the
  second colour, the fill, the pattern, a smooth polygon's corners' colours, the smoke's flag), their draw items sorted
  and drawn by the original's own routines, against `WorldDraw` under `PaintDriver::Smooth` or `Software`, call by
  call. **Verified** 2026-12-23, no difference: the sky (`Sky_draw`, 99,792 random views; 1.33 million calls),
  meshes (`TerrainMesh_draw`, 58,079 random meshes in random frames, near and far, projected or clipped; 393,000
  calls), the models with their parts and shadows (`DrawModel` as `ModelItem_draw` calls it, 59,895 random poses of
  every kind of `SHPLIB.LBB`, with state words, lit and not; 2.63 million calls of every kind; 728 smooth faces'
  colours read past their own, not compared), the smoke's puffs (`SmokeItem_draw`, 200,000; the flag cleared by the
  smooth driver only). A scene where this program meets a division fault or reads past its data is not run in the
  original (a fault in a routine with its own frame of exceptions ends the process: the system does not unwind a
  handler in a mapped image); 2,234 of them. And the driver's own routines (`Gl_polygon` with its smoke fan,
  `Gl_smoothPoly`, `Gl_line`, `Gl_polyline`, `Gl_point`, `Gl_marker`, `Gl_span`; their GL imports caught: each
  `glBegin` .. `glEnd` with its vertices, colours and GL's state) against `smoothLook` and `SmoothStipples`: 400,000
  random calls, no difference (845 of them stippled with another pattern's stipple). About 2 minutes in Release.
- `tests/unit/render/SmoothPictureTests.cpp` (every platform): the projection, the entries past the palette, the
  stipple's texels; a polygon flat, blended (its alpha), stippled (the cache's slip), its first corner left out, beyond
  one side skipped, not moved down; a shaded polygon's corners, the smoke's fan; a polyline open, points of 2 pixels,
  markers and a span of 1 on their pixels; a glyph from its bits prepared or not, lost outside the volume and counted;
  a text's glyphs and its band, none in the map's camera; a picture of runs as its points latched at the first
  drawing; the draws merged, the calls counted, a full storage.
- `tests/gl/SmoothTests.cpp` (`gl`, `gl-es2`, `gl-no-optional`, with a window): drawn and read back: a flat polygon
  on the pixels OpenGL's rule gives (every one counted), the target kept; the stipple of fill 6 every pixel, anchored at
  the window's bottom left; a blended fill (within 1); a shaded polygon and the smoke's fan between their colours
  (within 3 and 8); a glyph's and a 2-pixel point's pixels exact, a line on its row. **Verified** 2026-12-23 in GL 3.3,
  ES 2.0 and without the optional features (Intel Iris Xe).
- `tests/unit/render/ConvexTilesTests.cpp` (every platform): a triangle, a square, a flat and a convex polygon whole;
  an L in two convex pieces of its corners either way round; a tile of the pieces (the other items as they are, the
  head kept), kept, a tile without a cut as it is; the polygon of 202 corners. `tests/unit/fsimcode/ConvexOriginalTests.cpp`
  (Windows x86, with the game): the cut against the original's routine (its C library's memory given zeroed),
  every polygon of both maps and 39,550 random ones, the same pieces; the tiles made of them, as many items. About 10 s.
- `smooth-<flight>` (`tests/tools/SmoothPictures.cmake`, `tests/smooth/<flight>.txt`; with the game, the reference
  frames and a window; on the integrated card where there are two): the pictures of each flight of `tests/smooth/` by
  `--renderer classic-smooth`, twice in GL 3.3 and once in ES 2.0, and the classic frames alone: the classic frames
  beside the smooth pictures are those written without them (their digests); two GL 3.3 runs the same in every pixel;
  ES 2.0 within the flight's bounds (the lowest share of GL 3.3's colour, the largest difference of a channel); the
  pictures shown as the 8-bit frame that frame through its palette, every pixel; no GL picture of fewer colours than
  its bound. The bounds are the first measured (`verification.md` "Classic smooth's pictures").
- `tests/unit/render/WorldDrawGameTests.cpp` (the desktop, with the game and the reference frames): every frame of both
  runs of the six flights drawn from its own recorded inputs: the camera's scale and half sizes, the glare, and our
  primitives found among the recorded world's, each depth's as a block in the depths' order (inside a block in any
  order: the original's quicksort orders equal depths by what else the list holds; the objects' between); where the
  lists are the same, the world's picture inside the view pixel for pixel. **Verified** 2026-12-20: 384 frames, all
  57,934 of our primitives found; 122 frames (those with no object in view) the same list and the same picture. It
  draws no objects (the player's state needs the flight): `frame-<flight>` does.
- `frame-<flight>` (`reborn-headless`, every desktop build; `app-frame-<flight>` the same by `reborn`; with the game
  and the reference frames): `verification.md` "M2's four", its item "The pictures' ratchet". With
  the objects: **verified** 2026-12-20, every frame of the six flights (192 frames, both views), the world's
  primitives the recorded ones in their order and the 3D world's picture inside the view the same pixel for pixel.
- `tests/unit/fsimcode/ShadingOriginalTests.cpp`, Windows x86 with MSVC and the game folder: the original's
  `SetShadedColour`, `ShadeColourFlat`, `ShadeColourLit` and `DrawRandom` beside `Shading.h` and `scene`'s `drawRandom`, the image's colour
  ramps' table, default brightnesses and ramps, colour base, camera (ambient, sunlight, the sun in camera space, the
  current transform's axes) and seed written as this program's; the colour, the fill mode's word, the number and the
  seed compared. **Verified** 2026-12-20: 4 million random calls each (ramps, lights, colour words, normals and axes of
  every magnitude), no difference; each comparison run against a deliberately wrong copy of this program's routine
  finds it.
- `tests/unit/fsimcode/PipelineOriginalTests.cpp`, Windows x86 with MSVC and the game folder: the player's `FSIM.LBB`
  mapped as in `core.md` "Tests", each routine called with the original's records built from this program's and the
  results compared field for field, the division faults as the CPU raises them. Compared: the camera's inverse (3
  million poses, rotations with and without drift and any axes, positions of every size); the camera made, initialised,
  prepared, its corners and its view set (400,000 each, the target, the aspect, the corners and the view random, faults
  included); placed and looking along (a million each, every flag, zero vectors); its distance, its sphere tests and
  `SphereInView` (4 million each); a transform prepared and projected, its distance and facing (3 million each, shifts
  past 31 included); transforms linked, built from the current one and unlinked (100,000); the four vertex functions
  (2 million calls of up to 24 vertices each); the clipper plain and indexed (3 million polygons each, of 1 to 62
  corners, open and closed, in front, across, behind, up to the 16-bit overflow and past it; the polygons the original
  would work past its memory on are made here only, and counted; those it loops on, about one in a million, are run on a
  thread of their own given 3 s, and must not return); the tiles' polygons (a million,
  projected or not) and the projected copy; the sort (200,000 lists of up to 2,000 entries, many equal depths, depths
  of 16 bits and beyond: the original's stack overflow caught and its guard page put back, so the lists it recurses on
  for ever must be the ones `SortResult::Endless` names); the pool and the list (300 scenes of up to 2,600 items: the
  allocations, the list's limit, the pool's counters); `TerrainOutcode` (a million points and scales, on one thread:
  it reads its camera through a global). The comparisons of routines with no global state run on up to 8 threads.
  Without the game the cases pass with a message. Deliberate faults (a cofactor of the inverse, the vertex
  functions' near outcode, the scale's z, the clipper's y side, the sort's pivot not cut to 16 bits) fail them with
  tens of thousands to millions of differences.
