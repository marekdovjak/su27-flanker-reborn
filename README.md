# Su-27 Flanker Reborn

An open reimplementation of the flight simulator **Su-27 Flanker** (SSI / Eagle Dynamics, 1995; *Squadron
Commander's Edition* 1.5, 1997), written anew: the simulator now, the menu and the mission editor later.

The goal is the original's behaviour: the same flight model, the same missions, the same feel. It is built on what is
known about how the original works. No code of the original program is in this repository.

The same flight in two pictures: the original's own 640 x 480 look, and a modern one at your display's resolution and
refresh rate. One key (F12) switches between them, at any moment of the flight.

**[Watch the video](https://youtu.be/h3CC8qD9UbE)** (5 minutes): one mission from the take-off to the landing, the two
pictures compared.

**Status: the first version, for Windows 11.** Choose one of the original's missions and fly it, or watch one of its
recorded flights: the player's aircraft with its cockpit, avionics and weapons, the computer's aircraft, the ground
units and ships, the sound, a joystick.

## What is better than the original

- The picture at your window's own resolution and shape; the original's is 640 x 480. In a wide window the cockpit
  goes on to the sides.
- Smooth motion: a new picture at every refresh of your display; the original draws at most 32 a second.
- Smooth edges, and near things always hide far ones (antialiasing, a depth buffer).
- The ground, the towns and the aircraft drawn in detail much farther away, under a sky without visible bands.
- The HUD, the cockpit's needles and the texts sharp at any size, the mirrors at the window's resolution.
- The outside view turned and zoomed smoothly by the keys, and by the mouse too; the original's moves in steps.
- The sound mixed at your sound card's quality.
- A program for Windows 11, 64 bits, with a joystick; no emulator, no patched game.
- The original's own picture one key away (F12), and the same flight in both.
- Open source (MIT).

Not there yet: the menu, the mission editor and the network game. A window asks for the mission.

## Fly it

You need Windows 11 (64 bits), a graphics driver with OpenGL 3.3, and **your own *Squadron Commander's Edition* 1.5**,
installed in a folder of your computer. The game is not part of this project; its files are only read.

1. Take the zip from [the releases](https://github.com/marekdovjak/su27-flanker-reborn/releases) and unzip it anywhere.
2. Start `reborn.exe`. Windows may warn of an unknown publisher: "More info", then "Run anyway".
3. Choose the folder of your game (the one with `FSIM.LBB` and `SU27.EXE`), then a mission (`.MIS`) to fly or a track
   (`.TRK`) to watch.

The keys are the original's. The ones to try first:

| Key | |
|---|---|
| F12 | the picture: modern, the original's, the original's with OpenGL |
| F1, F2 | the cockpit, the aircraft from outside |
| the mouse and its wheel in F2, or `,` `/` `;` `.` and `=` `-` | turn the outside view, nearer and farther (in the modern picture) |
| F3 to F11 | the tower, the ground units, weapons, the chase view, ships, the map, the clock |
| Alt+Enter | fullscreen |
| S, Ctrl+A | pause, faster time |
| Escape | the end of the flight |

All the keys, the joystick and the settings: [the package's README.txt](tools/package/README.txt).

## Build it

On Windows with Visual Studio 2022 or later (C++):

```
tools\msvc.cmd cmake --preset windows-msvc-x64
tools\msvc.cmd cmake --build --preset windows-msvc-x64-release
```

`tools/package.sh` (Git Bash) makes the zip for a player. How the program is made and how its flight is compared with the
original's: [the docs](.claude/docs/architecture.md), [the verification](.claude/docs/verification.md).

## The game's data

The program reads the terrain, the models, the missions and the aircraft's data from your installed game, so nothing of
the game is in this repository or in the zip, and nothing works without your own copy.

## Platforms

Windows first. Later macOS, iOS and iPadOS, and, for old times' sake, Symbian (Nokia Belle: E7, N8, 808).

## Related

- [su27-flanker-sce-remastered](https://github.com/marekdovjak/su27-flanker-sce-remastered): makes the original
  game run on Windows 11 without changing its files.

## Rights

*Su-27 Flanker* and its data belong to their rights holders. This project is not affiliated with them or endorsed by
them. The code of this repository is under the [MIT License](LICENSE).
