# The original program and its data

This rule has no `paths`, so it is loaded in every session. The repository is public under MIT; the original game
belongs to its rights holders.

- **No code of the original program in this repository**: never paste, translate line by line or keep its machine
  code or anything reconstructed from it. This project's code is its own: its own names, structure and data layouts,
  written to the original's behaviour.
- **The original's tables of numbers** (flight data, engines, object kinds, ...) are read at run time from the
  player's `FSIM.LBB`, never pasted into the repository. A single named value whose meaning is documented (a file
  format constant, a scale, a code, the place of a table in the file) may be written in code.
- **The game's files** and anything made from them (extracted pictures, tables, recorded runs and frames of the
  original) are never committed; the one exception, by Marek's decision: the readme's pictures in `docs/pictures/`,
  drawn by this program. Tests that need them read them from the player's game folder or from the machine's local
  material and are skipped without it.
- **A fact the code implements is documented here** (`.claude/docs`), as a fact about the original program, so the
  public code has its public description.
- **Local notes**: `.claude/rules/local-*.md` and `.claude/local/` exist only on the developer's machine and are not
  in git. When present, they are part of these rules; never copy from them into a tracked file.
