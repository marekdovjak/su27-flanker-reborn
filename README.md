# Su-27 Flanker Reborn

An open reimplementation of the flight simulator **Su-27 Flanker** (SSI / Eagle Dynamics, 1995; *Squadron
Commanders Edition* 1.5, 1997): the simulator and the mission editor in one application, written anew.

The goal is the original's behaviour: the same flight model, the same missions, the same feel. It is built on what is
known about how the original works. No code of the original program is in this repository.

**Status: the skeleton.** The build stands (CMake, Windows with MSVC); the simulator itself is not written yet.

Building on Windows (Visual Studio 2022 or later with C++):

```
tools\msvc.cmd cmake --preset windows-msvc-x64
tools\msvc.cmd cmake --build --preset windows-msvc-x64-release
```

## The game's data

The game is not part of this repository. You need your own original CD: the application reads the terrain, the
models, the missions and the aircraft's data from your installation.

## Platforms

Windows first. Later macOS, iOS and iPadOS, and, for old times' sake, Symbian (Nokia Belle: E7, N8, 808).

## Related

- [su27-flanker-sce-remastered](https://github.com/marekdovjak/su27-flanker-sce-remastered): makes the original
  game run on Windows 11 without changing its files.

## Rights

*Su-27 Flanker* and its data belong to their rights holders. This project is not affiliated with them or endorsed by
them. The code of this repository is under the [MIT License](LICENSE).
