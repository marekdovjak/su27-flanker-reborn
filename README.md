# Su-27 Flanker Reborn

An open reimplementation of the flight simulator **Su-27 Flanker** (SSI / Eagle Dynamics, 1995; *Squadron
Commanders Edition* 1.5, 1997): the simulator and the mission editor in one application, written anew.

The goal is the original's behaviour: the same flight model, the same missions, the same feel. It is built on what is
known about how the original works. No code of the original program is in this repository.

**Status: the first version, for Windows 11.** The simulator stands: choose one of the original's missions and fly it,
or watch one of its tracks. The player's aircraft with its cockpit, avionics and weapons, the computer's aircraft, the
ground units and ships, the sound, a joystick; drawn in a modern picture or in the original's own two (F12). There is no
menu, no mission editor and no network game yet: a window asks for the mission. What to do and the keys:
[the package's README.txt](tools/package/README.txt).

Building on Windows (Visual Studio 2022 or later with C++):

```
tools\msvc.cmd cmake --preset windows-msvc-x64
tools\msvc.cmd cmake --build --preset windows-msvc-x64-release
```

`tools/package.sh` (Git Bash) makes the zip for a player.

## The game's data

The game is not part of this repository. You need your own *Squadron Commander's Edition* 1.5, installed: the
application reads the terrain, the models, the missions and the aircraft's data from your installation.

## Platforms

Windows first. Later macOS, iOS and iPadOS, and, for old times' sake, Symbian (Nokia Belle: E7, N8, 808).

## Related

- [su27-flanker-sce-remastered](https://github.com/marekdovjak/su27-flanker-sce-remastered): makes the original
  game run on Windows 11 without changing its files.

## Rights

*Su-27 Flanker* and its data belong to their rights holders. This project is not affiliated with them or endorsed by
them. The code of this repository is under the [MIT License](LICENSE).
