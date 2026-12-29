# Sharing missions and recordings

One button SHARE at a mission and at a recording of the player's own, the same on every device (Marek's idea, confirmed
2026-12-27, `decisions.md`). The main way is the system's own sharing, to anybody; the home network is the second one;
the third part is what comes back: a file received from the system. Each is a part of its own. What is still to do and how each step is checked; what is learned goes into
`.claude/docs/sharing.md`, what is done gets one or two lines here.

## Status
_Last updated: 2026-12-29_

- **Part 1**: steps 1 to 4 done 2026-12-27: two programs on one computer share missions and recordings both ways. Step 5:
  from the iPad to the iPhone by Marek, 2026-12-29, it works; left: a computer and the Android tablet.
- **Part 2**: begun 2026-12-27: the main way by Marek's word, so it goes before everything else here. Built the same day
  for every system; the window opens with the file on Windows, the Mac and in the simulators of the iPad and the iPhone.
  On the iPad into the Files app by Marek, 2026-12-29, it works. Not done: Android's run, and a file really sent from
  Windows and the Mac (AirDrop does not work on Marek's devices).
- **Part 3**: steps 1 and 2 done 2026-12-27 for every system (`sharing.md` "Received as a file"). By hand: opened from
  the Files app on the iPad (Marek, 2026-12-29), it works; left: the Android tablet. Step 3 waits until he asks for it.

## Decided

- **Only what the player made**: a file of the game's folder has no SHARE, a copy of one in the player's folder is
  refused when it is pressed (`sharing.md` "What is shared").
- **What arrives is only data**: asked about first, read by the checks of every mission, given a safe name, never
  written over another file. One way in for all three parts (`app/KeptFiles.h`).
- **Beside the network game**: a port of its own, so the original never gets a packet of it (`sharing.md` "The packets").

## Part 1: at home, over the network

1. **The packets and the course** (`net`): who is there, the offer, the answer, the file in pieces asked for by the one
   who gets it. *Check*: unit tests over a network made in the test: a good transfer, late, lost, doubled, swapped and
   damaged packets, forged ones, a refusal, no answer, either side gone, too large, asked again and again.
2. **What is kept** (`data`, `app`): a safe name, a free one, the content checked, written whole or not at all.
   *Check*: unit tests of names and of files that are no mission.
3. **The pages** (`menu`): SHARE at both lists, the devices, how it goes; the question and what came of it, by the
   mouse, fingers, keys and a gamepad. *Check*: the menu's unit tests at each window's and phone's size; pictures.
4. **Two programs on one computer**: a mission and a recording each way, the same byte for byte, in the list, flown and
   played; refused, given up, asked twice. *Check*: tests of their own (`app-window-share-*`).
5. **By hands on real devices** (Marek): a computer, the tablet, the iPad and the iPhone, each way; the system's
   questions at the first time.

## Part 2: to anybody, by the system's own sharing

SHARE opens the system's own window at once, over the page SHARE. Closed, the page stays: a button that opens it again
stands first, the devices of the home network below it. A file goes out under its name. The checks are those of part 1:
only the player's own, sound, not a copy of the game's.

1. **Windows**: `IDataTransferManagerInterop` for the menu's window, the file as a storage item. *Check*: sent to a mail
   and to a device near by hand; given up; the menu goes on under it.
2. **The Mac, the iPad and the iPhone**: `NSSharingServicePicker` and `UIActivityViewController` (it needs the button's
   place on the iPad). *Check*: AirDrop between the Mac and the iPad; given up.
3. **Android**: the system's share window with a content address of the file, which needs a provider in the manifest and
   no permission. *Check*: the emulator, then the tablet.
4. **Where it is not** (Linux, an older system): no such button, the page has the devices alone.

## Part 3: received as a file

1. **Dropped onto the window** (Windows, the Mac): the menu asks as for one from the network, KEEP IT or NO; in a flight
   nothing happens. *Check*: a mission, a recording, another file, many at once, a folder.
2. **Opened with the game** (the iPad, the iPhone, the Mac; Android's open and share): the kinds of files named to the
   system, the file read once and asked about. *Check*: from Files, from a mail, with the game running and not.
3. **Windows' double click**: only when asked for: it changes what the system opens files with.
