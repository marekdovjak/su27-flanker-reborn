@if windows
Su-27 Flanker Reborn @VERSION@ for Windows
==========================================
@end
@if mac
Su-27 Flanker Reborn @VERSION@ for the Mac
==========================================
@end

A new program that flies the missions of the flight simulator Su-27 Flanker
(Squadron Commander's Edition 1.5). It was written anew, to fly as the original
does; no code and no file of the original is in it. It is free, under the MIT
License (LICENSE.txt), and not affiliated with the original game's makers or
rights holders.

A window asks for a mission or a track, and you fly it, alone or with others on
your home network. There is no menu yet (see "What is not there yet").


What you need
-------------

@if windows
- Windows 11, 64 bits.
- A graphics driver with OpenGL 3.3.
- Your own Su-27 Flanker, Squadron Commander's Edition 1.5, installed in a
  folder of this computer. The game is not part of this package. Its files are
  only read; nothing is written into its folder.
@end
@if mac
- macOS 11 or later, Apple silicon or Intel.
- Your own Su-27 Flanker, Squadron Commander's Edition 1.5: its whole folder as
  it is installed on a PC with Windows, copied to this Mac. The game is not
  part of this package. Its files are only read; nothing is written into its
  folder.
@end


How to start
------------

@if windows
1. Unzip the whole package anywhere.
2. Double-click reborn.exe. Windows may warn of an unknown publisher:
   choose "More info", then "Run anyway".
@end
@if mac
1. Unzip the package and move Su-27 Flanker Reborn where you like, for example
   into Applications.
2. Double-click it. The first time macOS says that it cannot check who made it
   and does not open it: close that message, open System Settings, Privacy &
   Security, and near its end choose "Open Anyway". (Before macOS 15: click it
   with Control held, choose Open, then Open again.)
@end
3. The first time, choose the folder of your game, the one with FSIM.LBB and
   SU27.EXE in it. It is kept for the next time.
@if mac
   macOS may ask whether the program may read that folder: allow it.
@end
4. Choose "Fly alone" (or see "With others"), then what to fly: a mission
   (.MIS), which you fly yourself, or a track (.TRK), a recorded flight that
   you watch. The game's own are in its folder MISSION.
@if windows
5. After the flight you choose again. Cancel ends the program.
@end
@if mac
5. After the flight you choose again. Cancel ends the program, and so does
   Command+Q during a flight.
@end


With others
-----------

Several players fly one mission over their home network, on Windows and Macs
alike. Each has this program and a game folder of its own.

1. One player, the host, chooses "Host a game" and a mission made for more
   players: the game's NC_ missions are flown together, the NO_ ones against
   each other.
2. The others type the address that the host's first window shows ("The others
   join this one at") and choose "Join". They may come at any time.
@if windows
3. The first time, Windows asks whether the program may use the network. Allow
   it for the kind of network yours is: Windows often calls a home Wi-Fi
   "public". Without it nobody can join your game.
@end
@if mac
3. The first time, macOS may ask whether the program may find devices on your
   network: allow it.
@end

There is no pause and no faster time then, also with the window behind another.
When the host leaves, the flight ends for everybody. A player of the original
game can join or host as well (its network game over TCP/IP).


Keys
----

The keys of the flight are the original's, by their place on a US keyboard. The
most needed:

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
  Escape, Ctrl+Q      the end of the flight

@if mac
On a MacBook's keyboard hold Command: 1 to 9 and 0 are then F1 to F10, - and =
are F11 and F12, the arrows up and down Page Up and Page Down. F1 to F12 are
also on the Touch Bar, where there is one, or with Fn held; Page Up and Page
Down also Fn with the arrows. Backspace is the key named delete.

@end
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

@if windows
Without a numpad hold Alt: the digits of the top row are the numpad's, the
arrows its 4 6 8 2, = and - its + and - (the throttle), / its / and P its *.
@end
@if mac
Without a numpad hold Option: the digits of the top row are the numpad's, the
arrows its 4 6 8 2, = and - its + and - (the throttle), / its / and P its *.
@end

This program's own:

  F12               the picture: modern, classic flat (the original's), classic
                    smooth (the original's with OpenGL)
@if windows
  Alt+Enter         fullscreen or a window
@end
@if mac
  Option+Enter      fullscreen or a window
@end
  Ctrl+S            the sound: with the engine, without it, off
@if windows
  PrtScn, Shift+F12 a report: pictures of this moment, into the folder
                    Screenshots (below). Windows may keep PrtScn for itself;
                    Shift+F12 always works.
@end
@if mac
  Shift+F12         a report: pictures of this moment, into the folder
                    Screenshots (below)
@end


Joystick
--------

A joystick that is connected flies the aircraft. Ctrl+C centres it where it is.
If an axis does another thing than it should, set joystick-axes in reborn.ini;
if it goes the wrong way, joystick-invert.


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
brakes are on the keyboard. The gamepad is new and was tried only with a
simulated one: please say what is wrong with yours.


Settings and files
------------------

@if windows
Paste this into Explorer's address bar to open the program's folder:

  %APPDATA%\Su27 Flanker Reborn\Reborn
@end
@if mac
In the Finder choose Go, Go to Folder and paste this to open the program's
folder:

  ~/Library/Application Support/Su27 Flanker Reborn/Reborn
@end

- reborn.ini: the settings, made at the first flight, each with its
  explanation. Remove the # before a setting to change it. The most wanted:
    fullscreen     on or off at the start
    renderer       the picture at the start: modern, classic, classic-smooth
    classic-size   the classic pictures: height (fills the screen's height) or
                   whole (every pixel the same whole size)
    joystick-axes  the axes of the stick (across, along), the throttle and the
                   rudder: 0 1 2 3, or none for one that is missing
    gamepad        on, or joystick (read as a joystick, by its axes)
    mirrors        the cockpit's mirrors: on, off, or game (as the game is set)
    side-marks     the markings on the aircraft: flags, or colours (your side
                   blue, the others red)
    sound          modern, original or off
- reborn.log: what the last run did. Please send it with a report of a problem.
- Screenshots: the reports (Shift+F12).
- debrf.tmp: the last flight's debriefing, in the original's format.


What is not there yet
---------------------

- The original's menu, its mission editor and its debriefing screen.
- The network game over the internet; only a home network is tried.
- The original's videos and its help.


The source code
---------------

https://github.com/marekdovjak/su27-flanker-reborn
