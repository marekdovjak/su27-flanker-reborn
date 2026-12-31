# The network game

## Overview

A mission flown by several players, each on its own computer: with each other, against each other, and with the
original *Su-27 Flanker SCE 1.5* as any of them. The protocol is the original's over UDP; IPX is left out.

There is no server. One of the players is the **host**: it holds the mission and simulates the computer's aircraft and
the ground units; every other player joins it, chosen from the games found on the network ("Finding a game") or by its
address. Each computer simulates its own objects and sends their
states; what the others simulate it shows from the states it receives, run on by the time they were on their way. In its
flight the host is told who is there ("Who is there").

State: the transport, the socket, the session, the simulation's side and the start are built, tested by two flights in
one program over a network the test makes and by two programs on one computer; with the original as the host and as the
one who joins **verified** 2026-12-26 ("With the original"). A network game is recorded and played.

## Scope

Owns: the network game: its packets and their delivery, the session (joining, the mission from the host, the objects'
states, messages, hits, time, leaving), what of the simulation belongs to which computer, the other player's aircraft
in the simulation, the recorded network game's own part. Does not own: the simulation itself (`sim.md`), the mission's
and the track's files (`mission.md`), a hit and its damage (`weapons.md`), the socket's place in the platform
(`platform.md`), the command line and the windows (`app.md`), the settings of `su27.ini` (`data.md` "The settings"),
files given to other devices (`sharing.md`).

## Key Files

- `src/net/Datagrams.h` — what the transport needs of a network, given by the program or by a test.
- `src/net/Packet.h`, `src/net/Packet.cpp`, `src/net/Bytes.h` — a packet, its head and sum; numbers into bytes and back;
  `src/net/ShortText.h` — a short text of a packet (a callsign, a title), `sharing.md`'s too.
- `src/net/Transport.h`, `src/net/Transport.cpp` — the players' table, joining and leaving, the delivery.
- `src/net/Session.h`, `src/net/Session.cpp` — the session: a joiner fed by the host, the items of the packets read and
  written, the clock, who leaves.
- `src/net/GameSearch.h`, `src/net/GameSearch.cpp` — the games on the network looked for, the question and the answer;
  `src/net/NearAddresses.h`, `src/net/NearAddresses.cpp` — the addresses of the same networks;
  `src/app/GameFinder.h`, `src/app/GameFinder.cpp` — with a socket, for the menu's page.
- `src/net/PlayersNews.h`, `src/net/PlayersNews.cpp` — what the host is told of the others; `src/scene/Notice.h`,
  `src/scene/Notice.cpp` — where the words lie and their shapes; `src/app/FlightNotice.h`, `src/app/FlightNotice.cpp`
  — both in a window's flight.
- `src/net/ObjectStates.h`, `src/net/ObjectStates.cpp` — an object's state into bytes and back, a new object from one.
- `src/sim/NetworkGame.h` — what the world tells and asks (the session is it); `src/sim/RemoteAircraft.h`,
  `src/sim/RemoteAircraft.cpp` — another computer's aircraft.
- `src/app/NetGame.h`, `src/app/NetGame.cpp` — the program's: the socket opened, the host asked, the waiting;
  `src/app/NetSocket.h`, `src/app/NetSocket.cpp` — the platform's socket as `net` sees it.
- `src/platform/UdpSocket.h` and its backend — the system's socket (`platform.md` "The network").
- `tests/unit/net/` — the tests, with the made network (`MadeNetwork.h`) and two flights over it (`TwoFlights.h`); `tests/net/` — the socket's;
  `tests/tools/NetworkFlights.cmake` — two programs.

## The parts

Three layers, each tried without the one below it:

- **The transport** (`net`): packets with their head, the sum, acknowledged and repeated delivery, the table of the
  players. It sends and takes datagrams through an interface, so a test gives it a network of its own (late, lost,
  doubled and swapped packets) and the app the platform's UDP socket.
- **The session** (`net`): the control messages, the objects' states, the clock. It is the world's `NetworkGame`.
- **The simulation's side** (`sim`): an interface the world tells of what another computer must know (an object that
  comes or goes, a message to another's object, a hit), and the object that stands for another player's aircraft.
  Without a network game the interface is not there, and a flight is what it was, step by step.

## Packets

The rest of this doc is the original's protocol, **read** unless marked. Numbers are little-endian, a packet at most
`0x200` bytes, the port 10325 (`0x2855`) on every computer; two on one computer therefore need two addresses
(`127.0.0.1` and `127.0.0.2`).

| Offset | Size | Head |
|---|---|---|
| 0 | 1 | `0xAB` |
| 1 | 1 | 1: reliable (it is acknowledged and repeated), 0: sent once |
| 2 | 1 | the kind: 0 data, 1 an acknowledgement, 2 join, 3 the table of the players, 4 left; this program's own: 5 who hosts?, 6 the answer ("Finding a game"), 7 the sharing of files, on another port and passed over here (`sharing.md`) |
| 3 | 2 | the number: `1..0x3FF`, then 1 again; one count for all receivers |
| 5 | 1 | the players it waits for so far; read by nothing |
| 6 | 2 | the CRC-16 of the bytes after the head (the libraries' sum, `lbb.md`), 0 when there are none |
| 8 | 2 | the packet's size with the head |
| 10 | 2 | the size's complement |

- **Taken**: a packet whose magic, size (the datagram's), complement and, when longer than the head, sum agree, from a
  player of the table; from an unknown address only a join, only by the host. A packet from the own address is dropped.
- **Reliable**: acknowledged at once by a packet of the kind 1 with the same number, then given on only when that
  number was not received yet (a bit per number and player; receiving a number clears the bits of the 32 numbers half
  the count away, so a number is new again when the count comes round).
- **Waiting**: a reliable packet is kept for each receiver and repeated when more than 1,000 ms passed since it was
  sent, until acknowledged. The repeats go out with the next sending, also an empty one.
- **Lost players**: a player is dropped after 20 s of silence, at 200 packets waiting for it or at more than 50
  sendings of one packet. One just joined has 200 s for its first word. The host sends the others the new table; a
  joined player tells the host (kind 4), and when the host is the one lost its flight ends.
- **Slips of the original**: an acknowledgement is matched only with the newest packet waiting (the others are repeated
  until each is the newest); half of the received bits are not cleared when a player comes into the table. A
  receiver cannot tell a computer without them, so this program does not copy them.
- **This program besides**: a computer that joins again after it has already spoken and was silent since (more than
  1.5 s) has started again: the player it was is gone and it comes in anew, with nothing of its earlier numbers kept.
  That is what the host does. **A known limit**: in a game of three or more computers the other joined ones are not
  told that it started again and go on counting its packets from the numbers of before: for some 20 s after such a
  return a part of what it sends them (its new objects, its hits) is dropped as heard already. It takes a program
  that ended without leaving and came back within those seconds; a return after them is whole.

### Joining

- **Join** (kind 2, not reliable, `0x1C` bytes): after the head the host's address as the joiner uses it, as a
  `sockaddr_in` (the family 2, the port and the IPv4 address in network order, 8 zero bytes). The host takes it when
  the address is one of its own, gives the joiner the first free number and sends the table to everybody. A player
  known already changes nothing and gets the table again.
- **The table** (kind 3, reliable, `0x14C` bytes): 16 entries, each a 32-bit "there" and the `sockaddr_in`; the entry 0
  is the host, an entry's number is the player's. The joiner waits 2 s for it and asks again; it finds itself among
  the entries by its own addresses. Tables that come later add and take out players; one without the reader or the
  host ends its game. This program's host gives each player the address by which that player reached it, so that
  players of two networks of the host can both be in; the port belongs to an address, so a joiner may have another
  than 10325 (the original's host takes it too, **read**), two programs on one computer among them. Only the host has to
  have 10325; one who joins a host on its own computer leaves that port to it, whichever starts first.
- **Left** (kind 4): the number of the player who leaves (32 bits), three times, not reliable; the host's own ends
  everybody's game.

### Finding a game

This program's own (Marek, 2026-12-26), so that nobody types an address at home. While the menu's page NETWORK GAME is
open, `GameSearch` sends a small question (kind 5) to the port 10325 of every address that shares the first three
numbers with one of this computer's own: 254 a network, up to four networks, 32 of them each turn of the loop, a round
every 3 s; first to the host joined last, which may be on another network. A host in its flight answers (kind 6) with its
game's number, its players and places, together or against each other, the program's version, its callsign and the mission's title. The game is in
the list until 10 s pass without an answer; one host found at two of its addresses is one game (its number).

- **Another network** while the page is open (the Wi-Fi turned on, the device carried elsewhere): `GameFinder` looks at the
  computer's own addresses every 15 s; when they are others, or the window was not seen for a while, the search begins
  anew with another socket, and the page's "Your address" is the new one (as the sharing does, `sharing.md` "What a
  device tells of itself").
- **Every address and no broadcast**: an iPhone and an iPad send and take no broadcast without a permission Apple gives
  one by one (from Apple's documentation), single addresses need only the player's yes to the local network.
- **The data of both**: the mark `REBORN` and the form's number 1 (7 bytes), the question's number (32 bits, by chance),
  which the answer repeats; in the answer then the game's number (32), the players, the places and the flags (1: against
  each other) (8 each), and three texts in UTF-8, each after its length (8): the version, the callsign, the title.
- **The original** is not disturbed: it takes only a join from an address it does not know. So one that hosts is not
  found: its address is typed. Nor is a host of this program up to 0.4.0, or one whose mission has no place for another player.
- **Not found** is a host on another network (a second router, a guest Wi-Fi) or whose system does not let the question
  in. The address typed works as before.

## The data

A data packet begins with the sender's flight time in ms (32 bits), then items one after another. An item is the mark
`04 00 D1 D3 32 37`, an id (16 bits) and what it says. A reader looks for the next mark byte by byte, so an item of a
kind it does not know is walked past.

- **An object's id** has its owner's number in the top 4 bits, the object's own number in the other 12 (`sim.md` "The
  object list": the host's are what a flight alone has).
- **The id of a sender's object**: its state ("Objects' states").
- **The id of the receiver's object**: a message to it (`sim.md`, the messages between objects): from, kind, argument
  (16 bits each).
- **An id without an object's number** (written `0xF000`): a control message, its kind in the next byte.

A sender fills one reliable and one other packet and sends each when fewer than 100 bytes are left (this program: when
the longest item has no room), and at the end of what it does.

### Control messages

| Kind | Holds | What |
|---|---|---|
| `0x00` | `0x413` (16 bits) | the sender leaves the flight: the host's ends the others' too; another's objects stop being anybody's |
| `0x01` | text | read by nothing |
| `0x02` | a string (16-bit length): `SU27_12` | a joined player is ready for the mission |
| `0x03` | - | the head, the title and the weather are sent: the joiner reads its own group |
| `0x04` | the mission's head (`0x27`), the title (a string) | the joiner keeps its own side |
| `0x05` | the weather's record (52 bytes) | |
| `0x06`, `0x07` | a flight group's parts | sent by nothing; the original's reader writes through no object |
| `0x08` | - | asks the host for its clock (**read**; no sender of it found in the original); this program neither sends nor answers it |
| `0x09` | ms (32 bits) | the clock: taken by a joiner that does not fly yet |
| `0x0A` | 2 bytes | read by nothing |
| `0x0D` | - | fly: the joiner sends all of its objects whole |
| `0x0F` | an id | the receiver's object is asked for whole |
| `0x10` | id, damage, from (16 bits each) | a hit on one object |
| `0x11` | x, y, z (32 bits), damage, radius, warhead's kind, from (16 bits) | a hit around a point |
| `0x12` | an id | the sender's object went off |
| `0x13` | an airfield's index (8 bits), the clock (32) | its runway is taken until then |
| `0x14` | - | the end of a step's states |
| `0x15` | kind (16), x, y, z (32), heading (16), side (8) | an object of the mission without a type |
| `0x16` | x, y, z (32 bits), side (8) | a target mark was run |
| `0x17` | id (16), sides (8, a bit each) | those sides know of the object |
| `0x18`, `0x19` | ms (32 bits) | the clock asked by a flying player, and the host's answer |

- **`0x16`** reaches the original's reader without its data, so an original marks nothing: a slip.
- **`0x06` and `0x07` are never sent to an original** (it would fail).
- **This program's own**, which the original walks past: `0x52` (a byte 1) before a joiner's hello: it takes its flight
  group from the host; `0x53` the group (its record of 20 bytes, twelve 32-bit values of its stores, the waypoint it
  starts at in 16 bits) and `0x54` a waypoint of its route (its index, its record of 18 bytes), sent only to a joiner
  that said `0x52`. So a joiner of this program needs no mission file, only the host's address.

## A game's course

1. The joiner asks for its number (the transport's join), opens the mission's file, which **every player has**, and
   sends its hello (`0x02`) about every 5 s (this program every 2 s) until the host speaks.
2. The host flies already. It feeds each joiner in steps, each after everything before it is acknowledged: the head
   (with the clock as it is), the title and the weather; `0x03`; the objects without a type, the hits around points
   so far and every aircraft and ground unit whole; its clock (`0x09`) and `0x0D`. After 32 steps, and again
   160 steps later, it sends what each side knows (`0x17`).
3. The joiner takes the head (the options, the strengths, the seed), makes the clouds and reads **only the flight
   group of its own player** from the mission's file; everything else comes from the host as objects.
4. In flight, each frame ends with the sending of the states that changed, each step begins with the receiving.

**Who flies which group**: in a mission's file the pilot byte 4 is the player who hosts ("Master"), 5 the player who
joins ("Slave"). The original's simulator knows only 4 as its own player and never makes a group of a 5; that its
editor changes the two in the file it hands to a joiner is a **guess**. This program's joiner takes the group of the 5
itself: from the host when it sends one (`0x53`), else from its own file of the mission. With more than two players
every joiner takes the first group with a 5.

In the code: the host's `Session::host`, `begin`, `World::load`, `loaded`; a joiner's `join`, `poll` until
`MissionReady`, `begin`, `World::loadJoined`, `loaded`, `poll` until `Flying`. The packet that says `0x03` can hold more:
the rest of it is kept until the world is loaded, and nothing is received meanwhile.

### On one runway

Both groups may take off from the same airfield, as in the game's `NC_A2A4.MIS`. The one who joins makes its aircraft
before any object of the host's comes, so both stood at the same place and destroyed each other in the first step
(**verified** 2026-12-26 with 0.4.0). This program's own answer: the group of one who joins gets the number `0xA0` + the
player's (`FlightGroup::kJoinedNumber`; `Session::missionStarts`), and a take-off with it is moved beside
(`Airfields::moveBeside`): `0x500` units to the right for the player 1, as far to the left for 2, twice as far to the right
for 3, and so on, also on an airfield where nobody else is. The collision's box test needs 880 between two Su-27s. The number is in the recorded flight's group too, so its replay stands there as well; the original
overwrites it. The host and a flight alone are never moved. An original that joins is not either (its computer places it).

## The clock

Each computer has its own. A packet's lag is the receiver's flight time minus the packet's, in steps `lag * 16 / 1000`.
A joined player whose lag is past 300 ms asks the host (`0x18`) at most every 1,200 ms of the flight; from an answer
that took at most 1,000 ms it moves its clock by half the way there and back and the difference, at most 500 ms at
once. The host's clock is never moved.

There is no pause and no accelerated time in a network game, also not with the map or the clock on the screen. A
window that is not in front flies on (**verified** 2026-12-26 on Windows 11: a window under another for 14 s, then
minimised for 6 s, its steps never more than 0.1 s apart).

## Objects' states

An object sends itself when its byte of changes is not 0, each frame's end after every second step, or at once and
reliable when asked; then the changes are cleared. A state is that byte and the parts it names:

| Bit | Part |
|---|---|
| `0x01` | the identity: the class, the kind, the side, the health, the flags; for some classes more |
| `0x02` | the jammer and the sides that know of it |
| `0x04` | the place, the velocity and the attitude in angles |
| `0x10` | an aircraft's switches; a guided weapon's target |
| `0x20` | the stations |
| `0x40` | an aircraft's short place: the attitude in angles, the place's low 16 bits, the velocity, the angle of attack (not a player's) |
| `0x80` | an aircraft's whole place: the attitude in angles, the place |

- **An aircraft** sends the short place each time and the whole one every seventh (one count for all of a computer's
  aircraft).
- **A state for an id nobody has**: a whole one (every bit set) makes the object, lists it by that id and runs it on by
  the packet's lag (a lag of more than 6 steps either way counts as none; one from a clock ahead stands until its time
  comes); for any other the owner is asked (`0x0F`).
- **An object gone** is told as its id and a 0 byte.
- **What another computer owns** is marked (`sim.md`, the object's flags): it takes no step of its own thinking, its
  warhead only shows, its damage comes from its owner.

- **A guided weapon's target or owner this computer does not know**: a whole state without its target is refused, a new
  target not known yet is none, and the weapon flies straight on until its next state; one that needs its owner's radar
  is lost without an owner.

The fields of each class: the code's (`net`), each written and read by the original's own routines too (the tests).
A SAM site as such is never sent, its radars and launchers are; the original makes none from a state either.

### What is not believed

A packet whose head and sum are right can still hold anything; the original takes it as it is. This program refuses
what would lead outside its tables. A refused item is left out and the flight goes on: a known object stays as it was, an
unknown one is not made (its next part asks for it whole again), the rest of the packet is read. Checked are:

- **a state** whose kind or side, weapon type, aircraft type or ground unit type is none of the tables' (the original
  refuses the types too, a falling weapon's not), whose bytes end too soon, or a ground unit of the
  kind 0; of its flags only those that fit its class are taken: an object never becomes an aircraft, the player or a
  ground object by them;
- **`0x12`** for an object of this computer: only another computer's objects go off by it;
- **`0x13`** of an airfield outside the table;
- **`0x15`** of a kind outside the table, **`0x16`** of a side outside it;
- **`0x53`** with a flight group past a mission file's limits (`mission.md`: the side, the type, the waypoints, the
  aircraft); its starting waypoint past the route's limit is 1.

## The other player's aircraft

An aircraft of a class of its own, made from another computer's player's or AI aircraft alike. It flies by dead
reckoning: at each step the place the last state gives, carried on by its velocity, pulls the velocity it moves by
(an eighth of the way, at most 24 units a step), its axes go a quarter of the way to the last state's at each move, its
turn rates follow the pull, and it is taken out 160 steps (10 s) after its last state.

## Hits

The computer whose weapon goes off counts the hit: the damage to an object is told to all (`0x10`), a hit around a
point (`0x11`) every computer counts on its own ground objects, and the weapon's end is told (`0x12`) so that everybody
sees it. The host keeps the hits around points for those who join later. An aircraft whose health another computer
takes away begins its destruction on every computer.

When a player leaves, its aircraft goes; what else was its (its weapons in the air, its units) loses its marks and goes on
as this computer's own object without being sent.

## The start

`reborn --mission <file> --host` hosts, `reborn --join <address>` joins; `--callsign <name>` in place of `su27.ini`'s,
`--net-address <address>` the computer's address the game uses (two games on one computer: `127.0.0.1` and `127.0.0.2`),
`--mission <file>` with `--join` this player's own file of the mission, which only an original as the host needs
(`app.md` "The command line"). The host logs the addresses the others can join it at. A joiner waits up to 30 s for the
host's next word before its window opens. A flight left with Ctrl+Q tells the others; the host's leaving ends their
flights ("The other player has quit the mission."); the menu shows the reason (`menu.md` "The network game").

## Who is there

The original's host sees nothing of who comes. This program's has a line over its flight's picture (Marek,
2026-12-26), in every view and with every renderer:

- **"WAITING FOR A PLAYER"** as long as nobody flies with it: from the start, and again after the last one left. One
  who is still being fed the mission does not count yet.
- **"BRAVO JOINED"** for 6 s once that player flies, **"BRAVO LEFT"** for 6 s when it left or went silent; at the least 2 s
  each when more of them wait. Both go to the log too ("The network game: BRAVO joined"). The callsign is the one its
  aircraft comes with, an original's too; without one after 3 s it is "A PLAYER".

`PlayersNews::look` reads the session and the world before each picture and changes nothing in them: no packet is sent
for it, no step and no recording is another (**verified** by the test below: the same flight looked at and not). Those who
join have no such line, nor has a recorded game played.

**Where it lies** (`noticeBox`): with the touch controls in their top row, between the menu's button and the next one;
on a tablet whose row is too narrow under the menu's button, over the systems' block, and where there is no room either the letters
are smaller. Without them in the left upper corner, under the three boxes of the radio (`scene.md`). It is drawn as the
touch controls are and before them (`touch.md` "The picture"), so an open list lies over it, a finger on it does what it
does beside it, and the report key's pictures are without it. The mirrors (with the head turned to them too), the map's
clock and F11's lie elsewhere (looked at in pictures of each).

**Traps**: the callsign in the game's own `su27.ini` may be empty, so a test or a flight that expects a name gives one
(`--callsign`). `--capture` takes the last picture: with `--frames` beyond the 6 s after a join the words are gone. A
relative path of `--capture` is taken from the user's folder. A mission's groups that wait for a player are not all
Su-27s: only those take one, so the other's side is read from the first of them.

## A recorded network game

The version `F=12`, the number of the player who recorded (32 bits), then an `FM15` mission and its step records
(`mission.md`), the received packets among them (the record's flag `0x10`). The host's is a whole mission; a joiner's
has its own group only and begins with the packets that fed it, read before the first step up to `0x0D`. Played, the
packets come from the file, nothing is sent and the ids are the recorded player's.

**Written here** (`--record`, the settings' `record`; `data/TrackWriter.h`): the mark and the number, the host's head as
any track's, a joiner's from what the host sent (`writeJoinedTrackHead`: head, title, callsign, the weather, the own
flight group); then each packet taken in once the mission is there, with this player's own time then. Two things the
original's recorder leaves out are written too, as packets of the player they concern: what stood behind the word that
the mission starts in the same packet, and the leaving of a player who only went silent.

**Played here** (`--play`, also headless): `Session::play`. The session is on and running as in the flight, so every
step does what it did then; only `send` drops what it is given and the packets come by `packetPlayed` with their
recorded time (`TrackPlayer`: a joiner's before the first step by `readJoining`, then each at its step). The clock is not
set by the recorded answers; the one who watches may pause and accelerate (`World::timeShared`). The original plays
such a track with its network off (**read**): a hit told before the flight ran then burns anew, the aircraft's running
numbers and the refreshing of the contacts differ. No track of the game is one; two that the original recorded were played ("With the original").

As any `FM15` track it does not hold the part of the step the frames ran at (`mission.md`): played in a window the own
aircraft's path is the recorded one only nearly; with the frames at the same times it is the same.

## Two computers at home

**Verified** 2026-12-26 over the home Wi-Fi, nobody at the controls:

- **A Mac hosts, Windows 11 joins** (`NO_A2A6.MIS`, 35 s) and **Windows hosts, the Mac joins** (`NC_A2A1.MIS`, 25 s), no
  visible window: the same events in both debriefings, at most 5 steps apart; the others' aircraft 0.2 to 2 m (the
  middle of the steps) from where their own computer has them at the same clock, up to 220 m in the first seconds,
  before the clocks are set again. Tracks of both sides of the first, played: the flights' debriefings.
- **A game found**: a Mac hosts, Windows' menu lists it by its callsign and a press joins it.
- **The iPad's simulator joins Windows** and flies until the host leaves.
- **By hands**: Marek, 2026-12-26, with the games found on the network: it works (on which devices was not written down).

What the systems do:

- **The Windows firewall** asks once for each program file, when it first opens a port: the first game hosted, or the first
  menu once the setting `sharing` is on (`sharing.md`; off by default). Without a yes for the
  network's kind (a home Wi-Fi is often "public" for Windows) nobody should be able to join a host there (**guess**).
- **A Mac whose screen is off** flies no window, so a host there stops and the others lose it: macOS lets no picture
  through then (**verified**, a flight alone too). While the program runs, SDL's default keeps the screen on.

## With the original

**Verified** 2026-12-26 on one computer (the original at one of `127.0.0.1` and `127.0.0.2`, this program at the other,
`NO_A2A1.MIS`), the original's objects read from its memory:

- **The original hosts, this one joins** (with its own file of the mission): 16 s; it lists player 1 and one more
  aircraft, id `0x1001`, flying down from where this one's player begins; the lag it measures 190 to 260 ms, below the
  300 ms from which the clocks are set again. Its Ctrl+Q ends the flight here with "The other player has quit".
- **This one hosts, the original joins**: 16 s; it lists the host's player and both computer's aircraft and flies its
  own `0x1001`; the lag 8 to 14 ms. Its process ends without a fault.
- **Hits** (`NO_A2A6.MIS`, whose opponents fire after 16 s; 38 to 52 s): the debriefings of the two programs name the
  same launches, explosions and damage, the same ids, at the same steps or one apart. Opponents simulated here hit
  the original's player, and its health falls (320, 291, 238, 209); opponents the original simulates hit and destroy a
  wingman simulated here. An explosion told after the weapon has already ended here by itself is written with the kind
  of its smoke (73) in place of the weapon's; the original's own debriefing has the same (**verified** 2026-12-26).
- **Tracks the original recorded** (`NO_A2A6.MIS`, 30 s, one as the host with this program joined, one joined to this
  program): each read to its last record and played here, its debriefing the same as the original's of that flight,
  event by event: the launches, explosions and damage at the same steps.

## Trying it by hand

What a change of the network game is tried by on real devices (Marek flew it at home 2026-12-26). All from the menu. A mission's name is the one the list of HOST A GAME shows; its file's name is in small letters under
the title at the right, and typed into Search it finds the mission too.

**Before**: the same build of `main` on every device (the iPad and the iPhone signed again), each with its own game
folder, all on one Wi-Fi. On each: SETTINGS, GAME, Callsign: another name on each device, else both may have the
game's.

**1. Together, Windows hosts** ("Wingmen Gun Fight", `NC_A2A1.MIS`)

| Where | Press | See |
|---|---|---|
| Windows | NETWORK GAME; write down the address under "Your address, for the other player"; CHOOSE A MISSION, "Wingmen Gun Fight", HOST | the flight begins at once, in the air; "WAITING FOR A PLAYER" at the left at the top. Windows asks about the network the first time: allow it for the kind yours is, a home Wi-Fi is often "public" |
| Mac | NETWORK GAME, the address into the field under JOIN A GAME, JOIN | "Looking for the host" (30 s at most), then the flight, about 1.5 km from the host's aircraft. macOS may ask about the local network: allow it |
| both | F2, again F2 for the next aircraft (Mac: Command+2) | the other player's Su-27 with its callsign in the line below; it flies smoothly |
| one | G (the gear), B (the air brake), C and Space (the gun) | the same on the other's screen |
| Windows | another window in front for half a minute | on the Mac that aircraft flies on |
| Mac | Escape | the Mac is on the page NETWORK GAME again; Windows flies on without that aircraft and says for 6 s who left |
| Mac | JOIN again (the address is still there) | back in the same flight; Windows says for 6 s who joined |
| Windows | Escape | the Mac's flight ends too and its page NETWORK GAME comes with the message "The game is over": the other player has quit the mission |

**2. Against each other, the Mac hosts**

| Where | Press | See |
|---|---|---|
| Mac | NETWORK GAME, its address, CHOOSE A MISSION, "Gun fight" (`NO_A2A1.MIS`), HOST | the flight, 2,000 m high |
| Windows | the Mac's address, JOIN | the flight, 10 km from the other, head to head |
| both | fight with the gun until one falls | the hits, the fire and the fall on both screens, on the same aircraft |
| both | the same with "2+2V2+2 Furball" (`NO_A2A6.MIS`, the list's first): missiles, 3 km apart, three more aircraft on each side | a missile, its trail and its hit on both screens; the computer's aircraft too |

**3. The iPad or the iPhone joins** (Windows hosts "Gun fight" as in 1)

| Where | Press | See |
|---|---|---|
| iPad | NETWORK GAME, the address, JOIN | iOS asks about the local network: allow it. If the 30 s pass meanwhile: JOIN again. Then the flight with the controls for fingers |
| iPad | the view's button (a tap: outside; held: the list, the outside view again for the next aircraft) | the other aircraft with its callsign |
| both | one shoots the other down | the same on both |
| iPad | the menu's button, END FLIGHT | the page NETWORK GAME; Windows flies on |

**4. The iPad or the iPhone hosts**

| Where | Press | See |
|---|---|---|
| iPad | NETWORK GAME, its address, CHOOSE A MISSION, "Wingmen Gun Fight", HOST (on the iPhone a tap on the mission opens its page, HOST is at its top) | the flight |
| Windows or the Mac | that address, JOIN | the flight beside the iPad's aircraft |
| iPad | the menu's button, END FLIGHT | the other's flight ends, its page NETWORK GAME comes |

**To know**: there is no pause and no faster time. A Mac whose screen goes off stops flying and the others lose it; an
iPad or an iPhone put away or locked in the flight: not tried. "The game was not joined": the host is not in its flight,
another Wi-Fi, a wrong address, or the network not allowed to the program (Windows: the firewall; Mac, iPad and iPhone:
the settings' Privacy & Security, Local Network).

**What to write down when something is wrong**: the step, both devices, the time, and the log of both (`reborn.log` in the program's
folder of the user, `app.md` "The start").

## Tests

- `tests/unit/net/TransportTests.cpp` (every platform): the bytes of a packet, a join, a table and an acknowledgement;
  damaged packets, a stranger's, noise; four and sixteen players, a seventeenth; 1,500 reliable packets each way over a
  network that loses a fifth, doubles a tenth and swaps the rest, each come once; a player silent, leaving, starting
  again; the host leaving.
- `tests/unit/net/GameSearchTests.cpp` (every platform): a game found, its players counted, forgotten; two hosts, one at
  two addresses, one with another mission; who does not answer; answers cut short and changed; which addresses are asked.
- `tests/unit/net/SessionGameTests.cpp` (the desktop, with the game): two flights of the game's own missions in one
  program over the made network: each player where the other sees it, the clocks together; the same with a tenth of the
  datagrams lost and up to 100 ms late; a shell that hits counted at both, each way, until the aircraft falls; a player
  who leaves and comes again; the host leaving; a mission without a place for a second player.
- The same file: what the host is told (waited for, joined, left, both in a row), each step the same as in the flight
  nobody looks at. `tests/unit/scene/TouchControlsTests.cpp`, "notice": its place on thirteen windows, over no
  control, not over the HUD, the letters' height.
- `tests/unit/net/SessionGameTests.cpp` also records both players' flights over a late network (`NO_A2A6.MIS`, 25 s, with
  launches and hits, the guest leaves) and plays each at the same frame times: every object the same after every step.
- `tests/unit/net/NonsenseGameTests.cpp` (the desktop, with the game): the same two flights with packets spoiled on
  their way, the head and the sum right again: bytes, times and lengths changed, states of every class, messages and every
  kind of control message made up at random; in the flight, while a player joins, and as tables of players; the picture is
  made of each step and the world's lists are walked. The flights recorded meanwhile play the same after every step.
  `REBORN_NONSENSE_ROUNDS` (how many rounds of each) and `REBORN_NONSENSE_FIRST` (the first round's number, a round told by
  a failure again) for longer runs.
- `tests/tools/NetworkFlights.cmake` (`app-window-network`, with the game): two programs, the host at 127.0.0.1 and one
  who joins at 127.0.0.2 (on a Mac, which has 127.0.0.1 alone, at the same address), both hidden: the one leaves and the host flies on, both told in its log; the host leaves and the other is told and
  ends; both flights recorded, each track played without a window to its end. Then once more
  from two menus: the mission chosen, the address typed, both back on the menu's page, the debriefing opened there and
  closed in both;
  once more with the game found and pressed and the host leaving first, and with an address the host cannot have: each
  menu's message.
- Both from one runway (`NC_A2A4.MIS`, `SessionGameTests.cpp`): beside each other and whole, both recordings the same.
- `tests/unit/fsimcode/NetworkOriginalTests.cpp` (Windows x86, with the game): the states of every class (an aircraft, the
  ground units, a shell, a falling and a guided weapon, an effect, the ejection seat) written and read, whole and in
  parts, by the original's routines and by this code: the same bytes, the same fields, the same types refused; an
  aircraft flown on by them.
- `tests/net/GameFinderTests.cpp` (`net-socket`, with the app): the search while the computer's addresses become others,
  at 127.0.8.1 and 127.0.9.1 (not on a Mac, whose loopback has one address).
- `tests/net/SocketTests.cpp` (`net-socket`, with the app): the platform's sockets at 127.0.0.1 and the transport over
  them; nothing leaves the computer.
