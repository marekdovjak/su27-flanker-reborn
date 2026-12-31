# The missions and tracks (`*.MIS`, `*.TRK`)

## Overview

A mission file holds a flight's start: its version, a head (the clock, the seed, the player's side, the skills, the
options), a title, a briefing and records (flight groups with their routes, ground and sea units, failures, the weather,
target marks, map hits, craters, the recorder's callsign). A track is a mission file followed by step records: what the
player pressed and moved at each 1/16 s step. State (M3 step 1): `data` reads both, every version and record kind with
the original's limits, as the original reads them for a track played or a mission flown; a damaged file is refused with
its reason. Since M6g step 10 it also writes a track of a mission flown as the original's recorder does ("Writing a
track"), and a mission from its structures ("Writing a mission"). Every mission and track of the game folder reads
(**verified** 2026-12-19). `sim` loads a mission into the simulation (`sim.md` "A mission loaded") and plays a track's
records step by step (`sim.md` "A track played").

## Scope

Owns: the format of `*.MIS` and `*.TRK` (read and written), the meaning of the head's and the records' fields as far as the files show
it, the original's limits and how it walks the records, the step records and where a track ends. Does not own: what
the simulation does with a mission (spawning, events, the skills' clamps, chance: `sim.md`), the keys'
effects and a track played step by step (`sim.md` "A track played", "The keys"), the network game and its track's
packets (`network.md` "A recorded network game"), the trace (`trace.md`), the reference flights
(`verification.md`).

## Key Files

- `src/data/Mission.h`, `src/data/Mission.cpp` — the version, the extra head, the head, the title and briefing, the
  records and their file structs, `Mission` (open, the records' cursor) and its errors.
- `src/data/MissionSummary.h`, `src/data/MissionSummary.cpp` — what a list shows of a file ("A mission's line in a
  list"); `src/data/GameText.h`, `src/data/GameText.cpp` — the game's texts made UTF-8.
- `src/data/TrackSteps.h`, `src/data/TrackSteps.cpp` — a track's step records, `TrackSteps` (open, the cursor) and
  where the track ends.
- `src/data/TrackWriter.h`, `src/data/TrackWriter.cpp` — a track written as the original records one: the head of a
  mission flown, the step records ("Writing a track").
- `src/data/MissionWriter.h`, `src/data/MissionWriter.cpp` — a mission written ("Writing a mission").
- `tests/unit/data/MissionWriterTests.cpp` — every record written and read back, the limits, the texts; every platform
  but Symbian, which has no editor.
- `tests/unit/data/TrackWriterTests.cpp` — the writer's head and every kind of step record read back; every platform.
- `tests/unit/data/MissionSummaryTests.cpp`, `tests/unit/data/MissionSample.h` — a file's line and the texts, on files
  written by the test (the header, which other tests use too); every platform.
- `tests/unit/data/MissionTests.cpp` — files written by the test, whole and damaged; every platform.
- `tests/unit/data/MissionGameTests.cpp` — the game's own files and the reference tracks (the desktop, with the game).

## The file

All numbers little-endian. A **string** is a 16-bit length and that many characters. **Read** unless marked.

| Part | Bytes | What it holds |
|---|---|---|
| the extra head (optional) | 4 + string | `.mit`, then a name (a string) |
| a network game's mark (optional) | 4 + 4 | `F=12`, then the number of the player who recorded it (32 bits, 0 the host) |
| the version | 4 | `FM10`, `FM11`, `FM12` or `FM15` |
| the head's length | 2 | 0x27 in every file of the game |
| the head | 0x27 | below; read right after its length, whatever the length says |
| the title, the briefing | 2 strings | found at the head's length + 6 bytes from the file's start (and after the extra head and the mark) |
| the records | | each a 16-bit length (of the type and the body), a 16-bit type, the body; to a length of 0 |
| the track's mark | 2 | `0x000D` right after the 0 length: the step records follow |
| the step records | | "The step records" |

- **The versions** are compared as 32-bit numbers, `FM10` < `FM11` < `FM12` < `FM15`. Any other is the original's
  fatal error 6. `F=12` (also after an extra head) is a network game recorded (`network.md` "A recorded network
  game"): played as a track only, `isNetworkGame()` and `networkPlayer()` say so; opened to be flown it is refused with
  its own message (`NetworkGame`).
- **The extra head**: the original keeps the name as a C string and finds the title its length up to the first 0 byte
  + 6 bytes further than without one. No file of the game has one.
- **The title and the briefing** are kept up to their first 0 byte and cut to 128 and 16,000 characters. The
  simulator shows neither; it carries them into tracks, the title into the debriefing (`debriefing.md`).
- **Played or flown**: a track played (the original's `p` option) reads its records as its own version. A mission flown
  live (`m`) is `FM15` from before its records: an older file's flight groups then take a starting waypoint from the 2
  bytes after their record (the next record's length, or the 0 that ends the records). `T_FREEF.MIS` and
  `T_FTOFF.MIS` (`FM10`, one flight group each) flown so give their group the starting waypoint 0 (the reading
  **verified** 2026-12-19 by the game test); in the air it then counts as 1, from a runway the aircraft starts at the
  point 0 whatever the file says. `Mission::open`
  takes which (`MissionStart::Play`, `Fly`); `readAs()` is the version the records are read as. A track's file flown
  is read as a mission: its records only, its step records never (**read**). The other effects of the version (an
  `FM10` track's map library, the airfields, the drawing's prediction) are the loading's.

### The head

| Offset | Size | Field |
|---|---|---|
| `+0x00` | 2 | read by nothing |
| `+0x02` | 4 | `clock`: the clock at the start, in 1/16 s steps (the time of day): the first step's clock after it is this + 1 (**verified** 2026-12-19, `AIR1` and its reference) |
| `+0x06` | 4 | `stamp`: the random generators' seed (**verified** 2026-12-19, the reference's `seed`); a mission flown live takes the system's time instead (the milliseconds since the system's start, **read**); the original's editor saves 0 for a mission. This program: a mission flown from the menu or the editor takes the system's time too (`app.md` "The start"), any other flight `--seed`, 0 without it |
| `+0x0A` | 1 | the player's side (a flight group with the player sets it again) |
| `+0x0B` | 1 | the mission's class in the original's editor, 0..4 (`editor.md` "The class and the password"); in the simulator `1`: an aircraft without the stores' drag gets kind `0xFF` |
| `+0x0C`, `+0x0D` | 1, 1 | the lowest and the highest skill |
| `+0x0E` | 1 | the options: 1 a lenient touchdown, 2 no view keys, 4 fly on, 8 the map shows every object |
| `+0x0F` | 1 | 0 |
| `+0x10` | 12 | where the camera of the editor's map stood: x, its height (16,000,000 at first, 500 km), z (32 bits each, 1/32 m; `editor.md` "The map") |
| `+0x1C` | 2 | the length of the class's password |
| `+0x1E` | 8 | the password, scrambled |
| `+0x26` | 1 | the damage level 0..3 (more is 3): the player's strengths and health shifted left by it |

## The records

The original reads a record by its type, then seeks past its length; a type it does not know is walked past. The
length is not checked against what the type's reader takes, and the readers check only the limits below (each a fatal
error 6).

| Type | Body | What |
|---|---|---|
| 1 | 20 + 4 × extras + 18 × waypoints (+ 2 from `FM15`) | a flight group: the record, the extra values, the route, from `FM15` the starting waypoint (older files start at 1). Limits: side at most 4, type at most `0x27`, at most 32 waypoints and 12 extra values |
| 2 | 21 | a ground or sea unit: flags (`0x40` by chance, `0x80` destroyed before the mission), a number, the side (at most 4), the type (below `0x1E` a unit type, `0xFF` an object of the kind, others make nothing), x, y, z, the heading, the skill, the kind |
| 8 | 10 | a failure of the player's aircraft: the systems' bits, the steps until it fails (0: a random time up to the third value), that limit |
| 10 | 52 | the weather: the air's density (`0x4000` = 1) and the speed of sound at sea level, the engines' fuel and thrust scales, the turbulence (a limit and three height bands), the wind high and low (x, y, z), 12 bytes read by nothing, the cloud layer's height (32 bits), 4 bytes, clouds (16 bits: 1, anything else none), 2 bytes |
| `0xC` | 13 | a target mark: a mode (1: the object marked gets the player's side when it has none; any other: the other side's), x, y, z (`sim.md` "The mission's targets, hits and craters") |
| `0x15` | 20 | a hit on the map's objects: x, y, z, the damage, the radius (16 bits each), the clock |
| `0x16` | 20 | a crater: the kind, x, y, z, the heading, the clock |
| `0x1E` | 11 | the callsign of the player who recorded the track (written into a track recorded from a mission flown) |
| `0x4352` | 4 | this program's own, not the original's, which walks past it: the corrections of a track's flight, 32 bits (`corrections.md`; `kCorrectionsRecord`) |
| `0x4F44` | 1 | this program's own too: the object detail a track's flight was flown with, 0 to 3, when that was not the game's own `su27.ini` (`kObjectDetailRecord`, written after the corrections'; `sim.md` "A flight's object detail"). A track without it is played with the game's own, as the original plays one |

A flight group's record (20 bytes): flags (`0x40` by chance), a number (set while it spawns), the side, the type (below
14 an aircraft type, up to `0x27` a Su-27's flight model with the kind `type + 0x141`), the aircraft minus 1, the task
(a bit number), the waypoints, the extra values, 4 pilot bytes (4 the player, else a skill), the fuel in kg (32 bits; the
code's `pilots[4..7]`), the steps before it comes (32 bits). What the tasks, the waypoints' kinds and the extra values
mean: `editor.md`. A waypoint (18 bytes): x, y, z (32 bits), the speed, the kind (0 a turning point, 1 take-off, 2 landing, ...),
on the first point the aircraft (16 bits each).

### The weather's own numbers

The 12 bytes from `+0x1C`, the 4 at `+0x2C` and the last 2 of the weather's record are read by nothing in the
simulator. The original's editor keeps in them what the player set, 16 bits each: the temperature in °C (-15 to 35),
the pressure in hPa, the wind high up (its speed, then the direction it blows from in degrees), the wind near the
ground the same way. A wind's speed is in 1/2 m/s (1/32 m per 1/16 s step, as the flight model takes it); the player
sets it in km/h. At `+0x2C` is the cloud layer's top (32 bits, 1/32 m); the last 2 bytes were not settled. The rest
follows (all 74 weather records of the folder agree, 2026-12-26; divisions cut towards 0 unless said):

- `t` = (temperature - 15) × 16,384 / 288, `p` = pressure × 16,384 / 1,013.
- The density and the thrust scale: `p - t`. The speed of sound: `t / 2 + 0x4000`. The fuel scale: speed of sound ×
  `p` / density (within 1).
- A wind's x and z: its speed times the cosine and the sine of the direction + 180°; y 0.
- The low band's turbulence is 0; the limit, the middle and the high one are twice what the player sets.

### How the records end

The original reads through its memory stream: a read at or past the end fails and stays failed; a seek goes anywhere.
So the records end at a length of 0, or where a length's read fails (the file's end), or after a record whose length
runs past the end (the next read fails). A record whose body the reader reads past the end is the fatal error 6.
`Mission::recordsEnd()` says which: `Zero`, `FileEnd`, `PastEnd`. The bytes after the 0 length are not read unless
they are the track's mark. Only a 0 followed by the mark makes a track (`isTrack()`, `stepsOffset()`); a file read as
a track without it is flown as a mission.

### What this reader refuses

`Mission::open` checks every record before anything is used, as the original would read it, and more: a damaged file
is refused with its reason (`MissionError`) and the byte where the faulty part starts (`badOffset()`), never read out
of its bytes.

| Error | When |
|---|---|
| `NoVersion`, `UnknownVersion`, `NetworkGame` | fewer than 4 bytes (also after the network game's mark); no known version; `F=12` to be flown |
| `ExtraHeadCutShort`, `HeadCutShort`, `TextCutShort` | the extra head, the head or a string runs past the end (the original reads on with nothing, so such a mission has no records) |
| `RecordCutShort` | a record's length or type, or the body of a type the original reads, runs past the end (fatal error 6); for an older file flown, also the 2 bytes after a flight group |
| `RecordSize` | a record the original reads whose length is not the size it reads (the original reads it misaligned), or a length of 1; read as `FM15`, a flight group of an older file's size is taken (its starting waypoint the 2 bytes after it: an older file flown, or a track recorded from one, "Writing a track"). No file of the game has one |
| `GroupSide`, `GroupType`, `GroupWaypoints`, `GroupExtras`, `UnitSide` | the original's limits (fatal error 6) |
| `GroupAircraft` | more than 8 aircraft: the original does not check it and reads the pilots past its record's 8 |

A record of a type the original walks past that runs past the end is not refused: the original reads such a file
(`PastEnd`).

## The step records

After the mark, step bytes and then records, each record followed by the step bytes to the next. **Read**, and the
format **verified** 2026-12-19 on every track of the game folder.

- **Played** (`sim.md` "A track played"): each record is read as its step starts, its keys through the key handler,
  the controls and look angles it holds given to the pilot's controls every step from then on (**verified**
  2026-12-19: `AIR1`'s and `SWEEP1`'s controls at every step of their references).
- **The step bytes**: the steps from the record before (from the flight's start for the first); `0xFF` adds 255 and
  another byte follows. A record is read in the step whose clock is the head's clock + the steps so far
  (`TrackRecord::step`, 0 the first step). Several records can fall in one step (0 steps between them).
- **A record**: a flags byte, then its parts:

  | Flags | What follows |
  |---|---|
  | `& 0x0F` | that many key bytes: the scan code (`trace.md` "CTRL"), `+ 0x80` when let go. A record holds at most 15 |
  | `0x80` | the controls that changed: a mask byte, then a 16-bit value for each of its bits: bits 0..5 the controls (the keyboard's control bits, the buttons, pitch, roll, rudder, throttle), `0x40` the look azimuth, `0x80` the look elevation |
  | `0x10` | a network packet: its size (16 bits), the sender (32), the recording player's time when it was taken in, in ms (32), its bytes (the sender's own time first). No track of the game has one |
  | `0x60` | both set in every record the original writes |

- **The look elevation's bit**: the original's recorder gives it the mask's next free bit, `0x80` when the azimuth
  changed too but `0x40` when it changed alone, which the player reads as the azimuth (a slip, kept: such a track
  replays a look up or down as a look sideways).

### Where a track ends

- **The end** (`TrackSteps::end()`, `lastStep()`): the original reads a step's records as the step starts
  and stops playing when a read of step bytes fails: the flight ends in the step of the last record, after its keys,
  and that step does not run (`FileEnd`; **verified** 2026-12-19: `SWEEP1.TRK`'s last record is read in step 1,488 and
  its reference has steps 0..1,487). A record with the controls' flag but not both `0x60` bits ends it after its keys
  and its mask (`EndRecord`; no track of the game has one). A track's own keys can end the flight earlier: `AIR1.TRK`
  presses Escape in step 1,499, its reference ends with that step, and its records go on to step 1,512 (**verified**
  2026-12-19; this program's run ends so too). Of the game's tracks this program plays to their end (`sim.md`
  "Tests") 11 end by their own quit.
- **Cut short**: a file that ends inside a record is read as far as it goes; the original's reads past the end fail
  and it stops at the next step bytes (`CutShort`, `TrackRecord::cutShort`; the record's `keyCount` counts the key
  bytes in the file). What the original does with a key byte it failed to read is not known (**guess**: its last key
  again). A record of no bytes after the last step bytes is such a record. A track with no record at all is refused
  (`NoRecords`).

## Writing a track

**Read** 2026-12-24 (the original's recorder: its option `o"<file>"`, the mission read with it, the main loop's
record), written by `data::writeTrackHead` and `data::TrackStepWriter` (`src/data/TrackWriter.h`), the simulation's
part in `sim.md` "A flight in a window". The original records a track only when its editor starts the flight so
("Starts mission and records a video sequence"); it has no key for it. This program records a mission flown
(`reborn --record`, the window's setting `record`: `app.md`); a track played is not recorded here (the original can).
A network game's mark, the head of a joiner's track and its packets: `network.md` "A recorded network game".

- **The file** is written as it goes, never shortened (the original opens it to write over and does not cut it: a
  track shorter than the file it replaces keeps that file's tail; this program's file is made new); each record goes
  out as it is written, so a flight cut off leaves a track whole up to its last record.
- **The head**, as the mission is read: the version `FM15` (a mission flown is FM15 whatever its file's version), the
  head's length `0x27` and the head as the flight applies it (its stamp the flight's seed: the original's the system's
  time, this program's the time too for a flight from the menu, else `--seed`), the title and the briefing as the original keeps them (to the first 0 byte, at most
  128 and 16,000 characters), then the record `0x1E` (length `0xD`) with the player's callsign (11 bytes, `su27.ini`'s:
  `data.md` "The settings"; in a network game the one of `app.md` "The callsign"), with corrections on their record
  `0x4352` (`corrections.md`; one that the mission itself carries is left out), then every record of the mission in
  its order as it lies in the file, any type (its length and its bytes; a track's file flown gives its records, not its
  steps), then a length of 0 and the mark `0xD`. An older mission's flight groups are copied at their own size: played
  as `FM15`, each reads its starting waypoint from the 2 bytes after it (the next record's length, or the records' 0),
  as the mission flown read it (`Mission::open` takes such a group in an `FM15` file). A record that runs past the
  mission's end is the original's fatal error 6 when it records (its copy reads past the end): such a mission is not
  recorded here.
- **A key**: every key the main loop takes from the key queue before a step, before the key handler sees it, but three
  the original leaves out pressed (their let go are written): S (the pause) without the view modifiers, A (the time
  accelerated) and T (the trims cleared, which a track played does not read) with Ctrl or Alt (`sim.md` "The keys").
  At 15 keys the record is written at once and the next one starts with 0 steps.
- **The controls**: at each step's start, after the pilot's controls are read (`sim.md` "The step"), the six controls
  and the look angles that differ from those last written (0 at the start) are put in the record with their mask, the
  look elevation in the mask's next free bit (`0x40` when the azimuth did not change: the slip of "The step records").
- **A step's end** (after the clock's step): a record with anything in it is written with its flags `0x60` set and the
  steps since the one before (the first's from the flight's start: 0 when step 0 has keys or controls); the next then
  counts from 1. A step with nothing adds a step to the record being written, and at 255 a bare `0xFF` is written and
  the count starts again from 0.
- **The end**: the record being written when the flight ends is not written (the original's end closes the file;
  only its crash box writes it). So the steps after the last record are counted but never closed by one, and a track
  played ends in its last record's step, which does not run ("Where a track ends"): its replay has the steps before
  its last record's, the same as the flight's own (`verification.md` "Record and replay").
- **What a replay cannot give back**: the pilot's own state that the controls do not carry (the trims, the keyboard's
  pitch step: `sim.md` "A track played"), a look turned up or down alone (replayed sideways), the pause and the time's
  speed. The original's replay is the same.

## Writing a mission

`MissionWriter` writes a mission from its structures: the version, the head with its length `0x27`, the title and the
briefing (to the first 0 byte, at most 128 and 16,000 letters), the records in the order given, the length of 0. A type
the reader walks past is given as bytes. A record the reader would refuse is refused with the reader's own error and
nothing is written from there on, so what is written opens.

- **Written in its own version, a mission gives its file's bytes** up to the records' end: all 217 sound missions of the
  game folder (**verified** by the game test). What lies behind the records (`Mission::afterRecords`: three of them have
  a track's tail) is the caller's to keep. An extra head is not written, and a head of another length becomes `0x27`; no
  file of the game has either.
- **An older mission written as FM15** gets starting waypoints. Opened to be played its groups have 1, as the original's
  editor writes them; opened to be flown they have what the flight reads after them ("Played or flown"). Either copy
  flew its first 1,500 steps the same as its file at every step (2026-12-26, `reborn-headless` with one seed: `T_FREEF`,
  `T_FTOFF`, `T_CAS_2`, `S_LEAD_8`, `battle1`, `TIMED1`).
- **Texts** come from UTF-8 by `gameTextFromUtf8`: the code page's letter or a `?` (how many is told), a briefing's
  lines ended by CR LF as nearly all the game's are.

## A mission's line in a list

`summariseMission` makes it of a file's bytes, which need not stay; the menu's list shows it (`menu.md`).

- **The title and the briefing** are one byte a letter; read as Windows' Western code page and given in UTF-8. The
  game's files are plain ASCII but for one byte of one briefing (`0x85`, the three dots there), so the code page is a
  **guess** that fits it. A title is one line: control bytes are spaces, none at its ends.
- **The time of day** is the head's clock within a day (`0x151800` steps of 1/16 s).
- **The player** is the first flight group whose first pilot is 4 in a type he can fly (0, or one past the types'
  table: `sim.md`): its side, type and number of aircraft. No such group: the head's side, nobody the player; the file
  still counts as sound.
- **A mission for two** (`joinable`): a Su-27's flight group (type 0) whose first pilot is 5, the player who joins
  (`network.md` "Who flies which group"). Its side is kept: another than the player's makes the two enemies
  (`against()`).
- **The sides' names**: 0 unknown, 1 Russia, 2 Ukraine, 3 the USA, 4 Turkey (**read**: the order of the original
  editor's names, as many as the sides its reader allows); with `--side-names plain` friend and enemy (`app.md`).
- **The weather** in a few words: clouds or none, and the wind near the ground by its parts in the record; a mission
  without a weather record has neither.
- **A track's length** is its last record's step; a key in it may end the flight before.
- **Damaged** is what `Mission::open` refuses, a track without step records, and a file whose records run past its end
  before any player's group: the simulation would fly such a one as an empty world. Four missions of the game folder's
  added ones are so (`HMASP`: `MISSION4`, `MISSION5`, `POWERUP`, `WARMUP`).

## The game's files

**Verified** 2026-12-19 on the developer's game folder (`MISSION` and `New missions`, the game test):

- 221 missions (218 `FM10`, 3 `FM15`) and 124 tracks (35 `FM10`, 87 `FM11`, 2 `FM12`) read; every record of a type
  the original reads has exactly its size; no file has the extra head, a network game, a packet or an `EndRecord`.
- Four missions of `New missions/MISSIONS/Competition/HMASP` (`MISSION4`, `MISSION5`, `POWERUP`, `WARMUP`) were
  damaged by a conversion of their line ends (each line feed got a carriage return before it): their briefing is
  longer than its length, so the original's records start inside its text, the first one runs past the end, and they
  have no records (`PastEnd`).
- Three missions (`T_S300`, `LST_KILL`, `TIMED1`) carry a track's mark and steps after their records: the original
  never shortens a file it writes over, so a mission saved over a longer track keeps the track's tail. Played, they
  are tracks.
- Three tracks of `New missions` (`ME73S27`, `SPD_REC`, `WES'S`) end inside their last record (`CutShort`).

## Tests

- `tests/unit/data/MissionTests.cpp` (every platform, Symbian with A and B included): a file with every record kind;
  each version with a flight group at every limit and `FM15`'s starting waypoint; an older file flown; the extra head
  (a name with a 0 byte in it too); a network game; an FM15 file's group of an older size (its starting waypoint
  after it, played and flown); the title and briefing cut, a head of another length; the records'
  three ends and the mark; damaged files: cut in the head, the strings and every record, each limit past the original's,
  lengths other than a record's size; the file cut at every length and every byte changed (refused or read, never past
  its end); a track's records with every part, steps of 255 and more, a record that ends the track, no records, a last
  record cut at every length, every byte changed.
- `tests/unit/data/MissionWriterTests.cpp` (every platform but Symbian): every record in every version written, read and
  written the same; the texts cut; each limit refused with nothing written; a full sink; the code page there and back.
- `tests/unit/data/MissionGameTests.cpp` (the desktop, with `REBORN_GAME_DIR`; the references with
  `REBORN_TRACES_DIR`; without them the cases pass with a message): every `*.MIS` of the game folder and its subfolders
  read played and flown, every `*.TRK` read to its last record; `AIR1.TRK` and `SWEEP1.TRK` against their references:
  the seed, the first clock, the records up to the reference's last step and its end (the file's end or the track's
  Escape); `T_FREEF.MIS` and `T_FTOFF.MIS` flown; every sound mission written the
  same byte for byte, and its FM15 copy read by the flight as the file is; the line of every mission and track, the four
  damaged ones named.
- `tests/unit/data/TrackWriterTests.cpp`, `tests/unit/data/MissionSummaryTests.cpp` (every platform): "Key Files".
