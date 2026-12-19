# The palette and the pictures

## Overview

The game's 8-bit picture and what it is drawn from: the game's palette (236 colours in `FSIM.LBB`), the start picture
`SU27.PCX` with its own palette, and the `*.IMG` pictures (the cockpit's `sw00.img`..`sw07.img` in the game folder,
`htan.img` and `sun.img` in `FS.LBB`) whose colours are mapped to the game's palette as the original maps them. State
(M2 step 2): `data` reads the palette, decodes the PCX picture, reads the pictures in their three forms and maps their
colours, the same as the original's own routines (**verified** 2026-12-19, the x86 test below). Nothing of the
program shows them yet (planned: the data viewer, M2 step 4). The fonts are planned here too (M2 step 3).

## Scope

Owns: the game's palette and the frame's indices, the nearest colour, the cockpit's light as far as the mapping uses
it, the PCX picture, the `*.IMG` format and the mapping. Does not own: where a file is found (`lbb.md`), `FSIM.LBB` as
a PE file (`data.md` "FSIM.LBB as data"), drawing a picture into a frame and showing it (`architecture.md` "The
renderer and OpenGL"; the viewer: `app.md`, planned), the time of day that sets the day's colours and the cockpit's
light (planned with the scene).

## Key Files

- `src/data/Palette.h`, `src/data/Palette.cpp` — the game's palette from `FSIM.LBB`, the nearest colour, a
  picture's colour with the cockpit's light.
- `src/data/Pcx.h`, `src/data/Pcx.cpp` — the PCX picture: its head, runs and palette.
- `src/data/Picture.h`, `src/data/Picture.cpp` — the `*.IMG` pictures: the head, the forms, the mapping, the pixels.
- `tests/unit/data/PictureTests.cpp` — palettes and pictures written by the test, whole and damaged; every platform.
- `tests/unit/data/PictureGameTests.cpp` — the game's palette and pictures (the desktop, with the game).
- `tests/unit/fsimcode/PicturesOriginalTests.cpp` — against the original's own routines (Windows x86, with the game).

## The frame and the game's palette

The original draws into an 8-bit frame of 640 x 480 whose 256 colours are the Windows palette's: entries 0..9 and
246..255 are the system's, 10..245 the game's 236 colours (**read**). A colour of the game *n* is the frame's index
`10 + n` (`kGameColourBase`, the value the original sets at its start). What the system's entries show is not the
game's (**guess**: Windows' static colours on a display of 256 colours); `GamePalette::frameColour` gives them black.

The 236 colours are a table of `FSIM.LBB` (3 bytes each, R, G, B, 8 bits a component), read at its place
(**verified** 2026-12-19: the original's nearest colour reads them there, the x86 test):

| What | Address in SCE 1.5 | Read by |
|---|---|---|
| the game's 236 colours | `0x47E380` | `readGamePalette` |
| the count of colours the nearest colour looks at (32 bits) | `0x462418` | `readGamePalette` |
| the cockpit's kept colours, 7 of 16 bytes (R, G, B as 32 bits, the index, 3 unused) | `0x4632A0` | `readGamePalette` |

Colours 160..235 are the day's colours: the time of day replaces them, interpolated between its keys (files
`c0000.bin`..., **read**; planned with the scene). The count of SCE 1.5 is 160 (**verified** 2026-12-19, the file
holds it and only the nearest colour reads it): a picture is never mapped to a day's colour. The map and the clock
have a palette of their own, made in code by the original (**read**; planned with the map's view).

## The nearest colour

The original's (**verified** 2026-12-19, every colour it tells apart): the components are cut to their bits 2..7
(`& 0xFC`, so the low 2 bits and all above bit 7 are ignored), and so are the palette's; the game's first *count*
colours are searched in order for the least sum of the three differences; a sum of 0 returns at once, otherwise the
first of the least sum wins. The result is a colour of the game (from 0).

## The cockpit's light

The cockpit's pictures are mapped again when the cockpit's light changes with the time of day (**read**; the time
planned with the scene): the light is a brightness (`0x4000` full, `0x2000` at night) and a count of kept colours (7
for the five cockpit pictures, 1 for the ADI's tape `htan.img`, 0 otherwise, also for every first mapping). A
picture's colour with the light (`pictureColour`, **verified** 2026-12-19): with a count of 0 the nearest colour of
the RGB; otherwise an RGB equal to one of the first *count* kept colours (compared as 32-bit values) gives that kept
colour's index, any other is darkened component by component (`brightness * c` in 32 bits, shifted right by 14
arithmetically) unless the brightness is full, then the nearest colour.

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
The pixels of `SU27.PCX` are all below 236 (**verified** 2026-12-19). Not checked against the original's routine (it
reads its file itself): to be checked against its 8-bit frame with the data viewer (M2 step 4).

## The `*.IMG` pictures

**Read**, and **verified** 2026-12-19 on every picture of SCE 1.5 (the size of each by the original's own routine,
the mapping byte for byte, the x86 test). All little-endian:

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

## Tests

- `tests/unit/data/PictureTests.cpp` (every platform, Symbian with A and B included): the palette read from a PE file
  written by the test (its three places as three sections), counts of 0, 237 and -1 refused, a section cut short; the
  frame's colours; the nearest colour (the low bits and those above bit 7 ignored, the sum of the differences, the
  first of equal ones, the count, an exact colour later than a near one); the picture's colour with kept colours and
  brightness; a PCX picture written by the test (runs across a line's end, a count of 0, its palette, the frame
  index) and damaged ones (a short head, 4 bits, no lines, no bytes per line, cut in a byte and in a run, the palette
  a byte short, a buffer too small, not open); pictures of the three forms written by the test, their heads, pixels
  and gaps (a run past the width cut), the mapping (form 0 untouched, an unnamed index, an index named twice, a second
  mapping with a darker light, form 2's runs only) and damaged ones (heads cut, no `I`, form 3, colours -1 and 256, a
  size the bytes cannot hold, cut in the colours, the pixels and the offsets, rows inside the table and past the end,
  a count of runs cut, a run past the size, a run of `0x8001`, a count of runs of `0x8000`).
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
