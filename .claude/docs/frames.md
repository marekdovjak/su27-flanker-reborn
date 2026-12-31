# The recorded frames

## Overview

The picture's measurement, as the state trace is the simulation's (`trace.md`): a frame of the picture written as a
file of this project's own, by the recorder of the references (the original, M4 step 2) and by this program (M4
step 7; also the report key's frame, `app.md` "The report key"), and compared by `tools/frame-diff`, which counts the pixels that differ beyond the noise of the reference's
two runs and names the first input or 2D primitive that differs. A frame's file is an 8-bit BMP any viewer shows (the
final picture and its 256 colours), followed by this project's own part in versioned, tagged blocks: the picture's
inputs, the 3D world's picture before the cockpit and the HUD, the 2D primitives the scene gave the rasteriser. A
manifest per flight names its frames. State: version 1 specified here; the writer, the reader, the comparison and the
manifest in `data`; `tools/frame-diff` with its ctest cases (M4 step 1); the inputs and the primitives' kinds as the
recorder of the references writes them, the references recorded and accepted (M4 step 2, `verification.md` "The
reference frames"); `tools/frame-replay`, which draws a frame's primitives again with this program's rasteriser: every
reference frame gives the original's 3D world and its final picture pixel for pixel (M4 step 3, "frame-replay"). The
references record all three pictures'
parts (`decisions.md` 2026-12-19): the final picture, the 3D world's and the primitives; the format keeps the last two
optional so that a frame of the data viewer or of a later stage can leave them out.

## Scope

Owns: the frame's file and its versions, the inputs' names of version 1, the manifest, the rules of the comparison,
`tools/frame-diff`, `tools/frame-replay` (what a frame's primitives draw again, how its items name the game's
symbols, fonts and pictures). Does not own: which flights and steps are recorded and how (`verification.md` "Frames", "Recording a reference"), the frame's palette and the game's colours (`pictures.md`), what the
primitives' fields mean to the rasteriser (`render-classic.md`, M4 step 3), the build of the tool (`build.md`), the
value types and names shared with the trace (`trace.md`).

## Key Files

- `src/data/Frame.h`, `src/data/Frame.cpp` — the BMP's and the frame part's records, `readBmp8`, `readBmpRgb` and
  `writeBmp8`,
  `FrameWriter` (into a `TraceSink`) with `FrameInputs` and `FrameValues`, `FrameReader` and `FrameItemCursor`.
- `src/data/FrameCompare.h`, `src/data/FrameCompare.cpp` — the mask, `compareFramePixels`, `compareFrames` and its
  differences, `compareFrameColours` (a frame against an RGB picture), `compareRgbPictures` (two RGB pictures).
- `src/data/FrameManifest.h`, `src/data/FrameManifest.cpp` — the manifest and a frame's default file name.
- `tools/frame-diff/` — the program `frame-diff` and its target.
- `tools/frame-replay/` — the program `frame-replay` and its target: a frame's primitives drawn again by
  `render/classic`'s rasteriser and compared.
- `tests/tools/FrameReplay.cmake` — a reference flight's frames, both runs, replayed (the `ctest` tests
  `frame-replay-<flight>`).
- `tests/unit/data/FrameTests.cpp`, `tests/unit/data/FrameCompareTests.cpp` — the format, the manifest and the
  comparison on frames the tests write; every platform.
- `tests/unit/data/FrameSample.h` — the made-up frame the tests write, with its variations.
- `tests/tools/FrameSamples.cpp` — `reborn_frame_samples`, the frames, masks and manifests of `frame-diff`'s and
  `frame-replay`'s ctest cases.

## The file

All numbers little-endian. A **string** is a 16-bit length and that many bytes; a **name** (of a property, an input, a
kind or a field) is 1 to 63 of `A-Z a-z 0-9 . _ -`; a **type** is the trace's (`trace.md` "FLDS: the fields": codes
1..10, `i8` .. `f64`; another code is a later addition, walked past by its size and compared byte by byte).

| Part | Bytes | What it holds |
|---|---|---|
| the BMP's file head | 14 | `BM`, the BMP part's size (where the frame part starts), 0, 0, `1078` (where the rows start) |
| the BMP's info head | 40 | 40, the width, the height (positive: the rows bottom up), 1 plane, 8 bits, no compression, the rows' size, 0, 0, 256 colours, 0 |
| the colours | 1024 | the frame's 256 colours as the picture showed them: blue, green, red, 0 each |
| the rows | stride × height | the final frame's indices, the bottom row first, each row padded to 4 bytes |
| the frame part's head | 12 | `REBORNFR` (8 bytes), the format's version (16 bits; this is version **1**), 16 bits written 0 and not read |
| blocks | | one after another to `END ` |

A width and a height are 1 to 4096 (`kFrameMaxSide`); the original's frame is 640 x 480. The frame of a small
picture (`render-classic.md` "The small picture", 480 x 360) has the final picture and the inputs alone. A viewer shows the final
picture; the rest of the file is this format's.

A block: a tag of 4 bytes, the size of what follows (32 bits), then that many bytes. The blocks of version 1, in their
order:

| Tag | How many | What it holds |
|---|---|---|
| `HEAD` | 1, the first | the flight and the writer: the properties |
| `INPT` | 1, before the rest | the picture's inputs |
| `WRLD` | 0 or 1 | the 3D world's picture: width × height indices, the top row first, no padding |
| `KIND` | 0 or 1, after `WRLD` | the kinds of the 2D primitives and their fields |
| `ITEM` | one per primitive, after `KIND` | a primitive: its kind, its record, its points |
| `END ` | 1, the last | the count of `ITEM` blocks (32 bits), a check |

A block of another tag is walked past by a reader (a later addition), anywhere after `HEAD`. Nothing follows `END `;
a file without it is cut short and refused (a frame is written whole or not at all).

### HEAD: the properties

A 16-bit count, then each property: its key (a name, each key once) and its value (a string). Required: `writer` (the
program that wrote the frame), `flight` (`track` or `mission`), `flight.file`, `mode` (`FM10`, `FM11`, `FM12` or
`FM15`), with the trace's meanings (`trace.md` "HEAD: the properties"). Keys starting `writer.` or `note.` are free and
not compared; any other key is compared.

### INPT: the picture's inputs

A 16-bit count, then each input: its name (each once), its type (8 bits), its size in bytes (8 bits), its value (that
many bytes). At most 256 (`kFrameMaxInputs`). Required: `step` and `picture`, both `u32`. A writer may write more; an
input only one of two frames has is named by `frame-diff` and not compared, and its type is the file's own, so a
recorder that finds another width changes nothing of the format.

The inputs of version 1 as the recorder of the references writes them (M4 step 2; this program from step 5; the types
are those the original keeps):

| Name | Type | What |
|---|---|---|
| `step` | `u32` | the flight's step whose state the picture drew (the trace's step number): the picture drawn after its end, before the next step |
| `picture` | `u32` | the picture's number since the flight's first step ended, from 0 |
| `picture.count` | `u32` | the original's own count of pictures |
| `time.ms`, `time.steps` | `u64`, `i32` | the clock's time of the picture, as the trace's `time.ms`; the steps it reaches (the time of day's) |
| `view` | `u8` | the view: the function key that chooses it (1 the cockpit F1, 2 the outside view F2, ...) |
| `view.left`, `view.top`, `view.right`, `view.bottom` | `i16` | the view's rectangle in the frame, its first and last column and row: the camera's within the clip it was drawn in (`frame-diff --view`; the cockpit view: 0, 0, 639, 127) |
| `view.centre.x`, `view.centre.y`, `view.width`, `view.height` | `i16` | the camera's view on the screen: where the projection puts the axis, its size |
| `camera.position.x`, `.y`, `.z` | `i32` | the camera's place in the world's units |
| `camera.pose.axis0.x` .. `camera.pose.axis2.z` | `i16` | the camera's rotation, as the trace's `pose.*` |
| `camera.scale.x`, `.y`, `.z`, `camera.half.width`, `camera.half.height` | `i16` | the camera space's scale and the half sizes in pixels |
| `camera.corner.left`, `.top`, `.right`, `.bottom`, `.distance` | `i16` | the view's corners as the camera keeps them, at their distance |
| `camera.flags` | `u16` | the camera's flags by the time windows |
| `sun.light`, `ambient`, `sun.direction.x`, `.y`, `.z` | `i16` | the time of day's state the picture drew with |
| `camera.flags.step`, `time_of_day.countdown` | `u32` | the steps' time at the time of day's last refresh, the pictures until the next |
| `sun.fade.level`, `sun.fade.target`, `sun.glare`, `sun.height`, `eye.height` | `i32`, `i16`, `i32`, `i32`, `i32` | the palette's fade and its target, the sun's glare and height, the eye's height |
| `prediction`, `prediction.ms` | `u8`, `i32` | the drawn poses' prediction: on (1) or off (0), and how far ahead it moved them |
| `world.items` | `u32` | how many of the primitives were drawn before the 3D world's picture was taken |

This program writes them all but `picture.count`. The frame it writes beside a capture of classic flat
(`<capture>-frame.bmp`: the final picture and the inputs alone) also lacks `view.centre.*`, `camera.scale.*`,
`camera.half.*` and `world.items`.

### WRLD: the 3D world's picture

The frame as it was right after the 3D world was drawn, before the cockpit, the HUD and the status line: the frame's
size, its palette. The references hold it (`decisions.md` 2026-12-19), so a difference in the final picture is told
apart as the world's or the overlay's. Only the view's rectangle is the world's: outside it the frame holds what the
previous picture left there (its cockpit, its status line), drawn over before the picture is shown, so two runs of
the original differ there (**verified** 2026-12-20); the world's pictures are compared inside the view
(`frame-diff --view`). The original does not clear its frame before a picture: the world's first items (the ground's
and the sky's polygons) paint every pixel of the view, in every reference frame (**verified** 2026-12-20 by
`frame-replay`: no pixel of a view is left as the target held it).

#### Frames without a world

The map F10 and the clock F11 (`scene.md` "The map and the clock"; **verified** 2026-12-22
by `SHIP1_LIVE-map` and `SHIP1_LIVE-clock`): the clock's pictures and the map's that keep the world it drew before
have no world's picture, no camera's inputs (`view.*`, `camera.*` but `camera.flags.step`, `sun.light`, `ambient`,
`sun.direction.*`) and no `world.items`;
their frame is the kept picture copied (`frame.restore`) with the overlay over it. The recorder of the references
writes no `frame.restore`, `frame.clear` or `stamp` at the first picture of either view (its hooks on those calls are
not yet set there), and a `stamp`'s `c` is a buffer's address (noise).

### KIND and ITEM: the 2D primitives

The calls the 3D pipeline (and the overlay) made to the rasteriser, in their order, each with its arguments and the
drawing state it drew with. The format does not fix the kinds: the file names them. `KIND`: a 16-bit count of kinds
(at most 64), then each: its name (each once), its fields (a 16-bit count, then each field's name, type and size),
its point fields (the same). A kind has at most 32 fields and 32 point fields (`kFrameMaxKindFields`); its record and
its point at most 256 bytes (`kFrameMaxRecord`). `ITEM`: the kind (16 bits, its place in `KIND`), the kind's record
(its fields' values one after another, no padding), the count of points (16 bits), the points' records. A kind
without point fields has no points. The size of the block is exactly that.

The kinds of version 1 as the recorder writes them (M4 step 2): the calls the original makes to its software
rasteriser's routines, from the step's end to the present, in their order. Every kind starts with the drawing state:
`target` (`u8`, 1 when the drawing goes into the frame shown, 0 another buffer: a mirror), `centre.x`, `centre.y`
(`i16`, the view centre every point is relative to), `clip.left` .. `clip.bottom` (`i16`, the clip rectangle,
inclusive, in the frame's pixels). Then:

| Kind | Its own fields | Points |
|---|---|---|
| `polygon` | `colour`, `colour2`, `fill` (`u8`: the fill mode), `pattern` (`u64`: the pattern's 8 bytes, the first lowest) | `x`, `y` (`i16`) |
| `line` | `colour` (`u8`), `x1`, `y1`, `x2`, `y2` (`i32`): the clipped line, both ends drawn | |
| `line.unclipped` | the same: the line without clipping, called by itself | |
| `pixel` | `colour` (`u8`), `x`, `y` (`i32`) | |
| `symbol` | `colour`, `bitmap_mode` (`u8`), `x`, `y` (`i32`), `width`, `height`, `hot.x`, `hot.y`, `row_bytes` (`i16`), `bits.hash` (`u32`, FNV-1a of its rows) | |
| `text` | `colour`, `bitmap_mode` (`u8`), `x`, `y`, `count` (`i32`), `font` (`u8`: 1 the 8 x 8 font, 2 the 8 x 16, 3 the status line's, 0 another), `font.height` (`i16`), `font.hash` (`u32`) | `c` (`u8`): the characters |
| `picture` | `x`, `y` (`i32`), `head` (`u16`: the picture's kind and form), `width`, `height` (`i16`), `size`, `hash` (`u32`: FNV-1a of its bytes) | |
| `frame.restore` | `hash` (`u32`): the frame copied in whole from a buffer | |
| `frame.clear` | `screen` (`u8`): a buffer cleared, 1 the frame shown | |
| `stamp` | `a`, `b`, `c` (`i32`): the stamp picture copied into the frame | |

A frame of classic smooth would name the smooth driver's kinds after these (`framePrimitiveKinds(true)`,
`render-classic.md` "The primitives recorded"); the program writes none (`--pictures` with classic smooth writes classic
flat's frames beside the smooth pictures), and classic flat's frames do not name them:

| Kind | Its own fields | Points |
|---|---|---|
| `polygon.smooth` | as `polygon`'s | `x`, `y` (`i16`), `c` (`u8`: the corner's engine colour) |
| `polygon.smoke` | as `polygon`'s: the polygon drawn as the smoke's fan | `x`, `y` (`i16`) |
| `polyline` | `colour` (`u8`), `closed` (`i32`): one call, not split into lines | `x`, `y` (`i16`) |
| `marker` | as `pixel`'s: the call's argument, an engine colour to this driver | |
| `point` | as `symbol`'s: a points call's point, drawn as a point 2 pixels wide | |

A symbol, a font or a picture is named by its hash, not given whole: this program finds it in its own data
("frame-replay" says where each of the references' is and what its hash covers). A pixel's
`colour` is the low byte of the call's argument, the only byte the routine writes (**read**; its callers pass a whole
register, whose upper bytes are not the colour's and differ between two runs).

## Versions and how the format grows

The version in the frame part's head is the only one a reader reads (`kFrameVersion`); a frame of another version is
refused with both versions named. What an older reader walks past keeps the version: a property, an input, a field
of a kind (matched by name), a type of a new code, a block of a new tag. A change it cannot walk past (a block's
structure, the meaning of a field, the BMP part) takes a new version.

## Writing and reading

Portable code of `data` (no file of its own; the rules of `.claude/rules/core-code.md`), so the recorder, this
program, its Symbian build and the tests write the same bytes.

- **`FrameWriter`** writes into a `TraceSink` (`trace.md`) as it goes: `begin(head)` (the BMP, the frame part's head,
  `HEAD`, `INPT`; the head is checked first and nothing is written for one the reader would refuse), then optionally
  `writeWorld(pixels)`, then optionally `writeKinds(kinds)` and `writeItem(kind, record, points)` per primitive, then
  `finish()`. The first error stays: every later call returns it. `FrameHeadSpec` gives the size, the final frame's
  indices (top down, no padding), the 256 colours (`FramePalette`, `pictures.md`), the properties and the inputs.
- **`FrameInputs`** collects the inputs: `add(name, type, value)` for an integer (wrapped to its type), `addFloat`,
  `addDouble`, `addBytes` for a type this code does not know; a name twice, a name that is no name or more than 256
  fail and the first failure stays (`ok()`).
- **`FrameValues`** lays a record out from a kind's fields (`layOut`) and sets its values by index (`setInt`,
  `setFloat`, `setDouble`, `setBytes`); its `bytes()` are an item's record, or one point's (a writer puts its points'
  bytes one after another).
- **`FrameReader::open`** takes the file whole as bytes and checks every part before anything is used: a damaged file
  is refused with its reason (`FrameError`) and the byte where its part or block starts, never read out of bounds.
  Then the size, the final frame (`frame()`, `FramePixels::at(x, y)` with y from the top) and its colours, the
  properties, the inputs by index or name, the world (`hasWorld`, `world()`), the kinds (`FrameKind`: its fields by
  index or name) and the items (`items()`, a cursor; `traceValue` a field's value in a record).
- **`readBmp8`** reads any uncompressed 8-bit BMP (top down or bottom up, 1 to 256 colours, a gap before its rows), for
  a mask from an editor; `writeBmp8` writes the frame's BMP part (also a plain picture). **`readBmpRgb`** reads an
  uncompressed BMP of 24 or 32 bits (top down or bottom up): the modern renderer's pictures (`render-modern.md`).

**From another program** (the recorder of the references): compile `src/data/Frame.cpp` and `src/data/Trace.cpp`
with `src/data/Frame.h`, `src/data/Trace.h`, `src/data/Palette.h` and `src/core/Types.h` from this repository (C++20,
nothing else of this project, no other library); give a `TraceSink` of its own (a file); per frame:

```cpp
reborn::data::FrameInputs inputs;
inputs.add("step", reborn::data::TraceType::U32, step);
inputs.add("picture", reborn::data::TraceType::U32, picture);
// ... the inputs of "INPT: the picture's inputs"
reborn::data::FrameHeadSpec head{640, 480, finalPixels, &palette, properties, &inputs};
reborn::data::FrameWriter writer(sink);
writer.begin(head);
writer.writeWorld(worldPixels);
writer.writeKinds(kinds); // FrameKindSpec: a name, its fields, its point fields
reborn::data::FrameValues record;
record.layOut(kinds[0].fields);
record.setInt(0, colour); // ... then the points' records into a buffer
writer.writeItem(0, record.bytes(), points);
writer.finish(); // error() names the first refusal
```

This code's limits: a reader holds 64 kinds and walks the rest from the bytes (a few KB, on Symbian's 64 KB stack
too); `FrameInputs` holds 8 KB.

## The manifest

A flight's frames: a text file, a line per frame; `#` starts a comment; blank lines are skipped. A line is words with
their values, each word at most once:

| Word | Value |
|---|---|
| `step` | the flight's step (required) |
| `view` | a name: the view the frame was drawn in (`outside`, `ship`, ...: the flight's `--view`); none: the view the flight flies in |
| `file` | the frame's file in the manifest's folder; none: `frameFileName`'s, the step in five digits or more and the view after a dash (`00080.bmp`, `00080-outside.bmp`) |
| `random` | for a writer: how many of the drawing's random numbers were drawn before this picture (`scene.md` "The drawing's random numbers"); a frame does not record it |
| `refreshed` | for a writer: the time (in steps) the time of day was last refreshed at before this picture, where the original's refresh fell on another step |
| `pictures` | for a writer: how many pictures the original had drawn by this one (its frame's input `picture`); the slip balls move on by the pictures it drew between the frames, straight between them (`scene.md` "The slip balls") |
| `time` | for a writer: the steps' time this picture shows (its frame's input `time.steps`, which the clock's fast time ran ahead of the steps by the wall clock: `scene.md` "The map and the clock") |

A line of its own, `craters <heading>,...`, gives a writer the flight's craters' headings in the order they are made
(the original leaves what its memory held). `random`, `refreshed` and the craters come from the flight's file in
`tests/frames/` (`verification.md` "M6c's references"), found by `reborn-headless --find-random` (`refreshed` also
from the recorded input `camera.flags.step`); `pictures` and `time` from the recorded frames themselves when the
flight's file says `pictures recorded` or `time recorded` (`tests/tools/FramesUntil.cmake` reads them with
`frame-diff --dump`).

A step and view twice is refused, as a file name with a folder. The same text asks a writer for its frames (the
steps, `reborn --picture-steps`, M4 step 7) and names the frames written. This code's limit: 512 frames.

```
# AIR1's reference frames
step 80
step 80 view outside
step 160 file AIR1-a-00160.bmp
```

## Comparing two frames

`compareFrames(a, b, options, sink)` gives every difference in order to the sink until it says stop, and counts the
pixels; `frame-diff` prints them. A is usually the reference; its **pair** is A's second run, and what the two runs
disagree on is the noise, left out (`verification.md` "Frames").

1. **The properties** but `writer`, `writer.*` and `note.*`, both ways.
2. **The size**: another size is a difference, and the pixels are not compared.
3. **The pixels** of the final frame and, when both hold it, of the 3D world's, each with the mask (a byte per pixel, 0
   left out; `frameMaskRect` sets a rectangle, `frameViewRect` gives the view's from the inputs): a pixel the mask
   leaves out is not compared, nor one where A and its pair differ; the rest are counted, those that differ and the
   first of them (row by row from the top). Counted, never given to the sink; a picture of each pixel's state on
   request.
4. **The palette**: the 256 colours, those where A and its pair differ left out.
5. **The inputs** both name, in A's order: another type is a difference and the value is not compared; where A and
   its pair differ the input is left out.
6. **The primitives**, when both hold them: item *n* of A against item *n* of B: the kind's name; the fields both
   kinds name, in A's order; the count of points; each point's fields both name. Where A's pair has another kind or
   count of points at *n*, or no item *n*, the item is left out whole; a field where A and its pair differ is left
   out. Then a count of items that differs (not when A and its pair differ in theirs). An item missing in B shows as
   the first item whose kind or fields differ, then the count.

`FrameParts` chooses the parts compared.

**A frame against an RGB picture** (`compareFrameColours`): the modern renderer's picture of a frame's snapshot
against the frame's final or 3D world's picture through the frame's colours, pixel by pixel with the mask: the pixels
compared, those whose colour is the same (all three channels exact), those left out, the first that is not; a picture
of each pixel's state on request. Another size is not compared.

**Two RGB pictures** (`compareRgbPictures`): the modern renderer's pictures of two contexts or builds, every pixel:
those whose colours agree, each channel within a difference given of the other's (0: the same colour), the first that
does not, the largest difference of a channel. Another size is not compared.

## frame-diff

```
frame-diff [options] <A> <B>
frame-diff --manifest [options] <A's manifest> <B's manifest>
frame-diff --rgb [--manifest] [--agree <percent>] [--view | --rect | --exclude | --mask] [--only frame|world |
           --overlay [--overlay-is | --overlay-not <n>]] [--picture <bmp>] <A> <B, an RGB picture>
frame-diff --rgb-both [--manifest] [--agree <percent>] [--within <n>] <A, an RGB picture> <B, an RGB picture>
frame-diff --dump <frame> [--items <first>[-[<last>]]] [--export-world <bmp>]
```

- **Options**: `--pair <A2>` (A's second run; with `--manifest` its manifest), `--rect <l,t,r,b>` (compare only the
  pixels inside; several add up), `--view` (the same with A's view rectangle), `--exclude <l,t,r,b>` (leave out;
  several), `--mask <bmp>` (leave out where an 8-bit BMP of the frame's size has index 0), `--only <parts>`
  (`frame`, `world`, `palette`, `inputs`, `items`, comma-separated), `--allow <n>` (up to n differing pixels in a
  picture still count as the same), `--max <n>` (name up to n differences; default 1), `--picture <bmp>` (A's
  picture in dim grey, red where it differs, amber the pair's noise, blue left out; of the world's with `--only`
  naming `world` and not `frame`).
- **Two frames**: both summaries (the writer, the flight, the step, the picture, the size, the parts held), a note for
  each input, field or part only one holds, each picture's count (compared, differing with the first and both values,
  left out by the mask, the pair's noise), the first difference (or the first `--max`) of the palette, the inputs and
  the primitives, with a primitive's both items printed whole; then "They differ" or "The same" with the counts.
- **A frame without a world** ("Frames without a world"): `--view` on it compares the whole frame, and
  with `--only` naming `world` a frame of A without one is counted in a line "World: none in A", not as a difference
  (`tests/tools/FrameFlight.cmake` counts it as a picture with no differing pixel).
- **Two manifests**: each frame of A's manifest against B's of the same step and view (and A's pair's when given):
  each compared as above; a frame only in A differs, one only in B is named; then the count of frames compared and
  of those that differ.
- **`--rgb`**: B (or each frame of B's manifest) an RGB picture (`readBmpRgb`) against A's 3D world (its final
  picture with `--only frame`, or when A has no world) through A's colours: the pixels compared, those that agree
  and their share (in 1/100 percent, rounded down), the first that does not with both colours, those left out; with
  `--agree <percent>` (default 100) "The same" while the share is not below it. With `--manifest` each picture's
  line, then the count, the lowest share with its step, the average and the count below `--agree`. No `--pair`,
  `--allow` or `--max`. With `--overlay` A's final picture in the overlay's pixels only: outside A's view rectangle,
  and inside it where its final picture differs from its world's (the modern picture with its overlay,
  `render-modern.md` "The overlay"); no `--only`. With `--overlay --manifest` only the pictures of one kind of overlay:
  `--overlay-is <n>` those whose overlay has n pixels compared (11,520, 640 x 18: the outside views' status line
  alone), `--overlay-not <n>` the others; each picture left out is named with its count, then their number, and the
  summary holds only those compared ("0 pictures compared.", exit 0, when there is none: the caller checks the count).
- **`--rgb-both`**: A too an RGB picture (with `--manifest` each of A's manifest against B's of the same step and
  view): every pixel, the share whose colours agree (`--within <n>`, 0 to 255: each channel within n; default 0, the
  same colour), the largest difference, the first beyond with both colours; "The same" while the share is not below
  `--agree`. With `--manifest` each picture's line, then the summary as `--rgb`'s. No other option
  (`verification.md` "The modern picture in OpenGL ES 2.0").
- `--dump` prints the size, the properties, the inputs with their types, whether the world's picture is there, the
  kinds with their fields and, with `--items`, those items as text; `--export-world` writes the world's picture as a
  BMP with the frame's colours.
- **Exit codes**: 0 the same (no difference, no picture with more differing pixels than `--allow`, with `--rgb` no
  share below `--agree`), 1 they differ, 2
  a wrong command line, 3 a file that cannot be read or is no valid frame, manifest or mask (with the reason and the
  byte, or the manifest's line), a pair or a mask of another size than A.

A desktop program in `tools/frame-diff/` built by CMake (`build.md`): it uses `data` and the whole standard library;
not built for Symbian (a phone's frames are compared on the PC).

## frame-replay

```
frame-replay [options] <frame>...
frame-replay --manifest [options] <manifest>...
```

A frame's 2D primitives drawn again by this program's rasteriser (`render-classic.md` "The rasteriser") and compared
with the original's own pictures of the same frame: M4 step 3's last check, the first frames of this program.

- **The target**: the frame's size; outside the view's rectangle the frame's 3D world's picture (what the previous
  picture left there, which the world's items do not touch), inside it unknown. So the frame is drawn twice, the view
  filled with 0 in one and 255 in the other: a pixel the two end with different values is **not drawn** (it kept what
  the target held, which a frame does not record).
- **The items** in their order with one rasteriser, its state from 0, each item's drawing state set from its record
  (the view centre, the clip rectangle, then the colours, the fill mode, the pattern's 8 bytes, the bitmap mode):
  `polygon` the polygon, `line` the clipped line (slot 1), `line.unclipped` the line (slot 7), `pixel`, `symbol`,
  `text` (the font, the characters, the count), `picture`. An item into another buffer (`target` 0), `frame.restore`,
  `frame.clear` and `stamp` are not drawn and are named (in the references only in the map's and the clock's frames,
which are compared by their pictures).
- **The pictures compared**: the items before `world.items` with the 3D world's picture inside the view's rectangle;
  then all of them with the final picture, the whole frame. Each: the pixels compared, those that differ (the first
  with both values), those not drawn. A frame is the same when no pixel differs or is not drawn in either and every
  item was drawn.
- **The game's data by its hash** (`--game <folder>`), each found once and kept:
  - a **symbol**: a search of `FSIM.LBB` and every entry of the four libraries for a head of the item's width,
    height (bit 15 set or not), hot spot and bytes per row whose rows hash to `bits.hash` in drawing order or as
    held; drawn from a copy of the bytes found. The recorder hashes the rows as drawn (prepared: each byte's bits
    reversed). The references' (**verified** 2026-12-20): the world's dots of `FSIM.LBB` (`models.md` "Symbols"),
    three more symbols there, and the HUD's of `hsu27hud.dat`, `hkurs.dat`, `heye.dat` and `tv.dat` of `FS.LBB`;
  - a **font**: every `*.fnt` of the libraries converted (`pictures.md` "The fonts"); `font.hash` is the hash of the
    converted font whole, its head and its glyphs: the references' `font8x8.fnt`, `font8x16.fnt` and `fint8x16.fnt`
    (the status line's) of `FS.LBB`;
  - a **picture**: every `*.IMG` of the game folder and the libraries, as the file holds it, mapped (the first
    mapping) and mapped again in the cockpit's or the ADI tape's light by day (`pictures.md`); `hash` covers the
    picture's `size` bytes: the references' `SW00.IMG` mapped and then in the cockpit's light by day, and `htan.img`
    mapped (mapped again in the tape's light by day it keeps the same bytes).
- **Options**: `--game <folder>` (without it no symbol, text or picture is drawn), `--world` (only the 3D world),
  `--manifest` (every frame of each manifest), `--picture <bmp>` (one frame: its final picture in grey, red where the
  replay differs, blue where it did not draw), `--pixel <x>,<y>` (every item that changes the pixel, with its values
  before and after), `--resources` (where each symbol, font and picture used was found).
- **Exit codes**: 0 every frame the same, 1 a frame differs, 2 a wrong command line, 3 a frame that cannot be read or
  has no world's picture, primitives, `world.items` or view rectangle, or a game folder that cannot be read.

A desktop program in `tools/frame-replay/` (`build.md`): it uses `data` and `render_classic` and the whole standard
library; not built for Symbian.

**What the references give** (**verified** 2026-12-20): all 384 frames (the six flights' two runs) the same, the world
and the final picture, every pixel drawn, no item left out and no anomaly of the rasteriser (`render-classic.md` "Where
the original fails"). Their items: polygons, clipped lines, pixels and symbols in the world; lines, polygons, symbols,
texts and pictures (the cockpit's `SW00.IMG`, the ADI's tape) after it; the 8 x 8 transparent patterns' masks the
original keeps from earlier pictures change none of their pixels (the replay starts them at 0). The six flights take
about 5 s in Release.

## Tests

- **Unit tests** (`tests/unit/data/FrameTests.cpp`, `FrameCompareTests.cpp`; every platform, Symbian too): a frame
  written and read back with every part and type; its BMP read as a plain BMP, a width that is no multiple of 4, a
  mask written by hand (top down, 2 colours, a gap); a frame without the world and the primitives; the writer's
  refusals and order of calls, the sink failing; `FrameValues`; a wrong version; damaged frames refused with their
  reason, each case (the BMP's form, no frame part, a missing, misplaced or twice block, damaged properties, inputs,
  kinds, items, world and end, bytes after it); the frame cut at every length (always refused) and every byte changed
  (refused or read whole); a newer frame with an unknown block, an input of an unknown type and more fields of a kind;
  the manifest, its errors and the default names; an RGB BMP of 24 bits bottom up and of 32 top down, its refusals.
  The comparison: equal frames, a pixel changed (and its picture), the
  world's pixel, the pair's noise (pixels, colours, inputs, a corner) and a difference beside it, a pair of another
  size, masks (the view's rectangle, rectangles clipped, a mask of another size), the palette, an input changed and of
  another type, a property, another size, a corner moved, an item missing, the list cut short, the sink stopping; a frame's colours against an
  RGB picture (the same, pixels changed, the mask and the states, another size); two RGB pictures (24 bits top down
  against 32 bottom up: the same, two pixels changed, within a difference, another size).
- **ctest** (`frame-samples` writes the frames; `frame-diff-*` run the program, each with its exit code and the line
  it must print): the command line's errors, a missing file, equal, a pixel, `--allow`, the world's pixel, `--only`,
  the pair's noise (enough and not), a pair of another size, the overlay changed with and without `--view`, `--rect`,
  `--exclude`, `--mask` (and of another size, not a BMP), a corner moved, an item missing (and `--max`), a colour, an
  input, another size, a newer frame, another version, a damaged frame, a plain BMP, `--picture`, `--dump` (with
  `--items`, `--export-world`), manifests (the same, a frame differing, a frame missing, with the pair's, a bad one);
  `--rgb` (`frame-diff-rgb-*`: the same, pixels changed with and without `--view`, `--agree`, the final picture, its
  picture, not an RGB BMP, its refusals, manifests above and below `--agree`, `--overlay` against the final picture
  and against the world's, `--overlay-is` and `--overlay-not` with a picture of each kind, with none, their refusals);
  `--rgb-both` (`frame-diff-rgb-both-*`: the same, pixels changed, `--within`, `--agree`,
  manifests, a frame for A, its refusals; `--within` without it).
- **ctest of `frame-replay`** (`frame-replay-sample-*`, on the samples' frames of 64 x 48 whose world (a polygon over
  the view and a pixel) and overlay (a polygon below it) are what their items draw): the command line's errors, a
  missing file, a frame without `world.items`, the same, `--world`, a pixel that differs, a row not drawn (a clip
  rectangle a row short), the overlay differing in the final picture only, a kind the replay does not draw,
  `--pixel`, `--picture`, a manifest with a frame that differs. `frame-replay-<flight>` (with the game and the
  references): every frame of both runs of `AIR1`, `T_FTOFF_CLIMB`, `T_FREEF_TURNS` and each `-outside`, and of the
  later references the replay draws whole (`tests/CMakeLists.txt` lists them), exit 0 (`verification.md` "The reference
  frames", "M6a's references", "M6c's references"). A deliberate fault in the rasteriser (the line's error starting at a
  quarter of its rows instead of half) fails them (6 to 32 pixels in each frame looked at).
