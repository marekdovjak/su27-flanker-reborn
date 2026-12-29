# Android: the tablet and the phone

The game on an Android tablet and phone, flown by fingers as on the iPad and the iPhone (Marek, 2026-12-26). It comes
after the work that runs now (M10, the controls on Symbian, M9), but need not wait for all of it: when one of the three
ends, the session that orchestrates the agents decides by the notebook's load (processor, memory, disk) whether Android
starts then or later (Marek, 2026-12-26). Tried in the emulator first; Marek's tablet a few days
later; there is no phone, so the phone is checked in the emulator only. What is still to do and how each step is
checked; what is learned goes into `.claude/docs` (`platform.md`, `build.md`, `app.md`, `render-gl.md`, `setup.md`),
what is done gets one or two lines here.

## Status
_Last updated: 2026-12-29_

- **Step 1 done** (2026-12-26): SDL's `testgles2` draws on a virtual tablet with Android 15, from a package the SDK's
  own tools put together (`build.md` "Building for Android"); SDL 3.4.22 builds with the NDK r30 without a warning.
- **Step 2 done** (2026-12-26): the portable libraries and their tests build for x86-64 and ARM 64 without a warning,
  and `ctest` gives in the emulator what it gives on Windows (`verification.md` "Determinism across builds").
- **Step 3 done** (2026-12-26): the program is an application for x86-64 and ARM 64 with its icon; in the emulator it flies
  under the fingers' controls, takes "back" and comes back whole after being put aside ten times (`build.md` "The
  application on Android", `platform.md` "Behind another program"). Left to M9's files: "back" opening the flight's menu,
  everything of GL made again when the context was lost.
- **Step 4 done** (2026-12-26): the game's folder chosen in the system's window and copied into the app's own, a folder
  without the game, another version, a full device and a copy given up told (`platform.md` "The dialogs", `build.md` "The
  application on Android").
- **Step 5 done** (2026-12-26): the three pictures by the menu's PICTURE, the same as Windows' OpenGL ES 2.0 ones
  (`verification.md` "The pictures on Android"); the log tells what the driver lacks and the sound's gaps, and each gap
  has more sound made ahead (`audio.md` "The modern style"). A device's driver and speed: step 8.
- **Step 6 done** (2026-12-26): the touch layouts at Android's sizes and edges, two faults of theirs mended (the menu
  over the systems where the top's edge is kept, the top row over a phone's HUD), a take-off by scripted fingers the
  same headless on the virtual tablet and phone (`touch.md` "The tests"). A hand's flight on a device: step 8.
- **Step 7 done** (2026-12-26): a gamepad flies and goes through the menu without a change of the program: a script's
  pad, then an Xbox One's and a DualSense made in the emulator's system, taken away and back, each flight the same
  headless (`gamepad.md` "The tests"). A real pad: step 8, if Marek has one by hand.
- **Step 8, in part** (2026-12-27): installed on Marek's tablet, a HONOR Pad 9 (Adreno 710, 2560 x 1600), flown by Marek
  and measured; Android begins at the graphics' level Medium, which holds 60 there (`verification.md` "Performance",
  `app.md` "The settings"), and the menu has each part of it by itself. The blackout's
  pictures, 60 ms a step there, are drawn there in 16 ms since 2026-12-29 and the pull holds 59 pictures a second instead of 23 (`verification.md` "The
  hitches in a hard pull"). The 1 ms more of the GPU in the calm part is found, and
  the phones' gathered objects take it from 9.4 to 5.4 ms (the same place, "The phones' ways of drawing on the tablet"): on for
  Android since 2026-12-29, its pictures compared on a PC ("The gathered objects' pictures"). Left: its times and its picture on
  the tablet; a real pad.
- **Step 9 done** (2026-12-29): `tools/package-android.sh` makes the player's `.apk` and its readme; in the
  emulator installed by taps, the game copied, updated over an older one, then over a change of the key, all kept (`build.md`
  "The package"). For now the game is on Marek's tablet alone, by the tests' key; a key for a release only before others get it
  (`decisions.md`, 2026-12-29).

## What is there already

- `platform`'s backend is SDL3's and knows Android as a device flown by fingers; the touch controls, the gamepad, the
  start without the system's file dialog and the files found in any case came with M7.
- The renderers run in OpenGL ES 2.0, tested on Windows and used on the iPad; Android's drivers have ES 3 as well.
- The start menu (M9) works by fingers and lists the missions itself, so Android needs no list of its own.

## Steps

1. **The first package**: the NDK is there; SDL's CMake functions tried with one of SDL's own tests in the emulator. If they do not carry this program, the package is
   put together by the SDK's tools directly (`aapt2`, `d8`, `zipalign`, `apksigner`); Gradle only if neither does (a
   download of its own to ask for). *Check*: SDL's test draws in the emulator.
2. **The portable libraries and their tests** for Android (x86-64 for the emulator, ARM 64 for devices), warnings as
   errors, run by `adb shell`; the flights without a window the same as on Windows. *Check*: the unit tests and the
   reference flights in the emulator.
3. **The program as an app**: a preset for each processor, the manifest (landscape, the name, the icon), SDL's Java
   part, the log into the app's folder and the system's log; put aside and called back (the flight paused, the GL
   context perhaps lost and made again), the back gesture as the menu's key and never the flight's end, the cut-out
   and the system's bars kept free (`Window::safeEdges`).
   The icon is the other systems' (Marek, 2026-12-26: like that of iOS, the iPad, the Mac and Symbian): the same aircraft
   drawn by `tools/icon/generate.py`, which gets Android's files to write (an adaptive icon: the aircraft and the sky as
   two layers, the aircraft inside the part no launcher's mask cuts off; the plain sizes for Android 7).
   *Check*: started by `adb`, the window's picture captured, put aside and called back ten times; the icon in the
   launcher beside the iPad's.
4. **The game's files**: the player shows the game's folder once in the system's own window (a small Java class of this
   project, as SDL's dialog knows no folder), and the files are copied into the app's own folder with the progress
   shown, checked as on the other platforms; a copy over USB found there too. The program's package holds nothing of
   the game. *Check*: from the emulator's shared storage; a folder that is not the game; a full disk.
5. **The picture and the sound**: the three pictures by F12's button; what a driver lacks told by `render_gl`; the
   sound without gaps. The emulator draws by the notebook's graphics card, so it says nothing of a device's drivers or
   speed. *Check*: captures against Windows' ES 2.0 pictures; the sound's log of missed buffers.
6. **Fingers**: the tablet's and the phone's layouts of `touch.md` at Android's sizes (tablets of 16:10 and 4:3, phones
   as long as 20:9), chosen by the display's size in points; the menu. *Check*: a virtual tablet and the Pixel 7, a
   flight by scripted fingers the same headless.
7. **A gamepad** by SDL, as on the other platforms. *Check*: a script's pad; a real one if Marek has it by hand.
8. **Marek's tablet**: installed over USB (its developer mode switched on by him); flown, the speed measured, the
   defaults for it (`ground-distance`, `object-distance`, `detail`, antialiasing). *Check*: the numbers in
   `verification.md`; Marek's hands.
9. **The package for a player**: one `.apk` for devices, signed by a key that stays on Marek's machine and never comes
   into the repository, with a readme how to install it and copy the game in. No shop. *Check*: installed as a player
   does, an update over the version before keeps the game and the settings.
10. **Everywhere**: the whole `ctest` on Windows, Android's part in `tools/check.sh`; the docs, `README.md`, `CLAUDE.md`.
11. **A Visual Studio solution of its own** (Marek, 2026-12-26: separate, not in `vs/Su27FlankerReborn.slnx`, which must
    open and build without Android's tools); any time after step 3. Written by `tools/vs/generate.py` over the same
    sources; its projects start this project's own CMake presets and scripts (build, package, install, start), so
    there is one build, not two. *To find out*: whether Visual Studio can debug the C++ code on the device. Its own
    Android part for C++ is not installed on the notebook (a download to ask for), and the NDK brings LLDB, not GDB. If it
    does not work comfortably, the solution builds and starts, and that is said. *Check*: built and started in the
    emulator from Visual Studio; a breakpoint, if debugging works.

## Decided

- **The mission editor is on an Android tablet too** (Marek, 2026-12-27), never on the phone. It is in the package since the
  first one; left is a try by hand on the tablet.

## Done when

The game is installed on Marek's tablet, starts in the menu, flies a mission by fingers with sound and comes back;
the phone's layout does the same in the emulator; the tests pass and the docs agree with the code.
