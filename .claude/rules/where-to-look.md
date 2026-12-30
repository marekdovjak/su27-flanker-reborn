# Where this project's knowledge lives: find it before you change an area

This rule has no `paths`, so it is loaded in every session.

- **`.claude/docs/<area>.md`**: one doc per area (the brief, the architecture, verification, decisions; later one per
  library and one per format or system of the original). Read the matching doc before you implement, review or
  debug: it names its files, what it owns and its traps.
  - By area: `.claude/rules/docs-index.md` (always loaded), one line per doc.
  - By file: the docs' `## Key Files` sections; the hook `.claude/hooks/docs-for-file.sh` names them when you open a
    source file. By hand: `git grep -l '<path or folder>' -- .claude/docs`.
  - `## Scope` is where a boundary between two docs is written. A doc is a map, not proof: check it in the code.
- **What waits for Marek and what he decided**: `.claude/docs/decisions.md`.
- **Plans**: `.claude/plans/roadmap-plan.md`, all that is still to do. A large piece of work has a plan of its own
  (`.claude/plans/<topic>-plan.md`) only while it is being done: what was learned goes into the docs, what was done into
  the commit message, what is left into the roadmap, and the plan is deleted.
- **Facts about the original program**: the shim's documentation (`../su27-flanker-sce-remastered/docs/`), this
  project's docs, and the machine's local notes (`original.md` "Local notes").
- **Keep the docs true, without being asked:**
  - A change of the code updates every doc that describes it, in the same step. The hook
    `.claude/hooks/docs-after-edit.sh` stops the end of a turn once when sources changed and no doc did.
  - A doc that contradicts the code (a wrong path, name, default, behaviour) is fixed in the same change once checked;
    say so in the hand-off. Not sure: leave it and say so.
  - A new area gets its doc and its line in `docs-index.md` in the same change. How a doc is written:
    `docs-conventions.md` (loaded when you open a doc).
