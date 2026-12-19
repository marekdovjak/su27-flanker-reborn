# render/classic

## Overview

The classic renderer (`architecture.md` "The renderer and OpenGL"): the original's software rasteriser, its 8-bit
target and every routine its software driver draws with, and beside it the frame presenter, which shows an 8-bit
picture through its palette in GL. Planned: the camera and the 3D pipeline (M4 step 6), the sky, the ground and the
models (steps 7, 8), the 2D overlay (step 9), classic smooth (M6f). State (M4 step 3): the rasteriser draws the same
pixels as the original's own routines (**verified** 2026-12-19 over about 17 million random calls, "Tests"); its
check on the recorded primitives of the reference frames (`frame-replay-*`) waits for M4 step 2's frames.

## Scope

Owns: `src/render/classic/`: the rasteriser (its target, drawing state and routines, what it does where the original
fails) and the frame presenter. Does not own: the GL layer under the presenter (`render-gl.md`), the palette and what a
frame index shows, the pictures' and fonts' formats (`pictures.md`), the window (`platform.md`), what the scene draws
and in which order (planned with `scene`), the frames' files and their comparison (planned with M4 step 1).

## Key Files

- `src/render/classic/Rasteriser.h` — the target, the drawing state, the primitives, the anomalies.
- `src/render/classic/Rasteriser.cpp` — the state, the pixels, the lines, the clip rectangle.
- `src/render/classic/RasteriserFill.cpp` — the polygon: its edges, rows and spans in the six fill modes.
- `src/render/classic/RasteriserBlit.cpp` — the symbols, the text, the pictures.
- `src/render/classic/RasteriserMath.h` — the 16-bit register arithmetic through `core`'s x86 layer.
- `src/render/classic/FramePresenter.h`, `src/render/classic/FramePresenter.cpp` — an 8-bit picture drawn through its
  palette, into the window or read back.
- `src/render/classic/CMakeLists.txt` — the target: portable, the presenter only with the app (`build.md`).
- `tests/unit/render/RasteriserTests.cpp` — the primitives on small frames; every platform.
- `tests/unit/fsimcode/RasteriserOriginalTests.cpp` — against the original's own routines (Windows x86, with the game).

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
Deliberate deviations, none of which a picture of the game shows (recommended 2026-12-19, not yet decided by Marek,
`decisions.md`):

| The original | Here |
|---|---|
| writes past its frame (a clip rectangle beyond the target, the polygon's slip, an x taken unsigned) | the bytes inside the target written as the original writes them, the others dropped |
| a 16-bit division faults (an edge whose rows wrap, a clip with wrapped differences) | the polygon or the line dropped |
| loops 2^32 times: a span of 0 or fewer pixels, a row of a line whose length wraps, a polygon's edge list without edges | the polygon or the line stopped there |
| a line's clip that never ends (ends past ±32,767 with the centre) | given up after `kMaxClipRounds` rounds |
| keeps a polygon's edges on its stack without a bound | at most `kMaxCorners` corners |
| reads past a symbol, a font, a picture or a text (a clip rectangle inverted across x makes a row of 65,535 pixels) | the bytes past those given read as 0 |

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
- **Planned** (with M4 step 2's reference frames): `frame-replay-*`, each reference frame's recorded primitives drawn
  by this rasteriser, equal to the original's 3D world pixel for pixel.
