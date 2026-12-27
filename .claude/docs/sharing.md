# Sharing missions and recordings

## Overview

A mission or a recording of the player's own given to somebody else. At home it goes over the network to a device whose
menu is open: the page SHARE lists the devices found, a press offers the file, the person there says KEEP IT or NO, and
what is kept is among their own files at once. This program's own: the original has nothing like it.

State: the packets and the course are built and tested over a network the test makes. **Planned**: what is kept
written into a folder, the pages, two programs on one computer; then the system's own sharing and a file received from
the system (`.claude/plans/sharing-plan.md`).

## Scope

Owns: the packets of the sharing and their course, what may be shared, what a device tells of itself, how a file that
comes is checked, named and kept. Does not own: the network game and its packets' head (`network.md`), the socket
(`platform.md`), the mission's and the track's file (`mission.md`), the menu's list and its other pages (`menu.md`).

## Key Files

- `src/net/Sharing.h`, `src/net/Sharing.cpp` — the course: the devices looked for, a file given, a file taken.
- `src/net/SharingPackets.h`, `src/net/SharingPackets.cpp` — the packets written and read.
- `src/net/NearAddresses.h`, `src/net/NearAddresses.cpp` — the addresses of the same networks (`GameSearch`'s too).
- `src/data/SharedFile.h`, `src/data/SharedFile.cpp` — the largest size, the safe name, how a sharing can end.
- `tests/unit/net/SharingTests.cpp`, `tests/unit/data/SharedFileTests.cpp` — the tests ("Tests").

## What is shared

- **Only the player's own files**: those of the user's folder (`missions`, `tracks`). A file of the game's folder has
  no SHARE, as it has no DELETE: the game belongs to its rights holders. A file of the user's folder that is byte for
  byte one of the game's folder's is a copy of it and is refused with the reason when SHARE is pressed. A mission
  changed in the editor and a recording of the player's flight are the player's.
- **No list of the game's files in the program**: the comparison is with the game's folder of this device, which every
  player has. So a mission added to that folder from elsewhere counts as the game's too: to share it, it is saved from
  the editor.
- **At most 16 MiB** (`kMostSharedBytes`): the game's largest recording has 1 MB.

## What a device tells of itself

Its name in the others' lists and in the question: the player's callsign when one is set, else the kind of the device
("Windows PC", "iPad", ...). Never the computer's name, the account's name or a path. A file goes under its own name
without its folders, with its mission's title.

A device can be found while its menu is open. In a flight, in the mission editor and after the program ended its socket is
closed, so nobody is asked there.

## The packets

Beside the network game's transport, on a port of its own, **10326**:

- The original knows the port 10325 alone, so it never gets a packet of this, and a menu open on the same computer
  takes the port from no host.
- The transport is a table of the players of one game with the original's delivery; two devices with a file have no
  game. Here the one who gets the file asks for what is missing, so nothing is acknowledged and nothing waits.

A packet has the network game's head and sum (`network.md` "Packets") with the kind 7, which the transport passes over.
Its data begin with the mark `SHARE` and the form's number 1 (6 bytes) and the kind (8 bits), then what the kind has;
numbers little-endian, a text in UTF-8 after its length (8 bits). A packet with a byte missing, one too many or a number
out of its range is as one that never came.

| Kind | From | Has |
|---|---|---|
| 1 who is there? | who looks | the question's number (32), by chance |
| 2 here | who is found | that number, the device's number by chance (32), its name |
| 3 offer | who gives | the sharing's number by chance (64), the giver's name, the file: mission or recording (8), size (32), SHA-256 (32 bytes), name, title |
| 4 asked | who gets | the sharing's number: the person is being asked |
| 5 want | who gets | the number, the first piece (16), a bit for each of the 64 from it on that is missing (64) |
| 6 piece | who gives | the number, the piece's (16), its bytes: 480, the last piece the rest |
| 7 end | who gets | the number, how it ended (`ShareEnd`) |
| 8 given up | who gives | the number |

### The course

- **Looking**: while the page SHARE is shown, kind 1 to the port 10326 of every address of the own networks, as the
  games are looked for (`network.md` "Finding a game"); a device is listed until 10 s pass without an answer.
- **Offered**: again every 500 ms until the other answers; the person there has 120 s.
- **Yes**: the one who gets the file asks for the first 64 pieces, then for the next ones when those are there, or
  again for the missing ones after 200 ms. The one who gives sends only what was asked for.
- **Whole**: the SHA-256 is compared with the offer's, the content is read by the checks of every mission and recording
  (`MissionSummary::sound`), then the file is written, and only then the end says "kept".
- **An end that got lost** is told again: the offer goes again when no piece is asked for, and the last ends are
  remembered. Kinds 4 and 5 for a sharing that is over are answered with kind 8, so a late offer asks nobody for long.
- **Gone**: 10 s without a word end it on both sides; so does a whole file not there in 5 minutes.

### What a stranger can do

- Only addresses of the device's own networks are heard, and only the address that offered a file changes its course.
- **Nothing is written before the yes**, and until then a packet holds no memory here but the offer's few words.
- **One question at a time**; another device's offer meanwhile is answered "busy". After three questions in a row
  without a yes nobody is asked for 5 minutes, and the device is not found meanwhile.
- The room for the file is taken only after the yes, of the size the person saw. A piece is taken once, only
  when it lies in the file and has its exact length.
- Nothing is encrypted: who listens on the home network can read a mission sent there.

## What is kept

- **The name** (`safeFileName`): of the sent name's last part the plain letters, digits, spaces and `-_()'`, any other
  sign an `_`; no folder, no name Windows keeps for itself (`CON`, `COM1`), at most 48 letters, `SHARED` when nothing is
  left; the extension by the kind, whatever was sent.

## Tests

- `tests/unit/net/SharingTests.cpp` (every platform): a device found and given a file; the same over a network that
  loses, doubles, delays and swaps, at the sizes about a piece and a round; packets damaged, changed with a right sum,
  forged, cut; no, no answer, given up, stopped; either side gone at each point; one question at a time and the quiet
  after three; too large, empty; another network; the network game's transport passes such packets over.
- `tests/unit/data/SharedFileTests.cpp` (every platform): the names.
