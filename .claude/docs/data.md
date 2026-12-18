# data

## Overview

The library of the game's files: the game folder and its check, later the `*.LBB` libraries, `FSIM.LBB` as a data
source, the file structs and their converters (`architecture.md` "Data"). State (M1 step 3): SHA-256 and the list
of files that say a folder holds SCE 1.5. It reads no file itself: the program reads them through the platform and
gives `data` the bytes.

## Scope

Owns: `src/data/`, what the game folder must hold, the formats of the game's files as they are implemented. Does not
own: reading files from the system (`platform.md`), the program's messages (`app.md`), the rules of portable code
(`.claude/rules/core-code.md`).

## Key Files

- `src/data/Sha256.h`, `src/data/Sha256.cpp` — SHA-256 (FIPS 180-4) of bytes given in parts; digests to and from
  hexadecimal.
- `src/data/GameFiles.h`, `src/data/GameFiles.cpp` — the game's name and the files of SCE 1.5 with their SHA-256s.
- `src/data/CMakeLists.txt` — the target (`build.md`).
- `tests/unit/data/` — SHA-256 on the standard's vectors, the list of files.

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

## SHA-256

`Sha256::update` takes bytes in parts of any size, `finish` gives the digest and starts again, `Sha256::of` hashes
one span. Portable code only (no exceptions, allow-list headers). `sha256FromHex` is `constexpr`: the table of
`GameFiles.cpp` is checked at compile time, a wrong digit stops the build.

Tests (`tests/unit/data/Sha256Tests.cpp`): the empty string, "abc", the two-block messages and a million "a" of FIPS
180-4's examples; every length to 200 bytes given whole and in pieces of many sizes (the padding's one- and
two-block cases); hexadecimal both ways; the two files of SCE 1.5.
