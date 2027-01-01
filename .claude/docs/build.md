# The build

## Overview

CMake builds this project's libraries, the executable `reborn` and the tests; on Windows with MSVC through a preset.
Every library is a target with its rules and has code (each its doc); the desktop tools `tools/trace-diff`,
`tools/frame-diff`,
`tools/frame-replay`, `tools/headless` (`reborn-headless`), `tools/smooth-measure` and on Windows `tools/video` (`video-encode`); the unit tests, the check of the includes, the programs' own tests and the reference flights run in
`ctest`; everything with the app also builds on the Mac and on Linux, the unit tests and
the headless simulation for Symbian; `tools/check.sh` runs them all. `render_classic`'s rasteriser and 3D pipeline are portable
code built everywhere, its frame presenter only where `render_gl` is (`src/render/classic/CMakeLists.txt`: with `REBORN_BUILD_APP`;
`render-classic.md`); so are `render_modern`'s parts without GL (its camera, the backdrop's geometry, the smooth
motion, the overlay's layout, the models' meshes and the objects). What the modern renderer draws, the GL layer, the menu's pages and the touch
controls are built with the app, for Symbian's player and with the tests, which hold that player's portable part
(`REBORN_GL_PARTS`); without the app the platform is `src/platform/none/`, which has no graphics driver, so nothing is
drawn there (`src/render/modern/CMakeLists.txt`, `render-modern.md`). A Visual Studio solution generated
from CMake's model (`vs/`) builds the same targets on Windows for the IDE.

## Scope

Owns: the CMake files and presets, how the rules between the libraries are enforced, the compiler's settings, the
third-party code and its pinning, the Visual Studio solution and its generator, the style, how to build and test. Does not own: what each library does and why the
layers are so (`architecture.md` "The layers", "The libraries"), the Symbian toolchains and the M0 programs
(`architecture.md` "Building for Symbian"), what the tests must prove (`verification.md`).

## Key Files

- `CMakeLists.txt` — the project: options, the language, the run-time library, the order of the libraries.
- `CMakePresets.json` — the presets (`windows-msvc-x64`, `windows-msvc-x86`, `windows-msvc-arm64`, `macos`, `linux`, `android-x64`, `android-arm64`,
  their Debug and Release builds and tests; `android-app-x64`, `android-app-arm64`, the application's library alone).
- `cmake/RebornLibraries.cmake` — the libraries, their folders, the libraries each may use, the portable libraries'
  standard headers; `reborn_add_library` and `reborn_compile_options`.
- `cmake/CheckIncludes.cmake` — the check of every library's includes (the test `includes`).
- `src/app/windows/reborn.rc`, `src/app/windows/reborn.manifest` — `reborn.exe`'s version resource and application
  manifest ("The program's resources on Windows").
- `src/app/macos/Info.plist.in` — what the Mac knows of `reborn.app` ("The application on the Mac").
- `src/app/ios/Info.plist.in` — the same for the iPad and the iPhone ("The application on the iPad and the iPhone").
- `src/app/linux/icon.png` — the window's icon on Linux ("Building for Linux").
- `src/app/android/` — the application on Android: `AndroidManifest.xml`, its window (`FlankerActivity.java`), the icon's
  files (`res/`) ("The application on Android").
- `tools/icon/` — the program's icon: its model and drawing (`aircraft.js`) and what makes the systems' files of it
  (`generate.py`) ("The icon"); the files: `src/app/windows/reborn.ico`, `src/app/macos/reborn.icns`,
  `src/app/ios/Assets.xcassets/`, `src/app/linux/icon.png`, `src/app/android/res/`.
- `cmake/symbian-picture-floats.rsp` — the options of `PICTURE_FLOATS` for compiler B ("The processor's instructions").
- `cmake/DebugReports.cpp` — added to every program on Windows: a Debug build's runtime asserts to stderr, no dialog.
- `third_party/` — SDL3 and doctest, pinned by version and SHA-256; their licences.
- `src/core/CMakeLists.txt`, `src/data/CMakeLists.txt`, `src/sim/CMakeLists.txt`, `src/scene/CMakeLists.txt`,
  `src/audio/CMakeLists.txt`, `src/menu/CMakeLists.txt`, `src/editor/CMakeLists.txt`, `src/ui/CMakeLists.txt`, `src/render/gl/CMakeLists.txt`,
  `src/render/classic/CMakeLists.txt`, `src/render/touch/CMakeLists.txt`, `src/render/ui/CMakeLists.txt`,
  `src/render/modern/CMakeLists.txt`, `src/render/map/CMakeLists.txt`, `src/render/model/CMakeLists.txt`,
  `src/net/CMakeLists.txt`, `src/platform/CMakeLists.txt`, `src/app/CMakeLists.txt` — each library's target.
- `tests/` — the tests' targets (`tests/CMakeLists.txt`), the unit tests' main and the test of the compiler's
  settings (`tests/unit/`).
- `tests/gl/` — `reborn_gl_tests`, the GL layer and the modern renderer drawn in a hidden window and read back
  (`render-gl.md` "Tests", `render-modern.md` "Tests").
- `tests/app/` — `reborn_capture_check`, the program's capture against the converted picture, and
  `reborn_frame_times_check`, a `--frame-times` file read back (`app.md` "Tests").
- `tests/tools/` — `reborn_trace_samples`, the traces `trace-diff`'s cases compare, and `ExpectExit.cmake`, a program's
  exit code and output checked (`trace.md` "Tests"); `ReferencePair.cmake`, a reference flight's two recordings
  compared (`verification.md` "The reference flights"); `SimFlight.cmake`, a reference flight run by the simulation and
  compared, or a trace a phone or the emulator wrote only compared (`verification.md` "The simulation's gate");
  `reborn_frame_samples`, the frames, masks and manifests `frame-diff`'s and `frame-replay`'s cases compare
  (`frames.md` "Tests"); `ReferenceFrames.cmake` and `FrameReplay.cmake`, a reference flight's frames compared and
  replayed (`verification.md` "The reference frames"); `ModernAgree.cmake`, a reference flight drawn by both renderers
  and compared (`verification.md` "The modern picture against classic flat"); `ModernEs2.cmake`, a reference flight's
  modern pictures in OpenGL ES 2.0 and in desktop GL 3.3 compared (`verification.md` "The modern picture in OpenGL ES
  2.0").
- `tests/modern/` — each reference flight's share of the view's pixels the modern picture agrees in.
- `tests/tracks/` — each reference flight's arguments and the step it agrees to (`verification.md`).
- `tools/trace-diff/CMakeLists.txt` — the desktop tool's target (`trace.md` "trace-diff").
- `tools/frame-diff/CMakeLists.txt` — the desktop tool's target (`frames.md` "frame-diff").
- `tools/frame-replay/CMakeLists.txt` — the desktop tool's target (`frames.md` "frame-replay").
- `tools/headless/` — `reborn-headless`, the headless simulation without a window or SDL (`sim.md` "A flight run
  headless").
- `tools/smooth-measure/CMakeLists.txt` — the desktop tool's target, on `render_modern`'s portable smooth motion
  (`performance.md`).
- `tools/video/` — `video-encode`, a flight's video into an MP4, on Windows alone (`video.md` "The encoder").
- `tools/symbian/headless/` — the headless simulation as a Symbian program, and `run-flights.sh`, the reference
  flights run by it in EKA2L1 or on a phone and compared here, the budget's flights timed ("Building for Symbian").
- `tools/symbian/player/` — the game on Symbian (`player.md`); `tools/symbian/shared/` — the Symbian
  code the programs share (the bridge between a program's two parts, files and log, the window).
- `tests/unit/Test.h`, `tests/unit/TestRunner.h`, `tests/unit/TestRunner.cpp` — the portable tests' macros: doctest on
  the desktop, the small runner where doctest cannot run.
- `tests/symbian/` — the portable unit tests as a Symbian program, its builds with compilers A and B.
- `tools/msvc.cmd`, `tools/msvc-x86.cmd`, `tools/msvc-arm64.cmd` — run a command in the Visual Studio x64 (x86, ARM64)
  tools' environment.
- `tools/vs/generate.py` — writes the Visual Studio solutions (Windows, Android, Symbian) and their projects from CMake's model ("A Visual Studio
  solution").
- `vs/` — the solution `vs/Su27FlankerReborn.slnx`, a project per target (generated), `vs/Reborn.props` (written by
  hand), `vs/local.props.example`; `vs/android/` and `vs/symbian/`, the phones' solutions, each a project (generated) with
  its `.props` (by hand).
- `tools/vs/run-android.sh`, `tools/vs/run-symbian.ps1` — what Ctrl+F5 starts in the phones' solutions.
- `tools/check.sh` — the local check: every build and test of the development machine in one run.
- `tools/package.sh`, `tools/package-mac.sh`, `tools/package-linux.sh`, `tools/package-android.sh` — the packages for a
  player on Windows, the Mac, Linux and Android ("The package"); `tools/package/linux/add-to-menu.sh` — goes into Linux's;
  `tools/package/README.txt` — their `README.txt`, `tools/package/readme.sh` the one of a platform from it,
  `tools/package/third-party.sh` the licences.
- `tools/check-linux.sh` — the portable libraries and their tests built and run on Linux with GCC or Clang.
- `tools/linux/` — the whole program on Linux ("Building for Linux"): `Dockerfile` (the system it is built and tried in),
  `check-app.sh` (built, its tests with a window, a flight on Wayland), `build-program.sh` (the player's), `common.sh`.
- `tools/check-mac.sh` — everything, the app too, on a Mac over SSH with Apple Clang; `tools/mac-common.sh` — what it
  shares with `tools/package-mac.sh` (the way to the Mac, the tree and SDL3's archive sent there; only a
  file whose content changed gets a new time, so that what is built there is always built of what was sent).
- `tools/android/` — Android ("Building for Android"): `part.sh` (its parts of `tools/check.sh`), `check.sh` (the libraries and their tests built and run in the
  emulator), `app.sh` (the application built, packed, installed and started), `emulator.sh` (this project's own virtual
  devices), `pictures.sh` (the pictures compared with Windows'), `pad.py` (the gamepads of a check), `package.py` (a
  package put together without Gradle), `new-key.sh` ("The key of Android's package"),
  `sdl-test.sh` with `sdl-test/` (one of SDL's own tests as a package), `device-run/` (what lets this PC's `ctest` run
  the device's programs), `limited.py` (a program with a limit of time), `common.sh` (where the SDK, the NDK and Java are).
- `tools/compare-pictures.sh` — two builds' pictures compared byte for byte by their manifests and digests (the
  frames too where they are), a line per flight; by default the flights the frame tests register (`frame-<flight>`:
  those with `tests/frames/<flight>.txt`), a flight neither build drew skipped with a note, a folder of a flight no
  longer registered named and not compared (`verification.md` "Determinism across builds").
- `tools/symbian/check-gcc14-lists.sh` — compiler A's hand-written source lists (`build-gcc14.cmd`) checked against
  CMake's ("Building for Symbian").
- `.clang-format`, `tools/style/blank_lines.py` — the style and its blank lines ("The style").

## Building on Windows

Visual Studio 2022 or later with the C++ desktop workload (its CMake and Ninja are used; nothing else needs
installing). `tools/msvc.cmd` finds the newest Visual Studio with the x64 C++ tools (`vswhere`), sets up its
environment (`vcvars64.bat`) and runs the command given; from the repository's root:

```
tools\msvc.cmd cmake --preset windows-msvc-x64
tools\msvc.cmd cmake --build --preset windows-msvc-x64-debug
tools\msvc.cmd ctest --preset windows-msvc-x64-debug
```

`-release` in place of `-debug` for the Release build. The preset uses Ninja Multi-Config (Debug and Release) and
builds into `build/windows-msvc-x64` (the program: `src/app/<config>/reborn.exe`, the tests:
`tests/<config>/reborn_unit_tests.exe`). The first configure downloads SDL3 and doctest; the first build compiles
SDL3 (a few minutes).

**x86**: `tools\msvc-x86.cmd` with the preset `windows-msvc-x86` (`build/windows-msvc-x86`) builds the portable
libraries and their tests in 32 bits, without the app. Configured with `-DREBORN_GAME_DIR=<the game folder>` its
tests also compare `core`'s fixed-point math with the original's own routines (`core.md` "Tests"); in Release,
about 30 s. The compiler is the 64-bit one that makes 32-bit programs (`Hostx64\x86`): the 32-bit one runs out of
memory (C1060) at the constructors of the largest classes (`DebriefingSummary`, `ModernObjects`). A build folder
configured before 2026-12-27 is made anew by `cmake --fresh`, with the game's and the traces' folders given again (a
plain configure over it forgets them, and their tests are skipped); `tools/check.sh` does it by itself.

**Windows on ARM**: `tools\msvc-arm64.cmd` with the preset `windows-msvc-arm64` (`build/windows-msvc-arm64`) builds the
program alone, without the tests and the tools, by the 64-bit compiler that makes ARM64 programs (a component of Visual
Studio of its own, `setup.md` "Windows: the host"). An x64 PC builds it and cannot run it. **Not run yet**, and
released so (`decisions.md`, 2026-12-31); the readmes say it. `-DREBORN_BUILD_TESTS=ON` makes the tests for such a PC.

Options: `REBORN_BUILD_APP` (default on: `platform`, the renderers, `app`, SDL3), `REBORN_BUILD_TESTS` (default on),
`REBORN_BUILD_TOOLS` (default on: the desktop tools, `tools/trace-diff`, `tools/frame-diff`, `tools/frame-replay`,
`tools/headless`, `tools/smooth-measure`, on Windows `tools/video`),
`REBORN_WARNINGS_AS_ERRORS` (default off); `REBORN_GAME_DIR` (a path, default empty) names the game folder for the
local tests that need it; `REBORN_TRACES_DIR` (a path, default empty) the folder of the reference traces, local
material never committed (`verification.md` "The reference flights"; on the development machine
`.claude/local/traces/reference/`, set in its Windows build folders: `-DREBORN_TRACES_DIR=<folder>` at configure).
With the first three off only the portable libraries are configured, which
is what a Symbian build of the core needs (the Symbian build turns the app and the tools off itself).

## A Visual Studio solution

`vs/Su27FlankerReborn.slnx` with a project per CMake target, committed, for working in Visual Studio (2026, and 2022
from 17.14); CMake stays the build of record (the presets, `tools/check.sh`, Linux, the Mac, Symbian). Every path in
it is relative; nothing of a machine is in it.

- **Generated**: `python tools/vs/generate.py` configures the presets `windows-msvc-x64` and `windows-msvc-x86` into
  `build/vs-cmake/<arch>` with a File API query (codemodel v2, warnings as errors) and writes from CMake's own model
  each target's `.vcxproj` and `.filters` (`vs/<target>/`), the third party's two projects and the solution
  (`--reuse`: from the last configure, without CMake). A new source, target or flag of the CMake files comes in with
  the next run; nothing is listed by hand. It stops on a compiler, linker or assembler flag it does not map to an
  MSBuild setting, on a folder it cannot name relatively, and on any absolute path in what it writes. Regenerated
  after a larger piece of work or on Marek's request, not after every step; the generated files are not edited.
- **The solution in Visual Studio 2026's own form**: VS rewrites a `.slnx` it opens into its normalised form, so the
  generator writes exactly that form and opening the solution leaves it unchanged in git. Each project has
  `Path`, then `DefaultStartup` (the start-up project), then `Id`: the project's `ProjectGuid` in lower case without
  braces (VS takes it from the `.vcxproj`; the generator makes it a UUID v5 of the target's name). No `BuildType`
  lines (Debug and Release are VS's default); the solution's x86 picks a project's Win32 by itself, so a project
  with Win32 is a single `<Project ... />` line, and a project with only x64 has `<Platform Project="x64" />` and
  `<Build Solution="*|x86" Project="false" />`. The header comment stays (VS keeps it); CRLF, no BOM.
- **What it maps**: the resource script with its defines (`ResourceCompile`), the manifest, the compiler's settings of each configuration and platform (Debug and Release; x64 from the x64
  preset, Win32 from the x86 one), the defines of single sources (the game tests'), the include folders
  (`$(RebornRoot)...`, `$(RebornThirdPartyDir)...`), MASM per platform (`X86Cpu.asm` x64, `OriginalCall.asm` Win32
  with `/safeseh`), the system libraries of the link line, and project references from CMake's dependencies (an
  executable references every library it links: MSBuild does not pass static libraries on). A target the x86 preset
  does not build (`reborn`, `render_map`, `render_model`, SDL3, `reborn_capture_check`,
  `reborn_frame_times_check`, `reborn_gl_tests`, `reborn_net_tests`) has only x64 and is not built in the solution's
  x86. An interface library (`core`)
  is a utility project with its folder's headers.
- **`vs/Reborn.props`** (by hand, imported by every project): `RebornRoot`, the toolset of the MSBuild that runs
  (`$(DefaultPlatformToolset)`: v145 under VS 2026, v143 under VS 2022), outputs in `build/vs/<platform>/<config>/`
  and objects in `build/vs/obj/<project>/`, the optional `vs/local.props`, and `reborn`'s debugger arguments.
- **`vs/local.props`** (git-ignored; copy `vs/local.props.example`): `RebornGameDir` and `RebornTracesDir`, this
  machine's game folder and reference traces. They become the game tests' `REBORN_GAME_DIR_STRING` and
  `REBORN_TRACES_DIR_STRING` (with forward slashes), as `REBORN_GAME_DIR` and `REBORN_TRACES_DIR` do in CMake; left
  empty, those defines are left out and the tests pass with a message. `reborn` started from Visual Studio gets
  `--game "$(RebornGameDir)"`, and with `RebornPlay` set (a track, e.g. `GATTACK1.TRK`) also `--play
  "$(RebornPlay)"`: the track played in the window. Arguments set by hand in VS's Debugging page are kept in the
  git-ignored `vs/reborn/reborn.vcxproj.user`, which MSBuild reads after these and which wins over them. The
  configure itself uses placeholders that the generator replaces with these properties.
- **Start-up project**: `reborn`, first in the solution with `DefaultStartup="true"` (the `.slnx` attribute of VS
  2026; Visual Studio keeps a start-up project chosen by hand in its own `.vs/` folder).
- **Third party**: the project `third_party` (a utility project every other one references), downloads each
  archive that `third_party/CMakeLists.txt` pins with MSBuild's own tasks (`DownloadFile`, `VerifyFileHash` SHA-256,
  `tar.exe`) into `build/vs/third_party/` once, a stamp named by the hash beside it; a new pin needs a regeneration.
  `SDL3` is a static library (`/MT`) generated from the sources, per-file settings and compiler settings of SDL's own
  `VisualC/SDL/SDL.vcxproj` and `Directory.Build.props` in the archive, without `DLL_EXPORT`, with `SDL_STATIC_LIB`
  as SDL's CMake build has it; the stock Windows build config (`SDL_build_config_windows.h`). doctest is its header.
- **Build from the command line**: `msbuild vs\Su27FlankerReborn.slnx -m -p:Configuration=Debug -p:Platform=x64`
  (`Release`, `x86`), no warnings with either Visual Studio. The tests that `ctest` runs from scripts (the
  trace-diff and frame-diff cases, the reference flights) are not in the solution: run the built programs by hand,
  or the CMake build.

## A Visual Studio solution for Android

`vs/android/Su27FlankerRebornAndroid.slnx`, apart from the one for Windows, which needs nothing of Android. One project
that starts `tools/android/app.sh`, so there is one build: the package it makes is `app.sh`'s own. What the machine needs is
`setup.md` "Android", Git for Windows and Python.

- **Open** it in Visual Studio; the sources of the program and its libraries, Android's Java part and the scripts are in the
  project, written by `tools/vs/generate.py` from CMake's model for Windows (Android's tools are not asked).
- **The configuration** says what for: `Debug Emulator`, `Release Emulator` (x86-64), `Debug Device`, `Release Device`
  (ARM 64).
- **Build** makes `build/android/app/flanker-reborn.apk`, only what changed compiled. Errors are in the Error List and lead
  to their line. A build cancelled ends everything it started (`tools/android/limited.py`).
- **Ctrl+F5** builds, installs and starts it (`tools/vs/run-android.sh`), its log in a window: S there stops the program, any
  other key leaves it running. The emulator is this project's own, started when it does not run, and has no window
  (`emulator.sh screen FILE.png` takes its picture, `emulator.sh stop` ends it). A device: the only one connected, else
  `RebornAndroidDevice` in `vs/local.props`.
- **No debugging of the C++ code**: F5 does what Ctrl+F5 does. Visual Studio debugs Android through GDB alone, and the NDK
  has had none since r24, only LLDB. What it would take is a download: Visual Studio's component `Component.MDD.Android`
  ("C++ Android development tools", 1.3 MB, which Microsoft no longer supports) and the NDK r23c
  (`Component.Android.NDK.R23C`, 788 MB) for its GDB, older than what r30's Clang writes. Not tried.
- **`vs/android/Android.props`** (by hand): the commands and IntelliSense's settings, the NDK's Clang with its headers. `ToolsetISenseIdentifier` chooses
  Visual Studio's engine for Android; without it the sources are read as Microsoft's compiler reads them.

## A Visual Studio solution for Symbian

`vs/symbian/Su27FlankerRebornSymbian.slnx`: the player alone, one project that starts
`tests/symbian/build-gcc14.cmd player` ("Building for Symbian"; `C:\Symbian` as `setup.md` says).

- **Build**, `Release`: `build/symbian/reborn_player_gcc14.sisx`, the same program as the whole script makes (the
  `.exe` differs in its time and checksum alone), and its `.elf` with the debugger's information. `Debug`: the same with
  `-Og`, into `build/symbian/debug/`. The sources are compiled where they lie, only what changed, `REBORN_JOBS` (4) at a
  time: a minute the first time, three seconds when nothing changed.
- **The sources** listed are those of the script's own lists, with their headers.
- **Ctrl+F5** installs the player by CODA and starts it (`tools/vs/run-symbian.ps1`, `tools/symbian/coda/coda.py`);
  the phone's address is `RebornSymbianPhone` in `vs/local.props`.
- **No debugging**: F5 does what Ctrl+F5 does. Tried with `symbian-vs-devkit`'s `coda_gdbserver.py` and a made-up phone
  (2027-01-01): gdb stops at a line of the sources, but Visual Studio's `Debug.MIDebugLaunch`, called by a script from F5,
  started no debugger. Ctrl+F5 and the player's own log are the way.
- **`vs/symbian/Symbian.props`** (by hand): the commands and IntelliSense's settings, the script's defines and folders.
  `ToolsetISenseIdentifier` chooses Visual Studio's engine for GCC on ARM; without it every header of GCC is an error. The
  parts with the SDK's headers, which the script compiles apart, have them in the project file by file;
  `vs/symbian/IntelliSense.h`, read by IntelliSense alone, silences two errors GCC does not find in the SDK. IntelliSense
  takes the headers the build fixes, so those parts are right after the first build.

## Building for Linux

GCC, x86-64. On a Linux machine with GCC 13, CMake 3.28, Ninja and SDL3's development packages (the list is
`tools/linux/Dockerfile`'s): `cmake --preset linux`, `cmake --build --preset linux-release`, `ctest --preset
linux-release`.

From the Windows machine it is built in a container in WSL, so nothing is installed into WSL itself: the image is Debian 12
with GCC 13 (`tools/linux/Dockerfile`), named by its recipe's hash and built once when the recipe is new. An older system on
purpose: a program needs at least the C library it was built against.

- **`tools/linux/check-app.sh [ctest's arguments]`** (in WSL; `tools/check.sh --only linux-app`): everything with warnings as
  errors in `~/reborn-build/linux-app`, then the tests with the label `window` on Xvfb, a screen of memory, drawn by the
  processor (Mesa's llvmpipe), then a flight in a window and over the whole screen on Wayland (Weston without a display).
  `REBORN_GAME_DIR` is copied there: the game's names in any case are looked for on a disk that tells them apart
  (`platform.md` "The files' names in any case").
- **`REBORN_TEST_GPUS=0`** says that the processor draws: no lock and no test alone, each counted as three threads of `-j`,
  only those that meet over the network one after another; three times the time limits; `REBORN_BY_PROCESSOR=1` in the
  tests' environment, by which `SmoothPictures.cmake`, `ModernEs2.cmake` and `WindowFlight.cmake` take bounds for its
  rounding and its speed. Three are off (`app-window-graphics-keys`, `-touch`, `-sea`, "Disabled" in the summary): they fly
  with the strong sea or relief, which takes the processor seconds a picture. All of them: about 9 minutes with
  `REBORN_JOBS=12` (**measured** 2026-12-31). `REBORN_TEST_JOBS` gives the tests a `-j` other than the compilers': 9 runs
  three with a window at once. The pictures the tests compare (some 14 GB) are deleted when all passed; after a failure they
  stay in `build/tests/`.
- **On the graphics card, in WSL itself**: the program `check-app.sh` built runs there too, and so do its tests:
  `DISPLAY=:0 GALLIUM_DRIVER=d3d12 SDL_VIDEO_DRIVER=x11 ctest --test-dir ~/reborn-build/linux-app/build -R <name>` (Mesa over
  Direct3D 12). The three above passed there (2026-12-31), as fast with the strong sea as with the soft one.
- **What SDL3 leaves out**: a system's part (X11, Wayland, PulseAudio, PipeWire, ALSA, D-Bus, udev) whose headers are missing
  is left out with a line of the configure's output alone, or stops it. `check_sdl_parts` (`common.sh`) refuses a build
  without one of them: a player would have no window or no sound.
- **What the program needs of the system**: only the C library. `libstdc++` and `libgcc` are linked in
  (`src/app/CMakeLists.txt`); SDL opens the rest by itself when it runs and does without what is not there.
  `std::random_device` asks for glibc 2.36 (`arc4random`), and `libstdc++` brings it even unused: `src/app/GameFinder.cpp`
  asks the kernel for a number by chance, and `--gc-sections` drops what is not used. The package holds the least system at
  glibc 2.35 (Ubuntu 22.04).
- **The icon**: a program carries none there. `src/app/linux/icon.png` is copied beside `reborn` and the window takes it
  (`platform.md` "Linux").

**Tried only in a container and in WSL** (2026-12-31), not on a PC with Linux: its graphics drivers, how smooth it is and
the desktops' own handling of a full screen are not known.

## Building for Symbian

The portable libraries, their unit tests, the headless simulation and the game, called the player (`player.md`), as M0
decided (`decisions.md`, `architecture.md` "Building for Symbian"). The player is the game on Symbian: no backend of
`platform` and no `app` are built there (`architecture.md` "The game on Symbian").

- **B, symbian-platform** (in WSL): `tests/symbian/build-clang.sh` configures this project's own `CMakeLists.txt`
  with the SDK's toolchain file (`symbian-arm.cmake`, ARMv6 in ARM instructions, `-O3`, Release, warnings as errors), builds
  `reborn_unit_clang`, `reborn_headless_clang` and `reborn_player_clang`, packs each with its folder's `symbian.toml`
  (`tests/symbian/`, `tools/symbian/headless/`, `tools/symbian/player/`) and self-signs it:
  `build/symbian/reborn_<unit|headless|player>_clang.sisx` and their `.elf`. The packager is told the SDK's manifest
  (`SYMBIAN_SDK_MANIFEST`, as every B build script of `tools/symbian/` tells it), so no SDK needs to be installed
  as the active one. The toolchain file sets `SYMBIAN_TARGET_ARCH`; the
  project then sets `REBORN_SYMBIAN`, turns `REBORN_BUILD_APP` off, includes the SDK's `SymbianApp`, links each
  library with `Symbian::Runtime` (the SDK's libc++ headers and options) and builds `tests/symbian/` (in place of the
  doctest tests), `tools/symbian/headless/` and `tools/symbian/player/`. Of the application's libraries `ui` and `menu`
  are built as everywhere, and `render/gl`, `render/ui`, `render/modern` and `render/touch` for the player; of `platform` only its interface's headers
  (`render-gl.md` "The loader"). Each program is a folder of its own: `symbian_add_executable` takes
  every source below a folder with a `symbian.toml`. Its work folder is `~/reborn-build/unit-clang` (`UNIT_WORK`),
  emptied only when it carries the script's mark. The script takes the Windows folders out of WSL's `PATH` first: CMake's `find_program` looks
  through each, and over `/mnt/c` that made the configure take minutes instead of seconds.
- **A, GCC 14.2 with the Belle SDK**: `tests/symbian/build-gcc14.cmd` runs natively on Windows 11 when the Symbian
  tools are in `C:\Symbian` (GCC 14.2 in `gcc-14.2.0`, the Qt SDK 1.2.1's Belle SDK in `SymbianSR1Qt474` with its
  product header `include/symbian_os.hrh`, GCC's own preprocessor for the resource, the keys `keys\dev.key` and
  `dev.cer`; `setup.md`), else in the Symbian VM, sent with `tools/symbian/vm/send.sh`. Either way it compiles the same sources by the commands of the M0 programs (no CMake): the
  portable ones (the libraries once for all three programs) with only the compiler's freestanding headers, the Symbian
  parts with the SDK's; `build/symbian/reborn_<unit|headless|player>_gcc14.sisx` and their `.elf`. The VM's `R:` is the main checkout: from a worktree the command is `call R:\<the worktree's folder>\tests\
  symbian\build-gcc14.cmd` (`tools/check.sh` writes it), and `send.sh` queues it in the main checkout's `build/vm`.
  The objects go to the linker through response files (`lib.rsp`, `tests.rsp`, `headless.rsp` in the work folder
  `C:\reborn-build\unit-gcc14`; `shared.rsp`, `player.rsp` and `gl.rsp`, what draws by OpenGL, too): the list is longer than cmd's 8,191 characters.
  `build-gcc14.cmd player [debug]` builds the player alone for the work on it, only what changed
  ("A Visual Studio solution for Symbian"; `tools/symbian/compile-changed.py`).
  Its two lists of sources (the libraries' and the tests') are written by hand: `tools/symbian/check-gcc14-lists.sh`
  compares them with CMake's (the `.cpp` files of
  `src/{data,sim,scene,ui,menu,render/{classic,modern,gl,ui,touch},audio}`'s
  `CMakeLists.txt` outside `if(REBORN_BUILD_APP)`, the tests of B's program in `tests/symbian/CMakeLists.txt`) and
  names what one has and the other lacks; both Symbian parts of `tools/check.sh` run it first, so a source added in
  CMake only fails there in a second rather than at A's link. A's freestanding library is the strict check of the allow list:
  a standard header outside it does not compile there. A is also where `int32_t` is `long`, not `int` (`core.md`):
  code that mixes them compiles on the desktop and fails here. Warnings are errors for the portable sources only
  (the SDK's own headers warn); the link takes Open C's `libc.dso` for the `memcmp` and `memcpy` the compiler calls
  for comparisons and copies (`std::array ==`, `std::string_view ==`).
- **The processor's instructions** (since 2026-12-28): ARM, not Thumb, of ARMv6, the phones' own processors (ARM11):
  the flight's drawing took a third less of the processor (`performance.md`). No unaligned
  access. Floating-point numbers are counted by the compilers' routines, in the simulation everywhere (the unit gave the
  flight only about 4 %), except in the libraries only the picture or the sound is made of (`scene`, `render_modern`, `audio`: `PICTURE_FLOATS`
  of `reborn_add_library`, `:compile` in `build-gcc14.cmd`): there the processor's unit counts them (VFPv2), four to six
  times faster in EKA2L1 for the menu's live scene. They pass numbers in the integer registers as the rest does
  (`softfp`), so the two may call each other and OpenGL. B's SDK refuses every option of that kind in a program with
  OpenGL, therefore the options come from a file (`cmake/symbian-picture-floats.rsp`). The M0 programs (`tools/symbian/probe/`, `gles/`, ...) stay ARMv5T in
  Thumb. The player alone links the graphics chip's libraries (`libegl`, `libglesv2`).
- **The program** (`tests/symbian/UnitTestsSymbian.cpp`; UIDs 0xE527000A for A, 0xE527000B for B): runs every case
  of the portable tests and writes `C:\Data\reborn-unit-<gcc14|clang>.txt` and the same into `E:\Data`: a
  `unit.case=` line per case, `unit.fail=<file>:<line> <case>: <expression>` per false check (also to `RDebug`),
  `unit.cases`, `unit.checks`, `unit.failures`, `unit.end=ok`. The cases run in a thread of their own with the
  budgets' stack and heap (256 KB, up to 64 MB; a program's main thread has a heap of 1 MB by default, too little for
  the cases' worlds); a panic there is written as the report (`unit.panic=<category> <reason>`). It ends with the
  number of failed checks; `-quiet` leaves out the note at the end. Run in EKA2L1 with
  `tools/symbian/emu/run-in-emulator.sh`; on a phone `tests/symbian/run-on-phone.sh HOST:PORT NAME` installs both
  packages through CODA, runs each with `-quiet`, fetches the reports into `build/unit/phone/<name>/` and ends with
  1 unless both passed (CODA: `architecture.md`; over USB `HOST:PORT` is 127.0.0.1:1534 with
  `tools/symbian/coda/usb_bridge.py` running on Windows).
- **Verified** 2026-12-19: A's and B's builds pass every case in EKA2L1 with the E7's firmware and on the E7 and
  the 808.
- **The headless simulation** (`tools/symbian/headless/`; UIDs 0xE527000C for A, 0xE527000D for B):
  `HeadlessSymbian.cpp` (the Symbian part: the flights' list, the log, the thread) and `HeadlessRun.cpp` (the
  portable part: a flight's command line into `sim`'s `runFlight`, `sim.md` "A flight run headless"), joined by
  `tools/symbian/shared/Bridge.h`, which has only built-in types (A's libstdc++ headers clash with the SDK's `gcce.h`,
  so neither part sees the other's headers); the bridge's Symbian side (`SymbianIo`: files, the log, the flight's
  memory, the counter) and its portable side (`FlightIo`: the command line in the program's folders, the flight's
  file found, the game's files, the flight's host) are shared with the player. The flights run in a thread of their own with 256 KB of stack and a heap of up to
  64 MB (`architecture.md` "The budgets"); every file and block comes from that heap (`User::Alloc`) and is freed after
  each flight. Its folders are `architecture.md` "Data"'s on drive E:: the game from `Game\` when a line names no
  `--game`, a relative `--trace`, `--controls-from`, `--clock-from`, `--pictures`, `--picture-steps` or `@` file in
  `Test\`, `User\` made. Its command
  line is one flight's (`reborn-headless`'s, with `--pictures` the classic renderer's frames: `render-classic.md` "A
  flight's pictures", each file written whole through the Symbian part), or `@<file>` with a flight per line (`#` a
  comment), or nothing:
  `@flights.txt`. The log, `Test\reborn-headless-<gcc14|clang>.txt` (and `RDebug`), rewritten after each flight: `headless.flight=` and
  the runner's lines (with `--time` the slowest step), `headless.result=` with the heap's size, then
  `headless.flights=`, `headless.failures=`, `headless.end=ok` (`headless.panic=` when the thread died). It ends with
  the number of flights that failed.
- **The reference flights on Symbian**: `tools/symbian/headless/run-flights.sh emulator <gcc14|clang>` or `phone
  HOST:PORT NAME [TAG ...]` (in WSL; `REBORN_GAME_DIR`, `REBORN_TRACES_DIR`, trace-diff of the Linux GCC build or
  `REBORN_TRACE_DIFF`): every flight of `tests/tracks/` whose reference the references' `manifest.txt` names (the
  clock's flights, recorded once beside them, stay on the desktop) and four short ones of
  M6g's survey (`REBORN_FLIGHTS` names others, `survey/NAME` or `live/NAME` for those folders'), a track flown only one
  step past its gate (`--steps` its `until` and one, so the traces stay small: about 60 MB in all).
  `E:\Data\Su27FlankerReborn\` staged (the five libraries in `Game\`, the flights' files in `Game\MISSION\` by their
  own names, `SHOW_96.TRK` of the New missions too: the program splits its line at spaces and takes no quotes; in
  `Test\` the flights' list and, for a flight that takes `@reference`, the reference's head, its blocks before the
  first step, and of its steps only the fields `time.ms` and `pictures`, as `Controls\<flight>.trace`: the scripted
  controls and the clock), the program run (EKA2L1:
  `run-in-emulator.sh` with the staged folder put on drive E:, ended as soon as the log's last line is written; a
  phone: the files put through CODA, the game's only when missing or of another size, both packages installed, each
  run without questions for its first 15 s, since asking stalls the phone and would show in the steps' times), the
  log and the traces fetched into `build/headless/<emulator|NAME>/<tag>/` and each compared with its reference by
  `tests/tools/SimFlight.cmake -DTRACE=` (`verification.md` "Determinism across builds"). With the reference frames
  it also flies the registered flights of pictures (every `tests/frames/<flight>.txt` with reference frames on the
  machine; its arguments, the reference's run 1
  manifest as `Test\Frames\<flight>.txt`, `--pictures Pictures\<flight> --time`; the cockpit's `SW0*.IMG` and
  `su27.ini` staged in `Game\` with the libraries), and compares each flight's `manifest.txt` and `digests.txt` with
  Windows x64 Release's (`REBORN_PICTURES_BASE`, else `build/windows-msvc-x64/tests/frames/Release`) by
  `tools/compare-pictures.sh`: from EKA2L1 the frames come back too (and are checked against their digests), from a
  phone only the two lists (the frames, about 200 MB, stay on its card). `REBORN_PICTURES=0` leaves them out. Last
  the budget's flights (`performance.md`): the seven tracks of the New missions' `TB_VS_MB` (736 units,
  115,000 to 128,000 steps each) played whole with `--time` and no trace, each required to end by its track's end
  (`REBORN_BUDGET=0` leaves them out; so does a game folder without them). Then the joystick's flight
  (`tests/joystick/T_FREEF.txt`, as `joystick-flight` flies it on the desktop), its `Traces\joystick.trace` compared
  with Windows x64 Release's (`REBORN_JOYSTICK_BASE`, else `build/windows-msvc-x64/tests/joystick/joystick.trace`) by
  `trace-diff`; `REBORN_JOYSTICK=0` leaves it out, and so does a missing base. The run's limit: 1,800 s in EKA2L1,
  `REBORN_PHONE_TIMEOUT` on a phone (3,600 s; 15 flights with all the pictures take the E7 more than half an hour); a
  log without `headless.end=ok` is reported with the number of flights it holds. On a phone CODA is asked nothing for the first `REBORN_PHONE_QUIET` seconds (15), then every 10 s; each
  question stalls the phone for about 16 ms, which a longer run shows as its slowest step: for the budget measure the
  budget's flights alone (`REBORN_FLIGHTS=- REBORN_PICTURES=0`) with a quiet time longer than the run (420 s on the
  808, under 250 s each build), under another NAME so the full run's results stay. Ends with 1 unless every flight of every build ran and equals its reference, every picture the base's, and
  every budget flight played to its end.
- **The player** (`tools/symbian/player/`, `player.md`; UIDs 0xE527000E for A, 0xE527000F for B): the
  Symbian part (`PlayerSymbian.cpp`: the window, the flight's thread, the exit keys) and the portable part
  (`PlayerRun.cpp`, the flown mission's controls beside it), joined by `PlayerBridge.h` as the headless program's are;
  the portable part is also in `reborn_unit_tests` on the desktop. `run-flight.sh <gcc14|clang>` there flies a mission in
  EKA2L1 and replays it on the PC, `run-menu.sh <gcc14|clang>` uses the menu there (`player.md` "Checking it"); `tools/symbian/touch/build-clang.sh` builds the fingers' test (UID 0xE5270010), `tools/symbian/shot/build-clang.sh` the program that keeps a picture of the
  phone's screen (UID 0xE5270011). `tools/symbian/player/run-player.sh
  <gcc14|clang>` (in WSL, `REBORN_GAME_DIR`) runs it three times in EKA2L1: classic flat's screen at a held step against
  `reborn-headless`'s frame of that step scaled the same way (`compare-screen.py`), the modern look's against the picture
  of Windows' own `reborn`, and the pace (reported only:
  EKA2L1 is slower than a phone). **Verified** 2026-12-21: both builds' screens equal the PC's frame at step 400 (no
  pixel off), the tap in the corner ends them; on the E7 B's build plays at 16.0 steps a second. EKA2L1 sometimes
  holds the flight's thread for seconds to minutes around its fourth frame (not seen on the phone), and it can stand still
  for good (no processor time taken): the window system of WSL, not the player (`architecture.md` "EKA2L1"); run it again.

## Building for Android

The portable libraries, the tools and the tests are built by the NDK's Clang with the presets `android-x64` (the
emulator's processor) and `android-arm64` (the devices'), warnings as errors, the least Android 7.0 (API 24), libc++
linked in; the application has presets of its own ("The application on Android"). What the machine needs: `setup.md`
"Android". From Git Bash on Windows, in the repository:

```
REBORN_GAME_DIR=<the game folder> REBORN_TRACES_DIR=<the references> bash tools/android/check.sh
```

builds both, starts this project's emulator, sends the game's files and the references there and runs `ctest`; each part
alone by `build`, `data` or `test`. `bash tools/android/emulator.sh stop` ends the emulator. By hand:
`tools\msvc.cmd cmake --preset android-x64` with `ANDROID_NDK_HOME` (and `ANDROID_HOME`, for the tests) set. Visual
Studio's environment is there for its CMake and Ninja and for the one program of this PC's own that the tests need.

### The tests in the emulator

`ctest` runs on this PC, as for the desktop, and each test's program on the device. After the build a Windows program,
`device-run`, lies in each Android program's place under its name (and as `<name>.exe`, which `ctest` itself looks for),
and the Android program beside it as `<name>.android` (`tools/android/device-run/`). Whoever runs `.../reborn-headless` runs `device-run`: it sends the Android program and
the files its arguments name over `adb`, runs it there, brings back what it wrote and ends with its exit code (125:
`adb` or the device failed). So neither `tests/CMakeLists.txt` nor the tests' scripts know of Android. To know:

- **The whole build makes the programs runnable**: after `--target reborn-headless` alone the Android program itself lies
  in its place, which Windows cannot run.
- **Do not build while the tests run**: the launchers in use cannot be replaced; the build then ends with an error, and
  the old ones stay until the next one.
- **The PC's paths hold on the device**: every program runs in `/data/local/tmp/reborn/pc`, where `C:/Users/...` is an
  ordinary relative path. The paths compiled into the unit tests stay as they are.
- **`trace-diff` on a trace over 16 MB runs on the PC** (the program of `build/windows-msvc-x64`, Release, when it is
  built): the references of M6g are up to a gigabyte each. The trace compared is still the one the device's program
  wrote, and a trace that large is removed there once it is brought here. Its own tests and the smaller references run on the device.
- **Files go over `adb` compressed with zstd** (`-z zstd`): a trace comes at 150 MB/s, by `adb`'s own choice at 20.
- **The device's storage is 16 GB at most**, as the file behind it on the PC only grows, whatever is deleted inside. The
  game and the references take about 4 GB of it; what a run writes there (this checkout's build folder) is removed before it
  and after it, and when little is free what killed runs of any checkout left too. Storage that stays full ends the run
  with that reason (exit 3), not with failed tests. Until 2027-01-01 every flight's trace up to 64 MB stayed there, 14 GB a run.
- **The emulator's memory is 4 GB** (`REBORN_EMULATOR_MEMORY`), 5.4 GB of this PC; with the 6 GB it had until 2027-01-01 it
  took 7.3 GB. Less is not to be had: asked for 3 GB, the emulator gives an image with Android 17 its 4 GB all the same.
- **A call of `adb` that fails is made again**, three times in all: on a busy PC its server now and then does not answer in
  time, the client takes it for dead, and a test failed for nothing (seen 2027-01-01).
- **Two runs of `ctest` at once** are fine, one per processor too.

Every step that could wait for ever has a limit (`tools/android/limited.py`, which ends whatever the program started and can
watch the emulator's process): one call of `adb` 30 s, the emulator's start 240 s, its whole run a day (an hour when
`tools/check.sh` started it). The `adb` server started for it connects itself to no device on the network.

The emulator's images with Android 15 and 17 translate ARM 64 code too, programs of `adb shell` among them, so
`REBORN_ANDROID_PRESET=android-arm64 bash tools/android/check.sh test` runs the devices' build there, more slowly.

### A package without Gradle

`tools/android/package.py` makes an `.apk` with the SDK's tools alone: `aapt2` (resources and manifest), `javac` and `d8`
(SDL's Java part and the program's own), the libraries put in uncompressed on a 16 KB boundary (`zipalign -P 16`, which
devices with pages of 16 KB need), `apksigner`. Several processors go into one package. The key is a file of the machine
(`--key` or `REBORN_ANDROID_KEY`), or one made for tests in the build folder; never the repository's. SDL's own CMake
functions for packages (`cmake/android/` in its source) do not run on Windows: they look for the tools under their Unix
names and need `zip`; SDL calls them internal, and they take one processor a package.

`tools/android/sdl-test.sh [TEST [ABI]]` builds one of SDL's own tests (`testgles2`), makes its package, starts it in the
emulator and takes two pictures, which must differ: it tells a fault of the tools, of SDL or of a device from one of this
program's. SDL is linked into the test's library, as it is into this program.

## The local check

`tools/check.sh`, from Git Bash in the repository, after a larger whole or when asked for; after a single step only
Windows x64 Release and its `ctest` (`verification.md` "Local checks"; there is no CI). The game folder is `REBORN_GAME_DIR`, else the one `build/windows-msvc-x64` was configured
with; the reference traces `.claude/local/traces/reference/` when its `manifest.txt` exists (in a worktree, the main
checkout's). With both, each part also flies the reference flights (the `sim-*` tests, or `run-flights.sh` on
Symbian, the budget's there too); without them those are skipped. Run from a worktree, the shared build folders (WSL's
`~/reborn-build`, the
VM's `C:\reborn-build`, the Mac's `~/reborn-check`) are configured anew for it.

| Part | What it does |
|---|---|
| `windows-msvc` | the x64 preset's Release then Debug builds and their `ctest` (`-j 4`, the GL tests one at a time; configures first when the build folder is new, with `REBORN_TRACES_DIR` and `REBORN_GAME_DIR` where they exist), the flights in the window among them (with the game: `app-window-*`, the independence tests, M5's gate); then Debug's pictures (`frame-*`) against Release's, the base of every other part's |
| `windows-msvc-x86` | the x86 preset's Release build and its `ctest` (`-j 4`, the unit tests in parts): with the game folder configured, the comparison with the original's routines (a new build folder configured as `windows-msvc`'s) |
| `windows-vs` | the Visual Studio solution: `tools/vs/generate.py` run again must leave `vs/` as committed (else it fails: commit the regenerated files), then the solution built (x64 Debug, one project at a time with 4 compilers: `/MP` alone starts one per thread of the processor, and 4 nodes of them took the memory of everything else) by the newest Visual Studio's MSBuild (`vswhere`); its toolset can warn where CMake's preset build does not |
| `linux-gcc`, `linux-clang` | `tools/check-linux.sh` in WSL: Release, warnings as errors, no app (`REBORN_BUILD_APP=OFF`), `ctest` with `reborn-headless`'s flights and pictures; the game folder and the reference traces passed as `REBORN_GAME_DIR` and `REBORN_TRACES_DIR`; then its `joystick-flight` trace (by `trace-diff`) and its pictures against Windows x64 Release's |
| `linux-app` | `tools/linux/check-app.sh` in WSL ("Building for Linux"): the whole program with GCC in a container, warnings as errors, its tests with a window drawn by the processor, a flight on Wayland; `REBORN_JOBS` compilers (6), `REBORN_TEST_JOBS` for the tests |
| `symbian-b-emulator` | `tools/symbian/check-gcc14-lists.sh` (A's source lists against CMake's), `tests/symbian/build-clang.sh`, then the unit tests in EKA2L1 (its window shows for a moment), then `run-flights.sh emulator clang` |
| `symbian-a-emulator` | `tools/symbian/check-gcc14-lists.sh`, then `tests/symbian/build-gcc14.cmd` natively when the Symbian tools are in `C:\Symbian` (always, no `--vm` needed), else with `--vm` in the VM (its runner open); then the same in EKA2L1 with `gcc14` |
| `android-tests` | `tools/android/part.sh tests`: the libraries and the tests for x86-64 and ARM 64 (Release, warnings as errors), then the x86-64 ones in this project's emulator ("The tests in the emulator") but the labels `survey` and `live`; then its `joystick-flight` trace and its pictures against Windows x64 Release's. Those labels are the other 115 recordings and 30 missions, 745 of the whole suite's 1,035 s of tests: the same portable code as `linux-clang` flies, by the same compiler's family for the same processor; `tools/android/check.sh test` runs them too |
| `android-app` | `tools/android/part.sh app`: the application built for both processors, installed in the emulator, `app.sh check` and `check-touch`, then `pictures.sh` ("The application on Android") |
| `phone-<name>` | with `--phone HOST:PORT NAME` (repeatable): `tests/symbian/run-on-phone.sh`, then `run-flights.sh phone` with both builds; after large steps only |
| `mac-apple-clang` | with `--mac USER@HOST`: `tools/check-mac.sh` over SSH: the repository's files, the reference traces (and the flights' own recordings that `tests/tracks` names) and the game's own files copied to `~/reborn-check/` on the Mac (the game only when it changed), the traces kept there and only what is new or changed sent (of M6g's survey and live missions the first recording of each pair, about 45 GB once, under 2 GB through `xz`; left out with their tests when the Mac's disk would keep under 20 GB free, or with `REBORN_MAC_SURVEY=0`; the tests with a window left out behind a locked screen; what is left out stands under the part's line of the table; `REBORN_MAC_SSH` holds more options for `ssh`, as `-o HostKeyAlias=NAME` for a Mac reached by its address), built with Apple Clang for arm64 (Release, warnings as errors, with the app; SDL3's archive sent from this machine's build when it has one, so nothing is downloaded), `ctest` with the flights and pictures (`setup.md` "A Mac"; the tests that open a window, the label `window`, need somebody signed in at the Mac's screen, `REBORN_MAC_WINDOWS=0` leaves them out; its display is turned on and kept on for them by `caffeinate`: a display asleep has no refreshes and a hidden window's swap waits for one for ever, as the menu's test did for its 300 s on 2026-12-27); then the Mac's manifests and digests brought back (`build/check/mac-frames`) and compared with Windows x64 Release's |

**Android's two parts** run when the machine has Android's tools; without them one line says what is missing and nothing
fails. The first one starts the emulator and the end of `tools/check.sh` stops it, after a failure or Ctrl+C too; one that
ran before is used and left running. With everything built and the game already on the virtual device both take 8 minutes
(**measured** 2027-01-01, `-j 4`: `android-tests` 168 s, 132 of them the tests; `android-app` 307 s, 236 of them the 44 runs
of pictures; 93 and 283 s with the emulator running before); a first build comes on top. Each step in the emulator has a limit of time
and ends at once when the emulator does. They reach the emulator alone, whatever `REBORN_ANDROID_SERIAL` names. What
Windows has not drawn or built (run `windows-msvc` first) is named as left out under the part's line.

`--only windows|vs|linux|symbian|android|vm|phones|mac` runs one group (`windows` includes `vs`), `--only` with a part's name of the table that part alone: parts with build folders of their own can run at the same time, each in a call of its own (Symbian's two emulator parts one after the other, Android's too). Each part writes `build/check/<part>.log`; the script prints
a line per part and ends with 1 when one failed.

`tools/check-linux.sh gcc|clang` also runs alone on a Linux machine. Its Clang is `REBORN_CLANG`, else `clang++` on
the `PATH`, else symbian-platform's (`~/symbian/sdk/bin/clang++`, which also builds for Linux when given the
host's target); the build folder is `~/reborn-build/linux-<compiler>`, off `/mnt/c`, configured anew when another
checkout (the main one, a worktree) configured it; the environment's `REBORN_GAME_DIR` and `REBORN_TRACES_DIR` go to
CMake (empty: the tests that need them are skipped).

## The package

**Windows**: `tools/package.sh`, from Git Bash (since 2026-12-25): what a player on Windows gets. It refuses a tree
with changes that are not committed (`--dirty` packs it all the same), builds `reborn` with `windows-msvc-x64-release`
and writes
`build/package/su27-flanker-reborn-<version>-windows-x64.zip` (the version from the top `CMakeLists.txt`'s `project()`),
one folder of the same name with four files and nothing else (checked: nothing of the game can be in it).
`tools/package.sh arm64` makes `...-windows-arm64.zip` for Windows on ARM the same way; that the program inside is for
the processor in the name is checked. The four files:

- `Su-27 Flanker Reborn.exe`, the build's `reborn.exe` under the player's name ("The program's names"): SDL3 and the C
  and C++ run-time libraries are linked in; `dumpbin /dependents` must name only
  libraries of Windows' own from the script's fixed list (a new one of Windows is added there by hand).
- `README.txt` from `tools/package/README.txt` by `tools/package/readme.sh` (`@VERSION@` the version, the lines
  between `@if <platforms>`, one or more of `windows`, `windows-x64`, `windows-arm64`, `mac`, `linux` and `android`, and `@end` those platforms' alone; plain ASCII, at most 80 columns, checked):
  what the player needs, the start, the menu, the keys, the settings, what is not there yet. Its facts are the
  program's: a change of a key, a setting, the menu (`menu.md`) or the start (`app.md`) changes it too.
- `LICENSE.txt`, the repository's; `THIRD-PARTY.txt`, the licences of what is linked in, taken from SDL3's source of
  the build: SDL's own and those of the code inside it (HIDAPI, yuv2rgb, fdlibm, stb_image).
  One that is not found fails it.

The texts have Windows' line ends. The files are in the zip by name with one time, the exe's link time, so the same
exe and texts give the same bytes (a new link is a new exe). The last lines name the zip, its size and its SHA-256.
The script needs `python`, as `tools/vs/generate.py` does.

**The Mac**: `tools/package-mac.sh USER@HOST`, also from Git Bash here: builds `reborn.app` on the
Mac for Apple silicon and Intel in one file, strips it, signs it ad hoc (Apple silicon starts nothing unsigned; without
Apple's paid account it is not notarised, so the player opens it the first time through the system's settings, as the
readme says), and writes here `build/package/su27-flanker-reborn-<version>-macos.zip`: one folder with
`Su-27 Flanker Reborn.app`, `README.txt`, `LICENSE.txt` and `THIRD-PARTY.txt`, nothing else (checked). On the Mac it
checks the signature, `Info.plist` and its version, both processors, the least system 11.0, that only the system's own
libraries are needed and that no folder of the Mac is named in it. The files' time in the zip is the commit's.

**Linux**: `tools/package-linux.sh`, from Git Bash here: `reborn` built in the container ("Building for Linux";
`tools/linux/build-program.sh`, the folder `~/reborn-build/linux-package`), stripped, and packed here as
`build/package/su27-flanker-reborn-<version>-linux-x64.tar.gz`: one folder with `su27-flanker-reborn`, `icon.png`,
`add-to-menu.sh`, `README.txt`, `LICENSE.txt` and `THIRD-PARTY.txt` (with what SDL holds for Linux alone and GCC's
library), nothing else (checked). The same tree rule (`--dirty`). Checked: only the C library is needed, of glibc 2.35 at
most, SDL has all its parts, `--version`, no folder of this machine named in the program. The files' time is the commit's,
their owner nobody. `add-to-menu.sh` is for the player: it writes `~/.local/share/applications/su27-flanker-reborn.desktop`
with the folder it lies in, so that the program is among the applications with its icon; `--remove` takes it out.

**Android**: `tools/package-android.sh`, from Git Bash here: one `.apk` for devices with a 64-bit ARM processor and Android 7
or later, `build/package/su27-flanker-reborn-<version>-android.apk`, which the player taps on the device, and beside it
`...-android-README.txt` (Windows' line ends) with how to install it and copy the game in; no shop. The same tree rule
(`--dirty`). `README.txt`, `LICENSE.txt` and `THIRD-PARTY.txt` are in the package too (`assets/`), as the `.apk` goes round alone. It
is built by `tools/android/app.sh` ("The application on Android") as a Release one, not open to a debugger and deaf to a
command line. Checked at the end: the version, that processor alone, one signer who is not the tests' key, the library on
a page of 16 KB, nothing in it but what is listed there (so nothing of the game), no folder of this machine named in the
library. `--test-key` signs it by the tests' key (`...-android-test.apk`): the same package to try, never for a player.

### The program's names

Its whole name is **Su-27 Flanker Reborn**; the files a player gets carry it, the build's own stay `reborn` (the tests,
the tools and the command lines of the docs use those), and the packaging script renames them.

| System | The file the player opens | Shown by the system | The package |
|---|---|---|---|
| Windows | `Su-27 Flanker Reborn.exe` | Su-27 Flanker Reborn (`reborn.rc`: Properties, the task manager) | `su27-flanker-reborn-<version>-windows-x64.zip`, `...-windows-arm64.zip` |
| The Mac | `Su-27 Flanker Reborn.app` | the same in the Finder; Flanker Reborn in the menu bar | `su27-flanker-reborn-<version>-macos.zip` (Apple silicon and Intel in one) |
| Linux | `su27-flanker-reborn` | Su-27 Flanker Reborn among the applications (`add-to-menu.sh`) and in the sound's mixer | `su27-flanker-reborn-<version>-linux-x64.tar.gz` |
| Android | the `.apk` | Flanker Reborn under the icon | `su27-flanker-reborn-<version>-android.apk` |
| The iPad, the iPhone | built from the source | Flanker Reborn under the icon | none |

The short name stands where the system has room for a few letters only: under an icon and in the Mac's menu bar
(`CFBundleName`, for which Apple asks for less than 16 characters).

### Not signed

The programs for Windows carry no signature. What a player meets for it, and what the readmes tell them:

- **SmartScreen** ("Windows protected your PC", "More info", "Run anyway") asks about a program that carries the mark of a
  download and that it does not know. It knows an unsigned program by its file alone, so each version begins from nothing. The
  mark is the file's stream `Zone.Identifier`: Explorer gives it to what it unzips from a marked zip, and the zip's
  Properties, "Unblock", before the unzipping takes it away (**verified** 2026-12-31 by the mark itself, not by the window).
- **Smart App Control** (Windows 11, where it is on) blocks a program that is neither signed nor known, marked or not, and has
  no exception for one.

A signature does not end SmartScreen's question at once, the costly EV one neither: it lets what is known of the publisher
pass from version to version. The way chosen for later is SignPath Foundation (free for open source, by application; it asks
for a project with some reputation and an automated build from the repository), as OpenRCT2 has it (`decisions.md`,
2026-12-31).

### The release

A release is made from the command line by GitHub's own tool `gh` (`winget install GitHub.cli`), signed in once by
Marek (`gh auth login`: he confirms a code in the browser; no key or token is kept by this project). Nothing here goes
out without his yes to that very release.

1. The version in `CMakeLists.txt`'s `project()` and in the defines of `vs/*/*.vcxproj`; the readme, the page
   (`website.md`) and `tools/package/README.txt` true to it; a commit "Version <version>: ...".
2. The checks of "Local checks" (`verification.md`), then `tools/package.sh`, `tools/package.sh arm64`,
   `tools/package-linux.sh` and `tools/package-mac.sh USER@HOST` from that very commit, and each package started from its
   archive (Windows on ARM's cannot be here; Linux's in WSL).
3. `main` and the tag `v<version>` pushed; `gh release create v<version> --verify-tag --title "Su-27 Flanker Reborn
   <version>" --notes-file <file>` with the four archives. The notes: what is new for a player, what is needed, how it is
   opened the first time, what is not there yet, only about the platforms the release has a package for, each with the
   processors its package is for (the Mac's: Apple silicon and Intel), that Windows on ARM's was not tried yet and Linux's on no real PC with Linux. For
   Windows also "Unblock" and "More info", "Run anyway" ("Not signed").
4. The archives downloaded again from GitHub and their SHA-256 compared with the ones built here.

### The key of Android's package

Android takes an update only from the key that signed what is installed; who loses the key can never update a player's
installed program again, and who has it can. So it lies outside the repository's folder (`package-android.sh` refuses it
inside), with a copy in a second safe place, and its password is in no file here.

- `REBORN_ANDROID_KEY` names its file; the password is asked for, or taken from `REBORN_ANDROID_KEY_PASSWORD`.
- It is made once, by its owner (`keytool` asks for the password):
  `keytool -genkeypair -keystore <file> -alias flanker -keyalg RSA -keysize 4096 -validity 10000 -dname "CN=Su-27 Flanker Reborn"`.
- **Another key, the game kept**: a device whose program another key signed (the tests' on Marek's tablet) refuses the
  player's package as an update, and to remove the old one would delete the copied game and the settings.
  `tools/android/new-key.sh <the old key> <the player's .apk> <out.apk>` makes a package for that one device: the old key
  vouches there for the new one (`apksigner rotate`, Android's key rotation, from Android 9 on). It goes over the installed one
  as an update; from then on the device knows the new key and takes the player's packages as they are, and none of the
  old key (tried in the emulator with Android 15, 2026-12-29, over a package as the one on the tablet: every file kept; the
  new key without the bridge refused). Never for a player.

## The libraries and their rules

- **A library** is made by `reborn_add_library(<name> DEPENDS <library>... LIBRARIES <other target>... SOURCES
  <file>...)` in its folder's `CMakeLists.txt`: the target `reborn_<name>` (alias `reborn::<name>`), its headers
  included from `src/` (`"core/Types.h"`). A library without sources yet is an interface target with the same
  dependencies; it becomes a static library with its first source. No DLLs.
- **Which library may use which** is one table in `cmake/RebornLibraries.cmake`, the layers of `architecture.md`:
  `core` nothing; `data` `core`; `sim` `core`, `data`; `net`, `scene` and `audio` those and `sim`; `render_gl` `core` and
  `platform`; `render_classic` and `render_modern` `core`, `data`, `sim`, `scene` and `render_gl` (`render_classic` is
  built everywhere, Symbian included, and uses `render_gl` only for its frame presenter, built with the app;
  `render_modern` likewise: its parts without GL everywhere, Symbian included, the parts that draw through
  `render_gl`, as `render_gl`, `render_ui` and `render_touch` themselves, where `REBORN_GL_PARTS` is on: with the app, for
  Symbian's player and with the tests); `render_touch` `core`, `scene` and `render_gl`; `ui` `core`; `menu` and `editor`
  `core`, `data` and `ui`; `render_ui` `core`, `ui` and `render_gl`; `render_map` and `render_model` what
  `render_modern` may use and `render_modern` (both built with the app alone); `platform` nothing of the game. A
  `DEPENDS` outside the table stops the configure.
- **Which builds have a window**: only those with the app (`REBORN_BUILD_APP`: the presets but `windows-msvc-x86`,
  `android-x64` and `android-arm64`, `tools/check-mac.sh`,
  `tools/linux/check-app.sh`). `tools/check-linux.sh` builds without it, by WSL's own compilers, and tests what is portable
  of the renderers (the classic renderer's rasteriser and pipeline, the modern one's parts without GL). A renderer's part goes into the portable sources when it needs no
  GL: its tests then run on every platform, Symbian included ("The tests").
- **Neither renderer uses the other**: what both read of the picture (the objects' models, the map's blocks each keeps
  in its own cache, the scene's slots, the colour words' resolution and shades, a part's commands decoded, the bands
  and the styles) lies in `scene` (`scene.md` "The picture's shared data"); `render_classic` keeps only its x86-exact
  drawing.
- **The includes** are checked by the test `includes` (`cmake/CheckIncludes.cmake`): an include in quotes is written
  from `src/` and belongs to the library itself or to one it may use; a portable library (all but `platform`,
  `editor`, `render_map` and `render_model`; `app` is not checked) includes in angle brackets only the standard headers
  of the allow list. The list there is the one of
  `architecture.md` "The language and the rules of the code"; a new header goes into both, with why.
- **Tests** are not libraries: `tests/` may include anything.
- **The desktop tools** (`tools/<name>/`, each its folder and `CMakeLists.txt`, added by the top `CMakeLists.txt`
  with `REBORN_BUILD_TOOLS`) are programs, not libraries: they use the portable libraries (`trace-diff` and
  `frame-diff` use `data`, `frame-replay` `data` and `render_classic`, `reborn-headless` `sim`, `net` and
  `render_classic`,
  `smooth-measure` `data`, `sim`, `scene` and `render_modern`) and the whole standard library, never `platform` or SDL3,
  so they also build on Linux and
  the Mac without the app. `video-encode` uses no library of this
  project, only the system's Media Foundation, and is built on Windows alone. Not built for Symbian (the headless simulation there is `tools/symbian/headless/`, built
  with the Symbian toolchains: "Building for Symbian"). The check of the includes does not look at them.

## The compiler's settings

Set by `reborn_compile_options` on this project's targets (SDL3 and doctest keep their own), for their C++ sources
only (MASM would take MSVC's C++ options as errors):

- C++20 without extensions, everywhere.
- **No fused multiply-add**: `-ffp-contract=off` with Clang and GCC; MSVC's `/fp:precise` does not contract (2022
  and later). The test `build: a * b + c is two roundings` (`tests/unit/BuildTests.cpp`) fails where it does.
- **No exceptions and no RTTI in the portable libraries** (`/EHs-c- /GR-`, `-fno-exceptions -fno-rtti`); the
  others (`platform`, `app`, the tests) have exceptions. MSVC's default `/EHsc` and `/GR` are taken out of
  `CMAKE_CXX_FLAGS` so that each target sets its own.
- Warnings: `/W4 /permissive-` or `-Wall -Wextra -Wpedantic`; errors with `REBORN_WARNINGS_AS_ERRORS`.
  GCC and Clang (A's build too) always refuse a pointer to a packed member (`-Werror=address-of-packed-member`,
  `architecture.md` "Data").
- MSVC: `/utf-8`, `/Zc:__cplusplus`, `/Zc:preprocessor`; the static run-time library (`/MT`, `/MTd`), so the program
  is one file.
- **x86's programs address 4 GB** (`/LARGEADDRESSAWARE`, MSVC's 32-bit executables): `trace-diff --dump` and `reborn
  --headless` read a trace whole (up to about 1 GB since M6g step 8, `verification.md` "M6g's survey"); the comparison
  and `reborn-headless` a block at a time since 2026-12-30.

## The program's resources on Windows

`src/app/CMakeLists.txt` adds them to `reborn` on Windows only:

- **The icon** (`src/app/windows/reborn.ico`, in `reborn.rc`): the file's in Explorer; the window's too, as SDL takes the
  program's first one ("The icon").
- **The version** (`src/app/windows/reborn.rc`, a `VERSIONINFO`): what Explorer's Properties and the task manager show:
  the product, the version, the copyright by the `LICENSE`'s holder. The numbers come as defines
  (`REBORN_VERSION_MAJOR`, `_MINOR`, `_PATCH`) from `project(... VERSION ...)`, the one place the version is set; the
  same number is `REBORN_VERSION` in the code (`app.md` "The command line", `--version`).
- **The manifest** (`src/app/windows/reborn.manifest`, which the linker merges with its own): no console made for a
  double click (`consoleAllocationPolicy` `detached`, Windows 11 24H2 and later; `platform.md` "The console and the
  log"), paths longer than 260 characters where the system allows them, Windows 10 and 11 named, the common controls
  of version 6 (SDL's message boxes in the system's look). Not in it: the DPI awareness, which SDL sets itself (per
  monitor, version 2) when the video starts; the UTF-8 code page, which the program does not need (its paths go
  through SDL's wide functions) and the graphics driver's libraries in the process might.

## The icon

This project's own drawing, nothing of the game's files in it: a small model of the aircraft made for the icon, painted
like the game's (turquoise, a white nose, grey engines, green tips of the fins; no flag), climbing before a plain sky.
`python tools/icon/generate.py` draws it with a browser without a window (Edge or Chrome) and writes every system's
file; run it by hand after a change of `aircraft.js` or of the page in `generate.py` (`--preview FOLDER` also writes
the single PNGs). The files are committed, a build only takes them:

| System | File | How it gets in |
|---|---|---|
| Windows | `src/app/windows/reborn.ico`, rounded corners | the resource compiler (`reborn.rc`) |
| macOS | `src/app/macos/reborn.icns`, on Apple's grid with its shadow | copied into the bundle's `Resources`, `CFBundleIconFile` |
| Linux | `src/app/linux/icon.png`, Windows' drawing | copied beside the program, which gives it to its window; the menu's entry names it (`add-to-menu.sh`) |
| iPadOS, iOS | `src/app/ios/Assets.xcassets`, a full square without transparency, a second one for the dark look | Xcode's `actool` after the link, `CFBundleIcons` |
| Android | `src/app/android/res`, the sky and the aircraft as two layers, the aircraft's shape for one-coloured icons, whole pictures for Android 7 | `aapt2` (`package.py --res`), `android:icon` |
| Symbian | `tools/symbian/player/icon.svg`, rounded corners | `symbian package` puts it into a MIF beside the program (`symbian.toml` `icon`); compiler B's package only |

Symbian takes a vector drawing, so the generator traces the model's picture: 22 shades, each region a path of one
colour with a thin line of its own round it, over the whole outline, the sky in 32 bands; no gradients and no pictures,
which not every SVG Tiny player draws.

The system cuts the corners of the iPad's: the aircraft keeps so far from them that its nose stays whole. Android's
launcher cuts its two layers by a mask of its own, a circle on many devices: the smallest circle around the aircraft is
the one of 66 dp that no mask cuts, so it is as large there as on the iPad. The sky's colours are set so that what is
seen of the layer goes from the same blue to the same blue.

## The application on the Mac

With `APPLE` the target `reborn` is a bundle, `reborn.app` (the program itself `reborn.app/Contents/MacOS/reborn`, which
the tests run). Its `Info.plist` is `src/app/macos/Info.plist.in`, the version from `project(... VERSION ...)`, the
least system from `CMAKE_OSX_DEPLOYMENT_TARGET` (11.0 in the preset `macos`; to be set before `project()` runs, so by
the preset or on the command line). In it: the names the Finder and the menu show, the identifier, the full resolution of a Retina
display, the system's Game Mode in fullscreen, and what the system says when it asks the player whether the program
may read a folder it guards (the desktop, the documents, the downloads, another disk): the game may lie in one; and what
it says before a network game (`network.md`) may reach the home network, on the iPad and the iPhone too (not tried yet).
And the two kinds of files it opens, `.mis` and `.trk` (`UTImportedTypeDeclarations`, `CFBundleDocumentTypes`; `platform.md` "A file given by the
system"), on the iPad and the iPhone the same: named, not owned (rank `Alternate`), so that another program that has such files stays the first.

On a Mac: `cmake --preset macos`, `cmake --build --preset macos-release`, `ctest --preset macos-release`.

## The application on the iPad and the iPhone

It builds and flies in the iOS simulator, on an iPad Pro (M4) and on an iPhone 15 Plus, the mission chosen from a list, flown by the fingers
(`touch.md`) or a gamepad (`gamepad.md`, not tried on a device yet). The same target `reborn` with
`CMAKE_SYSTEM_NAME` `iOS`: `reborn.app` with `src/app/ios/Info.plist.in`: the iPad and the iPhone, on the long side
alone, the whole screen in its own pixels, the application's documents shown in the Files app (the player's copy of the
game lies there, `app.md` "The start"). For the simulator, on a Mac with Xcode, without the tests and the tools:

```
cmake -S . -B <build> -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_SYSROOT=iphonesimulator \
  -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_OSX_DEPLOYMENT_TARGET=16.0 -DREBORN_BUILD_TESTS=OFF -DREBORN_BUILD_TOOLS=OFF
cmake --build <build>
xcrun simctl install <device> <build>/src/app/reborn.app
xcrun simctl launch --console <device> io.github.marekdovjak.su27-flanker-reborn --game <folder> --mission <file>
```

For a device: `-DCMAKE_OSX_SYSROOT=iphoneos`, then the bundle needs a signature, which the build does not make: a
development profile that names the device and the certificate, for an identifier of its own (`CFBundleIdentifier`
changed to it), copied in as `embedded.mobileprovision`; `codesign` with the profile's entitlements; `xcrun devicectl
device install app`. `devicectl device process launch --console` runs it with arguments and shows its log (the device
unlocked); a file to write is given by its whole path in the application's data. `devicectl device capture screenshot`
pictures the screen (`--capture` cannot read the window back there).

The bundle asks for the long side alone, but iPadOS 27 gives an iPad held upright the whole upright screen: the picture
fills its height, the cockpit's sides cut off, and turns with the iPad.

Without arguments it starts as for a person: the game's folder is copied into `Documents` of the application's data
(`xcrun simctl get_app_container <device> <identifier> data`). The simulator draws by the processor alone (Apple's software renderer): a picture at an iPad's full resolution takes a
second or more, so nothing about speed can be learned there, and the modern ground, built a little at each picture,
is whole only after about a minute.

`xcrun simctl openurl <device> file:///<path>.mis` opens a file with the program as AirDrop or a mail does (`platform.md` "A file
given by the system"), running or not; the first time after the simulator's start takes about a minute.

## The application on Android

`bash tools/android/app.sh build` makes `build/android/app/flanker-reborn.apk` for the emulator and for devices
(`build x86_64` or `build arm64-v8a` for one); `install` puts it into the emulator or on a device, `start` starts it
with a command line, `remove` takes it away with the game's copy, `log` shows its lines in the system's log, `stop` ends it. It needs what `setup.md` "Android" names,
and SDL's source, which it takes from the desktop's build folder.

- **The library**: with `ANDROID` the target `reborn` is a shared library, `libmain.so`, SDL linked into it. Java alone
  calls its entry point (`SDL_main`), so the linker is told to keep it. The presets `android-app-x64` and
  `android-app-arm64` build it without the tests and the tools; those have `android-x64` and `android-arm64`.
- **The window**: `FlankerActivity` over SDL's `SDLActivity`, whose Java source is compiled from SDL's own (the same
  version as the library, which SDL checks at the start). The manifest: the long side alone, OpenGL ES 2.0, the
  network for a network game, a mission or a recording opened with the program or shared to it (`platform.md` "A file given by the
  system"; Android has no name for either kind and calls each file it does not know `application/octet-stream`, so the
  program is offered for those all; no permission is needed), every change of the device taken by the running program, no backup of the app's folder
  (the player's copy of the game would go into it), and at its removal the system asks whether that folder stays.
- **A package for tests and one for a player**: without `REBORN_ANDROID_KEY` it is signed by a key made in the build
  folder and is open to a debugger (`--debuggable`); only such a one takes a command line, as any application may start
  this one: `am start ... --esa arguments "--mission,<file>"`, which `app.sh start --mission <file>` writes (`am` parts the
  arguments at commas, one inside an argument is written `\,`). The version is
  the project's.
- **The check**: `app.sh check <the game folder>` puts the game's files beside the application, flies a mission, sends
  "back" (the flight goes on), puts the program aside and calls it back ten times (paused each time, the same process
  after, the picture moving at the end), goes through the three pictures by the menu's PICTURE and ends the flight there
  (on the virtual tablet alone, whose buttons' places it knows; the sound's gaps and the refreshes are written), and lets
  a run end by itself (no process stays). The pictures come into `build/android/app/check`; about a minute.
- **The pictures' check**: `tools/android/pictures.sh <traces>` draws the reference flights' pictures there and compares
  them with Windows' (`verification.md` "The pictures on Android").
- **The copy's check**: `app.sh check-copy <the game folder>` puts folders of its own into the emulator's Download and
  chooses them by taps in the system's window, found by their texts (English): one without the game, another version, the
  whole game with the device nearly full, a copy given up, the application ended in the middle of a copy (what it left
  gone at the next start, with the game brought by the cable meanwhile too), then the whole copy, its files compared by
  their MD5. It removes the game from the application's folder first, so it is for the emulator. About two and a half minutes.
- **The menu's check**: `app.sh check-menu` flies a mission from the list by a finger, opens the flight's menu by "back"
  and ends the flight there, goes "back" to the missions, opens the keyboard over the search and closes it by "back", goes to the first page, puts the program aside and switches the display off (it
  must rest: under a tenth of a processor), then flies by CONTINUE. On the virtual tablet alone, as the pictures' part
  of `check`, and after it. About a minute with the processor drawing.
- **The fingers' check**: `app.sh check-touch <the game folder>` takes off by scripted fingers on the device's own
  layout and replays the trace headless on Windows: the same (`touch.md` "The tests"). After `check`, which puts the
  game there. About two minutes with the processor drawing.
- **The gamepad's check**: `app.sh check-gamepad <the game folder>` takes off by a script's pad, then flies by two pads
  the system itself has, an Xbox One's and a DualSense, made by `tools/android/pad.py` through Android's `uinput`; each
  taken away and back, each trace the same headless on Windows (`gamepad.md` "The tests"). A flight begun by a command
  line without `--frames` ends in the menu, not with the program. About four minutes with the processor drawing.
- **The received files' check**: `app.sh check-received <the game folder>` puts missions and a recording into the emulator's Download and
  opens and shares them from the system's own window by taps (`platform.md` "A file given by the system"): the program not running, running
  and in a flight; kept, refused, a wrong one, two at once; an intent repeated and a path are nothing. On the virtual tablet
  alone, after `check`. About a minute and a half.
- **The package's check**: `app.sh check-player <the game folder> <the first .apk> <newer .apk>...` installs a player's
  packages as a player does, by taps on the file in the emulator's Download, with the system's question whether that is
  allowed: the first anew (what is there is removed, so it is for the emulator alone and says so), the game copied by the
  system's window, a setting changed and a mission put there; each next package over it as an update: every file of
  the application's folder the same before its start, then the menu without a question for the game. Google's Play Protect,
  which a system with Google's shop has, does not know the package and asks to send it to Google: the check chooses
  "Install without scanning" and never sends it. The emulator translates the ARM library, so it takes some six minutes.
- **Other displays**: `adb shell wm size 2048x1536` and `wm density 320` give the running emulator another display
  (`reset` gives its own back), `cmd overlay enable com.android.internal.display.cutout.emulation.hole` a camera's
  hole at the device's natural top.
- **An update needs the same key**: a package signed by another one (each checkout's `build/android/app/test.keystore` is
  its own, unless it is copied there) is refused; what then keeps the game: "The key of Android's package".

## The third-party code

Pinned in `third_party/CMakeLists.txt` by URL and SHA-256 and listed with its licence in `third_party/README.md`;
FetchContent downloads it into the build folder, never into the repository. A new version changes both files.

- **SDL3**, static (`SDL3::SDL3-static`), its tests, examples and install off; linked by `platform` only.
- **doctest**, its header only (`reborn::doctest`): its own `CMakeLists.txt` is not run (`SOURCE_SUBDIR` names a
  folder it does not have). With `DOCTEST_CONFIG_USE_STD_HEADERS`: its own forward declarations of the streams
  break MSVC's `<string_view>` when a check compares strings.

## The tests

The portable libraries' tests (`tests/unit/core/`, `tests/unit/data/`, `tests/unit/sim/`, `tests/unit/scene/`,
`tests/unit/render/` and
`tests/unit/BuildTests.cpp`, but `X86CpuTests.cpp` and the `*GameTests.cpp`) are written with `tests/unit/Test.h`
(`TEST_CASE`, `CHECK`, `CHECK_FALSE`, `REQUIRE`, `INFO`, `CAPTURE`) and only the portable libraries' headers, so the
same files also run on Symbian. On the desktop the macros are doctest's; with `REBORN_TEST_MINIMAL` they are this
project's small runner (`tests/unit/TestRunner.cpp`: cases registered by static objects, run in their order, the
report as lines; `REQUIRE` ends a case by `return`; `INFO`'s and `CAPTURE`'s context is not kept, their arguments not
evaluated). Any other doctest macro, and any header of the hosted library (`<vector>`, `<cmath>`, ...), in a portable
test fails compiler A's build (its freestanding library). Tests only for the desktop (`X86CpuTests.cpp`, the
`*GameTests.cpp`, `tests/unit/app/`, `tests/unit/editor/`, `tests/unit/player/`, `tests/unit/fsimcode/` and a few more:
what `tests/symbian/CMakeLists.txt` does not list) may use doctest directly. The game tests take the game folder through
a function that gives an empty path without it (`gameDir()`),
never `std::filesystem::path(kGameDir)` of a null pointer (Traps). A new portable test file also goes into
`tests/symbian/CMakeLists.txt` and `tests/symbian/build-gcc14.cmd`. The desktop tests that read the game folder get it as `REBORN_GAME_DIR_STRING`,
set on their source file when `REBORN_GAME_DIR` is given (`tests/CMakeLists.txt`); those that compare with the
references also get the reference traces' folder as
`REBORN_TRACES_DIR_STRING` when `REBORN_TRACES_DIR` is given (a list of its own there).

`ctest` runs `includes` (the rules above) and `unit`: `reborn_unit_tests`, one doctest program for every library
(`tests/unit/`; doctest's own `main`, its options such as `--test-case=<filter>` or `--duration=true` pass
through). With MSVC on x64 the build enables MASM and adds the tests that compare `core`'s x86 layer with the CPU;
on x86 those that compare `core`'s fixed-point math, random generators and pose math, `data`'s pictures, fonts and
time windows, `sim`'s ground and flight model and `render/classic`'s rasteriser and 3D pipeline (`render-classic.md`
"Tests") with the original's routines (`OriginalCall.asm` assembled with
`/safeseh`, which x86 links need; `core.md` "Tests"). **The program runs in parts at the same time**, a
`ctest` each (`tests/CMakeLists.txt`): `unit-tracks-1` to `-4`, every track of the game folder played to its end
(`WorldGameTests.cpp`, a quarter each, dealt out by the files' size); on x86 also `unit-original-ai`, `-ai-combat`, `-fire-control`,
`-pipeline`, `-math` and `-rest`, the cases with the original's routines by source file; `unit`, all the rest. The
original keeps its state at fixed addresses, so one program runs one of its cases at a time only; a program each has
its own. The x86 parts' lists are the build's source lists too: a new file of `tests/unit/fsimcode/` goes into a part
(the shortest one), or it is not built, and `unit-parts` (`tests/tools/UnitParts.cmake`) checks that the parts' cases
add up to all of the program's. Measured 2026-12-22 on the developer's notebook beside other work: on x86 the
original's parts 84 to 124 s each and the tracks' 16 to 37 s (104 s as one case), the whole `ctest -j 4` 201 s before
the tracks were dealt out, `-j 7` 157 s after it, against 628 s of the unit cases alone one after another. By hand the same filters:
`reborn_unit_tests --source-file=*fsimcode?AiOriginalTests.cpp`. `app-help`, `app-wrong-option`, `app-no-game` and the viewer's command line (`app-view-no-game`,
`app-capture-no-view`, `app-capture-no-file`) run the program without a window; with the game folder when
`REBORN_GAME_DIR` names it, `app-game`, `app-view`, `app-view-unknown` and the captures with their checks by
`reborn_capture_check` (`app-capture-cockpit`, `app-capture-pcx` and their `-equal`, ordered by fixtures; `app.md`
"Tests"). The cases of `tools/trace-diff`, also on Linux: `trace-samples` writes the traces into the build folder,
then each `trace-diff-*` runs the program through `tests/tools/ExpectExit.cmake`, which checks its exit code and a line
of its output (`trace.md` "Tests"). The cases of `tools/frame-diff` the same way: `frame-samples` writes the frames,
masks and manifests, each `frame-diff-*` runs the program, and each `frame-replay-sample-*` runs `frame-replay` on
the samples' frames whose pictures are what their primitives draw (`frames.md` "Tests"). The reference flights,
`reference-<flight>` (M2's four, `AIR1`, `SWEEP1`,
`T_FTOFF_CLIMB` and `T_FREEF_TURNS`, and those recorded since), compare each flight's two recordings in
`REBORN_TRACES_DIR` with `trace-diff` and the flight's noise list (`tests/tools/ReferencePair.cmake`, the folder's
`manifest.txt`); without the folder `ctest` reports them as skipped (`SKIP_REGULAR_EXPRESSION`), on every desktop
build. The reference frames, `reference-frames-<flight>` (M4's six, `AIR1`, `T_FTOFF_CLIMB`, `T_FREEF_TURNS` and each
`-outside`, and those recorded since), compare each flight's two runs with `frame-diff --manifest` as the folder's
`frames/manifest.txt` says
(`tests/tools/ReferenceFrames.cmake`; skipped without the folder or its frames; `verification.md` "The reference
frames"); `frame-replay-<flight>` for most of them draws every frame of both runs again with `frame-replay --game`
(`tests/tools/FrameReplay.cmake`; skipped without the game or the frames); `frame-<flight>` for each of
them flies the flight with `reborn-headless --pictures` (every desktop build) and compares its frames within the
ratchet of `tests/frames/<flight>.txt` (`tests/tools/FrameFlight.cmake`; skipped without the game or the frames;
`verification.md` "The reference frames"), each configuration's into `tests/frames/<config>/<flight>/`; with the app
`app-frame-<flight>` the same with `reborn --headless --pictures` (`tests/app-frames/<config>/`), and
`modern-agree-<flight>` draws the same steps with the modern renderer in a hidden window and compares them with
`frame-diff --rgb` within `tests/modern/<flight>.txt` (`tests/tools/ModernAgree.cmake`, `tests/modern-pictures/<config>/`;
skipped without the game, the frames or a window with OpenGL), and `modern-es2-<flight>` draws them in OpenGL ES 2.0
and in desktop GL 3.3 and compares them with `frame-diff --rgb-both` (`tests/tools/ModernEs2.cmake`,
`tests/modern-es2/<config>/`; skipped the same way); `modern-agree-depth24-<flight>` is the first with a depth of 24 bits,
`smooth-<flight>` classic smooth's pictures within `tests/smooth/<flight>.txt` (`tests/tools/SmoothPictures.cmake`). The
simulation's gate, `sim-<flight>` (the flights of `tests/tracks/` and its folders `survey`, `live` and `own`), runs each
flight with
`reborn-headless --trace -` (on every desktop build, the app or not) and compares it, through a pipe and with no file
of the trace (`verification.md` "The simulation's gate"), with its reference up to the step
`tests/tracks/` names (`tests/tools/SimFlight.cmake`; skipped without the game or the references); with the app
`app-sim-<flight>` does the same with `reborn --headless`, and `debriefing-<flight>` compares the flight's debriefing
with the original's (`tests/tools/DebriefingFlight.cmake`, `debriefing.md` "Tests"). `reborn-headless`'s command line: `headless-help`,
`headless-wrong-option`, `headless-no-game`, `headless-mission-no-steps`, `headless-missing`. The flight's command
line of `reborn`: `app-play-no-game`, `app-window-clock`, `app-press-headless`, `app-press-no-flight`,
`app-trace-no-flight`, `app-debriefing-no-flight`, `app-mission-no-steps`, `app-play-seed`, `app-play-clock`, `app-split-range`, `app-pictures-no-steps`,
`app-pictures-no-flight`, `app-view-flight`, `app-gl-wrong`, `app-size-wrong`, `app-size-headless`,
`app-irregular-refreshes-no-clock`, `app-outside-wrong`, `app-mouse-headless`; with the game `app-play` and `app-play-missing`, and the flights in the
window `app-window-keys`, `app-window-press`, `app-window-capture`, `app-window-f12` (`tests/tools/WindowFlight.cmake`,
a few seconds each, one at a time; skipped where no window opens; the other `app-window-*`: `app.md` "Tests"). M5's
gate, the independence
tests `app-window-independence-<way>` (label `independence`: `ctest -L independence`), one flight through every way of
drawing, each way a line of the table in `tests/app/IndependenceTests.cmake` (its arguments, its settings, a note of
what it waits for); a new way of drawing is a new line there (`verification.md` "The independence of the
simulation"). With the app, `gl`, `gl-es2` and
`gl-no-optional` run `reborn_gl_tests` (doctest with its own `programMain`, the platform's entry point calling it) in
a hidden window with desktop GL 3.3, with OpenGL ES 2.0 and without the optional features (`render-gl.md` "Tests");
each skipped by its exit code 77 (`SKIP_RETURN_CODE`) where no window with that context opens, with a timeout.
On Linux `tools/linux/check-app.sh` runs them ("Building for Linux"). Which tests exist and what they prove: `verification.md`.

**How long the tests take and what they load** (**measured** 2026-12-30, x64 Release, `-j 12` of 24 threads):
`ctest -LE window`, 724 tests without a window, about 30 s; it reads the references' 47 GB and writes 2 GB (the flights'
traces in files were 45 GB more). `ctest -L window`, 167 tests, about 500 s whatever `-j` is: they go one at a time
(`RESOURCE_LOCK`). The pictures of both stay in the build folder, 17 GB (`frames/` for `tools/compare-pictures.sh`,
`smooth-pictures/` and `modern-es2/` for `tools/android/pictures.sh`). While working, only the tests of what a change
touches; all of them once before a merge.

## The style

`.clang-format` (clang-format comes with Visual Studio, `VC\Tools\Llvm\x64\bin`): braces on their own lines, four
spaces, 120 columns. Names: types `PascalCase`, functions and variables `camelCase`, constants `kName`, files
`PascalCase.cpp`/`.h`; namespaces `reborn::<library>`.

**Blank lines between the logical blocks**, which clang-format keeps but does not add: `python tools/style/blank_lines.py`
puts them in, over every C++ file of the repository (`third_party/` left out) or the files given; it only ever adds blank
lines. `--check` writes nothing and ends with 1 when one is missing. Run it after clang-format on what was changed. A blank
line stands:

- between declarations and other statements, both ways;
- before and after an `if`, a loop, a `switch` and everything with a block of its own (a lambda, a type, a function);
- before a comment on its own line, and around `#if` ... `#endif`;
- before `return`, `break`, `continue` and `throw`, but not in a block of one short statement and its jump
  (`close(); return false;`), nor before the `break` that ends a `case`;
- between the sections of a `switch` when one of them is long or has a block; `case X: return Y;` lists stay together.

The members of a type without a body stay as they were written. clang-format does not take the `.mm` files (the
configuration has no part for Objective-C); the script does.

## Traps

- **SDL3 with the app on Linux without its development packages**: SDL's configure stops at the first X11 extension that is
  missing (`XCURSOR`); its OpenGL needs the GL headers (`libgl-dev`) and its OpenGL ES Mesa's `libGLESv2` at run time
  (`libgles2`), without them a window has no GL context and the GL tests skip (`platform.md` "Traps"). Build it in the
  container ("Building for Linux").
- `near` and `far` are macros of the Windows headers, which doctest includes: no name of a test is either.
- **Several GL contexts at once crash the graphics driver** of the developer's notebook (Intel Iris Xe, Windows 11):
  a bug check 0x10E (`VIDEO_MEMORY_MANAGEMENT_INTERNAL`) restarted it twice while `ctest -j 8` ran the GL tests
  side by side. The tests that open a GL context (`gl*`, `modern-agree-*`, `modern-es2-*`, `smooth-*`, `app-window-*`,
  `app-game`, `app-view`,
  `app-play*`, `app-capture-*`) run one at a time on each card at any `-j` (`tests/CMakeLists.txt`): with
  `REBORN_TEST_GPUS=2` (the default on Windows where `nvidia-smi` is found: Optimus, an integrated and an NVIDIA card)
  they alternate between the two cards, each with its lock (`gpu-0`, `gpu-1`) and the card chosen by NVIDIA's
  `SHIM_MCCOMPAT` (`0x800000000` the integrated, `0x800000001` the NVIDIA); with `1`, one lock `gpu`. The
  `modern-agree-*` and `smooth-*` tests always run on the integrated card, where their ratchets were measured: the two
  drivers draw
  a few of the modern ground's polygons near the camera apart, so a test the alternation moved to the other card
  could fall below its ratchet without any change of the code (`KVOTCHUR_TURNS-outside`: 95.61 % on average on the
  integrated card, 95.48 % on the NVIDIA, 2026-12-23; measured while the depth's bits still decided some of the
  ground, `verification.md` "The modern picture against classic flat"). A new such test matches those names.
  `tools/check.sh` builds and tests with at most 4 jobs (`linux-app` 6, the Mac its own 8).
- **A locked session stalls the window's flights in real time**: with the screen locked (at night; `LogonUI.exe`
  runs) Windows presents nothing, so a window flight without `--display-clock` (`app-window-press`, `-keys`,
  `-capture`, `-report`) never reaches its pictures and ends at its minute's timeout; `WindowFlight.cmake` then says the
  session is locked. At times Windows still presents some ten pictures a second: the flight then ends well, but a
  script's gesture given by a later picture never comes (`app-window-map`: "Neither the outside view, the map ..."
  after some 110 pictures). Nothing is wrong with the program: run those tests again unlocked (`ctest -C Release -R
  app-window` in the build folder).
- **A large array of structs written with `{}` costs MSVC gigabytes** (measured 2026-12-30, MSVC of VS 2026):
  `std::array<T, N> x{};` as a member, `T` a struct with default member initialisers, is written out element by element
  by the compiler, about 18 KB each: 131,072 of four floats took 2.4 GB, without the `{}` 58 MB. Every file that only
  includes such a class pays: `World.h` alone cost each of about 80 files over 900 MB, `WindowFlight.cpp` took 11 GB and
  27 s beside other builds (now 0.4 GB and 2 s), and a build in Visual Studio took the whole PC. So an array of a few
  hundred structs or more is declared without `{}`: `std::array<T, N> x;`. It holds the same values as long as every
  member of `T`, and of the structs in it, has its own initialiser; a `T` without them (`DrawEntry`, `ClipCorner`,
  `ScreenPoint`, `Rasteriser`'s `Edge`) keeps the `{}`. Arrays of plain numbers cost nothing and keep it too.
- **LNK1235, a corrupt library the linker had just written**, now and then on this machine while other builds run: deleting the library and building again cures it; `tools/check.sh` does that once by itself (`msvc_build`, and the `windows-vs` part).
- **A Debug build's assert dialog**: MSVC's debug C runtime stops a program on a modal "Debug Assertion Failed!"
  dialog (an index out of range of `std::array`, a bad iterator) that waits for a click, so a test or a tool run by a
  script hangs. Every program of this project on Windows gets `cmake/DebugReports.cpp` (`reborn_compile_options`
  adds it to an executable target): in a Debug build it sends the runtime's asserts, errors and warnings to stderr,
  `abort()` writes no message box, and the system's error boxes are off, so the program ends with the assert's text
  on stderr. A new program made with `add_executable` gets it by calling `reborn_compile_options` as the others do.
- **A `std::array` field in a packed record** at an odd place: symbian-platform's Clang refuses it (`-Wunaligned-access`); a plain C array of the same type is accepted.
- **A program built by B with a TRAP does not start on the E7, the X7, the N8 and the E6**: `player.md` "The sound", its trap.
- **A block above about 4 MB on Symbian B** (not in the player, whose `Heap.cpp` replaces the runtime's `new` and
  `delete` by the linker's `--wrap`, nor since 2026-12-29 in the unit program, which takes the same file: before that it
  ended with -4 at the menu's first case with two pages, 2.2 MB each, after 671 of 719 cases): symbian-platform's runtime gives `new` from mimalloc, which in EKA2L1
  ends the thread with `KErrNoMemory` (exit -4, no report) for a block of 6 MB or more, `std::nothrow` too, though
  the thread's heap may grow to 64 MB; a block of 4 MB failed too (`new (std::nothrow)` gave null), and a second
  set of a few such blocks ended the thread. Measured 2026-12-23 in the unit program: at its start only 12 to 15
  blocks of 1 MB could be had at once, by the modern renderer's tests 4 to 7, and a `ModernObjects` (3.7 MB on ARM)
  beside a `ModelMeshes` (1.9 MB) no more. So a test's large objects are blocks of their own (no struct of several
  stores: a `GroundStore` is 4.4 MB), the case's own and gone with it (`HitsTests.cpp`'s `FreshWorld`,
  `DebriefingTests.cpp`'s `FreshFlight`, `ModernObjectsTests.cpp`'s `SharedCase`), and B's program ran the modern
  renderer's object tests first and the menu's and the elements' last, which left that heap in small pieces: the order stays
  (`tests/symbian/CMakeLists.txt`'s order; A's list in `build-gcc14.cmd` keeps its own order, its checker compares the
  sets).
- **A Symbian program's static data over 1 MB**: B's converter (`symbian-native convert-exe`) refuses an ELF whose
  writable segment (`.data` and `.bss`, the `MemSiz` that `readelf -lW` shows) is larger, with "Invalid/duplicate
  bounded RW data segment"; A's `elf2e32` takes it. Every portable test's statics go into the one unit program, so a
  test's large objects (a 640 x 480 target, a `WorldDraw`, a `sim::GameData` of 44 KB) live on the heap, a case's
  own (`WorldDrawTests.cpp`'s `Scene`) or made once by `new` (the tests' games), not in static storage; the stack
  (256 KB in the cases' thread) is too small for most of them as well.
- **A picture's file refused on a phone**: once on the 808 a frame of the run before could not be replaced (the
  system's error not known then). The headless program's Symbian part asks again for up to 5 s while a file is in
  use and logs the system's error of a file it cannot write ("A file not written: the system's error <n>").
- **`REQUIRE` inside a lambda that returns a value** builds with doctest (it throws) but not on Symbian, whose minimal framework's `REQUIRE` is a `return;`: use `CHECK` there.
- **A `float` cast to `int64_t`** needs `__aeabi_f2lz`, which Symbian B's runtime lacks (it has the `double`'s alone, and
  Clang turns a cast by `double` back into it): `tools/symbian/shared/FloatToLong.cpp` gives it to the player and the tests.
- `cmake -P` scripts need their own `cmake_minimum_required`, or `if(... IN_LIST ...)` is not understood.
- MSVC 14.44 (VS 2022) warns C4127 where a test compares a `const` pointer that is `nullptr` (the game tests without
  `REBORN_GAME_DIR`); 14.52 (VS 2026) does not. The fallbacks are plain pointers (`const char* kGameDir = nullptr`).
- MSBuild warns MSB8029 on every project of a checkout under the temporary folder (`%TEMP%`): its outputs there;
  `-p:IgnoreWarnIntDirInTempDetected=true` quiets it for such a throw-away clone.
- `vcvars64.bat` runs `vswhere.exe` by name: `tools/msvc.cmd` puts its folder on the `PATH` first.
- `add_library(STATIC)` without sources is an error in CMake: hence the interface targets.
- GCC 14 (A) warns where the other compilers do not, and only A's build shows it (`--vm`):
  - `-Warray-bounds` on a helper template whose body does not depend on its size: GCC folds the instances of two
    sizes into one and checks the bounds with the other's size. A check of the place against the size in the body
    (the tests' `Bytes<N>`) keeps them apart.
  - `-Wsign-compare` in a `CHECK` of the portable tests: Symbian's own `CHECK` compiles the comparison as written,
    where doctest's takes it apart and hides it; an unsigned 16-bit field plus a number is an `int` (written
    `size_t{field} + 2 == span.size()`).
  - A plain literal first in a call of the x86 layer (`mul(3, x)`): `int32_t` is `long` there, so the literal's
    `int` is not one of the layer's types (written `mul(int32_t{3}, x)`).
  - A test that uses `std::string`, `std::vector` or `std::to_string` takes them through `tests/unit/TestStd.h`: the
    standard library's everywhere, small ones of the project's own where the freestanding library has none (A, B).
    What only a test with the game's files needs (`<cstdio>`) is included under `REBORN_GAME_DIR_STRING`.
  - `std::make_unique` in a portable test: A's freestanding `<memory>` has no `make_unique`; a test owns a large
    object by `new` and `delete` (`AiAircraftTests.cpp`'s `OwnedAircraft`), or by `tests/unit/Test.h`'s
    `test::Owned<T>` (since M6f step 8: `SmoothPictureTests.cpp`, `ConvexTilesTests.cpp`). Windows, Linux and B
    build `<memory>` there and do not show it.
  - `-Wunused-value` on `T value;` of an aggregate with default member initialisers of `std::string_view`: written
    `T value{};` (the tests' `SampleFlight`).
- Clang (Linux, the Mac) refuses deleting a class with virtual functions and no virtual destructor
  (`-Wdelete-non-abstract-non-virtual-dtor`), as `std::unique_ptr` does: an interface with a protected destructor
  (`sim`'s `MapFiles`) is implemented by `final` classes. MSVC and GCC let it pass.
- The portable libraries are built without RTTI, so `reborn_unit_tests` is too (`/GR-`, `-fno-rtti`): a test class
  derived from a class of theirs with an out-of-line virtual function (`sim`'s `SimObject`) asks for the base's type
  information, which GCC and Clang emit only with the base's own code; MSVC links it anyway.
- **GCC's `-Wnonnull` in a game test without `REBORN_GAME_DIR`**: `std::filesystem::path(kGameDir)` with `kGameDir`
  a null pointer the optimiser can see is an error with warnings as errors (Linux, a build without the game folder);
  the game tests go through `gameDir()`, which gives an empty path without the folder.
- **A function only the app's parts use** (an unused helper of a file in a library's portable sources): GCC and Clang
  refuse it (`-Wunused-function`, Linux, the Mac, Symbian) where MSVC says nothing; a file built everywhere keeps only
  what it calls.
- The first run of a newly built test program can take seconds longer than the tests themselves (the virus scanner
  reads the new file); `--duration=true` gives the tests' own times.
