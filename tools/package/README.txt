Su-27 Flanker Reborn @VERSION@ for Windows
==========================================

A new program that flies the missions of the flight simulator Su-27 Flanker
(Squadron Commander's Edition 1.5). It was written anew, to fly as the original
does; no code and no file of the original is in it. It is free, under the MIT
License (LICENSE.txt), and not affiliated with the original game's makers or
rights holders.

This is the first version: a window in which you choose a mission or a track,
and fly it. Nothing else yet (see "What is not there yet").


What you need
-------------

- Windows 11, 64 bits.
- A graphics driver with OpenGL 3.3.
- Your own Su-27 Flanker, Squadron Commander's Edition 1.5, installed in a
  folder of this computer. The game is not part of this package. Its files are
  only read; nothing is written into its folder.


How to start
------------

1. Unzip the whole package anywhere.
2. Double-click reborn.exe. Windows may warn of an unknown publisher:
   choose "More info", then "Run anyway".
3. The first time, choose the folder of your game, the one with FSIM.LBB and
   SU27.EXE in it. It is kept for the next time.
4. Choose what to fly: a mission (.MIS), which you fly yourself, or a track
   (.TRK), a recorded flight that you watch. The game's own are in its folder
   MISSION.
5. After the flight you choose again. Cancel ends the program.


Keys
----

The keys of the flight are the original's, by their place on a US keyboard. The
most needed:

  Arrows              the stick (Down pulls the nose up)
  Z, X                the rudder
  Numpad + and -      the throttle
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

The views, when the mission allows them:

  F1        the cockpit; the numpad looks round, 5 ahead
  F2        the aircraft from outside (F2 again: the next one). Turn it with
            the numpad's 4 6 8 2, nearer and farther with its * and /; without
            a numpad with , / ; . and = - (in the modern picture); or drag the
            mouse and use its wheel
  F3, F4    the tower, the ground units
  F5, F7    follow a weapon let go
  F6, F8    the chase view, the ships
  F9        in the outside views: the next target
  F10, F11  the map, the clock

This program's own:

  F12               the picture: modern, classic flat (the original's), classic
                    smooth (the original's with OpenGL)
  Alt+Enter         fullscreen or a window
  Ctrl+S            the sound: with the engine, without it, off
  PrtScn, Shift+F12 a report: pictures of this moment, into the folder
                    Screenshots (below). Windows may keep PrtScn for itself;
                    Shift+F12 always works.


Joystick
--------

A joystick that is connected flies the aircraft. Ctrl+C centres it where it is.
If an axis does another thing than it should, set joystick-axes in reborn.ini;
if it goes the wrong way, joystick-invert.


Settings and files
------------------

Paste this into Explorer's address bar to open the program's folder:

  %APPDATA%\Su27 Flanker Reborn\Reborn

- reborn.ini: the settings, made at the first flight, each with its
  explanation. Remove the # before a setting to change it. The most wanted:
    fullscreen     on or off at the start
    renderer       the picture at the start: modern, classic, classic-smooth
    classic-size   the classic pictures: height (fills the screen's height) or
                   whole (every pixel the same whole size)
    joystick-axes  the axes of the stick (across, along), the throttle and the
                   rudder: 0 1 2 3, or none for one that is missing
    mirrors        the cockpit's mirrors: on, off, or game (as the game is set)
    side-marks     the markings on the aircraft: flags, or colours (your side
                   blue, the others red)
    sound          modern, original or off
- reborn.log: what the last run did. Please send it with a report of a problem.
- Screenshots: the reports (PrtScn, Shift+F12).
- debrf.tmp: the last flight's debriefing, in the original's format.


What is not there yet
---------------------

- The original's menu, its mission editor and its debriefing screen.
- The network game.
- The original's videos and its help.


The source code
---------------

https://github.com/marekdovjak/su27-flanker-reborn
