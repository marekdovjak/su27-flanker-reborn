# The computer's opponents

## Overview

What the game's computer decides (M6b, `.claude/plans/roadmap-plan.md`): a ground unit's targets, fire channels, mounts
and launches, and an AI aircraft's choice of a target, its air combat, attacks and defence, the orders and the radio of a
flight. State: all of it built: the ground units' fire; an AI aircraft's target and weapons, the air combat, the
messages and orders of its flight, a missile evaded, the attacks on the ground with their targets' claims, the AWACS and
the tail gunner; the player's attack orders and the wingmen's radio; their picture (the units' antennae, the turret, the
radio's boxes, F9's target: `scene.md`).

## Scope

Owns: when and at what a ground unit or an AI aircraft fires, the state it keeps for that, the modes 3 and 5 to 9 and 12
of an AI aircraft, its answers to an attack, the attack orders, the wingmen's radio (what is said and shown when), the
tail gunner and its turret's aim. Does not own: a
unit made, linked and its sensor's search (`sim.md` "Ground objects and units", "A sensor's search"), an AI aircraft's
flight and its other modes (`sim.md` "AI aircraft"), the tables (`data.md` "The ground unit types", "The aircraft types'
AI numbers"), the weapons once fired (`weapons.md`), what the player's own avionics do (`avionics.md`), the drawing of
the units' and the turret's state words (`scene.md` "The model's state words").

## Key Files

- `src/sim/UnitFire.h` — a fire channel with its targets, a weapon mount, a mount's reload; `src/sim/UnitChannel.cpp`,
  `src/sim/UnitMount.cpp` — what they do.
- `src/sim/GroundUnitSteps.cpp` — a combat unit's and a SAM site's scan and step (`GroundObject` of
  `src/sim/GroundObjects.h`).
- `tests/unit/sim/UnitFireTests.cpp` — their tests on hand-worked values.
- `tests/unit/fsimcode/UnitFireOriginalTests.cpp` — the same against the original's own routines (Windows x86, with the
  game).
- `src/sim/AiAircraft.h`, `src/sim/AiAircraft.cpp`, `src/sim/AiModes.cpp`, `src/sim/AiPursuit.cpp`,
  `src/sim/AiFlight.cpp` — the AI aircraft, its modes, the pursuit, the blocks of its flying.
- `src/sim/AiWeapons.cpp` (the search, the answer's reach, the lock, the launch, the gun), `src/sim/AiCombat.cpp` (mode
  3), `src/sim/AiMessages.cpp` (what it answers, a member free again, a radar's beam), `src/sim/AiDefence.cpp` (a missile
  evaded, mode 12), `src/sim/AiAttack.cpp` (modes 5 to 7, the weapons at the ground, an attack on a ground object, a
  target dropped, the shots kept); `src/sim/GroundObjects.h` — a ground target's claim and its event (`TargetClaim`);
  `src/sim/Stations.h` — `choose`, `chooseBest`; `src/sim/PlayerMessages.cpp`, `src/sim/PlayerStep.cpp` — what the
  player tells and is told; `src/sim/PlayerCommand.cpp` — the player's attack orders (`orderAttack`); `src/sim/AiModes.cpp`
  — the AWACS (`modeAwacs`); `src/sim/AiAircraft.cpp`, `src/sim/AiWeapons.cpp` — the tail gunner (`tailGunnerStep`,
  `turretAim`).
- `src/sim/Radio.h`, `src/sim/Radio.cpp` — the wingmen's radio (`WingmenRadio`, `World::radio`), who gets a place and
  who says what (`radioJoin`, `radioSay`).
- `tests/unit/sim/AiCombatTests.cpp` — the AI aircraft's part on hand-worked values (every platform);
  `tests/unit/fsimcode/AiCombatOriginalTests.cpp`, `tests/unit/fsimcode/AiAttackOriginalTests.cpp` (the attacks on the
  ground), `tests/unit/fsimcode/AiOrdersOriginalTests.cpp` (the AWACS, the tail gunner, the orders, the radio),
  `tests/unit/fsimcode/AiOriginalSky.h` (their random sky, its ground objects, its radio and the hooks),
  `tests/unit/fsimcode/AiOriginalAircraft.h` — against the original's own routines (Windows x86, with the game).
- `src/sim/Sensors.h`, `src/sim/Sensors.cpp` — what a radar type sees, the messages' kinds.

Units: 32 world units are a metre, a step 1/16 s, a cosine 2.14, a range `>> 8` 8 m.

## A ground unit's fire

A combat unit directs its own mounts by its own fire channels; a SAM site directs the launchers of its system by the
first fire channel of each of its radars.

**Read** 2026-12-22, built the same day. **Verified** 2026-12-22 by flights that agree whole with the original's
(`verification.md` "M6b's references"), each step's `unit.*`, the shells, the missiles and `random.sim`:

- a SAM site: `GATTACK4` (`FM10`, five launchers) and `T_S300` (`FM10`, 9,833 steps: the player and its missiles taken as
  targets, several slots at once, freed and taken again, four launches, the launcher empty to the end);
- a combat unit with a gun: `ROCKETS` (`FM11`: its scan, its channel, its mount and its aim, two bursts with their
  pauses, the target let go) and `ROCKETS_LIVE` (`FM15`: two units' targets taken and let go, no shot).

**Verified** 2026-12-22 against the original's own routines (`UnitFireOriginalTests.cpp`, Windows x86 with the game):
a scene made twice from the same random numbers, in this code's world and in the original's layouts (the units, their
channels, slots and mounts, the radar and mount types the test's or the file's, the object list, the sides' contacts),
in all four versions (`FM10` to `FM15`), each routine run on both and compared whole: its result, the slots, channels,
mounts and units, the counted references, the messages, the objects made (by the original's own constructions), the
events scheduled and `random.sim`. The parts the flights never reached are there: a combat unit's launchers, the
choice among several mounts of one reach and the nearest of them, the reload, the cones and the sides, a slot of
another unit's mount.

| The original's routine | This code | Calls |
|---|---|---|
| a target slot set and cleared | `ChannelTarget::take`, `clear` | 6,000 |
| a fire channel's free slot, its aim | `UnitChannel::freePlace`, `aim` | 6,000 |
| a fire channel's tracking | `UnitChannel::track` | 12,000 |
| a fire channel taking a target | `UnitChannel::engage` | 12,000 |
| a mount given a target | `UnitMount::giveTarget` | about 5,800 |
| a mount's aim, of a gun and of a launcher | `UnitMount::aimGun`, `aimLauncher` | about 6,000 and 11,000 |
| a mount's fire (gun and missile) | `UnitMount::fire` | about 35,000 (8,500 launches, 1,000 shells, 4,500 reloads) |
| a mount's reload | `MountReload::run` | about 5,800 |
| a combat unit's step (with its scan) | `combatStep`, `combatScan`, `chooseMount`, `combatTargetStep` | 30,000 |
| a SAM site's step (with its scan and its next slot) | `samSiteStep`, `samSiteScan`, `chooseLauncher`, `siteTargetStep` | 30,000 |

Left out: the terrain's line of sight (free: the test's world has no ground; `map.md` has it), an early-warning sensor's
reports (`sim.md`), a site's link to its radars and launchers, the closing speed and the aspect the original keeps in a mount
(written by every try before they are read: this code keeps neither), the counted references of a site to its radars and
launchers and of a trail to what it follows (this code counts neither: the test takes them off).

Where the original faults this code goes on; the test makes no such scene, or skips it (under 1 % of a site's steps):

- a launch whose time of flight divides by 0 (the mean speed the same as the closing speed): this code's division
  gives 0; the original's faults inside its own frame of exceptions, which ends the test's process (SafeSEH);
- a site's scan frees a slot whose time ran out through its launcher without asking whether the site still has it;
- a site without a search radar reads its side's contacts without asking whether the side has a table;
- a slot that fires (or waits on its launch) after another slot's choice let its launcher go (no longer in the world)
  in the same step: the original reads through none.

What it found (fixed 2026-12-22): a launch switches its round's bit, and a round from 16 on has none; MSVC's x86 build
made the expression a 16-bit `btc`, which takes the bit modulo 16.

### The targets of a fire channel

A channel holds up to its radar type's number of targets (at most 6), each in a **slot**: the target (a counted
reference), how long it is still held as seen, whether it is tracked, the missile flying to it, the mount or launcher
that fires at it with that mount's unit's id (its owner), a phase and the phase's timer. The first target aims the
channel.

- **A slot set** to a target, or freed: its missile, if any, is told that its guide lost it (message 2) and let go; no
  mount, no owner, phase 0, timer 0, not seen yet.
- **The aim**: from the unit to the first slot's target; each later target within 60° of that adds the *first* one's
  direction again, a half of it (a quarter when the target is no longer one, kind flag 8), then made a unit vector: so
  the aim stays on the first target (the original's slip, `corrections.md`). Without a target none.
- **The track**, every `0x20` steps, with an aim: the player's aircraft, alive, of another side, nearer than half the search
  range of a radar (type flag `0x10`) and within 2° of the aim, is told of the emission (message 4 with the radar's
  warning kind). Then each slot's target: seen by the track's numbers (no elevation asked, the jamming left out) and
  within the beam of the aim it is seen for the type's hold time, else that time less `0x20`; while it is above 0 a radar
  tells the target it is locked (message 1), after it (or for a target no longer one) the slot is no longer tracked. A
  missile that has gone off is let go.
- **A contact offered** (`engage`): with a free slot it is taken when the search's numbers see it (elevation asked, the
  jamming counted) and it lies within the beam of the aim, or when the channel has no aim yet. A target already held
  within 2° of its direction: not taken, and the contact is told of the emission. Taken, it goes into the first free
  slot. (A channel whose type holds no target: the original writes before its first slot, this program takes nothing.)

### A combat unit

- **The scan** (after a sensor's search with contacts): each slot whose timer ran below 0 is freed (its mount's target
  cleared when the mount is its own, or in files before `FM12`), any other strikes its target from the contacts. Each
  contact left, by the draw of `sim.md`, goes to the first channel with a free slot whose hand-off range (its low bit
  left out) is beyond the contact's distance (`>> 15`), else to the last channel with a free slot when its radar type is
  the last channel's and twice that range is beyond it.
- **The step**, with health: the scan, the channels' tracks, the launch delay counted down to -1, then each slot with a
  target:
  - no longer tracked: its mount's target cleared (its own, or before `FM15`), the slot freed;
  - above `FM12` a slot whose mount another unit owns is left alone;
  - **phase 0**, a mount chosen: among the mounts this channel's radar type directs, the first ready one (rounds, no
    target) whose reach (its low bit left out) is beyond the distance `>> 15`, with those of the same reach after it; none:
    the last ready one within twice its reach, with those of the same reach before it. Of these the nearest to the target
    by its place on the unit (each candidate's place taken off the same vector, one after another: the original's slip,
    `corrections.md`).
    It is given the target; phase 1. None: the slot freed;
  - **phase 1**, it fires ("A mount's fire", guided by the unit): fired, phase 2 for the steps the shot says, the slot
    keeping the missile; else after `0xA0` tries phase 3 with the timer 0;
  - **phases 2 and 3**: the timer counted down (below 0 the next scan frees the slot).

### A SAM site

As a combat unit with these differences:

- The contacts are its search radar's, or its side's (`sim.md`); each goes to the first radar with a free slot that takes
  it. A slot's mount is cleared when its own or in files before `FM15`.
- A radar no longer in the world: all its slots are freed and it is let go.
- **Phase 0**: the nearest ready launcher to the *radar* (100 km; a launcher no longer in the world is let go).
  **Phase 1**: the launcher gone: phase 0 again; else it fires guided by the radar. **Phase 2**: after `0x31` steps the
  launcher's target is cleared, so it can take another while its missile flies; the timer less `0x30`, phase 3.

### A mount's fire

Given a target: its countdown `0x18`. Each try counts it down by 1; the closing speed and the aspect are the target's
velocity and nose along the line to it. By its type (bit 0 of its reach) a gun or a missile:

- **A missile** leaves only at a clock whose low 4 bits are 0, with the countdown below 0 and the unit's launch delay not
  above 0, at a target that is still one. Its reach: `shot range - closing x f`, f from the aspect (`|1 - aspect/2|`); for a
  shot range from `0x753` `(range/3 x f) x 2`, even. The distance (`>> 8`) must lie between the type's shortest range and
  the reach. Its time of flight is the distance over (the mean speed less the closing); at `0x70` or less it counts
  `0x50`; longer, no launch while the target is so low that it would be lost before (its height `>> 6` + `0x50` below the
  time, and the time below the aspect's and the distance's sum).
  It leaves from the mount's place and its muzzle's length along the aim, straight up for a guidance word with bit 4; with
  its trail (colour 15, kind 3); a round less, the last one starts the reload; the unit's launch delay `0x10`. The slot
  then waits: the mean speed `>> 5`, the skill's delay (`skill << 5`) and the time of flight, at least the type's delay.
- **A gun** fires with the countdown below 0 and an aim: every weapon's interval a shell, 16 to a burst, each a bit
  higher than the last (the aim's y by `(n % 5) x 4 - 8`), living the time of flight and 3 steps. Beyond the weapon's far
  range the burst starts over. After a burst: the rounds less the burst's shells, at 0 the reload; the pause the type's
  delay and the skill's, which the slot waits.
- **The gun's aim**: the lead (`weapons.md` "Shells and rockets") from the muzzle, never below the horizon; none above
  the type's highest elevation, on the side the mount is kept off, or within its cone of the nose (for a negative one: of
  the tail). The cone is the length of the difference of the two unit vectors in 16 bits: opposite its middle, near twice
  a unit vector, it wraps below 0 and the gun does not fire there either (the original's slip,
  `corrections.md`).
- **A missile's aim**: at the target's place after `distance >> 13` steps of its velocity (x and z alone), none below that
  distance; held between the type's elevations, off its side and out of its cone (the cone's length in 16 bits as the
  gun's, so an aim straight away from it is turned too).
- **The reload** is an event after the mount type's time: full again if the unit is still there. A gun fires on
  meanwhile, its rounds below 0, and asks for another after each burst (this code: at most 1,024 waiting at once, more
  counted and logged at the flight's end).
- **The picture**: a channel and a mount with a target turn their antennae onto their aims, at most `0x100` a tick of the
  clock (`scene.md` "The model's state words", **verified** by x86 and the frames 2026-12-23); a missile leaving switches its round's bit (of 16: a round from 16 on, or below 0, has none), a gun firing
  sets bit `0x200`, which the drawing puts out once it has shown it.

## What verifies the AI aircraft's part

**Verified** 2026-12-22, all of "An AI aircraft's target and weapons" but its last point, "Air combat", "A missile
evaded", "An attack answered" by one in the air, "Free again" and "An attack order in a formation" at one in the air:

- **by flights that agree whole with the original's** (`verification.md` "The simulation's gate"), every field of every
  object and the generator at each step: `SWEEP1`, `SWEEP3`, `SHIP1` (`FM10`), `T_A2A` (`FM11`), `SWEEP1_LIVE`,
  `SHIP1_LIVE` (`FM15`); since M6b step 8 also `S_LEAD_LIVE` and `SWEEP4_LIVE` (`FM15`), which hold the missile
  defence (mode 12, from steps 267 and 2,726) and launches by AI aircraft in live files;
- **by the original's own routines over random skies** (x86, `AiCombatOriginalTests.cpp`: five AI aircraft of random
  flights, the player, two missiles, the four versions, SCE 1.5's types and weapons; every field of the five, the
  messages, what is launched and the generator after each call, no difference): the search and the answer 40,000 calls,
  the lock and the launch 120,000, the gun 40,000, `chooseBest`, `choose` and the member with a target 40,000 each, a
  member free again 120,000, `evade` 120,000, the messages 1, 6, 7, 8, `0xE`, `0xF`, `0x11`, `0x12`, `0x13` 200,000,
  the air combat's step 120,000 (its target an aircraft, a guided body or none: the 1,276 calls without one skipped,
  where the original faults), the missile defence's 200,000. Replaced on both sides: the line of sight (a drawn
  answer), the ground (flat at 0). Since M6b step 8 the wingmen's radio is compared too after each call (its places,
  calls and times, the player one of the sky; a message passed on to the player goes to the original's own routine).

### What verifies the attacks on the ground

**Verified** 2026-12-22, all of "The attacks on the ground":

- **by flights that agree with the original's** (`verification.md` "The simulation's gate"): `PGM_1` (`FM11`) whole,
  22,168 steps: two pairs of attackers and an escort at a defended target, the bombing run (mode 5, phases 1 to 3), the
  guided bodies' runs (mode 6, phases 1 to 5 and 9, one turned into rockets), the rockets (mode 7, phases 2 to 6, also
  after `attackGround`), anti-radar (mode 8) and a radar's beam answered, the claims; `OUCH` (`FM11`) whole, 19,901
  steps: a bomber's run (mode 5, phases 2 to 5 and 7); `S_LEAD_LIVE` (`FM15`) whole, 3,200 steps: the runs of modes 5
  and 6 to their releases (phase 8) and ends, the rockets;
- **by the original's own routines over random skies** (x86, `AiAttackOriginalTests.cpp` on the sky of
  `AiCombatOriginalTests.cpp`, with up to 8 ground objects of random kinds, flags and claims near the first aircraft's
  waypoint and aim, its weapon one of SCE 1.5's for the ground on a random station; besides the fields of the five, the
  messages, the launches and the generator: every object's claim, the claims' events made with their delays, the
  weapons released with their shooter, type and place, a drop body's target, deceleration and position, no difference):
  the claim, its end and its event 20,000 calls each, the weapon at a waypoint 20,000, the run (modes 5 and 6, phases 1
  to 9) 80,000 (since M6b step 9 at the climb's end too: 1,482 drop bodies' aims scattered), the rockets (mode 7) 80,000, `launchAtGround` and `fireRockets` 40,000 each, `attackGround` and
  `dropTarget` 20,000 each, the pursuit at a ground object 40,000, the messages 1, 4, 5, 6, 8, `0x11`, `0x12`, `0x13` from
  the ground 80,000, a missile evaded in an attack 40,000. Replaced on both sides as for the air combat, and: the search
  for the nearest ground object (this code's, over the sky's objects, by the original's claims at the call), the highest
  ground along a line (0), the events' memory and their schedule (recorded), the weapons' making (recorded, then made by
  this code and compared). Left out: a weapon not chosen past an attack's choice (phase 5 or 8 of a run, phase 4 of the
  rockets): the original reads through no weapon there and faults; this program does nothing (not reached in a flight:
  without a weapon a run gives up at its search, phase 2, and the rockets end at their choice, phase 3).

### What verifies the orders, the radio, the AWACS and the tail gunner

**Verified** 2026-12-22, all of "The player's orders, the radio and the tail gunner" and the AWACS:

- **by flights that agree with the original's** (`verification.md` "The simulation's gate"): `SWEEP4_LIVE` (`FM15`)
  whole, 3,600 steps: its side's AWACS every 128 steps, the attack orders [ at 2,440 and 2,520 (a wingman sent, its
  target at 2,441) and ] at 2,960 and 3,040; `S_LEAD_LIVE` (`FM15`) whole, 3,200 steps: its AWACS and four orders that
  find no enemy; `OUCH` (`FM11`) whole, 19,901 steps: the player's [ to its wingman at 3,600, a bomber with a tail
  gunner (it never finds a target within 1 km); `T_DSHIP` (`FM11`) whole, 26,206 steps: its AWACS to 7,138, the air combat
  of ten aircraft from 6,550 (with the pictures at the recording's moments: `avionics.md` "What verifies the fire
  control"); since
  2026-12-24 (M6g step 9, `verification.md` "M6g's live missions") `T_CAP_1_LIVE` (a tail gunner's target from step
  1,203 and its gun from 1,260; mounts reloaded to their end from 783) and `GENERAL4_LIVE` (a tail gunner's gun from
  5,668, 57 shells), both `FM15` and whole, and the rockets' waypoint (6) in `PILOT_6__LIVE` and `FLEETDEF_LIVE`. The
  radio is not in the trace: these flights verify who is in the flights and what each one does, the radio's calls are
  verified by the next point;
- **by the original's own routines over random skies** (x86, `AiOrdersOriginalTests.cpp` on the sky of
  `AiCombatOriginalTests.cpp`, its radio compared after every call, no difference): the AWACS's reports 40,000 calls
  with its side's whole table in the original's layout (every entry, the count, each object's sides it is known to;
  35,379 entries reported anew); a tail gunner's whole step 80,000 (the route, the air combat at any target or none,
  or destroyed; its target dropped, kept or sought anew, 36,447 times changed; its gun 3,445 shots compared by their
  lead; the 1,769 calls of a fight without a target skipped, where the original faults); its turret's words 40,000
  (12,428 aimed); [ and ] 80,000 through the player's whole command (6,298 orders sent, 6,554 noes on the radio); a wingman's
  message passed on to the player 40,000 (the four kinds the radio says, from moving objects and not); the radio's own
  routines (a place taken, a call said, the time counted down, a call's text, an aircraft placed, a member's call) 80,000,
  the texts this program reads from the file against the original's for 3,988 calls shown. The calls said by the other
  routines (the gun, a launch, the messages answered, the player's receive) are compared by the air combat's and the
  attacks' cases since the same day: their sky's radio is compared after each call.

## An AI aircraft's target and weapons

Built and **verified** 2026-12-22 (above; the last point: "What verifies the attacks on the ground").

- **The radar modes**: six, a table of `FSIM.LBB` at `0x47BB00` (`0x10` bytes each: the steps between two checks, the
  search's and the track's cone, the search's and the track's range `>> 8`): 0 the MiG-31's radar (`0x2001`), 1 the
  fighters' (`0x1001`), 2 the other radars and every radar in `FM10` files, each beyond 10 km; within it 3 (type flag
  `0x200`) or 4; 5 without a radar.
- **A search** (`findTarget` without an attacker): the nearest enemy aircraft (kind flags 2 and 8) above 15 m that no
  member of its flight has as its target: within 100 km for the tasks intercept and ground alert when its side has
  contacts (70 km without), 25 km for any other task; for one just hit 25 km with contacts, 10 km without. Without
  contacts one more than about 50° off the nose only within 15 km (above `FM11` with a radar: within the mode's search
  range taken as world units, so hardly ever: the original's slip, `corrections.md`); a tail gunner looks all round. A side's contacts are
  read without a check: in the original every side with an AI aircraft has its table.
- **An answer** (with an attacker): its distance and up to 16 km more (none dead astern, all of it ahead) must be at most
  12 km (14 km handed on, 4 km for a track; 5 km more for the player from `FM15`); a target ordered always.
- **The lock and an air-to-air missile**, at the radar mode's checks: a target in the search's range and cone, seen by
  radars (its flag 2), faster than `0x28` and in sight is painted (message 3, by a radar, while its side's contacts do
  not
  hold it) or, within the track's range, locked by a draw of the skill's
  shift + 1; the lock grows by `0x18` every `0x18` steps with the lock's message (1), and is lost (2) outside the
  track's range, its cone, below 400 m or out of sight. A lock older than `0x20` steps with no missile of its own in
  flight launches the missile that reaches, `(range / 4) x (3 - aspect) - range rate`, of the shortest range; never
  station 0 (the original's slip). It then waits its time of flight, `0x70` to `0x3C0` steps.
- **The gun**: within 800 m (in the air combat with the target nearly ahead, flying away), every 4th step a shell along
  the lead from the gun's place, every 32nd the lock's message
  (with a radar). Its rounds are never counted, and the missile's time creeps to 2, so that the fight begins anew after
  it (the original's).
- **At the ground** (`launchAtGround`, `fireRockets`; "The attacks on the ground" below): a guided body in its reach and
  seeker's cone with the wings level after its delay; rockets nearly ahead between their two ranges, a pair of stations in turn,
  the nose turned onto the lead for the shot alone. The weapon `0x489` drops decoys with it.

## An AI aircraft's modes that fight

**Read** 2026-12-22. Built and **verified** the same day (above, "What verifies the attacks on the ground" and "What
verifies the orders, the radio, the AWACS and the tail gunner"): air combat, a missile evaded, the messages between
aircraft, the attack order, the modes 5 to 9 and the claims. Every one ends its waypoint as the others do (`sim.md` "AI
aircraft").

- **Air combat** (3): phase 1 the route with a search every `0xA0` steps; a target found is taken with an air-to-air
  missile, in a flight offered from its tail up to each member without one (`0xE`, attack; one that takes it itself on
  the way still sends a leader above it: the original's slip, `corrections.md`). 2 the altitude unlocked, the
  missile selected. 3 while the target lives: the manoeuvre chosen (`sim.md` "AI aircraft", the pursuit), within 800 m
  the gun, else a
  missile; its missile's time of flight over, 2 again; every 128 steps a flight's top leader hands a target within 10 km
  to the nearest joined wingman with a missile or within 4 km of it. The target gone, beyond 4.5 km without a missile
  or below 7 m: 4 the lock and the target dropped, level off, `0xF` (free) to its top leader; before `FM12` a waypoint
  back. 5 done as the manoeuvre ends. The target may be any object (the player's [ gives its flight the contact its
  radar or EOS holds), fought as an aircraft is but for the aircraft's own turn.
  **No target in phases 2 and 3** (the original's slip): a tail gunner's search lets a target beyond 1.4 km go (it looks
  only within 1 km, "The tail gunner" below), and the next step the original reads through no target and faults. A
  flight reaches it: a wingman of a heavy type sent at an enemy within 1 km (`0xE`, its own search's reach) fights it
  after its break, and the enemy draws off beyond 1.4 km with no other enemy within 1 km. This program ends the fight
  there as for a target gone (phase 4).
- **A bombing or anti-ship attack** (5) **and a guided body's attack** (6), **rockets** (7), **anti-radar** (8) and
  **a ground target's claim**: "The attacks on the ground" below.
- **The AWACS** (9, `modeAwacs`): every 128 steps (the clock's low 7 bits 0), in the object list's order, each moving
  object with flag 8 from 10 km out to its radar's reach (400 km by the target's size and aspect less its jamming, as a
  sensor's, `sim.md` "A sensor's search"), of a speed from `0x1E` to `0x7D0`, in sight (the ground between) and, when
  it is below the AWACS, not flying across the line to it (its nose's cosine to the line, its magnitude in 16 bits,
  above `0xB1C`; -`0x8000` stays below: the original's), is reported to its side's contacts with its heading, marked an
  aircraft of its own side or of another within 150 km; one within `0x3200` of the last one reported and nearly in its
  direction (cosine above `0x3FFC`: a formation) is not. The direction to each object looked at is kept (`toPoint`).
  Then the route. (Its side always has a table in the original, which reads it without a check.)
- **A missile evaded**: message 7 (launched), and each step while its threat lives. A leader within 500 m is told in its
  place. It keeps fighting an aircraft while its own missile flies or within 5 km, and a ground unit without a missile of
  its own in flight (above `FM12` not in mode 7, or once locked), then only drops its decoys; above `FM12` one on an errand
  (its flag busy, out of formation) or attacking keeps the missile in mind and asks again each step, one fighting an
  aircraft does not; else the **missile
  defence** (12): the types below class 4 turn straight away; the others split by their place in the flight into turns
  across the missile's way, level or climbing, two to each side (alone a drawn one; one beyond the fourth keeps the
  manoeuvre it had: the original's slip, `corrections.md`), then drag and beam in turn, `0x140`
  steps each, with decoys after a drawn delay; the missile gone, the nearest enemy within 10 km is fought (mode 3).
  In the first phase a missile already gone leaves the phase where it is (the original's own, **read**: its first
  phase goes on only while the missile lives); the others end with it.
- **An attack answered** (1 locked, 8 tracked, 6 hit, `0x12`; `0x11` handed on), in `FM10` files by the draw `sim.md`
  has. A wingman's, or one handed on, goes to its flight: a moving attacker to the first joined member with an
  air-to-air missile and those before it within 4 km of it (`0xE`), one on the ground (none of the flight has it as its
  target) down the wingmen, then up the leaders, past those off their route (flag 2) or not free to attack the ground
  (flag 1): the first with a guided body at radars (family `0x480`) attacks it (the leader of a flight at once,
  `attackGround`; a wingman or one alone is ordered to, `0xE`), each before it without one is free to attack the ground no more. One handed on
  (`0x11`) goes on from where the first way ended: the wingmen only (the original's slip, `corrections.md`). Its own is
  answered with fuel by a type of class 4 or more, not busy: one on the ground attacked when it is free to (flag 1), else by a top leader that can lead handed
  to its wingman (`0x11`) unless a member has it as its target; a moving one fought (mode 3, phase 2) when it has no
  target, or an AI of a lower class than an attacking AI's with no missile of its own still long on its way, and a
  missile or the attacker within 4 km;
  else a top leader hands it to its wingman (`0x11`). Leaving its route for it (not off it yet, flag 2), its shots are
  kept in its waypoint's count, as the missile defence's message (`0x13`) keeps them past the first waypoint; read by
  nothing in the flight.
- **Free again** (`0xF`): the top leader sends the wingman (`0xE`) at the nearest enemy aircraft within 10 km when it has
  a missile or is within 4 km of it, above `FM10` first at one no member has as its target (in `FM10` files under an AI
  leader at the leader's own target), else back (`0x9`).
  The original asks (`FM10`) and changes the leader's stations in place of the wingman's (its slip, `corrections.md`).
  The correction puts right the changing alone: in an `FM10` file the leader's are still asked, which no corrected flight
  meets (a mission flown is read as `FM15`, a track with corrections is one).
- **An attack order in a formation** (its flight flag `0x10`): the formation broken off for `0x60` steps, then its target
  fought (mode 3, phase 2) or attacked (mode 7, phase 3); without one the route.
- **The player's part**: every 128 steps it tells each enemy aircraft within 5 km that it is seen (`0x12`; one of the
  task `0xD` does not answer); a launch at it, or at a wingman within 400 m of it, sets the launch's warning for `0x50`
  steps unless that has failed (failure `8`); a member of its flight free again is answered as by an AI leader; its
  touchdown at an airfield tells its wingman to land (`0xD`; built, reached by no reference: in `AIR6`, `AEROS_D` and
  `KVOTCHUR` the player has no flight left when it touches down).

## The attacks on the ground

**Read** 2026-12-22 from the analysis of the program, built the same day (`AiAttack.cpp`); verified: "What verifies the
attacks on the ground". The weapon's kind: bit `0x200` a drop body (and rockets, `0x3xx`: the original's test), `0x400`
a guided body; `0x222` the guided drop body (KAB), `0x224` the one with a rocket (BetAB), `0x489` the guided body at
radars that drops decoys (Kh-31P).

- **The weapon at a waypoint**: the attacks' points choose (`Stations::choose`) a weapon type by its slot: bombing
  (point 3, mode 5) `0x11` (FAB-250), its shots the chosen station's count and the next station's when it holds the
  same (none: no shot); a guided body at the ground (point 4, mode 6, a wingman's search `0x100` steps late) `0xA`
  (Kh-29), with the anti-radar task the target flag `0x100`; at ships (point 5, mode 5) `0xC` (Kh-31A), the target flag
  `0x200`; rockets (point 6, mode 7) `0x16` (S-13). Another of the family when the type has none.
- **An attack** (modes 5 and 6), by phase:
  1. the wings levelled;
  2. the terrain followed; every `0x70` steps a leader that can lead and is not joined asks its flight back to the
     route first (`0xA`) while one answers; then: no weapon, it gives up (a wingman waits `0x100` steps in phase 9, a
     leader takes the route, mode 0); the BetAB aims at the waypoint itself; else the nearest ground object to the
     waypoint within 10 km (`320,000`) is claimed and its position the aim: a drop body's with kind flag 4 (a warhead of
     kind 7: without it) and not `0x100` (but for the KAB), a guided body's any; each with the target flag `0x8` and
     the point's target flags, first one not claimed, then any; none: it gives up. The target dropped;
  3. the turn to the aim (the terrain followed); then the attack's height: with the altitude locked `0x500`, else 50 m
     (`0x640`) over the ground's highest on the way (a drop body's also over the region's height at the aim), at least
     the waypoint's (at most 10 km); the aim at that height, the terrain no more followed;
  4. the climb to it; above `FM11` a drop body's aim (but the KAB's) moved by two draws of `0x80`: each `0x40 - draw`
     squared `>> 6` times the skill's shift + 1 times the height `>> 10`, at most `0x2580` — the square is never below
     0, so the aim only ever moves to +x and +z (the original's slip, `corrections.md`);
  5. the flight to the aim; there, the object within 5 m (`0xA0`) of the aim is the target, the aim at height 0. A drop
     body's: the run-in's length the turn's radius at the wanted speed (`turnFactor x speed >> 14 x speed >> 1`), the
     fall's way (`bombFall`, the weapon chosen as the step began) and 1,250 m; passed over (-2) with the fall's point
     ahead: phase 7 at once, lockTime the steps to the aim. A guided body that needs room (its shortest range
     `0x2EE` or more): passed over and farther than that, phase 7 (lockTime `0x20`), else the waypoint is done (-1). Any
     other: a type of class 4 or more attacks it as rockets (mode 7, phase 4); else -1 while not passed over, then phase
     7 (lockTime `0x20`);
  6. the run-in: at each manoeuvre's end the speed wanted the corner speed + the distance left `>> 11`, the next look
     after the steps left (at most `0x70`); at its end phase 3 again;
  7. lockTime counted down to 2 (then phase 8); at each manoeuvre's end the nose set onto the aim with the wings level
     (both poses; above `FM12` made orthonormal), the steps to the release (a drop body's: from its fall's point to the
     aim; a guided body's: the distance less its range × 256), lockTime that less half the shots (taken before the steps
     are held at 0: the original's), under `0xF0` the bay opened (switch `0x40`, busy); the next look within `0x10`;
  8. the release: a drop body's (with the weapon of the step's start) from the KAB's station at the target (one shot),
     else from the next station when it holds as many of the same, else from the chosen one (empty: chosen again, none
     left: the last shot); after the last missileTime the fall's steps + `0xA0`, else lockTime + 1. A guided body's: the
     target measured and `launchAtGround`. When lockTime is 0: the wait `reactionTime + 0x10` (drop bodies) or `0x80`, a
     bombed target's claim held for missileTime, the bay closed, the target dropped, phase 9;
  9. the wait over: off the route and busy no more, `0xF` (free) to its top leader, the waypoint done (-1).
- **Rockets** (mode 7), every phase but 1 ending with the pursuit of the target (-1 when it is done in phase 6):
  1. the route until its waypoint; 2. the leader's ask as above, then the target dropped, level off for `0x10` steps; no
  shots left: phase 5; else the nearest ground object with the target flags to the waypoint within 3 km (`96,000`), one
  not claimed first: the target, claimed, its position the aim; none: phase 5; 3. the altitude unlocked, the weapon chosen
  again (none: phase 5), then 4 at once: while the target is one (flag 8) the manoeuvre at it (the pursuit's "engage",
  below) and the fire (a guided body's `launchAtGround`, else `fireRockets`); its time counted down to -1, then 0 and
  phase 3 again; the target gone: an errand ends (phase 5), else the next (phase 2, a shot less); 5. phase 6, the target
  dropped, an errand's target forgotten (before `FM12` a waypoint back), the terrain no more followed, before `FM12` off
  the route no more and busy; level off for `0x10` steps, `0xF` to its top leader.
- **Anti-radar** (mode 8): the route; a radar's beam on it (message 4) from an object on the ground of the other side
  makes it attack that object when it is free to (flag 1).
- **An attack on an object on the ground** (`attackGround`, from the beam and an attack answered): with fuel and a guided
  body at radars (`chooseBest(0x480)`; none: not free to attack the ground any more) its shots kept (on its route), its
  target dropped, its mode reset, the object its target and its target's id, claimed — naming the object itself as the
  attacker (the original's slip, `corrections.md`: the claim then lasts while the object is a target) —, mode 7 phase 3, one shot; off its
  route (flag 2), up to `FM12` busy too.
- **A target dropped** (`dropTarget(hold)`; an attack answered, a missile evaded, the aircraft destroyed): in an attack
  past its first phase the object at the aim (`0xA0`) is the target first; a ground target's claim held for `hold` steps;
  the target cleared.
- **The pursuit at the ground** (`engage`, rockets): the range (`>> 8`), its cosine and the closing speed measured; every
  `0x20` steps the manoeuvre: the speed the corner speed + the height `>> 12`; with a weapon of kind `0x300` below 250 m
  over the ground's cell height the dive (6, the ground no more checked) from above 150 m with the target within 45° and
  in sight (from it), else the climb-out (`0xC`); else beyond 45° the level pursuit (7) beyond 8 km, level wings (0) or
  the level-off (`0xD`); within it the dive (6), the ground no more checked over land (the region's height not 0) with
  the target in sight.
- **At the ground's weapons**: `launchAtGround` — the reach the weapon's range, without guidance bits `0x208` +
  `(height × range) >> 19` (16 bits); within it, inside the seeker's cone and beyond 2 km (`0xFA`): busy, lockTime + 1;
  with nothing of its own in flight, after the weapon's delay and its reaction, the roll rate below `0x66` and the up axis
  above `0x2923`: the launch at the target from the chosen station, a shot less, missileTime `range >> 2` (at least
  `0x70`); in mode 7 the target's claim held for that (its flags read without a check: the original's), and one not at
  radars (bit `0x80`) waits `reactionTime + 0x20` at most (up to `FM11`) or at least (above). Out of reach: lockTime 0,
  not busy. The weapon `0x489` keeps it busy, its decoys after `reactionTime + 0x20`. `fireRockets` — within the far
  range, beyond the near one (the tail's second and third words), the target within `0x3FC1` of the nose and the roll
  rate below `0x66`: lockTime + 1, else 0; past the weapon's delay the nose turned onto the lead (from the gun's place, the
  weapon's speed) for the release alone: with no salvo running the chosen station (lockTime half the delay), else the
  next station when the layout has it and it holds the same (lockTime 0); missileTime the delay.
- **A ground target's claim** (`GroundObject::claim`, the object's 16-bit claim: 0 free, -1 claimed with no end, else the
  clock's low 16 bits it ends at): only a free object is claimed, with an event that holds the attacker and the object
  and runs in `0x40` steps (`TargetClaim`, the event type `0x18`; this code: at most 1,024 at once, more stay claimed,
  counted and logged). `releaseClaim(hold)` gives a claim with no end its end `hold` steps on (0 or -1 there: 1). The event
  runs while the object is a target (flag 8) and the attacker in the world (`0x8000`): no end, again in `0x40` steps; an
  end still to come (its 16 bits less the whole clock, as a signed number: past `0xFFFF` steps every end is past, the
  original's), at it; else the claim is 0 and both let go. A claimed object is found by no search that asks for
  `0x800`; the map's own objects are never claimed (each search makes them anew).

## The player's orders, the radio and the tail gunner

**Read** 2026-12-22, built the same day; verified: "What verifies the orders, the radio, the AWACS and the tail gunner".

- **[ and ]** (`orderAttack`; in the air, with a flight: a tail): [ with the radar searching in ДВБ (its search mode),
  or either with the EOS searching, and a current contact: an enemy is given to the flight (`0xE` to its first member
  from the tail up that answers the flight's calls), one of its own side to nobody. Else the nearest enemy aircraft its
  side's radars have seen, above 15 m within 15 km, ahead with [ (its cosine to the nose not below 0) and behind with ]
  (not above 0): first one no member has as its target, then any. For it the members that answer, from the tail up, are
  asked for a guided body at aircraft (`chooseBest(0x410)`: each one's weapon chosen anew, whatever comes of the order)
  and the nearest within 25 km that has one or is within 4 km is sent (`0xE` from the player). No enemy in a round: the
  first member that answers says no on the radio; so twice when there is none at all (the original's second round,
  `corrections.md`).
- **The radio** (`WingmenRadio`, `World::radio`): its time and three places, each a member (its number in its flight +
  1; one numbered 255 writes 0 into a free place, which stays free: the original's byte), a call and the call's time. A place is taken by an
  aircraft that can lead (flight flag 1) whose top leader is the player: as its group spawns it and as the last one of a
  run closes the flight, and with the tail of its flight as it joins after its take-off; the player's placing ends the
  radio's time. A call (`radioSay`, only of an aircraft whose top leader is the player) takes its member's place when
  the place's call is no longer shown or is not lower (a lower call wins over a higher one still shown) and is shown
  `0x50` steps, the radio's time with it; both counted down at the player's update while the radio's time lasts. The
  player's ejection or destruction ends the radio's time (the places' times stay). Said: by an AI its fuel low, its
  destruction, an order answered (a rejoin: yes, no or rejoining; the close formation: yes; an attack: no, yes in
  formation, else the sight call; a release or the route: no, let go or yes), its gun, a guided body launched (at an
  aircraft or the ground), rockets, drop bodies; by the player of a message a wingman passes on: a lock (from a moving
  object or from the ground), a hit, a launch, an enemy's sensor tracking it. Two of the 17 calls are never said. Their
  texts: 17 addresses at `0x464090` of `FSIM.LBB` (`OverlayTables::radioTexts`). The picture shows them in three
  boxes 213 pixels wide at its top while the radio's time lasts and the cockpit's flag `0x800` (M with a modifier) is
  on (`scene.md` "The radio's boxes"); no sound.
- **The tail gunner** (type flag `0x40`: four heavy types; `tailGunnerStep`), every step after its waypoint's end:
  without a target its countdown (`radarIn`) less 1, below 0 a search (`findTarget`: within 1 km; the countdown then the
  lock's age, at most `0xA0`: the original's slip, `corrections.md`); a target that does not move: nothing; one no
  longer a target (flag 8): dropped; else
  measured: within 800 m (a range below 100) its gun while the target is behind (cosine below -`0x376C`) and it is not
  destroyed; from 1.4 km (`0xB0`) on, or once the countdown, counted up meanwhile, has passed `0xA0`, a new search.
  Its turret (`turretAim`, the model's words 26 and 27, `scene.md` "The model's state words"): with rounds at its first station the
  azimuth and elevation of its gun's lead in its own axes at a target behind (cosine at most -`0x2924`, not itself),
  else 0 and 0.

## By the file's version

**Read** 2026-12-22 (M6b step 9, as M6a step 7 did for `sim.md` "Live flight's branches"): every place where the
original's code of M6b's systems (the ground units' fire, the AI aircraft's target and weapons, the air combat, a
missile evaded, the attacks on the ground, the messages answered, a member free again, the AWACS, the tail gunner, the
player's orders and the radio) asks the file's version, or the player's flag (`0x20000`, set from `FM15` on, `sim.md`
"The player's aircraft"). Every one is built. "x86" is the original's own routine against this code's over random
scenes in all four versions (`UnitFireOriginalTests.cpp`, `AiCombatOriginalTests.cpp`, `AiAttackOriginalTests.cpp`,
`AiOrdersOriginalTests.cpp`; "What verifies the AI aircraft's part"), the calls counted where the branch decides
(each version alike, on 2026-12-22 by a probe of this code); the flights agree with the original's whole ("The
simulation's gate" of `verification.md`), each named with its version where it reaches the branch.

| Where | What the version changes | Checked |
|---|---|---|
| a combat unit's scan (`combatScan`, `freeTarget`) | a slot freed clears another unit's mount only below `FM12` | **verified**: x86, 21 to 28 calls a version; no flight has a slot of another unit's mount |
| a combat unit's step, a slot no longer tracked (`combatTargetStep`) | another unit's mount cleared only below `FM15` | **verified**: x86, 230 to 276 a version |
| a combat unit's step (`combatTargetStep`) | above `FM12` a slot whose mount another unit owns left alone | **verified**: x86, 851 to 896 a version |
| a SAM site's scan and step (`samSiteScan`, `siteTargetStep`) | another unit's launcher cleared only below `FM15` | **verified**: x86, 758 to 832 a version |
| a SAM site's step (`siteTargetStep`) | above `FM12` a slot another unit owns left alone | **verified**: x86, 1,473 to 1,535 a version |
| the search (`nearestTarget`) | above `FM11` with a radar the reach off the nose the radar mode's search range (the original's slip) | **verified**: x86 (off the nose with a radar 726 to 907 a version, 778 and 785 where the reach decides); `SWEEP1_LIVE`, `S_LEAD_LIVE` (`FM15`), `PGM_1`, `T_A2A` (`FM11`) |
| the answer (`findTarget` with an attacker) | 5 km more for the player: its flag, from `FM15` | **verified**: x86 (the player the attacker 1,531 to 1,929 a version); `SWEEP3` (`FM10`), `T_A2A` (`FM11`) without the flag |
| the radar's mode a search sets (`findTarget`) | beyond 10 km mode 2 in `FM10`, else by the radar's kind | **verified**: x86 (1,330 to 1,475 a version); `SHIP1` (`FM10`), `OUCH`, `PGM_1` (`FM11`), `SHIP1_LIVE`, `SWEEP4_LIVE` (`FM15`) |
| the lock (`lockAndLaunch`) | beyond 10 km the mode by the radar's kind above `FM11`, else 2 | **verified**: x86 (1,651 to 1,726 a version); `SHIP1` (`FM10`), `OUCH`, `T_A2A` (`FM11`), `SWEEP1_LIVE`, `SWEEP4_LIVE` (`FM15`) |
| the air combat's search (`lookForTarget`) | itself asked though not joined, but in `FM10` | **verified**: x86 (48 to 82 a version); `OUCH`, `PGM_1` (`FM11`), `SWEEP4_LIVE`, `S_LEAD_LIVE` (`FM15`) |
| the air combat's end (`modeAirCombat`, phase 4) | below `FM12` a waypoint back, busy, on its route again | **verified**: x86 (about 6,000 a version); `SWEEP1`, `SWEEP3`, `SHIP1` (`FM10`), `OUCH`, `PGM_1` (`FM11`), `SHIP1_LIVE`, `SWEEP4_LIVE`, `S_LEAD_LIVE` (`FM15`) |
| the attack's climb done (`modeAttack`, phase 4) | above `FM11` a drop body's aim (but the KAB's) scattered | **verified** 2026-12-22: x86 (the run's case now at the climb's end too: 1,482 aims scattered, 747 to 778 calls a version); `OUCH` (`FM11`, not scattered) |
| the attack's aim set (`modeAttack`, phase 7) | above `FM12` its axes made orthonormal | **verified**: x86 (846 to 930 a version); `OUCH` (`FM11`), `S_LEAD_LIVE` (`FM15`) |
| the rockets' end (`modeRockets`, phase 5) | below `FM12` an errand's waypoint back, and off the route no more and busy | **verified**: x86 (an errand's 1,632 to 1,730, the end's 3,263 to 3,420 a version); `PGM_1` (`FM11`, no errand) |
| a guided body at the ground (`launchAtGround`) | one not at radars waits its reaction's time at most up to `FM11`, at least above | **verified**: x86 (150 to 161 a version where it decides); `PGM_1` (`FM11`) |
| an attack on an object on the ground (`attackGround`) | busy up to `FM12` | **verified**: x86 (3,473 to 3,605 a version); `PGM_1` (`FM11`), `S_LEAD_LIVE` (`FM15`) |
| a launch told (message 7, `receive`) | up to `FM11` only the decoys after a drawn time; above, `evade` | **verified**: x86 (5,006 to 5,137 a version); `SWEEP3` (`FM10`), `OUCH`, `PGM_1`, `T_A2A` (`FM11`), `SWEEP4_LIVE`, `S_LEAD_LIVE` (`FM15`) |
| a missile evaded (`evade`) | up to `FM12` nothing in mode 12 or busy (out of formation); above, a busy one (but in rockets before its attack or with its missile on the way) keeps the missile in mind and goes on; at an object that shoots with nothing of its own on the way, above `FM12` it keeps the missile in mind (in rockets only with a lock) | **verified**: x86 (busy or in mode 12 about 10,000, at one that shoots 2,225 to 3,621 a version); `SWEEP4_LIVE`, `S_LEAD_LIVE` (`FM15`) |
| an attack answered (messages 1, 6, 8, `0x12`, `receive`) | in `FM10` only after a draw of the skill's shift + 1 | **verified**: x86 (about 18,000 a version); `SWEEP1`, `SWEEP3` (`FM10`), `OUCH`, `PGM_1`, `T_A2A` (`FM11`), `SWEEP1_LIVE`, `SWEEP4_LIVE`, `S_LEAD_LIVE` (`FM15`) |
| a member free again (`freeWingman`) | in `FM10` under the player or a leader without a target at the nearest enemy, else at the leader's target, the leader's stations chosen anew (the original's slip); above, the nearest no member has | **verified**: x86 (15,359 to 15,602 a version); `SHIP1`, `SWEEP3` (`FM10`), `OUCH`, `PGM_1` (`FM11`), `SHIP1_LIVE`, `SWEEP4_LIVE`, `S_LEAD_LIVE` (`FM15`) |
| a member free again, back to its place (`freeWingman`) | above `FM10` the top leader the player by its flag (from `FM15`), or one without a target | **verified**: x86 (the player the top leader 5,501 to 5,525 a version); `OUCH` (`FM11`), `SWEEP4_LIVE` (`FM15`) |
| the next waypoint (`AiAircraft::step`; `sim.md` "Live flight's branches") | above `FM11` a waypoint flown off the route (an errand's, the missile defence's) kept once | **verified** 2026-12-22: x86 (a tail gunner's whole step, 13 to 21 such ends a version); `S_LEAD_LIVE` (`FM15`, two) |

Asked by none of them: the AWACS, the tail gunner and its turret, the player's [ and ], the radio, a ground unit's
channels' tracks, offers and mounts' fire, the AI's gun and the lock's messages. What M6b's systems call that asks the
version elsewhere: the flying's blocks, the formation (the player's flag) and the landing (`sim.md` "Live flight's
branches"), the aimed shell, the guided bodies made and their seekers, the decoys and a map cell's object a query
makes, the nearest ground object's search's too (`weapons.md` "Live flight's branches").
