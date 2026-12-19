# Docs index: which doc covers an area

One line per doc in `.claude/docs/`: the doc, the area in plain words, the short names people use for it. When a
request names an area, read that doc first. A new doc gets its line in the same change.

## The project

- `brief.md` — Marek's brief, what it means here, what it did not say yet; aliases: zadanie, brief, requirements, požiadavky
- `architecture.md` — the layers and libraries, the simulation and the picture, time, renderers and OpenGL, platforms, the language's rules, data loading, folders, risks; aliases: architecture, design, architektúra, modules, libraries
- `platform.md` — the system behind one interface: the entry point, window and GL context, keys, files and the user's folder, log; the SDL3 backend, later Symbian's; aliases: platform, SDL, window, input, user folder, okno, vstup
- `render-gl.md` — the thin OpenGL layer: its own GL declarations and loader, shaders and the platforms' differences (ES 2.0, GL 3.3 core); the classic frame presenter (an 8-bit picture through its palette); aliases: GL, OpenGL, render/gl, loader, shaders, frame presenter
- `verification.md` — how "faithful" is measured: the original's two modes of time, the reference flights, the oracle and its trace, frames, the gate by stage, the local checks, performance; aliases: verification, oracle, tracks, state trace, testy, overenie
- `flight-model.md` — the player's flight model: the step, the atmosphere, the engines and fuel, the controls and the autopilot, the switches' effects, the regimes (wheels, flight, slow, falling, departure, Cobra, destroyed), the older and the 128 Hz moves; aliases: flight model, FM, aerodynamics, engines, autopilot, letový model
- `app.md` — the executable `reborn`: the command line (`--game`, `--view`, `--capture`, `--user`, `--frames`), the check of the game folder, the main loop, the data viewer and its capture (BMP), messages and exit codes; aliases: app, program, executable, command line, main loop, viewer, capture, príkazový riadok, prehliadač
- `build.md` — CMake and the presets, the libraries' rules as the build enforces them, the compiler's settings, the third-party code (SDL3, doctest), the style, how to build and test; aliases: build, CMake, presets, third party, clang-format, zostavenie
- `core.md` — the library under all others: the types and the platform's assumptions, the x86 integer layer (wrapping, shifts, wide products, division faults), later the fixed-point math and the random generators; aliases: core, x86 layer, integer arithmetic, typy, aritmetika
- `data.md` — the game's files: the game folder and its SHA-256 check (SCE 1.5), later the libraries, `FSIM.LBB` as data, the file structs; aliases: data, game folder, game files, SHA-256, formats, súbory hry
- `lbb.md` — the game's libraries (`MAP.LBB`, `MAP0.LBB`, `FS.LBB`, `SHPLIB.LBB`): the head, the directory and its key, the CRC-16, finding a name, the lookup of a data file over the libraries and the game folder; aliases: LBB, libraries, archives, CRC-16, knižnice, BSGLIB
- `pictures.md` — the game's palette, the nearest colour, the start picture (PCX), the `*.IMG` pictures and the mapping of their colours, the fonts (`*.fnt`); aliases: palette, pictures, IMG, PCX, colours, fonts, glyphs, obrázky, paleta, farby, písma
- `mission.md` — the mission and track files (`*.MIS`, `*.TRK`): the versions, the head, the records with the original's limits, a track's step records and where it ends; aliases: mission, track, MIS, TRK, misia, záznam letu, step records
- `trace.md` — the state trace of the oracle, this project's own format: the head, the fields by name (the player's state `player.*` among them), a record per step, the end; the writer and reader in `data`, the noise list, the comparison and `tools/trace-diff` with its exit codes; aliases: trace, state trace, player fields, oracle format, trace-diff, noise list, šum, stopa
- `map.md` — the map's blocks in `MAP.LBB` and `MAP0.LBB` (names, coarse heights, tiles, meshes) and the ground's height under a point; aliases: map, ground, terrain, heights, mapa, terén, výška terénu
- `setup.md` — setting up a development machine: Windows, WSL with symbian-platform, the Symbian VM with GCC 14.2, the phones and CODA, the emulator and its firmware, the Mac (Apple Clang over SSH); what never leaves a machine; aliases: setup, install, new PC, nový počítač, inštalácia, prerequisites
- `sim.md` — the simulation: the world, the object list and its ids, the events, the clock, the step's order, a mission loaded, flight groups, airfields, the player's aircraft placed, the trace it writes; aliases: sim, simulation, world, object list, events, step loop, simulácia, svet
- `decisions.md` — Marek's decisions with dates and what waits for him; aliases: decisions, rozhodnutia, open questions
