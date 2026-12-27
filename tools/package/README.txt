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

It is fully compatible with the original, both ways: the original's missions
and recorded flights play here, your own old ones too; missions made here open
in the original's editor and fly in the original game; flights recorded here
play in it; and a player of the original can join your network game.

It opens in a menu: the game's missions to fly, its recorded flights to watch,
a mission editor, a flight with others on your home network, an encyclopedia
and the settings.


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
4. The menu comes. Its green button puts you straight into an aircraft: FIRST
   FLIGHT, later CONTINUE with the mission you flew last.
5. Escape ends a flight and the menu is back. QUIT ends the program.
@if mac
   Command+Q ends it too, also during a flight.
@end


The menu
--------

It is used with the mouse, or with the arrows, Enter and Escape (back), or with
a gamepad: its directions, A (cross) and B (circle, back).

  MISSIONS      Every mission in the folder of your game. Choose one, read its
                briefing at the right and press FLY; a double click flies it at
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

SHARE, beside a mission or a recording of your own and in the mission editor,
opens the system's own window for sharing: mail, messages, a device near by.
Below it are the devices of your home network: a press sends it straight there.
The other one needs this program with its menu open and "Take shared missions"
turned on in SETTINGS, GAME; it is asked before anything is kept.

@if windows
A mission (.MIS) or a recording (.TRK) you got: drop the file onto the menu's
window. It is looked at first, then you are asked whether to keep it.
@end
@if mac
A mission (.MIS) or a recording (.TRK) you got: drop the file onto the menu's
window, or open it with this program. It is looked at first, then you are asked
whether to keep it.
@end


The mission editor
------------------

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
  and deleted, also a single point of a flight's route.
- Every step can be taken back.
- SAVE asks for a name and keeps the mission as yours, under MINE. The game's
  own missions are never changed. SHARE sends the saved one to somebody else.
- FLY flies it at once, also when it is not saved. BACK TO THE EDITOR follows.


With others
-----------

Several players fly one mission over their home network, on Windows and Macs
alike. Each has this program and a game folder of its own. Give each player
another name: SETTINGS, GAME, Callsign.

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

The host's list has only the missions made for more players and says of each
whether you fly together or against each other. While the host is alone, its
picture says WAITING FOR A PLAYER; when somebody joins or leaves, it says who.

There is no pause and no faster time then, also with the window behind another.
When the host leaves, the flight ends for everybody. A player of the original
game can join or host as well (its network game over TCP/IP); join it by its
address, it does not appear by itself.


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
If an axis goes the wrong way, press its name at "Turned round" in SETTINGS,
CONTROLS; if it does another thing than it should, set joystick-axes in
reborn.ini (below).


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

SETTINGS in the menu has five pages. A change is kept at once and holds from the
next flight on.

  PICTURE   the picture at the start (modern, classic, classic smooth), full
            screen, the level of the graphics (choose a lower one when the
            motion is not smooth), the field of view
  GRAPHICS  each part of that level by itself: how far the ground and the
            objects reach, the detail of the models, smooth edges; the lights
            at night, a limit of pictures a second
  SOUND     modern, the original's or off; the volume
  CONTROLS  the gamepad, the joystick, the outside view by the mouse
  GAME      the folder of your game, your callsign, the recording of flights,
            missions taken from others on your home network, the mission
            editor's map seen with perspective or flat

The rest is in the program's folder.
@if windows
Paste this into Explorer's address bar to open it:

  %APPDATA%\Su27 Flanker Reborn\Reborn
@end
@if mac
In the Finder choose Go, Go to Folder and paste this to open it:

  ~/Library/Application Support/Su27 Flanker Reborn/Reborn
@end

- reborn.ini: all the settings, made at the first start, each with its
  explanation. Remove the # before a setting to change it. The most wanted of
  those the menu has not:
    classic-size     the classic pictures: height (fills the screen's height)
                     or whole (every pixel the same whole size)
    joystick-axes    the axes of the stick (across, along), the throttle and
                     the rudder: 0 1 2 3, or none for one that is missing
    mirrors          the cockpit's mirrors: on, off, or game (as the game is
                     set)
    side-marks       the markings on the aircraft: flags, or colours (your side
                     blue, the others red)
    menu-background  behind the menu: live (an aircraft on its runway) or calm
- missions: your own missions; the editor makes this folder, or you do.
- tracks: your recorded flights.
- Screenshots: the reports (Shift+F12).
- reborn.log: what the last run did, reborn.old.log the run before it. Please
  send them with a report of a problem.
- debrf.tmp: the last flight's debriefing, in the original's format.


What is not there yet
---------------------

- The network game over the internet; only a home network is tried.
- The original's videos and its help.


The source code
---------------

https://github.com/marekdovjak/su27-flanker-reborn
