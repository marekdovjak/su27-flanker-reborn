# platform

## Overview

What the program needs of the system, behind one interface: the program's start, the window and its GL context,
input events, files and the user's folder, the log. It knows nothing of the game. Backends: `sdl` (SDL3: Windows, macOS, Linux, iOS,
Android), `symbian` (native, **planned**, M8; the game on Symbian has its own system code until then, `player.md`). State
(0.6.0): the SDL backend with one window (shown or hidden,
in a window or borderless fullscreen, Alt+Enter between them), OpenGL 3.3 core or OpenGL ES 2.0 with the samples, depth
and stencil bits and swap interval asked, every key of the PC keyboard by its place (its scan code) and a few by name, the window's keyboard
lost and had again, the mouse (its buttons, moves and wheel) and the touch screen's fingers in the window's pixels, a clock in milliseconds and microseconds and a sleep, reading and writing a file, the user's folder, the log;
the sound's output, one stream of samples; every joystick and gamepad connected; typed text and the clipboard; the
system's dialogs; a UDP socket; a file shared by the system's window and one given by the system.

## Scope

Owns: `src/platform/`, the interface (`src/platform/Platform.h`) and its backends. Does not own: GL itself
(`render-gl.md`), what the program does with events (`app.md`), the build of SDL3 (`build.md`).

## Key Files

- `src/platform/Platform.h` — the interface: `programMain`, `nameProgram`, `log`, `lastError`, `startVideo`, `startAudio`,
  `audioDriver`, `audioDeviceRate`, `AudioFormat`, `AudioStream`, `GlContext`,
  `SwapInterval`, `WindowSettings`, `Window`, `AltEnter`,
  `glProcAddress`, `Key`, `Event`, `MouseButton`, `kScanCodeExtended`, `pollEvent`, `quitAsked`, `startJoysticks`, `JoystickState`,
  `stopJoysticks`, `DeviceState`, `deviceStates`, `keyLetter`, `GamepadState`, `gamepadState`, `milliseconds`, `microseconds`, `sleep`, `sleepExactly`, `userFolder`, `programFolder`,
  `sharedFolder`, `listFolder`, `makeFolder`, `renameFile`, `removeFile`, `environment`, `hasConsole`, `openLogFile`, `lastLogLine`, the dialogs (`askFolder`,
  `askFile`, `copiesFolders`, `copyFolder`, `showMessage`, `askQuestion`), `InputFile`, `OutputFile`; `Window::copyPicture` ("The clipboard"); `Window::startText`, `clipboardText`, `copyText` ("Typed text");
  `GivenFile`, `GivenState`, `kMostGivenBytes`, `nextGivenFile`, `Window::takeDrops`, `Window::giveFile` ("A file given by the system").
- `src/platform/none/NoGl.cpp` — the platform of a build without the app (its tests): no graphics driver, nothing else.
- `src/platform/sdl/Main.cpp` — the entry point: SDL's `main`, which calls `programMain`; on the iPad and the iPhone it
  ends the process after it (SDL's application would run on there, its screen black).
- `src/platform/sdl/Platform.cpp` — the SDL3 backend.
- `src/platform/sdl/WindowsClipboard.cpp` — the clipboard's picture on Windows (Win32, `windows.h` kept out of the
  backend's other file).
- `src/platform/sdl/WindowsConsole.cpp` — the console and the error stream on Windows ("The console and the log").
- `src/platform/sdl/PosixConsole.cpp` — the error stream elsewhere ("The console and the log").
- `src/platform/sdl/Dialogs.cpp` — the dialogs ("The dialogs").
- `src/platform/sdl/AndroidFolder.cpp` — a folder copied on Android ("The dialogs"), over the application's Java part:
  `src/app/android/java/io/github/marekdovjak/su27flankerreborn/FolderCopy.java`, which `FlankerActivity.java` starts.
- `src/platform/sdl/PathCase.h`, `src/platform/sdl/PathCase.cpp` — a path's names found in any case ("The files' names
  in any case"); `tests/gl/FileTests.cpp` (in `reborn_gl_tests`) — its tests.
- `src/platform/sdl/HidAxes.h`, `src/platform/sdl/HidAxes.cpp` — a joystick's axes found in its report descriptor and read
  from its report ("The axes before the device's first report"); `tests/unit/platform/HidAxesTests.cpp` — its tests.
- `src/platform/sdl/CommandKeys.h` — the keys by the Mac's Command; `src/platform/sdl/TouchBar.h`,
  `src/platform/sdl/TouchBar.mm` (Objective-C++, the Mac only) — F1 to F12 on the Touch Bar ("The interface").
- `src/platform/sdl/TypedText.h` — typed text's parts without a window: the keys that edit, whole letters, line ends.
- `tests/gl/EventTests.cpp` (in `reborn_gl_tests`, which has a window) — events handed to SDL and read as the backend
  gives them: the quit and a window closed told apart, the Mac's Command, Android's "back", a context taken; `tests/gl/TouchBarTests.mm` (the Mac) — the
  Touch Bar's keys touched.
- `tests/gl/AudioTests.cpp` (in `reborn_gl_tests`) — the sound's stream and its gaps on SDL's silent device.
- `src/platform/sdl/WindowsShare.cpp`, `src/platform/sdl/AppleShare.mm`, `src/platform/sdl/AndroidShare.cpp` — the
  system's window for giving a file to somebody ("Sharing a file"); Android's Java part:
  `src/app/android/java/io/github/marekdovjak/su27flankerreborn/SharedFiles.java`, over `FlankerActivity.java`.
- `src/platform/sdl/GivenFiles.h`, `src/platform/sdl/GivenFiles.cpp` — the files the system gave, read and held ("A file
  given by the system"); `src/platform/sdl/AppleFiles.mm`, `src/platform/sdl/AndroidFiles.cpp` — the systems' own parts;
  Android's Java part: `src/app/android/java/io/github/marekdovjak/su27flankerreborn/GivenFiles.java`.
  `tests/gl/GivenFilesTests.cpp` (in `reborn_gl_tests`) — the tests.
- `src/platform/UdpSocket.h`, `src/platform/sdl/UdpSocket.cpp` — the network ("The network");
  `tests/net/SocketTests.cpp` — its tests.
- `src/platform/CMakeLists.txt` — the target (`build.md`).

## The interface

- **The start**: the backend owns `main`. With SDL it is SDL's (`SDL_main.h`): on Windows the command line comes in
  UTF-8, on the phones the system's own start works; it calls `programMain(argc, argv)`, which the program defines,
  and quits SDL after it. `main` lives in the static library and the linker takes it from there.
- **The header is portable**: `render/gl` includes it, so it uses only standard headers of the allow list.
- **The log**: one line per call, UTF-8 ("The console and the log").
- **The window**: one object per window with its GL context, made current, high pixel density, resizable unless
  asked otherwise. `WindowSettings` asks:
  - `context`: `Core33` (desktop OpenGL 3.3, core profile; the default) or `Es2` (OpenGL ES 2.0: on the desktop the
    driver's ES profile, `WGL_EXT_create_context_es2_profile` on Windows; on Linux Mesa's through EGL; Symbian's own,
    M8). A driver may give a later ES than 2.0; the GL layer reads which (`render-gl.md`). The program's `--gl es2`
    (`app.md`). `nativeContext()` is the kind the system has of its own, the program's without `--gl`: `Es2` on the
    iPad, the iPhone (SDL's UIKit window over Apple's OpenGL ES) and Android, which have no desktop OpenGL, else
    `Core33`. There the window is the whole screen, whatever `fullscreen` says.
  - `samples` (the window's own multisampling, 0 none), `depthBits` (24 by default) and `stencilBits` (8 by
    default; the modern picture's shadows use it, `render-modern.md` "The objects"): a driver without the samples
    refuses the pixel format, or on Windows gives a context with none at all (a Radeon RX 6800 asked for 16: it has 8),
    so `open` tries half as many down to none, then the same again without the stencil;
    `samples()`, `depthBits()` and `stencilBits()` give what the context got.
  - `swapInterval`: `Off` (as fast as it draws), `Vsync` (each refresh), `Adaptive` (each refresh, a late picture shown
    at once; the default): Adaptive where the driver has it, else Vsync; else the window runs without. 
    `setSwapInterval` changes it later (false when the driver has not the one asked), `swapInterval()` is the one in
    force. On the iPad and the iPhone SDL has none to set and the swap always waits for the display: `Vsync` in force,
    whatever was asked.
  - `fullscreen`: borderless over the whole display, the desktop's mode kept (SDL's fullscreen without a display
    mode); `setFullscreen` switches it later, `fullscreen()` says which. A hidden window stays as it is.

  `pixelSize` gives the drawing area in pixels, `setTitle` names it, `refreshMilliHz` the refresh rate of its display
  in 1/1000 Hz as the system gives it (0 unknown). `WindowSettings::hidden` makes one that is never shown: its
  context draws off the window, and into its own buffers, which are swapped without waiting (the viewer's capture
  with `--frames 0`, the tests' windows with `--hidden-window`, `app.md`; the GL tests, `render-gl.md`).
- **Alt+Enter** is the window's own key: the backend switches the window between fullscreen and a window when an Enter
  (the main one or the numpad's) is pressed with an Alt held, and that Enter never reaches the program: neither its
  press, nor its repeats, nor its letting go, whenever the Alt is let go (`AltEnter`, portable, tested without a
  window). The Alts themselves come as keys; the game's keys drop them and every key pressed while one is held
  (`sim.md` "The window's keys"), so nothing of Alt+Enter reaches the game.
- **Keys** are known by their place on the keyboard (scancodes), whatever the layout, as the original reads them. A key
  event gives the place as the PC keyboard's scan code (set 1; `kScanCodeExtended`, `0x100`, added for a key whose code
  follows `0xE0`: the arrows, Home, End, Page Up and Down, Insert, Delete, the right Ctrl and Alt, the numpad's / and
  Enter, the Windows keys), 0 for a key the PC keyboard has not; the SDL backend maps SDL's scancodes (the USB usage
  codes) to them by a table. The keys the program itself uses are also named (`Key`: Escape, the arrows left and
  right, Page Up and Down, Home, End, F1..F12); the others come as `Key::Unknown`. A key held repeats as the
  keyboard repeats it (`repeat` set).
- **The Mac's Command** gives the keys a MacBook has not (`keyByCommand`): the top row's `1` to `9`, `0`, `-`, `=` are F1
  to F12, the arrows up and down Page Up and Page Down (Fn with them too, by the system), each given as pressed and let
  go at once (a Shift may be held: Shift+F12; not with Ctrl or Option). Any other key pressed with it is the system's
  and is not given (Command+H, Command+Q). The key's own letting go is given, as it may have been pressed before. Option
  is the Alt.
- **A window's changes while it is open**: `Window::setFunctionKeys` puts other words on the Touch Bar, none takes it
  away (the menu has none, a flight its own); `Window::seen` is false while it is hidden, minimized or covered whole.
- **The Touch Bar** of a MacBook that has one instead of the F keys: `WindowSettings::functionKeys` (a word for each of
  F1 to F12) shows them there while the window is the one in front (`showFunctionKeys`, AppKit's `NSTouchBar` on SDL's
  window); a touch comes as the key pressed and let go, with a Shift held if one is. No words, or a Mac without a Touch
  Bar: nothing. Nothing in it that only it can do, and no control that a hand on the top row could move by chance (the
  throttle): a touch by chance changes a view at most.
- **The end**: `Quit` when the window is closed and when the program is to end. `quitAsked()` tells the two apart: true
  once a quit came that no window's closing made (SDL makes one of the last window's closing, right after its
  `WINDOW_CLOSE_REQUESTED`): the Mac's Command+Q, the system going down.
- **The window's keyboard**: `FocusLost` when the window no longer has it (another window in front, minimised),
  `FocusGained` when it has it again. SDL lets go of the keys held when the window loses the keyboard: they come as
  keys let go.
- **The kind of device** (`deviceKind()`): "Windows PC", "Mac", "iPad", "Android phone" and so on, what others are told
  when the player has no callsign (`sharing.md`). Nothing of the device's own name is ever asked.
- **Drivers that take long over a draw**: `drawsAreDear()` says whether many small draws are better put together by the
  processor (`render-modern.md` "The objects gathered"): on Android and on the iPhone, by a tablet's and a phone's
  measurement; not on a PC and the iPad, where it was measured too, nor on the Mac, where it was not.
- **A device flown by touch** (`touch.md`): `touchDevice()` says whether the platform's own device is (iPadOS, iOS,
  Android), whose graphics begin lower too (`app.md` "The settings"); `Window::displayScale()` gives a point's pixels,
  `Window::safeEdges()` what the system keeps at each edge of the window, in pixels. On iOS the video starts with
  SDL's `SDL_HINT_IOS_HIDE_HOME_INDICATOR` at 2: the home indicator is dimmed and the system's gestures from the edges
  wait for a second swipe. On Android the edges are what the system names (its bars, its gestures' zones, the camera's
  cut-out) from Android 11 on; before it SDL tells none, and the system itself keeps the window off the cut-out. At
  the top only a cut-out and a bar shown count (`FlankerActivity`'s own surface): SDL adds the zone a hidden bar is
  pulled down from, where a tap works as anywhere, and the top row would lie over the HUD's speed, heading and
  altitude on a phone.
- **A keyboard connected to an Android device**: after its first key the system draws the view with its focus as chosen,
  a grey plate over the whole picture; `FlankerActivity` switches that off for SDL's views (Android 8 on).
- **Android's "back"** (its button or the swipe from an edge) comes as a key, `Key::Back`, with the scan code 0, so it is
  no key of the game and ends nothing by itself (`SDL_HINT_ANDROID_TRAP_BACK_BUTTON`).
- **Typed text**: `Text` and `Edit`, only while a field is open ("Typed text").
- **The mouse and the fingers**: `MouseDown` and `MouseUp` (the button: left, middle, right, other), `MouseMotion`
  (the place, the move since the event before and the buttons held, bit `1 << button`), `MouseWheel` (notches,
  positive away from the player whatever the system's natural scrolling: SDL's flipped direction turned back, and
  `wheelTurned` says that it was, so that a list scrolls the system's way while a zoom goes by the notches; a fine
  wheel's parts as fractions); `FingerDown`, `FingerMotion`, `FingerUp` (a touch cancelled comes as lifted), each with
  the finger's own number while it touches. Places and moves in the window's drawing area's pixels from its top left
  (`pixelSize`'s): SDL's mouse places, which are in the window's units, times the window's pixel density; a finger's
  place over the window (0..1) times the area's pixels. The mouse events SDL makes of a finger (`SDL_TOUCH_MOUSEID`)
  are not given: the program sees the finger's own. On the desktop a touch screen's fingers come through SDL3 too, as
  on the tablets and the phones. The program's use: the outside view turned and zoomed
  (`scene.md` "The outside view by the mouse and touch", `app.md`).
- **The clock held** (`holdClock`): both clocks give that time until 0 lets them go: a film's (`menu.md` "A script
  filmed").
- **The time**: `milliseconds` a monotonic clock (SDL's ticks), `microseconds` the same clock finer (SDL's
  nanoseconds' ticks, for the frame times), `sleep` waits at least so many milliseconds, `sleepExactly` so many
  microseconds as exactly as the system can (`SDL_DelayPrecise`: its last part spins).
- **Files**: `InputFile` reads a file from its start to its end, `OutputFile` writes one from its start (made, or
  emptied when it is there; `close` says whether the last bytes were written), the path in UTF-8. A failed open
  leaves the system's reason in `lastError()` without the path (SDL's "Couldn't open <path>:" is cut off), so the
  program names the path once. `makeFolder` makes a folder and any missing above it.

## Sound

`startAudio(driver)` starts the system's sound with a driver by name (SDL's `SDL_HINT_AUDIO_DRIVER`): empty the
system's choice (WASAPI on Windows), `dummy` SDL's driver that plays nothing and takes the samples as fast as a device
would (the tests and the agents: a flight with a hidden window never plays to the speakers, `app.md` "The sound");
`audioDriver()` names the one in use, `audioDeviceRate()` the default device's samples a second. An `AudioStream` is
one stream of samples on the default output device (SDL's `SDL_OpenAudioDeviceStream`): one channel, 8 bits unsigned
or 32-bit float at the rate given, which the system converts to its device and plays at once in the order put;
`queuedBytes` the bytes put and not yet taken by the device, `clear` drops them, `setGain` its volume (SDL's stream
gain, so the samples made stay as they are), `gaps` how often the device wanted samples that were not there, each a
silence heard, however long it lasts (SDL asks before it takes, on the device's thread; samples dropped by `clear` are
no gap). The Symbian player has a stream of its own (`player.md` "The sound").

On the iPad and the iPhone the sound's session is SDL's own (`SDL_HINT_AUDIO_CATEGORY` not set, SDL 3.4.22): playback, so
it is heard with the silent switch on too, beside the player's music, which the system turns down meanwhile; a call or
an alarm pauses it and it goes on after.

## The joystick

`startJoysticks` starts the system's joysticks (SDL's joystick subsystem; false with `lastError()` when there are
none to be had), `stopJoysticks` stops them (after each flight). A flight reads every device ("Every device": each
opened when it comes, closed when it goes, its axes -32768..32767 as SDL scales the device's own range). A gamepad is a
joystick here only when the gamepads are not asked for ("The gamepad").
On Android a keyboard with a cross of arrows and a television's remote control call themselves gamepads too; SDL is told
to leave out what has no stick (`SDL_HINT_TV_REMOTE_AS_JOYSTICK`).
The program's use: `sim.md` "The joystick" makes the axes the original's readings (a quarter, 0..`0x3FFF`), the setting
`joystick-axes` names which of them and `joystick-invert` which are turned round (`0x3FFF` less the reading: the
device's lowest the highest, every step the same step back; `app.md` "The settings"). Turning round is the device's
matter, before the readings are the original's: the trace holds them turned, the flight's replay needs no setting. **Verified** 2026-12-23 with Marek's
stick (a twist and a slider): it flies the aircraft; SDL numbers its twist 2 and its throttle 3, so his settings say
`joystick-axes = 0 1 3 2` (the default stays `0 1 2 3`), and with them the throttle and the rudder go the right way;
Ctrl+C centres it; pulled out and plugged back in, it flies on.

The original's own (**read** 2026-12-23): `winmm`'s `joyGetPosEx` of joystick 0 with raw data, X, Y, Z, R and the
buttons asked: X and Y the stick, Z the throttle (a slider), R the rudder (a twist), the buttons' four bits; no hat
(no POV asked), no more buttons. Whether one answers is tried once at the start (two readings; a throttle and a
rudder when their first readings are not 0); the original also captured the joystick to the window then, which on
Windows 11 freezes its readings (the shim's documentation) and which nothing here needs.

### Every device

`deviceStates` (after `startJoysticks`) gives all joysticks and gamepads, at most eight, in the order
they came, each opened when it comes and closed when it goes: the USB's vendor and product, the name, up to 16 axes, 64
buttons and 4 hats (bits: 1 up, 2 right, 4 down, 8 left). A gamepad has its six axes and its buttons in
`GamepadState`'s order and no hat. `keyLetter` gives what the keyboard's layout writes with the key at a place.
**Verified** 2026-12-30 with a T.16000M: 4 axes, 16 buttons, a hat. The use: `controls.md`.

### The axes before the device's first report

Windows knows where a joystick's axes stand only from the reports the device sends, and most devices send one only when
something on them moves. A device opened and not touched reads every axis in its middle (SDL's 0, the system's own
calls too), so a throttle's lever at idle would fly at half its way until it is moved (**verified** 2026-12-31 with a
T.16000M: all four axes 0 for as long as nobody touched it, the lever at its end).

So on Windows a joystick whose axes all read 0 when it is opened is asked itself (`askAxes`): its HID device by SDL's
path of the joystick, the report descriptor, one input report asked for (`SDL_hid_get_input_report`).

- `hidAxesOf` finds the axes in the descriptor and puts them in the order Windows numbers them: X, Y, Z, the turns
  about X, Y and Z, then the sliders (a slider, a dial, a wheel). It refuses a descriptor whose order it cannot tell:
  an axis twice, an axis named as a control of the simulation's page (a throttle, a rudder, pedals), more than two
  sliders. Of two sliders neither is taken (which is the system's first is not known), the other axes are.
- The device's count of axes must be SDL's, else nothing is taken.
- `hidAxisValue` makes an axis's place in the report -32768..32767 over its own range.
- What the device told stands for an axis in `deviceStates` until SDL's own reading of that axis leaves 0; from then on
  it is SDL's.

A device that answers no such question, a gamepad, and the other systems (their drivers ask the device when it is
opened; not tried with a joystick there) are read as SDL gives them. The question costs nothing one would notice
(**verified** 2026-12-31: the first `deviceStates` with the T.16000M 54 ms, as without it); a device that never answers
holds the open for as long as the system waits for it, once.

## The gamepad

`startJoysticks(true)` starts SDL's gamepad layer beside the joysticks: a device SDL knows as a gamepad is then given by
`gamepadState`, and among the devices it is marked a gamepad. `GamepadState`: the first pad connected, its name, the two
sticks (-32768..32767, right and down positive), the triggers (0..32767) and the buttons as bits by their places (the
lower face button `kSouth`, whatever the pad calls it); opened when it comes, closed when it goes, as the joystick. A
device that says it is a flight stick, a throttle or a wheel is a joystick even when SDL has a mapping for it. SDL keeps
back the buttons pressed while the program is behind another. **Verified** with SDL's virtual devices on Windows
(`tests/gl/GamepadTests.cpp`) and with an Xbox One's pad and a DualSense made in Android's emulator by its `uinput`
(`tools/android/pad.py`), with no real pad yet. The program's use: `gamepad.md`.

## Typed text

For a field of the menu or the editor (`ui.md` "Fields of text"). `Window::startText(TextField)`:
from now on what is typed comes as `Text` events, UTF-8 as the system makes it of the keyboard's layout, its dead keys
and its own keyboard on the screen; each at most 31 bytes of whole letters, a longer text several in a row. The keys
come beside it as ever (Backspace, the arrows, Enter by their places). The field's place (pixels of the drawing area)
and its kind (a line, many lines, a number) say where the system's keyboard and its lists of words go and what they
show; called again it moves the field. No word is put right by the system. `stopText` ends it, and what of a long text
was not read yet goes with it; `screenKeyboard` whether the system's keyboard is over the window. The
picture moves up, together with the keyboard as it comes and goes, just so far that the field's place is above it: on
the iPad and the iPhone SDL moves the window's view, on Android the system does; a finger then hits what it sees
(seen in the simulator, iPadOS, 2026-12-27, and in the emulator, Android 15, where a button was pressed too). Android
moves nothing for a place higher than what the keyboard leaves free.

**The keys that edit** (`Edit`, `EditCommand`): Ctrl (Apple's: Command) with C, X, V, A, Z, Y, or Shift and Z, given in
place of the key while a field is open. By the letter on the key, not by its place, since Z and Y change places
between keyboards; with an Alt held too it is no such key (AltGr comes as Ctrl and Alt on Windows and writes letters).
Without a field nothing changes: no text comes, Ctrl+C stays the flight's key.

`clipboardText` gives the clipboard's text with its lines ended by `\n` (Windows' are `\r\n`), `copyText` puts one there.
Not tested automatically: a test would take the clipboard of whoever works at the machine.

## The network

For the network game (`network.md`) and the sharing (`sharing.md`): a UDP socket of IPv4 that never waits (`UdpSocket`), this computer's own addresses
(`ownAddresses`: those of a network with a way out first, 127.0.0.1 last), a computer's address by its name
(`lookUpAddress`, which waits for the answer). Winsock on Windows, POSIX sockets elsewhere; SDL has none of its own.

- **A datagram to a computer that does not listen** comes back to the socket as an error of a later receive: turned
  off on Windows, passed over elsewhere, so the next datagram is read as if nothing happened.
- The header is apart from `Platform.h`, which `render/gl` includes.

## Sharing a file

`Window::shareFile(path, title, from)` opens the system's own window for giving a file to somebody, with the file under its
own name; `shareWays()` says in a few words what it offers, empty where there is none. SDL has nothing for it. The program
goes on under the window and is not told what was chosen; the file has to stay until another one is shared.

- **Windows**: the same window as the Explorer's "Share", through `IDataTransferManagerInterop` for the window's `HWND`, so
  a program without a package has it too. The system asks for the file once its window is open and gets it as a storage
  item, read-only. Written with C++/WinRT, of the Windows SDK alone, without its source locations
  (`WINRT_NO_SOURCE_LOCATION`): they would put this file's whole path into the program, which the package refuses.
- **The Mac**: `NSSharingServicePicker` under the button. **The iPad and the iPhone**: `UIActivityViewController`, on the
  iPad beside the button (without a place there the system ends the program), on the iPhone over the page. Both name the
  file by themselves, so the title is not used. AirDrop is among the ways only on a real device, not in the simulator.
- **Android**: `ACTION_SEND` in the system's chooser (`FlankerActivity.shareFile`). The file has an address of
  `SharedFiles`, the application's own `ContentProvider`: closed to all but the application chosen, which may read this
  one file; needs no permission. An address holds until the program ends.
- **Linux**: none: `shareWays()` is empty, the page SHARE then has the home network's devices alone (`sharing.md`).
- Not tested automatically: a test would open a window on the screen of whoever works at the machine. By hand: the
  menu's script with the line `system` (`menu.md` "A script").

## A file given by the system

A file comes to the program by the system in two ways: **dropped** onto its window (Windows, the Mac) or **opened** with it,
which another program's "share" is too (the Mac, the iPad, the iPhone, Android). `nextGivenFile` gives the next one: its
name, its bytes or why there are none (`GivenState`), and which of the two it was. What the menu does with it: `sharing.md`
"Received as a file".

- **Read once, as it comes**, on the thread the system calls or one of its own, and held in memory until it is taken. The
  path or the address is not kept, nor told: the right to read may end with the call. A folder is not looked into; at
  most `kMostGivenBytes` are read; 64 files and 64 MiB are held, the others counted.
- **Given together, taken together**: while one is being read, none is given out.
- **Drops only while they are wanted** (`Window::takeDrops`): else the window takes none and the pointer shows so. An
  opened file is held whatever the program does.
- **Windows**: SDL's event of a drop. It is taken by an event watch, as SDL makes it, so a dialog's own loop that throws events
  away loses none. A text dropped is nothing.
- **The Mac**: the same event brings a drop and an opened file; the opened one has no window. So the event stays on and the
  window's dragged types are taken away while no drop is wanted.
- **The iPad and the iPhone**: SDL gives a path alone, without the right to read outside the program's folder, so its method
  `handleURL:` is replaced by one that takes that right, waits for a file of the cloud (`NSFileCoordinator`) and reads. The
  copy the system put into `Documents/Inbox` (AirDrop, a mail) is taken away after. When SDL has no such method any more the log says so.
- **Android**: `GivenFiles` reads what the intent of `ACTION_VIEW`, `ACTION_SEND` or `ACTION_SEND_MULTIPLE` names: only
  addresses of the kind `content`, never a path, which could name a file of the program's own, and never `SharedFiles`' own. SDL would
  take the intent's address for a path, so `FlankerActivity` takes it out first. An intent the system repeats (from the list of the
  last applications) gives nothing.
- **What the system knows of the kinds**: `build.md` (the application on each).
- `Window::giveFile` is the same for a script and the tests.

## The clipboard

`Window::copyPicture(rgba, width, height, png)` puts a picture (RGBA, the bottom row first, as `glReadPixels` gives
it) and its PNG's bytes onto the system's clipboard (the report key, `app.md` "The report key"); false when the
clipboard cannot be had. On Windows it owns the clipboard by the window's `HWND` (SDL's
`SDL_PROP_WINDOW_WIN32_HWND_POINTER`; with no owner `SetClipboardData` fails after `EmptyClipboard`) and sets two
formats at once: `CF_DIB` (a `BITMAPINFOHEADER`, 32 bits, `BI_RGB`, the bottom row first: what every program pastes)
and the registered format `PNG` (what browsers and editors prefer); another program holding the clipboard gets ten
tries 10 ms apart. Elsewhere SDL's clipboard with `image/png`: SDL asks for the bytes when a program pastes, so the
latest PNG stays kept.

## The console and the log

The program is a console program, so that a script has its output and its exit code, yet a double click shows no
console: its manifest (`build.md` "The program's resources on Windows") says `consoleAllocationPolicy` `detached`,
and Windows 11 24H2 and later make none. On an earlier Windows the entry point frees the console when this process is
alone in it (`GetConsoleProcessList` says 1: Windows made it for the double click) and the error stream is that
console; it may flash for a moment. Checked 2026-12-25 on Windows 11 build 26300 only, with a copy of the program
whose manifest lacks the policy; not on an earlier Windows.

`hasConsole()` says whether the error stream can be written: a console, a pipe or a file. Elsewhere than on Windows the
backend asks the stream what it is (`fstat`, `isatty`): `/dev/null`, which the Mac's Finder gives a program it starts,
is none; nor is, on Linux, the stream a desktop's session gives what it starts from its menu: the journal's socket
(GNOME, KDE; the one `JOURNAL_STREAM` names, so a socket of another kind, as a remote shell's, stays a console) or an
older X session's own `.xsession-errors`. So a start from the desktop's menu has its `reborn.log` and, when it fails, its
message box. **Checked** 2026-12-31 with each kind of stream in WSL, not on a desktop. It writes the lines as they are (SDL's own way on the Mac is `NSLog`, the time and the process before each).
On Windows the backend writes the log itself (SDL's own way attaches the program to its parent's console, and drops the lines of a redirected
stream when there is no console): to the error stream (UTF-16 to a console, UTF-8 to a pipe or a file) and to the
debugger; SDL's own messages go the same way. Without an error stream the lines wait in memory until `openLogFile`,
then go into that file, each flushed as it is written. On Android a program's error stream leads nowhere: the lines go
into that file and always to the system's log too (`adb logcat`, the tag `SDL/APP`). `lastLogLine()` is the program's
last one (a failure's reason, for a message box).

## The dialogs

`askFolder`, `askFile` (filters, the folder shown first), `showMessage` and `askQuestion` (two buttons) wait for the
person's answer; SDL shows the system's own. The path dialogs run on SDL's thread while the caller pumps the events;
all events that came meanwhile are dropped, so that no key or closed window of a dialog reaches a flight. Traps:

- The video must be on before the first dialog: SDL sets the process's DPI awareness then, and a dialog before it is
  blurred on a scaled display.
- The file dialog's folder needs a separator at its end (SDL splits the location at the last one, the rest is a file's
  name); the shell takes only backslashes.
- The answer comes from another thread: `SDL_GetError` is read there.

**Linux**: SDL asks the desktop's portal for a path (D-Bus, `org.freedesktop.portal.FileChooser`), without one the program
`zenity`; the messages are `zenity`'s or SDL's own window. The button keeps the system's words: `zenity` 3 refuses
`--ok-label` for a path and ends at once (exit code 255), so `accept` is not given there. With neither the dialog fails and
its reason is the last line of the log; the player writes the folder into `reborn.ini` (`tools/package/README.txt`).

**The iPad and the iPhone**: the messages are SDL's (the system's own), but SDL has no path dialogs there:
`askFile` fails (missions are chosen in the menu's own lists, `menu.md`), `askFolder` fails: the game lies in the program's own folder (`sharedFolder`, `app.md` "The
start").

**Android** gives a program no other program's folder by its path, only one the person shows in the system's own
window, and that by documents, not files; SDL's dialog knows no folder there at all. So `copiesFolders()` is true and
`copyFolder(title, to, needed)` copies the folder shown into this program's own. Java does it (`FolderCopy`), the
native side starts it and asks for its state while it pumps the events:

- The window opens in Download. The system refuses the storage's root and Download itself (it says so there), so the
  folder wanted must be a folder in them. It may lie up to two folders below the one shown: the first that holds every
  file of `needed`.
- All its files are listed first, for their size: with less room than that and 32 MB more nothing is copied, and the
  person reads how much to free. Then a bar shows the megabytes, "Cancel" gives up, the screen stays on.
- The copy grows in `Copying/` beside its place and is moved there when it is whole, so half a copy is never taken for
  the game. Not in the cache: a folder cannot be moved from there (tried on Android 15).
- What fails is told in `lastError()` in words for the person. A program put aside while it copies goes on copying, as
  long as the system lets it live; killed, it starts anew at the next choice. What a killed copy left is not looked at
  as a game (it lies a folder deeper than one is looked for) and is removed as the application starts, also when the
  player brings the game by the cable instead. No copy can run then: the process ends with its window ("Behind another
  program"), so a new window is always a new process (tried: the task removed in the middle of a copy).
- With the developer's option "Don't keep activities" the system ends the program as its own window for the folder
  opens, so nothing can be chosen there: the game comes by the cable, or the option goes off.
- No lambda in the Java part: the build tools have no stubs of them for `javac` (`build.md` "The application on
  Android").

## The files' names in any case

The game's files are asked for by the names the original uses, and Windows finds them in any case. Elsewhere
`InputFile::open` tries the name as written and, when that fails, `pathInAnyCase`: the longest folder of the path that is
there as written, then each name after it looked for in its folder, the letters A to Z alike in both cases, a name
written the same first. An iPad's and an iPhone's disk tells capitals from small letters, a Mac's usually does not (nor
does the simulator, which uses the Mac's): the tests check both when `reborn_gl_tests` is also run in a folder of a disk
image that does (`hdiutil create -fs "Case-sensitive APFS"`).

## Behind another program

On the iPad and the iPhone a call of OpenGL ends a program that is not in front. The system tells it within the event
pump: what was drawn is finished (`glFinish`), and `pollEvent` then does not return until the program is back, so the
whole program stands. The keyboard is taken from the window before (`FocusLost`), so the flight is paused and goes on
at `FocusGained` (`app.md`).

On Android the system takes the window's surface from a program put aside. SDL then takes the context from the thread,
stops the sound and stands inside its event pump until the program is back; `pollEvent` gives what came before it first
(`FocusLost`) and returns only then, so nothing is drawn without a surface. The same when the display is switched off.
Measured in the menu with its live background: a whole processor while it is seen, nothing while it is not
(`Window::seen()` is false then), and the picture goes on after the return. When the program is back the context is
current again with everything in it. Should the system have taken the context too, SDL makes a new one, empty:
`Window::contextRenewed()` tells it once, and the program gives back all it had made by GL, then makes it again from
what it holds (`WindowFlight.cpp`, `MenuWindow.cpp`; the old names are nobody's in the new context as long as nothing
new is made between). A flight begun from the menu tells the menu of it when it ends (`FlightNews::renewed`): the menu's
painter, the one thing of GL it keeps over a flight, is made again then, since the flight has used up the one telling.
Checked on Windows (`app-window-renew`, `app-window-menu`) by `--press renew@picture` and the menu script's `renew`,
which destroy the context and make a new, empty one (`Window::remakeContext`), as Android's system does: a thing not made
again is drawn wrong or ends the program there. A program ended while it is behind another gets its `Quit` as any.

Android's process outlives its window, and this program's own state is made once in a process: so the process ends with
the window (`FlankerActivity.onDestroy`), and the next start is a new one.

## The user's folder

Where the program writes its files; the game folder is only read (`architecture.md` "Data"). `userFolder(organisation,
application)` is SDL's preference path, made when missing, ending with the separator: on Windows
`%APPDATA%\<organisation>\<application>\`. The program names it `Su27 Flanker Reborn` and `Reborn` (SDL asks for
letters, digits and spaces only), so on Windows `%APPDATA%\Su27 Flanker Reborn\Reborn\`. The program's `--user`
takes another (`app.md`). On the Mac `~/Library/Application Support/Su27 Flanker Reborn/Reborn/`. On Linux `~/.local/share/Su27 Flanker
Reborn/Reborn/` (`XDG_DATA_HOME` in place of `~/.local/share` when it is set). On the iPad and the iPhone `Reborn/` in
`sharedFolder()`, the app's documents, which the Files app shows under the program's name: the settings, the log and the
tracks are found there by the person too. On Android too: there `sharedFolder()` is the app's own folder in the storage a
computer sees over the cable, `Android/data/io.github.marekdovjak.su27flankerreborn/files/` (the system's own file
manager hides it from Android 11 on); without that storage SDL's preference path, inside the app. **Planned**: Symbian
a folder on the memory card (its backend, M8).

## Linux

What a desktop there needs to know of a program, for it has none inside (**tried** 2026-12-31 in containers, on no PC with
Linux: the package on Ubuntu 22.04 with X11 and a window manager, from the menu's entry over the folder's choice to a flight,
Alt+Enter and a picture in the clipboard; a window and the whole screen on Wayland by Weston):

- **Its name beside its sound**, in the system's mixer: `nameProgram`, called first by `programMain` (`src/app/Main.cpp`).
- **Its icon**: the window takes `icon.png` that lies beside the program (`showIconBeside`); without the file, or where the
  desktop takes none from a window (Wayland without `xdg-toplevel-icon`), it is the one of the menu's entry.
- **Which menu's entry is its**: the window's class (X11) and its application's id (Wayland) are the executable's name, SDL's
  own choice, so the entry is `su27-flanker-reborn.desktop` for the package's `su27-flanker-reborn` (`build.md` "The
  package").
- **The libraries**: SDL opens X11 or Wayland, the sound's server, udev and D-Bus when it runs; what is missing it does
  without, or `startVideo` fails with its reason.

## Traps

- **The Mac's window menus stop the loop**: while a menu of the window's frame is open AppKit runs its own loop inside
  `pollEvent`, so the program stands still, the flight with it. macOS opens one by itself when the pointer rests on the
  window's green button; a flight started with the pointer there (the window opens under it) stands until the mouse
  moves. A program started over SSH for a test may hang so: `kill -9` (its `SIGTERM` waits for the loop).
- SDL3's functions return `bool` (true on success), unlike SDL2's 0.
- SDL3's Windows clipboard (3.4.22) is not used for pictures: its conversion of `image/bmp` into `CF_DIB` returns the
  wrong handle, and of several MIME types it gives Windows only the first; hence `WindowsClipboard.cpp`.
- `SDL_GL_GetProcAddress` gives OpenGL 1.1's functions too on Windows (from `opengl32.dll`).
- SDL on Linux builds its OpenGL (GLX) part only with the system's GL headers (`GL/gl.h`, `GL/glx.h`), and its OpenGL
  ES part loads Mesa's `libEGL.so.1` and `libGLESv2.so.2` at run time: without them a window has no context
  ("SDL not configured with OpenGL/GLX support", "Could not initialize OpenGL / GLES library").
