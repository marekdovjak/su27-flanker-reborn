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
384 frames, `frame-replay-*`: `frames.md` "frame-replay"). The scene's 2D overlay is drawn by it item by item
(M4 step 9; "The 2D overlay"). **Planned**: the sky, the ground and the models that make the draw items (steps 7, 8),
classic smooth (M6f).

## Scope

Owns: `src/render/classic/`: the rasteriser (its target, drawing state and routines, what it does where the original
fails), the camera, the transforms, the clipper, the draw list, and the frame presenter. Does not own: the pose math
under the pipeline (`core.md` "The pose math", the camera's inverse included), the GL layer under the presenter
(`render-gl.md`), the palette and what a frame index shows, the pictures' and fonts' formats (`pictures.md`), the
window (`platform.md`), the views that place the camera and the time of day that gives it the sun (`architecture.md`,
`models.md`), what the scene draws and in which order (planned with `scene`), the frames' files and their comparison
(`frames.md`).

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
- `src/render/classic/OverlayDraw.h`, `src/render/classic/OverlayDraw.cpp` — the scene's 2D overlay drawn.
- `src/render/classic/FramePresenter.h`, `src/render/classic/FramePresenter.cpp` — an 8-bit picture drawn through its
  palette, into the window or read back.
- `src/render/classic/CMakeLists.txt` — the target: portable, the presenter only with the app (`build.md`).
- `tests/unit/render/` — the rasteriser's primitives on small frames, the pipeline on values worked out by hand; every
  platform.
- `tests/unit/fsimcode/RasteriserOriginalTests.cpp`, `tests/unit/fsimcode/PipelineOriginalTests.cpp` — against the
  original's own routines (Windows x86, with the game).

## The rasteriser

`render::classic::Rasteriser`: the original's software driver as one object. The scene (planned) sets its state and
calls its primitives in the original's order; it draws into a target it does not own. The facts below are the
original's behaviour, **verified** 2026-12-19 by the comparison with its routines ("Tests") unless marked.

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
(**verified** 2026-12-20, `scene.md` "Tests").

## The frame presenter

`render::classic::FramePresenter` shows an 8-bit picture as the classic modes show their frame (`architecture.md`
"The renderer and OpenGL"): the frame indices in a one-channel texture, the 256 colours of the frame's palette in a
256 x 1 RGBA texture, both sampled nearest; the fragment shader takes the index (`r * 255`) and reads the palette at
`(index + 0.5) / 256`, exact in `mediump` (the step between two indices is far above its precision). Rows are
uploaded with an unpack alignment of 1, so any width works (textures of any size are allowed in ES 2.0 when they
clamp and have no mipmaps, as these). Built only with the app (it needs `render_gl`).

- `draw` clears the window's area and draws the picture scaled to fit with its shape kept, centred, by a whole factor
  when the area holds it at least once (every pixel of the picture as many of the window as the next).
- `capture` draws the picture at its own size into a texture of a framebuffer of its own and reads it back
  (`glReadPixels`, RGBA, the bottom row first); false when the framebuffer is not complete or GL reports an error.
  The data viewer writes it as its capture (`app.md` "The capture"); `ctest` compares it pixel for pixel with the
  converted picture, which checks the shader's lookup too.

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
| prepare | the view's centre from the corners (`left + width * cornerLeft / (cornerLeft - cornerRight)`, a span of 0 taken as 1; the same down), the half sizes `size / 2 + 1`, the scale: 0x4000 on the wider side, `(narrower << 14) / wider` on the other, z `(narrower << 14) / distance`; its own pose the pose's full inverse (`core.md`, with its slip: the position 0x4000 times too large), and its own transform current |
| setCorners | the corners and the distance (one of 0 or less is -1), then prepare |
| setViewRect | the view's rectangle (left, top, width, height; right and bottom one less than the sums), then prepare |
| setPose | the position and the axes given from the last to the first; its own pose the rigid inverse (`invertRigid`) |
| lookAlong | the axes `core`'s `lookAlong` (axis 2 the direction, flag 1: normalised; axis 1 the up made square to it and normalised, flag 2, else kept; axis 0 their cross product), the position; its own pose the rigid inverse |
| distanceTo | the approximate length (`approxLength3`) from its position, `>> distanceShift`, at most 0x7FFF |
| sphereVisible | a sphere in camera space: -1 when its centre plus radius is not ahead or it lies beyond the view widened by 1.5 radii (the sides from `scale.z * z / scale.x or y`), else 0 when it lies farther than 0.75 radii + 1, else 0x1F |
| sphereInView | a sphere of the current transform's frame: its radius shortened by the transform's extra shift, its centre through the scaled pose (16 bits), -1 beyond the view widened by a radius, else 0 or 0x1F by the scaled radius (1.25 of it + 1) |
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
is dropped (count 0), and the result says why (`ClipStatus`): **the caller logs the first of each kind** (planned with
the frames, M4 step 7). The side codes running into the three corners are kept byte for byte (the clipper keeps that
part of the original's working memory as bytes); only past it is the polygon dropped. A loop is told by a bound on the
walk's rounds (32 per corner and 64, far above what a polygon that ends takes). A division fault stops the polygon too,
with the points written before it; in the original it raises the CPU's exception, caught only around the terrain's
levels (`map.md`, M4 step 7).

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
  pixel, a model, smoke (what each draws: **planned** with the rasteriser and the steps that make them, M4 steps 3, 7
  and 8).

## Tests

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
  allocations, the list's limit, the pool's counters). The comparisons of routines with no global state run on up to
  8 threads. Without the game the cases pass with a message. Deliberate faults (a cofactor of the inverse, the vertex
  functions' near outcode, the scale's z, the clipper's y side, the sort's pivot not cut to 16 bits) fail them with
  tens of thousands to millions of differences.
