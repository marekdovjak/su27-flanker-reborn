# avionics

## Overview

The player's avionics: the navigation computer of the master mode НАВ (its route, return and landing modes, the
director and the autopilot's targets they set) and the fire control of the other master modes (the radar, the EOS,
the contacts and the lock, the weapon chosen, the aim modes and the trigger), with the jammer. State: all of it built
(M6c, `.claude/plans/roadmap-plan.md`). **Verified** 2026-12-22: the radar's numbers and the approach speeds, read
from `FSIM.LBB` (`data.md` "The weapons' and the avionics' tables"); the master-mode and "next" buttons and the
navigation, by the reference flights (`AIR6`, `AEROS_D`, `AIR6_NAV`) and its routines against the original's own; the
fire control up to the choice of the station that fires: "What verifies the fire control" says by what, part by part.
The pictures that draw the radar screen, and with them the ground radar's point: **verified** 2026-12-23. A fact not
said to be verified is **read** 2026-12-22 from the analysis of the program. What a
weapon does once it leaves its station, and the hits: `weapons.md`.

## Scope

Owns: the master modes, the navigation, the fire control's state, its radar and EOS modes, the aim modes, the
trigger's choice of a station, the keys' effects on them, the jammer's switch, what the picture writes that they read
(the look angles, the padlock, the ground point) and what the HUD reads of them. Does not own: the keys' codes and the
key handler (`sim.md` "The keys"), the autopilot's own step (`flight-model.md` "The controls and the autopilot"), the
stations' loading (`sim.md` "The player's aircraft"), the weapons' objects and the hits (`weapons.md`), the sensors of
the ground units and the sides' contacts (`sim.md` "A sensor's search"), the HUD's drawing (`scene.md` "The HUD"), the
other instruments' (`scene.md` "The instruments"), the radar screen (`scene.md` "The radar screen"), the AI's own
weapons and targets (`ai.md`).

## Key Files

- `src/data/WeaponTables.h`, `src/data/WeaponTables.cpp` — the player's radar's numbers, the approach speeds, the
  weapon types the fire control reads (`data.md` "The weapons' and the avionics' tables").
- `src/sim/Navigation.h`, `src/sim/Navigation.cpp` — the navigation computer: its start, next mode and step, the
  route, the return, the landing, to a point, the altitude and the course held, the runway lined up, the director.
- `src/sim/PlayerStep.cpp` — the master-mode and "next" buttons (`PlayerAircraft::masterModeButton`) and where the
  navigation's step runs in the player's update; `src/sim/PlayerCommand.cpp` — the gear lowered sets the landing mode.
- `src/sim/Airfields.h` — an approach's points the landing reads (`Approach`: `beyond`, `glide`, `heading`).
- `src/sim/FireControl.h`, `src/sim/FireControl.cpp` — the fire control: its state, reset and step, the master modes,
  the weapon chosen, what the keys do to it, the trigger.
- `src/sim/FireControlRadar.cpp` — the radar's and the EOS's modes, the contacts, the lock, the ground radar's point.
- `src/sim/FireControlAim.cpp` — the aim modes, the seeker, the geometry they share with the radar's modes.
- `src/sim/ObjectHold.h` — a counted reference to an object (the lock, the aim point's object, a contact).
- `src/sim/BombFall.h`, `src/sim/BombFall.cpp`, `src/sim/GunLead.h`, `src/sim/GunLead.cpp`, `src/sim/SeekerPick.h`,
  `src/sim/SeekerPick.cpp`, `src/sim/GroundRay.h`, `src/sim/GroundRay.cpp` — the
  routines the aim modes share with the released weapons (`weapons.md`): the bombs' fall, the gun's lead, the seeker's
  pick with the infrared range, a ray to the ground.
- `src/scene/FlightViews.h`, `src/scene/FlightViews.cpp` — the views' look angles for a flight nobody draws
  (`scene.md`).
- `tests/unit/sim/NavigationTests.cpp`, `tests/unit/sim/FireControlTests.cpp`,
  `tests/unit/fsimcode/NavigationOriginalTests.cpp`, `tests/unit/fsimcode/FireControlOriginalTests.cpp` — their tests.

## Where it runs

**Read.** The player's 1/16 s update (`flight-model.md` "The step" 1), after the ground's look and the gear's caution:

1. The master-mode button (`0x40`, the keys 1..6; `sim.md` "The keys") taken and cleared: the navigation's wanted
   course and distance 0; in НАВ the submode set to the landing and the next mode taken (so НАВ again, "The
   navigation"), the fire control reset; in another mode with the gear up the autopilot left with only its altitude
   hold (released when it was not holding), its functions engage, release and altitude, its lamp out, then the master
   mode entered ("The fire control"); with the gear down the master mode back to НАВ. The button also lets the view
   keys in again, and entering ДВБ or ЗЕМЛЯ with the gear up blocks them (`world.viewKeysBlocked`, **verified** by
   `SWEEP1`).
2. The "next" button (2: 0, Backspace, Caps Lock) taken: in НАВ the navigation's next mode, else the next weapon.
3. On the wheels the autopilot released (as now).
4. The drag chute dropped below the speed `0x32` or above 200 (`weapons.md` "Effects").
5. In НАВ the navigation's step (a flight ended by it returns 2); else the fire control's step, whose first act
   clears the HUD's symbols (**verified** by `SWEEP1` at step 159).
6. The controls with the autopilot (`flight-model.md`), the wingmen's radio's time (`ai.md` "The player's orders, the
   radio and the tail gunner"), the radar warning's check (`sim.md` "The radar warning").

The aircraft's commands that reach them (`sim.md` "The aircraft's commands"): E the jammer, I the radar's search, O the
EOS's search, C the gun mode (also the joystick's button `0x100`), Ctrl+V the ripple, Ctrl+I the cursor in the middle
and the contacts cleared (not with a target held; in ЗЕМЛЯ the ground cursor's start), Q the decoys (`weapons.md`),
Ctrl+W the stores jettisoned in the air or reloaded on the ground (`weapons.md`), Tab the lock (button `0x10`), `` ` ``
the contact (`0x20`), the cursor's buttons, - and = the ground radar's step. Each works on the ground too, while the
pilot may command. Lowering the gear sets НАВ's landing mode (`sim.md` "The aircraft's commands": the master mode back
to НАВ, the stations unselected with none ready, the director's pitch 0, the next mode, the radar's flag 4 off; the
lock and the contacts stay).

## The master modes

| Value | HUD | Meaning | Radar mode it starts in | Weapons it prefers (the first a station has) |
|---|---|---|---|---|
| 0 | НАВ | navigation | - | - |
| 1 | ДВБ | beyond visual range | 1 search | `0x413`, `0x412`, `0x411`, `0x414` |
| 2 | БВБ | close combat | 2 close combat | `0x412`, `0x411`, `0x414`, `0x413` |
| 3 | ЗЕМЛЯ | air to ground | 4 ground (5 and 6 kept) | `0x320` rockets, `0x220` bombs, `0x420`, `0x467`, `0x480`, `0x40B` |
| 4 | ФИ0 | along the axis, the radar off | 0 off | as БВБ |
| 5 | ШЛЕМ | the helmet sight | 2 close combat | as БВБ |

A kind with a low nibble 0 stands for its family (`kind & 0x7F0`: `0x220` any bomb `0x22x`, `0x420` any `0x42x`), any
other the exact kind (compared in 16 bits). With the gun mode (flag 8) the gun (`0x100`) is preferred.

## The navigation

The НАВ submodes, the navigation's mode and the HUD's together: 0 НАВ (the director in the middle), 1 МАРШ (the
route), 2 ВОЗВ (the return home), 3 ПОС (the landing).

- **Its start** (the player's aircraft placed): НАВ, the landing's phase 1; home the airfield nearest to the route's
  last waypoint (its index of the six, 6 for none) and its approach; on the ground the airfield it stands at.
- **The next mode** (the "next" button in НАВ, a route's or a return's end, the gear lowered, the master-mode button
  in НАВ): the autopilot's functions `0x2F` (engage, release, bank, pitch, altitude), its targets cleared, the wanted
  height the present one; НАВ → МАРШ (the first waypoint from the current one not of kind 1 or 2; none: on to ВОЗВ) →
  ВОЗВ → ПОС (functions `0x23`) → НАВ (`0x23`). The landing's phase is reset too. This is what the M6a tracks stop at:
  their player's "next" button lets the autopilot's bank and pitch holds in.
- **Its step** (each step in НАВ): the HUD's symbols cleared, the mode's step; on the wheels no pitch or bank wanted and
  no director.
- **The route** (МАРШ): the waypoint key (button `0x20` in НАВ) steps to the next waypoint not of kind 1 or 2; the
  waypoint's speed and height wanted; nearer than speed / 35 × speed × 16 the next waypoint (after the last the first,
  whatever its kind, `corrections.md`; a landing point goes on to the next mode). The original's key search never ends when every
  waypoint is of kind 1 or 2; it cannot happen (МАРШ is entered only with such a waypoint), so this program's search
  stops after one round.
- **The return** (ВОЗВ): the key steps through the six airfields (the old approach let go, the new one's nearest
  taken); to the point before the runway, 1,000 m above it under 40 km (speed `0x116`), 2,000 m under 100 km
  (`0x14D`), else 4,000 m (`0x185`); near enough the next mode.
- **The landing** (ПОС): phase 1 to the threshold, onto the localizer when near and lined up (above 10 m: phase 2, the
  approach speeds by the mass ratio); phase 2 on the glide path (the deviation bars, the wanted height along the
  runway's slope, the speed by the height's band; off the cone or too far back: phase 1; past the touchdown the flare,
  phase 3, for `0xF0` steps); phase 3 holds the runway's course until on the wheels or out of time.
- **To a point** (the route, the return): the course error between the flight path's level direction and the point's,
  the wanted course (the heading's convention: the compass course is `0x4000` less the heading), the level distance.
- **The altitude held**: the pitch the autopilot wants from the height's error (halved, within ±20,000) with the
  climb's lead, an integral while near (and on the glide path), the bank's loss of lift, alpha; within `-0x222` (or
  `-0x35520 / speed` from 400) and `0x555`.
- **The course held**: the course error less beta; a bank of four times it (within the bank limit, `0xAAA`, less below
  a control pressure of 1000) when above `0x16C`, else wings level and the rudder trim stepped by the yaw rate, the
  error and beta's step (±`0x800` a step, within ±`0x550`; none while the autopilot's lamp `0x80` is out).
- **The runway lined up** (phase 2): the bank against the side offset (halved, within ±8,000) and the drift across the
  runway (the wind and the speed along the side axis, within ±`0x2580`), a quarter of their sum.
- **The director**: its pitch half way to the wanted pitch less the aircraft's; its bank the wanted bank. The leg's
  course (the HSI's pointer): the route's leg from the previous waypoint, else the runway's.

The approach speeds are `FSIM.LBB`'s three tables of four (`data.md` "The weapons' and the avionics' tables"): the band
by the height above the runway (above 350 m, 200 m, 50 m, lower; the flare the last), the table by the aircraft's empty
mass's ratio (from `0x351E` the first, below `0x2CCC` the third, else the second); the approach's points as the AI's
(`sim.md` "The airfields").

## The fire control

**Its state**: the flags (4 the radar on, `0x20` the EOS on, `0x10` the radar searching (the HUD's И), `0x40` the EOS
searching (Т), 8 the gun mode, `0x80` the ripple), up to 10 contacts (an object, its blip's two values), the lock and
the aim point's object (counted references), the next scan's clock, the direction and distance to the target or the
aim point (`0x270FC` for none), the closing speed, the weapon's near and far ranges, the aspect, the cosine off the
nose, the crossing rate, the target's body angles and its place in the search zone, the HUD's marks, the look angles
(the picture's), the time of flight (1/16 s), may fire, the last shot's clock, the seeker's kinds, the ground radar's
step, point, cursor and whether the point is seen, the seeker's limit, axis and aim point, the rounds the selection
holds, the stations ready and selected, the radar mode and the aim mode. Its reset (the start, the master-mode button
in НАВ): nothing ready or selected, both sensors off, no aim point, the radar mode 2, the aim mode 11.

**Entering a master mode**: the EOS off, the radar off, then the mode's radar mode and its preferred weapon; with the
gun mode the gun and the radar off but in ЗЕМЛЯ; ЗЕМЛЯ keeps a ground cursor or lock (5, 6), else starts its ground
radar (4). **The sensors off** (both): the lock let go and the radar mode back by the master mode (ДВБ search, БВБ
close combat, ШЛЕМ close combat with the aim point let go and the aim mode chosen again).

**Its step**: the HUD's symbols and may-fire cleared; the radar mode's step, then the aim mode's; the view told when
the contact key came in the close-combat mode; then the trigger (button 1): with may-fire, a ready station and the
weapon's interval (its type's steps, in 16 bits) since the last shot, the lowest ready station fires by the weapon's
category: the gun (two rounds off the selection, one off the station, sound 10), rockets (sound `0xB`), bombs (the
neighbouring stations with the same weapon first, all with the ripple, the KAB `0x222` alone, at the aim point's
object), missiles (at the lock, else at the aim point's object; sound `0xB`) (`weapons.md` "Stations and their
release"). Out of rounds the preferred weapon is chosen again; else an emptied station leaves the selection and a spent
one the ready ones. The original's slips (`corrections.md`): those bits are toggled, not cleared; an empty neighbour of a
bomb costs a round. A bomb's neighbours are looked at past the last station.

**The seam to the released weapons**: the trigger hands the station to `Stations::release` (the gun, rockets, bombs,
with the aim point's object for a bomb) or `Stations::launch` (missiles, with their target). What they
do: `weapons.md` "Stations and their release". What the original does before and after them (the interval, the rounds, the neighbours, the sounds asked for, the
selection) is the trigger's. The gun's count goes down twice a shot, by the release and by the trigger, so an odd one
passes 0 (the original's).

**After Ctrl+W** the stations that went leave the selected and the ready ones and their rounds the selection's, when any
of them was selected; the weapon chosen stays. **A reload** on the ground leaves the selection as it was: the stations
loaded again join it when a weapon is chosen next. **The load** itself leaves a weapon chosen when the aircraft carries a
jammer pod: its search for the pod is the weapon search, and its find stays the chosen station and weapon (**verified**
by `PINPOINT`).

**The weapon chosen**: the next weapon ("next" outside НАВ: the aim point let go; with the gun mode station 0 alone,
else the next station whose weapon no earlier station carries, until one fits the master mode: air-to-air missiles
(`0x410`) outside ЗЕМЛЯ, in it a kind with any of the bits `0xE0`; round once: none). A station chosen selects every station
with the same weapon and rounds (their rounds summed), all ready but missiles (ready by their aim mode). Then the aim
mode: in ЗЕМЛЯ the gun and rockets 7, bombs 8 (9 with the radar on), the KAB 10 (the seeker down, no limit), `0x425`,
`0x426`, `0x428` 3, `0x467` 5, the anti-radar 4; elsewhere the gun 6, the air-to-air missiles 1, or 2 for `0x411`,
`0x412`, `0x414` in ФИ0 or in ШЛЕМ without a sensor searching and without the helmet's failure. The kinds of objects a
seeker looks for are set with it: 4 for `0x425` and the KAB, 1 for `0x426`, `0x200` for `0x467`; the bomb `0x224` gets no
aim mode at all (the original's slip). Each choice first clears the last aim (the aim point, marks, ranges, the seeker
ahead with its limit `0x1C7`, nothing ready, the shot's clock now).

## The radar and the EOS

The radar's numbers (`FSIM.LBB`, `data.md` "The weapons' and the avionics' tables"; SCE 1.5's **read** 2026-12-22 by
reading the developer's file): its kind 1, search range 150 km, track range 135 km, the search zone ±15° each way, the
scan bar's and the EOS's ±2.5°, a search every `0x50` steps; close combat 15 km in a cone ±`0x238` across, `0x238` up
and `0x1C7` down, every `0x20` steps; the helmet's look limit 12.5° and lock cone `0x88`; the ground radar's
cursor limits ±`0xAAA`; 10 contacts.

| Radar mode | Its step |
|---|---|
| 0 off | nothing |
| 1 search (ДВБ) | the contacts in the zone (level, by the heading only; the EOS's in the body's axes), each told by the radar, not the EOS, that it is searched (message 3); the cursor's buttons move the cursor; the lock on a contact sets the target and mode 3 |
| 2 close combat (БВБ, ШЛЕМ) | the lock key: an object in the cone locked, mode 3; nothing with the gun mode. The search goes on after a find, so the last object in the cone stays (the original's slip, `corrections.md`). In ШЛЕМ the cone is around the pilot's look; the helmet's failure `0x400` stops the search at once, its next clock not set |
| 3 track | the target's direction, distance, closing speed, crossing rate, aspect; the target told it is locked (message 1) and, with the EOS, tracked (8) every 32 steps; lost: both sensors off |
| 4 ground start (ЗЕМЛЯ) | the cursor reset, the radar off, then 5 |
| 5 ground cursor | the cursor moved by the buttons; at the ground step 0 the point locked: 6 (with no ground in the beam the last point it met: the original's slip, `corrections.md`) |
| 6 ground locked | the point moved by the buttons; the lock key takes the ground object nearest to it (within 32,000, flag `0x200`), which the point then follows; every 16th step the point must be in the zone and in sight, else the lock on the object is let go and the point is not drawn, the mode stays; another ground step than 0: the radar off, back to 5 |

The search and the close combat go through every moving object of the list, the player's own aircraft among them (the
original's slip). The lock in the search is taken only at every 16th step, the key held until then.

**The track** (mode 3), with the radar searching: above `FM11` a target beam-on (its aspect within `0xDAC`..`0x1388`)
puts the radar out; kept while the radar's reach at the track range (`sim.md` "A sensor's search") is beyond the
distance, the elevation above the zone's floor, the distance at least `0x12C0`, the target's speed within
`0x28`..`0x514` and its height at least `0x1E0`; every 33 steps (`scanClock` + `0x20`, the difference compared in 16
bits) the seeker's pick near the target (`weapons.md` "Missiles": flag 2, cone `0x3FE9`): none loses it; with the EOS
on a draw of 3 (the simulation's generator) decides whether the pick replaces the target (else it stays), then message
1. With the EOS searching, the target seen by infrared (its flag 1, within the infrared range, the elevation above
`-0x2AA`): the EOS on. A target of the player's side lights the HUD's С. An AI aircraft told of the lock (message 1) in
an `FM10` file makes a draw of its own (`sim.md` "AI aircraft"): that is what draws every 33 steps in `SHOW_96` from its
step 4,993, where the EOS is off (**verified** 2026-12-22).

**The infrared range**: `((dot(direction, the target's nose) / 2 + 0.5) × 3750) << 8`: 30 km from behind, 0 head-on.

**The jammer** (E, unless its failure): the ECM's key bit and its changed bit (`0x81`) toggled; the failure puts the key
and pod bits out, keeps the rest of the level (`0x3C`) and sets both changed bits (`0xC0`) (`sim.md` "A sensor's search"
for what the ECM level does to a radar's reach). **The radar's and the EOS's failure** let their lock go and stop their
search; their keys do nothing from then on.

## The aim modes

| Aim mode | For | What it does |
|---|---|---|
| 1 | air-to-air missiles with a sensor | the mark from alpha and the zone; ready inside the seeker's cone, for `0x411`/`0x412` within 2/3 of the infrared range, others with the radar on, `0x414` within `0x753 << 8`; the time of flight distance / (mean speed − closing), 200..`0x3C0`; the far range shortened by the aspect and the closing speed; ПР, ОТВ inside the near range |
| 2 | infrared missiles in ФИ0, ШЛЕМ without the radar | the seeker finds its own target: the lock looks for an object with flag 1 within 320,000 in its cone (ФИ0 near the nose, `0x3FE9`; else within `0x88` of the look angles); the last that fits is kept (the original's slip, `corrections.md`); lost leaving the cone or 320,000, dead, or the key again |
| 3 | `0x425`, `0x426`, `0x428` (TV, laser) | without a target the seeker steered; the lock takes the ground object nearest the aim point (within distance × `0x593` / `0x4000`, the seeker's kinds) when within the far range; the aim point follows it; lost or the key again: the aim chosen again |
| 4 | `0x489`, `0x48A` (anti-radar) | the far range grown with the height (`>> 19`, not with `0x208`); with the radar searching nothing: the target is let go while the stations stay ready, and at the first step with the radar off again the original reads through the empty reference and ends (read); this program chooses the aim again there (`corrections.md` "What is not put right"); the lock takes the radar warning's radar nearest the nose in the cone (the direction kept is the last radar's looked at: the original's slip, `corrections.md`); lost when the warning no longer has it |
| 5 | `0x467` (Kh-31A, Kh-35) | needs the radar's lock; the zone |
| 6 | the gun outside ЗЕМЛЯ | may fire always; with a sensor the mark on the target and the zone; within `0xAF00` the gun's lead (`weapons.md`) as the aim mark, the time its result `>> 4`; beyond it the mark 0 and the time `0x14`. (Whole seconds, here only: the lead's result is in 1/16 s, as every other aim's time.) |
| 7 | the gun, rockets in ЗЕМЛЯ | the time to the ground of the shot (the path's step plus the muzzle speed along the nose) under gravity, held to the two ranges' times; the impact's body angles as the mark (its aim mark's y stays the last aim's: the original writes the height into x, `corrections.md`); ОТВ inside the near range, ПР inside the far one diving (pitch below `-0x5B`) with a station ready |
| 8 | bombs, the radar off | the impact point (the bombs' fall, `weapons.md`) as the aim point; phase 1 (upright, the point between two elevations, slower than 600): ПР and may-fire with the lift (`accel.y`) above 0; phase 2: the trigger held (`0x20` steps after the last shot) lays a ray to the ground: found, mode 9 |
| 9 | free-flying objects at a point laid down | the point: the one the held trigger laid down in mode 8; chosen by the radar's lock on the ground, the last aim point there was (mostly mode 8's impact), never the radar's own (**read**); the lock key back to 8; the time to the release, the far range the distance to the impact, the mark's azimuth; may fire upright, with the lift above 0 and under 8 to go; back to 8 beyond `0x5F0`, when may-fire went off, or the angle beyond `0x1000` |
| 10 | the KAB `0x222` | the seeker steered until a station is ready; with its point seen within `0x9C400` the lock takes the nearest ground object; then the two ranges from the fall with both drags; may fire between them with the mark within `0xE3`, upright and with the lift above 0 |
| 11 | nothing chosen | the marks and ranges cleared but the aim mark's y (the original's slip, `corrections.md`), aim mode 0 from the next step |

**The seeker** (modes 3, 10): unless the radar searches, the cursor's buttons move it by 4 (within ±500, below its
limit); every 16th step its axis laid to the ground (a ray along it within about 32 km, against the sea's 0 for its
reach) and checked by the line of sight (`map.md`), between those only while it is seen.

**The ground radar's point** (modes 5, 6): its body angles are what the radar screen's drawing computes from the
player's pose at the picture ("What the picture writes"), besides the modes' own steps.

## What verifies the fire control

**Verified** 2026-12-22. "x86": the original's own routine over random states, the same result every time
(`FireControlOriginalTests.cpp`); a flight: every field the same at every step up to where its comparison ends
(`verification.md` "The simulation's gate"). The older recordings hold no `fc.*` and compare none of it: `AIR6_ROUTE`,
`KVOTCHUR_TURNS`, `SHIP1_LIVE`, `T_FTOFF_*`, `T_FREEF_*`.

| Part | x86 | Flights | Hand-worked values |
|---|---|---|---|
| The master modes, their first weapon, the aim mode chosen, the next weapon | yes | ДВБ and ШЛЕМ `SWEEP1`; БВБ, ДВБ, ШЛЕМ `SHOW_96`; ЗЕМЛЯ the attack demos | ФИ0, reached by no flight |
| Radar modes 1 to 3 with the radar | yes | `SHOW_96` (532 steps of a lock) | |
| Radar modes 1 to 3 with the EOS | yes | none | the search, the lock, the track, its loss |
| Radar modes 4 to 6 | yes, but the ground object the lock finds (none is near in the test) | `SHIP1`, the point's angles at the pictures too (below) | |
| Aim mode 1 | yes | none | |
| Aim mode 2 | yes | none | ФИ0 |
| Aim mode 3 | yes, but its ground object | none | |
| Aim mode 4 | yes | `GATTACK4`, without a radar heard | with one |
| Aim mode 5 | yes | `SHIP1` | |
| Aim mode 6 | yes | `AEROS_D` chooses it, in НАВ | |
| Aim mode 7 | yes | `CAS_1`, `CAS_1_LIVE` | |
| Aim mode 8 | yes | `CAS_2`, `CAS_3`, `GATTACK1` to `GATTACK4` | |
| Aim mode 9 | yes | none before its first bomb | |
| Aim mode 10 | yes, but its ground object | `PINPOINT`, `PINPOINT_LIVE` | |
| The trigger up to the release | yes | the first shot of `CAS_1` to `CAS_3`, `GATTACK1` to `GATTACK3`, `PINPOINT`, `SHIP1`, `CAS_1_LIVE` and `PINPOINT_LIVE`: its step, the rounds, the shot's clock, the ready and selected stations the same; every shot of the attack demos | the neighbour, the ripple, the KAB alone, out of rounds |
| The file's version in the lock and the track (`weapons.md` "Live flight's branches") | yes, over the four versions | `SHOW_96` (`FM10`), `PINPOINT_LIVE` (`FM15`) | |
| Ctrl+W's selection, a reload's, the failures, the jammer's key, the joystick's buttons | no: **read** | `AEROS_D`'s button for C (step 4,933) | yes |

**The ground radar's point** is computed only at the pictures that draw the radar screen ("What the picture writes"),
as the original does: `SHIP1` agrees in every field at every one of its 3,624 steps (**verified** 2026-12-23), the
stretches where its point stands still while the cursor does (steps 318..336 and 418..443) among them — the pan holds
the screen's box outside the frame there. `T_DSHIP` agrees to step 7,855 with a picture after each step; past it the
reference's own pictures do not fall on every step, and flown at their moments (`--clock-from`, M6g step 7) it agrees
whole, as do the nine of M6g's survey whose first difference was the point (`verification.md` "M6g's survey").

## What the picture writes

**Read** (`sim.md` "What the simulation reads from the picture"): the look angles (the cockpit view's pan, and the
padlock following its target, each picture; a track records them), the padlock's target (chosen from the drawn poses
and the camera; the fire control's step and the padlock key call it), the ground point's angles (the radar screen's
drawing in ЗЕМЛЯ, each picture it is shown), the sun (`weapons.md` "Missiles"). Headless a picture follows each step,
so they are computed headless too: the look angles by `scene`'s views (`FlightViews` when no picture is asked for), the
ground point by the fire control at each picture that draws the screen (`FireControl::radarScreenPicture`, from
`World::radarScreenShown`, which `scene`'s choice of the cockpit's items sets at every picture, drawn or not:
`scene.md` "The radar screen", `sim.md` "What the simulation reads from the picture"). The padlock's choice, its look and its hold: **verified** 2026-12-22 (`scene.md` "The padlock").

## The trace

The fields the recorder writes from M6c step 1 (`trace.md` "The avionics' and the weapons' fields"): the fire
control's and the navigation's state under `fc.*` and `nav.*`, the master mode, the HUD's symbols, the selected weapon
and station; this program's simulation writes them all.

## Tests

The navigation (M6c step 3): `NavigationTests.cpp` on hand-worked values (every platform);
`NavigationOriginalTests.cpp` against the original's own routines over random states (Windows x86, as
`AiOriginalTests.cpp`); the reference flights (`verification.md` "The simulation's gate": `AIR6`,
`AEROS_D`, `AIR6_NAV` and `SWEEP1` with its next-mode key whole, `SHOW_96` and `KVOTCHUR` with their
navigation agreeing to their ends).

The fire control: `FireControlTests.cpp` on hand-worked values (every platform), for what no reference flight reaches;
`FireControlOriginalTests.cpp` against the original's own routines over random states (Windows x86), with what the
original calls outside of the fire control led into the test; the reference flights ("What verifies the fire
control").
