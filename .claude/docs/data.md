# data

## Overview

The library of the game's files: the game folder and its check, the `*.LBB` libraries, `FSIM.LBB` as a data source, the
file structs and their converters (`architecture.md` "Data"). State (M3 step 6): SHA-256 and the list of files that say
a folder holds SCE 1.5; `FSIM.LBB` read as a PE file for the tables of `core`'s math and the game's palette; the
libraries read and a data file found as the original's loader finds it (`lbb.md`); the PCX and `*.IMG` pictures read and
their colours mapped to the game's palette, the frame's palette with the system's colours, the `*.fnt` fonts converted
into the form the original draws text from (`pictures.md`); this project's state trace written, read and compared
(`trace.md`); this project's recorded frames and their manifests written, read and compared (`frames.md`, M4 step 1);
the mission and track files read with their records and a track's step records (`mission.md`); the map's blocks read
with their heights, tiles, meshes and cells' objects (`map.md`); the simulation's tables of `FSIM.LBB` (aircraft types,
airfields, weapon types, the gear's contact, the moving parts, the clouds) and the object kinds of `SHPLIB.LBB`'s
`shplib.bin` (M3 step 4); the picture's data: the models, the symbols, the picture's and the time of day's tables, the
keys of the time of day and the HUD's layout (`models.md`, M4 step 4); the player's settings file `su27.ini`, its object
detail (M4 step 8, "The settings"). It reads no file itself: the program reads them
through the platform and gives `data` the bytes.

## Scope

Owns: `src/data/`, what the game folder must hold, the formats of the game's files as they are implemented. Does not
own: reading files from the system (`platform.md`), the libraries' format and the lookup of a data file (`lbb.md`), the
palette, the pictures and the fonts (`pictures.md`), the state trace and its comparison (`trace.md`), the recorded
frames, their manifests and their comparison (`frames.md`), the mission and track files (`mission.md`), the map's blocks
(`map.md`), the models, the symbols, the picture's and the time of day's tables and the HUD's layout (`models.md`), the
program's messages (`app.md`), the rules of portable code (`.claude/rules/core-code.md`).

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
- `src/data/Trace.h`, `src/data/Trace.cpp`, `src/data/TraceCompare.h`, `src/data/TraceCompare.cpp`,
  `src/data/TraceKeys.h`, `src/data/TraceKeys.cpp` — the state trace: its writer and reader, the noise list and the
  comparison, the keys' names (`trace.md`).
- `src/data/Frame.h`, `src/data/Frame.cpp`, `src/data/FrameCompare.h`, `src/data/FrameCompare.cpp`,
  `src/data/FrameManifest.h`, `src/data/FrameManifest.cpp` — the recorded frames: the 8-bit BMP, the writer and
  reader, the comparison, the manifest (`frames.md`).
- `src/data/Mission.h`, `src/data/Mission.cpp`, `src/data/TrackSteps.h`, `src/data/TrackSteps.cpp` — the mission and
  track files and a track's step records (`mission.md`).
- `src/data/Map.h`, `src/data/Map.cpp` — the map's blocks (`map.md`).
- `src/data/SimTables.h`, `src/data/SimTables.cpp` — the simulation's tables of `FSIM.LBB` ("FSIM.LBB as data").
- `src/data/ObjectKinds.h`, `src/data/ObjectKinds.cpp` — the object kinds of `shplib.bin` ("The object kinds").
- `src/data/Model.h`, `src/data/Model.cpp`, `src/data/Symbol.h`, `src/data/Symbol.cpp`, `src/data/PictureTables.h`,
  `src/data/PictureTables.cpp`, `src/data/TimeOfDay.h`, `src/data/TimeOfDay.cpp`, `src/data/HudLayout.h`,
  `src/data/HudLayout.cpp` — the picture's data (`models.md`).
- `src/data/ViewTables.h`, `src/data/ViewTables.cpp` — the views' tables of `FSIM.LBB` (`scene.md` "The views").
- `src/data/OverlayTables.h`, `src/data/OverlayTables.cpp` — the 2D overlay's texts, formats, names and values of
  `FSIM.LBB` (`scene.md` "The 2D overlay").
- `src/data/Settings.h`, `src/data/Settings.cpp` — the player's settings file `su27.ini` ("The settings").
- `src/data/Sound.h`, `src/data/Sound.cpp` — the sounds' names and their check, the engine's tables (`audio.md`).
- `src/data/CMakeLists.txt` — the target (`build.md`).
- `tests/unit/data/` — SHA-256 on the standard's vectors, the list of files, the PE reader and the tables; the
  libraries' tests are in `lbb.md`, the pictures' and the fonts' in `pictures.md`, the trace's in `trace.md`, the
  frames' in `frames.md`, the missions' and tracks' in `mission.md`, the map's in `map.md`, the picture's data's in
  `models.md`.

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
| the aircraft types | `0x4663E0` | 14 records of `0x63` bytes: kind (32 bits, `+0`), flags (`+4`; `0x100` the group's aircraft made together), name (`+8`), the height on the ground (`+0x3B`), the stations' layout (`+0x5B`; its first 16 bits the count of stations, the model's stores' words: `scene.md` "The frame snapshot") | `readSimTables` |
| the airfields | `0x463708` | 6 addresses of records of `0x80` bytes: when the runway is free again (`+6`), the reference point (`+0xA`), the length to the touchdown (`+0x16`), the heading (`+0x1E`, 16 bits) | `readSimTables` |
| the sixth airfield of the files below `FM15` | `0x463608` | one such record | `readSimTables` |
| the ground unit types | `0x468B90` | 30 records of `0x24` bytes: the kind (16 bits, `+0`), the name (`+2`), the class (`+0x12`, "The ground unit types"), the sensor's radar type (`+0x14`, an address), the weapon mounts (a count `+0x18`, an address `+0x1A`), the fire channels' radar types (a count `+0x1E`, an address `+0x20`) | **planned** (M6a) |
| the weapon types | `0x467D30` | 70 addresses (0: none) of records: the category in the kind's bits 8..15 (`+1`), the mass (`+0x1E`), the drag (`+0x22`, a byte), the pylon's kind (`+0x23`), the shot's kind (`+0x2D`) | `readSimTables` |
| the gear's contact | `0x463B84` | the flight path's height on the ground, the drawn pose's height (32-bit), the contact point (3 × 16-bit) | `readSimTables` |
| the moving parts' travel | `0x465948` | 7 × 16-bit | `readSimTables` |
| the sides' kinds | `0x465918` | two tables of 8 × 16-bit, by an aircraft's side: the object kinds its model's state words 10 and 11 name (its markings; SCE 1.5: 0, 324, 326, 327, 325 and 0, 120, 121, 308, 321); read where it lies, 0 past the image | `readSimTables` |
| the clouds' kinds, the clouds' generator's first state | `0x47BA80`, `0x47BAA0` | 8 × 32-bit, 32-bit | `readSimTables` |
| the pictures' levels, fast time's first advance | `0x462BB0`, `0x462BA4` | 18 × {the period in ms, the spare ms, the times} (32-bit each), 32-bit ms (`sim.md` "The time loop") | `readSimTables` |
| the switches' effects | `0x463868` | 4 records of 3 × 32-bit: the drag, the lift and the pitch moment of the gear, the flaps, the air brake and the chute at their whole travel | `readSimTables` |
| the thrust by Mach | `0x463928` | 8 rows of `0x14` bytes: the Mach number, then the military and the afterburner thrust, each a value and its slope per Mach (32-bit) | `readSimTables` |
| the drag by Mach | `0x4639C8` | 15 rows of `0x1C` bytes: the Mach number, the zero-lift drag, the lift slope, the induced drag, each a value and its slope | `readSimTables` |
| the empty mass, the pressure's area factor | `0x463B70`, `0x463B74` | 32-bit each | `readSimTables` |
| the ground's alpha limit | `0x463B92` | 32-bit | `readSimTables` |
| the limits by Mach | `0x463B98` | 9 rows of `0x14` bytes: the Mach number, the roll gain, the alpha limit, each a value and its slope | `readSimTables` |
| the flight data | `0x463C50` | a record of `0x9C` bytes: the engines' row (an address in the thrust table), fuel flows, the dead engine's drag, the engines' first state (thrusts, rpm, temperatures), the aerodynamic constants (the sideslip's force, the rudder's yaw, the pitch stability and damping, the ground effect's lift and pitch) | `readSimTables` |
| the default weather | `0x465770` | a weather record (`mission.md`) | `readSimTables` |
| the picture's tables: the bands, the styles, the colour ramps, the default brightness, the dots, the fill patterns, the models' colours | `0x47BAC8`, `0x464830`, ... | `models.md` "The picture's tables" | `readPictureTables` |
| the time of day's keys and windows, the cockpit's light times | `0x463D30`, `0x463E60`, `0x463284` | `models.md` "The time of day" | `readTimeOfDayTables` |
| the views' tables: the cockpit view's rectangle (`0, 0, 640, 480`), the screen's aspect (`100, 100`), the cockpit's view bottom per pan column (5), the pilot's eye (`561, 74, 0`) | `0x463198`, `0x47E29A`, `0x4631B8`, `0x4638B0` | `scene.md` "The views" | `readViewTables` |

What the tables hold and how they are used: `core.md` "The fixed-point math" (**verified** 2026-12-18 there: the
original's own routines read them and give the same results as `core` given what `readTrigTables` read).

The values of SCE 1.5's tables the simulation depends on (**verified** 2026-12-19 by reading the developer's
`FSIM.LBB` and against the reference flights, `sim.md`): the Su-27 (type 0) has kind `0x44` and stands at height 162;
the gear's contact is 162, the pose's height 32, the point (32, -129, 0); the clouds' generator starts at `0x456789`;
every airfield is free (0) before a flight; the empty mass is 15,360,000 (15,000 kg `<< 10`, as the fuel), the area factor
65, the ground's alpha limit 591; the default weather's density, speed of sound, fuel and thrust scales are all
`0x4000` with no wind or turbulence; the engines' row starts at the thrust table's first. The engines' fire
temperature (`0x337`) is set by the program's start, not held in the file. What each table means to the simulation:
`sim.md`, `flight-model.md`.

Tests (`tests/unit/data/FsimTablesTests.cpp`, `tests/unit/data/SimTablesTests.cpp`): small PE files written by the
tests (the second with three sections where SCE 1.5 has the simulation's tables), addresses at and past each edge,
files that are not PE32 or are cut short, an airfield or a weapon type outside the image, the engines' row not a row
of the thrust table, the tables read from them;
the player's own file in the x86 comparison (`core.md` "Tests") and the world's game test (`sim.md` "Tests").

## The object kinds

`shplib.bin` in `SHPLIB.LBB` (found as the original's loader finds a data file, `lbb.md`, with `SHPLIB.LBB` in the
map's slot and `FS.LBB` in the second while the kinds load) lists the kinds of objects (**read**): records of `0x1D`
bytes until one whose first byte is 0, record n for kind n + 1, at most kind 362.

| Offset | Size | What |
|---|---|---|
| `0x00` | 9 | the model's name up to its 0 byte; without an extension it gets `.ssh` |
| `0x09`, `0x0B`, `0x0D` | 3 × 16 | the box's half length, height and width |
| `0x0F` | 16 | the radius |
| `0x11` | 16 | the centre's height above the ground |
| `0x13` | 16 | the distance it is drawn to |
| `0x15` | 16 | the flags an object of the kind starts with (its bits 11..15 are the object's own: left out) |
| `0x17` | 16 | the health an object starts with |
| `0x1A` | 8 | the model's byte 7 takes its place |
| `0x1B` | 16 | the kind it becomes when destroyed (0: it goes) |

A kind is kept only when its model is found (in a library or the game folder); the others stay empty (all 0). A model
whose CRC is wrong, or `shplib.bin` missing, is the original's fatal error 5. `readObjectKinds` reads the list's bytes
and asks a `ShapeLookup` of the caller for each model (`sim`'s `loadGameData` gives the libraries and the folder). SCE
1.5 keeps 361 of its 362 kinds (**verified** 2026-12-19). Tests (`tests/unit/data/ObjectKindsTests.cpp`): a list
written by the test, models found, missing and damaged, the 362-kind limit, a list cut short or without its end, a
name without its end.

## The ground unit types

**Planned** (M6a, `sim.md` "Ground objects and units"); **read** 2026-12-21. A unit record's type below `0x1E` indexes
`FSIM.LBB`'s ground unit types. The class's low 4 bits pick what the load makes: 1 a combat unit, 2 a launcher, 3 a
launcher with a radar, 4 a search radar, 5 a track radar, 6 a search-and-track radar, 7 an early-warning radar; bit
`0x10` puts a SAM site over it. SCE 1.5's 30 types: 19 combat units (the guns, the short-range SAM vehicles and every
ship), 3 launchers, 1 launcher with a radar, 2 search radars and 1 search-and-track radar each under a SAM site, 1
track radar, 3 early-warning radars. The radar types, the mounts' entries and their weapons are records the addresses
point at, read with them; the aircraft types' fields the AI flies by (its speeds, rates, climb) join the aircraft
types' row with M6a.

## The settings

**Read** (and **verified** 2026-12-20 by the reference frames: the cells' objects of detail 1 to 3 are left out, as the
game folder's `su27.ini` says). The player's settings file `su27.ini` in the game folder: the head "SU27" (32 bits)
and the version `0x10A` (32 bits), a block of `0x3A` bytes, the network settings (`0x4E` bytes), the five sides' map
colours (a byte each, the low 4 bits). The simulation's start reads it once; the block counts only when the head and
the version are right and the network settings were read whole. Of the block the picture takes the **object detail**
(`+0x35`, its low 2 bits): the cells' objects kept (`map.md` "The cells' objects"); without the block it stays what
`FSIM.LBB` holds (`0x4659C8`, 3 in SCE 1.5). The block's other bytes (the joystick, the sound, the mirrors) are not read
yet. `readSettings`; tests: `tests/unit/data/PictureDataTests.cpp` (every platform), the frames for the game's file.

## SHA-256

`Sha256::update` takes bytes in parts of any size, `finish` gives the digest and starts again, `Sha256::of` hashes
one span. Portable code only (no exceptions, allow-list headers). `sha256FromHex` is `constexpr`: the table of
`GameFiles.cpp` is checked at compile time, a wrong digit stops the build.

Tests (`tests/unit/data/Sha256Tests.cpp`): the empty string, "abc", the two-block messages and a million "a" of FIPS
180-4's examples; every length to 200 bytes given whole and in pieces of many sizes (the padding's one- and
two-block cases); hexadecimal both ways; the two files of SCE 1.5.
