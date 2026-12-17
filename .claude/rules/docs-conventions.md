---
paths:
  - ".claude/docs/**"
---

# Writing a doc in `.claude/docs`

Applies to every doc there, a new one or a changed line of an old one.

- **The shape**: `# Title`, then `## Overview` (what the area is, its state), `## Scope` (what the doc owns, what it
  does not and which doc does), `## Key Files`, then the body in `##`/`###` sections.
- **`## Key Files`** names each file in backticks by its full path from the repository root
  (`` `src/core/FixedMath.h` ``), or a folder ending in a slash (`` `src/core/` ``) that covers every file below it.
  The hook `.claude/hooks/docs-for-file.sh` maps an opened source file to its docs from these entries; the most
  specific entry wins. A doc with no files yet says "None yet".
- **Current state only.** How it is (or, for a part not built yet, how it is designed, marked **planned**), never
  how it got there: no "no longer", "used to", "replaced". History goes into the commit message; decisions with
  their dates into `decisions.md`.
- **Facts about the original** carry their confidence: **verified** (observed in a run of the original, with the
  date), **read** (known from the analysis of the program, not observed), **guess**. Never where a fact came from
  beyond that (`original.md`).
- **No numbers that only mirror the code** (sizes, paddings, tuning values): they drift. Keep a number when behaviour
  depends on it (a file format, a rate of the simulation, a limit).
- **English**, plain words, tables where they help. One line per doc in `.claude/rules/docs-index.md`.
