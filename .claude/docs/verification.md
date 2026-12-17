# Verification: how "faithful" is measured

## Overview

The simulation is faithful when it gives the original's results on the same input, step by step. The judge is the
original program itself, run on a recorded track by a harness on the developer's machine (the oracle; not part of
this repository). Status: **planned** (M3 of `.claude/plans/roadmap-plan.md`).

## Scope

Owns: the oracle, the neutral state trace and its comparison, frame and debriefing comparisons, the track gate, the
unit tests' sources of truth. Does not own: what the simulation computes (the area docs), the libraries
(`architecture.md`).

## Key Files

None yet. Planned: `tools/trace-diff` (the comparison), `tests/tracks/` (the gate).

## The oracle

- The original `FSIM.LBB` plays a track under a harness that writes a **neutral state trace**: for each 1/16 s step
  the random generators, the object list and, for each object, a defined set of fields (id, kind, flags, position,
  pose, speed, damage, ...).
- The format is ours and is defined here (a section of this doc, M3). Reborn writes the same with
  `reborn --game <folder> --play <track> --headless --trace <file>`, and `tools/trace-diff` names the first step and
  field that differ.
- The fields are named, not raw bytes: this program's data layouts are its own. The traces are made from the game and
  are never committed.

## Frames and the debriefing

- Classic flat makes 8-bit frames; they are compared pixel by pixel with the original's frames at the same steps,
  within the original's own noise (two runs of the original differ slightly in a few frames).
- The debriefing (`debrf.tmp`) is compared byte by byte.

## The gate

- The 22 demo tracks of the CD, every one the same as the original (state, end, debriefing), before a change of the
  simulation lands. Local only: they need the game's data.
- CI builds every platform and runs the tests that need no data.

## Unit tests

- Tests first: the expected values of a routine (`core`'s fixed-point math, a converter, a step of the simulation)
  are recorded from the original, input to output, and the new code is written to pass them. The recorded values are
  local material of the developer's machine; the tests that need them are skipped without them.
- Format readers against small files written by the tests themselves; the real files only in the data tests.
