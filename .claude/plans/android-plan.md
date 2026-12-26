# Android: the tablet and the phone

The game on an Android tablet and phone, flown by fingers as on the iPad and the iPhone (Marek, 2026-12-26). It comes
after the work that runs now (M10, the controls on Symbian, M9), but need not wait for all of it: when one of the three
ends, the session that orchestrates the agents decides by the notebook's load (processor, memory, disk) whether Android
starts then or later (Marek, 2026-12-26). Tried in the emulator first; Marek's tablet a few days
later; there is no phone, so the phone is checked in the emulator only. What is still to do and how each step is
checked; what is learned goes into `.claude/docs` (`platform.md`, `build.md`, `app.md`, `render-gl.md`, `setup.md`),
what is done gets one or two lines here.

## Status
_Last updated: 2026-12-26_

- Steps 1 and 2 begun 2026-12-26; step 3 waits until M10 is in `main` (both change `platform` and the app). **Looked at on Marek's notebook**: Android's SDK (platforms 29, 36, 37; build tools to 37.0.0), the
  emulator with the processor's acceleration, a virtual Pixel 7 with Android 15 (x86-64), Java 21, and since
  2026-12-26 the NDK, release 30 (Clang 21; a small C++20 program built by it for ARM 64 and x86-64, not run yet).
- **Known from SDL 3.4.22's source**: it builds an `.apk` by CMake alone, without Gradle (for its own tests, one
  processor a package); its dialogs on Android open files but no folder.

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
   *Check*: started by `adb`, the window's picture captured, put aside and called back ten times.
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

## Open for Marek

- **The mission editor on an Android tablet**: decided so far for Windows, the Mac and the iPad only. Recommended: on the
  tablet as well, since it is made for fingers and is the same code; never on the phone.
- The tablet's type and its Android's version, for step 8.

## Done when

The game is installed on Marek's tablet, starts in the menu, flies a mission by fingers with sound and comes back;
the phone's layout does the same in the emulator; the tests pass and the docs agree with the code.
