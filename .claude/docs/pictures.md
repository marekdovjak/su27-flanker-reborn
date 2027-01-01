# The palette, the pictures and the fonts

## Overview

The game's 8-bit picture and what it is drawn from: the game's palette (236 colours in `FSIM.LBB`), the start picture
`SU27.PCX` with its own palette, and the `*.IMG` pictures (the cockpit's `sw00.img`..`sw07.img` in the game folder,
`htan.img` and `sun.img` in `FS.LBB`) whose colours are mapped to the game's palette as the original maps them, and
the fonts (`*.fnt` in `FS.LBB`) the original draws its text with. State (M2 step 3): `data` reads the palette, decodes
the PCX picture, reads the pictures in their three forms and maps their colours, and converts the fonts into the form
the original draws from, the same as the original's own routines (**verified** 2026-12-19, the x86 tests below).
The data viewer shows them (`app.md` "The data viewer"); the start picture and the cockpit's picture equal the
original's 8-bit frame (**verified** 2026-12-19, below).

## Scope

Owns: the game's palette and the frame's indices, the nearest colour, the cockpit's light as far as the mapping uses it,
the PCX picture, the `*.IMG` format and the mapping, the `*.fnt` format and its conversion; the PNG this program
writes. Does not own: where a file
is found (`lbb.md`), `FSIM.LBB` as a PE file (`data.md` "FSIM.LBB as data"), drawing a picture into a frame and showing
it (`architecture.md` "The renderer and OpenGL"; the viewer: `app.md`), drawing a text with a font
(`render-classic.md` "Symbols and text"), where the overlay draws the cockpit's pictures and its texts (`scene.md`
"The 2D overlay"), the time of day that sets the day's colours and the cockpit's light (`sim.md` "The time of day"),
the frame's palette with its fade and glare (`scene.md` "The palette").

## Key Files

- `src/data/Palette.h`, `src/data/Palette.cpp` — the game's palette from `FSIM.LBB`, the nearest colour, a
  picture's colour with the cockpit's light.
- `src/data/Pcx.h`, `src/data/Pcx.cpp` — the PCX picture: its head, runs and palette.
- `src/data/Picture.h`, `src/data/Picture.cpp` — the `*.IMG` pictures: the head, the forms, the mapping, the pixels.
- `src/data/Font.h`, `src/data/Font.cpp` — the `*.fnt` fonts: their two forms, the conversion, a glyph's pixel.
- `src/data/Png.h`, `src/data/Png.cpp` — a picture written as a PNG (the report key's, `app.md`).
- `tests/unit/data/ProgramFilesTests.cpp` — a PNG written and read back by the test's own reader; every platform.
- `tests/unit/data/PictureTests.cpp` — palettes and pictures written by the test, whole and damaged; every platform.
- `tests/unit/data/PictureGameTests.cpp` — the game's palette and pictures (the desktop, with the game).
- `tests/unit/fsimcode/PicturesOriginalTests.cpp` — against the original's own routines (Windows x86, with the game).
- `tests/unit/data/FontTests.cpp` — fonts written by the test, whole and damaged; every platform.
- `tests/unit/data/FontGameTests.cpp` — the game's fonts (the desktop, with the game).
- `tests/unit/fsimcode/FontsOriginalTests.cpp` — against the original's conversion (Windows x86, with the game).
- `src/scene/GlyphTrace.h`, `src/scene/GlyphTrace.cpp` — the glyphs traced: a glyph's bitmap, its outline as triangles.
- `tests/unit/scene/GlyphTraceTests.cpp`, `tests/unit/scene/GlyphFit.h` — glyphs made by the test traced, every platform.
- `tests/unit/scene/GlyphTraceGameTests.cpp` — every glyph of the game's fonts and the HUD's symbols traced (the
  desktop, with the game).

## The frame and the game's palette

The original draws into an 8-bit frame of 640 x 480 whose 256 colours are the Windows palette's: entries 0..9 and
246..255 are the system's, 10..245 the game's 236 colours (**read**). A colour of the game *n* is the frame's index
`10 + n` (`kGameColourBase`, the value the original sets at its start). The system's entries hold Windows' twenty
static colours (0: black, 7: 192, 192, 192, 255: white, ...; **verified** 2026-12-19, the palette of the original's
frame by day and at its start); the original draws far things with 0 and 7. `systemColour` gives them,
`GamePalette::frameColour` a frame index's colour (the game's or the system's), `GamePalette::framePalette` all 256:
the frame's palette while the game's colours are shown (by day the frame's 10..245 equal the table below, the day's
colours 170..245 set by the time of day, **verified** 2026-12-19).

The 236 colours are a table of `FSIM.LBB` (3 bytes each, R, G, B, 8 bits a component), read at its place
(**verified** 2026-12-19: the original's nearest colour reads them there, the x86 test):

| What | Address in SCE 1.5 | Read by |
|---|---|---|
| the game's 236 colours | `0x47E380` | `readGamePalette` |
| the count of colours the nearest colour looks at (32 bits) | `0x462418` | `readGamePalette` |
| the cockpit's kept colours, 7 of 16 bytes (R, G, B as 32 bits, the index, 3 unused) | `0x4632A0` | `readGamePalette` |

Colours 160..235 are the day's colours: the time of day replaces them, interpolated between its keys (files
`c0000.bin`..., read by `data`: `models.md` "The time of day"; the interpolation: `sim.md` "The time of day"). The count of SCE 1.5 is 160 (**verified** 2026-12-19, the file
holds it and only the nearest colour reads it): a picture is never mapped to a day's colour. The map and the clock
have a palette of their own, made in code by the original (`data.md` "FSIM.LBB as data", `scene.md` "The map and the clock").

## The nearest colour

The original's (**verified** 2026-12-19, every colour it tells apart): the components are cut to their bits 2..7
(`& 0xFC`, so the low 2 bits and all above bit 7 are ignored), and so are the palette's; the game's first *count*
colours are searched in order for the least sum of the three differences; a sum of 0 returns at once, otherwise the
first of the least sum wins. The result is a colour of the game (from 0).

## The cockpit's light

The cockpit's pictures are mapped again when the cockpit's light changes with the time of day (**read**; the light's
times: `sim.md` "The time of day", the pictures mapped: `scene.md` "The cockpit's pictures"): the light is a brightness (`0x4000` full, `0x2000` at night) and a count of kept colours (7
for the five cockpit pictures, 1 for the ADI's tape `htan.img`, 0 otherwise, also for every first mapping). A
picture's colour with the light (`pictureColour`, **verified** 2026-12-19): with a count of 0 the nearest colour of
the RGB; otherwise an RGB equal to one of the first *count* kept colours (compared as 32-bit values) gives that kept
colour's index, any other is darkened component by component (`brightness * c` in 32 bits, shifted right by 14
arithmetically) unless the brightness is full, then the nearest colour.

By day the cockpit's light is full with 7 kept colours (`kCockpitDayLight`; `kAdiTapeDayLight` with 1 for
`htan.img`), and the frame shows the cockpit's picture so mapped (**verified** 2026-12-19 for `SW00.IMG` in the view
straight ahead: every one of its pixels that no instrument covers has the frame index of its first mapping mapped
again with that light; the first mapping alone differs in 18,627 of them). The kept colours' frame indices lie among
the day's colours (225..229 in that frame), so their RGB in the frame is the time of day's, not `FSIM.LBB`'s table's.
In that view `SW00.IMG` lies with its hot spot (0, 53) at the frame's top left (**verified** 2026-12-19); the other
seven are the cockpit's other pans and the set with the mirrors (`SW03.IMG` to `SW07.IMG`, its front `SW05.IMG`
640×801; **verified** 2026-12-24 by the recordings with the mirrors on: `scene.md` "The mirrors").

## The PCX picture

`SU27.PCX`, the picture the simulator shows as it starts (**read**), is a ZSoft PCX file. The original reads (and
`PcxPicture` reads as it does):

- the head of 128 bytes; it needs 8 bits per pixel (byte 3) and nothing else of it but the lines, from the top (bytes
  6..7) to the bottom (10..11) inclusive, and the bytes per line (66..67) as the width. `SU27.PCX` is 640 x 480
  (**verified** 2026-12-19).
- the pixels from byte 128 on, `width x lines` of them, a byte at a time: a byte with its two high bits set is a count
  (its low 6 bits) and the next byte is written that many times, a count of 0 once; any other byte is itself. A run
  goes on across the end of a line. The original stops at the file's end.
- the palette right after the pixels: a marker byte (`0x0C` in `SU27.PCX`; the original does not look at it), then 256
  colours of 3 bytes. Fewer than 769 bytes there: the picture is not shown.

The original refuses only a file shorter than the head, not of 8 bits, or cut in its runs or its palette. `PcxPicture`
also refuses no lines or no bytes per line (`NoPixels`) and a buffer smaller than the picture (the original's is
640 x 480 and it writes past it).

How it is shown (**read**): the frame's index is the pixel + 10 in a byte (`pcxFrameIndex`), and the frame's colours
10..245 are the picture's own colours 0..235 (its colours 236..255 are not shown; a pixel of 246..255 would land on
the system's 0..9). So its colours are not mapped to the game's palette: the palette is replaced while it is shown.
The pixels of `SU27.PCX` are all below 236 (**verified** 2026-12-19). **Verified** 2026-12-19 against the original's
8-bit frame as it starts, once the picture has dissolved in: every one of the 307,200 pixels is the decoded pixel + 10,
the frame's colours 10..245 are the picture's 0..235 and its others the system's (`pcxFramePalette`); the data
viewer's capture has the same colour in every pixel.

## The `*.IMG` pictures

**Read**, and **verified** 2026-12-19 on every picture of SCE 1.5 (the size of each by the original's own routine,
the mapping byte for byte, the x86 test). The cockpit draws five of them, `sw00.img`..`sw04.img` (the name in
`FSIM.LBB` with its digits counted up; **read**), at their hot spots from the cockpit's offset (`scene.md` "The
cockpit's items"); with the rear-view mirrors on, `sw03.img`..`sw07.img` in their place (`scene.md` "The mirrors"). All little-endian:

| Offset | Size | Field |
|---|---|---|
| 0 | 2 | the kind: `0x49` (`I`) in the low byte, the form (0, 1, 2) in the high byte |
| 2 | 2 | the width |
| 4 | 2 | the height |
| 6 | 2 | forms 1 and 2: the hot spot's x (signed): the point of the picture at the place it is drawn at |
| 8 | 2 | forms 1 and 2: the hot spot's y (signed) |
| 10 | 2 | forms 1 and 2: the count of colours (signed) |
| 12 | 4 each | forms 1 and 2: the colours: the picture's own index, R, G, B |

Then by the form:

| Form | Kind | After the head | Its size |
|---|---|---|---|
| 0 | `0x0049` | width x height frame indices from byte 6 (no hot spot, no colours) | `w * h + 6` |
| 1 | `0x0149` | width x height pixels, row after row | `w * h + 12 + 4n` |
| 2 | `0x0249` | height + 1 offsets of 32 bits from the picture's start: each row's, then the picture's size; a row is a count of runs (16 bits), each run a gap of transparent pixels (16 bits), a length (16 bits) and that many pixels | the last offset |

The original's drawing takes only `I` pictures and draws none with 256 colours or more; it cuts the runs at the
picture's width. A cockpit picture whose size by its head is not its file's size is the original's fatal error 5
(**read**). In SCE 1.5 every picture's size is its file's; the cockpit's eight and `sun.img` are form 2, `htan.img`
form 1; none is form 0 (**verified** 2026-12-19).

`Picture::open` takes the picture's bytes (a copy the caller owns: the mapping changes them) and refuses with a reason
(`PictureError`): no head for its form, no `I`, a form above 2, a count of colours below 0 or above 255, colours,
pixels or offsets past the bytes, and in form 2 a row outside the picture's size (its offset inside the table of
offsets or past the size, a run past it), a count of runs of `0x8000` or more (the drawing counts them in 16 signed
bits) or a run longer than `0x8000` (the mapping walks a run in 16 signed bits: a longer one would be left as it is
and the next runs read from its pixels). Bytes after the picture's size are not its own. `expand` writes the pixels
into a buffer of width x height, form 2's gaps left as they were and marked in an optional second buffer.

### The mapping of the colours

What the original does to a picture as it loads it (`remap`; **verified** 2026-12-19), in place: nothing for form 0;
otherwise a table of 256 indices, all 0; for each colour record in order, its RGB's colour with the light
(`pictureColour`) + 10 goes into the table at the record's index, and the record's index becomes that table entry;
then every pixel (form 1 all of them, form 2 the pixels of every run of every row) becomes the table's entry at its
value. So a pixel whose index no record names becomes 0, and of two records with one index the last wins. Mapped again
(the cockpit's light), the records' indices are the frame's from the first mapping, so the pixels follow them: the
result depends on the mapping before, as in the original; `remap` on the mapped picture gives the same.

## The fonts

The original draws its text with bitmap fonts of 256 glyphs, one per byte of a text, all of one width and height.
`FS.LBB` holds five (**verified** 2026-12-19):

| File | Form | Glyphs | Bytes | Loaded by the original (**read**) |
|---|---|---|---|---|
| `fint8x16.fnt` | drawing | 8 x 16 | 4102 | at the start, the western font: the radio's messages at the top, the status line at the bottom; a missing one is fatal error 5 |
| `font8x16.fnt` | older | 8 x 16 | 4099 | as the drawing starts: the large text (the HUD's) |
| `font8x8.fnt` | older | 8 x 8 | 2051 | as the drawing starts: the text's default (the cockpit, the map, the views) |
| `fint8x8.fnt` | drawing | 8 x 8 | 2054 | never: `FSIM.LBB` does not name it |
| `font6x8.fnt` | drawing | 6 x 8 | 2054 | never: `FSIM.LBB` does not name it |

A font is read as any data file (`lbb.md` "Finding a game file") and converted at once into the form its text is drawn
from; `kWesternFontName`, `kFont8x8Name` and `kFont8x16Name` (`Font.h`) are the names it loads. The overlay reads
the three names from `FSIM.LBB` and keeps the converted fonts (`scene.md` "The 2D overlay": the HUD's numbers and
letters in `font8x16.fnt`, its tape's and pitch's in `font8x8.fnt`, the status line in `fint8x16.fnt`).

### The two forms

All little-endian. **Read**, and **verified** 2026-12-19 on every font of SCE 1.5 and on thousands made by the test
(the original's conversion, byte for byte, the x86 test).

The **drawing form** (byte 0 not 0):

| Offset | Size | Field |
|---|---|---|
| 0 | 2 | the kind: 1 in the game's fonts; the conversion does not look past byte 0, the text drawing not at all |
| 2 | 2 | the width of a glyph in pixels (unsigned) |
| 4 | 2 | the height in rows (unsigned) |
| 6 | | the 256 glyphs one after another, glyph *c* at `6 + c * height * rowBytes`; a glyph's rows top to bottom, each `rowBytes = (width + 7) / 8` bytes |

The **older form** (byte 0 is 0): the height as 16 bits **signed** at byte 1, then the rows: row *r* is 256 bytes, the
byte of glyph *c* at `3 + c + 256 * r`. Its glyphs are 8 pixels wide.

In the file a row's leftmost pixel is the high bit of its first byte (**read**; the game's glyphs read so are letters).

### The conversion

What the original does to a font file as it loads it (`Font::convert` writes the same bytes into the caller's buffer):

- Byte 0 is 0 and the size is `height * 256 + 3` (the height signed, so a negative one fits no file): the older form. A
  new block of the file's size + 3 gets the head {1 (16 bits), 8, the height} and the glyphs transposed (glyph after
  glyph, row after row), every byte's bits reversed; the file is freed.
- Byte 0 is not 0 and the size is `(height * rowBytes << 8) + 6`, computed in 32 bits: the drawing form. Every byte
  from 6 on has its bits reversed, in place; the head stays as it is.
- Any other: the file is freed, no font (for the western font, fatal error 5).

So in the converted font a row's leftmost pixel is bit 0 of its first byte, pixel *x* bit `x % 8` of byte `x / 8`
(`fontPixel`): the text drawing blits a row as little-endian words (**read**). The bits past the width are never shown;
in the game's fonts they are 0 (**verified** 2026-12-19).

`Font::open` takes the file's bytes and refuses what the original refuses (`FontError::WrongSize`), and more, since the
original takes these and then draws from bytes the font does not have:

| Error | When | The original |
|---|---|---|
| `NoHead` | fewer than 3 bytes, or fewer than 6 with byte 0 not 0 | reads its head past the file; no size fits, so no font |
| `Empty` | a height of 0, or a width of 0 (the older form's 3 bytes, the drawing form's 6) | takes it; its text drawing divides by the width |
| `WrongSize` | also a drawing form whose 32-bit size wraps to the file's (a width of 65,529 or more with a height of 2,048 fits 6 bytes) | takes it and draws from past its end |

None of the game's fonts is refused; nothing else changes what a font gives.

## The glyphs traced

For the modern renderer (`render-modern.md` "The overlay") the fonts' characters and the HUD's symbols are drawn as
outlines, not pixels. `fontGlyph` takes a converted font's character, `symbolGlyph` a symbol's bitmap and its hot spot
(`render-classic.md` "Symbols and text") into a `GlyphBitmap` (at most 512 on a side: the HUD's heading ticks are 394
wide), `colourGlyph` the pixels of one colour in a box of a picture (a cockpit lamp's shape); `GlyphTracer::trace` makes its outline as triangles, the pixels' centres at the integers, y down. The method is
the remastered shim's `glyph.cpp` (MIT, by the same author), ported without the Windows GDI and without the standard
library's containers (fixed arrays, on the heap): the glyph split into the parts whose pixels hang together; a part
with a full 2 x 2 block of pixels (a letter's stroke, an arrow) an area, its outline followed along the pixels' edges,
its stairs made slopes and its corners kept, filled; any other part (a scale, a circle, a tick) a line followed from
pixel to pixel, straightened where it is meant straight, a pixel wide as the original's lines. A lone pixel is its
square; a level or upright edge stays on the pixel's edge.

Each outline lies within a pixel of its bitmap both ways: every point of the triangles within a pixel's distance of a
set pixel's square, every set pixel's centre within a pixel of the triangles (`tests/unit/scene/GlyphFit.h`).
**Verified** 2026-12-20 on all five fonts' 256 characters and the HUD layout's 19 glyphs: the farthest outline point
0.96 pixel from its bitmap (`font6x8`), 0.58 in the others and 0.84 in the HUD's; the farthest pixel 0.71.

**The straight strokes** (`GlyphTracer::takeStrokes`, for `render-modern.md` "A symbol's straight strokes as lines"): the parts of a glyph
that are nothing but straight lines a pixel wide are taken out of its bitmap and given as lines. Such a part is either
level and upright runs of at least 4 pixels that meet (a scale's tick, one end free and the other within a run, at least 3), or one
slanted line the tracer makes straight. Shorter runs are the stairs of a slope, a curve or a letter, and a part with them stays whole.
Where two strokes meet, one ends within the other, so no edge is drawn twice. **Verified** 2027-01-01 on the HUD layout's 19 glyphs: the strokes
and what is left, traced, within a pixel of the bitmap both ways.

## PNG

This program's own pictures for people (the report key's, `app.md` "The report key") are PNGs, written by `data`'s
portable `writePng` (no library: `build.md`'s third-party code stays SDL3 and doctest): 8-bit RGB (colour type 2), no
interlace, one `IDAT` whose zlib stream (`0x78 0x01`) holds the rows, each with filter 0, in stored deflate blocks of
at most 65,535 bytes, then its Adler-32; every chunk's CRC-32 (`crc32`, the polynomial `0xEDB88320`). Not compressed
(the size is `pngSize`: about 3 bytes a pixel, 2.7 MB at 1280 x 720): quick to write and simple to check; every viewer
reads it.

## Tests

- `tests/unit/data/PictureTests.cpp` (every platform, Symbian with A and B included): the palette read from a PE file
  written by the test (its three places as three sections), counts of 0, 237 and -1 refused, a section cut short; the
  frame's colours; the nearest colour (the low bits and those above bit 7 ignored, the sum of the differences, the
  first of equal ones, the count, an exact colour later than a near one); the system's colours and the frame's
  palette; the picture's colour with kept colours and
  brightness; a PCX picture written by the test (runs across a line's end, a count of 0, its palette, the frame
  index, the frame's palette while it is shown) and damaged ones (a short head, 4 bits, no lines, no bytes per line, cut in a byte and in a run, the palette
  a byte short, a buffer too small, not open); pictures of the three forms written by the test, their heads, pixels
  and gaps (a run past the width cut), the mapping (form 0 untouched, an unnamed index, an index named twice, a second
  mapping with a darker light, form 2's runs only) and damaged ones (heads cut, no `I`, form 3, colours -1 and 256, a
  size the bytes cannot hold, cut in the colours, the pixels and the offsets, rows inside the table and past the end,
  a count of runs cut, a run past the size, a run of `0x8001`, a count of runs of `0x8000`).
- `tests/unit/data/ProgramFilesTests.cpp` "a picture written as a PNG and read back" (every platform): 200 x 120
  (two stored blocks) read back by the test's own reader (the signature, every chunk's CRC, IHDR, the blocks'
  lengths and their complements, filter 0, the Adler-32) the same pixels; CRC-32's check value of "123456789"; an
  output a byte short, an empty picture and too few pixels write nothing.
- `tests/unit/data/PictureGameTests.cpp` (the desktop, with `REBORN_GAME_DIR`; without it the cases pass with a
  message): the palette of the player's `FSIM.LBB` (the count 160, the kept colours' indices); `SU27.PCX` decodes,
  640 x 480, every pixel below 236; `SW00.IMG`..`SW07.IMG` and every `*.img` of the four libraries (`htan.img`,
  `sun.img`) open with their files' sizes and map into the nearest colours' frame indices (10..169); no other file of
  the libraries reads as a picture.
- `tests/unit/fsimcode/PicturesOriginalTests.cpp` (Windows x86 with MSVC and the game folder, as `core.md` "Tests"):
  the player's `FSIM.LBB` mapped into the test, its frame index of colour 0 set to 10, the cockpit's brightness and
  count of kept colours set before each call; the original's nearest colour against `nearestColour` for every colour
  it tells apart (64^3, random low and high bits) and the game's own 236; its cockpit colour against `pictureColour`
  for the cockpit's lights from night to day with 7 and 1 kept colours, the first mapping's and 200 random ones (5.3
  million calls); its size of a picture for every picture of the game; its mapping of every picture of the game and of
  300 random pictures of form 1 made by the test (indices repeated and unnamed, kept colours among the RGBs), each
  mapped with the first light and then with every cockpit light in turn, byte for byte. About 7 s in Release. A
  deliberate fault (the last of equal sums winning) fails every case.
- `tests/unit/data/FontTests.cpp` (every platform, Symbian with A and B included): bits reversed; the older form
  transposed under its head {1, 8, height}, a glyph's pixels from the file's high bit; the drawing form 12 and 6 pixels
  wide, its head kept, each byte reversed, pixels past the width and the bytes; damaged ones (0..2 bytes, the drawing
  form's head cut, either form a byte short and long, a negative height, no rows, no columns, the wrapped head, a
  drawing form's size with byte 0 of 0, a buffer a byte short, not open, an open that failed after one that did not).
- `tests/unit/data/FontGameTests.cpp` (the desktop, with `REBORN_GAME_DIR`): the five fonts of `FS.LBB` open in their
  forms and sizes and convert (the space empty, every letter and digit drawn, no bit past the width); no other file
  of the four libraries reads as a font; the three names the original loads are found in `FS.LBB` by the lookup.
- `tests/unit/fsimcode/FontsOriginalTests.cpp` (Windows x86 with MSVC and the game folder): the original's conversion
  run from the player's `FSIM.LBB`, its operator new and delete pointed at the test's allocator; every font of the
  game, 3,000 files made by the test (both forms whole, sizes a few bytes off, the forms' byte 0 swapped, random
  bytes), every size up to 8 bytes, and the files it takes but `data` refuses (no rows, no columns, the wrapped heads,
  one of 2 MB); the same refusals, the same bytes of every converted font, and the file freed where the original
  frees it. A deliberate fault (the older form's glyphs not transposed) fails it.
- `tests/unit/scene/GlyphTraceTests.cpp` (every platform, Symbian with A and B included): an empty glyph, one too
  large refused, a lone pixel two triangles, a rectangle exactly its area, a staired diagonal, lines a pixel wide, a
  circle, each within a pixel both ways; a scale's strokes and where they end, a slanted one, and what is no stroke
  left in the glyph; a glyph's bitmap from a converted font, from a symbol and from a picture's
  pixels of one colour.
- `tests/unit/scene/GlyphTraceGameTests.cpp` (the desktop, with `REBORN_GAME_DIR`; without it the cases pass with a
  message): every character of the five fonts and every glyph of the HUD's layout traced, each within a pixel both
  ways (above), the HUD's with their strokes taken out too, and which of them are strokes alone.
