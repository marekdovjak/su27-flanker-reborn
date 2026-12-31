# flight-model

## Overview

The player's flight model: the aircraft's 1/16 s step (the controls with the autopilot, the air data, the atmosphere
and the tables by Mach, the engines and the fuel, the mass, the switches' effects, the wind and the turbulence, the
ground effect, the regime's own step) and its two moves, the older modes' once a step and live flight's at 128 Hz
(`verification.md` "The original's two modes of time"). State (M3 step 7, **verified** 2026-12-19): the three
reference flights the simulation can fly agree with the original's recordings at every step and field, `AIR1` (FM10,
1,500 steps, the take-off, the climb, the autopilot's altitude hold), `T_FTOFF_CLIMB` (FM15 live, a take-off and climb)
and `T_FREEF_TURNS` (FM15 live, turns in the air), each 3,200 steps; with the navigation (M6c step 3, 2026-12-22,
`avionics.md` "The navigation") `AIR6`, `AEROS_D` and `AIR6_NAV` fly the navigation's modes, which set the autopilot's
modes and targets, and agree to their ends or their next causes. The regimes the references never reach (slow, falling, the
departure, the Cobra, destroyed), the engines' failures and the autopilot's holds agree with the original's own
routines over random states (`Tests`). The warnings the flight model and the failures set (2026-12-21, "The
warnings"), for their sounds.

## Scope

Owns: what the player's aircraft does each step once placed: `PlayerAircraft::step`, the moves, the regimes, the
atmosphere, the engines, the controls and the autopilot. Does not own: the aircraft's placing, the switches' travel
and the keys' commands (`sim.md` "The player's aircraft", "The aircraft's commands"), the pilot's controls as given
(`sim.md` "The pilot's controls"), the tables' places in `FSIM.LBB` (`data.md` "FSIM.LBB as data"), the ground's
heights (`map.md`), the fixed-point math (`core.md`), the AI aircraft's own flight model and moves (`sim.md` "AI
aircraft").

## Key Files

- `src/sim/PlayerStep.cpp` — the step, the aircraft's own update (the ground below, the autopilot released on the
  wheels, the controls, the cockpit's flags), the moves and the turn rates.
- `src/sim/PlayerRegimes.cpp` — the regimes' steps.
- `src/sim/PlayerAircraft.h`, `src/sim/PlayerAircraft.cpp` — the aircraft's state, its pose from the path, the switches'
  effects, the Cobra's start, the fall, the warnings' counts; `src/sim/PlayerMessages.cpp` — the systems that fail, a hit.
- `src/sim/Atmosphere.h`, `src/sim/Atmosphere.cpp` — the Mach number and the density by the altitude, the wind and the
  turbulence by the height.
- `src/sim/Engines.h`, `src/sim/Engines.cpp` — the engines' three steps, their thrust and fuel, the status lamps.
- `src/sim/Controls.h`, `src/sim/Controls.cpp` — the controls the flight model reads, the autopilot's functions.
- `tests/unit/sim/FlightModelTests.cpp` — the parts on values worked out by hand (every platform).
- `tests/unit/fsimcode/FlightModelOriginalTests.cpp` — the parts against the original's routines (Windows x86).

## The step

**Read**; the order **verified** 2026-12-19 by the references. `PlayerAircraft::step`, every 1/16 s:

1. While its health is above 0, the aircraft's own update: its collision check when that is due (a hit ends the flight:
   `sim.md` "The collision check"); when its count runs out it looks at the ground 16 m ahead
   of the nose (`Ground::height`), again in 2 steps over land (the original works out 8 to `0x20` by the height, then
   sets 2: its slip, kept), in 16 at sea; on the wheels the autopilot is released and its lamps
   go out; the drag chute drops below the speed `0x32` or above 200; in another master mode than
   НАВ the fire control's step; in НАВ the navigation's (on the wheels no pitch or bank is wanted), and then an
   end code set but the quit's (the ejection's, from the key handler at the step's
   start) ends the update there, and the step ends the flight as in 9, without the controls and the
   regime (`sim.md` "The flight's end"; **verified** 2026-12-24 by `6DONE` and `SPEED`); the controls
   ("The controls and the autopilot"); the wingmen's radio's time (`ai.md` "The player's orders, the radio and the
   tail gunner"); every 8th step the cockpit's flags (near the ground, on the wheels, the trims
   centred), the afterburner's switch following the left engine's rpm above `0x1004`, refuelling or dumping fuel.
2. The switches' moving parts on by the clock, and what the parts add ("The switches").
3. The speed from the fine speed, the altitude (the height `>> 5`, 1..23,000 m), the height above the ground, the
   smoothed altitude, the dynamic pressure from the density and the speed, the indicated speed, the pressure the
   controls feel (doubled with the pitot failed), the pressure per mass, the body's acceleration and the slip ball.
4. Every 16th step: the empty mass ratio (smoothed an eighth), the Mach number and the density ("The atmosphere"), the
   drag and limit tables' rows at the Mach number (the limit row interpolated by the drag row's Mach: the original's
   slip, kept, `corrections.md`), the engines' thrust at the Mach number and height and the fuel burnt off the mass, the wind and the
   turbulence at the pose's height (over ground higher than half the aircraft's height a gust from the wind; below 2 km
   above it a wind up from the ground), the leading edge's target by Mach, the flaps and alpha.
5. The leading edge a sixteenth towards its target.
6. The path's step: the fine speed along the path's nose; off the wheels the wind added and the turbulence's gust
   (by the sine of speed × clock), which is also the zero-lift angle; the velocity, the step without the wind and the
   aircraft's velocity.
7. Both engines' steps ("The engines"), their mean thrust and drag, the thrust per mass, the pitch moment a sixteenth
   towards the switches'.
8. Below 32 m the ground effect on the lift slope and the pitch stability.
9. Unless the update ended the flight: below the ground the flight ends (2); else the regime's step ("The regimes").
   An ended flight: the outside view unless the pilot ejected, the flight left (`leaveFlight`), a crash's explosion.

## The atmosphere

**Read**, **verified** 2026-12-19 (the references and the original's routines). The default is `FSIM.LBB`'s weather
record; a mission's weather record replaces it. The speed of sound falls with the altitude to 11 km and stays there;
the Mach number is the speed over it, the density falls as `(25000 - h) / (25000 + h)` of the record's. The turbulence
by height bands, the wind high up, blended down to the low wind, and scaled down near the ground.

## The engines

**Read**, **verified** 2026-12-19. Each engine is in one of three steps (the trace's `player.engine.*.state`):

| State | Its step |
|---|---|
| 0 running | rpm and thrust towards the throttle's (idle below `0x333`, military power at `0xDE8`, the afterburner from `0xEA6`): within `0x40` at once, else a 32nd (a 16th above `0x1000` rpm); the afterburner's lamp above `0x1000` rpm; the temperature from the rpm; out of fuel it stops; the fuel lamp when the fuel left is short of the way home to the approach's entry |
| 1 burning (failed) | hotter by 2 a step, the rpm down to idle; at 900 it burns out and stops, its drag doubled |
| 2 stopped | spinning down and cooling; at rest it restarts above `0x1D6000` of fuel unless burnt out; the fire lamp above `0x337` |

The thrust table's row follows the Mach number; the thrust lapses as `1 - (h / 20000)²` and is scaled by the
weather's; the fuel burnt by each engine's thrust (with the afterburner its own rate). Out of fuel no thrust.

**A failure sets it on fire** (**verified** 2026-12-22 by `SWEEP1`'s left engine from step 983 to its crash; the burning
out **read**): unless it has stopped it burns, and with no trail of its own yet it gets one at its nozzle (`data.md`;
`World::engineTrails`): at an offset, colour 8, width 9, width's shift 1 (`sim.md` "Trails"). Burnt out, the trail is let
go. One the speed has cut (below 10, above `0x294`) stays the engine's: no second one.

**The throttle's detents** (**read**; **verified** 2026-12-19 by `T_FTOFF_CLIMB`, two Page Up from idle to military
power): Page Up sets the throttle to the next of `0x333` (idle), `0xDE8` (military power), `0xEA6` (the afterburner's
start) and `0x1000` above it, Page Down to the one below (`0` under idle); the numpad's + and - move it by `0x20` a step
(`sim.md` "The keys", "The pilot's controls").

## The controls and the autopilot

**Read**, **verified** 2026-12-19. Each step the autopilot's allowed and running functions run in the original's order
(engage, release, the altitude, the bank, the pitch), then the controls are the pilot's plus the autopilot's trims,
held to their ranges (the throttle to `0xDE8` with an engine failed), and the pilot's own pitch held at `0x800`.
Engage starts the altitude hold (its target the height, at least `0x640`) or the bank and pitch hold, by the lamp the
key lit. Release takes the roll and rudder trims off at once and the pitch trim by 3 a step, off below `0x30`. The
holds move the roll and pitch trims by their errors and rates, a step at most `0x40` and `0x30`; the altitude hold
aims the pitch by the height's error and the climb (a product with two bits cleared: the original's slip, `corrections.md`),
within `-0x222` (lower with speed) .. `0x555`.

The pilot's controls are read at the step's start (the keyboard's and the joystick's, `sim.md` "The pilot's
controls"), never per picture; the flight model reads them only in its 1/16 s step, the 128 Hz moves not at all.

## The switches

**Read**, **verified** 2026-12-19. Each step the moving parts go on (`sim.md` "The aircraft's commands" for the
travel); each part's share of its whole travel scales its drag, lift and pitch moment from `FSIM.LBB`'s table (gear,
flaps, air brake, chute). The wheel brakes add their friction while W is held.

## The regimes

**Read**; the wheels and flight **verified** 2026-12-19 by the references, all of them by the original's routines.

| Regime | Its step |
|---|---|
| 0 the wheels | the lift and the thrust against the weight, rolling friction (more below the speed 10) and the brakes; above the rotation speed the stick asks for a load (its bits 4 to 13 lost before the shift: the original's slip, `corrections.md` `takeoff-load`) and alpha follows, held to the ground's alpha range; lifted off: the older positions from the pose, regime 1; still rolling 48,000 units (1.5 km) or more from its airfield: the flight ends |
| 1 flight | the stick's load as an alpha target (damped by the pitch and load rates without the autopilot), alpha towards it; the lift (halved above the stall's angle), the drag polar, the sideslip from the rudder and a failed engine, the roll; slow below the pressure `0xE1`, a departure beyond alpha's or beta's limits; the touchdown below the gear's height |
| 2 slow | alpha towards its target weakened by the pressure; flight above `0x124`, falling below `0x46`, a departure at large alpha and beta |
| 3 falling | the path straight down, the nose pushed by alpha; slow again above the pressure `0x46` |
| 4 departure | alpha towards a spin's, the yaw from the rudder, the roll and a failed engine (the side reversed above `FM10`); slow again below alpha `0x4E3`; below the gear's height the flight ends |
| 5 Cobra | alpha up to `0x1000`, back down at the Cobra's rate, flight again below `0x1C7`; the speed kept above the least for the density; below the gear's height the flight ends |
| 6 destroyed | the path's nose dropping, alpha and beta towards their targets; below the gear's height the flight ends |

The touchdown (regime 1 below the gear's contact height): too fast down, nose low, banked or the gear up ends the
flight (with the head's lenient touchdown a steeper descent and a lower nose pass); else the path levelled onto the
runway, regime 0, and the nearest airfield within 48,000 units (1.5 km) its airfield (none: the flight ends).
The Cobra starts by the
key K in flight within its pressure and Mach limits, without the autopilot or a failed engine.

## The moves

**Read**, **verified** 2026-12-19. Both turn the path by the rates (on the wheels the yaw from the rudder; else the
side force, the lift less the gravity) and move the position by the path's step, the speed changed by the
acceleration less the gravity along the path; then the pose from the path. The older modes (below FM15) once a step
after the objects with the short axes; live flight (FM15) eight times a step with the fine axes, an eighth each (the
sub-steps of `sim.md` "The rates": a count other than 8 would have to scale that eighth). How many of the eight run
before the objects' step is the clock's (`sim.md` "The time loop"): the 1/16 s step reads the position they left
(the altitude, the ground below), so another split is another flight.

**The live take-off** (**verified** 2026-12-19, `T_FTOFF_CLIMB` and `T_FTOFF_CLOCK`): placed on the runway at rest
(`sim.md` "The airfields"), two detents to military power, the wheels' regime, the rotation and the lift-off at about step 350, the gear raised (G) at 400, the climb and the altitude held (H) from
640.

## The warnings

**Read**. Four warnings, bit `1 << n` of the player's `warnings` for warning n, each with its sound (`audio.md`) and
its lamp (`warningLamps`: the cockpit's round lamp blinking on the clock's 8 for 1 to 3, the launch lamp on its 4 for 4;
`scene.md` "The instruments"):

| Warning | Set by | Lasts |
|---|---|---|
| 1, the master warning | a failure not had yet, of any system but the pitot's, `0x800` and `0x8000` (`0x76FF`), when its event comes (`sim.md`); the fuel lamp lit by an engine's step while it was out ("The engines": short of the way home, not when the fuel runs out) | until M |
| 2, the caution | each step the gear down above the pressure `0x708`; every 8th step near the ground (the cockpit's near-ground flag); each departure step; a radar's search seen (`sim.md` "The radar warning") | 16 steps |
| 3, a radar locked on | a radar's lock or its emission (their messages: `sim.md` "The radar warning") or a missile's seeker on us | 48 steps |
| 4, a missile launched at us | its message, or a launch at a wingman within 400 m, unless the warning system failed (failure `8`) | 80 steps |

A warning set again sets its steps again. At the end of the step's cockpit part (after the cockpit's flags) the
steps of 2, 3 and 4 are counted down while set, each warning cleared when its count reaches 0; the master warning has
no count. M (the cockpit's key, `sim.md` "The keys") clears them all and their counts. The original takes the
warning's bit modulo 32 (a warning past 4 would write past its counts; no caller gives one): here only 1 to 4 count.
The switches' lamps (`switchLamps`) are the parts that are out, the moving ones blinking on the clock's 2. The caution
also puts out the chute's; the gear's warning lights it, but sets the caution in the same step, which puts it out. The
g-meter's marks (`leastLoad`, `mostLoad`) take the load every 4th step, from 1 g at the placing. Only the picture reads
these (`scene.md`). The
warnings are not in the trace (the original's references do not record them; nothing of the flight reads them but
the sound and the lamps).

## The systems that fail

A failure (`PlayerAircraft::fail`: the mission's, `sim.md` "The events"; a hit's, "A hit on the player") sets the
systems' bits (`player.failures`); each one not had yet does at once (**read**; the marked ones **verified**
2026-12-22 by `SWEEP1`'s hits at steps 859 and 983):

| Bit | System | At once |
|---|---|---|
| `0x1`, `0x4` | the radar, the EOS | off (`avionics.md`) |
| `0x2` | the radar warning | its lamps out |
| `0x10` | the hydraulics | the air brake in when it is out |
| `0x20` | the autopilot | its bank and pitch gains × 4 (**verified**) |
| `0x40`, `0x80` | the left and the right engine | on fire ("The engines"; the left **verified**) |
| `0x200` | the decoys | none left (**verified**) |
| `0x1000` | the jammer | the key's and the pod's jamming off |

and the master warning for any of `0x76FF` ("The warnings"). What a failed system does later is in its own part.

## A hit on the player

**Built** 2026-12-22 (M6d step 5, `PlayerAircraft::hitSystems`). **Verified** 2026-12-22: the draws, the strengths, the
systems that fail and the shake asked for against the original's own routine over 500,000 random hits (x86); the draws
and the failures by the five recorded hits that leave the player flying (`SWEEP1` 859 and 983, `SHIP1` 2,654 and 2,976,
`SHIP1_LIVE` 2,054 in an `FM15` file), each ending at the recorded generator.

The health falls where the damage is done (`weapons.md` "Hits"); while some is left the player is told the damage
(message 6), and it goes through its 15 systems' strengths (`World::systemStrengths`, `sim.md`; the bit of a failure is
the system's number):

- A system is drawn (15, the simulation's generator) and loses the damage. With strength left the hit ends there. One
  that had less than the damage is at 0 and fails, and what is left of the damage goes on to the next drawn; one drawn
  again at 0 passes it on whole.
- A system left with exactly 0 does not fail, and the draws go on with a damage of 0 (the original's slip,
  `corrections.md`); a later hit that draws it fails it.
- From `FM15` on a hit draws at most 16 times. `FM12` and older have no end but a system with strength left: with none
  the original would draw for ever; this code stops there.
- Then the systems fail together (`fail`). A hit without health left does nothing here.
- **A wingman's hit**: in formation it passes its message to its top leader (`sim.md` "AI aircraft"). A hit names no
  sender, so a leading player takes it as its own and its own systems are damaged, its health not (the original's slip, `corrections.md`,
  **verified** by x86 for the message as it comes).
- **The shake**: 5 pictures for a damage under 11, else 9 ("The cockpit's shake").

## The cockpit's shake

**Read**; a hit's pictures **verified** by x86 (`HitsOriginalTests.cpp`). The step sets how many pictures the cockpit still
shakes (`PlayerAircraft::shake`), the views count them down, one a picture in any view, and draw it (`scene.md` "The
cockpit's shake"):

| Cause | Pictures | When |
|---|---|---|
| the loads | 2 | in flight, looked at every 32 steps and at each step after a shake they set: the pressure (`qScaled`) above 10,000; above `0x1194` with the flaps or the air brake out; alpha beyond ±`0x42D` with the pressure above `0x46` |
| the Cobra | 3 | in its first phase, alpha above `0x42D` |
| the touchdown | 3 | the first wheel down |
| a hit | 5, or 9 from a damage of 11 | always; the others only while it does not shake |

The start of a Cobra stops it. A hit of 11 and more also throws the palette to the red's end in the cockpit (the fade
level `-0x200`, `scene.md` "The palette"), from where it comes back. Nothing of the step reads the pictures left but the
loads' and the Cobra's next shake (`sim.md` "What the simulation reads from the picture").

## The player destroyed

**Verified** 2026-12-22 (`SHIP1` 3,308, `GATTACK4` 442, `CAS_3` 1,164: the state of that step): told that it is destroyed
(`weapons.md` "An aircraft's destruction") the player goes into the regime 6 (`startFalling`: a roll rate of `0xCC`, no
acceleration, alpha's and beta's targets 0) and is ejected: the controls but the throttle cleared, cockpit `0x8000` on
and `0x800` off, the seat (`weapons.md` "The ejection seat"), the end code 4, its flight told. The regime flies it to the ground, where it crashes as any other.

## This code's limits

The tables' rows stop at the tables' ends (the original walks past them; no flight reaches them); a
division the original faults on (a crash of the program) gives 0.

## Tests

- `tests/unit/sim/KeysTests.cpp` (every platform): the warnings set, counted down, the master warning kept, M.
- `tests/unit/sim/FlightModelTests.cpp` (every platform): the Mach number and the density, the wind's bands, an engine
  from rest, burning out and restarting, the controls' limits and the autopilot's release, on values worked out by
  hand.
- `tests/unit/fsimcode/FlightModelOriginalTests.cpp` (Windows x86 with the game): the atmosphere at a height and
  the wind there (2,000,000 inputs each), the engines' three steps and the thrust and fuel flow (2,000,000
  each), the controls' update with the autopilot (2,000,000), the regimes' steps (300,000 random states each for flight,
  slow, falling, the departure, the Cobra, destroyed and the wheels, and near the ground), the state written at its
  places in the original's aircraft and globals. The original's division faults are skipped and counted.
- `tests/unit/sim/HitsTests.cpp`, `tests/unit/fsimcode/HitsOriginalTests.cpp`, `tests/unit/sim/HitsGameTests.cpp`: a hit
  on the player's systems, on hand-worked values, against the original's routine and by the recorded hits.
- The reference flights (`verification.md` "The simulation's gate"): `sim-AIR1`, `sim-T_FTOFF_CLIMB` and
  `sim-T_FREEF_TURNS` whole.
