# Su-27 Flanker Reborn

An open reimplementation of the flight simulator **Su-27 Flanker** (SSI / Eagle Dynamics, 1995; *Squadron
Commander's Edition* 1.5, 1997), written anew: the simulator, its menu and a mission editor.

The goal is the original's behaviour: the same flight model, the same missions, the same feel. It is built on what is
known about how the original works. No code of the original program is in this repository.

**Fully compatible with the original 1.5, both ways:**

- Every mission and every recorded flight of the original's game folder plays here, and so do your own old ones.
- A mission made or changed in this program's editor opens in the original's editor and flies in the original game. Both
  programs fly it the same, step by step.
- A flight recorded here plays in the original when it was flown as the original flies: with "Fix the original's bugs"
  off and `object-detail = game` in `reborn.ini` (as flown from the menu it has the bugs fixed and every object of the
  map, and plays right in this program).
- A player of the original game can join your network game, or host it.
- The game's folder is only read, so your original stays as it is.

The same flight in two pictures: the original's own 640 x 480 look, and a modern one at your display's resolution. One key (F12) switches between them, at any moment of the flight.

**[Watch the video](https://youtu.be/h3CC8qD9UbE)** (5 minutes): one mission from the take-off to the landing, the two
pictures compared.

![The aircraft from outside, over the land](docs/pictures/over-the-land.png)

**Status: version 0.6.0, for Windows 11, macOS and Linux.** Choose one of the original's missions in the menu, or make your own
on the map, and fly it, alone or with others on your home network, or watch one of the recorded flights: the player's
aircraft with its cockpit, avionics and weapons, the computer's aircraft, the ground units and ships, the sound, a
joystick or a gamepad.

## What is better than the original

- The picture at your window's own resolution and shape; the original's is 640 x 480. In a wide window the cockpit
  goes on to the sides.
- Smooth motion: 60 pictures a second, or as many as your display shows when you set it so; the original draws at most
  32 a second.
- Smooth edges, and near things always hide far ones (antialiasing, a depth buffer).
- The ground, the towns and the aircraft drawn in detail much farther away, under a sky without visible bands.
- Light on the hills, and a sea with the sky and the sun in it; each as strong as you like, or off.
- Soft smoke, explosions, engine flames and clouds, and shadows that follow the shape of the ground; each soft, strong
  or off.
- At night small round lamps seen from far, and stars.
- The HUD, the cockpit's needles and the texts sharp at any size, the mirrors at the window's resolution.
- The outside view turned and zoomed smoothly by the keys, and by the mouse too; the original's moves in steps.
- The sound mixed at your sound card's quality.
- A program for Windows 11 (64 bits), the Mac and Linux, with a joystick or a gamepad; no emulator, no patched game.
- Every function on the key, the joystick's button, hat or axis you choose, with several joysticks at once.
- The original's own picture one key away (F12), and the same flight in both.
- The known bugs of the original's simulation fixed (SETTINGS, GAME); turn the switch off and the flight has them
  as the original does.
- One mission flown by several players on a home network, together or against each other; one of them may even fly the
  original game.
- A mission editor on the game's own terrain seen from above, with every step taken back, and the mission flown at once.
- Open source (MIT).

Not there yet: the network game over the internet (only a home network is tried), and the original's videos and its
help.

## Fly it

You need **your own *Squadron Commander's Edition* 1.5**, installed in a folder of your computer (for a Mac or Linux: that
folder copied from a PC with Windows). The game is not part of this project; its files are only read.

**Windows 11** (64 bits, a graphics driver with OpenGL 3.3):

1. Take the `windows-x64` zip from [the releases](https://github.com/marekdovjak/su27-flanker-reborn/releases) and
   unzip it anywhere. For a PC with an ARM processor (Snapdragon) there is the `windows-arm64` zip, not tried on one yet.
2. Start `Su-27 Flanker Reborn.exe`. The program is not signed, so the first time Windows may say "Windows protected
   your PC": press "More info", then "Run anyway".
   - To not see that at all: before you unzip it, click the zip with the right button, choose Properties, tick "Unblock"
     and press OK.
   - Where Windows 11's Smart App Control is on, it may block the program with no "Run anyway". It makes no exception
     for a single program; it can only be turned off for the whole PC (Windows Security, App & browser control), which
     leaves the PC less protected.

**A Mac** (macOS 11 or later, Apple silicon or Intel):

1. Take the `macos` zip from [the releases](https://github.com/marekdovjak/su27-flanker-reborn/releases), unzip it and
   move the application where you like.
2. Open it. The first time macOS does not know who made it and refuses: System Settings, Privacy & Security, "Open
   Anyway".

**Linux** (a 64-bit Intel or AMD processor, a graphics driver with OpenGL 3.3; Ubuntu 22.04, Linux Mint 21, Debian 12,
Fedora 36 or a newer system). So far it was tried in containers and in WSL only, not on a PC with Linux:

1. Take the `linux-x64` package from [the releases](https://github.com/marekdovjak/su27-flanker-reborn/releases) and
   unpack it where it is to stay.
2. Start `./su27-flanker-reborn` in its folder. `./add-to-menu.sh`, run once, puts it among your applications.

Then choose the folder of your game (the one with `FSIM.LBB` and `SU27.EXE`), and the menu comes. Its green button puts
you straight into an aircraft; MISSIONS has every mission of your game with its briefing, RECORDINGS the recorded
flights, the game's and your own. Behind it stands an aircraft on its runway, at the time of your clock:

![The menu: the first flight, the missions, the recordings, the mission editor, the network game, the encyclopedia and the settings beside an aircraft on its runway](docs/pictures/menu.png)

After a flight DEBRIEFING tells how it ended: your weapons and what they hit, the losses of both sides, the course in
time. ENCYCLOPEDIA shows the game's aircraft, ships, vehicles and weapons from all sides, with what your game's own file
says of them.

**A mission for a friend**: SHARE beside your own missions and recordings, and in the mission editor, opens your system's
own window for sharing: mail, messages, AirDrop, a device near by. A mission or a recording you get is dropped onto the
menu's window, or on a Mac opened with the program; it asks whether to keep it. SHARE also sends it straight to a device
on your home network, when "Take shared missions" is on there (SETTINGS, GAME).

On Windows and on a Mac the picture is the same, here from outside (F2):

| ![Over a town](docs/pictures/over-the-town.png) | ![Over a base](docs/pictures/over-the-base.png) |
|---|---|
| ![On the runway in the evening](docs/pictures/on-the-runway.png) | ![A group at dawn](docs/pictures/at-dawn.png) |

**The mission editor**: press MISSION EDITOR for a new mission, or choose one under MISSIONS and press EDIT A COPY. Put
flights on the map, from an airfield or in the air, click out their routes and choose the aircraft, their task, pilots,
weapons and fuel. Add air defence, ships, radars, vehicles and targets, set the time, the weather and your aircraft's
failures and write the briefing. Seen from near, the map has the houses, trees and bridges the flight has. What you put
there can be moved, copied and deleted, each step taken back, the mission saved as your own and flown straight from the
editor. The game's own missions stay as they are. The files are the original's: what you make here opens and flies there
too.

![The mission editor: a flight's route from its airfield over the Crimea and back, air defence, ships and another flight on the map, the chosen point's action, height and speed at the right](docs/pictures/editor-route.png)

![The mission editor near an airfield: the weapons and the fuel of the flight on its runway](docs/pictures/editor-weapons.png)

**With others on your home network**: NETWORK GAME in the menu. One player hosts and chooses a mission made for two or
more; the list says of each whether you fly together or against each other. Once the host is in its flight, the others
see the game under JOIN A GAME and press it; one that does not appear is joined by the host's address. While the host
is alone, its picture says WAITING FOR A PLAYER; when somebody joins or leaves, it says who. Each needs a game folder
of its own. The first time Windows asks whether the program may use the network: allow it for the kind of network yours
is (Settings, Network & internet: Windows often calls a home Wi-Fi "public").

The keys are the original's. The ones to try first:

| Key | |
|---|---|
| F12 | the picture: modern, the original's, the original's with OpenGL |
| U | the modern picture's settings, seen as you change them (the flight waits) |
| F1, F2 | the cockpit, the aircraft from outside |
| the mouse and its wheel in F2, or `,` `/` `;` `.` and `=` `-` | turn the outside view, nearer and farther (in the modern picture) |
| F3 to F11 | the tower, the ground units, weapons, the chase view, ships, the map, the clock |
| Alt+Enter | fullscreen |
| S, Ctrl+A | pause, faster time |
| Escape | pause with a menu: the picture, the graphics, the sound, the controls, the end of the flight |
| Ctrl+Q | the end of the flight at once |

On a Mac: Command with a digit of the top row is F1 to F10, with `-` and `=` F11 and F12; Option+Enter is fullscreen.
On any keyboard R and D are the throttle, more and less.

SETTINGS, CONTROLS shows every function and gives it to another key, a joystick's button, hat or axis (several joysticks
at once; an axis with its dead zone, curve and range, squared as in the original or straight).

All the keys, the joystick, the gamepad and the settings:
[the package's README.txt](tools/package/README.txt).

## Build it

On Windows with Visual Studio 2022 or later (C++):

```
tools\msvc.cmd cmake --preset windows-msvc-x64
tools\msvc.cmd cmake --build --preset windows-msvc-x64-release
```

On a Mac with Xcode, CMake and Ninja:

```
cmake --preset macos
cmake --build --preset macos-release
```

On Linux with GCC 13, CMake 3.28, Ninja and [SDL3's development packages](tools/linux/Dockerfile):

```
cmake --preset linux
cmake --build --preset linux-release
```

`tools/package.sh`, `tools/package-mac.sh` and `tools/package-linux.sh` (Git Bash on Windows) make the packages for a player. How the program is made
and how its flight is compared with the original's: [the docs](.claude/docs/architecture.md),
[the verification](.claude/docs/verification.md).

## The game's data

The program reads the terrain, the models, the missions and the aircraft's data from your installed game, so nothing of
the game is in this repository or in the zips, and nothing works without your own copy. The pictures on this page were
drawn by this program from such a copy.

## Related

- [su27-flanker-sce-remastered](https://github.com/marekdovjak/su27-flanker-sce-remastered): makes the original
  game run on Windows 11 without changing its files.

## Rights

*Su-27 Flanker* and its data belong to their rights holders. This project is not affiliated with them or endorsed by
them. The code of this repository is under the [MIT License](LICENSE).
