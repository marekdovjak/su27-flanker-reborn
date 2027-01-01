# Architecture

## Overview

How the program is built: its layers and libraries, the line between the simulation and the picture, time, the
renderers and OpenGL, the platforms and their toolchains, the rules of the code, how the game's data are read.
Status: built, but for what is marked **planned**. What it must do: `brief.md`; what waits for Marek: `decisions.md`.

## Scope

Owns: the layers, the libraries and their dependencies, the boundary between simulation and picture, the time model,
the renderer and GL strategy, the platforms and toolchains, the language's rules, data loading, the folders. Does not
own: the brief (`brief.md`), the checks (`verification.md`), the facts about the original (this project's docs per
format and system, as they come), the order of the work (`.claude/plans/roadmap-plan.md`).

## Key Files

- `tools/symbian/` — the M0 hello world (`hello/`), its build in the Symbian VM (`build-hello.cmd`), the VM's
  setup and command runner (`vm/`), the M0 probe with the builds of compilers A and B (`probe/`), the M0 window
  test with EGL and OpenGL ES 2.0 (`gles/`), the M0 budget program (`budget/`), the M0 debugging test (`crash/`), the console client and debugger for the
  phone's debug agent CODA (`coda/`), the emulator runner (`emu/`) and the marker of debuggable images (`e32_debuggable.py`): "Building for Symbian".

The CMake files, the presets and the rules between the libraries as the build enforces them: `build.md`. Each
library's own doc: `CLAUDE.md` "Areas".

## The layers

```
app          command line, modes, main loop, F12, settings
 ├ editor    the mission editor (its core)                         every device but a phone
 ├ menu      the start menu, the missions, the settings' pages
 ├ ui        the program's own buttons, lists and fields
 ├ render    classic (flat, smooth) │ modern │ gl (a thin layer)
 ├ scene     views and cameras, the frame snapshot, the 2D overlay list
 ├ audio     the original's mixer, the modern one
 ├ net       the network game: packets, the session, the objects' states
 ├ sim       world, objects, flight model, AI, weapons, avionics, mission, tracks
 ├ data      game folder, libraries, file structs and their converters
 └ core      types, x86 integer arithmetic, fixed-point and pose math, random numbers
platform     window, GL context, input, time, files, sound output          (sdl)
```

A library depends only on those below it. `platform` knows nothing of the game; `app` ties everything together.

## The libraries

| Library | What | Depends on |
|---|---|---|
| `core` | fixed-width types; the x86 integer layer; the fixed-point math (sine, atan2, square root, products with shifts) with the original's results; the original's pose math (axes, poses, the fine form); the original's random number generators; copying bytes | - |
| `data` | the game folder and its check; the `*.LBB` libraries; `FSIM.LBB` as a data source; the file structs and their converters: palettes, pictures, fonts, models, the map, missions, tracks, HUD layouts, `su27.ini`, `joywin.ini`; writing what the original writes; this project's state trace (`trace.md`) | `core` |
| `sim` | the world and the object list, the player's flight model, the other objects' movement, AI, weapons, damage, avionics (fire control, radar, EOS), the mission's events, tracks recorded and played, the time of 1/16 s and 1/128 s steps. Deterministic, no platform, no drawing | `core`, `data` |
| `scene` | the views F1..F11 and their cameras, the frame snapshot, the 2D overlay list (HUD, cockpit instruments, texts, the map's symbols), the picture's data both renderers read (the objects' models, the map's blocks, the scene's slots, colours, parts' commands, bands, styles) | `sim` |
| `audio` | the original's sound effects and mixer, the modern mixer of the same sounds; samples out to the platform through an output the app gives (`audio.md`) | `sim` |
| `net` | the network game: the packets' delivery, the session, the objects' states; the datagrams through an interface the app gives (`network.md`) | `core`, `data`, `sim` |
| `render/classic` | the original's 3D pipeline and its two drivers: the software rasteriser (8-bit) and the smooth one | `scene`, `render/gl` (smooth only) |
| `render/modern` | 3D at full resolution, z-buffer, antialiasing, interpolation | `scene`, `render/gl` |
| `render/touch` | the touch controls' shapes drawn over any renderer's picture (`touch.md`) | `scene`, `render/gl` |
| `render/ui` | the shapes and letters of `ui` drawn (`ui.md`) | `ui`, `render/gl` |
| `render/map` | the whole map's ground and its objects from above, for the editor (`render-map.md`) | `scene`, `render/gl`, `render/modern` (the objects' shapes) |
| `render/model` | one object's model to look at, for the encyclopedia (`encyclopedia.md`) | `scene`, `render/gl`, `render/modern` (its models) |
| `render/gl` | a thin OpenGL / OpenGL ES layer: loader, shaders, textures, the platforms' differences | `core`, `platform` |
| `platform` | window, GL context, input events, time, files and paths, sound output, the app's life cycle on phones. Backends: `sdl` (SDL3: Windows, macOS, Linux, iOS, Android), `none` (the builds without the app; Symbian's player has its own system code, "The game on Symbian") | - |
| `ui` | the menu's and the editor's own elements (`ui.md`): buttons, lists, fields for the mouse, fingers, keys and a gamepad, their letters; they give shapes and know no GL | `core` |
| `menu` | the start menu (`menu.md`): its pages, the settings' and the encyclopedia's among them, the list of missions and recordings; portable, without a window, knows no editor | `core`, `data`, `ui` |
| `editor` | the mission editor (`mission-editor.md`): the document, its history and commands, the checks, the map's camera, the page; no window, no GL, no simulation (the ground's heights are given to it) | `core`, `data`, `ui` |
| `app` | the executable | all |

## The simulation and the picture

The simulation never draws. After each step it holds its state, and the picture is made from it:

- **The frame snapshot** (`scene`, `scene.md`): the camera of the current view, each drawn object's pose (the
  drawn poses of the latest step, predicted below `FM15` as the original), the time of day, the sun, the palette, the
  trails, the smoke plumes and the effects. The modern renderer places everything at the picture's moment; the classic
  one takes the latest step, as the original.
- **The 2D overlay list** (`scene`): the HUD, the cockpit's instruments, texts, the map's symbols as 2D primitives
  (lines, polygons, glyphs, pictures, palette colours) in the original's 640x480 coordinates with sub-pixel precision.
  The classic modes rasterise it into the 8-bit frame exactly as the original; the modern one draws it at the window's
  resolution with antialiasing.
- **The 3D world**: the two paths part at the camera. Classic is the original's pipeline (16-bit camera space, the
  choice of detail, clipping, projection, the draw list sorted far to near, then the driver). Modern draws the same
  models and terrain in 3D with a z-buffer. Both read the same loaded data.

F12 takes effect at the next picture and changes nothing in the simulation. The original's simulation does read a few
values its picture writes (**read** 2026-12-19, M3 step 10): the sun's direction (infrared missiles), the look angles
and the padlock's target (the fire control), the radar screen's ground point, the end code cleared each frame, objects
a view keeps (`sim.md` "What the simulation reads from the picture"). Those parts of the picture belong to the
simulation's frame, not to a renderer ("Time"): the time of day and the drawn poses are `sim`'s (`sim.md` "The time
of day", "The drawn poses"), the views and their look angles `scene`'s, told of each simulation frame's picture by
the frames' loop (`sim::PictureListener`, `scene.md` "A picture"; built M4 step 5).

## Time

- **The simulation** as the original: the real time gives the steps due, each 1/16 s step with its 128 Hz
  flight-model steps, catching up after a slow picture, pause and accelerated time as the original (**verified**:
  the same flight at 32, 60 and 120 pictures a second gives the same clock, speed and height).
- **The two modes of time**: the file's version picks how motion is integrated; tracks older than `FM15` (the demos)
  move once per 1/16 s, live flight (`FM15`) eight times. In `FM15` the clock decides how many of the 8 128 Hz
  steps between two objects' steps run before the second (the split): the same at every run while no picture is late (**verified** 2026-12-17;
  `verification.md` "The original's two modes of time").
- **The clock is an input** (built, M3 step 10: `sim`'s `World::runFrame` and `FrameClock`, `sim.md` "The time
  loop"): the simulation never reads the time itself. The app gives it each frame's advance in ms (paced from the wall
  clock as the original paces its pictures: the levels, a late picture's lateness, the speed, the pause; built in the
  window's flight, M4 step 10, `app.md` "A flight in the window"), so a recorded sequence of advances replays the same
  state, headless or drawn by any renderer (**verified** 2026-12-19: the original's live flights flown by its own
  clock replay whole from each step's time). Our live flights force the split (0), so they replay from their keys
  alone: the window's keys are kept in the trace (`sim.md` "A flight in a window").
- **The simulation's frames are the original's pictures**: the values the original's simulation reads from its
  picture (the sun every 9th picture, the look angles, the end code cleared) are made once per simulation frame, at the
  original's pacing (at most 32 a second), whatever the display draws; a renderer drawing at 60..240 Hz draws between
  them and writes nothing the simulation reads. So the frames' advances are the whole clock input, and a faster
  display changes no flight.
- **The pictures**: at most 60 a second by default, else as often as the display allows (vsync, 60..240 Hz; `app.md`
  "The pictures' pace", "A flight in the window"): the window's loop parts the simulation's frames (paced as the original, at most 32 a second) from the
  display's refreshes; each refresh draws the mode shown (modern by default, F12 cycles it with classic flat and
  classic smooth at the next refresh) from the latest frame snapshot and the loop's time since the latest frame was
  due. Classic flat shows each frame's picture at every refresh until the next frame and draws its 8-bit picture only
  while it is shown, classic smooth likewise its picture through the GL layer (`render-classic.md` "Classic smooth:
  the picture drawn"); the
  scene, the time of day and the views run at every simulation frame whatever is shown. The modern renderer draws
  between the frames by the smooth motion's way. The loop's clock is
  the wall clock, or with `--display-clock <hz>` a refresh of that rate per picture without waiting (the tests: a
  window flight at 60, 144 or 240 Hz, fast and the same each time).
- **Smooth motion** (built, M5 step 7, `render-modern.md` "Smooth motion"; measured, M5 step 8, `performance.md`; prediction by default, Marek 2026-12-20, `decisions.md`). Our live flights force the split to 0
  (`decisions.md` 2026-12-19): all eight 128 Hz steps run with each 1/16 s step, so the whole state, the player's
  included, moves once a step (62.5 ms), and a step's state is known only at the first frame after its moment (frames
  at most 32 a second). The window moves its frames onto the steps' moments (each frame's due moment shifted to the
  nearest step's first ms when within half a period: as many frames as the original's pacing, `sim.md` "The time
  loop"; `--frame-pacing original` leaves them), so a step's state is known at its moment. The window hands each
  frame's snapshot to the modern renderer, which keeps the latest steps' and draws each refresh at its own moment (the
  frame's time and the loop's clock since the frame was due), every object and the camera alike (the camera composed
  from its subject's pose), by one of three ways: **off**, the latest frame as it is (the classic modes' picture; 30
  ms behind on average); **interpolation**, between the kept steps a step and the steps' lateness behind (63 ms with
  the frames on the steps, 94 ms by the original's pacing; never ahead of the simulation, every object at the same
  moment; the player's 128 Hz poses lie on its curve within 2 cm); **prediction**, ahead of the latest step by its
  speed and its turn of the last two steps (the original itself predicts drawn positions so while playing an older
  track), at most a step and the lateness, and eased into the next step over a step's time when it comes: no delay,
  but a correction where the motion changed (at most 0.1 m and 0.7 degrees, 9 pixels at 720 lines, as a roll begins
  or ends). A key shows after a step at these rates whatever the way (about 78 ms). The step's length is always the
  snapshots' (the simulation's rates are parameters, `decisions.md` 2026-12-19): the world at 128 Hz with a frame at
  each step (modelled, `performance.md`) brings every way within a few ms (4 to 9 ms behind, a key in
  12 to 17 ms), but it is not built (`sim.md` "The rates"). Mixing the ways (the player interpolated, the others
  predicted) would shift the others against the player by up to a step (19 m at 300 m/s): bad for formation flying
  and the gunsight. Nothing of it reaches the simulation: the same trace with each way and each pacing
  (`verification.md` "The independence of the simulation").
- **Precision**: the modern renderer takes positions as the simulation's integers and makes them relative to the
  camera before going to `float`; orientations are interpolated as quaternions. The simulation's precision stays the
  original's; only the picture becomes finer.

## The renderer and OpenGL

- **One thin GL layer** on the feature set of OpenGL ES 2.0, shaders in GLSL ES 1.00 with a version header per
  platform. Windows and Linux: desktop GL 3.3 core. macOS: the same, GL 4.1 core as Apple gives it. iOS/iPadOS: Apple's
  OpenGL ES. **Planned** for the day Apple drops them: ANGLE over Metal. Android: GLES 2.0, the driver's 3 where it has one.
  Symbian: GLES 2.0 through EGL. Anything above ES 2.0
  (MSAA, anisotropic filtering) is optional. The modern mode draws the terrain farther than the original
  (`decisions.md` 2026-12-20), where the platform's power allows.
- **Classic flat needs no 3D API**: the 8-bit frame goes through the palette into a texture (or a plain blit). So it
  is also the fallback wherever GL fails. `render/classic`'s frame presenter draws an 8-bit
  picture through its palette in a shader (the data viewer, `render-classic.md` "The frame presenter"), and its
  software rasteriser draws as the original's software driver, portable and without GL (`render-classic.md`).
- **Classic smooth**: the original's OpenGL 1.1 driver draws the same 2D polygons with shading (a colour at each corner
  where the scene asks for it: the sky's bands, the terrain's meshes, the models' lit faces), blending and a stipple
  in place of the patterns, the outside views only (the cockpit view is the software driver's even then;
  `render-classic.md` "Classic smooth: the original's OpenGL driver"); here they go through the GL layer into a
  640x480 texture, then scaled into the window like classic flat (M6f).
- The shim's renderer (MIT, Marek's own code) already draws the original's picture at high resolution, widescreen and
  4x finer: its ideas and code can be reused in the modern and the smooth paths.

## Platforms

| Platform | Window, input, sound | GL | Notes |
|---|---|---|---|
| Windows 11 x64 (ARM64) | SDL3 | GL 3.3 core | first; MSVC |
| macOS, universal | SDL3 | GL 4.1 core, later ANGLE/Metal (**planned**) | built remotely on a Mac over SSH; signing and notarisation to give it to others |
| Linux x64 | SDL3 (X11, Wayland; PipeWire, PulseAudio, ALSA) | GL 3.3 core | GCC in a container (`build.md` "Building for Linux"); tried in containers and in WSL, on no PC with Linux |
| iPadOS, iOS | SDL3 | Apple's OpenGL ES, later ANGLE/Metal (**planned**) | touch and gamepad; the data through the Files app; built on the Mac |
| Android 7 and later | SDL3 | GLES 2.0, the driver's 3 where it has one | touch and gamepad; flies in the emulator and on a tablet; the data copied from a folder shown in the system's window, or put there by the cable (`platform.md` "The dialogs") |
| Symbian Anna/Belle | native: a CONE window, EGL, key events, the audio output stream | GLES 2.0 | 640x360 (16:9); ARM11 at 680 MHz..1.3 GHz; 256..512 MB; the E7 first (keyboard), then the touch phones |

### Building for the Mac and the Apple devices

The agents run on a Windows PC; a Mac on the network builds: the working tree streamed over SSH (`git ls-files`
through `tar`) into a build folder on the Mac, CMake with the Xcode or Ninja generator there, the results and the logs
back (`tools/check-mac.sh`, `tools/package-mac.sh`; `build.md`). The Mac's address and user live outside the repository.

### Building for Symbian (decided by M0, `.claude/plans/roadmap-plan.md`)

The compiler that builds the shared core for Symbian decides its language standard, its standard library allow list
and the build. Hence M0, before the core has code. **Decided** 2026-12-18 (`decisions.md`): B, symbian-platform,
builds the game; A, GCC 14.2 with the Belle SDK, is the second build that keeps the core free of one compiler; C++20.

- **The official toolchain** (Windows, the Nokia SDKs): the Nokia Symbian Belle SDK 1.0 (and the Symbian^3 and
  S60 5th Edition SDKs); the compilers GCCE (CodeSourcery's GCC 4.4.1) and RVCT; Carbide.c++; App TRK for debugging
  on the phone over USB. The Belle SDK has `libGLESv2`, `libEGL`, Open C (`libc`) and Open C++ (`libstdcpp`,
  STLport). A hello world built and debugged this way is the known-good starting point.
- **Its compilers stop at C++03**: GCC 4.4 has only a part of C++0x (no lambdas, `constexpr`, range-for or `nullptr`),
  RVCT none. With them the shared core would be written at about C++03 on every platform.
- **The community's GCC 14.2** for `arm-none-symbianelf` (GCCE4Symbian; built in Docker by other projects) takes the
  same SDK's headers and libraries and gives C++20. It runs on these phones (below); the SDK needs two patched headers,
  and its C++ library is freestanding.
- **symbian-platform** (Apache-2.0), a second community toolchain: Clang and LLD, C++20 with libc++, CMake and Ninja,
  ARMv5T/ARMv6, its own Symbian headers and import libraries, its own E32 conversion and SIS packaging; hosts Linux or
  macOS; no thrown C++ exceptions (the core uses none). It runs on these phones too (below).
- **Where it runs**: on Linux (Docker or WSL), as the Windows build, or on the Windows machine with the official
  SDK. The SDK (headers, libraries, tools) is Nokia's and stays on the developer's machine: never in the repository,
  never in a published image.
- **The SDK's emulator** (WINSCW, CodeWarrior's x86 compiler) can run only C++03-level code. EKA2L1, an emulator of
  Symbian that runs the real ARM build, is the other way to run without a phone (its support of Belle-era apps is
  partial).
- **The phones**: E7 (keyboard), N8, 808 PureView, X7, 701, all Anna/Belle, 640x360, and E6 (keyboard), 640x480.

#### The official toolchain in its VM (M0 step 1)

**Verified** 2026-12-17 on the E7 (Belle): built, signed, installed, run and debugged.

- **Where**: a VirtualBox VM with Windows 7 (x64) that has the Nokia Symbian Belle SDK 1.0 (the default device of
  `devices`), the Symbian^3 and S60 5th Edition SDKs, Perl in `C:\Perl`, Carbide.c++ 2.7 and 3.x, Nokia PC Suite and
  the App TRK packages (`s60_tb_9_2_app_trk_3_2_8.sisx` for Symbian^3/Anna/Belle). The SDK is installed under
  `C:\Nokia\devices\Nokia_Symbian_Belle_SDK_v1.0`. The VM and the SDK stay on the developer's machine.
- **Setting it up on a PC**: `tools/symbian/vm/setup-vm.ps1 -Vbox <the VM's .vbox> [-DevTools <folder>]` (the VM
  shut down): registers the VM (dropping the `<inaccessible>` registration a moved folder leaves; a registration of
  the same machine from another file stops it), 16 GB and 6 CPUs, shares this
  repository as `R:` and the folder of the Symbian dev tools as `T:` (read only). Then start the VM and once in it:
  Win+R, `R:\tools\symbian\vm\runner.cmd`; leave its window open. Once, through the runner:
  `tools/symbian/vm/install-autostart.cmd` puts a starter into the VM user's Startup folder, so the runner opens by
  itself after every restart of the VM (it waits up to two minutes for `R:`).
- **Commands from the host**: `tools/symbian/vm/send.sh <name> [timeout] < commands` drops a `.cmd` into
  `build/vm/in` under a name of its own (`<name>-<time>-<pid>`); the runner runs it in the VM and writes
  `build/vm/out/<that name>.log` and `.done` (the exit code; any code outside 0..255 comes back as 1). No password is needed
  (`VBoxManage guestcontrol` would need the VM user's). A command must not wait for input: the runner's window is its
  console, and a prompt stops the runner until someone answers it in the VM.
- **The build**: the SDK has no `abld`; it builds with **Raptor** (`sbs` 2.15.1) and the configuration
  `armv5_urel_gcce4_4_1`, the compiler **GCCE 4.4.1** (Sourcery G++ Lite 4.4-172, `C:\Program Files
  (x86)\CodeSourcery`; an older GCC 3.4.3 in `CSL Arm Toolchain` is also on the `PATH`). `tools/symbian/build-hello.cmd`
  copies the project to `C:\reborn-build` (the SDK's tools want the sources on the SDK's drive; Carbide's `.project`, `.cproject` and `.settings` there are
  kept, so the same folder can be imported into Carbide with the SBSv2 builder), builds, packs with
  `makesis -d<SDK>\` and signs with `signsis`; the result is `build/symbian/reborn_hello.sisx`.
- **The VM and the web**: its network works (bridged, DHCP). Its Windows 7 SP1 spoke only TLS 1.0 until it got
  KB3004394 (root certificate updates), KB3140245 (TLS 1.1 and 1.2 for WinHTTP) and the registry values that turn
  TLS 1.1 and 1.2 on for Schannel's clients, WinHTTP (`DefaultSecureProtocols`) and Internet Explorer
  (`SecureProtocols`): since then WinHTTP and IE reach GitHub and microsoft.com (**verified** 2026-12-18).
  PowerShell 2.0 on .NET 2.0 still speaks TLS 1.0 only. Nothing of the build needs the web: whatever the VM needs
  is downloaded on the host and reaches it through `R:` or `T:`. Snapshots of the VM: none unless Marek asks (a
  live one of its 16 GB froze it).
- **Traps met**: Raptor writes the GCCE build to `epoc32\release\armv5\urel` (not `gcce`); `makekeys` asks
  interactively for a password when none is given (answered "n" by the script: the self-signed key of this machine,
  `C:\reborn-keys` in the VM, has none and is never in the repository); the SDK's headers give warnings with GCCE 4.4
  (`offsetof` on non-POD, strict aliasing) and the linker warns that `usrt3_1.lib` uses variable-size enums.
- **On the phone**: the self-signed `.sisx` installs after the phone's warning about an untrusted supplier (no
  capabilities, a UID of the test range); installed through Nokia PC Suite in the VM or copied to the phone and opened
  in its file manager. While the VM runs, VirtualBox's USB filters take the E7 (and the 808, N8) from the host. The
  file manager's "Phone memory" is `C:\Data`.
- **Debugging**: Belle's on-phone agent is **CODA** (Carbide.c++ 3.2's successor of App TRK),
  `public_coda_installer_1-0-6_build1_signed.sis`, signed by Nokia; App TRK 3.2.8 for Symbian^3 is the fallback. In
  Carbide 3.2: File, Import, Symbian OS Bld.inf file, `C:\reborn-build\hello\group\bld.inf`, the **SBSv2** builder
  (the SDK has no `abld`, SBSv1 fails), the configuration Phone Debug (GCCE) (Emulator Debug (WINSCW) as well if
  wanted); a debug configuration with the CODA connection over USB; breakpoints and stepping work. Marek prefers
  working without the debugger: the log first, a debugger the agents can drive from the console looked at in M0 step 6.
- **The hello world** (`tools/symbian/hello/`): an EXE with no UI of its own and no capabilities, UID `0xE5270001`
  (the range for unsigned test programs), registered in the menu, built for ARMV5/GCCE and, in Carbide, for the emulator (WINSCW); it writes `C:\data\reborn-hello.txt`, prints to
  `RDebug` and shows a note with the sum of squares 1..1000 (333,833,500). The SIS declares the Symbian^3 platform
  (`0x20022E6D`), which Anna and Belle accept.

#### The community toolchains and the probe (M0 step 2)

**Verified** 2026-12-17: both build the probe; what it found on the phones: "Running on the phone without hands: CODA".

- **The probe** (`tools/symbian/probe/`): `core/` the portable checks (allow-list headers only, results as
  `name=value` lines, floating-point values as bits), `symbian/` runs them, the faulting divisions each in an `RThread`
  of its own, a 1/16 s timer over 5 s, and writes `C:\Data\reborn-probe-<gcc14|clang>.txt` and the same into `E:\Data` (the mass memory, readable
  over USB), its note naming both results; no leaves, so no C++
  exceptions; `host/` the same checks with MSVC x64 as the reference (`build/probe/host/msvc-x64.txt`); `headers/` one
  program per standard header (`headers.txt`), the tables in `build/probe/<gcc14|clang>-headers.txt`.
  `compare.py <reference> <reports...>` sets the phones' reports against the reference, line by line, in groups:
  what must match (integers, the bits of `+ - * /` and `sqrt`, statics, packed records, C++20; exit 1 when one
  differs), the C library's functions (the core will have its own), the faulting divisions, the timer, and what
  differs by design (the compiler, the pointer size, `long double`).
- **A, GCCE4Symbian GCC 14.2** (SourceForge `gcc-14.2.0_win32.zip`, Windows only; copied once to `C:\gcc-14.2.0` in
  the VM; the unit tests' build runs on Windows 11 without the VM too, `setup.md`) with the Belle SDK: `tools/symbian/probe/build-gcc14.cmd`. It does not plug into Raptor: the script runs the
  commands Raptor runs for GCCE 4.4.1 (`g++ -mthumb -march=armv5t -mfloat-abi=soft`, the link with `eexe.lib`,
  `usrt3_1.lib` and the `.dso`s, `elf2e32`, `cpp` and `rcomp` for the registration). Its C++ library is
  **freestanding** (47 headers; its `int32_t` is `long`, not `int`, `core.md`): no `<cstring>`, `<cmath>`, `<cstdio>`, `<cstdlib>`, `<vector>`, `<string>`,
  `<memory>`, `<functional>`, `<chrono>`, threads; `<atomic>` compiles but does not link. The SDK's Open C headers
  cannot fill the gap: they shadow GCC's `stddef.h`/`stdint.h`, need the SDK's `gcce.h`, whose `std::nothrow_t`
  clashes with libstdc++'s `<new>`; the core then declares the few C functions itself and links Open C's
  `libm.dso`/`libc.dso`. Its replacement `e32cmn.h`/`gcce.h` do not compile as shipped:
  `fix-gcce4symbian-headers.ps1` fixes a copy (the SDK is never written): the platform check (`||` for `&&`),
  `__SYMBIAN3_ONWARD__`/`__SYMBIAN2_ONWARD__` defined empty but tested with `#if`, an empty sized `operator delete`
  (twice) against `gcce.h`'s, `__sync_synchronize` defined without `inline`.
- **B, symbian-platform 0.3.0** (Apache-2.0) in WSL Ubuntu 24.04: the Python CLI in `~/symbian/venv`
  (`pip install symbian-platform`), the native SDK `symbian-sdk-0.3.0-linux-x86_64.tar.gz` (326 MB, GitHub release)
  in `~/symbian/sdk` with its own **Clang/LLD 23.1.2**, CMake and Ninja (a source build would need Clang 23 on the
  host). `tools/symbian/probe/build-clang.sh`: CMake with the SDK's own `cmake/symbian-arm.cmake`, `SYMBIAN_TARGET_ARCH=armv5t`,
  the targets `<name>` and `<name>_e32`, `symbian package` with `symbian.toml` (it makes the menu registration), then
  `symbian signing sign` with the identity `reborn-dev` (`~/.symbian/signing`). Its work folder
  (`~/reborn-build/probe-clang`, or `PROBE_WORK`) is emptied only when it carries the script's mark
  `.reborn-probe-work`; `headers.txt` stays LF in git (`.gitattributes`), as CMake and bash read it in WSL. Programs start at `main()`; the
  classic API is there (`Symbian::EUser`, `proxies/efsrv/efsrv.dso`). libc++ is nearly whole: every header of the list
  compiles and links except `<algorithm>`'s `std::sort` (its compiled `__sort` instantiation is missing).
  Traps: `symbian_add_executable` takes every source of the folder (the probe's `CMakeLists.txt` keeps each program's
  own); thread-safe local statics need `Symbian::CxxAbi`; it compiles `-O3 -fno-exceptions -fno-rtti -mthumb`.
- **Sizes**: the probe's package is 7 KB with A, 133 KB with B (its runtime, mimalloc and libc++ parts linked in).

#### Running on the phone without hands: CODA (M0 step 3)

**Verified** 2026-12-17 on the E7 (Belle Refresh) and the 808 (Belle FP1).

- **CODA**, Belle's debug agent (installed in step 1), speaks TCF and installs, starts and reads files without a
  question on the phone's screen. `tools/symbian/coda/coda.py HOST:PORT <hello|put|size|get|remove|install|uninstall|run|debug|call>`
  is this project's client; `tools/symbian/probe/run-on-phone.sh HOST:PORT <name>` installs both probes, waits 10 s
  (an installation keeps the phone busy afterwards), runs each with `-quiet` (no end note) asking CODA nothing while
  it times its steps, fetches the reports into `build/probe/phone/<name>/` and runs `compare.py`, which
  refuses a report without `probe.end=ok` and `probe.report_overflowed=no`. The client ends with 1 on any error the
  phone reports (`remove --missing-ok` lets a file that is not there pass: Symbian's `KErrNotFound` arrives as
  `AltCode` 0xFFFFFFFF, `KErrPathNotFound` as 0xFFFFFFF4). CODA's `FileSystem` has `open` (which makes the missing
  folders of a file written), `read`, `write`, `fstat`, `remove`, but no `mkdir`, `stat` or `opendir`: `size` opens a
  file and asks `fstat`, `put --skip-same-size` leaves a file of the same size alone. Only `R` and `N` end a command,
  `P` and `F` do not.
- **Connection: WLAN.** In CODA on the phone the connection is set to WLAN; it shows the address and port (the E7
  and the 808 both listen on port 1534). Over USB the phone's serial
  port appears only with Nokia's cable driver: without it Windows 11 binds the phone in "Nokia Suite" mode to its MTP
  driver alone (`wpdmtp`). **Verified** 2026-12-25: with the driver on the host (Nokia 7.1.32.72) the E7 is there as
  "Nokia E7-00 USB Serial Port" (a COM port). The VM's USB filters for the phones are off (`VBoxManage usbfilter
  modify <n> --target W7 --active no`), so they stay with the host.
- **Connection: USB**, without WLAN: CODA on the phone set to USB listens on that serial port, and
  `python -I tools/symbian/coda/usb_bridge.py COM3` on Windows serves it at 127.0.0.1:1534 as CODA serves WLAN, so
  `coda.py` and every script take that address and stay as they are. It listens on this PC alone (no firewall rule);
  WSL reaches it with mirrored networking (`networkingMode=mirrored` in `.wslconfig`). One client at a time.
  `usb_bridge.py test` checks the framing without a phone.
  - **The frame** (**verified** 2026-12-25 on the E7, CODA 4.0.23): `01`, `92`, the length in two bytes (the high one
    first), the message without TCP's `03 01`. The PC asks with a frame of `FC 1F`; the phone answers `FC F1` and its
    version (`4.0.23:app`), stays silent to the same ping under the protocol's number `90`, and greets with
    `Locator Hello` only after the PC's own. A long message goes in chunks of up to 1022 bytes, each in a frame behind
    two bytes: `FE` for the first or `00`, then how many chunks still come; both ways.
  - **Speed**, a file of 1 MB, the phone otherwise idle: 166 KB/s to the phone, 279 KB/s from it; 35 and 40 KB/s while
    a program computes there.
  - **Traps** (seen that day): with CODA not set to USB the port opens, but nothing answers, and after a few writes it
    takes no byte more; it did again after CODA was started with USB (whether replugging the cable helped is not known).
- **TCF as CODA speaks it**: a message is fields separated by NUL and ends with the bytes `03 01`; a command is `C`,
  token, service, command, then each argument as JSON; the answer `R`, token, JSON values (the first an error object
  or empty); an event `E`, service, name, values; `N` means an unknown command. The phone greets with
  `Locator Hello` and its services; the client answers with its own `Hello`. Used: `FileSystem` `open` (flags read
  1, write 2, create 8, truncate 0x10), `read` (data in base64, error, end of file), `write` (base64), `close`,
  `remove`, `fstat`; `SymbianInstall install <file> <drive>` (silent); `Processes start "" <exe> [args] [] false`
  (answer: the process's `ID` and `OSID`); `SymbianOSData getThreads` (every thread with its process's `p_os_id`).
- **Traps**: CODA sends no `exited` event for a process started without debug control, and keeps an ended
  process's context while the connection that started it is open; `RunControl getChildren` shows no threads of a
  process it does not debug. `run` therefore asks `getThreads` until no thread belongs to the process; the exit code
  is not known this way. **Each `getThreads` stalls the phone for 40 to 100 ms**: asked every 0.5 s it made the window
  test stutter (42 of 1766 frames over 40 ms; none without it) and the probe's timer late; so `run` asks nothing for
  `--after` seconds, then every `--poll` seconds (default 2), and timing runs wait past their end. The options are checked
  before anything starts on the phone (positive numbers, each given once). File handles belong to one connection. CODA's JSON parser rejects a space after a comma
  (`["a", "b"]`): the client sends compact JSON; a message it cannot read is answered with `03 02` and an error,
  then the connection is closed. `install` copies the package to `C:\Data`, installs it and deletes the
  copy, also when the installation fails. A phone that installs only signed software refuses the self-signed
  packages ("Certificate is invalid or expired ..."): both phones do whenever ROMPatcher's InstallServer patch is
  off (after a restart, unless it applies at start; `setup.md`).

**What the probe found on the E7 and the 808** (both A and B, the same on both phones; `compare.py` against MSVC
x64):

- Every value that must match matches bit for bit: 32- and 64-bit integer arithmetic, `float`/`double` `+ - * /`
  and `sqrt` with no fused multiply-add, static constructors and local statics, packed records read with `memcpy`,
  the C++20 checks. Open C's `sin`, `cos`, `atan2`, `exp`, `pow`, `fmod` gave MSVC's bits for the one input each
  (the core will still use its own).
- Different by design: plain `char` is unsigned on ARM (the core uses `int8_t`/`uint8_t`); pointers are 4 bytes.
- Integer division by zero panics the thread (`USER-EXEC 3`), 32- and 64-bit; `INT_MIN / -1` gives `INT_MIN` and
  `INT_MIN % -1` gives 0, with no fault (on x86 both fault). The core guards both itself.
- The timer, measured undisturbed (no CODA questions, no installation just before; E7): 80 steps of 1/16 s with
  `User::After` take 5.01 to 5.14 s instead of 5 s (each wait ends on a later tick); waiting until each step's fixed
  deadline (`User::After` for the time left) takes 5.000 s, no step more than 2 ms late. The simulation's clock runs by
  deadlines. (The first runs, disturbed, gave 5.8 to 6.8 s and 60 to 90 ms late steps.)

#### A window with EGL and OpenGL ES 2.0 (M0 step 4)

**Verified** 2026-12-18: built with A and B, run on the E7 and the 808 without hands (30 s) and by hand on both.

- **The window test** (`tools/symbian/gles/`): `tools/symbian/gles/src/gles_symbian.cpp`, one source for both compilers: a full-screen
  `RWindow` in its own `RWindowGroup` straight from the window server (no Avkon, no application framework), EGL on it
  (`eglCreateWindowSurface` with the `RWindow*` as the native window), a GLES 2.0 context and a turning flat green
  triangle on blue. Every 60th frame it reads back the centre and a corner pixel before the swap and checks their
  colours; it logs the window server's events with their time and calls `User::ResetInactivityTime()` every 30
  frames, so the phone neither dims nor locks while it runs. Report `C:\Data\reborn-gles-<gcc14|clang>.txt` (and
  `E:\Data`): EGL and GL strings, every matching EGL configuration, limits, frames, the slowest frame, how many took over 25, 40
  and 100 ms and the first 20 over 40 ms (with their time), the checks,
  the events. `-quiet`: 10 s, then the end; otherwise until Escape, the red key, a tap in the top-right corner or
  60 s; `-seconds=N` sets another limit (1 to 600 s); `-fill`
  measures the fill rate instead (M0 step 5). Builds: `build-gcc14.cmd` (A, in the VM, the probe's steps plus `ws32`, `hal`, `libegl`, `libglesv2`) and
  `build-clang.sh` (B, `Symbian::WindowServer`, `Symbian::Hal`, `Symbian::EGL`, `Symbian::GLES2`); packages
  `build/symbian/reborn_gles_<gcc14|clang>.sisx` (UIDs 0xE5270004, 0xE5270005).
- **The E7's GPU**: Broadcom VideoCore III, EGL 1.4 (OpenGL ES and OpenVG), OpenGL ES 2.0 with GLSL ES 1.00;
  twelve window configurations (RGB888, RGBA8888 and RGB565, depth 16 or 24 with stencil 8, with or without 4x
  multisampling); the screen 360x640 in portrait; largest texture 2048.
- **The screen turns**: the E7 turns to landscape when its keyboard slides out, the 808 by its sensor. The window
  server then hides a window group whose screen mode is not the current one and takes its focus (the E7 showed black
  and white, and its keys went elsewhere). The test enables screen change events on its group and, on
  `EEventScreenDeviceChanged`, sets the application's screen mode to the current one (`SetAppScreenMode`), gives the
  window the mode's size and makes a new EGL surface. On the E7 (screen modes 0 and 1: 360x640 and 640x360) this
  worked both ways; the frame of the change took up to 868 ms.
- **Measured** (30 s, nothing asked of CODA meanwhile): A and B alike, 61 frames per second on the E7 and 61.6 on
  the 808 (VideoCore IV, six configurations: RGB888, RGBA8888, RGB565, each with depth 16 or 24 and stencil 8; the
  screen 360x640); no frame over 40 ms on the E7, one or two around 5 s after the start on the 808; every pixel
  check right. Locked, the E7 drew 2.6 frames per second and the window got no focus.
- **Input on the E7** (by hand): pointer down, drag (one event per frame, about every 16 ms) and up; with the
  keyboard out (landscape) every key: the arrows (codes 63495 to 63498, scan codes 14 to 17), Backspace (8),
  Enter (13), digits, letters and shifted signs. Keys arrive only while the window has the focus.
- **Input on the 808** (by hand, compiler A): touch as on the E7; the volume key (code 63616, scan 226, repeating
  while held), the green key (63586), the menu key (63570); the camera key did not arrive. The menu key and the red
  key send the application to the background (the red key itself never reaches it): focus lost, visibility 0x2, no
  drawing; back from the task list or the menu, focus and visibility 0x5 return and drawing goes on in the same
  instance. The frame of a screen turn took about 560 ms.
- **Traps**: the window server's and EGL's code uses the cleanup stack, so a thread started at `E32Main` needs a
  `CTrapCleanup` and a `TRAP` around the run (without them: panic `E32USER-CBase 69`); symbian-platform's `main()`
  start-up makes its own, and B has no `TTrap` to link. B's headers mangle `VA_LIST` unlike the phone's `euser`, so
  `TDes8::FormatList` does not link with B; `Format(...)` does.
- **The task list**: a window group gets into the task switcher, and a start from the menu brings it to the front,
  only when named as applications are (`CApaWindowGroupName` with the application's UID). That class's calls can leave,
  and B's plain start-up does not survive a leave from system code (the test ended without a report on the 808), so the
  shared window writes the name's characters itself (`AppWindow.cpp`), the same with A and B.
- **Without the focus** the window server lets a window's swaps through only about every 800 ms; the test stops
  drawing on `EEventFocusLost` and waits for `EEventFocusGained`, as a game must; it starts paused when its group
  is not the focused one (`GetFocusWindowGroup`; a locked phone gives no focus and no event at all). A failed swap,
  a failed screen change or an event error ends the run; GL is called only while the context is current; a shader
  that does not link ends it before drawing; A names its group under a TRAP of its own, so a leave there loses only
  the name. It also logs visibility changes, and
  only every 10th drag (a drag sends one event per frame).

#### The budgets (M0 step 5)

**Measured** 2026-12-18 on the E7 and the 808 with A and B.

- **The budget program** (`tools/symbian/budget/`): `core/budget_core.*` a stand-in for one 1/16 s step in the core's
  style (fixed point only, allow-list headers only; not the original's simulation): per body a rotation from sines
  of a table built from integers, 32x32->64 products with shifts, a 64-bit square root, an integer atan2, the nearest
  of four neighbours; a checksum after 160 steps that every compiler must give alike. `host/budget_host.cpp` the same
  on the PC (MSVC x64, `build/budget/host/msvc-x64.txt`); `symbian/budget_symbian.cpp` times it with the fast
  counter (32768 Hz), probes the heap (`User::Alloc` and `operator new` in 256 KB blocks, at most 128 MB) in the main
  thread and in a thread made with a 64 MB heap, the stack of the main thread, which stack a new thread may get, and
  the stack one step uses (the world made first, the stack painted, one step, the paint scanned; "at most" when the
  step stayed above the paint). Without the counter's frequency from HAL it reports no times. Report `C:\Data\reborn-budget-<gcc14|clang>.txt` and `E:\Data`.
  Builds as the window test's (`build-gcc14.cmd`, `build-clang.sh`; UIDs 0xE5270006, 0xE5270007). With A,
  libstdc++'s `<new>` clashes with the SDK's `gcce.h`, so the Symbian part uses the SDK's `operator new` (null when
  there is no memory).
- **CPU** (time per body and step; PC 0.2 us): the E7 6.4 us with B, 8.0 with A; the 808 3.5 with B, 4.4 with A.
  B is about 20 % faster (`-O3` against `-O2`). A quarter of a 62.5 ms step (15.6 ms) holds about 2400 bodies on
  the E7 with B, 1950 with A; 4400 and 3500 on the 808. The checksums match the PC's on both phones with both.
- **Memory**: the E7 has 257 MB of RAM, 141 MB free; the 808 525 MB, 301 MB free. The EXE's heap is 1 MB at most
  with B and 2 MB with A (their defaults); a thread made with a 64 MB heap gets it all through `User::Alloc` (68 MB
  in blocks). A's `operator new` takes from the thread's heap; B's (mimalloc) gives 16 MB at most, in any thread
  (the player replaces it by the thread's heap, `build.md` "Traps").
- **Stack**: the main thread has 64 KB with both (B has no setting for it); a new thread gets 64 KB, 256 KB or 1 MB,
  not 4 MB (`KErrTooBig`). One step of 256 bodies stayed within the 512-byte reserve the probe leaves below its own
  frame: at most 0.9 KB of stack with A, 0.7 KB with B. The simulation can
  run in a thread of its own with the stack and heap it asks for, whatever the EXE's header says.
- **Fill rate** (the window test's `-fill`: whole-screen layers of a 256x256 texture, `glFinish` without a swap,
  into the window and into a 640x360 RGB565 texture through a framebuffer; spans from raw counter ticks, so the
  counter's wrap does no harm; the same with A and B). Into the window: one whole screen (360x640) takes 3.2 ms in RGB565 and 4.2 ms in RGBA8888 on the E7 (70 and 54
  megapixels per second, about 5 and 4 screens in a 60 Hz frame); 0.8 and 1.2 ms on the 808 (290 and 199 megapixels
  per second, about 21 and 14 screens). Into the 640x360 texture: 2.6 and 3.1 ms on the E7 (87 and 72
  megapixels per second), 0.9 and 1.2 ms on the 808 (258 and 185). Blending costs nothing measurable.
- **A screen turn** (808, by hand, four turns): setting the mode and the window 5 to 7 ms, the new EGL surface 95 to
  145 ms, the first swap under 4 ms; three frames later one frame of 510 to 575 ms, which is not the test's own work
  (the system's turn, as it seems). The simulation's clock by deadlines carries it.
- **The classic frame** (M4 step 11, measured 2026-12-20 with the reference frames; `performance.md`):
  the 3D world 24 to 42 ms on average on the E7 (slowest 36 to 128 ms), 12 to 21 ms on the 808 (slowest 19 to
  40 ms); the cockpit view's overlay 10 to 27 ms more on the E7, 6 to 15 ms on the 808, outside about 1 ms. With the
  simulation's step (its worst a sixth of its quarter), the 808 draws the original's 16 pictures a second in classic
  flat with room; the E7 about one picture per step on average, not at its slowest, before any presentation.

#### Debugging from the console (M0 step 6)

**Verified** 2026-12-18 on the E7 and the 808 with A and B: every kind of failure of the test below, and
breakpoints, from the console; Carbide is not needed.

- **`coda.py HOST:PORT debug EXE [ARG ...] --symbols ELF [--break FUNCTION ...] [--timeout S] [--stack BYTES]`**
  starts a program under CODA's debugger and prints: its `RDebug` lines (`log: ...`); where its code was loaded; at a
  breakpoint or a CPU exception the registers, `pc` and `lr` as function+offset, and the words on the stack that
  point into the program's functions (the callers, as a guess: the client reads no DWARF); a panic's category and
  reason; how it ended. It ends with 0 only on exit code 0. `--stack` reads 0 to 4096 bytes (default 512); events
  of other processes are left alone; after any error of its own the debugger ends the program and removes its
  breakpoints, so nothing stays stopped on the phone. `tools/symbian/coda/symbols.py` reads the ELF's symbol
  table and demangles names as far as a trace needs. The builds leave the ELF next to the package
  (`build/symbian/<name>.elf`).
- **The test** `tools/symbian/crash/` (A and B; UIDs 0xE5270008, 0xE5270009): `log` (five `RDebug` lines through
  `BreakHere`), `panic` (`REBORN-TEST 42`), `null` (a write to 0), `div0`, `stack` (recursion until the stack ends),
  `leave` (no trap: panic `E32USER-CBase 65`), `exit` (code 7), each three calls deep. What the debugger shows:
  a data abort at `CrashInner` with `CrashMiddle`, `CrashOuter` and `E32Main` (B: `main`) on the stack; a divide by
  zero as a CPU exception in the run-time library with the callers on the stack; a stack overflow as a data abort in
  `Recurse`; panics with their category and reason and the callers.
- **CODA's debugger as it behaves**: the program starts stopped; `RunControl contextSuspended` comes for each module
  loaded (reason `Shared Library`, with `CodeAddress`; the program's own tells where its code is: the address on the
  phone minus `CodeAddress` plus the ELF's executable segment start, 0x8000 with both compilers, is the ELF's
  address), at a breakpoint (`Breakpoint`), at a CPU exception (`Exception`, with a message) and at a panic
  (`Error`); each is resumed with `RunControl resume <thread> 0 1`. Resuming after an exception runs the faulting
  instruction again, so the debugger ends the program there (`Processes terminate`); after a panic resuming lets the
  system end it. `SymbianOSData processExited` gives the end: `kill` and the exit code, or `panic`, category, reason;
  `Processes exited` (the code only) may come first, so the client waits 2 s more for the details.
  Registers: `Registers getChildren <thread>` gives the group `rgGPR`, its children R0 to R12, SP, LR, PC, CPSR;
  `getm` reads them all, **big-endian**. `Memory get <process> <address> 1 <size> 0` reads memory (base64).
  `Breakpoints add {"ID", "Enabled", "Location": "<address>", "ContextIds": [<process>]}`: a Thumb function's
  breakpoint needs the address with the lowest bit set (a Thumb function at an even address corrupts the code).
  `Logging addListener ProgramOutputConsoleLogger` brings `RDebug` output as `Logging writeln` events. The 808's
  CODA setting "breakpoint mode" was left as it was; breakpoints stop with it.
- **DEBUGGABLE**: the 808's CODA refuses an image without the header flag 0x800 (KImageDebuggable: "ensure the
  DEBUGGABLE flag is set in its MMP"); the E7's debugs any. A sets it with elf2e32's `--debuggable` (the crash test's
  build does). symbian-platform has no setting, and its packager and signer refuse an image with the flag
  ("Unsupported E32 image profile"), so `tools/symbian/e32_debuggable.py` marks it: in an image (the flag and the
  header's CRC) or in the copy inside an unsigned SIS (also the file's SHA-1 in the controller and the package's two
  CRC-16 checksums; its docstring gives the formats). It refuses a signed package (a signature would no longer
  match), a compressed controller, and any layout it does not expect; files are replaced whole, never half-written. B's crash build makes the signed package and an unsigned
  `reborn_crash_clang_debug.sis` with the copy marked, which installs only where the install server takes unsigned
  packages (the 808 with ROMPatcher's InstallServer patch). A signed debuggable package from B would need the
  signing done by this project's own code; not needed so far.

#### EKA2L1, running without a phone (M0 step 7)

**Verified** 2026-12-18 with the E7's firmware: every test program of M0 runs, with A and B.

- **The emulator**: symbian-platform's EKA2L1 build (0.1.0, `symbian emu install`; it needs `libopengl0` in WSL),
  shown on the Windows desktop through WSLg. **Firmware**: the player's own phone's, never in the repository; the E7's
  official RM-626 111.040.1511 (VPL and fpsx) imported with `symbian firmware import --vpl ... --name
  e7-belle-refresh`. symbian-platform also has a profile for the 808 (RM-807 113.010.1508). CODA cannot read drive Z:
  on the phone ("not allowed to modify files in this area"), so a phone's ROM is not copied that way.
- **`tools/symbian/emu/run-in-emulator.sh FIRMWARE PACKAGE EXE SECONDS OUT_DIR [ARGUMENTS]`** gives each run a fresh
  whole copy of the firmware's instance (the emulator writes into its files: hard links changed the imported
  original, and `symbian firmware inspect` then reports an integrity mismatch), installs the package (`eka2l1_qt --install`),
  starts the program (`--run C:\sys\bin\EXE "ARGUMENTS"`), ends it after SECONDS and copies the `reborn-*` files from
  C:\Data (the folder `Data` in the instance's drive C) and the logs to OUT_DIR, then deletes the copy
  (`REBORN_EMU_KEEP=1` keeps it, and so does a failed copy of the results). OUT_DIR's old `reborn-*` reports are
  deleted first; it ends with 0 when the program ran to its end or to the limit and the results were copied, and
  leaves no emulator running whatever happens (the emulator does not always end on SIGTERM: `timeout -k`). The emulator installs a package's `!:` files on its drive E:; the runner starts the
  program from where it was put. `symbian app run` is not used: it builds the project itself and wants
  CMakePresets.json. Drive E: (`REBORN_EMU_PUT_E`, `REBORN_EMU_GET_E`, `REBORN_EMU_UNTIL_E`): a local
  folder copied onto it before the run, a folder of it copied out after, and the run ended (TERM, then KILL to what
  is left) as soon as a file of it holds a given line, so a program that writes its report's last line need not wait
  for SECONDS. At that line the screen can be captured, a finger's gestures played (`REBORN_EMU_GESTURES`; EKA2L1 0.1.0
  takes a press and a letting go, no move, no second finger, no keys) and a tap made.
- **What runs** (E7 firmware, A and B): the probe, every must-match value equal to the PC and the phones, and the
  timer (deadlines 5.000 s); its division-by-zero panics come without the category. The budget program, the same
  checksums; it reports 2.5 to 3 us per body and 256 MB of RAM, all free, and gives a thread 4 MB and 16 MB stacks
  (the phones refuse them), so the emulator's budgets are not the phones'. **It does not notice a stack that is too
  small**: a function with a 128 KB array on a 64 KB stack runs there and ends the program on every phone
  (2026-12-28). Clang's `-Wframe-larger-than=8000` over the program's sources finds such functions; `x = {}` of a big
  array is one (the empty array is made on the stack first). The crash test: `RDebug` lines in the
  log (`Emulated.Stdout`), panics with category and reason, a data abort as KERN-EXEC 3 with the registers.
- **The window test** first died reading address 0 after its first EGL calls: it formatted `eglQueryString`'s
  null with `%s` (the phones give strings; the specification allows null), so EGL and GL strings now go through
  `Text()`, which prints `(null)`. Then it runs: EGL 1.4 (vendor EKA2L1, client APIs null), three configurations,
  OpenGL ES 2.0 ("POWERVR EKA2L1"), a 360x640 surface, about 55 frames a second, every pixel check right; the
  first frames take up to half a second. Two vertex arrays of the program's memory far from each other (one on the
  stack, one a constant) hang the emulator in the first `glDrawArrays`, on the phones they draw (2026-12-28): a
  vertex's values go side by side in one array.
- **Its OpenGL ES 2.0 against a phone's** (2026-12-28 and 29, found by the player's modern look, `player.md`): it makes no
  mipmaps (`glGenerateMipmap` does nothing); `glGetIntegerv` does not know `GL_RENDERBUFFER_BINDING` and `GL_SAMPLES`
  (answered in `tools/symbian/player/GlFunctions.cpp`); a framebuffer with the stencil in a renderbuffer apart is called
  complete and then nothing is drawn into it (`run.log`: "Framebuffer not complete! Reason 36061", then errors 1286); a
  renderbuffer keeps the storage it was given first, so its depth, given anew, tests nothing; once a framebuffer with a
  stencil has been deleted, a later one made without a stencil ends the emulator itself ("Segmentation fault", read in its
  crash dump: a missing stencil's address taken). So a flight that showed the radar screen's camera picture
  (`PINPOINT.TRK`) and then another flight ends it (2026-12-29): one such flight a run there, several on a phone.
- **Its OpenGL is drawn by the PC's processor** (`run-in-emulator.sh`; `REBORN_EMU_GL=card`: by the card): with the card busy
  its first picture took 25 s and more. **A run whose log stops**, or an installation that never ends, is often the
  window system of WSL and not the program: Weston died (`/mnt/wslg/stderr.log`: "terminated with signal 11"), above all
  in the first seconds after WSL has started, and every emulator then waits for it for good (2026-12-29). Run it again;
  several runs in a row go better while some command keeps WSL awake.
- **Off screen it runs nothing**: with `REBORN_EMU_OFFSCREEN=1` (Qt's offscreen platform) the emulator loads the
  program's libraries but never runs its first instruction, so no report and no log line come (**verified**
  2026-12-18 with the unit tests): the runner is used with the window on the desktop.
- **What the emulator is for**: running and checking a build without a phone (start, logs, reports, the picture,
  the arithmetic); not the phones' budgets or timing, and not debugging through CODA (it has its own GDB stub, not
  tried). A run takes 5 to 15 s.

### The game on Symbian

The player (`tools/symbian/player/`, `player.md`) is the game on Symbian, not a step towards one: the same `core`, `data`,
`sim`, `scene`, `audio`, `menu`, `ui` and renderers as everywhere, with its own system part in place of `platform` and
`app`. There is no backend `src/platform/symbian` and none is to come:

- `app` and a backend of `Platform.h` need the C++ library's strings, containers and files. Compiler A has only a
  freestanding one, so this would end compiler A, and with it a build and a debugger on Windows itself.
- On the phone the simulation goes on while the chip draws: two threads (`player.md` "How it runs"). `app`'s flight in a
  window is one loop in one thread; the phones would lose their pace by it, or it would be bent for them.
- Each way adds code that has to be kept, and gives the player nothing they do not have.

What the phones' version leaves out: the mission editor, the network game and sharing, a gamepad, typing on the screen.

## The language and the rules of the code

- **C++20** everywhere (decided 2026-12-18 by M0, `decisions.md`): MSVC (Visual Studio 2022 or later), GCC, Apple Clang, the NDK's Clang,
  symbian-platform's Clang 23 and GCC 14.2 for Symbian. C++20 also helps the faithfulness: the conversion to signed
  and `>>` of a negative number are defined as two's complement.
- **`core`, `data`, `sim`, `net`, `scene`, `audio`, `menu`, `ui`, `render`** (but `render/map` and `render/model`): no exceptions, no RTTI, no iostreams, standard headers only
  from the allow list: `<cstdint>`, `<cstddef>`, `<climits>`, `<cfloat>`, `<type_traits>`, `<limits>`, `<bit>`,
  `<new>`, `<utility>`, `<array>`, `<initializer_list>`, `<span>`, `<optional>`, `<string_view>`, `<concepts>`,
  `<compare>`, `<tuple>`, `<iterator>`. Small containers of our own. Reason: the list is what both Symbian
  compilers have (M0 step 2): A's library is freestanding, without `<cstring>` and `<cmath>`, so the core copies
  bytes with its own function (`std::bit_cast`, or the compiler's `__builtin_memcpy`) and has its own math, which
  faithfulness needs anyway; B lacks `std::sort`, so `<algorithm>` stays out too. The build checks the list
  (`cmake/RebornLibraries.cmake`, `build.md` "The libraries and their rules"): a new header goes into both.
- **`platform`, `app`, `editor`, `render/map`, `render/model`**: whatever their platform offers.
- Anything of the original in fixed-width types (`int32_t`, never `long`: it is 64-bit on macOS).
- clang-format; tests with doctest (`build.md`). The rules in short: `.claude/rules/core-code.md`.

## Data

- **The game folder**: the player's copy of the CD's files, given by `--game`, by the setting `game` or found next to the
  program, else asked for in a dialog and kept in the settings (`app.md` "The start"). At the start `FSIM.LBB` and `SU27.EXE` are checked by SHA-256 (the same as the shim's knowledge base): exactly SCE
  1.5, or a clear message (`data.md` "The game folder", `app.md` "The command line").
- **The libraries** (`MAP.LBB`, `MAP0.LBB`, `FS.LBB`, `SHPLIB.LBB`): a head, a directory XORed with the
  CRC-16 table, a CRC check of each file; read by `data`, a data file found in them and then in the game folder as
  the original's loader finds it (`lbb.md`).
- **The palette and the pictures**: the game's 236 colours read from `FSIM.LBB`, the start picture (PCX) with its
  own palette, the `*.IMG` pictures with their colours mapped to the game's palette as the original maps them, in
  place; the `*.fnt` fonts converted into the form the original draws its text from (`pictures.md`).
- **The map**: the blocks of `MAP.LBB` and `MAP0.LBB` read by `data` (their coarse heights, tiles and meshes); the
  ground's height under a point computed from them by `sim` (`Ground`), which gets a block's bytes by its name from
  the program and keeps a few blocks (`map.md`).
- **`FSIM.LBB` as data**: the tables the original carries in its image (the flight model's constants, the engines,
  the object kinds, ...) are read from the player's file at their known places. Nothing of it is copied into the
  repository.
- **File structs**: `#pragma pack(push, 1)` and `struct REBORN_PACKED Name` (`core/Types.h`), fixed-width types, the
  original's pointers as `uint32_t`, no bit-fields, `static_assert` on the size and on each offset. Read with `memcpy`
  or `std::bit_cast`, never through a pointer to a packed member (code for ARMv5, as on Symbian, reads an unaligned
  word wrong): GCC and Clang refuse `&record.field` (`-Werror=address-of-packed-member`), but only for the attribute,
  not for the pragma alone, hence both. All the targets are little-endian: no byte swapping.
  Converted into the program's structures where it needs something else (64-bit pointers, arrays, strings); where the
  file struct serves as it is, it stays.
- **Reading safely**: every reader checks sizes, counts and offsets against the file and its own limits before it
  uses them; a damaged file gives a clear error, never a read out of bounds.
- **Writing** (missions, tracks, the debriefing): back through the file structs, byte for byte as the
  original writes. The game folder is only read; written files go to the user's folder of the platform (Windows: the
  user's application data; iOS and Android: the app's documents; Symbian: a folder on the memory card). The player may
  set both to one folder. Written there: the settings, the player's own missions and tracks, the debriefing, the reports
  and the log (`platform.md` "The user's folder", `app.md`, `mission-editor.md` "The files", `debriefing.md`).
- **On Symbian** (Marek, 2026-12-19), the same on every phone and in EKA2L1, drive E: being the memory card (the E7's
  and the 808's mass memory), the names without spaces (CODA's command lines take them):

  | Folder | What it holds |
  |---|---|
  | `E:\Data\Su27FlankerReborn\Game\` | the game folder: the player's files laid out as the PC's game folder (`FSIM.LBB`, the libraries, `MISSION\`, ...), found as on the PC, only read |
  | `E:\Data\Su27FlankerReborn\User\` | the user's folder: what the program writes for the player: the settings, the tracks recorded, the player's log (`player.md`); made by the program |
  | `E:\Data\Su27FlankerReborn\player.txt` | what the program begins with instead of the menu, written by the player (`player.md`); optional |
  | `E:\Data\Su27FlankerReborn\Test\` | development only, never needed by a player: the headless program's flights, scripted controls, traces (`Traces\`) and log (`build.md` "Building for Symbian") |

  The headless program on Symbian takes `Game\` when its command line names no game folder, the player too
  (`player.md`).

## The folders

```
CMakeLists.txt, CMakePresets.json, .clang-format
cmake/              the libraries' rules, the check of the includes (build.md)
src/core  src/data  src/sim  src/scene  src/audio  src/net
src/render/gl  src/render/classic  src/render/modern  src/render/touch  src/render/ui  src/render/map  src/render/model
src/platform/sdl  src/platform/none
src/ui  src/menu  src/editor  src/app
tests/unit  tests/gl  tests/app  tests/net  tests/joystick  tests/symbian  tests/tools
tests/tracks  tests/frames  tests/modern  tests/smooth     the reference flights' arguments and limits (verification.md)
tools/symbian/      the player, the headless program, the M0 programs, the Symbian VM's build, setup and runner, CODA, the emulator
tools/msvc.cmd      a command in the Visual Studio tools' environment
tools/trace-diff/   the comparison of two state traces, a desktop program (trace.md)
tools/frame-diff/   the comparison of two recorded frames, a desktop program (frames.md)
tools/              the other desktop programs, the checks, the packages, Linux and Android: build.md "Key Files"
vs/                 the Visual Studio solutions, generated: Windows, android/, symbian/ (build.md)
docs/               the project's page and the readme's pictures (website.md, video.md)
third_party/        SDL3, doctest; ANGLE planned: each pinned by version and hash, its licence listed
.claude/            the knowledge base, rules, plans, hooks
```

## Risks

- **Bit-exact from facts alone is slow.** The oracle says exactly where and when a difference starts; where a track
  still parts from the original: `verification.md` "M6g's survey".
- **Apple and OpenGL.** If Apple drops OpenGL, ANGLE carries the GL layer, and classic flat runs without GL anyway.
- **The Symbian toolchain**: the official compilers stop at C++03 and both community toolchains are young. Hence the
  restricted core, built by both.
- **Live flight compares only with the split fixed**: a late picture of the original moves the split of the 128 Hz
  steps, so the oracle forces it and the replay takes it (`verification.md`).
