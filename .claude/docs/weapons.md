# weapons

## Overview

The weapons as objects of the world and what they do when they go off: the stations' release, shells and rockets,
bombs, missiles, the decoys, the effects (smoke, fire, debris, the drag chute, dropped stores) and the hits on the
ground (the explosion, the damage, the destruction of a ground object). State: **planned** (M6c, with M6d's hits on the
ground, `.claude/plans/roadmap-plan.md`): everything below is **read** 2026-12-22 from the analysis of the program,
none of it built or verified yet, but the weapon types' tables, read whole from `FSIM.LBB` (M6c step 2, `data.md`
"The weapons' and the avionics' tables").

## Scope

Owns: the weapon types as the simulation uses them, an aircraft's stations' release and jettison, the objects of the
shells and rockets, bombs, missiles, effects and smoke plumes, their steps and collisions (the box test included), the
explosion, the damage to one object and around a point, a ground object's destruction. Does not own: the fire control
that fires the player's (`avionics.md`), the AI's and the units' choice to fire (M6b), the stations' loading
(`sim.md` "The player's aircraft"), the trail object (`sim.md` "Trails"), the collision check's three looks (`sim.md`
"The collision check"), an aircraft's damage and destruction, the crash, the ejection seat and the debriefing (M6d),
the tables' places in `FSIM.LBB` (`data.md`).

## Key Files

- `src/data/WeaponTables.h`, `src/data/WeaponTables.cpp` — the weapon types whole, the motor tables, the stations'
  layouts, the crash's warhead (`data.md` "The weapons' and the avionics' tables").

Planned in `src/sim/` (the stations' release, the weapons' objects, the effects, the hits) with its tests in
`tests/unit/sim/` and `tests/unit/fsimcode/`.

## Units

Objects' velocities in 1/8 unit per 128 Hz step (0.5 m/s); shells, bombs and effects keep a fine velocity `<< 14` and
lose `0x4E7A` of its y each 1/16 s step (9.81 m/s²).

## The weapon types

70 slots in `FSIM.LBB` (`data.md` "FSIM.LBB as data"; 1..68 used). A common head and a tail by category:

| Field | What |
|---|---|
| kind | the guidance in the low byte, the category in the next (1 gun, 2 bomb, 3 rocket, 4 missile, 8 fuel tank, `0x10` jammer); `kind & 0x7F0` its family |
| label, name | the HUD's short name in the game's Cyrillic, the full name |
| interval | the steps at least between two shots (1 the guns, `0x20` missiles, `0x30` bombs) |
| mass, drag | taken off the aircraft at the release |
| pylon kind | the store's kind on the pylon (the model's state words); a missile flies as it |
| warhead | its kind, damage and radius ("Hits") |
| shot kind | guns, rockets, bombs: the kind of the object fired; the station empties with its last when it equals the pylon kind (or the pylon is `0xCE`); missiles: the range `>> 8` |
| gun, rockets | the muzzle speed; the far and near ranges for the aim (a gun's in the air, the rockets'); a gun's far and near ranges at the ground |
| bomb | the burst height |
| missile | the shortest range, the launch's cone (the fire control's and the AI's, a cosine), the seeker's cone, the steps it flies straight before it guides, the mean and the largest speed, the flight time, the turn limit, the motor table (steps from, acceleration), the guidance word, the collision's flags |

**The guidance word**: 2 dropped from an aircraft (down its up axis `>> 11`) rather than pushed ahead (`axis 0 >> 6`);
4 launched from the ground straight up at `0x3C`; 8 cruise (beyond 1.5 km a held height); `0x10` lead the target, go
off passing it (only at an aircraft), lost when it dies; `0x20` after 4 s aim above a far target (a quarter of the level
distance beyond 1 km), `0x40` the same by a sixteenth; `0x80` infrared (weaves beyond `0x3200`, its lead not cut by
jamming); `0x100` with 8 the terrain ahead + 100 m; `0x200` climbs 1.5 times as high, gains speed diving.

**The kinds by guidance** (the low byte): `0x11` R-60, AIM-9P and two SAMs (rear infrared), `0x12` R-73, R-27T, R-40TD
(infrared), `0x13` R-27R, R-33E, R-23, the large SAMs (semi-active), `0x14` R-77, AIM-120 (active), `0x20` unguided,
`0x21` PB-250, `0x22` KAB, `0x23` RBK-500, `0x24` BetAB-500, `0x25` Kh-29, Kh-59, `0x26` Kh-25T, `0x28` the command
SAMs, `0x67` Kh-31A, Kh-35, Kh-65, Kh-15, `0x89` Kh-31P, Kh-25P. In tracks newer than `FM12` the first launch of an
Kh-15 (either of its two types, slots 26 and 49) writes the later motor table into its type, so every Kh-15 of that
type in such a flight flies with it (its motor burns longer; `data.md` "The weapons' and the avionics' tables"). A
flight's weapon types are therefore its own copy, changed as the flight goes.

## Stations and their release

An aircraft's 12 stations (station 0 the gun), the selected weapon and station, the layout (the stations' places on
the aircraft, `FSIM.LBB`'s by the aircraft type). **The release** (a shell, a rocket or a bomb, at a target for a
bomb) and **the launch** (a missile, with its trail: colour `0xF`, shift 0, width 0, kind 3): the count less one, the
store's mass and drag off the aircraft (the player's flight model's mass and stores' drag), the object made at the
station's place and added to the world; the station emptied (its bit) with its last when its kind says so. A weapon
fired by the object a view follows becomes the view's weapon (the picture's, M6e). **The jettison** (Ctrl+W in the
air): each store a dropped store (an effect of the pylon's kind, `0x140` steps, drag `0x23D`), a jammer pod's ECM
`0xC0`; on the ground the stores reloaded and the decoys refilled.

## Shells and rockets

Made with the shooter's pose moved to the station and its velocity plus the muzzle speed along the nose; their time
`0x90` steps (9 s); collision flags `0xE` (the player's `0xF`), countdown 2. A ground unit's aimed shell (M6b's
launch): flags 4, countdown 1, the terrain (1) too from `FM11`, the nose along the aim. **The step**: the velocity's y
from the fine one before this step's gravity, gravity, the speed, the collision check (a hit: the explosion with the
object hit), at the end of its time the explosion where it is; then finished.

**The gun's lead** (the player's gun, the AI's, the units'): the time of flight from the distance over the closing
speed (the muzzle speed plus the relative velocity along the line, at least 200; the sum wraps in 16 bits, kept), the
drop `0x4E7A × t >> 19`, for an aircraft shooter a correction by its turn; its result the time `>> 4`.

## Bombs

Not a free fall: a curve. The direction level (the nose without its y), the horizontal speed slowing by a deceleration
until it stops (then straight down), the vertical fine speed toward a terminal one (-100; -70 under a parachute) by
gravity. With a target the deceleration that brings the level motion to rest over it (`0x1A28` within `0x7F`; less
when the motion would stop before the fall's steps); without one the shooter's up axis `>> 13` pushes it off down, the
deceleration `0x9CF` (a PB-250 `0x139E8`, a BetAB-500 `0x9CF4`). **The fall** (the fire control's aim too): the steps
until it lands. **Its states**: 0 falling, 1 under its parachute (PB-250, BetAB-500), 2 the BetAB's rocket below its
burst height (the speed +4 a step to 400 along the nose, the nose pitched by its up axis `>> 4`); the nose turned to the
velocity by `0x33` (`0x66` under a parachute); others go off at their burst height or on a hit. Collision flags 3. The
original's slip, kept: the kind is read as 32 bits from the shot kind, its high half kept in the object's kind.

## Missiles

Made from an aircraft (flag `0x1000`) with its pose and velocity, pushed ahead or dropped (guidance 2); from the ground
at the launcher, along its aim at speed 10 or straight up at `0x3C` (guidance 4). Collision flags the type's.
**Its step** (each 1/16 s):

1. Before its straight steps are over the nose turns to the velocity (at most `0x99`; the original compares with the
   line of sight's dot: its slip, kept).
2. From step 36 (not for another computer's) the seeker by its kind: infrared (`0x411`, `0x412`): with the sun's light
   not 0 and the line of sight within cosine `0x3DD1` of the sun it takes the sun (state 1, it flies at the sun from
   then on; the sun is the picture's, `sim.md` "What the simulation reads from the picture"); within 12 km every 16
   steps (every step while the target lost its flag 1) the seeker's pick (flag 1, cone `0x3FFD`) may give another
   target. Semi-active (`0x413`) and command (`0x428`): only while the owner's radar target (`avionics.md`: the player's
   lock) is there and the owner alive; they fall through to the active's code. Active (`0x414`): beyond 15 km as those;
   nearer every 16 steps beyond 500 m the pick (flag 2, about 2°). A new target is to be warned again (state 4); the
   missile tells its target once within 12 km (message 7: the player's launch warning, `flight-model.md` "The
   warnings").
3. **Lost** (state 2; its age set to the flight time less 48: it goes off 3 s later; it ends this step where it is):
   no target, a dead target (guidance `0x10`), the target outside the seeker's cosine, or after 8 s closing by less
   than `0x14` a step.
4. **The aim point**: the target's position; `0x10` leads by its velocity × (distance / closing) / 4, less against a
   jamming target (`>>` its ECM's low 5 bits) unless `0x80`, and higher when far (a loft: (distance / 256 − 250) × 32);
   passing it within this step it goes off there at an aircraft (flag 8), the damage scaled by the hit's angle
   (`(|nose · target's nose| + 0xCCC) / 0x4000`); `0x20`, `0x40` climbing paths; 8 the held height (40 m, 7 m within
   50 km), with `0x100` the terrain ahead + 100 m every so many steps.
5. The nose turned toward the aim point by the turn limit (onto it when nearer), the velocity the speed along the
   nose; `0x80` weaves while more than 400 m off; the speed by the motor table (walked entry by entry: back while
   the age is below the entry's, on while the next entry's is, a few past their table's end: `data.md` "The weapons'
   and the avionics' tables"; above the largest speed less a sixteenth instead); `0x200` a dive held by the height.

At its flight time or with health 0 it goes off (the explosion), leaves a trail at a point (colour 7, shift 4, width
`0x10`, kind 2), becomes kind `0x49` in state 8 (its motor past the burning entries) and stays a while. A message 2 to a
semi-active or command missile drops its target (the radar's lock lost). **The seeker's pick**: the objects with the
flag within ±`0x5780` of the wanted distance in its cone; among equals the last found.

## Decoys

The player's: a count from its start (refilled with the stores), Q in the air every `0x20` steps while any are left and
the decoys have not failed: behind the aircraft a puff (kind `0x7F`) and two decoys (kind `0x14`) to its sides, each
with a trail (colour 7, shift 4, width `0x10`, kind 3), sound 12. A decoy is an effect whose kind has flag 1 (infrared)
or 2 (radar): from `FM11` made with flag 2 kept only on a draw of 3 not 0, else flag 1 kept only on a draw of 2 not 0;
flag 1 goes at age `0x50`, flag 2 at `0x60`; the seekers' picks see them. The AI's decoys: M6b's choice, this code.

## Effects

Smoke, fire, debris, splashes, decoys, the drag chute, dropped stores: an object with its age, time, scale (`0x4000` 1,
the drawn axes scaled; 0 not), drag and fine velocity. Made **along** a direction at a speed, **moving** with a
velocity (with no scale its identity to send; the decoys' chances above), or **still** (identity axes, no velocity, never
moving). **Its step**: age + 1, finished past its time; the decoy flags' ages; a moving one slowed by its drag, falling,
resting on the ground (finished there with flag `0x100`). **The drag chute** (the player's in its update, the AI's at
its landing and in formation): kind `0xAE` lying under the aircraft along its nose, `0x280` steps, never moving (it is
`AIR6`'s step 7,250 and `AIR6_LANDING`'s 13,648).

## The collision's box test

The look of `sim.md` "The collision check" that finds an object within a step: in the object's frame (its pose
inverted and composed with the mover's) each of the mover's points (the player's five, any other its centre) and the
same point one step of the relative velocity (× 8) later against the object's box (its kind's half length, height,
width, indexed by the whole kind: kept); a hit below `0x800` of the step moves the mover that far along its velocity and
is a hit (0); else the nearest miss `>> 11` (at least 1; `0x4000` with nothing near) as its steps. A map's object tested
becomes a passing ground object while tested (its axes turned twice below `FM15`). The result: 1 the ground (the object
put onto it), 2 a map's object, 4 a moving object.

## Hits

**The explosion** (a weapon going off at a point, the object hit or none): the effects of the warhead's kind (1, 2
shells: one on the object hit, one more below or above 20 m; 3 air-to-air missiles; 5 bombs and air-to-ground
missiles, scaled by the damage; 6 rockets, PB-250, OFAB-250, RBK-500; 7 BetAB-500, BRAB-25 (only with a damage of 100
or less); 8 ZAB-500; 9 OAB-25; 10 the crash's, at the source: M6d), its sound (13..16 by the kind, played when the
player's distance `>> 15` is below twice the damage), a crater where the source is when low enough (the map's hits'
and craters' lists, for the debriefing); then a direct hit on an object without `0x800` damages it alone, else the
damage around (below) and to every aircraft (`0x10000`, health above 0) within the radius + 10 m. The player's own
weapon on the player does 1000. A runway hit holds the runway for `0xF00` or `0x2580` steps by the damage.

**The damage to one object**: off its health; at 0 or less destroyed (an aircraft: its destruction's event 2 steps
later, M6d), its owner told, the debriefing's event (M6d).

**The damage around a point** (`sim.md` "Ground objects and units" "The query"): the map cells' objects within the
radius + 200 m, each hit within the radius plus its kind's radius; at 0 or less its **destruction**: an event due in 2
steps, starting at stage 0 for an incendiary (warhead 8), 1 for kinds with flag `0x400`, else 3. Its run first, for a
mission's object (an id): out of the world, its record marked destroyed with its wreck's kind, out of its cell entry,
kept for the debriefing. Then by stage: 0 wait 24 steps; 1 a fire (kind `0x112`) scaled by its radius (below 61),
20 steps; 2 a smoke plume, on to 3; 3 an explosion (`0x106`, a ship's `0x107`) unless the kind has a detail level, 32
or 12 steps; 4 the kind its wreck (none: out of its cell), done.

**The smoke plume**: the object it rises from, its size, its age (negative: a delay); finished when its object leaves
the world, or after `0x12C0` steps without one.

## What M6d adds

An aircraft hit: the player's damage by parts and systems (its failures), an AI aircraft's destruction, the pieces and
the crash's explosion (`KVOTCHUR`'s step 1,857), the ejection seat, the debriefing (`debrf.tmp` byte for byte).

## The trace

The fields the recorder writes from M6c step 1 (`trace.md` "The avionics' and the weapons' fields"): every weapon's,
effect's and plume's state and every object's ECM byte as object fields, an aircraft's stations, the player's decoys,
the still objects (their health) and the hits and craters the explosions keep on the map; this program's simulation
writes them as M6c's steps land.

## Tests

Planned: each object's step on hand-worked values (every platform) and against the original's own over random states
(Windows x86); the reference flights (`verification.md` "M6c's references").
