# data

## Overview

The library of the game's files: the game folder and its check, the `*.LBB` libraries, `FSIM.LBB` as a data source, the
file structs and their converters (`architecture.md` "Data"). State (M3 step 6): SHA-256 and the list of files that say
a folder holds SCE 1.5; `FSIM.LBB` read as a PE file for the tables of `core`'s math and the game's palette; the
libraries read and a data file found as the original's loader finds it (`lbb.md`); the PCX and `*.IMG` pictures read and
their colours mapped to the game's palette, the frame's palette with the system's colours, the `*.fnt` fonts converted
into the form the original draws text from (`pictures.md`); this project's state trace written, read and compared
(`trace.md`); the mission and track files read with their records and a track's step records (`mission.md`); the map's blocks read
with their heights, tiles and meshes (`map.md`). It reads
no file itself: the program reads them through the platform and gives `data` the bytes.

## Scope

Owns: `src/data/`, what the game folder must hold, the formats of the game's files as they are implemented. Does not
own: reading files from the system (`platform.md`), the libraries' format and the lookup of a data file (`lbb.md`), the
palette, the pictures and the fonts (`pictures.md`), the state trace and its comparison (`trace.md`), the mission and
track files (`mission.md`), the map's blocks (`map.md`), the program's messages (`app.md`), the rules of portable code
(`.claude/rules/core-code.md`).

## Key Files

- `src/data/Sha256.h`, `src/data/Sha256.cpp` — SHA-256 (FIPS 180-4) of bytes given in parts; digests to and from
  hexadecimal.
- `src/data/GameFiles.h`, `src/data/GameFiles.cpp` — the game's name and the files of SCE 1.5 with their SHA-256s.
- `src/data/PeImage.h`, `src/data/PeImage.cpp` — a 32-bit PE file's headers: where an address of its image lies in
  the file.
- `src/data/FsimTables.h`, `src/data/FsimTables.cpp` — the sine and arctangent tables from `FSIM.LBB`.
- `src/data/Crc16.h`, `src/data/Library.h`, `src/data/Library.cpp`, `src/data/FileLookup.h`,
  `src/data/FileLookup.cpp` — the CRC-16, the libraries and the lookup of a data file (`lbb.md`).
- `src/data/Palette.h`, `src/data/Palette.cpp`, `src/data/Pcx.h`, `src/data/Pcx.cpp`, `src/data/Picture.h`,
  `src/data/Picture.cpp`, `src/data/Font.h`, `src/data/Font.cpp` — the game's palette, the PCX picture, the `*.IMG`
  pictures and their colours, the fonts (`pictures.md`).
- `src/data/Trace.h`, `src/data/Trace.cpp`, `src/data/TraceCompare.h`, `src/data/TraceCompare.cpp` — the state trace:
  its writer and reader, the noise list and the comparison (`trace.md`).
- `src/data/Mission.h`, `src/data/Mission.cpp`, `src/data/TrackSteps.h`, `src/data/TrackSteps.cpp` — the mission and
  track files and a track's step records (`mission.md`).
- `src/data/Map.h`, `src/data/Map.cpp` — the map's blocks (`map.md`).
- `src/data/CMakeLists.txt` — the target (`build.md`).
- `tests/unit/data/` — SHA-256 on the standard's vectors, the list of files, the PE reader and the tables; the
  libraries' tests are in `lbb.md`, the pictures' and the fonts' in `pictures.md`, the trace's in `trace.md`, the
  missions' and tracks' in `mission.md`, the map's in `map.md`.

## The game folder

The player's copy of the CD's files. This program needs exactly Su-27 Flanker SCE 1.5, known by two files
(**verified** 2026-12-18 against the developer's copy, the same hashes the shim checks):

| File | What it is | SHA-256 |
|---|---|---|
| `FSIM.LBB` | the simulator, a PE image under another name (**read**) | `bb4725ce7e5a9a170a430bb5e9d46b3f7764bd412ec414fe1053957c6446d01a` |
| `SU27.EXE` | the menu and the mission editor | `2a2b35a5c9c543aeb818926e4c4d9dff4deb92efa82d36f2cf31e7509747341f` |

The names are as on the CD, upper case; the Windows file system finds them in any case. **Planned**: a case-sensitive
file system (macOS, iOS, Android) gets a search that ignores case. The check reads each file whole in parts (the
program's `GameCheck`); a wrong copy is refused with both hashes, so a player can see which file differs.

## FSIM.LBB as data

`FSIM.LBB` is a 32-bit PE image (i386, image base `0x400000`, sections `.text`, `.rdata`, `.data`, `.idata`,
`.rsrc`, `.reloc`; **verified** 2026-12-18). Its tables are found by the address they have in the loaded image:
`PeImage::parse` checks the headers (`MZ`, `PE`, i386, PE32, at most 32 sections, each section's data inside the
file), `bytesAt(address, size)` gives the file's bytes of that address range when they lie in one section's data in
the file (the smaller of its virtual and raw sizes), otherwise nothing. No section is loaded, nothing is run.

| Table | Address in SCE 1.5 | Entries | Read by |
|---|---|---|---|
| the sine's first quarter | `0x462454` | 258 unsigned 16-bit | `readTrigTables` |
| the arctangent of 0 to 1 | `0x462658` | 257 unsigned 16-bit | `readTrigTables` |
| the game's palette, its count for the nearest colour, the cockpit's kept colours | `0x47E380`, `0x462418`, `0x4632A0` | 236 RGB, a 32-bit count, 7 records (`pictures.md`) | `readGamePalette` |

What the tables hold and how they are used: `core.md` "The fixed-point math" (**verified** 2026-12-18 there: the
original's own routines read them and give the same results as `core` given what `readTrigTables` read).

Tests (`tests/unit/data/FsimTablesTests.cpp`): a small PE file written by the test, addresses at and past each
edge, files that are not PE32 or are cut short, the tables read from it; the player's own file in the x86
comparison (`core.md` "Tests").

## SHA-256

`Sha256::update` takes bytes in parts of any size, `finish` gives the digest and starts again, `Sha256::of` hashes
one span. Portable code only (no exceptions, allow-list headers). `sha256FromHex` is `constexpr`: the table of
`GameFiles.cpp` is checked at compile time, a wrong digit stops the build.

Tests (`tests/unit/data/Sha256Tests.cpp`): the empty string, "abc", the two-block messages and a million "a" of FIPS
180-4's examples; every length to 200 bytes given whole and in pieces of many sizes (the padding's one- and
two-block cases); hexadecimal both ways; the two files of SCE 1.5.
