# Sharing missions and recordings

## Overview

A mission or a recording of the player's own given to somebody else. The main way is the system's own window (AirDrop,
mail, messages, a device near by), which SHARE opens at once. The second one is the home network, straight to a device
whose menu is open: the page SHARE lists the devices found, a press offers the file, the person there says KEEP IT or NO, and
what is kept is among their own files at once. The other half: a file that comes from the system, dropped onto the menu's window or opened with
the program, is asked about the same way ("Received as a file"). This program's own: the original has nothing like it.

State: both ways are built. The system's window was seen on Windows, on the Mac and in the simulators of the iPad and the
iPhone; Android's is built, not run. The way at home is tested with two programs on one computer, and Marek gave a mission
from an iPad to an iPhone by it (2026-12-29). By the system's window he put a mission
into the Files app on the iPad and opened it in the game from there (the same day); from one real device to another no file has gone so
yet, since AirDrop does not work on his. A file received is tried on Windows, on the Mac, in Android's emulator, in the simulators
of the iPad and the iPhone and on that iPad.

## Scope

Owns: the packets of the sharing and their course, what may be shared, what a device tells of itself, how a file that
comes is checked, named and kept, the question about it. Does not own: the network game and its packets' head (`network.md`), the socket and
how a file comes from the system (`platform.md`), the mission's and the track's file (`mission.md`), the menu's list and its other pages (`menu.md`).

## Key Files

- `src/net/Sharing.h`, `src/net/Sharing.cpp` — the course: the devices looked for, a file given, a file taken.
- `src/net/SharingPackets.h`, `src/net/SharingPackets.cpp` — the packets written and read.
- `src/net/NearAddresses.h`, `src/net/NearAddresses.cpp` — the addresses of the same networks (`GameSearch`'s too).
- `src/data/SharedFile.h`, `src/data/SharedFile.cpp` — the largest size, the safe name, how a sharing can end.
- `src/app/KeptFiles.h`, `src/app/KeptFiles.cpp` — a file from outside checked and written among the player's own; a
  copy of the game's own found.
- `src/app/FileSharing.h`, `src/app/FileSharing.cpp` — the course with a socket, the page and the question fed.
- `src/app/ReceivedFiles.h`, `src/app/ReceivedFiles.cpp` — what the system gave: looked at, asked about, kept.
- `src/menu/SharePage.h`, `src/menu/SharePage.cpp` — the page SHARE and the question over any page.
- `tests/unit/net/SharingTests.cpp`, `tests/unit/data/SharedFileTests.cpp`, `tests/gl/KeptFilesTests.cpp`,
  `tests/gl/GivenFilesTests.cpp`, `tests/tools/ShareFlights.cmake`, `tests/tools/ReceivedFlights.cmake` — the tests ("Tests").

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

A device can be found while its menu is open (`FileSharing::look`). In a flight, in the mission editor and after the
program ended its socket is closed, so nobody is found or asked there; who was in the middle of a sharing with it is told. The same
holds with the setting `sharing` off (`app.md` "The settings"), but for the page SHARE: a file can be given from there,
by a socket at any free port that lives as long as the page. **Off by default** (Marek, 2026-12-27): with it on, a system's
firewall may ask about the program as soon as the menu is open for the first time, and the home network is only the second
way. So who wants to be given files at home turns on SETTINGS, GAME, "Take shared missions"; the page SHARE says so while
it finds nobody. A script's menu (`--menu-script`) is found only with `--net-address`.

The socket is opened anew when the window was not seen for a while (a phone takes it from a program in the background)
and when the device's own addresses are others (another Wi-Fi).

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
- **Offered**: again every 500 ms until the yes or another end, also while the person there is asked; they have 120 s.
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
- **One question at a time**; another device's offer meanwhile is answered "busy". What came of a file is read before
  the next question is shown: the one who gives the next file waits. After three questions in a row
  without a yes nobody is asked for 5 minutes, and the device is not found meanwhile.
- The room for the file is taken only after the yes, of the size the person saw. A piece is taken once, only
  when it lies in the file and has its exact length.
- Nothing is encrypted: who listens on the home network can read a mission sent there.

## The pages

- **SHARE** stands at a mission and at a recording of the player's own (`menu.md` "The pages") and in the mission editor,
  which saves its work first (`mission-editor.md` "The files"). The file is read when it is
  pressed; what cannot be shared says why and no page opens: damaged, too large, a copy of the game's own.
- **The system's window** (`platform.md` "Sharing a file") comes by itself when the page opens, since the press on SHARE was
  the wish; its button SHARE… stands first and opens it again. What becomes of the file there is the system's: the page
  is told nothing. Where a system has no such window there is no button, and the devices have the first place. A
  script's menu has it only after the line `system`, so no test opens a window on somebody's screen.
- **The page** (`SharePage`): the file, the devices found with their addresses, a press offers it. Below them how it
  goes: waiting for a yes, how much is there, with CANCEL; then what came of it, and the devices can be pressed again.
  "No network" when the device has none. Leaving the page gives the file up.
- **The question** (`ShareQuestion`) lies over whatever page of the menu is shown: who, the address, the title, the
  name it would get, the size; KEEP IT or NO. The keys are on NO and Escape is a no. Its buttons work only a moment
  after it came (`kHeldBack`), so a press meant for the page below answers nothing.
- **After it**: how much is there, with STOP; then "It is yours" with the name it has and SHOW IT, which opens the list on
  it, or why there is nothing.

## Received as a file

A mission or a recording that the system gives the program (`platform.md` "A file given by the system"): dropped onto
the menu's window on Windows and the Mac, opened with the program or shared to it from another one on the iPad, the iPhone,
the Mac and Android. `ReceivedFiles` feeds the same question. The setting `sharing` has no part in it: that one is about the home network.

- **When**: once the menu is shown, its list read and no other question or message open. A file opened with the program
  waits so through a flight and the editor; a drop there is nothing, and the pointer shows so.
- **What a file is**: by its name's end (`.mis`, `.trk`, in any case), as the menu's list takes it; with another end or
  none (a mail may change it) by what it holds, a recording first, since one can be read as a mission too.
- **Looked at before the question**: what is damaged, no mission and no recording, a folder, too large or not readable is
  never asked about: a message says why and that nothing was written.
- **The question** says where it came from ("Dropped onto this window", "From another app on this iPad"), the title,
  the name it would get, the size. The system does not say who sent it, so neither does the question.
- **Files given together are one question**, KEEP THEM or NO: the player gave them by one move, and the same answer ten times
  says no more than once. It has their number, the first three by title, and in one line how many are left out with the first one's
  reason. What comes while a question waits for its answer waits for the next one; once
  answered, what came of it gives way to the next question.
- **There already**: the same bytes as a file of the list, the player's own or the game's: no question and no second
  copy, but "You have this mission already", its name and SHOW IT. So a mission opened from the program's own folder in the Files
  app is only shown.
- **At most** 16 MiB a file, 64 files and 64 MiB at once; the others are counted as left out.
- The log has the files' names, never where they lay.

## What is kept

`keepFile` (`src/app/KeptFiles.h`), the one way in for every way a file can come:

- **The content** is read first by the check of every mission and recording (`MissionSummary::sound`); one that is
  damaged is not written.
- **The place**: `missions` or `tracks` of the user's folder. A name taken gets a number: `NAME-2.MIS`, then the next
  one free. Written under another name first, then given its own only when nothing has it: whole or not at all, never
  over another file. The list has it at once.
- **The name** (`safeFileName`): of the sent name's last part the plain letters, digits, spaces and `-_()'`, any other
  sign an `_`; no folder, no name Windows keeps for itself (`CON`, `COM1`), at most 48 letters, `SHARED` when nothing is
  left; the extension by the kind, whatever was sent.

## Tests

- `tests/unit/net/SharingTests.cpp` (every platform): a device found and given a file; the same over a network that
  loses, doubles, delays and swaps, at the sizes about a piece and a round; packets damaged, changed with a right sum,
  forged, cut; no, no answer, given up, stopped; either side gone at each point; one question at a time and the quiet
  after three; too large, empty; another network; the network game's transport passes such packets over.
- `tests/unit/data/SharedFileTests.cpp` (every platform): the names.
- `menu: ...` in `reborn_unit_tests` (every platform): where SHARE is and is not, the page and the question by the mouse,
  the keys and fingers, at every window's and phone's size.
- `tests/gl/KeptFilesTests.cpp` (in `reborn_gl_tests`): the free name, nothing written over, a file that is no mission,
  a folder that cannot be written, a copy of the game's own.
- `app-window-share-kept`, `app-window-share-refused` (`tests/tools/ShareFlights.cmake`): two programs in their menus, each
  at a loopback address of its own. The first: a mission from the editor and a recording there, the recording back, each
  the same byte for byte, found in the list, flown and played, a name that is taken. The second: a no, cancelled, either
  side stopping and ending in the middle, a file of 14 MB, a copy of the game's own, a damaged one. Not on the Mac: its
  loopback has one address.
- `tests/gl/GivenFilesTests.cpp` (in `reborn_gl_tests`): the system's way in (SDL's event of a drop, wanted and not; Windows' own
  message with three files, one with a name of another alphabet), the limits; then each case of "Received as a file" with
  the menu and folders made there.
- `app-window-received-kept`, `app-window-received-refused` (`tests/tools/ReceivedFlights.cmake`): the program in its
  menu, files given by its script (`drop`, `open`, `menu.md` "A script"). The first: a mission and a recording from outside kept, the
  same byte for byte, flown and played, given before the list is read, in a flight and in the editor. The second: a no, a
  text, a damaged one, a folder, one that is not there, a copy of the game's, several at once.
