# The state trace

## Overview

The oracle's measurement (`verification.md` "The oracle"): a flight's state written as a binary file, a record per
1/16 s step, by this program's simulation (M3, `--trace`) and by the recorder of the references (Marek's harness on the
developer's machine, `decisions.md` 2026-12-19), and compared by `tools/trace-diff`, which names the first step, object
and field that differ. The format is this project's own: fields named by what they mean, never by the original's
memory layout, addresses or offsets. State: version 1 specified here; the writer, the reader, the noise list and the
comparison in `data`; `tools/trace-diff` with its ctest cases (M2 step 5). The recorder writes it (M2 step 6): its
names of the generators, of the keys and the fields' types as the original keeps them are the ones below, the player's
own state (`player.*`, M3 step 2) and the other objects' and the sides' contacts (`ai.*`, `unit.*`, `trail.*`,
`contacts.*`, M6a step 1) included. This program's simulation writes it (M3 step 4, `sim.md` "The trace"):
the fields it computes so far, the rest joining as the steps land (the units' M6a step 3, the sides' contacts step 4,
the AI's step 5).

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
- `src/data/TraceKeys.h`, `src/data/TraceKeys.cpp` — the keys' names of the scripted controls ("CTRL").
- `tools/trace-diff/` — the program `trace-diff` and its target; `TraceFile.h`, a trace read from a file or the
  standard input a block at a time (`reborn-headless` uses it too).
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
| `writer` | the program and its version that wrote the trace (`reborn 0.1.0`, `reborn-headless 0.1.0`, the recorder's name) | no |
| `flight` | `track` or `mission` | yes |
| `flight.file` | the track's or mission's file name as the game names it | yes |
| `mode` | the mode of time: `FM10`, `FM11`, `FM12` or `FM15` (a live flight is `FM15`) | yes |
| `split` | the `FM15` split: `forced N` (N 0..7: every step's 1/128 s part is N, so each step runs N of its 8 128 Hz steps after its objects' step and the next step runs the other 8 - N before its own; the references are `forced 0`: all 8 before), `clock` (as the wall clock gave it), `none` (an older mode: no 128 Hz steps) | yes |

Optional keys of version 1: `flight.sha256` (the flight file's SHA-256 in hexadecimal), `seed` (the value the
simulation's random generators start from, in decimal: the mission head's stamp, fixed by the writer for a live
flight, a track's own for a track), `rates` (`player <n>, world <n>`: the simulation's steps a second when not the
original's 128 and 16, a deliberate deviation for measurements, `sim.md` "The rates"; written only then, so two traces
of different rates differ in their heads), `corrections` (the names of the original's bugs fixed, with commas
between them, `corrections.md`; written only when there are any), `joystick` and `joystick.calibration` (a flight whose controls a joystick
read, `sim.md` "The joystick": the device's axes, `x y` then `throttle` and `rudder` when it has them, and the
calibration's 86 bytes in lower-case hexadecimal; written only then, so a flight without one keeps its head). Keys starting `writer.` or `note.` are free and not compared; any other key is
compared. The recorder writes `writer.code` (`the original`, or how much of the code was not the original's: a
reference is only ever the original).

### CTRL: the scripted controls

A 32-bit count, then each control: the step (32 bits), the value (32 bits, signed), the control's name. From the
start of that step on, the input has that value (a key: 1 pressed, 0 released; an axis: its position). The steps do
not go back. A track carries its controls itself: its trace has none. A flight in reborn's window writes there the
script's keys and the keys the window gave, each at the step it was read before (the script's first within a step);
its head is written at the flight's end (`sim.md` "A flight in a window").

The inputs of version 1 are the keys and the joystick's readings (below). The keys: `key.<name>`, 1 pressed and 0 released, named by the key code the original's
key queue holds (the PC keyboard's scan code, an extended key's code with `0x20` set; `sim.md` "The window's keys"):

| Codes | Names |
|---|---|
| `0x01`..`0x0E` | `escape`, `1`..`9`, `0`, `minus`, `equals`, `backspace` |
| `0x0F`..`0x1D` | `tab`, `q` `w` `e` `r` `t` `y` `u` `i` `o` `p`, `leftbracket`, `rightbracket`, `enter`, `ctrl` |
| `0x1E`..`0x29` | `a` `s` `d` `f` `g` `h` `j` `k` `l`, `semicolon`, `apostrophe`, `grave` |
| `0x2A`..`0x36` | `leftshift`, `backslash`, `z` `x` `c` `v` `b` `n` `m`, `comma`, `period`, `slash`, `rightshift` |
| `0x37`..`0x46` | `numstar`, `alt` (also the right Ctrl), `space`, `capslock`, `f1`..`f10`, `numlock` (also Pause), `scrolllock` |
| `0x47`..`0x53` | `num7` `num8` `num9` `numminus` `num4` `num5` `num6` `numplus` `num1` `num2` `num3` `num0` `numperiod` |
| `0x57`, `0x58` | `f11`, `f12` |
| `0x67`..`0x74` | `0x67` `home`, `0x68` `up`, `0x69` `pageup`, `0x6B` `left`, `0x6D` `right`, `0x6F` `end`, `0x70` `down`, `0x71` `pagedown`, `0x72` `insert`, `0x73` `delete`, `0x74` `numslash` (the numpad's /) |

Any other code is `key.0xNN` (two hexadecimal digits; `traceKeyName` and `traceKeyCode` turn a code into its name and
back). The joystick's readings (a flight whose head has `joystick`): `joy.x`, `joy.y`, `joy.rudder`, `joy.throttle` (an
axis's reading, 0..`0x7FFF`; this program's devices give 0..`0x3FFF`), `joy.buttons` (the four buttons' bits,
0..15) and `joy.linear` (this program's own: the axes whose deflection is not squared, 1 the stick across, 2 along, 4 the
rudder; written only when an axis has it, 0 without), each from the start of its step on; the first step's are the load's (the joystick centred there), every input
at step 0 in a window's flight. `--joystick`'s script (`name=value@step,...`, `parseJoystickScript`: the names
without `joy.`, its step the control's) becomes them as they are. The recorder's key script (`Name@step[+held],...`: a key pressed at the start of the flight's step and let
go `held` steps later) becomes these controls at one step more, each pressed and let go, sorted by step
(`parseKeyScript`; its names the trace's, the recorder's own where they differ, or `0x<code>`). The numpad's Enter has the code of `f2`, the right Ctrl that of
`alt`: the original cannot tell them apart, nor can the trace (the Alts themselves never reach the key queue).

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

The status (8 bits: 1 **finished**, the flight's end: the track's end, a track's own quit (the end its recorded keys
give), or the script's last step; 2 **cut short**, the program ended the flight early: the game ended it, a fault, a
hang, a step limit before a track's end), the count of `STEP` blocks before it (32 bits, a
check), the reason (a string: why it was cut short).

## The fields of version 1

Names are lower case, groups joined by a dot, a vector's parts `.x .y .z`, a matrix's rows `.axis0 .axis1 .axis2`. A writer may
write more fields: a field only one of two traces has is named by `trace-diff` and not compared. The types are the
ones both writers write, the widths the original keeps (M2 step 6); where M3 finds another, the table changes with it,
and the old traces still read since each states its types.

Step fields:

| Name | Type | What |
|---|---|---|
| `split` | `u8` | the step's 1/128 s part (`HEAD` `split`): how many of its 8 128 Hz steps the step ran after its objects' step; the next step runs the rest before its own (those a later picture's time reaches, at that picture). 0 in the older modes |
| `clock` | `u32` | the simulation's clock after the step, in 1/16 s steps (the mission's time of day; a track's own count) |
| `random.sim` | `u32` | the simulation's random generator, its state after the step (the AI, the hits, the effects, the air defence, ...) |
| `random.clouds` | `u32` | the clouds' generator: seeded with the flight and used while the cloud layer is made, so the same at every step |
| `time.ms` | `u64` | the time in ms as the picture that ran the step set it (the clock's input, `sim.md` "The time loop"): the recorder writes it always, this program with the split `clock`; a step's split follows from it |
| `pictures` | `u32` | the pictures the original had drawn before the one that ran the step (its count of pictures, the first picture's among them): the recorder's alone, since 2026-12-24 (M6g step 7); two steps of one picture hold the same, and a difference of more than one between two steps counts the pictures between that ran no step. `--clock-from` reads it when the trace has it (`app.md`); this program does not write it |

The drawing's own generator is not the simulation's and not recorded.

Object fields:

| Name | Type | What |
|---|---|---|
| `id` | `u16` | the object's identity: the same object keeps it from step to step, and both writers give the same one |
| `kind` | `u32` | the object's kind, the whole value the simulation keeps (its low 9 bits index the kinds' table) |
| `side` | `u8` | its side |
| `flags` | `u32` | its state flags as the simulation keeps them |
| `health` | `i32` | what is left of it: a hit takes the warhead's damage off; at 0 or less it is destroyed |
| `position.x`, `position.y`, `position.z` | `i32` | its position in the world's units (`y` up) |
| `pose.axis0.x` .. `pose.axis2.z` | `i16` | its orientation as the simulation keeps it: the rotation's three rows (`axis0`, `axis1`, `axis2`, each `.x .y .z`), `0x4000` = 1 |
| `velocity.x`, `velocity.y`, `velocity.z` | `i16` | a moving object's velocity in 1/8 unit per 128 Hz step (in the older modes added once per 1/16 s step); 0 for an object that does not move |
| `speed` | `i32` | its speed as the simulation keeps it (an aircraft's from its flight model) |
| `aircraft.velocity.x`, `.y`, `.z` | `i16` | an aircraft's velocity in units per 1/16 s step; 0 for any other object |

The original keeps no angles of an object, only the rotation; an object's velocity in 16 bits. The fields that hold
nothing for an object (a velocity of an object that does not move) are 0, not what memory happens to hold.

### The player's fields

The player's aircraft's own state, kept by its flight model beside what the object list shows (M3 step 2): step
fields, since there is one player, after the four above, so that `trace-diff` names the first wrong inner value and not
only its effect on the pose. Every step, in every mode; the types the widths the original keeps (**read**); the
meanings **read** unless marked. A field a mode does not use keeps what it last held (the older modes leave the 128 Hz
step's fine pose and position, live flight the older step's position, as the start, the take-off and the touchdown set
them; **verified** 2026-12-19 for the start and the take-off), never set to 0: the simulation must leave it alike. Angles are 14 bits (`0x4000` a full turn); 32 world units are 1 m.

| Name | Type | What |
|---|---|---|
| `player.regime` | `i32` | the flight model's regime: 0 on the wheels, 1 flight, 2 slow, 3 falling (the nose drops), 4 departure, 5 the Cobra, 6 destroyed |
| `player.slow_step_in` | `i32` | steps to the work done every 16th step (the atmosphere, the tables by Mach, the fuel burnt, the wind) |
| `player.alpha`, `player.beta` | `i16` | the angle of attack and the sideslip: the body turned from the flight path |
| `player.alpha.target`, `player.alpha.rate` | `i32` | the angle of attack the pitch control asks for (within the limits), and the rate that moves alpha towards it |
| `player.beta.target`, `player.beta.delta` | `i32` | the sideslip's target (the departure, the destroyed regime) and its step (flight) |
| `player.rates.x`, `.y`, `.z` | `i16` | the flight path's turn rates per move: the roll, the yaw, the pitch |
| `player.cobra.phase` | `i32` | the Cobra's phase: 0 the nose rising, 1 coming back, 2 the end |
| `player.speed.fine` | `i32` | the speed along the path, `<< 14` of units per 1/16 s |
| `player.mach` | `i16` | the Mach number, `0x1000` = 1 |
| `player.altitude.smoothed` | `i32` | the height in metres, smoothed by 1/32 a step |
| `player.air.density` | `i32` | the air's density at the height |
| `player.pressure` | `i32` | the dynamic pressure (the density × the speed² / 2) |
| `player.pressure.per_mass` | `i32` | the pressure × the wing's factor / the mass: what the lift, the drag and the side force scale by |
| `player.wind.x`, `.y`, `.z` | `i16` | the wind at the aircraft (the mission's weather, near the ground the ground's) |
| `player.turbulence` | `i32` | the turbulence's strength there |
| `player.thrust` | `i32` | the engines' mean thrust per mass |
| `player.accel.x`, `.y`, `.z` | `i16` | the acceleration in the path's axes: along it (thrust less drag), the lift (`0x80` = 1 g), the side force |
| `player.aero.lift_slope`, `.pitch_stability` | `i32` | the lift per angle of attack and the pitch stability: by Mach, with the ground effect below 32 m |
| `player.aero.pitch_moment` | `i32` | the pitch moment at zero alpha, moving 1/16 a step to the switches' |
| `player.aero.zero_lift_alpha` | `i32` | the turbulence's gust as an angle of attack |
| `player.aero.zero_lift_drag`, `.induced_drag`, `.stores_drag` | `i32` | the drag polar's parts: at zero lift and per lift² by Mach, and the stores carried |
| `player.aero.roll_gain`, `.alpha_limit` | `i32` | the roll per roll control and the largest angle of attack, by Mach |
| `player.leading_edge`, `.target` | `i32` | the leading-edge flaps' position, moving 1/16 a step to their target (**guess**: the meaning) |
| `player.mass.fine` | `i32` | the mass `<< 12`, in 4 kg units |
| `player.mass.empty_ratio` | `i32` | the empty mass over the mass, `0x4000` = 1, smoothed by 1/8 |
| `player.fuel` | `i32` | the fuel left, kg × 1024 |
| `player.engine.left.state`, `player.engine.right.state` | `u8` | the engine's step: 0 running, 1 burning, 2 stopped, 255 none (the player not placed yet: no step chosen) |
| `player.engine.left.rpm`, `.thrust`, `.temperature` (and `right`) | `i32` | its rpm (`0xA8C` idle, `0x1000` military power, more with the afterburner), thrust and temperature |
| `player.engine.left.spinning`, `.burnt` (and `right`) | `i16` | 1 while it turns (a stopped engine spins down, then may restart), 1 burnt out (never restarts) |
| `player.engine.max_thrust`, `.afterburner_thrust` | `i32` | the thrust at military power and the afterburner's, by Mach and the height |
| `player.input.pitch`, `.roll`, `.rudder`, `.throttle` | `i16` | the controls as given: the stick, the pedals and the throttle as the keys or the joystick set them |
| `player.input.trim.pitch`, `.roll`, `.rudder` | `i16` | the pilot's trims |
| `player.input.pitch_step` | `i16` | the stick keys' pitch step, growing while a key is held |
| `player.controls.pitch`, `.roll`, `.rudder`, `.throttle` | `i16` | the controls as the flight model reads them: as given plus the autopilot's trims, clamped |
| `player.autopilot.modes`, `.active` | `u16` | its functions allowed and running (1 engage, 2 release, 4 the bank held, 8 the pitch, `0x20` the altitude) |
| `player.autopilot.trim.pitch`, `.roll`, `.rudder`, `.throttle` | `i16` | its trims, which it moves |
| `player.autopilot.gain.bank`, `.gain.pitch`, `.target.pitch`, `.target.bank` | `i16` | its gains, the pitch and the bank it holds |
| `player.autopilot.target.altitude` | `i32` | the altitude it holds |
| `player.switches.on`, `.moving` | `u16` | the switches set (1 the gear, 2 the flaps, 4 the air brake, 8 the chute, `0x20` the afterburner, `0x10` and `0x40` not known, `0x100` the wheel brakes, `0x200` refuelling) and the parts still moving (`0x8000`: a change) |
| `player.switches.clock` | `i32` | the clock when the parts last moved |
| `player.switches.travel.gear`, `.flaps`, `.airbrake`, `.chute`, `.part4`, `.afterburner`, `.part6` | `i16` | each moving part's travel, a unit per clock tick |
| `player.switches.drag`, `.lift`, `.pitch_moment`, `.wheel_brake` | `i32` | what the parts add to the drag, the lift and the pitch moment; the wheel brakes' friction |
| `player.lamps` | `u32` | the status lamps (the autopilot's, the afterburners', the engines' fire, the fuel) |
| `player.failures` | `u32` | the systems failed (the mission's failures, damage) |
| `player.cockpit` | `u16` | the cockpit's flags (on the ground, trimmed, the near-ground warning, ...) |
| `player.ground.height` | `i32` | the ground's height 16 m ahead along the flight path in metres, as last looked up (0 over the sea and where it is not above 0; `map.md` "The player's look at the ground") |
| `player.ground.above` | `i32` | the height above it in metres |
| `player.ground.check_in` | `i32` | steps to the next look: counted down each step, the look when it was 0 or less, then 2 over the ground and 16 at 0 (**verified** 2026-12-19) |
| `player.fm.position.x`, `.y`, `.z` | `i32` | live flight's position, in 1/32 unit: the 128 Hz step moves it |
| `player.fm.step.x`, `.y`, `.z` | `i16` | the path's step with the wind: per 1/16 s in 1/4 unit, the same as per 128 Hz step in 1/32 unit |
| `player.fm.old_position.x`, `.y`, `.z` | `i32` | the older modes' position, in 1/4 unit: their step moves it |
| `player.path.fine.axis0.x` .. `.axis2.z` | `i32` | the flight path's rotation as the 128 Hz step turns it, `0x20000` = 1; transposed against the pose (its rows are the path's axes as columns) |
| `player.path.axis0.x` .. `.axis2.z` | `i16` | the same, `0x4000` = 1: the older step turns these; live flight makes them from the fine ones |

The player's object (in the object fields) has the pose the flight model makes from the path turned by the sideslip
and the angle of attack. Neither the drawn poses (moved ahead by the wall clock) nor anything else the drawing writes is
recorded.

More fields (the weapons, the AI's state) join as M3 and M6 need them, by name, without a new version: the other
objects' and the sides' contacts below (M6a step 1).

### The other objects' fields

The AI aircraft's, the ground units' and the trails' own state (M6a step 1): object fields after the ones above, so
every object has them and those that hold nothing for it are 0 (an object of another class: all of a group 0), named
so that `trace-diff` names an AI aircraft's or a unit's first wrong inner value (`sim.md` "AI aircraft", "Ground
objects and units", "Trails"). The recorder writes them from M6a step 1 (**verified** 2026-12-21: the old fields of
every flight the same as before), this program's simulation as M6a's steps land (`TraceRecorder`; 0 for any object
of another class): the `unit.*` fields from M6a step 3, the sides' contacts from step 4, the `ai.*` from step 5, the `trail.*` from
step 8.
The types are the widths the original keeps; the meanings **read** unless marked. A field of a part the class has not (a launcher has no sensor)
is 0. An object reference is written as the id of the object it holds, 0 for none.

| Name | Type | What |
|---|---|---|
| `ai.mode` | `i32` | the AI's mode (13; `sim.md` "AI aircraft"): 0 the route, 1 the take-off, 2 the landing, 3 air combat, 4 the formation, 5 and 6 an attack, 7 the rockets, 8 the anti-radar route, 9 the AWACS, 10 destroyed, 11 the wingmen let go, 12 the missile defence |
| `ai.mode_step`, `ai.phase` | `i32` | the mode's own step (the route, the take-off, the landing and destroyed count in the first, the others in the second) |
| `ai.manoeuvre`, `ai.turn_step`, `ai.near_point` | `i32` | the steps of the flight to a point and of a turn (or a climb), and the turn's "the point is behind or too close" |
| `ai.waypoint`, `ai.waypoint_count` | `i16` | its waypoint and its route's count of them |
| `ai.leader` | `u16` | its leader's id (0: none) |
| `ai.join_id`, `ai.tail_id`, `ai.target_id` | `i16` | the aircraft it follows in its flight, the last of its flight (a leader's; 0 alone), the target's id it was given |
| `ai.flight_flags` | `u16` | the flight's flags (1 can lead, 2 answers the flight's calls, 4 the close formation, 8 an order) |
| `ai.flags` | `u32` | the AI's flags (1 may attack the ground, 2 an errand off the route, 4 busy, 8 the afterburner, `0x20` pursuing, `0x40` following the terrain, `0x80` closing in, `0x100` the altitude locked, `0x200` no ground check) |
| `ai.task_mask` | `u32` | 1 << its group's task |
| `ai.skill_shift`, `ai.reaction_time` | `i32` | 3 less the pilot's skill (0 the best) and the reaction time it gives, `0x10 <<` it |
| `ai.alpha`, `ai.beta`, `ai.indicated_speed`, `ai.mach` | `i16` | the angle of attack, the sideslip, the indicated speed and the Mach number (`0x1000` = 1) |
| `ai.rates.x`, `.y`, `.z`; `ai.wanted_rates.*` | `i16` | the turn rates per move (roll, yaw, pitch) and the ones its mode wants |
| `ai.trim_alpha` | `i32` | the angle of attack its pitch rate is added to |
| `ai.wanted_speed`, `ai.wanted_height` | `i32` | the speed its waypoint wants, the height the terrain's look wants |
| `ai.min_speed`, `ai.max_speed`, `ai.pitch_limit`, `ai.pitch_limit_base`, `ai.accel` | `i32` | the speed's limits by the height, the pitch's limit and its base from the type, the speed's change a step |
| `ai.fuel` | `i32` | the fuel left in seconds (below 10: home) |
| `ai.slow_in`, `ai.terrain_in` | `i32` | steps to the work done every 16th step (counting 15..0) and to the next look at the terrain ahead |
| `ai.to_point.*`, `ai.wanted_up.*` | `i16` | a turn's direction to its point and the up it banks to (`0x4000` = 1) |
| `ai.start_height` | `i32` | the height when the waypoint began |
| `ai.aim_point.*` | `i32` | an attack's ground target or waypoint |
| `ai.target_distance`, `ai.final_distance` | `i32` | the distance to the target in world units; the landing's distance to the touchdown (negative past it) |
| `ai.reaim_in`, `ai.manoeuvre_time` | `i32` | steps to the next aim of a manoeuvre and to the next choice of one |
| `ai.collision.countdown` | `i16` | steps to its next collision check |
| `ai.collision.flags`, `.ground_in`, `.tile_objects_in`, `.objects_in` | `u8` | what it collides with (1 the ground, 2 the map's objects, 4 the moving objects) and the checks until the next look at each |
| `ai.switches.on` | `u16` | the switches its modes set, as the player's (`player.switches.on`: 1 the gear, 2 the flaps, 4 the air brake, ...) |
| `ai.fine.axis0.x` .. `.axis2.z`, `ai.fine.position.*` | `i32` | the fine pose the 128 Hz move turns (`0x20000` = 1) and its position in 1/8 unit; what they last held in the older modes |
| `ai.search_in`, `ai.radar_in`, `ai.lock_time`, `ai.missile_time`, `ai.decoy_in`, `ai.shots` | `i32` | M6b's: steps to its next search for a target and its next radar check, its radar lock's age, its missile's time of flight left, steps to its decoys, the rounds or stores for its waypoint |
| `ai.target`, `ai.target2`, `ai.threat` | `u16` | M6b's: the ids of its target, the missile it defends against, the missile aimed at it |
| `ai.target_range`, `ai.range_rate`, `ai.target_cos`, `ai.aspect_cos` | `i32` | M6b's: its target's range (`>> 8`), the range's rate, the line of sight against its nose and against the target's |
| `unit.skill` | `i32` | its skill as the load drew it (0 for a combat unit) |
| `unit.sensor.countdown` | `i32` | its search's steps to the next scan (a combat unit, a search or early-warning radar, a search-and-track radar) |
| `unit.channel.countdown`, `unit.channel.targets` | `i32` | its fire channel's (a combat unit's first) steps to the next track and the targets its radar type holds at once (not how many it has) |
| `unit.channel.target` | `u16` | the id of the target in its channel's first slot (0 while that slot is free, whatever the others hold) |
| `unit.mount.rounds`, `unit.mount.countdown` | `i32` | its weapon mount's (a combat unit's first) rounds left and steps to its next try |
| `unit.mount.target` | `u16` | its mount's target's id |
| `unit.launch_delay` | `i32` | a combat unit's or a SAM site's steps to its next launch |
| `trail.flags`, `trail.width_shift`, `trail.colour` | `u8` | the trail's kind (1 follows a missile, 2 short, 4 at an offset), its width's shift and its colour |
| `trail.offset.*` | `i16` | its place in its object's axes `>> 3`, with flag 4 (0 without: the original never sets it then) |
| `trail.steps`, `trail.age` | `u32` | its steps (from `0xFFFE`; a point every 4th) and the steps since its object went (finished at `0xF0`) |
| `trail.width` | `i32` | its width |
| `trail.object` | `u16` | the id of the object it follows (0 once let go) |
| `trail.head` | `i16` | its newest point's place in its ring of 40 (from 39 down); the ring's other end (`tail`) and its older points are left out: the drawing moves the end (below) |
| `trail.point.*` | `i16` | its newest point, relative to the trail's position `>> 3`; 0 while `trail.steps` is still `0xFFFE` (no point written yet) |

**What the drawing writes is not recorded** (as the drawn poses): the drawing of an AI aircraft moves its switches'
parts on (their travel, the clock they were last moved at, the parts still moving; its modes' changes move them too),
a ground unit's drawing turns its antennae (the sensor's, the channels', the mounts'; the simulation only flips a
launcher's missile bits and the gun's firing bit), and a trail's drawing cuts its ring's oldest point where it has
faded (the step drops the oldest only when the ring is full). These follow the pictures, so they differ between two
runs at 8 times the speed (**verified** 2026-12-21: two runs of `AIR6`, `KVOTCHUR`, `AEROS_D`, `SHOW_96`, `SHIP1`,
`GATTACK4` and `SWEEP1` differed only there); the frames check them.

The fields marked M6b's hold the AI's and the units' decisions (`ai.md`): a track's first difference in M6b's systems
is named by them (its first target).

The sides' contacts (`sim.md` "The sides' contacts") are step fields after the player's, for the sides 0..7 (the
original's eight places; the sides above 4 never have a table):

| Name | Type | What |
|---|---|---|
| `contacts.<side>.count` | `i32` | its table's entries in use; -1 while the side has no table |
| `contacts.<side>.hash` | `u32` | FNV-1a (32 bits, from `0x811C9DC5`, prime `0x01000193`) over its entries in use (id not 0) in the table's order, each as its values one after another, little-endian: the id (16 bits), the clock it was last seen at (32), its position `x`, `y`, `z` (32 each), its marks (16: 1 another side's aircraft, 2 its own side's, 4 the fire control's, 8 with a heading) and its heading (16); `0x811C9DC5` for none, 0 with no table |

The still objects (`sim.md` "Ground objects and units") and the hits on the map are step fields of M6c ("The
avionics' and the weapons' fields").

### The avionics' and the weapons' fields

The player's avionics, its stations and decoys, the still objects and the hits on the map as step fields after the
sides' contacts; the weapons', the effects' and the smoke plumes' own state, every object's ECM byte and an aircraft's
stations as object fields after the trails' (M6c step 1). The recorder writes them from M6c step 1 (**verified**
2026-12-22: every older field of every flight recorded again the same as before), this program's simulation as M6c's
steps land: every `fc.*` and `nav.*` field, `player.stations.*`, `player.ecm`, `player.decoys.*`, `still.*`,
`map.hits.*` and `map.craters.*` after the sides' contacts, the object fields `effect.*`, `plume.*`, `ecm`, `stores.*`
and `weapon.*`; named so that `trace-diff` names the player's first wrong avionics value or a
weapon's (`avionics.md`, `weapons.md`). The types are the widths the original keeps; the meanings **read**; an object reference is the id it
holds (0 none); a field of another class's object is 0. A hash is FNV-1a as the sides' contacts' (from `0x811C9DC5`,
the values one after another, little-endian; `0x811C9DC5` for none).

Step fields:

| Name | Type | What |
|---|---|---|
| `fc.master_mode` | `i32` | the master mode: 0 НАВ, 1 ДВБ, 2 БВБ, 3 ЗЕМЛЯ, 4 ФИ0, 5 ШЛЕМ |
| `nav.mode` | `i32` | НАВ's submode: 0 none, 1 the route, 2 the return, 3 the landing |
| `fc.flags` | `u16` | 4 the radar on, 8 the gun mode, `0x10` the radar searching, `0x20` the EOS on, `0x40` the EOS searching, `0x80` the ripple |
| `fc.radar_mode`, `fc.aim_mode` | `u8` | the radar's mode (0 off, 1 search, 2 close combat, 3 track, 4..6 the ground radar's start, cursor and lock) and the aim mode (1..10 by the weapon, 11 nothing selected) |
| `fc.contact_count`, `fc.current_contact` | `i16` | the fire control's contacts in use and the current one |
| `fc.contacts.hash` | `u32` | over its contacts in use (the first `fc.contact_count` of its ten), each the contact's id, its blip's y and x (16 bits each) |
| `fc.target`, `fc.ground_target` | `u16` | the locked target and the aim point's object |
| `fc.scan_clock`, `fc.last_shot_clock` | `u32` | the clock of the next scan and of the last shot |
| `fc.direction.x`, `.y`, `.z` | `i16` | to the target or the aim point, a unit vector (`0x4000` = 1) |
| `fc.distance` | `i32` | to it (also the slant range ahead) |
| `fc.closing_speed`, `fc.crossing_rate`, `fc.aspect`, `fc.off_nose` | `i16` | the radar's closing speed, the line of sight's rate, the target's aspect, the cosine of the direction off the nose |
| `fc.min_range`, `fc.max_range` | `i16` | the selected weapon's zone |
| `fc.flight_time` | `i32` | the time of flight (its two 16-bit halves as one) |
| `fc.can_fire` | `i16` | may fire |
| `fc.azimuth`, `fc.elevation` | `i16` | the direction in the body axes (a TV or laser seeker's, steered by the keys) |
| `fc.zone.azimuth`, `.elevation`, `fc.mark.azimuth`, `.elevation`, `fc.aim_mark.x`, `.y` | `i16` | the direction in the search zone, the HUD's aim mark, the gun's and the bombs' mark |
| `fc.look.azimuth`, `.elevation` | `i16` | where the pilot looks (the cockpit view's, a track's own) |
| `fc.target_filter`, `fc.ground_step`, `fc.point_seen` | `i16` | the kinds a seeker looks for; the ground radar's step; the ground point hit and seen |
| `fc.point.x`, `.y`, `.z` | `i32` | the ground radar's point |
| `fc.cursor.x`, `.y`, `fc.point_angles.azimuth`, `.elevation` | `i16` | the ground radar's cursor; the point's body angles |
| `fc.line_of_sight`, `fc.seeker_limit` | `i16` | the aim point seen; the highest elevation the seeker is steered to |
| `fc.seeker_axis.x`, `.y`, `.z` | `i16` | the seeker's axis in the body axes |
| `fc.aim_point.x`, `.y`, `.z` | `i32` | where the seeker's axis meets the ground |
| `fc.rounds`, `fc.ready_stations`, `fc.selected_stations` | `i16`, `u16`, `u16` | what the selection still fires; a bit per station |
| `fc.hud_symbols` | `u32` | what the aim mode asks the HUD to show this step |
| `nav.landing_phase` | `u8` | the landing's phase (1 to the threshold, 2 the glide path, 3 the flare) |
| `nav.airfield`, `nav.leg_course` | `i16`, `u16` | the home airfield; the leg's compass course |
| `nav.director.bank`, `.pitch` | `i16` | the director |
| `nav.wanted.speed`, `.altitude_m`, `.course` | `i16`, `i16`, `u16` | what it steers to (the altitude in metres) |
| `nav.wanted.altitude`, `nav.altitude_error`, `nav.distance` | `i32` | the altitude it steers to, how far off, the distance |
| `nav.course_error`, `nav.localizer`, `nav.glide_path` | `i16` | the course's error, the deviation bars |
| `nav.lateral`, `nav.flare_timer` | `i32` | the landing's lateral offset and its flare's timer |
| `player.stations.selected`, `player.stations.selected_station` | `u8`, `i16` | the selected weapon's index (`data.md`'s weapon types; 0 none) and its station |
| `player.decoys.count`, `player.decoys.next_clock` | `i32` | the decoys left and the clock of the next drop allowed |
| `player.ecm` | `u8` | the player's ECM byte (the jamming level, the bits of a change to send) |
| `still.count`, `still.hash` | `i32`, `u32` | the still objects in their list's order; the hash over each one's id (16 bits), kind, flags and health (32 each): one damaged or destroyed |
| `map.hits.count`, `map.hits.hash` | `i32`, `u32` | the hits on the map the explosions keep, newest first; the hash over each one's position `x`, `y`, `z` (32 each), damage and radius (16 each) and clock (32) |
| `map.craters.count`, `map.craters.hash` | `i32`, `u32` | the objects the explosions put on the map (craters, wrecks), newest first; the hash over each one's kind (16 bits), position (32 each) and clock (32); not its heading, the exploding weapon's, which no weapon sets (what memory held: two runs differ) |

Object fields, after the trails':

| Name | Type | What |
|---|---|---|
| `ecm` | `u8` | the object's ECM byte (every object) |
| `stores.emptied`, `stores.hash` | `u16`, `u32` | an aircraft's stations emptied (a bit each) and the hash over its 12 stations, each the count (16 bits) and the weapon's index (8; 0 empty) |
| `weapon.type`, `weapon.shooter`, `weapon.created` | `u8`, `u16`, `u32` | a shell's, rocket's, bomb's or missile's weapon index, its shooter's id and the clock it was made at |
| `weapon.age`, `weapon.lifetime` | `i32` | a bomb's or a missile's age; a shell's or rocket's steps left |
| `weapon.fine.x`, `.y`, `.z` | `i32` | a shell's or rocket's velocity `<< 14`; a bomb's vertical one in `.y` |
| `weapon.collision.countdown`, `.flags`, `.ground_in`, `.tile_objects_in`, `.objects_in` | `i16`, `u8` | its collision check (as `ai.collision.*`) |
| `bomb.state`, `bomb.direction.x`, `.y`, `.z` | `i16` | 0 falling, 1 under its parachute, 2 the BetAB's rocket; where it travels |
| `bomb.terminal_vy`, `.pitch_rate`, `.deceleration`, `.horizontal_speed`, `.slow_steps`, `bomb.release.x`, `.z` | `i32` | its curve |
| `missile.state`, `missile.target`, `missile.owner` | `u16` | 1 the sun, 2 lost, 4 the target to warn, 8 gone off, `0x10` a point on the ground; the target's and the guide's ids |
| `missile.target_distance`, `.hold_height`, `.terrain_in`, `.motor` | `i32` | its guidance; `missile.motor` its motor table's entry index |
| `effect.age`, `.lifetime`, `.scale`, `.drag` | `i32` | an effect's (decoys, the drag chute, dropped stores, the hits' smoke, fire and debris) |
| `effect.fine.x`, `.y`, `.z` | `i32` | its velocity `<< 14`; 0 for an effect that never moves (`drag` below 0: the original never sets it) |
| `plume.object`, `plume.size`, `plume.age` | `u16`, `i16`, `i32` | a smoke plume's object (0 one at a point), its size and its age (below 0 a delay) |

What the drawing writes stays out (the weapons' and the effects' state words are the picture's). Left out too: a
weapon type's own tables (`data`'s, M6c step 2), the damage of the map's own objects (only their entries keep it: the
hits that cause it are `map.hits.*`, their destruction's plumes and effects are objects), the debriefing's events
(their own file: `debriefing.md`).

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
- **A trace a block at a time** (from a pipe, or a file of a gigabyte): `begin` with the file's head, `add` for each
  block in order, `finish` at the end; the same checks, errors and places as `open`, which is built on them. `step`
  gives a `STEP` block's values, which lie in the caller's bytes only until the next block; the reader keeps none, so
  `steps()` is then empty. The heads (up to `FLDS`) are to stay in memory while the reader is used.
- **This code's limits**: 256 fields in a table (`kTraceMaxFields`); the writer's records at most 1024 bytes. A reader
  holds both tables (on Symbian's 64 KB stack too).

## Comparing two traces

`compareTraces(a, b, noise, sink, until, heads)` gives every difference in order to the sink until it says stop; `trace-diff`
prints the first (or the first `--max`). A is usually the reference. With `until` only the steps before it are
compared (`trace-diff --until`): the records of later steps are not, nor the end when either trace reaches such a step;
a trace that ends before `until` while the other has a record before it still differs in its length. So a flight that
agrees up to a step is checked without its later steps (`verification.md` "The simulation's gate"). Without `heads`
(`trace-diff --no-heads`) step 1 compares only the fields' types: the same flight from other files, a mission flown
against its track played (`verification.md` "Record and replay"), whose flight, file, hash and scripted controls
differ.

1. **The heads**: each compared property (both ways), the scripted controls entry by entry, the type and size of each
   field both traces name (a field of another type is a difference, and its values are not compared).
2. **Each record** of both in order: the step's number; the step fields both name, in A's order; the objects in their
   lists' order, object *n* of A against object *n* of B (an order that differs is a difference), `id` first so that
   another order shows as the ids, then the fields both name in A's order; then a count of objects that differs (the
   first extra object named).
3. **The end**: one trace with more records differs at the first record the other lacks (an incomplete run fails at
   the last step it reached); with the same records, another end (finished, cut short, unfinished) differs. The
   reasons are printed, not compared.

Where both traces have the same tables, a step's values and an object's are first compared as bytes, and only what
differs (and the fields the noise names) value by value; the differences and the counts are the same either way.
**Measured** 2026-12-26: a pair of 920 MB takes about 3 s in place of 18 (nearly all of it the same); this comparison was
the largest part of the flights' tests.

The steps come from a `TraceSteps`: a trace held whole (the reader's cursor) or one read as it comes
(`tools/trace-diff/TraceFile.h`), so one step of each is held in memory, not two traces. Where the lengths differ both
are read to their ends first, for their counts and ends.

## The noise list

What two runs of the original disagree on in a flight is left out (`verification.md` "The oracle"). A text file, a line
per entry; `#` starts a comment; blank lines are skipped. A line is words with their values, each word at most once:

| Word | Value | What it limits the line to |
|---|---|---|
| `field` | a field's name | that field's values (a step field or an object field) |
| `where` | `NAME=NUMBER` | objects whose field `NAME` has that value (decimal, negative, or `0x` hexadecimal; compared as the field's type reads it, sign- or zero-extended) |
| `steps` | `A`, `A-B` or `A-` | those step numbers |
| `within` | a number from 1 | with `field`: its values are still compared, an integer's difference up to that much taken as none |

- With `field` and no `within`: those values are not compared (with `where`: of objects either trace's object matches).
- With `where` and no `field`: the matching objects are taken out of both lists before the lists are compared, so the
  lists may differ in them, in count and in order (effects and projectiles that come and go).
- With only `steps`: those steps are not compared at all; their numbers and count still are.

An example (its values made up):

```
# Noise of a flight: two runs of the original disagree on these.
field random.sim steps 200-        # a generator the effects use
where kind=0x1F                    # projectiles: in one run, not in the other
field health where id=17 steps 300-400
```

A list naming a field neither trace has is refused (a typo, or the list of another flight). This code's limit: 128
entries.

## trace-diff

```
trace-diff [--noise <file>] [--max <n>] [--until <step>] [--no-heads] <A> <B>
trace-diff --dump <trace> [--steps <first>[-[<last>]]]
```

- Compares: prints both traces' summaries (writer, flight, mode, steps, end), a note for each field only one has,
  then the first difference (or the first `--max`) with the step, the object's place and `id`, the field and both
  values (integers in decimal with their bits in hexadecimal, floating values with their bits); or "The same" with the
  counts of what was compared and what the noise left out (with `--until`, that the later steps were not compared).
- `--no-heads`: the heads' properties and scripted controls not compared ("Comparing two traces"); "The same" then
  says so.
- `--dump` prints the head (the properties, the controls, the fields) and, with `--steps`, those steps' values as
  text, an object a line.
- **Exit codes**: 0 the same, 1 they differ, 2 a wrong command line, 3 a file that cannot be read or is no valid trace
  or noise list (with the reason and the byte, or the noise list's line).

- **`-` for one of the two traces is the standard input**: `reborn-headless ... --trace - | trace-diff <reference> -`
  compares a flight while it flies, with no file. Both traces are always read to their ends and checked, so a damaged
  end is still exit 3, and the flight's program never writes into a closed pipe. The summaries need the ends, so all
  is printed then. **Measured** 2026-12-30 (`GLORY2`, a reference of 870 MB): 0.9 s for the flight and the comparison
  together, in place of 3.0 s with a file, and one step in memory in place of 1.7 GB.

A desktop program in `tools/trace-diff/` built by CMake (`build.md`): it uses `data` and the whole standard library;
not built for Symbian (a phone's trace is compared on the PC).

## The recorder writes this format

The developer's own harness compiles `src/data/Trace.h`, `src/data/Trace.cpp` and `src/core/Types.h` from this
repository (C++20, nothing else of this project, no other library), gives a `TraceSink` of its own (a file) and per
step sets the values by the names of "The fields of version 1", the player's and the other objects' fields and the
sides' contacts included: `writer`
`reference-recorder 1`, `split` as forced (or `clock`), `seed` as applied, the keys of a live flight as scripted
controls, each step's `time.ms` and, since 2026-12-24, `pictures`. How a reference is recorded and what its two runs gave:
`verification.md` "Recording a reference".

## Tests

- **Unit tests** (`tests/unit/data/TraceTests.cpp`, `TraceCompareTests.cpp`; every platform, Symbian too): a flight
  written and read back with every type; the writer's refusals and order of calls; a run cut short, an unfinished one,
  an empty one; a wrong version; damaged traces refused with their reason, each case (cut short, a wrong magic, a
  missing or misplaced block, damaged properties, controls, fields, step sizes and numbers, a damaged end, bytes after
  it); the trace cut at every length and every byte changed (refused or read whole); a newer trace with extra fields,
  a field of an unknown type and an unknown block read by name. The comparison: equal traces, a field changed, objects
  in another order, one shorter, one cut short, one more object, another head, a newer trace, noise leaving a
  difference out (each word), the noise list's text and its errors, a list naming an unknown field, and the same
  comparisons with both traces given in blocks (each step's bytes in the place of the last one's).
- **ctest** (`trace-samples` writes the traces; `trace-diff-*` run the program, each with its exit code and the line it
  must print): the command line's errors, a missing file, equal, a field changed, another order, shorter, cut short,
  one more object, another head, `--max`, `--until` (the same before a differing step, not before it, a shorter trace,
  a bad number), `--no-heads` (another head, the same), a newer trace, another version, a damaged trace, noise (enough and not enough), a bad and an unknown
  noise list, `--dump`; a trace from the standard input (`input-*`: the same, as the first of the two, shorter, damaged,
  damaged after `--until`, both refused; not on Android).
