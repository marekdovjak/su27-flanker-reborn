# The state trace

## Overview

The oracle's measurement (`verification.md` "The oracle"): a flight's state written as a binary file, a record per
1/16 s step, by this program's simulation (M3, `--trace`) and by the recorder of the references (Marek's harness on the
developer's machine, `decisions.md` 2026-12-19), and compared by `tools/trace-diff`, which names the first step, object
and field that differ. The format is this project's own: fields named by what they mean, never by the original's
memory layout, addresses or offsets. State (M2 step 5): version 1 specified here; the writer, the reader, the noise
list and the comparison in `data`; `tools/trace-diff` with its ctest cases. The recorder writes it from step 6.

## Scope

Owns: the trace's format, its versions and how it grows, the names and types of the fields of version 1, the noise
list, the rules of the comparison, `tools/trace-diff`. Does not own: when a reference is recorded and which flights
are references (`verification.md` "The reference flights", "The oracle"), the original's two modes of time and the
split (`verification.md`), the build of the tool (`build.md`), what each field's value means inside the simulation
(the simulation's docs as they come in M3).

## Key Files

- `src/data/Trace.h`, `src/data/Trace.cpp` — the format's records and constants, `TraceWriter` (into a `TraceSink`),
  `TraceReader` and `TraceCursor`, the types and values.
- `src/data/TraceCompare.h`, `src/data/TraceCompare.cpp` — `TraceNoise` (the noise list), `compareTraces` and its
  differences.
- `tools/trace-diff/` — the program `trace-diff` and its target.
- `tests/unit/data/TraceTests.cpp`, `tests/unit/data/TraceCompareTests.cpp` — the format and the comparison on traces
  the tests write; every platform.
- `tests/unit/data/TraceSample.h` — the made-up flight the tests write, with its variations.
- `tests/tools/` — `reborn_trace_samples` (writes the traces of `trace-diff`'s ctest cases) and `ExpectExit.cmake`
  (checks a program's exit code and output).

## The file

All numbers little-endian. A string is a 16-bit length and that many bytes (no 0 at the end); a **name** (of a
property, a control or a field) is 1 to 63 of `A-Z a-z 0-9 . _ -`.

| Part | Bytes | What it holds |
|---|---|---|
| the file's head | 12 | `REBORNTR` (8 bytes), the format's version (16 bits; this is version **1**), 16 bits written 0 and not read |
| blocks | | one after another to the file's end |

A block: a tag of 4 bytes, the size of what follows (32 bits), then that many bytes. The blocks of version 1, in their
order:

| Tag | How many | What it holds |
|---|---|---|
| `HEAD` | 1, the first | the flight and the writer: the properties |
| `CTRL` | 0 or 1, before the first step | the scripted controls |
| `FLDS` | 1, before the first step | the names and types of the step fields and of the object fields |
| `STEP` | one per 1/16 s step | the record of a step at its end |
| `END ` | 0 or 1, the last | how the run ended |

A block of another tag is walked past by a reader (a later addition), anywhere between `HEAD` and `END `. Nothing
follows `END `. A trace without `END ` is **unfinished**: the writer stopped (the recorder or the program died); it
is still read, up to its last whole block.

### HEAD: the properties

A 16-bit count, then each property: its key (a name, each key once) and its value (a string). Keys the format
requires and the values it knows:

| Key | Value | Compared |
|---|---|---|
| `writer` | the program and its version that wrote the trace (`reborn 0.1.0`, the recorder's name) | no |
| `flight` | `track` or `mission` | yes |
| `flight.file` | the track's or mission's file name as the game names it | yes |
| `mode` | the mode of time: `FM10`, `FM11`, `FM12` or `FM15` (a live flight is `FM15`) | yes |
| `split` | the `FM15` split: `forced N` (N 0..8, the 128 Hz steps run before the objects' step at every step), `clock` (as the wall clock gave it), `none` (an older mode: no 128 Hz steps) | yes |

Optional keys of version 1: `flight.sha256` (the flight file's SHA-256 in hexadecimal), `seed` (the value the
simulation's random generators start from, in decimal, where the writer fixed it). Keys starting `writer.` or `note.`
are free and not compared; any other key is compared.

### CTRL: the scripted controls

A 32-bit count, then each control: the step (32 bits), the value (32 bits, signed), the control's name. From the
start of that step on, the input has that value (a key: 1 pressed, 0 released; an axis: its position). The steps do
not go back. A track carries its controls itself: its trace has none. The names of the inputs are written here when
the recorder first scripts them (step 6).

### FLDS: the fields

Two tables, the step fields and then the object fields: each a 16-bit count, then each field: its name (each once in
its table), its type (8 bits) and its size in bytes (8 bits). A record of a table is its fields' values one after
another in the table's order, with no padding.

| Type | Code | Size |
|---|---|---|
| `i8`, `u8` | 1, 2 | 1 |
| `i16`, `u16` | 3, 4 | 2 |
| `i32`, `u32` | 5, 6 | 4 |
| `i64`, `u64` | 7, 8 | 8 |
| `f32`, `f64` (IEEE 754, compared by their bits) | 9, 10 | 4, 8 |

A code a reader does not know is a later addition: its size tells the reader how to walk past it, and its values are
compared byte by byte. A known type with another size is a damaged trace.

### STEP: a record per step

The step's number (32 bits), the step fields' record, the count of objects (32 bits), each object's record in the
object list's own order. The size of the block is exactly that. The numbers go up by one from the first record (a gap
is a damaged trace); a writer starts at the flight's first step, 0.

When it is written: at the end of each 1/16 s step, after the objects' steps, the removals, the messages and the
step's remaining 128 Hz steps; before anything is drawn (`verification.md` "The oracle").

### END: how the run ended

The status (8 bits: 1 **finished**, the flight's end: the track's end or the script's last step; 2 **cut short**, the
program ended the flight early: the game ended it, a fault, a hang), the count of `STEP` blocks before it (32 bits, a
check), the reason (a string: why it was cut short).

## The fields of version 1

Names are lower case, groups joined by a dot, a vector's parts `.x .y .z`, angles `.yaw .pitch .roll`. A writer may
write more fields: a field only one of two traces has is named by `trace-diff` and not compared. The types are the
ones both writers write; where the original keeps a value in another width (step 6 and M3 find out), the table
changes with it, and the old traces still read since each states its types.

Step fields:

| Name | Type | What |
|---|---|---|
| `split` | `u8` | how many of the step's 8 128 Hz steps ran before the objects' step; 0 in the older modes |
| `random.<name>` | `u32` | each of the simulation's random generators, its state after the step; the names are written here when the generators are (M3, `core.md`) and the recorder writes them (step 6). The drawing's own generator is not the simulation's and not recorded |

Object fields:

| Name | Type | What |
|---|---|---|
| `id` | `u32` | the object's identity: the same object keeps it from step to step, and both writers give the same one |
| `kind` | `u16` | the object's kind |
| `side` | `u8` | its side |
| `flags` | `u32` | its state flags as the simulation keeps them |
| `position.x`, `position.y`, `position.z` | `i32` | its position in the world's units |
| `pose.yaw`, `pose.pitch`, `pose.roll` | `i16` | its orientation in the simulation's angle units |
| `speed.x`, `speed.y`, `speed.z` | `i32` | its velocity |
| `damage` | `i32` | its damage |

More fields (the player's flight model, the weapons, the AI's state) join as M3 and M6 need them, by name, without a
new version.

## Versions and how the format grows

The version in the file's head is the only one a reader reads (`kTraceVersion`); a trace of another version is
refused with both versions named. What an older reader walks past keeps the version: a property, a field (matched by
name), a type of a new code, a block of a new tag. A change it cannot walk past (a block's structure, the meaning of a
field) takes a new version.

## Writing and reading

Portable code of `data` (no file of its own; the rules of `.claude/rules/core-code.md`), so the simulation, the
recorder and the tests write the same bytes.

- **`TraceWriter`** writes into a `TraceSink` as it goes, so a long flight is never held whole: `begin` (the file's
  head, `HEAD`, `CTRL`, `FLDS`; the head is checked first and nothing is written for one the reader would refuse),
  then per step `beginStep(number, objects)`, `writeObject` per object and `endStep`, then `finish(end, reason)`. The
  step's values are set in `stepValues()` before `beginStep`, each object's in `objectValues()` before its
  `writeObject` (`setInt` wraps to the field's type, `setFloat`, `setDouble`, `setBytes` for a type the code does not
  know); values stay until set again. The first error stays: every later call returns it. `TraceBufferSink` writes
  into a caller's buffer.
- **`TraceReader::open`** takes the trace whole as bytes and checks every block before anything is used: a damaged
  trace is refused with its reason (`TraceError`) and the byte where its block starts, never read out of bounds.
  Then the properties by index or key, the controls, the two field tables (`find` by name), the count and first
  number of the steps, the end and its reason; `steps()` gives a cursor over the records, `traceValue` a field's value
  in a record.
- **This code's limits**: 128 fields in a table; the writer's records at most 1024 bytes.

## Comparing two traces

`compareTraces(a, b, noise, sink)` gives every difference in order to the sink until it says stop; `trace-diff`
prints the first (or the first `--max`). A is usually the reference.

1. **The heads**: each compared property (both ways), the scripted controls entry by entry, the type and size of each
   field both traces name (a field of another type is a difference, and its values are not compared).
2. **Each record** of both in order: the step's number; the step fields both name, in A's order; the objects in their
   lists' order, object *n* of A against object *n* of B (an order that differs is a difference), `id` first so that
   another order shows as the ids, then the fields both name in A's order; then a count of objects that differs (the
   first extra object named).
3. **The end**: one trace with more records differs at the first record the other lacks (an incomplete run fails at
   the last step it reached); with the same records, another end (finished, cut short, unfinished) differs. The
   reasons are printed, not compared.

## The noise list

What two runs of the original disagree on in a flight is left out (`verification.md` "The oracle"). A text file, a line
per entry; `#` starts a comment; blank lines are skipped. A line is words with their values, each word at most once:

| Word | Value | What it limits the line to |
|---|---|---|
| `field` | a field's name | that field's values (a step field or an object field) |
| `where` | `NAME=NUMBER` | objects whose field `NAME` has that value (decimal, negative, or `0x` hexadecimal; compared as the field's type reads it, sign- or zero-extended) |
| `steps` | `A`, `A-B` or `A-` | those step numbers |

- With `field`: those values are not compared (with `where`: of objects either trace's object matches).
- With `where` and no `field`: the matching objects are taken out of both lists before the lists are compared, so the
  lists may differ in them, in count and in order (effects and projectiles that come and go).
- With only `steps`: those steps are not compared at all; their numbers and count still are.

An example (its values made up):

```
# Noise of a flight: two runs of the original disagree on these.
field random.sim steps 200-        # a generator the effects use
where kind=0x1F                    # projectiles: in one run, not in the other
field damage where id=17 steps 300-400
```

A list naming a field neither trace has is refused (a typo, or the list of another flight). This code's limit: 128
entries.

## trace-diff

```
trace-diff [--noise <file>] [--max <n>] <A> <B>
trace-diff --dump <trace> [--steps <first>[-[<last>]]]
```

- Compares: prints both traces' summaries (writer, flight, mode, steps, end), a note for each field only one has,
  then the first difference (or the first `--max`) with the step, the object's place and `id`, the field and both
  values (integers in decimal with their bits in hexadecimal, floating values with their bits); or "The same" with the
  counts of what was compared and what the noise left out.
- `--dump` prints the head (the properties, the controls, the fields) and, with `--steps`, those steps' values as
  text, an object a line.
- **Exit codes**: 0 the same, 1 they differ, 2 a wrong command line, 3 a file that cannot be read or is no valid trace
  or noise list (with the reason and the byte, or the noise list's line).

A desktop program in `tools/trace-diff/` built by CMake (`build.md`): it uses `data` and the whole standard library;
not built for Symbian (a phone's trace is compared on the PC).

## The recorder writes this format (step 6)

The harness compiles `src/data/Trace.h`, `src/data/Trace.cpp` and `src/core/Types.h` (C++20, nothing else of this
project, no other library), gives a `TraceSink` of its own (a file it appends to), and per step sets the values by the
names of "The fields of version 1": the property `writer` its own name, `split` as forced, `seed` as fixed, the keys of
a live flight as scripted controls. `trace-diff` compares its two runs of a flight and makes the noise list from what
differs.

## Tests

- **Unit tests** (`tests/unit/data/TraceTests.cpp`, `TraceCompareTests.cpp`; every platform, Symbian too): a flight
  written and read back with every type; the writer's refusals and order of calls; a run cut short, an unfinished one,
  an empty one; a wrong version; damaged traces refused with their reason, each case (cut short, a wrong magic, a
  missing or misplaced block, damaged properties, controls, fields, step sizes and numbers, a damaged end, bytes after
  it); the trace cut at every length and every byte changed (refused or read whole); a newer trace with extra fields,
  a field of an unknown type and an unknown block read by name. The comparison: equal traces, a field changed, objects
  in another order, one shorter, one cut short, one more object, another head, a newer trace, noise leaving a
  difference out (each word), the noise list's text and its errors, a list naming an unknown field.
- **ctest** (`trace-samples` writes the traces; `trace-diff-*` run the program, each with its exit code and the line it
  must print): the command line's errors, a missing file, equal, a field changed, another order, shorter, cut short,
  one more object, another head, `--max`, a newer trace, another version, a damaged trace, noise (enough and not
  enough), a bad and an unknown noise list, `--dump`.
