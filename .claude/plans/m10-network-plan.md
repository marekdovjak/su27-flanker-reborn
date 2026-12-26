# M10: the network game

Two players and more in one mission, each on its own computer, by the original's protocol, so that the original
itself can be one of them. What is still to do and how each step is checked; what is learned goes into
`.claude/docs/network.md`, what is done gets one or two lines here.

## Status
_Last updated: 2026-12-26_

- The protocol **read** whole and written down (`network.md`).
- **Steps 1 and 2 done** (2026-12-25): the transport and the socket (Windows, the Mac, Linux).
- **Steps 3 to 5 done** (2026-12-26): the states, the simulation's side, the session; two flights in one test, a lossy
  network too. The other classes' states than an aircraft's not compared with the original's routines yet.
- **Step 7 done** (2026-12-26): `--host`, `--join`, the start's screen (looked at in a real window); two programs fly
  together, hidden, behind each other and minimised; Windows with the Mac over the Wi-Fi, each as the host, and with the
  iPad's simulator. By hands at home, with a real iPad or iPhone: Marek's.
- **Step 6 done** (2026-12-26): the other's aircraft looked at in the modern picture, classic flat and on the map.
- **Step 9 done** (2026-12-26): both players' flights recorded and played, the same after every step in the test;
  two tracks the original recorded give its debriefings, event by event.
- **Packets without sense** (2026-12-26): a test of the session with spoiled and made-up content, also under GCC's
  sanitizers and in a Debug build; what it found is refused now (`network.md` "What is not believed").
- **Step 8 done** (2026-12-26): the original hosts and joins, hits count both ways, the debriefings agree step by step.

## Decided

- **The original's protocol is the base** (recommended, Marek to confirm): over UDP, without IPX. What this program
  adds later goes into control messages the original walks past, so both stay able to play together.
- **No server, nothing paid.** The game is for one home network; over the internet not for now (Marek, 2026-12-25). An idea
  for later, not decided: Bluetooth before the internet (Marek, 2026-12-25), as another carrier behind
  `net::Datagrams`.
- **The original's slips** a receiver cannot tell apart (the acknowledgements, the packets' time while a joiner is
  fed) are not copied; a flight of one player does not change by a single step.

## Steps

1. **The transport** (a new library `net`): the packets, their head and sum, acknowledged delivery, the players' table,
   join and leaving, over an interface for datagrams. *Check*: unit tests over a network made in the test (delay, loss,
   doubles, swapped order; two and sixteen players; a damaged packet; a player gone silent); the bytes of each packet
   as the original's.
2. **The socket** in `platform` (UDP, not blocking, the computer's own addresses), on Windows and POSIX. *Check*: two
   sockets on `127.0.0.1` and `127.0.0.2`.
3. **The objects' states**: written and read for every class. *Check*: each state read back; on x86 the original's own
   routines on the same object give the same bytes, and read ours.
4. **The simulation's side**: the interface of the world, the ids by owner, another computer's objects, the hits, the
   other player's aircraft. *Check*: the aircraft's steps against the original's routines (x86); every flight test as
   before (nothing changes without a network game).
5. **The session**: joining, the mission from the host, the states each frame, messages, hits, the clock, a player who
   leaves. *Check*: two flights in one test over the made network, with loss and delay: each sees the other where it
   is, a hit counts on both, one leaves and the other flies on.
6. **The picture**: the other player's aircraft in the classic and the modern renderer, on the map, by the radar.
   *Check*: a picture from the test's flight in both.
7. **The start**: the command line (host, join an address, the callsign), then a window for it; no pause, no
   accelerated time, a window behind flies on. *Check*: two windows on one computer.
8. **With the original**: it as the host and as the joiner, on one computer, the missions made for two. *Check*: both
   see each other at the same places over a minute; a hit both ways.
9. **The recorded network game** played (`F=12`). *Check*: a game of step 5 recorded and played: the same states.
10. **Marek**, by hand (nobody has flown it with a stick or fingers yet):
    1. Windows hosts: `reborn.exe`, "Host a game", `NC_A2A1.MIS` (together). The first window shows the address for
       the others; Windows asks about the network once for each new program: allow it.
    2. The Mac joins: "Join", that address. Both see each other's aircraft, its gear and its shots; F2 looks at it.
    3. Against each other: `NO_A2A6.MIS`; a hit and a fall must be the same on both screens.
    4. The window put behind another for a while: that aircraft flies on at the other player.
    5. Then the iPad or the iPhone joins (signed again with this program; iOS asks about the local network: allow
       it), and once it hosts.
    6. The host leaves: the flight ends at the other with a message.

## Done when

Two players on two devices fly a mission together and against each other, the original joins and is joined, the tests
pass and the docs agree with the code.
