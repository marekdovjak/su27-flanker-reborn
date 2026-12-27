# M7: the Mac, then the iPad and the iPhone

The game on Marek's MacBook first, then on the iPad and the iPhone (Marek, 2026-12-25). What is still to do and how
each step is checked; what is learned goes into `.claude/docs` (`platform.md`, `build.md`, `app.md`, `render-gl.md`,
`setup.md`), what is done gets one or two lines here. Platforms and their GL: `architecture.md` "Platforms";
decisions: `decisions.md`.

## Status
_Last updated: 2026-12-25_

- **What was there before M7**: the portable libraries, their tests, the flights and the pictures without GL pass on
  the Mac (Apple Clang, arm64; `tools/check-mac.sh`), built without the app. Never built there: `platform`,
  `render_gl`, `reborn`; no window was opened.
- **Step 4 done** (2026-12-25): the numpad by Alt and the throttle by R and D, `app.md` "Without a numpad"; F1 to F12,
  Page Up and Page Down by Command and on the Touch Bar, `platform.md` "The interface". Marek's hands still to try them.
- **Step 1 done** (2026-12-25): `reborn.app` builds on the M1 with warnings as errors.
- **Step 2 done** (2026-12-25): a program started over SSH gets its window (GL 4.1 over Metal; two faults of that
  driver met: `render-gl.md`); all of the Mac's tests pass, OpenGL ES's skipped there. The ground's faces almost in one
  plane do not depend on the depth's bits (`render-modern.md` "The ground").
- **Steps 3, 5 and 7 nearly**: the package's `.app` started by `open` flies a mission and plays a track with sound (Core
  Audio), F12 through the three pictures, the log and the settings in their places, Retina's pixels, 60 Hz.
  Marek has it on his desktop. Left for his eye and ear: the dialogs, the
  sound, fullscreen.
- **Steps 9 and 10**: an iPad Pro 13-inch (M4) and an iPhone 15 Plus are paired with the Mac, Xcode with iOS 27's SDK
  and the simulators are there, so nothing to download; Apple's own OpenGL ES is still in that SDK and carries the
  whole picture, so ANGLE waits until it does not (or is too slow: step 15). Signed with a development profile
  Marek downloaded.
- **Step 11 nearly** (2026-12-25, the simulator): the application, all of the window's picture, the background and back,
  the log in the app's documents (`build.md`, `platform.md`). On Marek's iPad Pro (M4) too: the modern
  picture in the display's own pixels at 120 Hz. The sound's session is SDL's
  (`platform.md` "Sound"), the safe area the touch controls' (`touch.md`).
- **Step 15, how fast: done on both** (2026-12-25, the iPad Pro with the M4, 26 s each of `T_CAS_1`, `T_FTOFF` and
  `T_FREEF` flown by scripted fingers, the modern picture with its defaults, 120 Hz): 30 of 9,461 refreshes missed as
  the log counts them, the processor's part of a picture 3 ms (at most 4.8) of the 8.3 there are, so the defaults stayed
  (since 2026-12-27 Medium for the older ones' sake, `app.md` "The settings").
  An iPhone 15 Plus (60 Hz, 2796 x 1290, `T_CAS_1` and `T_FTOFF` the same way): 10 of 3,150 missed, the processor's
  part 5.6 ms (at most 8.0) of 16.7. Left: an older iPad.
- **The icon done** (2026-12-25, Marek's choice): `build.md` "The icon".
- **Step 12 done**, the list again after a flight: the game found in the app's documents, its files in any case, the list of missions
  and tracks (`app.md` "The start", `platform.md`).
- **Step 13 built** (2026-12-25): `touch.md`; flown by Marek on their iPad and laid out again by what they said (the
  right hand has the stick alone, the master modes by a tap on the HUD), which fits them. The phone's layout seen on an iPhone 15
  Plus. Tilting as the stick is not built.
- **Step 14 built** (2026-12-25): `gamepad.md`; flown by a script's pad and read by SDL's virtual one on Windows. Left:
  a real pad on Windows, the Mac and the iPad.

## The Mac

**Done when** the `.app` starts on Marek's MacBook with his game, plays a demo and flies a mission with sound, F12
goes through all three pictures, the tests pass on the Mac and on Windows x64, and the docs agree with the code.

1. **`reborn` builds on the Mac**: a `macos` preset (Ninja Multi-Config, the deployment target named),
   `tools/check-mac.sh` with the app (`REBORN_BUILD_APP=ON`), SDL3's archive taken from this machine's copy by its
   hash. *Check*: warnings as errors, `ctest` there with the tests that need no window; the exit codes and `--help`.
2. **The GL layer on GL 4.1 core**: `reborn_gl_tests` (`gl`, `gl-no-optional`) in a hidden window; `gl-es2` skipped
   without ANGLE. Whether a program started over SSH gets a window at all (Marek signed in at the screen), else started
   through `open`. *Check*: the GL tests; `app-window-*`, `modern-agree-*`, `smooth-*` against the ratchets as they are
   (a picture under its ratchet: its cause first, no ratchet lowered).
3. **The backend's differences**:
   - the log: a start from the Finder has no error stream (`/dev/null`), so `hasConsole()` says so and `reborn.log` is
     written; the lines plain, not `NSLog`'s;
   - the program's folder in a bundle: the folder the `.app` lies in (its own `game` looked for there);
   - Command: a key pressed with it is the system's and never the game's; Command+Q ends the program, not only the
     flight;
   - the dialogs: the folder, the mission, the message boxes; a dialog waits on the main thread;
   - fullscreen, the Retina window's pixels, the swap (vsync, adaptive), the refresh rate the display gives (120 Hz
     ProMotion where there is one).

   *Check*: a test for each part that can have one; the start answered from a file (`app-window-start`); the rest by
   hand on the Mac, listed in step 7.
4. **A keyboard without a numpad**: with Option (Alt) held the top row's digits are the numpad's, the arrows its 4 6 8
   2, `=` and `-` its + and - (the throttle), `/` its /, P its * (the padlock). The original never sees a key pressed
   with Alt, so nothing of the game's is lost; on Windows the same, for notebooks. F-keys with Fn; F11 is the system's
   own by default (said in the readme). *Check*: unit tests of the translation, a window flight with its trace the
   same headless, Marek's hands.
5. **The `.app`**: the bundle by CMake (`Info.plist`: the name, the version, the least system, what the folders' access
   is asked for), one file for Apple silicon and Intel, signed ad hoc. *Check*: `codesign --verify`, `lipo`, started
   by `open`, its log.
6. **How fast**: `--frame-times` of the frames of `verification.md` "Performance" on the M1 at its display's
   resolution; the defaults (`ground-distance` 64, `object-distance` 8, `detail` 8, MSAA 4) kept where they hold the
   refresh, else the Mac's own. *Check*: the numbers in `verification.md`.
7. **The package for a player**: `tools/package-mac.sh` (run here, built there): a zip with the `.app`, the Mac's
   `README.txt`, the licences; the same checks as Windows' package (only the system's libraries, no path of a machine).
   Without Apple's paid account it is not notarised: the readme says how to open it. *Check*: unpacked in a new
   folder with the quarantine mark, started as a player does; then Marek flies it: a demo, a mission, the sound, F12,
   the keys, the mouse, the dialogs, fullscreen.
8. **Everywhere**: the whole `ctest` on Windows x64 and the Mac, `tools/check.sh`; the docs read against the code.

## The iPad and the iPhone

After the Mac. The order may change by what step 9 finds.

9. **What it needs from Marek**: which iPad and iPhone and their systems' versions; his Apple account in Xcode (he
   signs in himself) for the signature; his yes to the downloads (ANGLE; the iOS simulator's system), each with its
   source and size.
10. **ANGLE** (OpenGL ES over Metal), pinned by version and hash, first on the Mac, where `gl-es2`, `modern-es2-*` can
    test it, then for iOS; with it the Mac's way out if Apple drops OpenGL (`architecture.md` "Risks").
11. **The program as an iOS app**: SDL's UIKit backend, landscape, the safe area, put aside and called back (the flight
    paused, GL left alone in the background), the sound's session; no console, the log into the app's documents.
12. **The game's files through the Files app**: the app's documents folder shown there, the player copies the game's
    folder in; found by itself, checked as on Windows. iOS tells capitals from small letters in names, the original
    does not: a file found whatever its case. The choice of a mission without the system's file dialog.
13. **Touch**: the design first shown to Marek (the stick, the throttle, the keys an iPad needs, the views; tilt as a
    choice), built only after his yes.
14. **A gamepad**: the stick, the throttle, the trigger and the views on a standard pad (also on the Mac and Windows).
15. **How fast**, the defaults for each device; the package (his devices through Xcode; TestFlight only if he wants).
