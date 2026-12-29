# Symbian: the menu, then the picture at the phone's own size

The player on Symbian (`player.md`) flies the mission its text file names. Marek, 2026-12-28: first the game's menu on the
phones, then the picture drawn at the phone's own size, not made smaller afterwards. Both in one session of their own.
What is still to do and how each step is checked; what is learned goes into the docs (`player.md`, `menu.md`,
`render-classic.md`), what is done gets one or two lines here.

## Status
_Last updated: 2026-12-28_

- Part 1, step 1 done (2026-12-28): both compilers build `ui`, `menu`, `render/gl` and `render/ui`; the 703 unit cases
  pass in EKA2L1 with both. `build.md` "Building for Symbian", `render-gl.md` "The loader".
- Steps 2 to 4 done (2026-12-28): the menu's pages, the missions and recordings, flights and the page after them;
  `run-menu.sh` in EKA2L1 passes (ten flights, the trace the PC's). `player.md` "The menu". The first page's picture was
  sent to Marek.
- Step 5 done (2026-12-28): the settings of classic flat and the recording, the encyclopedia with its models drawn by
  classic flat. `player.md` "The menu".
- Step 6 (2026-12-28): the menu starts on the E7, the 808 and the X7 (a stack too small fixed, `player.md` "How it
  runs"). Left: Marek's own try by hand.
- Part 2 done (2026-12-28): classic flat drawn at 480 x 360 at once, the player's alone; every view beside the picture
  before sent to Marek; about a tenth less work a picture (`verification.md` "Performance"). `render-classic.md` "The
  small picture".
- The aircraft behind the menu's pages (Marek, 2026-12-28), live in 3D by the modern renderer on the graphics chip: done on
  the 808, about 20 ms a picture. `player.md` "The live background". Left: the E7 and the X7 (not tried with it as it is
  now; where a driver refuses it the menu goes on without it), a page moved by the finger over it on a phone, and on any
  phone the gathered objects kept together while an aerial turns (2026-12-29: before, each of its turns cost two pictures
  drawn object by object, likely the 808's longest of 111 ms).
- Before it: the player shows 32 pictures a second on the E7 and the 808 and about 30 on the X7
  (`verification.md` "Performance"), its picture by the graphics chip (`tools/symbian/player/ScreenGl.cpp`).

## What holds for both parts

- **Symbian never bends the engine**: the shared libraries take only what is portable and changes nothing elsewhere;
  classic flat on every other device stays as the original's to the pixel.
- **The phones**: E7, 808 and X7, 640 x 360, a 32-bit ARM11: no 64-bit arithmetic in a loop over pixels; floating point is
  slow (no unit used). Both compilers build it: B (the one installed) and A (the check of the portable code); a new
  source goes into `tests/symbian/build-gcc14.cmd` too (`tools/symbian/check-gcc14-lists.sh`).
- **Memory**: the flight's thread has a heap of its own up to 64 MB; the program's own heap is 1 to 2 MB, and B's
  `operator new` gives 16 MB at most (`architecture.md` "The budgets").
- **`player.txt` stays**: with a flight's line in it the player flies it at once, as now (the checks need it).
- **In EKA2L1** a vertex's values lie in one array (`architecture.md` "EKA2L1").

## Part 1: the menu

The library `menu` and its elements `ui` are portable, `render/ui` draws them by OpenGL ES 2.0, and a phone's layout is
there (`menu.md` "The phone"): none of it is built for Symbian yet but the list of missions. The desktop's window of
the menu (`src/app/MenuWindow.cpp`) needs SDL and the C++ library's heap, so the phone gets a small one of its own.

1. **Built**: `ui`, `menu`, `render/gl`, `render/ui` with B and A, their unit tests in the Symbian test program, the
   OpenGL functions taken from the phone's library. *Check*: the unit tests in EKA2L1 with both builds.
2. **The first page on the screen**: the pages drawn in landscape however the window lies (as the picture is turned
   now), the letters readable on 360 rows, by fingers and by the E7's keyboard. *Check*: the screen captured in EKA2L1
   and shown to Marek before the rest is built.
3. **The missions and the recordings**: found on the drive in the game's folder and in the player's own, their lines read
   between two pictures, the briefing, the mission flown last. *Check*: the same list as the desktop's of the same folder.
4. **A flight from the menu and back**: a mission or a recording flown, then the page after it with the debriefing; ten
   flights in a row take no more memory than one. The menu's way out ends the program. *Check*: by a script's finger
   in EKA2L1, the flight's trace the same as the PC's.
5. **The settings and the encyclopedia**: only the settings that do something here, kept in the settings file.
6. **On the phones**: E7, 808 and X7, by hand (Marek).

Left out: the mission editor (never on a phone, Marek), the sound (the player has none yet), the network game and SHARE:
they get no button on the phones.

## Part 2: the picture at 480 x 360

Before it classic flat drew 640 x 480 as the original and every fourth column and row was left out: thin lines and
letters lost parts, and the work for them was done for nothing.

1. **The world**: its pipeline takes any size (`WorldView`'s rectangle, the camera's half width and height); the views
   give it the player's. *Check*: a picture beside today's one, the same view.
2. **The overlay**, made for 640 x 480: the cockpit's pictures made smaller once when they are read, the instruments, the
   HUD and the lines moved to their places by the scale, the letters in a font that stays readable, the mirrors, the
   map and the clock. *Check*: every view beside today's one, shown to Marek.
3. **Only in the player**: the other programs' pictures the same as before (the pictures' ratchet, the frames, the
   comparison with the original's routines).
4. **Measured** on the E7, the making smaller alone too (about 4.7 ms a picture before its loop went by words, not measured since): the flight's time of a picture before and after (19 ms before, `T_FTOFF.MIS`). More
   pictures a second it cannot give: the original's pacing stops at 32.
