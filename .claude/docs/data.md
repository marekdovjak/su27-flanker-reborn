# data

## Overview

The library of the game's files: the game folder and its check, the `*.LBB` libraries, `FSIM.LBB` as a data source, the
file structs and their converters (`architecture.md` "Data"). State: SHA-256 and the list of files that say
a folder holds SCE 1.5; `FSIM.LBB` read as a PE file for the tables of `core`'s math and the game's palette; the
libraries read and a data file found as the original's loader finds it (`lbb.md`); the PCX and `*.IMG` pictures read and
their colours mapped to the game's palette, the frame's palette with the system's colours, the `*.fnt` fonts converted
into the form the original draws text from (`pictures.md`); this project's state trace written, read and compared
(`trace.md`); this project's recorded frames and their manifests written, read and compared (`frames.md`, M4 step 1);
the mission and track files read with their records and a track's step records (`mission.md`); the map's blocks read
with their heights, tiles, meshes and cells' objects (`map.md`); the simulation's tables of `FSIM.LBB` (aircraft types,
airfields, weapon types, the gear's contact, the moving parts, the clouds) and the object kinds of `SHPLIB.LBB`'s
`shplib.bin` (M3 step 4); the aircraft types' AI numbers and the ground units' tables (M6a step 2); the weapons' and
the avionics' tables (M6c step 2); the picture's data: the models, the symbols, the picture's and the time of day's tables, the
keys of the time of day and the HUD's layout (`models.md`, M4 step 4); the player's settings file `su27.ini`, its object
detail (M4 step 8, "The settings"); the texts about the objects, `TECH.DAT` (`encyclopedia.md`). It reads no file itself: the program reads them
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
- `src/data/GroundUnitTypes.h`, `src/data/GroundUnitTypes.cpp` — the ground unit types, the radar types and the mount
  types of `FSIM.LBB` ("The ground unit types").
- `src/data/WeaponTables.h`, `src/data/WeaponTables.cpp` — the weapon types whole, the motor tables, the stations'
  layouts, the crash's warhead, the player's radar and the approach speeds ("The weapons' and the avionics' tables").
- `src/data/Model.h`, `src/data/Model.cpp`, `src/data/Symbol.h`, `src/data/Symbol.cpp`, `src/data/PictureTables.h`,
  `src/data/PictureTables.cpp`, `src/data/TimeOfDay.h`, `src/data/TimeOfDay.cpp`, `src/data/HudLayout.h`,
  `src/data/HudLayout.cpp` — the picture's data (`models.md`).
- `src/data/ViewTables.h`, `src/data/ViewTables.cpp` — the views' tables of `FSIM.LBB` (`scene.md` "The views").
- `src/data/InstrumentTables.h`, `src/data/InstrumentTables.cpp` — the cockpit's instruments' tables of `FSIM.LBB`,
  the HSI's file (`scene.md` "The instruments") and the radar screen's (its two colours, the scope's distance and frame
  flags by the ground step, its formats and the name of its glyph file; `scene.md` "The radar screen").
- `src/data/OverlayTables.h`, `src/data/OverlayTables.cpp` — the 2D overlay's texts, formats, names and values of
  `FSIM.LBB` (`scene.md` "The 2D overlay"), the wingmen's radio's texts (`ai.md` "The player's orders, the radio and
  the tail gunner").
- `src/data/MapTables.h`, `src/data/MapTables.cpp` — the map's and the clock's tables of `FSIM.LBB`, the fixed palette
  read from the code that writes it (`scene.md` "The map and the clock").
- `src/data/Settings.h`, `src/data/Settings.cpp` — the player's settings file `su27.ini` ("The settings").
- `src/data/MirrorFile.h`, `src/data/MirrorFile.cpp` — the rear-view mirrors' files and their names in `FSIM.LBB`
  ("The mirrors' files").
- `src/data/JoystickCalibration.h`, `src/data/JoystickCalibration.cpp` — the joystick's calibration in `joywin.ini`'s
  format, its default ("The joystick's calibration").
- `src/data/Sound.h`, `src/data/Sound.cpp` — the sounds' names and their check, the engine's tables (`audio.md`).
- `src/data/CMakeLists.txt` — the target (`build.md`).
- The folder's other files are in the Key Files of the docs that own them: this program's settings, the frame times and the
  PNG (`app.md`, `pictures.md`), the controls (`controls.md`), the corrections (`corrections.md`), the debriefing and the
  flight's notes (`debriefing.md`), the editor's tables (`editor.md`), the texts about the objects (`encyclopedia.md`),
  the game's text, the missions' summary and writer, the track's writer (`mission.md`), the shared file (`sharing.md`).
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

The names are as on the CD, upper case; the Windows file system finds them in any case, and on a
file system that tells the cases apart (iOS, Linux) the platform does (`platform.md` "The files' names in any case").
The check reads each file whole in parts (the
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
| the aircraft types | `0x4663E0` | 14 records of `0x63` bytes: kind (32 bits, `+0`), flags (`+4`; `0x100` the group's aircraft made together), name (`+8`), the AI's numbers (`+0x11`..`+0x53`, "The aircraft types' AI numbers"), the height on the ground (`+0x3B`), the AI's largest speeds (`+0x57`, an address), the stations' layout (`+0x5B`; its first 16 bits the count of stations, the model's stores' words: `scene.md` "The frame snapshot"), the pieces' kinds (`+0x5F`, an address) | `readSimTables` |
| the airfields | `0x463708` | 6 addresses of records of `0x80` bytes: when the runway is free again (`+6`), the reference point (`+0xA`), the length to the touchdown (`+0x16`), the heading (`+0x1E`, 16 bits, `0x4000` a turn, from x towards z: from north to the east) | `readSimTables` |
| the sixth airfield of the files below `FM15` | `0x463608` | one such record | `readSimTables` |
| the ground unit types | `0x468B90` | 30 records of `0x24` bytes: the kind (16 bits, `+0`), the name (`+2`), the class (`+0x12`, "The ground unit types"), the sensor's radar type (`+0x14`, an address), the weapon mounts (a count `+0x18`, an address `+0x1A`), the fire channels' radar types (a count `+0x1E`, an address `+0x20`) | `readGroundUnitTables` |
| the radar types, the mount types | `0x467E48`, `0x4681C8` | 14 records of `0x40` bytes, 19 of `0x28` ("The ground unit types") | `readGroundUnitTables` |
| the weapon types | `0x467D30` | 70 addresses (0: none) of records: the category in the kind's bits 8..15 (`+1`), the mass (`+0x1E`), the drag (`+0x22`, a byte), the pylon's kind (`+0x23`), the shot's kind (`+0x2D`); whole: "The weapons' and the avionics' tables" | `readSimTables` (the stations' loading's part), `readWeaponTables` |
| the missiles' motor tables, the later one | `0x466950`, `0x466AB0` | `0x258` bytes of entries of 6 bytes, up to the first weapon type's record | `readWeaponTables` |
| the crash's warhead, the player's radar, the approach speeds | `0x4663C8`, `0x4638F8`, `0x462B58` | 3 × 16-bit; a record of `0x2C` bytes; 3 × 4 × 16-bit | `readWeaponTables` |
| the gear's contact | `0x463B84` | the flight path's height on the ground, the drawn pose's height (32-bit), the contact point (3 × 16-bit) | `readSimTables` |
| the moving parts' travel | `0x465948` | 7 × 16-bit | `readSimTables` |
| the sides' kinds | `0x465918` | three tables of 8 × 16-bit, by an object's side: the object kinds an aircraft's model's state words 10 and 11 name (its markings; SCE 1.5: 0, 324, 326, 327, 325 and 0, 120, 121, 308, 321) and a ground unit's word after its antennae (the third, at `0x465938`; SCE 1.5 the same as the first; **read** 2026-12-22); read where they lie, 0 past the image | `readSimTables` |
| the clouds' kinds, the clouds' generator's first state | `0x47BA80`, `0x47BAA0` | 8 × 32-bit, 32-bit | `readSimTables` |
| the T key's smoke trails' offsets | `0x4638C8` | 2 × {x, y, z} of 16 bits, 8 bytes apart: where the player's two smoke trails follow its aircraft, in its axes (SCE 1.5: (-185, 0, -464), (-185, 0, 464); `sim.md` "Trails") | `readSimTables` |
| the engines' nozzles | `0x4638B8` | 2 × {x, y, z} of 16 bits: the left and the right engine's in the player's axes, where a burning engine's trail is (SCE 1.5: (-371, -32, -74), (-371, -32, 74); `flight-model.md` "The engines") | `readSimTables` |
| the pictures' levels, fast time's first advance | `0x462BB0`, `0x462BA4` | 18 × {the period in ms, the spare ms, the times} (32-bit each), 32-bit ms (`sim.md` "The time loop") | `readSimTables` |
| the AI aircraft's radar modes | `0x47BB00` | 6 of `0x10` bytes: the steps between two looks (32 bits), the search's and the track's cone (cosines 2.14, 16 bits each), the search's and the track's range (the distance `>> 8`, 16 bits each), 4 bytes not read (`ai.md` "An AI aircraft's target and weapons") | `readSimTables` |
| the ejection seat's motions | `0x465718` | 2 of `0x10` bytes, the seat's and its parachute's: the thrust and the rocket's steps (32 bits each), the drag (16 bits, `+8`; the rest not read) (`weapons.md` "The ejection seat") | `readSimTables` |
| the player's collision points | `0x4638D8` | 5 × {x, y, z} of 16 bits: the points of the player's aircraft the collision's box test tries, in its axes (`weapons.md` "The collision's box test") | `readSimTables` |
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
| the views' tables: the cockpit view's rectangle (`0, 0, 640, 480`), the screen's aspect (`100, 100`), the cockpit's view bottom per pan column (5), the padlock's lowest pan by the pan across (5 points of two), the pilot's eye (`561, 74, 0`) | `0x463198`, `0x47E29A`, `0x4631B8`, `0x4631C8`, `0x4638B0` | `scene.md` "The views" | `readViewTables` |
| the map's and the clock's: the map's 72 symbols (glyphs `0x3F8` bytes apart), the addresses of the aircraft's 48 (6 classes of 8 headings) and of the clock's 10 big digits, the clock's face (a BMP of 104 x 72), the picked object's seven label formats | `0x469CC0`, `0x469018`, `0x468FF0`, `0x47BB6A`, `0x463CEC` .. `0x464350` | `scene.md` "The map and the clock" | `readMapTables` |
| the fixed palette of the map and the clock: 236 colours, held by no table but written byte by byte by the code at `0x434E50` (to `0x43643E`) into its stack | `0x434E50` | `fixedPaletteFromCode` decodes the code's few instruction forms (`sub esp`, `push`, `xor`, `mov r8/r32, imm`, `mov byte [esp+d], r8/imm8`), every byte written once, or fails | `readMapTables` |

The weapons' and the avionics' tables (M6c step 2): "The weapons' and the avionics' tables" below.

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
`tests/unit/data/MapTablesTests.cpp`: the fixed palette's decoder on code written by the test (every form, a byte
written twice or never, an unknown instruction); the map's tables of the player's file in `PictureDataGameTests.cpp`
(its symbols, digits and face, the fixed palette against the map's reference frames' palette).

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

**Read** 2026-12-21; SCE 1.5's tables read whole by `readGroundUnitTables` (M6a step 2); what the simulation makes of
them: `sim.md` "Ground objects and units". A unit record's type below `0x1E` indexes `FSIM.LBB`'s 30
ground unit types. A type's addresses point at records of three tables; this program keeps each as the index of its
record (a radar type, a mount type, a weapon type's slot) and refuses a file where one points at no record of its table.

**A ground unit type** (`0x24` bytes): the object kind its units are (16 bits), the name (16 bytes up to a 0 byte), the
class flags, the sensor's radar type (0: none), the weapon mounts (a count, the first mount's address, the others after
it) and the fire channels (a count, the address of a list of radar types' addresses, one per channel). The class's low
4 bits pick what the load makes and which parts it reads: 1 a combat unit (the sensor, every mount and channel), 2 a
launcher (its first mount), 3 a launcher with a radar (its first channel, its first mount), 4 a search radar (the
sensor), 5 a track radar (its first channel), 6 a search-and-track radar (its first channel, the sensor), 7 an
early-warning radar (the sensor); 0 nothing more; bit `0x10` puts a SAM site over it. The fire channels' list is also
the system's identity: the types with the same list are one system, whose launchers and radars a SAM site links (the
Kub's launcher and radar, the Buk's three, the S-300's three; a launcher's list has no channel, only the identity). SCE
1.5's 30 types: 19 combat units (the guns, the short-range SAM vehicles and every ship), 3 launchers, 1 launcher with a
radar, 2 search radars and 1 search-and-track radar each under a SAM site, 1 track radar, 3 early-warning radars; 82
mounts and 45 fire channels together (this program keeps at most 128 and 64).

**A radar type** (`0x40` bytes; the reach and the limits of what a sensor or a fire channel sees):

| Offset | Size | What |
|---|---|---|
| `0x00` | 16 | the flags: the low 4 bits the radar warning's kind it shows as; `0x10` a radar (its reach by the target's size and jamming), `0x20` a sight (by the target's jamming alone), `0x400` early warning (its contacts go to its side's table) |
| `0x02` | 32 | the targets a fire channel of it holds at once (1, 4 or 6) |
| `0x06`, `0x0A` | 32 each | the search's farthest and nearest target |
| `0x0E`, `0x12` | 32 each | the highest and the lowest target (the lowest less near the unit) |
| `0x16`, `0x1A` | 32 each | the track's farthest and nearest target |
| `0x1E`, `0x22` | 32 each | the fastest target the search sees, the slowest any sees |
| `0x26` | 32 | the steps from one search to the next |
| `0x2A` | 32 | a fire channel's target is held so long after it was last seen |
| `0x2E` | 32 | a fire channel sees its targets within this cosine of its antenna (2.14) |
| `0x32` | 32 | the sine of the highest elevation it looks at |
| `0x36` | 32 | a combat unit gives a contact this near to a fire channel of it (its low bit left out) |
| `0x3A` | 6 bytes | read by nothing found |

Of SCE 1.5's three early-warning radars two have the early-warning flag; the 76N6's sensor is the S-300's search
radar's type, which has not (**read**: its contacts are not reported to its side).

**A mount type** (`0x28` bytes): its reach (32 bits; bit 0 a gun, the rest the range in
steps of 1,024 m: compared with the distance `>> 15`), the weapon type's address (one of
the weapon types' slots: SCE 1.5's are its SAMs, category 4, and its guns, category 1), the rounds it holds, the steps
at least between two launches (a gun's pause between bursts), the sines of the highest and the lowest elevation it
fires at, the steps until a launcher that fired its last round is full again (32 bits each), its muzzle's length along
the aim (16 bits); `0x1E`..`0x27` read by nothing found. **A mount** (`0x12` bytes): its mount type's address, its place
on the unit in the unit's axes (3 × 16 bits), the cosine its aim is kept within of the unit's nose (0: anywhere), the
side it is kept off (-1 or 1, 0 either; 16 bits each), the radar type of the fire channel that directs it (an address).

Tests (`tests/unit/data/GroundUnitTypesTests.cpp`, every platform): a PE file written by the test with the three
tables where SCE 1.5 has them; types without lists; a list, a sensor, a mount's type or radar, a fire channel or a
weapon that points at no record of its table or outside the image; more mounts or channels than are kept; a file cut
short. With the game (`tests/unit/data/GroundUnitTypesGameTests.cpp`): every type of SCE 1.5 read, the classes'
counts and parts, each mount directed by a fire channel of its system, every kind kept by `shplib.bin`, every mount's
weapon a weapon type of its category.

## The aircraft types' AI numbers

**Read** 2026-12-21; read by `readSimTables` with the aircraft type (`AircraftAiData`); what an AI aircraft does with
them: `sim.md` "AI aircraft", `ai.md`. Speeds in an AI aircraft's speed's units, sines 2.14:

| Offset | Size | What |
|---|---|---|
| `0x10` | 8 | read by nothing found |
| `0x11` | 16 | the AI's radar (0: none; SCE 1.5: `0x1001` the Su-27, MiG-29, F-15, `0x2001` the MiG-31; its low 4 bits the radar warning's kind of it) |
| `0x13` | 32 | the turn: its radius per speed squared, the bank the AI leans by |
| `0x17` | 32 | the largest roll rate |
| `0x1B`, `0x1F` | 32 each | the sines of the steepest climb and dive (negative) |
| `0x23` | 32 | the take-off's speed where the nose comes up |
| `0x27` | 32 | the landing's speed at the runway (more by the final's distance); the least speed near the ground is the smaller of the two |
| `0x2B`, `0x2F` | 32 each | the speed's change on the take-off roll and on the roll-out (negative) |
| `0x33` | 32 | the angle of attack at the rotation and the touchdown |
| `0x37` | 32 | the speed's change the AI flies with |
| `0x3F` | 32 | the ceiling, in 192 units (the Su-27: 13.5 km) |
| `0x43` | 32 | the least indicated speed high up |
| `0x47` | 32 | the pitch limit at sea level (by the air's density) |
| `0x4B` | 32 | the corner speed: the pitch limit is highest at it |
| `0x4F` | 32 | read by nothing found |
| `0x53` | 32 | the fuel at the start, in seconds |
| `0x57` | 32 | the address of 8 × 16 bits: the largest speed by the height's band (the height `>> 16`, at most 7); below the height 0 the 8 words before it are read (`belowMaxSpeeds`, `sim.md` "AI aircraft") |
| `0x5F` | 32 | the address of 4 × 16 bits: the kinds of the pieces it breaks into (`weapons.md` "An aircraft's destruction") |

A file whose type's speeds or pieces do not read is refused. Tests: `tests/unit/data/SimTablesTests.cpp` (every field
at its place, the speeds or the pieces outside the image) and, with the game, `GroundUnitTypesGameTests.cpp` (every
type's numbers in their ranges, its pieces' kinds kept).

## The weapons' and the avionics' tables

**Read** 2026-12-22; SCE 1.5's tables read whole by `readWeaponTables` (`WeaponTables`, in `sim`'s `GameData` as
`weapons`); what the simulation does with them: `weapons.md`, `avionics.md` (M6c). A file whose tables do not all read
is refused.

**A weapon type** (`WeaponRecord`; a missile's record is `0x48` bytes, a gun's and a bomb's `0x40`, a rocket's `0x38`, a
fuel tank's and a jammer's `0x30`, one after another in the file). The head:

| Offset | Size | What |
|---|---|---|
| `0x00` | 8 | its slot, written by the program's start (0 in the file) |
| `0x01` | 32 | the kind: the guidance in the low byte, the category in the next (1 gun, 2 bomb, 3 rocket, 4 missile, 8 fuel tank, `0x10` jammer) |
| `0x05`, `0x11` | 12 bytes each | the HUD's short name in the game's font, the name (each up to its 0 byte, or all 12) |
| `0x1D` | 8 | the steps at least between two shots |
| `0x1E` | 32 | the mass (kg) |
| `0x22` | 8 | the drag a store of it adds |
| `0x23` | 32 | the object kind of the store on its pylon (a missile flies as it) |
| `0x27` | 3 × 16 | the warhead: its kind (the explosion's effects and sound), its damage, its radius (m) |
| `0x2D` | 16 | guns, rockets, bombs: the kind of what it fires or drops (a bomb's read as 32 bits: the 2 bytes after it its high half); missiles: the range `>> 8` |

The tail from `0x2F` is the category's, and the program reads it by the views of one union, so this program reads every
view of every type (where a record is shorter than a view, the bytes of the next record) and only the category's mean
anything:

| Offset | Size | Guns and rockets | Bombs | Missiles |
|---|---|---|---|---|
| `0x2F` | 16 | the muzzle speed (along the nose) | read by nothing found (the shot kind's high half) | the shortest range `>> 8` |
| `0x31` | 16 | the far range `>> 8` (a gun's in the air, the rockets') | the burst height (32 bits, `0x31`..`0x34`; 0 none) | the launch's cone (a cosine) |
| `0x33` | 16 | the near range `>> 8` | | the seeker's cone (a cosine) |
| `0x35` | 16 | a gun's far range at the ground | read by nothing found | the mean speed (the time of flight's) |
| `0x37` | 16 | a gun's near range at the ground (it runs past a rocket's record) | | the largest speed |
| `0x39` | 8 | | | the steps it flies straight before it guides |
| `0x3A` | 32 | | | the flight time (steps until it goes off by itself) |
| `0x3E` | 16 | | | the turn limit (/`0x4000` of the difference a step) |
| `0x40` | 32 | | | its motor table's address |
| `0x44` | 16 | | | the guidance word |
| `0x46` | 8 | | | its collision's flags |
| `0x47` | 8 | | | read by nothing found |

**The motor tables** (`0x466950`, `0x258` bytes up to the first weapon type's record; `MotorTables`): entries of 6 bytes,
from an age in steps (32 bits) the speed's change each step (16 bits). Each missile's table starts with age 0, ends
with an entry whose age is about its flight time, and the tables lie one after another with 2 bytes between some. A
missile walks its table entry by entry (`weapons.md` "Missiles"), so its walk may go on into the next table's bytes, on
or off their entries' grid: this program keeps the bytes as the file holds them and a type's table as its byte offset
(`MotorTables::at`), and refuses a missile whose table leaves no room there for two entries. SCE 1.5 (**read**
2026-12-22 by reading the developer's file; every walk of every missile stays inside the tables): the 9K33M's table
ends at age 364 of its 400, so from then it slows by 3 a step (the next table's entry); the 4K60's at 920 of its 928,
so it gains 32 a step at its end (bytes off the next table's grid); the R-40TD flying at the sun walks one entry on
(-1); the 9M38M and the 3M9M3 walk on to a change of 0, as their own last. **The later motor table**
(`0x466AB0`, inside them): the two types whose records lie at `0x467070` and `0x4670B8` (SCE 1.5: the two Kh-15s, slots 26
and 49) fly with it in tracks newer than `FM12` (their motor burns longer); `laterMotorTypes` names their slots.

**The stations' layout** (an aircraft type's `+0x5B`, an address; 0 none): the count of its stations (16 bits, the one
the picture reads), then twelve places (x, y, z of 16 bits, in the aircraft's axes), all twelve kept as the file holds
them; station 0 is the gun. SCE 1.5: every type has one, of at most 12 stations, the Su-27's 11.

**The player's radar and EOS** (`0x4638F8`, `0x2C` bytes; `PlayerRadar`): its kind (16 bits; the radar warning's kind
it shows as), the search's and the track's reach (32 bits each), the search zone's half width and half height and the
scan bar's (the EOS's) half height (16 bits each), the steps from one search to the next (32), the close combat's reach
(32), its cone's half width, top and bottom (16 each), the steps from one of its looks to the next (32), the helmet
sight's lock cone and look limit, the ground radar's cursor limits across and up (16 each), the contacts used of ten
(16). Their values and use: `avionics.md` "The radar and the EOS".

**The approach speeds** (`0x462B58`): three tables of four speeds (16 bits), by the height above the runway (above 350
m, 200 m, 50 m, lower); the landing takes one table by the aircraft's mass (`avionics.md` "The navigation").

**The crash's warhead** (`0x4663C8`): the warhead of an aircraft's crash or destruction (SCE 1.5: kind 10, damage 100,
radius 25; `weapons.md` "Hits").

Not tables of the file: the explosions' effects by the warhead's kind and the master modes' preferred weapons are the
program's code (`weapons.md` "Hits", `avionics.md` "The master modes").

Tests (`tests/unit/data/WeaponTablesTests.cpp`, every platform): a PE file written by the test with the tables where
SCE 1.5 has them; every field at its place, each category's tail, the motor tables' entries off the grid and outside
them, a missile's table outside them or without room for two entries, a type that is no missile, the later types not
found, a slot, a record or a layout outside the image, a file cut short. With the game
(`tests/unit/data/WeaponTablesGameTests.cpp`): every type of SCE 1.5 read, each category's numbers in their ranges,
the stations' loading's part the same as `readSimTables`', every missile's walk through its table at every age it flies
at inside the tables, the later table's types, the crash's warhead, every layout, the radar's numbers, the approach
speeds falling band by band.

## The settings

**Read** (and **verified** 2026-12-20 by the reference frames: the cells' objects of detail 1 to 3 are left out, as the
game folder's `su27.ini` says). The player's settings file `su27.ini` in the game folder: the head "SU27" (32 bits)
and the version `0x10A` (32 bits), a block of `0x3A` bytes, the network settings (`0x4E` bytes), the five sides' map
colours (a byte each, the low 4 bits). The simulation's start reads it once; the block counts only when the head and
the version are right and the network settings were read whole. Of the block the picture and the simulation's map
cells (`sim.md` "Ground objects and units") take the **object detail** (`+0x35`, its low 2 bits): the cells' objects
kept (`map.md` "The cells' objects"), unless the flight was given another (`sim.md` "A flight's object detail"); without the block it stays what
`FSIM.LBB` holds (`0x4659C8`, 3 in SCE 1.5). The controls take the **option to fly with the joystick** (`+0x34`, not
0: on; **read** 2026-12-23; without the block off, as `FSIM.LBB`'s start value: `sim.md` "The joystick"), the picture
the **option for the rear-view mirrors** (`+0x39`, not 0: on; **verified** 2026-12-24 by the recordings with it on:
`scene.md` "The mirrors"; without the block off). The block's `+0x36` (the sound: 0 and 1 set two of the sound's flags)
is read by the original too, not by this program. Of the network settings a track recorded takes the **player's callsign**
(`+0x3`, 11 bytes: the record `0x1E`, `mission.md` "Writing a track"; **read** 2026-12-24): the original reads the
network settings over its own as far as the file goes once the head and the version are right, so the callsign is the
file's bytes as far as it has them; without them its own, "Remote" (the shim's documentation; the 5 bytes after it 0,
a **guess**). The game folder's `su27.ini` has 11 zero bytes there. `readSettings`; tests: `tests/unit/data/PictureDataTests.cpp`, `tests/unit/sim/JoystickTests.cpp` (every
platform), the frames for the game's file.

## The mirrors' files

**Verified** 2026-12-24 (M6e step 11, the recordings with the mirrors on; `scene.md` "The mirrors"). Three files of
`FS.LBB` (found by the data lookup), named by `FSIM.LBB`'s strings at `0x46331C`, `0x463328` and `0x463334`
(`mirror1.bin`, `mirror2.bin`, `mirror3.bin`; `readMirrorNames`). A file (`readMirrorFile`, 16-bit words): its place
`x`, `y` from the cockpit picture's offset, its `width` and `height`, the spans' count, the eye's offset `x`, `y`, `z`
in the aircraft's axes, its `pitch` and `heading`, a word the simulator does not read, the field's half size along the
longer side, and whether it shows the player's own aircraft (not 0); then at `0x1A` the spans, three words each: the
row, the first and the last column. Refused: a size not positive, a count below 0 or above 512, a file shorter than its
spans. In SCE 1.5 (518, 1,808 and 1,802 bytes): `mirror1` `(152, -77)` 338×73, 82 spans (some rows two), its eye
`(960, 96, 0)` pitched `-91`, without the player; `mirror2` `(-143, 76)` 131×297 and `mirror3` `(663, 75)` 130×296, a
span a row, their eyes `(608, 75, -49)` and `(608, 75, 49)` turned `1137` and `-1137`, with the player; every half size
`4000`. Tests: `tests/unit/data/PictureDataTests.cpp` (a made file), `PictureDataGameTests.cpp` (the game's),
`tests/unit/fsimcode/MirrorOriginalTests.cpp` (the original's loading of a mirror on them).

## The joystick's calibration

**Read** 2026-12-23 (the original's reading of it; the editor `SU27.EXE` writes it with its joystick dialog, whose
calibration is not known). `joywin.ini` in the game folder, read whole when it has exactly 86 bytes (else the
keyboard flies), little-endian. This program takes a file of the format from the user's folder or the command line, not
from the game folder (`app.md` "The joystick"):

| At | Size | What |
|---|---|---|
| 0 | 1 | not read by the simulator |
| 1 | 1 | the axes the simulator reads: 1 x, 2 y, 4 the rudder, 8 the throttle (without 4 or 8 their keys move them) |
| 2 | 16 x 2 | the control buttons (`sim.md` "The pilot's controls": 1 the trigger, 2 "next", `0x100` the gun mode, `0x200` the air brake, `0x1000`.. the cursor's) of each combination of the joystick's four buttons, bit 0 the first |
| `0x22`, `0x2A`, `0x32` | 8 each | the x axis, the y axis, the rudder: the centre, the dead zone, the lowest and the highest reading (16 bits each, signed) |
| `0x3A` | 2 | not read by the simulator |
| `0x3C` | 2 | the throttle's table's count of pairs |
| `0x3E` | 12 x 2 | the throttle's table: (reading, throttle) pairs by rising reading, six at most |

In the one file the original's editor wrote that was read (a 14-bit stick with an 8-bit twist and throttle): the axes
`0x0F`, the dead zones 0, the buttons' table a button a bit (the trigger, "next", the gun mode, the air brake), the
throttle's two pairs full at the lever's lowest reading and idle at its highest. `readJoystickCalibration` (nothing
for another size), `joystickCalibrationBytes`; `defaultJoystickCalibration`: this program's when the player has none,
in its own readings (`sim.md` "The joystick": every axis 0..`0x3FFF`, the centre `0x2000`, no dead zone, the same
buttons' table and throttle's direction; the flight takes off it the bits of the axes its device lacks, `sim.md`).
Tests: `tests/unit/sim/JoystickTests.cpp`.

## SHA-256

`Sha256::update` takes bytes in parts of any size, `finish` gives the digest and starts again, `Sha256::of` hashes
one span. Portable code only (no exceptions, allow-list headers). `sha256FromHex` is `constexpr`: the table of
`GameFiles.cpp` is checked at compile time, a wrong digit stops the build.

Tests (`tests/unit/data/Sha256Tests.cpp`): the empty string, "abc", the two-block messages and a million "a" of FIPS
180-4's examples; every length to 200 bytes given whole and in pieces of many sizes (the padding's one- and
two-block cases); hexadecimal both ways; the two files of SCE 1.5.
