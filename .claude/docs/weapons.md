# weapons

## Overview

The weapons as objects of the world and what they do when they go off: the stations' release, shells and rockets,
bombs, missiles, the decoys, the effects (smoke, fire, debris, the drag chute, dropped stores) and the hits on the
ground (the explosion, the damage, the destruction of a ground object). State: M6c (with M6d's hits on the ground,
`.claude/plans/roadmap-plan.md`) in progress: the weapon types' tables, read whole from `FSIM.LBB` (M6c step 2,
`data.md` "The weapons' and the avionics' tables"); the effect object, the drag chute, the decoys and the stores
jettisoned built (M6c step 6: "Effects", "Decoys", "Stations and their release"); the shells and rockets with their
release built and **verified** (M6c step 5's first piece: "Shells and rockets"), going off only noted until the hits are
joined to them; of the bombs and missiles the routines they share with the fire control's aims built and **verified** (M6c step 4: the gun's lead, the bombs' fall, the
seeker's pick, the ray to the ground); the rest **planned**, **read** 2026-12-22 from the analysis of the program.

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
- `src/sim/Effect.h`, `src/sim/Effect.cpp` — the effect object (its three makings, its step and moves), the effects'
  store, the drag chute dropped, an aircraft's decoys, the player's decoys' count ("Effects", "Decoys").
- `src/sim/Stations.h`, `src/sim/Stations.cpp` — the stores jettisoned (`Stations::jettison`; the stations' loading:
  `sim.md` "The player's aircraft").
  `Stations::release` and `Stations::launch`, called by the trigger (`avionics.md` "The fire control"): a gun's shell and
  a rocket released; a bomb only counted and its mass and drag taken off, no object made; `launch` empty.
- `src/sim/MovingObject.h`, `src/sim/MovingObject.cpp` — what the effects and the weapons are made from, and their moves.
- `src/sim/Weapon.h`, `src/sim/Weapon.cpp` — what the weapons in the air share, and the one place they go off at
  (`weaponGoesOff`: the seam to the hits; until they are joined it only notes the last one in `World::wentOff`).
- `src/sim/Shell.h`, `src/sim/Shell.cpp` — a shell or a rocket ("Shells and rockets").
- `src/sim/WeaponStore.h`, `src/sim/WeaponStore.cpp` — the flight's slots for the weapons in the air.
- `src/sim/GunLead.h`, `src/sim/GunLead.cpp` — the gun's lead ("Shells and rockets").
- `src/sim/GroundRay.h`, `src/sim/GroundRay.cpp` — a ray to the ground, a shot's time to it and its drop.
- `src/sim/BombFall.h`, `src/sim/BombFall.cpp` — where and when a bomb lands ("Bombs").
- `src/sim/SeekerPick.h`, `src/sim/SeekerPick.cpp` — the seeker's pick and the infrared range ("Missiles",
  `avionics.md` "The radar and the EOS").
- `src/sim/PlayerCommand.cpp` — Q (the decoys), Ctrl+W (`PlayerAircraft::storesKey`: the stores jettisoned or
  reloaded), a store's mass and drag off the player's (`releaseStore`).
- `tests/unit/sim/EffectTests.cpp`, `tests/unit/fsimcode/EffectOriginalTests.cpp` — the effects, the decoys and the
  jettison (every platform) and the effect's routines against the original's (Windows x86) ("Tests").
- `tests/unit/sim/WeaponsTests.cpp`, `tests/unit/fsimcode/WeaponsOriginalTests.cpp` — the release, the shells and the
  rockets, the same two ways ("Tests").

Planned in `src/sim/` (the bombs' and the missiles' objects, the hits) with their tests in `tests/unit/sim/`
and `tests/unit/fsimcode/`.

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
station's place and added to the world. A gun's or a rocket's station is emptied (its bit) by any shot, whatever its
count, when the shot's kind is the pylon's or the pylon is `0xCE`; the gun's own (station 0) sets its bit at every shot.
An empty station gives nothing. Built and **verified** 2026-12-22 for guns and rockets; the bombs' and the missiles'
objects **planned**.
A weapon fired by the object a view follows becomes the view's weapon (the picture's, M6e). A store's release takes
its mass `<< 10` off the player's flight model's mass and its drag off the stores' drag (another aircraft's nothing).

**The jettison** (Ctrl+W, the player's: `PlayerAircraft::storesKey`; **read**, built, tested on hand-worked values;
`CAS_1_LIVE`'s at step 701 waits for its gate): in the air while the roll rate's and the angle of attack's magnitudes
(each in 32 bits from 16, compared as 16) are below `0xCC` and `0x38E`, the first loaded pair of the aircraft's
layout's stations (`Stations::jettison`): from station 1 on, an empty station moves the search's end (station 3) one
further, a loaded one at or past the end stops it; each loaded one: a jammer pod's (kind `0x1000`) jamming off and to
send (ECM `& ~0x42 | 0xC0`); its count added to the rounds and 0; a dropped store at the station's place (the layout's
point turned by the aircraft's axes) moving with the aircraft's velocity less its up axis `>> 10` (an effect made
moving, of the pylon's kind as 16 bits sign-extended, `0x140` steps, drag `0x23D`, without its kind's flag `0x10`,
with `0x100`: it is finished when it lands; drawn with three state words of 0); **one** store's mass and drag off the
player's whatever the count (the original's); the station empty, its bit in the emptied; it stops after an even
station. Then cockpit `0x1000` (`kCockpitReload`) on; the fire control's selection loses the stations that went and
their rounds (`avionics.md` "The fire control"). **The reload**, on the ground at rest with `0x1000` on: the stations loaded again from the
group's record, the mass the fuel, the empty mass and each of the layout's stations' stores `<< 10`, the stores' drag
each station's drag × count **added to the drag there** (the original's slip: each reload after a jettison adds it
again), the decoys filled (`0x20`), the mass `>> 12`, `0x1000` off, the empty mass ratio again; the jamming is not
restored.

## Shells and rockets

**Read**; built (`Shell`, M6c step 5); **verified** 2026-12-22: the two makings, the step and the moves against the
original's ("Tests"); `CAS_1` to step 740 and `CAS_1_LIVE` to 74, their first rocket's hit.

Made with the shooter's pose moved to the station and its velocity plus the muzzle speed along the nose; their side
stays 0; their time `0x90` steps (9 s; `0x50` for a type without the kind bits `0x300`); collision flags `0xE` (the player's `0xF`), countdown 2. A ground unit's aimed shell (M6b's
launch): flags 4, countdown 1, the terrain (1) too from `FM11`, the nose along the aim. **The step**: the velocity's y
from the fine one before this step's gravity, gravity, the speed, the collision check (a hit: the explosion with the
object hit), at the end of its time the explosion where it is; then finished. The object is named only when the check
met a moving one. The moves are every moving object's ("Effects").

**The store** (`WeaponStore`, beside the world: `LoadOptions::weaponStore`): 2,048 slots, one free again by the effects'
rule; a weapon past them, or without a store, is counted in `weaponsNotMade` (the headless flight logs it).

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

**Read**; built (M6c step 6); **verified** 2026-12-22: `SWEEP1`'s player's pair at step 413 (its puff, decoys and
trails at every step to 689, with M6c step 3's navigation, which brings the flight there), and the effect's routines
against the original's ("Tests").

- **The player's** (`PlayerDecoys`): a count `0x20` filled at its placing and at the stores' reload, the clock of the
  next drop allowed 0. Q in the air (not on the wheels, regime 0) while the dispenser has not failed (failure `0x200`,
  which also takes the count to 0), the clock not below the next drop's (unsigned) and any are left: the count less 1,
  the next drop the clock + `0x20`, the decoys dropped, then sound 12 queued (`player.decoys.*` in the trace).
- **The drop** (`dropDecoys`, any aircraft): the centre a third of its kind's radius `<< 5` behind it (`/ -3`, the
  32-bit point turned by its pose with 64-bit products), the velocity its own plus its up axis `>> 8` (16 bits); a puff
  (kind `0x7F`, `0x140` steps, drag `0x2333`) there with it; then the right decoy (kind `0x14`, `0xA0` steps, drag
  `0x51E`) at the centre plus the right axis `>> 7`, thrown with the velocity plus the right axis `>> 10`, and its trail
  (colour 7, shift 4, width `0x10`, kind 3: the missile's bit dropped, so 2), then the left one (drag `0x3D7`) the other
  way and its trail; each made moving and added in that order (the ids in turn). A decoy not made (the store full)
  still gets its trail, which follows nothing (the original's).
- **The chances**: a decoy is an effect whose kind has flag 1 (seen by the infrared seekers: the decoy) or 2 (seen by
  the radar's: the puff); from `FM11` one made moving without a scale keeps flag 2 only on a draw of 3 not 0, else flag 1
  only on a draw of 2 not 0 (the simulation's generator: `random.sim`); `FM10` keeps them. Flag 1 goes at the age
  `0x50`, flag 2 at `0x60`; the seekers' picks see them (M6c step 5).
- **The AI's**: when its decoy countdown (`ai.decoy_in`) set by its missile defence (M6b) runs down to 0 in its step,
  the same drop (built, waiting for M6b to set the countdown).

## Effects

**Read**; built (M6c step 6, `Effect`); **verified** 2026-12-22: the makings, the step and the moves against the
original's own over random states ("Tests"); the drag chutes of `AIR6_LANDING` (the AI's, step 13,648: the flight
whole), `AIR6` (the player's at step 7,250, with M6c step 3's navigation; the AI's at 7,530: the track whole),
`KVOTCHUR`'s landing wingman's at step 7,875 (to the track's end, with the fields M6d's crash and the navigation own
noised).

Smoke, fire, debris, splashes, decoys, the drag chute, dropped stores: an object with the clock it was made at, its
age, time (finished past it), scale (`0x4000` 1, the drawn axes scaled; 0 not), drag (of `0x4000` a step; below 0 it
never moves) and fine velocity (`<< 14`).

- **Made** (each as the original's moving object: the kind's flags, bits 11..15 left out, with `0x7000`; the kind's
  health as 16 bits unsigned; side 0; the identity at the origin; the clock taken; then): **along** a direction at a
  speed (`makeAlong`: the nose the direction, the up axis straight up, a vertical direction's up axis along x, a zero
  direction's nose along x; the velocity the speed's low 16 bits times the nose as made in x and the direction itself in
  y and z, `>> 14`; the speed kept whole; drag `>> 4`; no scale), **moving** with a velocity (`makeMoving`: the nose along
  it, the speed its length as 16 bits, drag `>> 4`, the decoys' chances above), or **still** (`makeStill`: the identity
  axes, no velocity, drag -1; its fine velocity what memory held: nothing reads it). The axes are made orthonormal, the
  fine pose and the drawn pose taken from the pose.
- **Its step** (1/16 s): the age + 1; finished when the time is below it; flag 1 off at the age `0x50`, flag 2 at
  `0x60`; a speed of 0: nothing more; on the ground (the height not above 0): the velocity and speed 0, the height 0,
  finished when it is a weapon's (`0x100`: a store jettisoned); a drag above 0: the fine velocity's y less gravity
  (`0x4E7A`), then each part less its product with the drag (64 bits `>> 14`); a drag of 0: gravity only; below 0:
  nothing; the velocity the fine one `>> 14`; every 4th age the nose the fine velocity brought to 14 bits, the axes made
  orthonormal, the speed the velocity's length. The pose's position never by the step.
- **Its moves** (as every moving object of the original): below `FM15` once a step after the objects, the velocity on
  the position; `FM15` each 128 Hz step, the velocity on the fine position and the position from it (`>> 3`); so a
  moving effect lands where its 128 Hz moves bring it, and the step's height 0 on the ground is the fine position's
  again at the next move.
- **The drag chute** (`dropDragChute`): kind `0xAE` lying on the ground at the aircraft's x and z (height 0), made
  along its nose at the speed 0, `0x280` steps, drag -1: it never moves. Dropped by the player's update when its chute
  switch is on below the speed `0x32` or above 200 (before the switch is turned off), by the AI's landing when it stops
  below `0x28` (a type with flag `0x80`), and by a glued wingman whose own chute is on when its leader's is off (every
  16 steps, before it takes its leader's switches).
- **The store** (`EffectStore`, beside the world: `LoadOptions::effectStore`): 512 slots; a slot is used again once its
  effect has left the world (removed: id 0, not alive) and no trail in the world follows it (the original's counted
  reference keeps an object while a trail holds it). One past them, or any without a store, is counted in
  `effectsNotMade` (the headless flight logs it: the flight is not the original's).
- **Their makers still to come**: the explosions' and the destructions' smoke, fire, debris and splashes (M6c step 7:
  made along, moving or still by the warhead's kind and the destruction's stages), a crash's and a destroyed aircraft's
  (M6d). The picture: the effect's two state words (0 and its age) and its scale on the drawn axes, a dropped store's
  three words of 0 (M6c step 9).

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
writes them as M6c's steps land: `effect.*` and `player.decoys.*` from step 6, `ecm`, `stores.*` and `weapon.*` with
step 5's shells and rockets.

## Tests

- `tests/unit/sim/EffectTests.cpp` (every platform): the drag chute (its place, flags, time, never moving), Q's puff,
  decoys and trails (their order, ids, places, velocities, drags, the trails' kind) and when Q does nothing (too soon,
  failed, none left, on the ground), the chances from `FM11` and the failure taking the count, the step (gravity and
  drag on hand-worked values, the flags' ages, the nose, the end, on the ground, a weapon's finished there, still,
  along a vertical), the store's slots (held by a trail), the jettison (a pair, the jammer's ECM, the mass and drag, the
  dropped store) and the reload.
- `tests/unit/fsimcode/EffectOriginalTests.cpp` (Windows x86, with the game): the three makings into a zeroed object
  (the four versions, the generator, random kinds and arguments, vertical and zero directions), the step and the two
  moves against the original's own, 200,000 random states each.
- `tests/unit/sim/WeaponsTests.cpp` (every platform): the gun's shell at its station, the rounds and the mass, a pod
  kept and a large rocket's station emptied, an empty station, gravity and the end on the sea, the time's end, an aimed
  shell's time, the store's slots.
- `tests/unit/fsimcode/WeaponsOriginalTests.cpp` (Windows x86, with the game): a shell fired and aimed (100,000 random
  states each), its step (150,000), its moves and a station's release (50,000 each) against the original's own; the
  collision check is this program's on both sides.
- Planned: the bombs' and the missiles' steps the same way; the reference flights (`verification.md` "M6c's references").
