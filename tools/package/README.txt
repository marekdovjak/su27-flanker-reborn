@if windows
Su-27 Flanker Reborn @VERSION@ for Windows
==========================================
@end
@if mac
Su-27 Flanker Reborn @VERSION@ for the Mac
==========================================
@end
@if linux
Su-27 Flanker Reborn @VERSION@ for Linux
========================================
@end
@if android
Su-27 Flanker Reborn @VERSION@ for Android
==========================================
@end

A new program that flies the missions of the flight simulator Su-27 Flanker
(Squadron Commander's Edition 1.5). It was written anew, to fly as the original
does; no code and no file of the original is in it. It is free, under the MIT
License (LICENSE.txt), and not affiliated with the original game's makers or
rights holders.

It is fully compatible with the original, both ways: the original's missions
and recorded flights play here, your own old ones too; missions made here open
in the original's editor and fly in the original game; flights recorded here
play in it when they are flown as it flies them (see SETTINGS, GAME below); and
a player of the original can join your network game.

It opens in a menu: the game's missions to fly, its recorded flights to watch,
a mission editor, a flight with others on your home network, an encyclopedia
and the settings.


What you need
-------------

@if windows-x64
- Windows 11, 64 bits. For a PC with an ARM processor (Snapdragon) there is
  the package windows-arm64.
@end
@if windows-arm64
- Windows 11 on an ARM processor (Snapdragon). This package was not tried on
  such a PC yet: please say how it goes. For a PC with an Intel or AMD
  processor there is the package windows-x64.
@end
@if windows
- A graphics driver with OpenGL 3.3.
- Your own Su-27 Flanker, Squadron Commander's Edition 1.5, installed in a
  folder of this computer. The game is not part of this package. Its files are
  only read; nothing is written into its folder.
@end
@if linux
- A PC with a 64-bit Intel or AMD processor and a system of 2022 or later:
  Ubuntu 22.04, Linux Mint 21, Debian 12, Fedora 36 or newer ones.
- A graphics driver with OpenGL 3.3 (what comes with the system is enough for
  AMD and Intel). It runs on Wayland and on X11.
- Your own Su-27 Flanker, Squadron Commander's Edition 1.5: its whole folder as
  it is installed on a PC with Windows. The game is not part of this package.
  Its files are only read; nothing is written into its folder.
@end
@if mac
- macOS 11 or later, Apple silicon or Intel.
- Your own Su-27 Flanker, Squadron Commander's Edition 1.5: its whole folder as
  it is installed on a PC with Windows, copied to this Mac. The game is not
  part of this package. Its files are only read; nothing is written into its
  folder.
@end
@if android
- A tablet or a phone with Android 7 or later and a 64-bit ARM processor. It
  was flown on one tablet; the phone's controls were tried in an emulator only.
- About 300 MB free.
- Your own Su-27 Flanker, Squadron Commander's Edition 1.5: its whole folder as
  it is installed on a PC with Windows. The game is not part of this package.
@end


How to start
------------

@if windows
1. Unzip the whole package anywhere.
2. Double-click Su-27 Flanker Reborn.exe. The program is not signed, so the
   first time Windows may say "Windows protected your PC": choose "More info",
   then "Run anyway".
   Where Windows 11's Smart App Control is on, it may block the program with
   no "Run anyway". It makes no exception for a single program; it can only be
   turned off for the whole PC (Windows Security, App & browser control),
   which leaves the PC less protected.
@end
@if linux
1. Unpack the whole package where it is to stay, for example into your home.
2. Open a terminal in its folder and run once
     ./add-to-menu.sh
   Su-27 Flanker Reborn is then among your applications, with its icon. Or
   start it from the terminal: ./su27-flanker-reborn
@end
@if mac
1. Unzip the package and move Su-27 Flanker Reborn where you like, for example
   into Applications.
2. Double-click it. The first time macOS says that it cannot check who made it
   and does not open it: close that message, open System Settings, Privacy &
   Security, and near its end choose "Open Anyway". (Before macOS 15: click it
   with Control held, choose Open, then Open again.)
@end
@if android
1. Copy the folder of your game from the PC into the device's Download folder:
   connect the device with a USB cable, choose "File transfer" on it and use
   Explorer. The whole folder, as it is, not only what is in it.
2. Get the .apk onto the device: download it there or copy it the same way.
   Tap it. The first time Android asks whether the application you opened it
   from (the browser, Files) may install applications: allow it and go back.
   Google's Play Protect may say that it has not seen this application yet:
   "Scan app" sends it to Google to be looked at; "More details", then
   "Install without scanning", installs it at once.
3. Open Flanker Reborn and choose the folder of your game in the window that
   comes. It is copied into the program's own; the one in Download may be
   deleted afterwards. Nothing of this is asked again.
4. The menu comes. Its green button puts you straight into an aircraft: FIRST
   FLIGHT, later CONTINUE with the mission you flew last.
5. The menu's button at the top left, or Android's "back", opens the flight's
   menu; END FLIGHT there ends the flight.

A newer version: tap its .apk, as the first time, and choose "Update". Do not
remove the old one before: the copy of your game, your settings, missions and
recordings stay only in an update. When you do remove it, Android asks whether
to keep the application's data (from Android 10 on).
@end
@if windows mac linux
3. The first time, choose the folder of your game, the one with FSIM.LBB and
   SU27.EXE in it. It is kept for the next time.
@end
@if mac
   macOS may ask whether the program may read that folder: allow it.
@end
@if linux
   When no window for choosing it comes, install the package zenity, or write
   the folder into reborn.ini ("Settings and files") as game = /its/path
@end
@if windows mac linux
4. The menu comes. Its green button puts you straight into an aircraft: FIRST
   FLIGHT, later CONTINUE with the mission you flew last.
5. Escape pauses a flight and shows a menu: the settings, END FLIGHT. After a
   flight the menu is back; its QUIT ends the program.
@end
@if mac
   Command+Q ends it too, also during a flight.
@end


The menu
--------

@if windows mac linux
It is used with the mouse, or with the arrows, Enter and Escape (back), or with
a gamepad: its directions, A (cross) and B (circle, back).
@end
@if android
It is used with the fingers, or with a gamepad: its directions, A (cross) and B
(circle, back). Android's "back" goes a page back.
@end

  MISSIONS      Every mission in the folder of your game. Choose one, read its
@if windows mac linux
                briefing at the right and press FLY; a double click flies it at
@end
@if android
                briefing at the right and press FLY; two quick taps fly it at
@end
                once. The buttons above show all of them, the training, the
                game's others or your own. Search finds a word of the name or
                of the file's name. NAME and TIME put the list in order.
                SHARE and DELETE are there for your own only; DELETE asks first.
  RECORDINGS    The game's recorded flights and your own: PLAY shows one again.
                SHARE and DELETE as at the missions.
  MISSION EDITOR  See "The mission editor".
  NETWORK GAME  See "With others".
  ENCYCLOPEDIA  The game's aircraft, ships, vehicles, weapons and buildings to
                look at from all sides, with what your game's own file says of
                them. INFO in the mission editor leads there too.
  SETTINGS      The picture, the sound, the controls and the game: see
                "Settings and files".

After a mission: FLY AGAIN, BACK TO THE MISSIONS, DEBRIEFING (how it ended,
your weapons and what they hit, the losses, the course in time) and, when the
flight was recorded, WATCH IT. A recording ends there too, with PLAY AGAIN. To
record your flights turn on "Record each flight" in SETTINGS, GAME.

Missions of your own (.MIS) lie in the folder missions of the program's folder
(see "Settings and files"): the editor makes it at the first SAVE, or make it
yourself and put missions there. The list has them under MINE.


Sharing
-------

@if windows mac android
SHARE, beside a mission or a recording of your own and in the mission editor,
opens the system's own window for sharing: mail, messages, a device near by.
Below it are the devices of your home network: a press sends it straight there.
@end
@if linux
SHARE, beside a mission or a recording of your own and in the mission editor,
shows the devices of your home network: a press sends it straight there.
@end
The other one needs this program with its menu open and "Take shared missions"
turned on in SETTINGS, GAME; it is asked before anything is kept.

@if windows linux
A mission (.MIS) or a recording (.TRK) you got: drop the file onto the menu's
window. It is looked at first, then you are asked whether to keep it.
@end
@if mac
A mission (.MIS) or a recording (.TRK) you got: drop the file onto the menu's
window, or open it with this program. It is looked at first, then you are asked
whether to keep it.
@end
@if android
A mission (.MIS) or a recording (.TRK) you got: open it with Flanker Reborn or
share it to it, from Files, the mail or the messages. It is looked at first,
then you are asked whether to keep it.
@end


The mission editor
------------------

@if android
The editor is on a tablet only; a phone's display is too small for it.

@end
MISSION EDITOR opens a new mission. To change one, choose it under MISSIONS and
press EDIT A COPY (one of your own also EDIT). Its flights, units and routes
lie on the map.

- AIRCRAFT, or ADD YOUR FLIGHT: click where the flight begins (on an airfield
  it takes off), then its route, then DONE. On an airfield the route ends with
  a landing.
- FLIGHT, WEAPONS and ROUTE at the right: the aircraft, their task and pilots,
  the weapons and the fuel, each point's action, height and speed.
- AIR DEF., SHIP, RADAR, OBJECT: choose one at the right, click on the map for
  each, then DONE. An OBJECT only stands there. TARGET marks what is to be
  attacked or defended.
- The time at the top: the time of day, the skills, how much your aircraft
  bears, its failures. WEATHER and BRIEFING beside it.
- A time: click its hours, minutes or seconds, then type them or press - and +.

- Drag the map to move it, turn the wheel to zoom (with fingers: one, two).
  From near it shows the houses, trees and bridges the flight has.
- Click a thing to select it. What is selected can be dragged, copied, pasted
  and deleted. A single point of a flight's route can be dragged and deleted;
  COPY then takes its whole flight.
- Every step can be taken back.
- SAVE asks for a name and keeps the mission as yours, under MINE. The game's
  own missions are never changed. SHARE sends the saved one to somebody else.
- FLY flies it at once, also when it is not saved. BACK TO THE EDITOR follows.


With others
-----------

@if windows mac linux
Several players fly one mission over their home network, on Windows, Macs and
Linux alike. Each has this program and a game folder of its own. Give each
player another name: SETTINGS, GAME, Callsign.
@end
@if android
Several players fly one mission over their home network, on PCs, Macs and here
alike. Each has this program and a game folder of its own. Give each player
another name: SETTINGS, GAME, Callsign.
@end

1. One player, the host, opens NETWORK GAME, then CHOOSE A MISSION and HOST:
   the flight begins at once.
2. Each of the others opens NETWORK GAME: the game appears under JOIN A GAME
   in a few seconds. Press it. The host has to be in its flight already; the
   others may come at any time of it.
   A game that does not appear is joined by its address: the host's is shown
   under HOST A GAME before its flight; type it and press JOIN.
@if windows
3. The first time, Windows asks whether the program may use the network. Allow
   it for the kind of network yours is: Windows often calls a home Wi-Fi
   "public". Without it nobody can join your game.
@end
@if mac
3. The first time, macOS may ask whether the program may find devices on your
   network: allow it.
@end
@if linux
3. Where the system has a firewall on, open UDP port 10325 in it for the game
   and 10326 for sharing. Without them nobody can join your game.
@end

The host's list has only the missions made for more players and says of each
whether you fly together or against each other. While the host is alone, its
picture says WAITING FOR A PLAYER; when somebody joins or leaves, it says who.

There is no pause and no faster time then, also with the window behind another.
When the host leaves, the flight ends for everybody. A player of the original
game can join or host as well (its network game over TCP/IP); join it by its
address, it does not appear by itself.


@if windows mac linux
Keys
----

The keys of the flight are the original's, by their place on a US keyboard.
SETTINGS, CONTROLS shows all of them and changes any. The most needed:

  Arrows              the stick (Down pulls the nose up)
  Z, X                the rudder
  R, D                the throttle, more and less (as the numpad's + and -)
  Page Up, Page Down  the throttle to its next step
  G, F, B, W          the gear, the flaps, the air brake, the wheel brakes
  A, H                the autopilot: holds the bank and pitch, the altitude
  1 to 6              the modes: navigation, beyond visual range, close
                      combat, air to ground, along the axis, helmet sight
  I, O                the radar, the EOS (the infrared sensor)
  , / ; .             the cursor: left, right, up, down
  Tab                 the lock
  Backspace           the next weapon; in navigation its next mode (the route,
                      the return, the landing)
  C                   the gun
  Space               the trigger
  Q, E                the decoys, the jammer
  Ctrl+E              eject
  S, Ctrl+A           pause, faster time (S again: normal)
  Escape              pause with a menu: the picture, the graphics, the sound,
                      the controls, the end of the flight
  Ctrl+Q              the end of the flight at once

@end
@if mac
On a MacBook's keyboard hold Command: 1 to 9 and 0 are then F1 to F10, - and =
are F11 and F12, the arrows up and down Page Up and Page Down. F1 to F12 are
also on the Touch Bar, where there is one, or with Fn held; Page Up and Page
Down also Fn with the arrows. Backspace is the key named delete.

@end
@if windows mac linux
The views, when the mission allows them:

  F1        the cockpit; the numpad looks round, 5 ahead, * the padlock
  F2        the aircraft from outside (F2 again: the next one). Turn it with
            the numpad's 4 6 8 2, nearer and farther with its * and /; without
            a numpad with , / ; . and = - (in the modern picture); or drag the
            mouse and use its wheel
  F3, F4    the tower, the ground units
  F5, F7    follow a weapon let go
  F6, F8    the chase view, the ships
  F9        in the outside views: the next target
  F10, F11  the map, the clock

@end
@if windows linux
Without a numpad hold Alt: the digits of the top row are the numpad's, the
arrows its 4 6 8 2, = and - its + and - (the throttle), / its / and P its *.
@end
@if mac
Without a numpad hold Option: the digits of the top row are the numpad's, the
arrows its 4 6 8 2, = and - its + and - (the throttle), / its / and P its *.
@end
@if windows mac linux

This program's own:

  F12               the picture: modern, classic flat (the original's), classic
                    smooth (the original's with OpenGL)
  U                 the modern picture's settings over the flight: each change
                    is seen at once. The flight waits meanwhile (not with
                    other players). U again or Escape closes them.
                    Also in Escape's menu, with the picture and the sound
@end
@if windows linux
  Alt+Enter         fullscreen or a window
@end
@if mac
  Option+Enter      fullscreen or a window
@end
@if windows mac linux
  Ctrl+S            the sound: with the engine, without it, off
@end
@if windows
  PrtScn, Shift+F12 a report: pictures of this moment, into the folder
                    Screenshots (below). Windows may keep PrtScn for itself;
                    Shift+F12 always works.
@end
@if mac linux
  Shift+F12         a report: pictures of this moment, into the folder
                    Screenshots (below)
@end
@if windows mac linux


Joystick
--------

A joystick that is connected flies the aircraft, several of them together. The
buttons 1 to 4 are the trigger, the next weapon, the gun and the air brake, the
hat looks round. Ctrl+C centres the stick where it is.

SETTINGS, CONTROLS has every function with its key and its joystick's button or
axis:
- Press a cell, then the key, the button or the hat, or move the axis.
- TUNE beside an axis: its dead zone, curve, range and reverse. The original
  squares the stick and the rudder: finer near the middle. "Squared, as the
  original does" turned off makes that axis straight.
- What is taken from another function is said under the table.


@end
@if android
The controls
------------

The stick is under your right thumb, everything else under the left one.

  The ring at the right   the stick: the finger down pulls the nose up; let go
                          it is in the middle
  The throttle, left      moves with the finger and stays. Push past its stop
                          for the afterburner
  The rudder              slide aside; let go it is in the middle
  FIRE, GUN, WPN          the trigger, the gun, the next weapon
  LOCK, TARGET, DECOY     the lock, the next target, the decoys
  RADAR, EOS              the radar, the infrared sensor: a fighting mode
                          begins with its sensor off
  GEAR, FLAPS, AIR BRAKE, WHEELS, AUTOPILOT
                          as they say; WHEELS brakes while it is held. On a
                          phone some of these are in the menu
  The top row             the menu, the modes, the view, the pause (with the
                          settings and END FLIGHT)

- A tap on the HUD's glass opens the modes as large buttons: navigation, beyond
  visual range, close combat, air to ground, along the axis, helmet sight.
- Drag the upper half of the picture to look round; two quick taps look ahead.
- The view's button: a tap for the aircraft from outside and back, held for the
  list of all views, the map and the clock. Outside one finger turns the view,
  two zoom it.
- The menu: END FLIGHT, PICTURE (modern, classic flat, classic smooth),
  GRAPHICS (the modern picture's settings over the flight, each change seen at
  once), SOUND, TIME (faster), JAMMER, EJECT (hold it two seconds).

A keyboard flies it too, by the original's keys: see the README of the package
for Windows.


@end
Gamepad
-------

A gamepad that is connected (Xbox, PlayStation or alike) flies the aircraft:

  Left stick          the stick (down pulls the nose up); pressed: the gun
  Right stick         looks round, in the outside view turns it; pressed: ahead
  LB, RB (L1, R1)     the rudder
  RT, LT (R2, L2)     the throttle, more and less; it stays when let go
  A (cross)           the trigger
  B (circle)          the decoys
  X (square)          the lock
  Y (triangle)        the next weapon
  Up, Down            the next fighting mode, the navigation
  Left, Right         the next target, the radar or the EOS on and off
  View, Menu          the outside view and back, the pause

At full power hold RT pulled for the afterburner. The gear, the flaps and the
@if windows mac linux
brakes are on the keyboard, or on a button you choose in SETTINGS, CONTROLS. The
gamepad is new and was tried only with a
@end
@if android
brakes are on the picture. The gamepad is new and was tried only with a
@end
simulated one: please say what is wrong with yours.


Settings and files
------------------

SETTINGS in the menu has five pages. A change is kept at once and holds from the
next flight on.

  PICTURE   the picture at the start (modern, classic, classic smooth), full
            screen, the field of view
  GRAPHICS  how far the ground and the objects reach, the detail of the
            models, smooth edges (when the motion is not smooth, turn down the
            objects' reach and the smooth edges first); the light on the
            hills, the look of the sea, soft smoke, explosions, engine flames
            and clouds, shadows on the shape of the ground, the lights at
            night, a limit of pictures a second (60 unless you change it).
            This page opens in a flight too
  SOUND     modern, the original's or off; the volume
@if windows mac linux
  CONTROLS  every key, joystick button and axis; the gamepad, the outside view
            by the mouse
@end
@if android
  CONTROLS  the gamepad, the outside view by a finger
@end
  GAME      the folder of your game, your callsign, the recording of flights,
            missions taken from others on your home network, the mission
            editor's map seen with perspective or flat, "Fix the original's
            bugs" (in aiming, missiles, AI and air defence). It is on; off,
            the flight has them as the original does. A flight recorded with
            it on plays right in this program only. For a recording that the
            original game plays too, turn it off and write object-detail =
            game into reborn.ini: a flight from the menu otherwise has every
            house and tree of the map, whatever the game's own setting

The rest is in the program's folder.
@if windows
Paste this into Explorer's address bar to open it:

  %APPDATA%\Su27 Flanker Reborn\Reborn
@end
@if linux
It is, unless XDG_DATA_HOME names another place:

  ~/.local/share/Su27 Flanker Reborn/Reborn
@end
@if mac
In the Finder choose Go, Go to Folder and paste this to open it:

  ~/Library/Application Support/Su27 Flanker Reborn/Reborn
@end
@if android
A computer connected with a USB cable sees it in the device's storage as:

  Android/data/io.github.marekdovjak.su27flankerreborn/files/Reborn
@end

- reborn.ini: all the settings, made at the first start, each with its
  explanation. Remove the # before a setting to change it. The most wanted of
  those the menu has not:
    classic-size     the classic pictures: height (fills the screen's height)
                     or whole (every pixel the same whole size)
    mirrors          the cockpit's mirrors: on, off, or game (as the game is
                     set)
    side-marks       the markings on the aircraft: flags, or colours (your side
                     blue, the others red)
    menu-background  behind the menu: live (an aircraft on its runway) or calm
@if windows mac linux
- controls.ini: the keys, joysticks and gamepads as you assigned them.
@end
- missions: your own missions; the editor makes this folder, or you do.
- tracks: your recorded flights.
@if windows mac linux
- Screenshots: the reports (Shift+F12).
@end
- reborn.log: what the last run did, reborn.old.log the run before it. Please
  send them with a report of a problem.
- debrf.tmp: the last flight's debriefing, in the original's format.


What is not there yet
---------------------

- The network game over the internet; only a home network is tried.
@if android
- The network game was not tried on Android yet.
@end
- The original's videos and its help.


The source code
---------------

https://github.com/marekdovjak/su27-flanker-reborn
