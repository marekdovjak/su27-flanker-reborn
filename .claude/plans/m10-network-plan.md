# M10: the network game

Two players and more in one mission, each on its own computer, by the original's protocol, so that the original
itself can be one of them. What is still to do and how each step is checked; what is learned goes into
`.claude/docs/network.md`, what is done gets one or two lines here.

## Status
_Last updated: 2026-12-26_

- The protocol **read** whole and written down (`network.md`).
- **Steps 1 and 2 done** (2026-12-25): the transport and the socket (Windows, the Mac, Linux).
- **Steps 3 to 5 done** (2026-12-26): the states, the simulation's side, the session; two flights in one test, a lossy
  network too. Every class's states the same as the original's routines write and read.
- **Step 7 done** (2026-12-26): `--host`, `--join`, the start's screen (looked at in a real window); two programs fly
  together, hidden, behind each other and minimised; Windows with the Mac over the Wi-Fi, each as the host, and with the
  iPad's simulator. By hands at home, with a real iPad or iPhone: Marek's.
- **Step 6 done** (2026-12-26): the other's aircraft looked at in the modern picture, classic flat and on the map.
- **Step 9 done** (2026-12-26): both players' flights recorded and played, the same after every step in the test;
  two tracks the original recorded give its debriefings, event by event.
- **Packets without sense** (2026-12-26): a test of the session with spoiled and made-up content, also under GCC's
  sanitizers and in a Debug build; what it found is refused now (`network.md` "What is not believed").
- **Step 8 done** (2026-12-26): the original hosts and joins, hits count both ways, the debriefings agree step by step.
- **Step 11 done** (2026-12-26): the host is told who is there, in every view and renderer (`network.md` "Who is there");
  the missions to be hosted say "Together" or "Against each other" (`menu.md`).

- **Steps 12 and 13 done** (2026-12-26): games on the network found and joined by a press; two players on one runway
  stand beside each other (`network.md` "Finding a game", "On one runway").

## Decided

- **The original's protocol is the base** (built and released so in 0.3.0): over UDP, without IPX. What this program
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
10. **Marek**, by hand (nobody has flown it with a stick or fingers yet): "The flights by hand" below.
11. **Who is there** (Marek, 2026-12-26). In the flight the host sees that a player is waited for, and a short message
    when one joins or leaves; the picture alone, no step of the simulation and no recording changes. In the missions'
    list for hosting each mission says whether the players fly together or against each other, by the sides of their
    groups. *Check*: two flights in one test, joined and left; the list over the game's missions; pictures of both on
    the PC and at the phone's size.

12. **Games found on the network** (Marek, 2026-12-26): the page NETWORK GAME lists the hosts, a press joins. *Check*:
    the search in unit tests, two menus on one computer, Windows with the Mac.
13. **Both from one runway** (found with step 12): the one who joins stands beside the host. *Check*: two flights in one
    test on `NC_A2A4.MIS`, a picture.

## The flights by hand

All from the menu. A mission's name is the one the list of HOST A GAME shows; its file's name is in small letters under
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
iPad or an iPhone put away or locked in the flight was not tried. "The game was not joined": the host is not in its flight,
another Wi-Fi, a wrong address, or the network not allowed to the program (Windows: the firewall; Mac, iPad and iPhone:
the settings' Privacy & Security, Local Network).

**What to write down when something is wrong**: the step, both devices, the time, and the log of both (`reborn.log` in the program's
folder of the user, `app.md` "The start").

## Done when

Two players on two devices fly a mission together and against each other, the original joins and is joined, the tests
pass and the docs agree with the code.
