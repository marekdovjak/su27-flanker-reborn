# weapons

## Overview

The weapons as objects of the world and what they do when they go off: the stations' release, shells and rockets,
bombs, missiles, the decoys, the effects (smoke, fire, debris, the drag chute, dropped stores) and the hits on the
ground (the explosion, the damage, the destruction of a ground object), an aircraft's crash and destruction. State: M6c
and M6d (`.claude/plans/roadmap-plan.md`) in progress: the weapon types' tables, read whole from `FSIM.LBB` (M6c step 2,
`data.md` "The weapons' and the avionics' tables"); the effect object, the drag chute, the decoys and the stores
jettisoned built (M6c step 6: "Effects", "Decoys", "Stations and their release"); the hits on the ground built (M6c
step 7's first half: "The collision's box test", "Hits", "The smoke plume"), made by the weapons in the air, built
and released by the player's aircraft (M6c step 5: "Shells and rockets", "Bombs", "Missiles"); an aircraft's crash, its destruction and the ejection seat built (M6d steps 1, 2 and 4: "An aircraft's
crash", "An aircraft's destruction", "The ejection seat"); of the shells, bombs and missiles the routines they share with the fire control's aims built and **verified**
(M6c step 4: the gun's lead, the bombs' fall, the seeker's pick, the ray to the ground); the rest **planned**, **read**
2026-12-22 from the analysis of the program.

## Scope

Owns: the weapon types as the simulation uses them, an aircraft's stations' release and jettison, the objects of the
shells and rockets, bombs, missiles, effects and smoke plumes, their steps and collisions (the box test included), the
explosion, the damage to one object and around a point, a ground object's and an aircraft's destruction, the crash, the
ejection seat. Does not own: the fire control that fires the player's (`avionics.md`), the AI's and the units' choice to fire (`ai.md`), the stations' loading
(`sim.md` "The player's aircraft"), the trail object (`sim.md` "Trails"), the collision check's three looks (`sim.md`
"The collision check"), what a system failed does and the player's flight once destroyed (`flight-model.md`), an AI's
destroyed mode (`sim.md` "AI aircraft"), what a hit does to the player's systems (`flight-model.md` "A hit on the
player"), the debriefing (`debriefing.md`),
the tables' places in `FSIM.LBB` (`data.md`).

## Key Files

- `src/data/WeaponTables.h`, `src/data/WeaponTables.cpp` — the weapon types whole, the motor tables, the stations'
  layouts, the crash's warhead (`data.md` "The weapons' and the avionics' tables").
- `src/sim/Effect.h`, `src/sim/Effect.cpp` — the effect object (its three makings, its step and moves), the effects'
  store, the drag chute dropped, an aircraft's decoys, the player's decoys' count ("Effects", "Decoys").
- `src/sim/Collision.h`, `src/sim/Collision.cpp` — the box test and its segment (`boxTest`, `segmentInBox`), in the
  collision check's looks ("The collision's box test"; the looks: `sim.md` "The collision check").
- `src/sim/Hits.h`, `src/sim/Hits.cpp` — a weapon going off (`explode`, the one entry of the weapons and the crash),
  the damage to one object and around a point, a ground object's destruction, an aircraft's ("An aircraft's
  destruction"), the lists of the map's hits and craters and their store ("Hits").
- `src/sim/SmokePlume.h`, `src/sim/SmokePlume.cpp` — the smoke plume and its slots ("The smoke plume").
- `src/sim/EjectionSeat.h`, `src/sim/EjectionSeat.cpp` — the ejection seat, its parachute and their slots ("The
  ejection seat").
- `src/sim/Stations.h`, `src/sim/Stations.cpp` — the stores jettisoned (`Stations::jettison`; the stations' loading:
  `sim.md` "The player's aircraft").
  `Stations::release` and `Stations::launch`, called by the trigger (`avionics.md` "The fire control").
- `src/sim/MovingObject.h`, `src/sim/MovingObject.cpp` — what the effects and the weapons are made from, and their moves.
- `src/sim/Weapon.h`, `src/sim/Weapon.cpp` — what the weapons in the air share, and the one place they go off at
  (`weaponGoesOff`: noted in `World::wentOff`, then `explode`).
- `src/sim/Shell.h`, `src/sim/Shell.cpp` — a shell or a rocket ("Shells and rockets").
- `src/sim/DropBody.h`, `src/sim/DropBody.cpp` — `DropBody`, this code's name for the original's bomb ("Bombs").
- `src/sim/GuidedBody.h`, `src/sim/GuidedBody.cpp` — `GuidedBody`, this code's name for the original's missile
  ("Missiles"). The code uses these two general names; the trace's fields keep `bomb.*` and `missile.*`.
- `src/sim/TerrainAhead.h`, `src/sim/TerrainAhead.cpp` — the look at the terrain ahead, the AI aircraft's (`sim.md` "AI
  aircraft") and a cruising missile's.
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
- `tests/unit/sim/HitsTests.cpp`, `tests/unit/fsimcode/HitsOriginalTests.cpp`, `tests/unit/sim/HitsGameTests.cpp` —
  the box test, the hits and the plume (every platform), against the original's own routines (Windows x86) and against
  the recorded attack demos (the desktop) ("Tests").

- `tests/unit/sim/EjectionSeatTests.cpp` — the ejection seat (every platform; against the original's own and the
  recordings in the two files above).

Planned in `src/sim/` (M6e) with their tests in `tests/unit/sim/`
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
A missile's and a bomb's station is emptied with its last one. An empty station gives nothing. Built and **verified**
2026-12-22 ("Tests").
A weapon fired by the object a view follows becomes the view's weapon (the picture's, M6e). A store's release takes
its mass `<< 10` off the player's flight model's mass and its drag off the stores' drag (another aircraft's nothing).

**The jettison** (Ctrl+W, the player's: `PlayerAircraft::storesKey`; **read**, built, tested on hand-worked values;
the same in `CAS_1_LIVE` at step 701, **verified** 2026-12-22): in the air while the roll rate's and the angle of attack's magnitudes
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
again; `corrections.md`), the decoys filled (`0x20`), the mass `>> 12`, `0x1000` off, the empty mass ratio again; the jamming is not
restored.

## Shells and rockets

**Read**; built (`Shell`, M6c step 5); **verified** 2026-12-22: the two makings, the step and the moves against the
original's ("Tests"); `CAS_1` whole.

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

**Read**; built (`DropBody`, M6c step 5); **verified** 2026-12-22 against the original's own ("Tests") and by `CAS_2`,
`CAS_3` and `GATTACK1` to `GATTACK3` whole. 256 slots in the `WeaponStore`.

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

**Read**; built (`GuidedBody`, M6c step 5); **verified** 2026-12-22 against the original's own ("Tests") and by
`PINPOINT` and `PINPOINT_LIVE` whole (a KAB-500 and a Kh-29). 256 slots in the `WeaponStore`. The two types with the
later motor table take it by the flight's version (`GuidedBody.cpp`), where the original writes it into its types at
the first missile made after `FM12` and keeps it for the program's life. A combat unit and a unit with a tracking radar
answer that they guide whether they track or not.

Made from an aircraft (flag `0x1000`) with its pose and velocity, pushed ahead or dropped (guidance 2); from the ground
at the launcher, along its aim at speed 10 or straight up at `0x3C` (guidance 4). Collision flags the type's.
**Its step** (each 1/16 s):

1. Before its straight steps are over the nose turns to the velocity (at most `0x99`; the original compares with the
   line of sight's dot: its slip, `corrections.md`).
2. From step 36 (not for another computer's) the seeker by its kind: infrared (`0x411`, `0x412`): with the sun's light
   not 0 and the line of sight within cosine `0x3DD1` of the sun it takes the sun (state 1, it flies at the sun from
   then on, along the sun's direction as the picture last refreshed it, every 9th picture: so its path follows the
   pictures' moments, `sim.md` "What the simulation reads from the picture"; **verified** 2026-12-24 by four survey
   tracks flown with their recordings' frames, `verification.md` "M6g's survey"); within 12 km every 16
   steps (every step while the target lost its flag 1) the seeker's pick (flag 1, cone `0x3FFD`) may give another
   target. Semi-active (`0x413`) and command (`0x428`): only while the owner's radar target (`avionics.md`: the player's
   lock) is there and the owner alive; they fall through to the active's code. Active (`0x414`): beyond 15 km as those;
   nearer every 16 steps beyond 500 m the pick (flag 2, about 2°). A new target is to be warned again (state 4); the
   missile tells its target once within 12 km (message 7: the player's launch warning, `flight-model.md` "The
   warnings").
3. **Lost** (state 2; its age set to the flight time less 48: it goes off 3 s later; it ends this step where it is):
   no target, a dead target (guidance `0x10`), the target outside the seeker's cosine, or after 8 s closing by less
   than `0x14` a step. Another computer's missile whose target is not known here yet flies straight on, not lost
   (`network.md` "Objects' states").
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
trails at every step, with M6c step 3's navigation, which brings the flight there), and the effect's routines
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
- **The AI's**: when its decoy countdown (`ai.decoy_in`), drawn when a missile goes for it (`ai.md` "A missile evaded"),
  runs down to 0 in its step, the same drop (**verified** 2026-12-22: `SWEEP3`, `T_A2A`).

## Effects

**Read**; built (M6c step 6, `Effect`); **verified** 2026-12-22: the makings, the step and the moves against the
original's own over random states ("Tests"); the drag chutes of `AIR6_LANDING` (the AI's, step 13,648: the flight
whole), `AIR6` (the player's at step 7,250, with M6c step 3's navigation; the AI's at 7,530: the track whole),
`KVOTCHUR`'s landing wingman's at step 7,875 (the track whole).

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
- **The store** (`EffectStore`, beside the world: `LoadOptions::effectStore`): 1,024 slots; a slot is used again once its
  effect has left the world (removed: id 0, not alive) and no trail in the world follows it (the original's counted
  reference keeps an object while a trail holds it). One past them, or any without a store, is counted in
  `effectsNotMade` (the headless flight logs it: the flight is not the original's).
- **Their other makers**: the explosions and the destructions ("Hits"), a crash's and a destroyed aircraft's. The picture: `scene.md` "The bodies' state words".

## The collision's box test

**Read** 2026-12-22; **verified** 2026-12-22 against the original's own routines over random objects (x86, "Tests") and
by `SHOW_96`: with only the simulation's generator noised its whole track agrees (13,535 steps), the AI aircraft's check
at step 6,645 with it.

The look of `sim.md` "The collision check" that finds an object within a step: in the object's frame (its pose
inverted and composed with the mover's) each of the mover's points (the player's five, `data.md`; any other its centre)
and the same point one step of the relative velocity (× 8) later against the object's box (its kind's half length,
height, width, indexed by the whole kind: kept); a hit below `0x800` of the way moves the mover that far along its
velocity and is a hit (0); else the nearest `>> 11` (at least 1; `0x4000` with nothing near) as its steps.

**A map's object tested** becomes a passing ground object while something holds it: side 0, no id, in no list, its
health the entry's, tied to the entry; its axes turned by the heading and then back by it, once from `FM15` on and twice
below it (the original's: so the box stands unturned from `FM15`, turned the wrong way below). Let go by the last holder
it leaves its health in the entry. This code keeps 1,024 of them (`GroundStore::kMaxPassing`; one past them is counted
in `passingNotMade`, which the headless flight logs), the fire control's aim point and lock on a map's object among them
(`avionics.md`): one count of the holders for all (`SimObject::holds`, by `ObjectHold` or `holdGroundObject`).

The check's result: 1 the ground (the object put onto it), 2 a ground object, 4 a moving object (`Collision::hitObject`,
its id). The player's own check (flags 7) ends the flight at a hit (`sim.md` "The collision check").

## Hits

**Built** 2026-12-22 (M6c step 7's first half), called by the weapons in the air (`weaponGoesOff`).
**Verified** 2026-12-22 in two ways ("Tests"): 5,000 scenes of explosions, damage and destructions to the wrecks give the
same as the original's own routines (every warhead kind), and the recorded attack demos' weapons, given to `explode`
where they ended, make the recorded effects, plumes, hits and craters.

**The entry**: `explode(world, source, at, warhead, hit)`: the source the weapon's object, `at` the point (changed: a
blast of kind 5 at 100 m (`0xC80`) or lower is put on height 0; usually the source's own position, which then moves with
it), its type's warhead, the object hit or null. How each weapon calls it (**verified** 2026-12-22): a shell or a rocket at its
own place, `hit` the moving object its check met, else null, null too at its lifetime's end; a bomb always with null, at
its check's hit or at its burst height or lower; a missile with null at its check's hit, and at the target's position
with the target when it passes it.

**The explosion**, nothing with a damage of 0 or less:

| Warhead kind | Weapons | Effects (life in steps) | Sound |
|---|---|---|---|
| 1, 2 | shells | on the object hit a piece `0x10B` (`0x50`); at the point below 20 m (`0x280`) `0x10D` (`0x20`), else `0x104` (4) | 14 |
| 3, 4 | air-to-air missiles | `0x10A` (`0xB0`); on the object hit `0x136` moving with it (`0x18`) and four pieces `0x10B` (`0xA0`) | 15 |
| 5 | bombs, air-to-ground missiles | `0x10C`, a missile's `0x106` (`0xD8`), scaled by the damage / 1,500 | 16 |
| 6 | rockets, PB-250, OFAB-250, RBK-500 | `0x10C` (`0x100`), scaled by the radius / 75 | 14 |
| 7 | BetAB-500, BRAB-25 | up to a damage of 100 `0x10D` (`0xE0`), above it `0x105` (`0x20`) | 16 |
| 8 | ZAB-500 | `0x111` on height 0 along the weapon's nose (`0xA0`) | 16 |
| 9 | OAB-25 | `0x105` (`0x20`), scaled by the radius / 100 | 16 |
| 10 | an aircraft's crash ("An aircraft's crash") | at the source `0x10A` (`0x130`) and the fire `0x112` (`0x18`) scaled by 4 × its half length, moving with it without health | 14 |

A scale of 1 or more is 0 (the model's own size). A piece has the hit object's velocity and a random part (three draws of
the simulation's generator: z, y, x; ±100 across, ±50 up for a shell, ±100 for a missile) and the drag `0xCCC`. Then:

- **The sound** is queued unless the distance from the player `>> 15` is twice the damage or more; its shift is how often
  the distance `>> 11` is halved until it is within twice the damage.
- **A crater** when the point's height `>> 5` is below the warhead's radius and the source's kind has a wreck: an entry
  of that kind in the map's cell at the source (not at the point: kept), and one in the craters' list. The original
  leaves its heading what its memory held (**verified** 2026-12-22: each recorded crater is the same turned so, a
  heading of its own in every run, `verification.md` "The pictures' ratchet"); here 0. The entry is there for the same explosion's damage.
  **The heading moves later hits** (**verified** 2026-12-24, `KH-35_N1`): the entry is a map's object to the
  collision's box test ("The collision's box test"), turned by that heading (below `FM15` the wrong way). At step
  6,744 of `KH-35_N1` a shell (kind 87) passes 0.8 of a step from a shell's crater of the same flight (kind 75, a box
  512 × 192 × 512): the original's box, turned, is met at that share of its step (the effect at y 1), this program's,
  unturned, is missed and the shell meets the sea (y 0, z 3 units on). With that one crater turned by 5,357 here (a
  trial, not kept) the hit falls on the original's point and the flight agrees to 6,746, where the next shell meets
  another crater a unit off. The heading is the weapon object's field no constructor sets (heap memory, a value of
  each run's own), so this program cannot know it: `KH-35_N1` stays at 6,744. The same is the likeliest cause where
  a pair of the original's runs parts by a hit's place (`map.hits.hash` with `map.craters.hash`, an effect 140 to 190
  units up, in a box's height: `URBACK`, `KMGU`, `OFAB-250`, `DUR_RWY`, `TB_D2_M1`; **guess**).
- A source of another computer (`0x80000`) stops here.
- **The object hit**, when not on the ground (`0x800`), takes the damage alone. Else the damage around the point, a
  hit kept for the map, and the damage to every aircraft (`0x10000`, health above 0) nearer than the radius + 10 m;
  1,000 to the player when the source is the player's aircraft itself (its crash; not its weapon).

**The damage to one object** (`damageObject`): nothing without health; off its health; its owner told (the message `0x6`
with the damage, or the one that it is destroyed). An aircraft at 0 or less: its destruction's event 2 steps later
("An aircraft's destruction").

**The damage around a point** (`damageAround`; `sim.md` "Ground objects and units" "The query"): the map cells'
objects within the radius + 200 m, each nearer (across, not up) than its kind's radius and the warhead's takes the
damage, but one destroyed before the mission or without health; a unit is told. A runway (kind `0x148`) hit is busy
for `0xF00` steps in an `FM10` file, `0x2580` in a later one. At 0 or less its **destruction** (`DestructionEvent`)
comes 2 steps later, starting at stage 0 for the warhead 8, 1 for kinds with flag `0x400`, else 3. Each of its runs
first takes a mission's object (an id) out of the world: its record marked destroyed with its wreck's kind, its cell's
entry left without it (kept: until the wreck the entry has its old kind and health, so another hit finds a whole
object there). Then the stage, and the steps to the next:

| Stage | Does | Steps |
|---|---|---|
| 0 the wait | nothing | 24 |
| 1 the fire | `0x112` (`0x18`), scaled by the kind's radius `<< 7` | 20 |
| 2 the plume | a smoke plume at its place, size its radius `<< 5`, age 16, a ship's -128; then stage 3 at once, which comes once more (the original's slip: two explosions, `corrections.md`) | 32 |
| 3 the explosion | `0x106`, a ship's `0x107` (`0xD8`), scaled by the radius `<< 8`; none for a kind of a detail level | 32, or 12 |
| 4 the wreck | the entry its wreck's kind (none: taken out of its cell) | the end |

(A radius above 60: the scale 0.) The original never lets the destroyed object go (a slip, kept): a map's object stays
its entry's passing ground object, the wreck, so a flight that destroys more than this code's 1,024 of them is not the
original's (counted, logged).

**This code's store** (`HitStore`, given by `LoadOptions::hitStore`): 4,096 hits and 4,096 craters (the mission's own
among them), 1,024 destructions at once and one of every aircraft, 1,024 plumes in the world; what finds no room, or no store, is counted
(`World::hitsNotKept`, `destructionsNotMade`, `plumesNotMade`) and logged by the headless flight.

The explosion and every damage are events of the debriefing (`debriefing.md`). **Left out**: what the original tells the
network game, and the destroyed units' records it keeps for a flight saved as a mission (M9).

## An aircraft's crash

**Built** 2026-12-22 (M6d step 1). **Verified** 2026-12-22: the AI's by `KVOTCHUR` (step 1,857; the whole track
agrees), the player's by `SWEEP1` (step 1,061, with its two hits' damage given to it: "Tests").

- **An AI aircraft** whose collision check meets anything (the ground, an object on it, another aircraft): `explode`
  with the crash's warhead (`data.md`; SCE 1.5: kind 10, damage 100, radius 25 m) at its own position, where the check
  put it, with no object hit; then it leaves its flight and is finished. The one it met is damaged only as anything near.
- **The player**, when its step ends the flight (the result 2): it leaves its flight, and with the end codes 2 (crashed),
  3 and 6 (collided) and 9 it explodes the same way; the damage to itself is 1,000. Then it is finished too.
- Both lose their own health by it, so an aircraft's destruction is begun as well: 2 steps later it finds no aircraft of
  that id and is done.

## An aircraft's destruction

**Built** 2026-12-22 (M6d step 2, `AircraftDestructionEvent`). **Verified** 2026-12-22: every stage against the
original's own over 5,000 random scenes (x86), the first two by `CAS_3` flown whole and the recordings of `SHIP1` and
`GATTACK4` (the player's), all four by the recordings of two AI aircraft of `T_A2A` (`FM11`) and of `SHIP1_LIVE`'s player
at 128 Hz ("Tests").

An aircraft whose health is gone is told (the message 5) and its event (type `0x1B`) comes 2 steps later. The event
holds the aircraft's id and a stage; each run looks the aircraft up and, when it has left the world (it met the ground),
is done. It flies on through the stages, the AI in its destroyed mode, the player in its destroyed regime:

| Stage | Does | Steps to the next |
|---|---|---|
| 0 the fire | the effect `0x112` moving with its velocity, falling (drag 0; `0x18` steps), scaled by its half length × 2; a smoke plume that follows it, size its half length | 48 |
| 1 the smoke | a trail that follows it: colour 8, width 4, width's shift 1, short (the original asks for a missile's too, dropped unless its object is one) | 16 × (15 less a draw of 1 - its health; below 3: 2): 32 to 240 |
| 2 the explosion | `explode` with the crash's warhead where it is; then one more `0x112` with its velocity, never moving, scaled by its half length × 8 (0 above `0x780`) | 20 |
| 3 the pieces | four effects of its type's four piece kinds (`data.md`, the type's `0x5F`), `0x1E0` steps, drag `0xCCC`, unscaled, with its velocity and 1/256 of its axes: its right, its nose, its left, its tail in this order; after each a trail at the offset 0 that follows it: colour 7, width `0x10`, shift 4, short. Then the aircraft is finished | the end |

**What it does when told** (the message 5; its flags' lowest four bits off: no mission's target any more):

- **An AI** (**verified** by `T_A2A`'s two: the mode, the flags, the pilot out): no decoys to drop, its target let go, its waypoint the destroyed mode's (`sim.md` "AI aircraft"),
  it leaves its flight. The pilot of a type with flag `0x10` ejects first: flight flag `0x8000`, the seat ("The
  ejection seat").
- **The player** (**verified** by the same three recordings: its regime, rates, targets and flags): the radio's messages
  off, the destroyed regime (`flight-model.md`), the ejection as by its command, its wingman told to lead (twice: the
  ejection's too).

The radio (`ai.md` "The player's orders, the radio and the tail gunner"): an AI of the player's flight calls its
ejection; the player's destruction ends the radio's time.

## The ejection seat

**Built** 2026-12-22 (M6d step 4, `EjectionSeat`). **Verified** 2026-12-22: made, stepped and moved with its parachute
as the original's own over 1,500 random scenes to their ends (x86); the recordings' four seats and two parachutes at every step to
their end or the recording's (`SHIP1` from 3,308, the parachute from 3,524; `GATTACK4` from 442 to the ground after 489;
`CAS_3` from 1,164; `SHIP1_LIVE`, at 128 Hz, from 2,304, the parachute from 2,467) ("Tests"). An AI's: `T_A2A`'s
two with their parachutes.

A pilot that leaves is an object of the world: the seat (kind `0xA`), and later its parachute
(kind `0x11`), a second object of the same class. Made by the player's ejection, by its command or its destruction, and
by the destruction of an AI aircraft whose type ejects. It is added at the message (or the key), so its id comes after
the effects of what hit the aircraft (made in the objects' steps) and before the burning's (the event 2 steps later).

- **Made** at the aircraft's pose moved by the pilot's eye (`scene.md` "The views"; the player's x and y for every
  type, z 0), with its side, velocity and speed, the axes pitched up by `0x305` (17 degrees). The parachute is made at
  the seat, pitched down by `0x800` (45 degrees), with its velocity of the step before.
- **The flags `0x30`** are the player's seat's; the parachute takes them over from it. The original gives them to what
  comes from the player's aircraft or from a seat its outside view follows, and turns the view to the new object: its
  view follows a seat only this way, so here it is a property of the player's (`playersOwn`), without the picture.
- **Its step** ends it below the height `0xC0`, or past the age `0x3C0` (60 s) without the flag `0x10`. Gravity
  (`0x4E7A` a step on the velocity `<< 14`) in all phases but the last:

| Phase | What | Until |
|---|---|---|
| 1 the rocket | the thrust along its up axis | the age reaches the motion's steps |
| 2 over the top | gravity alone; the age stands | the step after its velocity points down |
| 3 the drag | the motion's drag; the up axis turned against its way by `0x133` of `0x4000` a step (on it at once within `0xCD`), the axes made square again | straight against its way (`0x3FEA`): the seat makes its parachute once under 96,000 units (3 km); without one to come, on to 4 when its way is straight down |
| 4 steady | nothing: the velocity stays | the ground |

- **The motions** (`data.md`): the seat's rocket `0x18862` for 17 steps and drag `0x6F`; the parachute's opening
  `0x310C4` for 4 steps and drag `0x9CF`.
- **The count of ejections** (`PlayerAircraft::ejections`, **read**): 0 at the player's placing, 1 after its ejection.
  The original's crash turns the view outside only at 0 (step 8), and its end dialog lets the dead fly on only after an
  ejection.
- **The picture**: its state words (`scene.md` "The bodies' state words"), the view that goes on from it (`scene.md`
  "After an ejection and a crash").

## The smoke plume

**Verified** 2026-12-22: made and stepped as the original's own over 200,000 random states (x86), and in the recorded
attack demos. An object of kind 0 that only steps: at a point, or rising from an object (a burning aircraft's: "An aircraft's destruction");
its size (`>> 2`, 16 bits), its age (below 0 a delay: the picture draws it from 0 on). A step adds 1 to the age; it is
finished when its object has left the world, or without one at the age `0x12C0` (5 minutes).

## Live flight's branches

M6c step 8's audit (2026-12-22), as `sim.md` "Live flight's branches" for M6a: every place where the original's code of
M6c's and M6d's systems (the avionics, the weapons, the effects, the hits, the destructions, the seat) asks the file's
version. Every one was built by the steps before; none asks the player's flag (`0x20000`).

| Where | What the version changes | Checked |
|---|---|---|
| an effect made moving without a scale ("Decoys") | from `FM11` it keeps its decoy flags only by chance | **verified**: x86 over the four versions |
| the radar's lock taken (`avionics.md` "The radar and the EOS") | above `FM12` the direction set at once | **verified**: x86 over the four versions |
| the radar's track (there) | above `FM11` a target beam-on puts the radar out | **verified**: x86 over the four versions; `SHOW_96` (`FM10`) |
| a missile made ("Missiles") | above `FM12` the later motor table for two types | **verified**: x86 over the four versions |
| a missile's target replaced by its seeker; its launch told | above `FM11` the new one told too; the message's argument the missile's id | **verified**: x86 over the four versions |
| an aimed shell ("Shells and rockets") | from `FM11` it looks at the terrain too | **verified**: x86 over the four versions |
| a runway hit ("Hits") | held `0xF00` steps in `FM10`, `0x2580` later | **verified**: x86 over the four versions, `HitsTests.cpp` |
| a map cell's object in the box test and the area damage ("The collision's box test") | below `FM15` its axes turned twice | **verified**: x86 over the four versions |
| a hit on the player (`flight-model.md` "A hit on the player") | above `FM12` its draws end at 16 | **verified**: x86 over the four versions |
| the departure's sideslip (`flight-model.md`) | its sign from `FM11` | **verified**: x86, `FM10` and `FM15` |
| the padlock and the view keys (`scene.md`) | the picture's alone | **verified**: the padlock by x86 over the four versions; the keys **read** |

**The 128 Hz moves**: shells and rockets, bombs, missiles and effects move by the two moves of `MovingObject`, the seat
by its own ("The ejection seat"); below `FM15` once a step after the objects, in `FM15` each 128 Hz step on the fine
position. **Verified**: a shell's, an effect's and the seat's against the original's (x86); `CAS_1_LIVE` (rockets, the
gun) and `PINPOINT_LIVE` (KAB-500, Kh-29) whole, the player's destruction, its pieces and seat in `SHIP1_LIVE_HIT`,
`AIR6_NAV` whole for the navigation, which asks no version. What asks it in the opponents' choice to fire: `ai.md` "By
the file's version".

## The trace

The fields the recorder writes from M6c step 1 (`trace.md` "The avionics' and the weapons' fields"): every weapon's,
effect's and plume's state and every object's ECM byte as object fields, an aircraft's stations, the player's decoys,
the still objects (their health) and the hits and craters the explosions keep on the map; this program's simulation
writes them as M6c's steps land: `effect.*` and `player.decoys.*` from step 6, `ecm`, `stores.*` and `weapon.*` with
step 5's shells and rockets, `bomb.*` and `missile.*` with its other two objects; `still.*`, `map.*` and `plume.*` from step 7's first half.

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
  shell's time, the store's slots; a falling body's curve to its burst height, over a target, under its parachute; a
  guided body launched with its trail, flying to its target and told that it is lost.
- `tests/unit/fsimcode/WeaponsOriginalTests.cpp` (Windows x86, with the game): a shell fired and aimed (100,000 random
  states each), its step (150,000), its moves and a station's release (50,000 each); a falling body let go (100,000
  with a target, 100,000 without) and its step (200,000); a guided body's making (200,000), step (350,000), the word
  that its target is lost (50,000) and a station's launch (50,000), against the original's own. The collision check, the
  seeker's pick and the look at the terrain are this program's on both sides (compared elsewhere).
- `tests/unit/sim/HitsTests.cpp` (every platform): on hand-worked values the way through a box, the box test by the
  player's points and another's place, the damage and what the object is told, a bomb's and a missile's explosion (the
  effect, the sound's shift, the crater, the hit, the aircraft near), a building's and a map's house's destruction by
  their stages, the runway held, an AI aircraft's crash into the sea, an aircraft's destruction by its stages, the
  plume's ends, a world without the store, a hit on the player's systems (the draws, the strengths, the failures, where
  the draws end), a wingman's passed on, an `FM10` aircraft's draw.
- `tests/unit/fsimcode/HitsOriginalTests.cpp` (Windows x86, with the game), against the original's own routines over
  random states: the way through a box (2,000,000), the box test (75,000), the collision check over cells' and moving
  objects (36,000), 5,000 scenes of explosions and damage of every warhead kind with their destructions to the wrecks
  and the aircraft's to their pieces (the effects, trails, plumes, sounds, messages, cells, records, hits, craters,
  airfields, the generator), the plume (200,000), 1,500 ejections from the making to the ground or the age's end with
  the parachutes, some thrown into random states, 500,000 hits told to the player (the strengths, the failures, the
  generator, the shake; what a failed system does is replaced on the original's side).
- `tests/unit/sim/EjectionSeatTests.cpp` (every platform): the player's seat made once at its eye, the rocket and the top
  on hand-worked values, the drag, the parachute under its height, both steady, the ends, the two moves, an AI's by its
  type, a world without the store.
- `tests/unit/sim/HitsGameTests.cpp` (the desktop, with the game and this machine's recordings; without them it says
  so): twelve flights flown whole with this program's own weapons and opponents, every object of the list with what its
  class keeps, the map's hits and craters, the generator and the player's failures compared with the recording at each
  step: the seven ground attack demos (in `CAS_3` the player is destroyed by its own bombs and burns); `SWEEP1` (its two
  hits at 859 and 983, the engine's fire, the crash at 1,061), `SHIP1` (hit twice, destroyed at 3,308), `GATTACK4`
  (destroyed at 442), `T_A2A` (three AI aircraft destroyed, two to their explosion and pieces) and, at 128 Hz,
  `SHIP1_LIVE_HIT` (hit once, destroyed at 2,304, its pieces at 2,502), with the pilots' seats and parachutes.
- The reference flights (`verification.md` "M6c's references").
