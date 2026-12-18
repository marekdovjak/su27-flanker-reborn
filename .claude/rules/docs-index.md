# Docs index: which doc covers an area

One line per doc in `.claude/docs/`: the doc, the area in plain words, the short names people use for it. When a
request names an area, read that doc first. A new doc gets its line in the same change.

## The project

- `brief.md` — Marek's brief, what it means here, what it did not say yet; aliases: zadanie, brief, requirements, požiadavky
- `architecture.md` — the layers and libraries, the simulation and the picture, time, renderers and OpenGL, platforms, the language's rules, data loading, folders, risks; aliases: architecture, design, architektúra, modules, libraries
- `verification.md` — how "faithful" is measured: the original's two modes of time, the reference flights, the oracle and its trace, frames, the gate by stage, CI, performance; aliases: verification, oracle, tracks, state trace, testy, overenie
- `build.md` — CMake and the presets, the libraries' rules as the build enforces them, the compiler's settings, the third-party code (SDL3, doctest), the style, how to build and test; aliases: build, CMake, presets, third party, clang-format, zostavenie
- `core.md` — the library under all others: the types and the platform's assumptions, the x86 integer layer (wrapping, shifts, wide products, division faults), later the fixed-point math and the random generators; aliases: core, x86 layer, integer arithmetic, typy, aritmetika
- `decisions.md` — Marek's decisions with dates and what waits for him; aliases: decisions, rozhodnutia, open questions
