# The picture's data: the models, the picture's tables, the time of day, the HUD's layout

## Overview

What the classic picture draws from that the simulation does not need: the models of `SHPLIB.LBB` (`*.ssh`), the
symbols (the HUD's glyphs, the dots), the picture's tables of `FSIM.LBB` (the sky's and the ground's bands, the ground's
and the meshes' styles, the colour ramps, the colours' default brightness, the dots' symbols, the fill patterns, the
ground's dots, the tiles' spheres), the
time of day's tables of `FSIM.LBB` and its keys `c*.bin` of `FS.LBB`, and the HUD's layout `hsu27hud.dat`. State (M4 step
4): `data` reads each as the original reads it, every damaged case refused with its reason and where it lies; every
model of SHPLIB.LBB, every key and the HUD's layout of SCE 1.5 read; the time windows' flags the same as the original's
own routine (x86). The cells' objects of the map blocks are `map.md`'s. Drawn by the renderers (the
models: `render-classic.md` "The objects", `render-modern.md` "The objects"). The time of day computed from the keys: `sim.md` "The time of day".

## Scope

Owns: the models' format and its checks, the symbols' format, the tables of `FSIM.LBB` named below, the time of day's
keys and windows and the choice of keys, the HUD's layout, the gun's range rings and the helmet's glyph. Does not own: where a file is found (`lbb.md`), `FSIM.LBB` as
a PE file and the simulation's tables (`data.md` "FSIM.LBB as data"), the object kinds that name the models (`data.md`
"The object kinds"), the map blocks and their cells' objects (`map.md`), the palette and the pictures (`pictures.md`),
drawing any of it (`render-classic.md`, `scene.md`).

## Key Files

- `src/data/Model.h`, `src/data/Model.cpp` — the model's records, `Model` (open and check), `ModelShape` (a model in
  the file: the root or a nested one), `ModelFace`, `ModelCommandTable`, `ModelFaceList`, `ModelError`.
- `src/data/Symbol.h`, `src/data/Symbol.cpp` — a symbol's head and rows, its pixels.
- `src/data/PictureTables.h`, `src/data/PictureTables.cpp` — the picture's tables of `FSIM.LBB`.
- `src/data/TimeOfDay.h`, `src/data/TimeOfDay.cpp` — the time of day's tables, a key's file, the keys around a time,
  the flags of a time.
- `src/data/HudLayout.h`, `src/data/HudLayout.cpp` — `hsu27hud.dat`; the names of `hrdist.dat` and `hhelmet.dat`
  (read by `src/scene/OverlayData.cpp`).
- `tests/unit/data/ModelTests.cpp`, `tests/unit/data/PictureDataTests.cpp` — files written by the tests, whole and
  damaged; every platform.
- `tests/unit/data/PictureDataGameTests.cpp` — the game's own (the desktop, with the game).
- `tests/unit/fsimcode/TimeOfDayOriginalTests.cpp` — against the original's own routine (Windows x86, with the game).

## The models

**Read**, and **verified** 2026-12-19 on the 364 models of SCE 1.5's `SHPLIB.LBB` (all read and pass every check
below; the game folder holds none, so every kind's model is the library's).

A model (`name.ssh`, the name an object kind's, `data.md` "The object kinds") is a head and tables, little-endian. The
original keeps the loaded file as it is and draws from it: every table is found by a 16-bit **offset counted from 4
bytes before the file's first byte** (`kModelOffsetBase`: offset *n* is the file's byte *n* − 4; the original keeps its
model base 4 bytes before the file). An offset of 0 means no such table.

### The head (0x1B bytes)

| Offset | Size | Field |
|---|---|---|
| `0x00` | 1 | `0x2E` in every model of SCE 1.5; not read by the drawing |
| `0x01`, `0x02` | 1 each | not read by the drawing (`0x02` is 0 in every model) |
| `0x03` | 2 | the size: half of it is the object's half size, for the light points' and the levels' choices |
| `0x05` | 2 | not read by the drawing |
| `0x07` | 1 | the byte the object kind takes (`data.md` "The object kinds") |
| `0x09` | 2 | the shift: the vertices are in units of 2^shift (0 or 3 in SCE 1.5) |
| `0x0B` | 4 | a 32-bit float; not read by the drawing |
| `0x0F` | 2 | the levels of detail |
| `0x11` | 2 | the vertices |
| `0x13` | 2 | the faces |
| `0x15` | 2 | the sides |
| `0x17` | 2 | the shadow |
| `0x19` | 2 | the colours |

Then (in the root's file) the model's name. A **nested model** (a part's, below) has the same head at its own place,
and its tables count from the same base.

### The tables

| Table | Layout |
|---|---|
| levels | a count, then 7 bytes each: the distance (16 bits), the flags (8), the count of faces and of vertices drawn (16 each). The level drawn is the last of the leading levels whose distance is above the object's; when even the first's is not, nothing (or the first, when the caller asks for a level of detail other than 0). Flags: 1 the faces of kind 4 too, 2 the lines and the patterned faces' outlines, 4 the lit colours shaded by their normals. Without levels the model draws all its faces and vertices with 2 \| 4 |
| vertices | a count, then (x, y, z), 16 bits each: x the nose, y up, z the right wing; about 64 units a metre before the shift |
| faces | a count, then each face's offset |
| sides | a count, then 8 bytes each: a normal (x, y, z) and the offset of a face list (a count and the face numbers). The side the eye (its place in the model's frame) is most in front of chooses the faces drawn, none toward it nothing of the model; a face number at or past the level's count of faces is passed over |
| shadow | the distance within which it is drawn, the count of faces and of vertices, then the face numbers: those faces flattened onto the ground along the sun, by day, in black with the shadow's pattern |
| colours | a count, then the colour words (the model's own slots, when the object gives none) |

### The faces

The first byte is the kind. The kinds 0..6 go on with the count of corners (16 bits) and the offset of their vertex
numbers (16 bits each):

| Kind | What | After the corners' offset |
|---|---|---|
| 0, 1 | an open and a closed polyline, at the levels with flag 2 | the colour |
| 2 | a polygon | the front colour, the back colour, the normal (x, y, z; `0x4000` = 1) |
| 3 | a polygon with a pattern | the colour, the second colour (`0xFFFF`: the pattern's clear bits transparent), the outline's colour (`0xFFFF`: none), the pattern's number |
| 4 | as 2, at the levels with flag 1 | as 2 |
| 6 | light points, drawn at night (before 5:00 and after 21:00) | the colour |
| `0x10`..`0x12` | a part (below) | |

The drawing passes over any other kind. A polygon of kind 2 or 4 whose last corner repeats the one before (3 corners or
more) is **smooth**: a colour per corner, each corner's normal read from the vertex **after** its own in the vertex
table (as the files store them). A colour word: bit 15 an index (bits 0..13) into the scene's slots with bit 14, else
into the model's colours; `0xFFFF` a face not drawn; otherwise bits 0..4 the colour ramp, 8..11 the brightness (0: the
default of the low 4 bits, "The picture's tables"), bit 14 lit by the face's normal, bit 4 for the light points
self-lit.

### The parts

A part (13 bytes, then its commands of 4 bytes each): the kind (`0x10` a model at the reference's offset, 0: the part
is not drawn; `0x11` the model of the object kind the reference names; `0x12` the kind a colour slot names, the slot the
reference's low byte), the visibility (0: always; else a slot's bit that hides it), the pivot (x, y, z; `<< shift`), the
count of commands. A command is a word and an argument: the operation in bits 0..4 (0 nothing, 5 scale the three axes,
6 keep the flips only when mirrored, 9/`0x11`/`0x19` move along x/y/z, `0xA`/`0x12`/`0x1A` turn about roll/heading/pitch
by the value, `0xB`/`0x13`/`0x1B` by `0x1000`, `0xC`/`0x14`/`0x1C` by `-0x1000`, `0xD`/`0x15`/`0x1D` scale one axis; any other
ends the part undrawn), bits 5..7 an axis flipped after it, bits 8..10 the value's source (0 the argument, `0x100` a
slot, `0x200` a table at the argument's offset, `0x300` the drawing's random number below it, `0x400` the colours moved
on), bit 15 the value negated. A **table**: the slot word, the count of points, then (x, y) points: one point scales the
slot's value by y / x; more are interpolated, a value below the first or beyond the last x ends the part undrawn. SCE
1.5 nests models 6 deep at most, and draws at most 394 nested models in one model (its parts' repeats included; the
Su-27's halves are drawn twice, the second mirrored).

### The checks

`Model::open` takes the file's bytes and checks every part the drawing reads, the nested models too (`ModelError`,
`badOffset()` where the faulty part is): a head past the file (`HeadCutShort`), an offset below 4 (`BadOffset`), a table
past the file (`TableCutShort`), a count above `0x7FFF` (`Count`: the drawing counts in 16 signed bits, so such a count
draws nothing), a level of more faces or vertices than the model's (`Levels`), a face, its corners or a part's commands
past the file (`FaceCutShort`), a corner naming no vertex, a smooth corner's next vertex included (`Corner`), a
command's table past the file or of no points (`CommandTable`: the original's interpolation would run past it), a
side's face list past the file (`SideFaces`), a shadow face naming no face or more vertices than the model's (`Shadow`),
a nested model in itself, deeper than 16 or more than 4,096 nested models (`Nesting`). The original reads none of these
checks: a damaged model is read past its buffer. Nothing else changes what a model gives.

## Symbols

A symbol (the HUD's glyphs, the dots of the ground and of far objects; **read**, **verified** 2026-12-19 on the HUD's 20
glyphs and the 8 dots): width, height, the hot spot's x and y (the point drawn at the place), bytes per row (16 bits
each), then the rows, one bit a pixel, the high bit of a row's first byte its leftmost pixel. Bit 15 of the height says
the rows are already in drawing order (lowest bit first): the original's first drawing reverses each byte and sets it.
`Symbol::open` refuses a head cut short, a width or bytes per row below 0 or a width wider than its rows' bits
(`Size`), rows past the bytes.

## The picture's tables

In `FSIM.LBB` (**read**; **verified** 2026-12-19 by reading the developer's file), by `readPictureTables`:

| Table | Address in SCE 1.5 | What |
|---|---|---|
| the view camera's tables | `0x47BAC8` | addresses: +0 the bands, +4 the ground's styles, +`0x14` the meshes' styles (+`0x10` a table not read here) |
| the bands | (+0) | the ground's first band and count (16 bits each), then 5 bytes a band: the level (16 bits), the colour, the second colour, the pattern. SCE 1.5: 13 of the sky, 13 of the ground, the levels falling to `0x8000`; the ground's levels are set from the altitude as the sky is drawn; the record after the last (all zeros in SCE 1.5) is read as the last band's next colour under the OpenGL driver (`render-classic.md` "Classic smooth") |
| the ground's styles | (+4) | 10 of 7 bytes (the table after them ends them; the maps use 1..9): the fill mode, the colour, the second colour, the outline's colour (`0xFF`: none), the pattern, the depth (16 bits) in the draw list. Style 5 is never drawn |
| the meshes' styles | (+`0x14`) | 17 of 4 bytes: the colour, the second colour, the pattern (16 bits): the low faces' at 0, the far faces' by the distance at 1..8, the near faces' by their number & 7 at 9..16 |
| the colour ramps in use | `0x464830` | the address of 32 bytes: a colour's ramp (its low 5 bits) to the ramp drawn; at the start the identity of 16 twice |
| the colours' default brightness and ramp | `0x464838`, `0x464858` | 16 brightnesses (16 bits) and 16 ramps, by a colour word's low 4 bits when its brightness bits are 0 |
| the dots' symbols | `0x4658A8` | 8 addresses of symbols, 1 x 1 to 3 x 3 pixels |
| the fill patterns | `0x465EA8` | 8 bytes each, 17 from clear (0) to solid (16); the shadow's is number 8 (`0x465EE8`) |
| the models' default colours | `0x465E20` | 64 colour words, all 0 in the file |
| the ground's dots | `0x462A90` | 24 points of two 16-bit coordinates (z, x) in a level-6 tile's frame (`render-classic.md` "The tiles' items") |
| the tiles' spheres | `0x465750` | 7 radii (16 bits), one a level of the tiles' tree: 5800 at level 0 down to 275 at level 6 |
| the scene's slots | `0x462C88` | 64 words a colour word or a part's command reads with bit 15 and 14 ("The scene's slots"); the last two are the drawing's seed |
| the drawing's seed | `0x462D04` | 32 bits: the parts' random numbers' generator, from its value in the file on |
| the models' distance shift | `0x47BAB0` | a byte: an object's distance `<<` it chooses the level of detail (0 in SCE 1.5; nothing writes it) |
| the object detail | `0x4659C8` | 32 bits, its low 2 bits: the cells' objects kept when the settings are not read (3 in SCE 1.5; `data.md` "The settings") |

The tables used with remapped ramps are read with the rest (M6e step 6): the ramps' own brightness at `0x464820` (16
bytes, the table the pointer at `0x464834` names at the start; a shade is scaled by its ramp's byte `<< 6` while the
ramps are remapped) and the radar screen's camera's own ramps at `0x4646F8` with the ground styles of each of its two
looks at `0x4646B0` (the TV's) and `0x464718` (the scope's) (`scene.md` "The radar screen", "The ramps remapped").

### The scene's slots

**Read**; **verified** 2026-12-20 by the reference frames. The colour words and the parts' commands with bit 15 and 14
read the scene's 64 slots. `FSIM.LBB`'s values stand, but for those the picture writes before it draws:

| Slot | Value |
|---|---|
| 0 | 7 at night (the camera's flags without the sun's window `2`), else 0: the light points (faces of kind 6) drawn |
| 1, 2 | the simulation's steps (16 bits) times `-0xCC` and `-0x155` (turning parts) |
| 3 | the steps modulo `0x60` folded at `0x30`, `<< 12`, `/ 0x30`, `- 0x800` (a swing) |
| 4 | the steps modulo `0x30` folded at `0x18`, `<< 11`, `/ 0x18` |
| 5, 6 | `0x1E` and `0x1F` with the camera's flags `0x40` and `0x80`, else 0 |
| 7 | `0x1F` while the steps' bit 4 is clear, else 8 (a blinking light) |
| 62, 63 | the drawing's seed as it stands (its low and high word) |

The modern picture's smooth motion sets them at its poses' moment between two steps (`SceneSlots::set` with a
fraction of a step, `render-modern.md` "Smooth motion"): slots 1 and 2 turn on by the fraction's share of a step,
slots 3 and 4 swing on by it (the same folds in 1/65536 of a step), slot 7 blinks by the whole step; a fraction of 0 is
the original's.

## The time of day

**Read**; **verified** 2026-12-19 on SCE 1.5's files, and the flags against the original's own routine (x86). By
`readTimeOfDayTables`:

| Table | Address in SCE 1.5 | What |
|---|---|---|
| the keys | `0x463D30` | 19 entries of 16 bytes: the time (32 bits, in the simulation's steps of 1/16 s from midnight) and the key's file name (`c0000.bin` at 0:00 and 3:00, `c0300.bin` at 3:20, ... `c2300.bin`; the last two `c0000.bin` past the day's end) |
| the windows | `0x463E60` | 10 bytes each until one of flags 0 (15 in SCE 1.5): from, to (both inclusive, steps from midnight), the camera's flags in it |
| the cockpit's light | `0x463284` | 4 times in seconds of the day: dark until 4:45, full from 5:45 to 19:50, dark from 21:30 |

A **key's file** (`c*.bin` in `FS.LBB`, 16 of them, all named by the table) is exactly `0xEE` bytes (another size is
the original's fatal error 5): a word (5; not read), the sun's light, the ambient light, the sun's azimuth and its
elevation (an angle of `core`'s math, taken as at least `0x68`), then the day's colours, the game's colours 160..235 as
RGB (`pictures.md`).

**The keys around a time** (`timeKeysAround`): the key after is the first entry from the second on whose time is not
below the time (the second for any time up to its own), the key before the entry before it. The original's search has
no end; this one stops at the table's last entry (a time of the day never reaches it).

**The flags of a time** (`timeFlags`): the flags of every window the time lies in, or-ed (signed comparisons). The
original also sets its countdown of the flags to −1 there (so the flags are refreshed at every refresh of the time of
day).

## The HUD's layout

`hsu27hud.dat` in `FS.LBB` (2,652 bytes; **read**, **verified** 2026-12-19: every glyph reads and the last ends at the
file's end): 79 words (`HudLayoutRecord`), then the aircraft symbol's points and the glyphs. Places are pixels from
the HUD's centre, y down. Offsets count from 4 bytes before the file's first byte, as the models'.

| Words | What |
|---|---|
| 0..15 | glyphs: the boresight, the fixed lines, a circle (the waypoint, the aim point, the locked target), the ground aim point, a contact's blip, a dash (not drawn), the locked frame, the ground's locked point and the same off the scale, a big circle, the heading's caret, a dash (not drawn), the launch marks, the pitch number's (0: a line and a number), the stations' (0: none), the contact's frame |
| `0x10` | the aircraft symbol: a count and the line's width, then the points; turned by the bank |
| `0x11`..`0x22` | the places of the speed, the altitude, the target's speed and altitude, the weapon, the range, the waypoint's distance, the mode's name, the heading tape |
| `0x23`..`0x34` | the heading tape: its clip rectangle, the heading times −3600 / `0x4000` (tenths of a degree), a label every 100, the range ±7199, the frame's and the ticks' glyphs, 60 pixels between labels, one label each side at (−7, −13), and a 32-bit word (byte `0x66`) where the original puts its label's routine as it loads the layout (0 in the file). The names of the label fields are a **guess** |
| `0x35`..`0x39` | the pitch line: from x −60 to 82, its scale, its number's place |
| `0x3A`..`0x42` | the range scale's place and its label's, the scale (0..`0x4000` over 146 pixels up, its glyph), the range's mark |
| `0x43`..`0x49` | the landing scale (the sink rate): its place, ±160 over 128 pixels, its glyph, its mark |
| `0x4A`..`0x4C` | an arrow's place and length |
| `0x4D`, `0x4E` | the stations' places: 0 in the file, not read here |

`HudLayout::open` refuses a file shorter than the words (`CutShort`), a glyph the layout names (not 0) whose offset is
before the file or that does not read as a symbol (`Glyph`, `badOffset()` the word naming it), and an aircraft symbol
past the file or of a count below 0 (`Shape`).

## The gun's range rings and the helmet's glyph

Both in `FS.LBB`, symbols as the HUD's; **read**, and every glyph reads (**verified** 2026-12-22, as the
overlay's data are loaded: a damaged one is refused).

- `hrdist.dat` (1,462 bytes): thirteen 16-bit offsets, counted from 4 bytes before the file's first byte, and the
  glyphs: a cross with an arc that grows clockwise from the top with the range, none in the first, the whole circle in
  the last. `scene.md` "The HUD" says which is drawn.
- `hhelmet.dat` (1,323 bytes): one symbol, 103 × 101 pixels, its hot point in the middle: the helmet's sight.

## Tests

- `tests/unit/data/ModelTests.cpp` (every platform, Symbian with A and B included): a model written by the test with
  levels, vertices, a polygon, a patterned polygon, a line, a smooth detail polygon, a part with a table command and a
  nested model of light points, a side, a shadow and colours, read whole; a model with no tables; every check above
  at its place (`badOffset`); every length cut (refused) and every byte changed three ways (refused or read whole,
  never past the bytes); the nesting's limits (a chain of 15 reads, 16 is refused; 4,094 nested visits read, 8,190 are
  refused). Symbols: their pixels in both orders, damaged ones.
- `tests/unit/data/PictureDataTests.cpp` (every platform): the picture's and the time of day's tables read from a PE
  file written by the test, damaged places refused (counts, addresses outside the image, a table past a section, a dot
  too large or too wide, windows without an end, a key's name without its end, not a PE file); the keys around a time
  and the flags of a time; a key's file and its sizes; a HUD layout written by the test, whole and damaged.
- `tests/unit/data/PictureDataGameTests.cpp` (the desktop, with `REBORN_GAME_DIR`): every model of `SHPLIB.LBB` reads
  (364, nesting 6, 394 nested models at most), 361 kinds keep their model; the picture's tables of the player's
  `FSIM.LBB` (the counts and values above); the time of day's tables, every key found in `FS.LBB` by the lookup and
  read, every `c*.bin` named; the HUD's layout and its glyphs; which of `MAP.LBB`'s 83,459 cells' objects the original
  keeps at each detail (`map.md` "The cells' objects").
- `tests/unit/fsimcode/TimeOfDayOriginalTests.cpp` (Windows x86 with MSVC and the game folder): the original's flags of
  a time run from the player's `FSIM.LBB` against `timeFlags`: every time of the day and a minute on each side with the
  game's windows, and a million random times with 2,000 random sets of windows written into the image; its countdown
  set to −1.
