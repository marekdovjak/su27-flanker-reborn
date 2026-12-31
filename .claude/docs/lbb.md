# The libraries (`*.LBB`)

## Overview

The game keeps most of its data files in four libraries: `MAP.LBB` and `MAP0.LBB` (the map's `*.map` files),
`FS.LBB` (fonts, sounds, the HUD's layouts and more) and `SHPLIB.LBB` (the models and the object kinds' list
`shplib.bin`). `FSIM.LBB` has the same extension but is the simulator itself (`data.md` "FSIM.LBB as data"). State
(M2 step 1): `data` reads a library given as bytes (both versions, every damaged case refused with a reason), checks
each file's CRC-16 and finds a name as the original does; the lookup of a data file over the libraries and then the
game folder is in place. The data viewer reads the four libraries and finds its files so (`app.md`).

## Scope

Owns: the libraries' format, the CRC-16 and its table, the lookup of a data file. Does not own: the game folder and
its check (`data.md` "The game folder"), reading files from the system (`platform.md`), what the files inside the
libraries hold (their own docs: `pictures.md`, `map.md`, `models.md`, `audio.md` and others).

## Key Files

- `src/data/Crc16.h` — the CRC-16 (polynomial `0x1021` from 0), its table made at compile time, the table's bytes as
  the key.
- `src/data/Library.h`, `src/data/Library.cpp` — the head and directory records, the key's XOR, `Library` (open, find,
  read) and its errors.
- `src/data/FileLookup.h`, `src/data/FileLookup.cpp` — the libraries' file names, the slots, `FileLookup::find`.
- `tests/unit/data/LibraryTests.cpp` — libraries written by the test, whole and damaged; every platform.
- `tests/unit/data/LibraryGameTests.cpp` — the game's own libraries and `FSIM.LBB` (the desktop, with the game).

## The format

**Read**, and **verified** 2026-12-19 on the four libraries of SCE 1.5 (all open, every file's CRC matches, every
name is found by the halving below).

A library is a head, a directory and the files' bytes, all little-endian:

| Part | Bytes | What it holds |
|---|---|---|
| the head | 12 | `BSGLIB` (6 bytes), the version (4 bytes: `1.00` or `2.00`), the count of entries (16 bits) |
| the directory | 24 per entry | right after the head, the entries one after another |
| the files | | at the offsets their entries give |

An entry:

| Offset | Size | Field |
|---|---|---|
| 0 | 14 | the name, lower case, ended by a 0 byte (so at most 13 characters) |
| 14 | 2 | the size: the bytes the CRC covers, and the file's size as the loader gives it to its caller |
| 16 | 2 | the stored size: the bytes read from the offset |
| 18 | 2 | the CRC-16 of the first `size` bytes |
| 20 | 4 | the offset of the file's bytes in the library (signed) |

So no file in a library is larger than 65535 bytes.

**The key**: the head and the directory are hidden by XOR with the 512 bytes of the CRC-16 table (below) as the
original keeps it in memory, each of its 256 entries little-endian. The head is XORed from the key's byte 0, the
directory again from byte 0 at its own start (directory byte *k* with key byte *k* mod 512). In version `1.00` each
file's bytes are hidden the same way, from byte 0 at the file's start; in `2.00` they are plain. All four libraries of
SCE 1.5 are `2.00` (**verified** 2026-12-19).

What the four files of SCE 1.5 also show (**verified** 2026-12-19): the size and the stored size of every entry are
equal; the names are sorted and lower case; the files lie one after another from the directory's end; `MAP.LBB` carries
bytes after its last file that no entry names.

## The CRC-16

The polynomial `0x1021`, the high bit first, from 0, nothing XORed at the end (the variant also known as XMODEM): a
byte at a time, `crc = table[(crc >> 8) ^ byte] ^ (crc << 8)` in 16 bits, the table entry *n* being the CRC of the
byte *n* (**read**). The original keeps the table in `FSIM.LBB` at `0x4621D8` (256 entries of 16 bits); the table
`Crc16.h` makes equals it byte for byte (**verified** 2026-12-19, the local test). The same CRC checks the network
game's packets (**read**; `network.md` "Packets").

## Reading a library

The original opens a library by reading and showing its head: no head, no `BSGLIB` or no entries is a failed open,
and the library stays in its slot without a file, so it finds nothing. The directory is read and shown on the first
look-up. A file is read by its entry: `storedSize` bytes from the offset, shown in `1.00`, then the CRC of the first
`size` bytes compared; a CRC that differs, or a seek or read that fails, is the original's fatal error 5 naming the
file, which ends the game (**read**).

`Library::open` takes the whole library as bytes (the program reads the file through `platform`) and checks more than
the original before anything is used, so a damaged library is refused with its reason (`LibraryError`), never read out
of its bytes:

| Error | When |
|---|---|
| `NoHead` | fewer than 12 bytes |
| `NotLibrary` | the shown head does not start with `BSGLIB` |
| `UnknownVersion` | the version is neither `1.00` nor `2.00`. The original takes any version but `1.00` as plain files; no library of the game has another, so another one is taken as damage |
| `Empty` | no entries |
| `DirectoryCutShort` | the file ends inside the directory |
| `EntryName`, `EntrySizes`, `EntryOutOfFile` | an entry's name has no 0 byte, its size is larger than its stored size, or its stored bytes are not all in the file (a negative offset included); `badEntry()` names the entry. The original finds these only when that file is read, or reads past its buffer |

`Library::read` copies a file's `size` bytes into the caller's buffer, shows them in `1.00` and checks the CRC:
`WrongCrc` where the original ends the game; the caller decides (`sim`'s `loadGameData` refuses the game's data
with a `GameDataError`). None of this changes what a whole library gives: the checks only refuse.

## Finding a name

As the original (**read**): the caller's name is lower-cased (A to Z only, the C library's `"C"` locale) and the
directory searched by halving, as if sorted, comparing bytes unsigned up to the first 0 byte: the lower bound 0, the
upper the last entry; while lower < upper the middle (`(lower + upper) >> 1`) is compared, equal returns it, less
moves the lower bound past it, greater makes it the upper bound; at the end the entry at the lower bound is compared
once more. A one-entry library goes straight to that last comparison. An unsorted directory can miss a name it has
(the test shows one). A name longer than 13 characters is in no entry. `Library::find` is this search; the name is
taken as a C string (up to a 0 byte in it).

## Finding a game file

The original's loader of a data file (**read**) asks its open libraries slot by slot, the first that has the name
gives the file; a name in no library is read from the game folder as a plain file (by its lower-cased name, which on
Windows finds the same file). There are 2 slots (the count `FSIM.LBB` keeps at `0x462D08`, **verified** 2026-12-19
by the local test):

| Slot | Library |
|---|---|
| 0 | `MAP.LBB`; for an `FM10` file (the demo tracks) `MAP0.LBB` in its place, but an `FM10` mission flown live (read as `FM15`, `mission.md`) has `MAP.LBB` (**verified** 2026-12-19 by `T_FTOFF_CLIMB`'s ground heights, `map.md`); while the object kinds load (`shplib.bin` and the models), `SHPLIB.LBB`, the map's library put back after |
| 1 | `FS.LBB` |

`FileLookup` holds the slots (`setSlot`, a library or nothing) and `find(name)` gives the library and the entry, or
no library: the file of that name in the game folder, which the program reads through `platform` (on a file system
that tells case apart, found in any case, `platform.md` "The files' names in any case"). A library that did
not open finds nothing, as in the original.

## Tests

- `tests/unit/data/LibraryTests.cpp` (every platform, Symbian with A and B included): the CRC on the standard check
  value (`123456789` gives `0x31C3`) and in parts, entries of the table; the key from any byte, wrapping at 512;
  libraries of both versions written by the test, every file read back; names in upper case, too long, before the
  first and after the last, a one-entry library, bytes above `0x7F`, an unsorted directory the halving misses names in;
  damaged libraries: cut in the head, the directory and a file, no `BSGLIB`, not hidden, an unknown version, no
  entries, offsets negative and past the end, a stored size past the end, a size larger than the stored one, a name
  without its 0 byte, a wrong CRC in each version, a buffer too small, a read from a closed library; the lookup's
  slots in order, a closed library and an empty slot.
- `tests/unit/data/LibraryGameTests.cpp` (the desktop, with `REBORN_GAME_DIR`; without it the cases pass with a
  message): the four libraries open as `2.00`, every file reads with its CRC matching and every name, given in upper
  case, is found at its own index; the lookup over `MAP.LBB` and `FS.LBB` and with `SHPLIB.LBB` in slot 0; the CRC-16
  table and the count of slots equal those in the player's `FSIM.LBB`.
