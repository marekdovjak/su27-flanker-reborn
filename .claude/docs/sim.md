# sim

## Overview

The simulation: the world of one flight and its 1/16 s step, the same as the original's step by step
(`architecture.md` "The simulation and the picture"). Built whole (M0 to M6g); how far it agrees with the original:
`verification.md`. In it:

- the object list in the original's order with its ids and messages, the events by their time, the clock, the step of
  both modes of time with the 128 Hz split as an input, the time loop as the original's main loop runs it from the clock
  (a picture's advance in ms its input);
- a mission or track loaded into it: the head, the flight groups as events, the failures, the weather, the ground
  objects and units in their map cells, the target marks, the map's hits and craters;
- the player's aircraft placed by its flight group and flown by its flight model (`flight-model.md`), its controls from
  the keys, the joystick or a track's records, its avionics (`avionics.md`);
- the AI aircraft made by their flight groups, their route, take-off, landing and formation ("AI aircraft"), the units'
  sensors and the sides' contacts; what they decide: `ai.md`;
- the weapons, effects, decoys, hits and destruction (`weapons.md`), the trails and the T key's smoke ("Trails");
- the picture's part of the simulation's frame: the time of day refreshed every 9th picture, the drawn poses
  predicted, the view keys and the cursor buttons handed to the views (`scene.md`), which write the look angles back;
- a flight run headless, the same in every program (`reborn`, `reborn-headless`, the Symbian program), or in reborn's
  window by the wall clock, with the state trace written after every step.

Not followed: two of the values the picture writes, a removed object kept by a view and the map blocks' cache ("What
the simulation reads from the picture").

## Scope

Owns: `src/sim/` (the ground's heights: `map.md`), what the simulation does with the game's data and a mission, the
order of a step, which fields of the trace the simulation writes. Does not own: the files' formats (`mission.md`,
`data.md`, `lbb.md`, `map.md`), the trace's format and `trace-diff` (`trace.md`), the reference flights and the gate
(`verification.md`), the command line that runs a flight (`app.md`), the fixed-point math (`core.md`), what the ground
units and the AI aircraft decide (`ai.md`).

## Key Files

- `src/sim/SimObject.h` — an object of the world: its id, side, kind, flags, health, pose, velocities and its steps.
- `src/sim/ObjectList.h`, `src/sim/ObjectList.cpp` — the object list, the still objects, the table of ids, the
  messages.
- `src/sim/NetworkGame.h`, `src/sim/RemoteAircraft.h`, `src/sim/RemoteAircraft.cpp` — a network game's side of the
  world: what it tells the session, another computer's aircraft (`network.md`).
- `src/sim/Events.h`, `src/sim/Events.cpp` — the events by their time.
- `src/sim/GameData.h`, `src/sim/GameData.cpp` — the game's data a flight needs, loaded once.
- `src/sim/MapCells.h`, `src/sim/MapCells.cpp` — the map's cells and their objects as the simulation keeps them, the
  query of the ground's objects and the nearest one, a hit on the map's objects, a crater; the cells the flight
  changed (`CellList::changed`, `forEachChanged`: the picture draws them instead of the map's, `scene.md` "The frame
  snapshot").
- `src/sim/GroundObjects.h`, `src/sim/GroundObjects.cpp` — the mission's ground objects and units made from their
  records, their map cells, their steps so far, the SAM site, the target mark; the ground store that holds them.
- `src/sim/Sensors.h`, `src/sim/Sensors.cpp` — a radar's reach, what a radar type sees, a unit's sensor's search and
  its contacts, the radar warning's messages ("A sensor's search").
- `src/sim/SideContacts.h`, `src/sim/SideContacts.cpp` — the sides' contacts tables and their event ("The sides'
  contacts").
- `src/sim/Radio.h`, `src/sim/Radio.cpp` — the wingmen's radio the picture shows (`ai.md` "The player's orders, the
  radio and the tail gunner").
- `src/sim/PlayerMessages.cpp` — the player's aircraft's messages: the radar warning's lamps and their end ("The radar
  warning").
- `src/sim/Airfields.h`, `src/sim/Airfields.cpp` — the airfields, the nearest one, the runway claimed, a group placed,
  a runway's approach.
- `src/sim/Stations.h`, `src/sim/Stations.cpp` — an aircraft's stations loaded from its group's extra values, a
  weapon's station found.
- `src/sim/FlightGroup.h`, `src/sim/FlightGroup.cpp` — a flight group read and its spawn; the failure event.
- `src/sim/Aircraft.h`, `src/sim/Aircraft.cpp` — what every aircraft has, the player's and the AI's: the aircraft's
  init, the switches and their moves, a flight's links (its top leader, its tail, a wingman, leaving the flight, a
  flight split, its place in the flight) and the messages to a flight.
- `src/sim/PlayerAircraft.h`, `src/sim/PlayerAircraft.cpp` — the player's aircraft placed, its pose, its switches'
  effects; its flight model's step, regimes and moves are `flight-model.md`'s.
- `src/sim/AiAircraft.h`, `src/sim/AiAircraft.cpp` — an AI aircraft made, its step, its two moves, its waypoints and
  modes, the terrain ahead ("AI aircraft").
- `src/sim/AiFlight.cpp` — the AI's flying building blocks and the route ("AI aircraft").
- `src/sim/AiModes.cpp` — the take-off, the landing and its final approach, the formation, the wingmen let go, the
  destroyed aircraft's dive, the flight's messages answered ("AI aircraft").
- `src/sim/AiPursuit.cpp` — the pursuit of another aircraft: the aspect measured, the manoeuvre chosen and flown, the
  pull-out near the ground ("AI aircraft").
- `src/sim/Collision.h`, `src/sim/Collision.cpp` — a moving object's collision check ("The collision check") and the
  box test it ends in (`weapons.md` "The collision's box test").
- `src/sim/Hits.h`, `src/sim/Hits.cpp`, `src/sim/SmokePlume.h`, `src/sim/SmokePlume.cpp` — the explosions, the damage,
  a ground object's destruction, the map's hits and craters, the smoke plumes; their store (`weapons.md` "Hits").
- `src/sim/Trail.h`, `src/sim/Trail.cpp` — a trail: made, begun, its step and its origin moved; the trails' store; the T
  key's smoke ("Trails").
- `src/sim/Effect.h`, `src/sim/Effect.cpp` — an effect: its makings, step and moves; the effects' store; the drag chute
  and the decoys dropped; the player's decoys (`weapons.md` "Effects", "Decoys").
- `src/sim/MovingObject.h`, `src/sim/MovingObject.cpp` — a moving object that is no aircraft: its construction and its
  two moves, the effects' and the weapons' (`weapons.md`).
- `src/sim/PlayerCommand.cpp` — the aircraft's commands from the keys, the ejection.
- `src/sim/EjectionSeat.h`, `src/sim/EjectionSeat.cpp` — the ejection seat and its parachute (`weapons.md` "The ejection
  seat").
- `src/sim/Navigation.h`, `src/sim/Navigation.cpp` — the navigation computer of the master mode НАВ (`avionics.md` "The
  navigation"); `src/sim/PlayerStep.cpp` runs its buttons and step in the player's update.
- `src/sim/Input.h`, `src/sim/Input.cpp` — the pilot's controls as given: the stick, pedals, throttle, trims, buttons,
  the keys held, the keyboard's or the joystick's controls each step, the reader's choice and the centring.
- `src/sim/Joystick.h`, `src/sim/Joystick.cpp` — the joystick's readings, its device, the flight's joystick, an axis's
  deflection, a device's axes made readings ("The joystick").
- `src/sim/Keys.h`, `src/sim/Keys.cpp` — the key codes and the key handler, the key state beside the controls; the
  window's key messages as the key queue's codes (`WindowKeys`).
- `src/sim/TrackPlayer.h`, `src/sim/TrackPlayer.cpp` — a track's step records played at their clock, its end.
- `src/sim/World.h`, `src/sim/World.cpp` — the world: the mission loaded, the frame (its key queue, its steps), the
  step.
- `src/sim/FrameClock.h`, `src/sim/FrameClock.cpp` — the time in ms, the steps and the part it reaches, the pictures'
  pacing.
- `src/sim/Rates.h` — the simulation's rates as parameters, the original's by default.
- `src/sim/SoundRequests.h` — what the steps ask of the sound, in their order ("The sound's requests").
- `src/sim/RadarScreenContacts.h`, `src/sim/RadarScreenContacts.cpp` — the contacts the cockpit's radar screen shows
  ("The time loop"; `scene.md` "The radar screen").
- `src/sim/TimeOfDay.h`, `src/sim/TimeOfDay.cpp` — the time of day: its keys interpolated, the sun, the camera's flags,
  the day's colours, the cockpit's light, refreshed every 9th picture; the palette at a time of the day.
- `src/sim/TraceRecorder.h`, `src/sim/TraceRecorder.cpp` — the state trace written from the world.
- `src/sim/HeadlessFlight.h`, `src/sim/HeadlessFlight.cpp` — a flight run (`FlightRun`): headless, the same in every
  program, or frame by frame in a window; the headless command line ("A flight run headless", "A flight in a window").
- `tools/headless/` — `reborn-headless`, the headless simulation as a desktop program of its own.
- `tools/symbian/headless/` — the same on Symbian, and its flights run in EKA2L1 and on the phones.
- `src/sim/CMakeLists.txt` — the target (`build.md`).
- `tests/unit/sim/WorldTests.cpp`, `tests/unit/sim/WorldGameTests.cpp` — the world without the game (every platform)
  and with it ("Tests").
- `tests/unit/sim/GroundObjectsTests.cpp` — the ground objects, units and cells on tables and blocks written by the
  test (every platform); `tests/unit/fsimcode/GroundOriginalTests.cpp` the query against the original's ("Tests").
- `tests/unit/sim/SensorsTests.cpp` — the sensors, the sides' contacts and the radar warning on tables written by the
  test (every platform); `tests/unit/fsimcode/SensorsOriginalTests.cpp` the radar's reach against the original's
  ("Tests").
- `tests/unit/sim/KeysTests.cpp` — the keys, the controls, the switches' moves, a track played and written, the
  sound's requests and the warnings, without the game (every platform).
- `tests/unit/sim/JoystickTests.cpp`, `tests/unit/sim/JoystickGameTests.cpp`,
  `tests/unit/fsimcode/JoystickOriginalTests.cpp`, `tests/tools/JoystickFlight.cmake`, `tests/joystick/` — the joystick
  ("Tests").
- `tests/unit/sim/AiAircraftTests.cpp`, `tests/unit/fsimcode/AiOriginalTests.cpp` — the AI aircraft's links and moves
  (every platform) and its routines against the original's (Windows x86); its fight's: `ai.md`.
- `tests/unit/sim/TrailTests.cpp`, `tests/unit/fsimcode/TrailOriginalTests.cpp` — the trails and the T key's smoke
  (every platform) and their routines against the original's (Windows x86).
- `tests/unit/sim/EffectTests.cpp`, `tests/unit/fsimcode/EffectOriginalTests.cpp` — the effects, the decoys, the
  jettison (every platform) and the effect's routines against the original's (Windows x86) (`weapons.md` "Tests").
- `tests/unit/sim/HitsTests.cpp`, `tests/unit/fsimcode/HitsOriginalTests.cpp`, `tests/unit/sim/HitsGameTests.cpp` — the
  box test, the hits and the plumes (`weapons.md` "Tests").
- `tests/tracks/` — the step each reference flight agrees to (`verification.md` "The simulation's gate").

## The game's data

`loadGameData` reads, once before any flight: `FSIM.LBB`'s trigonometric and simulation tables (`data.md` "FSIM.LBB as
data"), the libraries `MAP.LBB`, `MAP0.LBB`, `FS.LBB` and `SHPLIB.LBB` (a missing one finds nothing; `SHPLIB.LBB`
must open), the object kinds of `shplib.bin`, each model found as the original's loader finds it with `SHPLIB.LBB`
in the map's slot and `FS.LBB` in the second (`data.md` "The object kinds"), the ground unit types and their radars,
mounts and fire channels (`data.md` "The ground unit types"), the weapons' and the avionics' tables (`data.md` "The
weapons' and the avionics' tables"), the game's object detail that keeps the map cells' objects
(`su27.ini`'s, else `FSIM.LBB`'s default: `data.md`; a flight may have another, "A flight's object detail"); the picture's part of the frame: the
game's palette, the time of day's tables and its 19 keys (found the same way), the views' tables (`data.md`). The caller gives the files' bytes
(`GameFiles`) and keeps them while the data are used.

## Objects

Every object has (**read**): an id (16 bits; the top 4 the computer's in a network game), a side (0..4), a kind (its
low 9 bits index the kinds), flags, health, the pose (1.14 axes and a 32-bit position) and its fine form (`<< 3`), a
velocity (16-bit, 1/8 unit per 128 Hz step) and a speed. The flags this code names:

| Flag | Meaning |
|---|---|
| `0x8` | a mission's target |
| `0x100` | a weapon |
| `0x800` | a ground object, kept in its map cell |
| `0x1000` | it moves |
| `0x2000` | it takes the 1/16 s step |
| `0x4000` | it takes the 128 Hz step (`FM15`), the older step below `FM15` |
| `0x8000` | in the world |
| `0x10000` | an aircraft |
| `0x20000` | the player's aircraft (set in files above `FM12`) |
| `0x40000` | a mission's target marked for a side (a target mark) |
| `0x80000` | another computer's |
| `0x100000` | the other computers know it (a network game) |
| `0x200000` | removing it does nothing |

Bits 0..10 come from the kind (`data.md` "The object kinds"); bits 11..15 of a kind's flags are left out.

## The object list

**Read**, and **verified** 2026-12-19 for the player's id and place in the list against the four reference flights.

- **Adding**: the object is marked in the world (`0x8000`); an object that steps, takes the 128 Hz step or is
  another computer's goes to the head of the object list, any other to the head of the list of still objects. Its id
  is the last id plus the step (1 alone), its low 12 bits, with the computer's top 4 bits (0 alone): the first object
  of a flight is 1, and ids wrap after `0xFFF` to 0. It goes to the head of its bucket of 256: `((id >> 8) + id) & 0xFF`,
  the shift arithmetic on 16 bits. A ground object (`0x800`) has its map cell's entry made or moved first ("Ground
  objects and units"). A target or a weapon added is an event of the debriefing (`debriefing.md`).
- **Removing** (not for flag `0x200000`): a target with health an event of the debriefing; then health 0, flags `0x8000` and `0xFF` cleared, out of both lists and its
  bucket, id 0. Its link to the next object stays, so a walk of the list that removes it goes on.
- **In a network game** (`network.md`) the ids of this computer's objects have its number in the top 4 bits
  (`ObjectList::setOwnIds`), another computer's object is listed by the id its owner gave (`addWithId`), and the list
  tells the session what comes and goes; a message to another computer's object goes to its owner.
- **Finding** an id: its bucket's chain, the newest first.
- **Messages** (from, to, kind, argument) wait on a stack and are delivered at the step's end, the last sent first; to
  `0xFFFF` every object of the list, else the object of the id if there is one. This code keeps at most 512 a step and
  counts any more as lost (the original has no limit; no flight is known to send that many).

## The events

The mission's events wait in one list sorted by when each is due (**read**). Scheduling with a delay sets `due` =
clock + delay and walks past every event whose time from now (`due - clock`, unsigned) is less than the delay, so a new
event goes before those due at its own time and a delay "below 0" (wrapped) comes last. Each step, while the first is
due (`due <= clock`, unsigned) it is taken off and run; its result is the delay it runs again after, 0 when it is done.
Something of the mission is still to come while a flight group (1), an aircraft's destruction (`0x1B`) or a destruction
(`0x1C`) waits.

## The clock

`clock` is the simulation's clock in 1/16 s steps (the mission's time of day). The head's clock is set through the
original's time (**read**, **verified** 2026-12-19 on `AIR1`): milliseconds = clock × 1000 / 16, back to steps as
(ms / 125) × 2, so it starts at an even step (a whole 1/8 s). A trace's step 0 holds the clock after the first step.

## The step

**Read**, and the order **verified** 2026-12-19 as far as the references show it (the player's place and the clock).
A frame runs the steps its time reaches ("The time loop"). One step:

1. A track played: its records due ("A track played"; at its end nothing more of the step runs), then the pilot's six
   controls and the look angles as the records last gave them. Else, while the player's health is above 0 and it has
   not ejected, the pilot's controls read ("The pilot's controls"). A track being written: the six and the look
   angles that changed into its record (`mission.md` "Writing a track").
2. The events due.
3. Files above `FM12`: the 128 Hz steps due before the objects (`fmStepsDue`), each over every object with `0x4000`.
4. Every object of the list with `0x2000` steps, from the list's head as the step began: result 1 finishes it
   (`0x8000` cleared); result 2 ends the player's flight (5 sends the player back to waypoint 0; 0 becomes 2; for 2, 3, 6
   and 9 the object is finished too).
5. The objects those steps added (now before the old head) step too; only their result 1 counts.
6. The finished objects removed.
7. The messages delivered.
8. Files below `FM15`: the older step of every object with `0x4000`.
9. `fmStepsLeft += 8`, the clock + 1 (a track being written: the step's record ends), `fmStepsDue = 8 - split`, `fmStepsLeft -= fmStepsDue`; above `FM12` the 128 Hz
   steps left run now (8: the sub-steps, "The rates").

The split is the frame's part of the time past its last whole step ("The time loop"), or forced (`LoadOptions::split`,
`forced N`: the references), 0 below `FM15` (the original predicts the pictures there). Both counters start at 0, so
the first step runs no 128 Hz step before its objects.

## The time loop

**Read**; **verified** 2026-12-19: four live flights the original flew with its own split (the harness at the normal
speed, 16 ms pictures, 3,200 steps each, two of them with late pictures that ran two steps) flown from each step's
recorded time give the same split and state at every step (`verification.md` "The simulation's gate").

`World::runFrame(advance)`, the original's main loop once a picture:

1. With no object left the clock jumps to the step before the mission's next event (the time set there), or the end
   code is 8 when nothing of the mission is to come (the steps run all the same). Neither while a network game runs (its
   players share the time).
2. The time on by the picture's advance (ms, the clock's input, below): the steps it reaches (the target) and its part,
   the 1/128 s past the last whole step (`FrameClock::advance`). The part is the steps' split unless one is forced; below
   `FM15` it is 0 and the drawn poses are predicted the ms past the step's start ahead, at most 20 (the picture's).
3. A loop: the key queue read through the key handler ("The keys"); the target behind the clock: done; the target
   reached: the 128 Hz steps the part has grown by since the step's end run now (when the part is not 0, some are due
   and `8 - part < fmStepsDue`: `fmStepsLeft = fmStepsDue + part - 8`, `fmStepsDue = 8 - part`), done; else one step
   ("The step") and the loop again. So between two objects' steps there are always 8 128 Hz steps; the clock decides
   only how many come before the second, and a picture between them runs those its time has reached.
4. The drawn poses predicted ("The drawn poses"), then the frame's end ("The flight's end"). The picture follows
   (`scene.md` "A picture"): the view, then the picture's end (`World::endPicture`: the time of day's countdown).

The keys are read at the loop's top, before each step: the window's keys arrive between pictures, so a picture's keys
are read before its first step; a key a script gives at a step is read after it (the recorder's, `verification.md`
"Recording a reference"). A track played ends inside a step (its records): the loop and the frame end at once.

**The time** (`FrameClock`): the original's milliseconds since the day began (64-bit); the steps
`(ms × 16 / 125) >> 3`, the part its low 3 bits. Set to a step (the head's clock, an empty world's jump): ms = steps ×
1000 / 16, back to steps through whole 1/8 s (`(ms / 125) × 16 >> 3`, an even step and part 0: the original's slip,
harmless, the next advance computes them anew).

**The pacing** (**read**; the app's, from the wall clock; never the steps'): a picture's advance is the level's period
× the speed + the last picture's lateness (at most 1,000 ms; none while stopped), and the next picture is due a period
(and the lateness) later. At the picture's end it waits until due; a late picture goes a level slower and keeps its
lateness for the next advance; more than `times` pictures in a row with more than `spare` ms left go a level faster.
The 18 levels (period, spare, times) are `FSIM.LBB`'s (`data.md`), 31 ms first: at most 32 pictures a second. The flight
starts at level 5 and the speed 1 (`resume`). The speed: S toggles 0 and 1 (from any other speed back to 1), Ctrl+A
adds the speed itself, at most 4, below level 15 and below the speed `0x80`. Fast time (on in the clock view F11, toggled by F10
again with a modifier but the Shifts, off when the clock is left: `scene.md` "The map and the clock") advances its own
ms a picture, a second more while the picture's lateness leaves more than 100 ms of a second, a second
less when it is over by more than 100. The window left pauses the flight (no picture runs, the speed kept); back, the
speed returns and the first picture's lateness (up to a second) catches up. Setting the time (an empty world's jump)
drops the lateness and makes the next picture due a period on.

**The window's frames on the steps** (this program's, not the original's; `FrameClock::alignNextToStep`, called by
the window after `present`, `app.md` "A flight in the window"; never headless): the next picture's due moment is
moved so that its time is the first ms of the step nearest to where the period takes it, when that lies within half a
period (and after the time now); the move is added to that picture's advance, so the time and the wall clock go on
together. As many pictures as the original's pacing (each moved by less than half a period), the levels as they are,
but each step's state is there at its moment: the modern picture's smooth motion waits a step, not a step and the
frames' spacing (`render-modern.md` "Smooth motion"). Only at the normal speed, not in fast time, not paused. Our live
flights' split is forced, so the steps and the trace are the same (`verification.md` "The independence of the
simulation"); the clock's split is a headless flight's (`--clock-from`) and a network game's ("A flight in a window").

**The key queue** (`KeyQueue`, **read**): 64 slots, 63 keys; a key pushed into a full queue is dropped; a key 0 reads as
its end.

**Headless** (`app.md`): a picture after each step (its time the next step's first whole ms, so part 0), the split
forced (0 by default); or each step's frame at a recorded time (`--clock-from`: a mission's split the clock's, or with `--split` the one forced, a track's
pictures where its recording's came, "What the simulation reads from the picture"); or with pictures that move no step
put between (`--irregular-pictures`): the same trace.

The simulation also keeps what the radar screen shows of its contacts (`RadarScreenContacts`, `scene.md` "The radar
screen"): the radar's search step takes them again, as the original's does, and so does a picture that draws them whose
clock has run out. No step reads them, so the trace leaves them out.

## A flight's object detail

Which of the map's objects (houses, trees, bridges; 83,459 of them in SCE 1.5) a flight has is one number, 0 to 3
(`World::objectDetail`, `data.md` "The settings", `map.md` "The cells' objects"): the simulation's cells keep them by
it, so what can be hit, destroyed and flown into, and every picture draws them by it (the classic ones and the modern
one take it from the world), so nothing is drawn that the simulation has not and nothing stands unseen. Not so in
Symbian's player, whose modern picture draws by its own setting over a simulation with the game's (`player.md`), and
which takes `--object-detail` and does nothing with it.

- **The game's own** (`su27.ini`'s, `LoadOptions::objectDetail` = `data::kGameObjectDetail`): the original's setup.
  Every comparison with the original flies so: the reference flights, a flight without a window, one named on the
  command line, a menu's script. The original's recordings were made with their machine's.
- **A number** (`--object-detail 0..3`; a flight from the menu or the editor by a person: the setting `object-detail`,
  3 unless the player says otherwise, `app.md`): the player has every object the picture shows in the simulation too.
  Decided 2026-12-31 (`decisions.md`).
- **A recording** of a flight with a number keeps it in a record of its own (`mission.md`, `0x4F44`) and is played
  with it on any machine; one without the record (the original's, a flight with the game's own) is played with the
  playing machine's `su27.ini`, as the original plays it: there two machines may play it differently (the original's
  weakness, kept).
- A network game: each computer has its own; two with different ones disagree about what a released object hits on
  the ground, as two of the original do.

## What the simulation reads from the picture

**Read** 2026-12-19 (the original's per-picture code against what its steps and its key handler read). The simulation
reads no time itself; but the picture, once a picture, writes values the steps read, so a flight's state can depend on
the pictures' moments: there the frames (the advances) are the clock's input whole, and a replay keeps them (headless
a picture after each step: the original at the normal speed, where every step is followed by a picture).

| Value | The picture writes it | The simulation reads it | When it matters |
|---|---|---|---|
| the sun's direction and light | every 9th picture, from the time's step ("The time of day"), in the map and the clock views too (their fixed palette hides it; leaving the map ends a picture at once, `scene.md` "The map and the clock") | an infrared missile's step: the target lost to the sun, and a missile that turned to the sun flies at it | missiles (M6c); `GENERAL5` (`verification.md` "Recording a reference" 7) |
| the look angles | the cockpit view each picture (its pan, the padlock following its target; the padlock's hold counted in pictures: `scene.md` "The padlock" says what that changes); a flight nobody draws has the views too (`FlightViews`, `scene.md`) | the fire control (the missile's choice off the boresight, the helmet's lock cone) | the cockpit view, the padlock, the helmet; a track records them each step, so it replays them; where the view turns them in НАВ they are in the trace (**verified** 2026-12-22: `AIR6` from step 3,943) |
| the padlock's target | chosen from the drawn poses and the camera (the fire control's step and the padlock key call it) | the look angles above | the close-combat radar mode with the contact button, the padlock key |
| the ground point | the radar screen's drawing, from the player's pose at the picture: only at the pictures that draw the screen (the cockpit view, the cockpit shown, no padlock and the screen's box inside the frame at the pan's offset; `scene.md` "The radar screen") | the ground radar's lock (mode 5) and the line of sight (mode 6) | the ground master mode with the radar screen shown (**verified** 2026-12-23 by `SHIP1` whole) |
| the end code | cleared at every frame's end ("The flight's end") | the ejection's code 4 in the navigation mode | an ejection in a picture that runs no step is lost (a track's keys come inside a step: it replays with it) |
| the cockpit's shake | each picture takes one of its pictures left | the loads' and the Cobra's next shake, only while none is left (`flight-model.md` "The cockpit's shake") | nothing but the shake itself |
| removed objects kept by a view | a view's reference let go in the picture removes the object then | a ground unit's fire channels and its map cell | a destroyed ground unit watched in a view (M6a); its effect not followed yet |
| the map blocks' cache | the terrain's drawing loads blocks and evicts others (1,200 slots) | a block evicted loses its cells' changes (the hits, the craters, the units' entries); a block asked for is read again from the map whether the picture had it or not | long flights over much ground; this code keeps every sub-block it read for the flight: not followed yet |
| an AI aircraft's switches' parts | the drawing of each AI aircraft its camera draws as a model (in the drawn distance, in the view's pyramid, not a dot or a glyph) moves its parts on to the clock (here `Views::moveDrawnSwitches` at every picture that draws the world, `scene.md` "The model's state words") | a switch's move: with parts still moving more than `0x50` steps after they last moved, every part goes where its switch puts it and the switches above bit 6 are dropped (the wheel brakes `0x100`, the refuelling `0x200`); a drawing between finished them, and nothing is dropped | a formation's take-off: the wingman takes the leader's switches every 16 steps, its flaps still moving unless drawn (**verified** 2026-12-24: `AIRSHOW2` whole, `INCAP` and `INTERCEP` stay whole only with the drawing's choice, all AI aircraft moved on at every picture breaks them); the rear-view mirrors draw the world again through their cameras and move theirs on too (`scene.md` "The mirrors": `drawMirrors`, in `FlightViews` too); a full draw list is not looked at |
| a trail's oldest point | its drawing (near the eye) makes the point where it has faded the oldest ("Trails") | the step: the oldest dropped when the ring is full; the origin's move shifts the points up to it | only the points drawn; the newest point and the rest of the trail's state do not depend on it (**verified** 2026-12-21: two runs at 8 times differ in it at the steps the pictures fell on); the pictures here draw the trails without moving it (M6a step 9, "Trails") |

The drawing also writes state the steps never read (**read** 2026-12-21; **verified** 2026-12-21 that two runs at 8
times differ there and nowhere else, `trace.md` "The other objects' fields"): an AI aircraft's drawing moves its
switches' parts on (their travel, the clock they last moved at, the parts still moving; its modes' changes move them
too, and read only the switches set but for the reset in the table above: M6g step 3), and a ground unit's drawing
turns its antennae (its sensor's, its channels', its mounts': the steps only flip a launcher's missile bits and set the
gun's firing bit, which the drawing puts out). The trace leaves these out. This program's pictures move the switches'
parts on in the world for the AI aircraft the classic picture draws as models and turn the units' antennae in the world
as the original's drawing does, the gun's bit put out by the picture that shows it (`scene.md` "The model's state
words").

Nothing else of the picture is read by the steps: the drawing has its own random generator, the blink clocks, the
cockpit's needles and the sound are the picture's own, as is the outside view's camera with the mouse's look over it
(`scene.md` "The outside view by the mouse and touch"), but for the AI aircraft that camera draws, whose switches' parts
move on (the table above). The keyboard's and the joystick's controls are read in each
step ("The pilot's controls").

## The time of day

**Read**; **verified** 2026-12-20: 1,000,000 calls of the original's once-a-picture routine with random states
(`scene.md` "Tests"), and the reference frames' time of day at their own refresh steps.

`TimeOfDay` (the world's `timeOfDay`; the simulation reads its sun, the picture its light, flags and colours). At the
start: the sun's light `0x3333`, the ambient `0x2999`, the sun's direction `normalize(0, 1, -1)`, the camera's flags
`0x3E01`, the day's colours `FSIM.LBB`'s. **The cadence**: at each picture's end the countdown falls by 1; below 0 the
time of day is refreshed and the countdown set to 8: the first picture's end (the load's refresh before it) and then
every 9th picture. **A refresh** from the clock (steps; a time past a day folded to `(t - 1) mod day + 1`):

- The keys around the time (`models.md` "The time of day") read when the time is not within them; with `along =
  (time - before) >> 4` and `span = (after - before) >> 4`, each value is the key before's plus `difference × along /
  span` (a 32-bit product, divided signed): the sun's light and the ambient (16 bits), the sun's azimuth and elevation
  (the elevation at least `0x68`).
- The sun's height `(sin² of the elevation with bit 13 cleared) >> 13`, at most `0x4000`; the sun's direction
  `(cos e × cos a >> 14, sin e, cos e × sin a >> 14)`, normalised.
- The cockpit's light (unless held): `0x2000` at night, rising to `0x4000` from the first of `FSIM.LBB`'s four times
  (seconds of the day) to the second, full to the third, falling to the fourth (`((s - t3) << 13) / (t3 - t4) +
  0x4000`), its low 8 bits cleared; the cockpit's pictures are mapped again when it changes (`scene.md`).
- The flags' countdown falls by 1 and is set to -1 by every look at the windows, so the flags are looked at every
  refresh (meant for every 4th: the original's slip, kept): the camera's flags' time bits (`0x1FF`) as the windows
  give them (`models.md`), the slots of the dusk (`0x40`: `0x1E`) and twilight (`0x80`: `0x1F`) and of the night (0
  from 5:00 to 21:00, else 7); then the day's 228 colour bytes interpolated in bytes, and how many changed (the
  palette is set again then).

`paletteAt` gives the game's colours at a time of the day (the data viewer's cockpit pages at noon, `app.md`).

## The drawn poses

**Read**; **verified** 2026-12-20 by the reference frames (no prediction in `AIR1`'s, as recorded). After a frame's
steps every object with `0x4000` gets its drawn pose: the pose, moved ahead by the clock's prediction while the game
runs (the speed not 0): `velocity × ms × 16 / 1000` (the ms a 16-bit value, the product 32 bits, divided signed); the
player's aircraft by its aircraft velocity, its flight model's pose too. The prediction is the ms past the step's start
below `FM15`, else 0 (`FrameClock`); `drawnPrediction` off draws them where the steps left them (the references of
`AIR1` are recorded so). The picture draws the drawn poses, never the steps' (`scene.md`).

## The rates

`SimRates` (`src/sim/Rates.h`; decided 2026-12-19, `decisions.md`): the world's steps a second (16: the objects, the
AI, the older modes' move, the player's 1/16 s step, the clock) and the player's flight-model sub-steps in each (8:
`FM15`'s 128 Hz move); the time's units are their product. The defaults are the original's and every reference and
test runs on them. `--rates <player>+<world>` (`FlightSetup::rates`, `readRates`; `app.md` "The command line") gives
`128+128` (`{128, 1}`: a world step at each 128 Hz move) or `256+256` (`{256, 1}`): a deliberate deviation for
measurements (M5 step 8, Marek's candidates for the modern mode), off by default, recorded in the trace's head
(`rates`, `trace.md`); a real option is put off (Marek, 2026-12-26: `roadmap-plan.md` "Later", M6h). What follows the
rates already: the frame clock's time
into steps and sub-steps and the split, the snapshot's step length and through it the modern picture's smooth motion.
What does not, so another rate is not the original's flight (measured 2026-12-20 on `T_FREEF.MIS`: at `128+128` the
path flies as at the original's rates, the fuel, the engines, the keys' controls, the autopilot and the time of day go
eight times as fast; at `256+256` the aircraft also flies twice as fast and runs dry in 200 s), and what a real option
would have to scale by the step's length (a step of its own, larger than a day: every item below, each with care for
the integers' precision when a step's share becomes 8 or 16 times smaller, and a gate of its own since no reference of
the original exists at those rates):

- **The flight model's 128 Hz move itself** (for 256 Hz): the position on by the path's step a move (`fmStep`, the
  1/16 s step's eighth in 1/32 unit), the speed by `accel >> 3` a move, the path turned by its rates a move: all an
  eighth of the 1/16 s step's, so at 256 moves a second each must halve.
- **The world's own step at 128 Hz or more**: the objects' and the AI's moves and decisions (M6), the older modes'
  once-a-step move, the tracks' step records (a track's records are 1/16 s steps: a track plays at 16 Hz whatever the
  rate), the frame pacing (at most 32 frames a second batch four or eight steps: a frame at each step's moment is
  needed for the smaller delay, `performance.md`).

- **Speeds per step**: an object's velocity (1/8 unit per 128 Hz step; the older modes add it once a step), an
  aircraft's velocity and speed (units per 1/16 s), the fine speed and the path's step (an eighth of it a sub-step: the
  fine forms' `<< 3`).
- **Timers in steps**: the events' delays (the flight groups' `0x1E0`, `0x1F0`, `0x200`, the failures, the runway busy
  `0x1E0`), the clock as the time of day (`0x151800` a day), the switches' travel (a unit a clock tick), the ground's
  look (2 or 16 steps), the regimes' counts, the cockpit's flags every 8th step, the tables by Mach, the fuel and the
  wind every 16th, a track's steps between its records.
- **Rates a step**: the engines' rpm (a 32nd or 16th of the gap) and temperature, the leading edge and the pitch moment
  (a 16th), the smoothed altitude, the autopilot's trims (`0x40`, `0x30`, release 3), the keyboard's controls (the
  pitch step and its growth, the roll and rudder `0x80`, the throttle `0x20`, the trims `0x10`), the gust by the
  clock.

## The flight's end

**Read.** The end code (`World::flightEnd`) is set during the frame: 2 crashed, 3 and 6 collided, 4 ejected, 7 quit
(Escape, Ctrl+Q; the window keeps Escape for its own menu, `menu.md` "The pause's menu"), 8 nothing of the mission left, 11 a track's end (5 asks the route back to waypoint 0 and is no
end). At the frame's end (`World::endFrame`) only 7 (the end dialog) and 11 end the flight; any other code is cleared
and the flight goes on, the view outside after a crash. A network game ends by 7 and by 10, the host's leaving
(`network.md`). Headless a mission flown runs to its `--steps` whatever happens in it; a track to its end or its own quit.

**The player's step and the code** (**read**; **verified** 2026-12-24 by `6DONE` and `SPEED`, M6g step 5): in НАВ the
player's update ends after the navigation's step when any code but 7 is set by then, the ejection's 4 from the key
handler at the step's start among them: the controls are not updated and the regime does not run in that step (at
rest the pressure per mass stays 0, its least not applied), the flight left (`leaveFlight`), and the step reports
the flight over, which the world takes by the code (4 keeps the player in it). The fire control's step (the other
master modes) does not look.

**After a crash** (2, 3, 6, 9) the player has left the world at that step's end: its state stays as its last step left
it (the failures, the lamps, the switches), the track's records, the controls and the keys are read on, the other
objects fly on, to the quit, the track's end or an empty world (8) (**verified** 2026-12-22: `SWEEP1`'s 427 steps after
its crash at 1,061).

## A track played

**Read**, and **verified** 2026-12-19 against `AIR1`'s and `SWEEP1`'s references (their counts of steps, their ends,
the controls at every step). The step records (`mission.md` "The step records") are read as the step starts, before
the events:

- The first record's step is counted from the clock when the mission is read (`TrackPlayer::begin`, after the head's
  clock is set); a record is due when the clock equals it. The clock's jump of an empty world (above) can pass records
  by: they are never read (the clock does not come back), and the track never ends. In the game's tracks this happens
  only where this code leaves the world empty: in none of the 124 tracks.
- Each due record in the file's order: its keys through the key handler, each as the key queue holds it; once a view
  key (F1..F10, the numpad but its - and +, numpad * and /, NumLock, numpad 0 let go) came from the key queue while the
  track plays (the window's, or a script's), the track's own view keys are dropped from then on (`isTrackViewKey`,
  **read**; **verified** 2026-12-20 by `AIR1`'s outside reference); a record that ends the track (`TrackRecord::ends`) ends it after its keys; of a record cut short
  only the keys in the file are handled (what the original does with the one it failed to read: `mission.md`);
  then the controls and the look angles it holds are kept; a network packet: given to the session of a network game's track (`network.md`; none in the
  game's tracks). After the last record (or one the file ends inside of) the track ends: the end code 11, and the step
  does not run (its events, objects and clock: none), so a track's last step is the one before its last record's
  (`SWEEP1`: 1,488 steps).
- Every step of the track, after its records: the six controls (the buttons pressed since the last step, the buttons
  held, pitch, roll, rudder, throttle) are the records' last values (0 before), whatever the keys set; the look angles
  too. The pilot's controls are not read (the trims, the keyboard's pitch step stay as they are: the step 4 the
  program starts with, **verified**).
- Its pictures' moments: headless a picture after each step, as the original draws at the normal speed when every
  step's frame comes in time; a recording at 8 times draws one every two steps or so, and what the picture writes for
  the steps (the sun, the ground radar's point, the padlock's camera and the drawn poses) then comes at other steps.
  `--clock-from` with the recording gives each step's frame its time (M6g step 7, **verified** 2026-12-24: `SOS`, the
  ground point's ten and the four missiles that took the sun whole with it, `verification.md` "M6g's survey"). At the
  normal speed the original draws about four pictures a step, most of them running no step; a recording since
  2026-12-24 holds each step's count of pictures (`trace.md` `pictures`), and `--clock-from` puts those between too.
- A track's keys can end the flight first: `AIR1`'s Escape in step 1,499 sets 7, the step runs whole, and the flight
  ends at the frame's end (the reference's 1,500 steps, **verified**).

## The keys

`handleKey` (**read**; each case's effect in `tests/unit/sim/KeysTests.cpp`). A key is the key queue's code
(`trace.md` "CTRL"; `+ 0x80` let go). "May command": the player's aircraft placed, not ejected, its health above 0.

1. **The view modifiers** (Ctrl, Alt and the right Ctrl; the two Shifts; the keys `0x6A` and `0x75`): their bits set and
   cleared, nothing else. Letting go of Ctrl, Alt or the extra pair with no modifier left drops the trim keys held. The
   right Shift let go swallows the next key let go.
2. **With Ctrl or Alt**: Q ends the flight (7, the modifiers cleared); T and C clear the trims (C also centres the
   joystick: `PlayerInput::centreJoystick`); M shows or hides the radio's messages (cockpit `0x800`); the trim keys `;` `.`
   `,` `/` Z X held and let go; F (flaps up) and B (air brake in) only while that switch is on; E ejects; V the
   aircraft's command; W, while the player may command, the stores reloaded on the ground at rest after a jettison or
   jettisoned in the air (`weapons.md` "Stations and their release"); I, while the player may command, the radar's cursor
   in the middle (`avionics.md` "Where it runs"). A (the time accelerated), S (the sound key: a request to the sound,
   "The sound's requests"), J (the controls' indicator): not the simulation's. Any other key goes on to 4.
3. **Without them, while the player may command**: Escape ends the flight (7); 1..6 the master modes (and the button
   `0x40`); 0, Backspace, Caps Lock the button "next" (2) while held; Tab the lock (`0x10`), `` ` `` the contact
   (`0x20`), Space the trigger (1), `,` `/` `;` `.` the cursor's buttons (`0x1000` .. `0x8000`; let go not while a
   Shift is held), `'` all four cursor buttons off; - and = the radar's zoom (in the ground mode while the radar
   searches, the ground radar's step, held to 0..2; at step 2 the cursor's x 0); the arrows, numpad + and -, Z and X
   held (the keyboard's controls); Page Up and Page Down the throttle to its next detent (`0x333`, `0xDE8`, `0xEA6`,
   `0x1000`; down to 0); F (with a Shift only while the flaps are up), B (with a Shift only while the air brake is in)
   and Q W E I O P [ ] A G H K L C Home End Insert Delete, W and L let go: the aircraft's commands ([ and ] in the air
   the flight's attack orders, `ai.md` "The player's orders, the radio and the tail gunner"). M clears the warnings
   (`flight-model.md` "The warnings").
4. **Always**: T the player's two smoke trails on or off ("Trails"), S the pause (the clock's speed: 0,
   or 1 from any other; "The time loop"), the views (F1..F8, F10, F11 only while the mission allows the view keys;
   the numpad, numpad * and /, NumLock, F9, numpad 0 pressed and let go: handed to the views, `ViewKeys`, `scene.md`
   "The views"). Ctrl+A (2.) accelerates
   the clock; both change only the advances, never a step.

The master mode and the radar's zoom are kept in `KeyState`; the ground radar's step and the cursor are the fire
control's (`FireControl::limitGroundStep` after each of the cockpit's keys). The radar screen's drawing clamps the zoom
in `KeyState` at every picture that draws the screen, as the original clamps its own global (`scene.md` "The radar
screen").

## The pilot's controls

`PlayerInput` (**read**; **verified** 2026-12-19: every step of the four references' `player.input.*`): the six
controls a track records, the three trims, the keys held, the keyboard's pitch step and its growth, the look angles.

**Where they are read** (**read**): in each step, at its start (step 1 of "The step"), from the keys held; the key
handler sets and clears those at the frame loop's top, so in a live flight a key changes them between pictures and every
step of a picture reads the same. A stick key pressed and let go within one picture's keys moves nothing. The
joystick is read in each step too, at the moment the step runs ("The joystick"); its buttons pressed and let go
between two steps are lost (copied once a step). Nothing of the controls is read per picture.
The placing of the player's aircraft clears the six, the trims and the keys held (not the pitch step); in the air the
throttle starts at `0xDE8`. Each step of a flight not played from a track (`updateTrims`):

- The trim keys held move their trims by `0x10`, each held to ±`0x800`.
- The controls by their reader, the joystick's ("The joystick") or the keyboard's. The keyboard's: while Up or Down is held the pitch trim is 0 and
  the pitch moves by the step (Up +, Down -, held to ±`0x1000`), then the growth + 1 is added to the step (at most
  `0xFA`); else the step is 8 and the growth 0. Left and Right move the roll by `0x80` around its trim, held to
  ±`0x1000`; let go, it goes back by `0x1000` towards the trim at once (onto it when nearer). Z and X move the rudder the
  same way. Numpad + and - move the throttle by `0x20` within 0..`0x1000`.
- The buttons that changed since the last copy are copied into the buttons pressed since the last step (a reader
  clears a bit it handled).

**The cursor buttons** pressed (the keys `,` `/` `;` `.`, or a track's buttons pressed since the last step) turn the
current view in the player's step, before its update, while its health is above 0: left, right, up, down as numpad 4,
6, 8, 2 to the current view's command (`ViewKeys::viewCommand`), then cleared from the buttons pressed (**read**;
**verified** 2026-12-20: `AIR1`'s look down at the panel and back). **The joystick's buttons** for the gun mode
(`0x100`) and the air brake (`0x200`) are taken after them the same way: the commands of the keys C and B, then cleared
(a track records them; **verified** 2026-12-22: `AEROS_D`'s step 4,933); the joystick sets them by its calibration's
table ("The joystick").

What the flight model makes of them (the autopilot's trims added, clamped; the pitch held to `0x800`):
`flight-model.md` "The controls and the autopilot".

### The joystick

**Read** 2026-12-23 (the original's two controls' readers, its joystick's start and reading, its settings' reading);
the arithmetic **verified** the same day against the original's own routines (x86, "Tests"). Built: `Joystick.h`,
`PlayerInput::selectReader`, `readJoystick`, `centreJoystick`; the device: `platform.md` "The joystick".

- **The reader's choice**, when the player's aircraft is placed (after the controls are cleared; the original also
  at the flight's load, with the same result): the joystick's when the game's `su27.ini` says to fly with the joystick
  (`data.md` "The settings"), its calibration `joywin.ini` reads whole (86 bytes, `data.md` "The joystick's
  calibration") and a joystick answers; else the keyboard's. Chosen, the calibration is kept with each axis's lowest
  and highest made distances below and above its centre (16 bits), and the joystick is centred.
- **Centred** (at the choice, and by Ctrl+C with the joystick's reader): the stick's two centres and the rudder's
  become the readings of now (the distances to the ends stay the calibration's); then the trims 0 (with either reader).
- **A joystick answers** in the original when its first reading (or a second after a failed one) succeeds: its
  stick's two axes, then a throttle (the device's Z axis) and a rudder (its R axis) when their first readings are not
  0. An axis it has not reads 0 from then on; of the buttons only the first four count. The original reads raw device
  units (its 14-bit stick 0..16383, its twist and slider 0..255), never the hat, never more buttons.
- **Each step** (`updateTrims`, after the trim keys) the joystick's reader: the buttons' four bits pick an entry of
  the calibration's table of 16 combinations, a word of control buttons; when it differs from the last one read, the
  bits it lets go are cleared from the buttons held and its own set (a key's bits the joystick never had stay); the
  roll is the roll trim minus the x axis's deflection, the pitch the pitch trim minus the y axis's (the stick pulled
  back reads high: the nose up); the rudder the rudder trim minus the rudder axis's deflection when the calibration
  reads the rudder, else the rudder keys move it; the throttle the calibration's table of pairs at the throttle's
  reading (the original's table lookup, `core.md`) when the calibration reads the throttle, else the throttle keys.
  The keyboard's pitch and roll keys and its pitch step do nothing then.
- **An axis's deflection**: the reading's distance from the centre (16 bits); past the dead zone above it, the
  distance less the dead zone, shifted up by 12 and divided by the distance above in 32 bits, doubled in 16 bits,
  squared and shifted down by 14: 0..`0x1000`, the whole past the end; the same below with its sign; 0 within the
  dead zone. **This program's own option** (`JoystickReading::linear`, `controls.md` "The square"): of an axis whose bit
  is set the distance shifted and divided is the deflection itself, not doubled and squared. No bit is ever set unless
  the player chose it.
- **The original's slips, kept**: the reader first adds the pitch trim to the pitch, which the stick then overwrites
  (nothing comes of it); a device without a throttle whose calibration reads the throttle reads 0 there, so the
  throttle is the table's first value; without a rudder the rudder is centred at 0. Its failed reading gives the
  stack's bytes (this program has none: a reading is always the platform's).
- **Where this program differs**, outside the simulation's arithmetic: whether the device has a throttle and a rudder
  is its axes' count (`platform.md` "The joystick"), not their first readings (with which a throttle full forward at
  the start, the lowest reading, would read as none); a deflection whose division faults (a calibration no editor
  writes: an end at 0 or below with a distance the 16 bits made negative) is 0 here; a count of the throttle's pairs
  past six or below one is held to them (the original reads past its table); an axis may be turned round on the
  device (`joystick-invert`, `JoystickAxisMap`'s `invert*`: `0x3FFF` less the reading), before it is the original's.
- **What a step sees**: the readings the flight's run gives it (`World::input.joystick`): a script's (`--joystick`, a
  trace's `joy.*` controls) from the start of their step on, or the window's device, read before each frame and seen
  by the steps from the second on (the first sees the readings the load centred the joystick at). A window's flight
  keeps each change at the step it is read before as the trace's controls, the device and the calibration in its head
  (`trace.md` "CTRL", "HEAD"), so it replays headless (`--controls-from`). A Ctrl+C read in a frame that runs no step
  centres at that frame's readings in the window, at the next step's in its replay (a step keeps its last frame's
  readings); nothing else differs.
- **The flight's joystick** (`JoystickSetup`, decided by the run before the load): a trace's own (`--controls-from`),
  else a script's (a joystick that answers with the axes it names, whatever `su27.ini` says), else the window's device
  as the setting `joystick` says (`app.md` "The settings"): `off`, `game` (`su27.ini`'s option, the original's), `on`.
  The calibration: the program's (`--joystick-calibration`, else in the window the user's folder's `joywin.ini`), else
  this program's own for the device (`joystickCalibrationFor`: `data::defaultJoystickCalibration`, every axis over the
  whole range of this program's readings, no dead zone, the throttle full at the lowest reading, the four buttons the
  trigger, "next", the gun mode and the air brake: the table the original's editor wrote in the one file read, a
  button a bit; without the bit of a rudder or a throttle the device lacks, so that their keys move them and the
  original's slip above stays a player's own file's). A file of another size: no joystick, as the
  original. A flight without a joystick has neither the head's properties nor `joy.*` controls: every trace before
  stays as it is.

## The aircraft's commands

`PlayerAircraft::command` (**read**): nothing once ejected.

| Key | Effect |
|---|---|
| W, let go | the wheel brakes (switch `0x100`) and their friction `0x800` while held |
| L, let go | refuelling on the ground at rest, dumping fuel in the air (switch `0x200`) while held |
| P | the drag chute (switch 8) once, on the ground faster than `0x32`; its sound queued first |
| F, B | the flaps (2), the air brake (4) moved the other way, not with the hydraulics failed; its sound queued first |
| A, H | the autopilot's bank and pitch hold (lamp `0x80`), its altitude hold (lamp `0x100`): engaged (active 1) and the lamp lit, or released (active 2) and the lamp out; neither while the other's lamp is lit |
| G, in the air only | the gear up (not with the hydraulics failed); down only below the pressure `0x708`, then cockpit `0x1000` and the master mode back to the navigation: its landing mode, the director's pitch 0, its next mode, the fire control's stations unselected and its radar's flag off (`avionics.md`); either way its sound queued after the move |
| K | the Cobra, in flight within its limits (`flight-model.md` "The regimes") |
| E, I, O, C, V | the jammer, the radar's and the EOS's search (none of the three with its failure), the gun mode, the ripple (`avionics.md`) |
| Home, End, Insert, Delete, in the air | the player's flight told (**read**): Home its followers to rejoin (9), End the whole flight to break off and go free (`0x10`), Insert its followers to close or open the formation (`0xB`), Delete the whole flight back to the route (`0xA`) ("AI aircraft", "The flight's messages") |
| Q, in the air | the decoys: a pair every `0x20` steps while any are left and the dispenser works, sound 12 after (`weapons.md` "Decoys") |
| [, ], in the air | the flight's attack orders (`ai.md` "The player's orders, the radio and the tail gunner") |

The ejection (Ctrl+E): cockpit `0x8000` on and `0x800` off, the controls cleared but the throttle, the seat made
(`weapons.md` "The ejection seat"), its wingman told to lead, the end code 4, the ejections counted.

**The switches' moves**: a part's switch set, cleared or turned the other way first moves the moving parts by the
clock's ticks since they last moved (none moving: the clock only taken; the clock gone back, or more than `0x50`
ticks: every part at once where its switch puts it, and the switches above bit 6 dropped), then marks the parts of the
switch moving and `0x8000` (a change). A moving part goes a unit a tick towards its whole travel (on) or 0 (off) and
stops there. The switches above bit 6 have no travel. Each step the flight model moves them on and takes their
effects (`flight-model.md` "The switches").

## The sound's requests

**Read**. The original's steps ask the sound for two things, at the moment they happen: a sound queued by its number
(the gear's 5 after its move, the flaps' 6, the air brake's 7 and the drag chute's 8 before theirs, "The aircraft's
commands"; the touchdown's 9 when the wheels' regime starts from flight; the decoys' 12 after their drop; the gun's 10, a launch's 11, the hits' and the crash's 14, 15 and 16
with a shift, quieter by the distance), and the sound key (Ctrl+S). The sound's own rules
(whether it is on, the queue's limits) decide what comes of them (`audio.md`). Here the steps only write them, in their
order, into `World::sounds` (`SoundRequests`: the latest 64 kept and the count of all written); the sound reads those it
has not read after each frame. Nothing of the steps reads them, so no trace depends on them.

## A mission loaded

`World::load` does what the original's mission read does (**read**):

- **The version**: a track keeps its file's; a mission flown is read as `FM15` and its stamp is the system's time (here
  `LoadOptions::seed`). A track below `FM15` uses the sixth airfield of the older files and predicts the pictures; an
  `FM10` track uses `MAP0.LBB` as its map (without it the original's fatal error 3); a mission flown, whatever its
  version, uses `MAP.LBB` (`map.md`).
- **The head**: the clock (above), the simulation's generator seeded with the stamp, the options (a lenient
  touchdown, no view keys, flying on), the player's side, the "bare kind" flag (the head's byte `+0xB` is 1), the
  player's 15 systems' strengths (13 of 10, 2 of 30) and health `0x50`, each shifted left by the damage level (at most
  3).
- **The records**, in the file's order:

  | Record | What the load does |
  |---|---|
  | 1, a flight group | read and scheduled ("Flight groups") |
  | 2, a unit | a ground object or unit, a wreck or nothing ("Ground objects and units") |
  | 8, a failure | a failure event: its time, or with time 0 a random time up to the record's, in 256 steps (a draw of `(upTo >> 8) + 1`, `<< 8`); when its delay is spent (in runs of `0x4000` steps) the systems' bits fail; what fails now for the first time goes off at once (`flight-model.md` "The systems that fail") |
  | 10, the weather | the atmosphere and its copy; the cloud layer made once when the record has clouds (1): its height held to 64,000..`0x1F400` and written back, the clouds' generator seeded with the stamp and stepped 21 times for the 7 clouds' kinds and places |
  | `0xC`, `0x15`, `0x16` | a target mark's event, a map hit applied, a crater placed ("The mission's targets, hits and craters") |
  | `0x1E` | the callsign: counted (the network game's) |
  | `0x4352` | this program's own, in a track played: the flight's corrections; one this program does not have fails the load (`corrections.md`, `mission.md`) |

  The ground objects, their units' parts and the map's cells live in the caller's `GroundStore`
  (`LoadOptions::groundStore`, about 4.5 MB in 32 bits, apart from the world's 0.2 MB; without one a file with ground
  objects, target marks, map hits or craters does not load). The map's cells start empty and each sub-block is read
  when first asked for (`LoadOptions::mapFiles`: the map in the map's slot, `usesDemoMap`); the ground
  (`LoadOptions::ground`) gives a crater its height. `LoadResult` counts the
  unit records read and the ground objects they made, the target marks, map hits, craters and other records.

## Flight groups

**Read**; the player's group **verified** 2026-12-19 on the four reference flights.

- **Read**: the aircraft to make are the record's count, at most 2 for task 4 (**guess**: GAI). By chance (`0x40`):
  one in eight never comes (a draw of 8 is 0), the start is later by a draw up to `0xF00`, each pilot's skill is drawn
  up to its own. The skills are held to the head's limits (below the least: the least; at or above the most: the most),
  then the first pilot byte gets its own value back (4: the player). A task-4 group of one point gets its own route up
  to 64,000 and back to land (3 points in `FM10`, 4 in later files); any other counts its aircraft to come. The player's
  group (type 0 or above 13, its first pilot 4, the player not placed yet) sets the player's side; when its start is
  below 1 it makes its aircraft at once. After the record's checks its side's contacts are made ("The sides'
  contacts"). Scheduled at its start (files up to `FM12`: 0 becomes 1). The first waypoint
  from `FM15` on is the file's, below 1.
- **The spawn** (its event): nothing left, or fewer than 2 points without task 4: done. A type above 13 is a Su-27 with
  kind type + `0x141`. Fighters (type flag `0x100`) come together, others one a run. In the air: the first point
  becomes "wingmen on" (9), the heading from the first point towards the waypoint (`normalizeTo`, then the arctangent),
  each next aircraft a quarter behind and an eighth beside. A take-off (point kind 1): at most 2 together, placed on
  the runway of the nearest airfield (below), or again in `0x1F0` steps when it is busy; a task-4 group first needs an
  enemy aircraft near its point (else again in `0x200`): the nearest by its reported place among its side's contacts
  below 3,840,000, else the first in the object list below 576,000 (**verified** 2026-12-22 by `SHIP1`'s and
  `SWEEP1`'s ground-alert groups). Each aircraft takes the group's running number (4 bits); the player's aircraft is
  placed (below), an AI aircraft made ("AI aircraft"), and added to the list. Again in `0x1E0` steps while aircraft
  are left.
- **The flight** (**read**; **verified** 2026-12-21 on `SHOW_96`'s pair and solo, `AIR6`, `AIR6_ROUTE`): the
  aircraft made in one run follow each other, the first after the group's last leader of an earlier run (one still
  alive, health 1 or more, that can lead); each after the first gets the one before as its leader, the first its join
  id; a wingman of a leader of the bare kind `0xFF` takes the kind `0x14A`; an AI pilot's skill shift is 3 less its
  pilot byte's low two bits. After the run the top leader's tail is the last made, it can lead, and the group's leader
  is the last made. The player's own place in the flight is as an AI's (its leader given to its init).

## The airfields

Six slots from `FSIM.LBB` (`data.md`), the sixth replaced for the files below `FM15` (**read**). A mission flown live
(`FM15`) keeps all six of `FSIM.LBB`: `T_FTOFF`'s player is placed on its runway's touchdown, its heading the runway's
reversed, the gear down, at rest (**verified** 2026-12-19, `T_FTOFF_CLIMB` from step 0). The nearest to a
point: the slots in order, the original's rough distance (`approxLength3`); one nearer than 48,000 is taken at once,
else the strictly nearest. The touchdown is the reference point less the length along the runway's heading (64-bit
products). A group is placed when the runway's time has come (`clock - busyUntil` not negative) and no moving object
is within 32,000 of the touchdown below the height `0x3C0`: the runway is then busy for `0x1E0` steps, the group's
heading is the runway's reversed, the first aircraft at the touchdown moved back for each one after it.

**A runway's approach** (**read**; **verified** 2026-12-22 by the AI's landings of `AEROS_D`, `KVOTCHUR` and `AIR6`):
from the airfield's reference point back along its heading (cosine on x, sine on z, 64-bit products): the entry 640,000
out, the threshold at the length less `0x2580`, the touchdown at the length; along `(cos, 0, sin)`, across `(-sin, 0,
cos)`. A landing claims the runway as the placing does, held for 800 steps. "On a runway" (a wingman glued that touches
the ground) is the nearest airfield within 48,000.

## The player's aircraft

Placed by its group's spawn as the original's player and aircraft init do (**read**; **verified** 2026-12-19: `AIR1`'s
player at (352433, 161, -1095779), kind `0x44`, flags `0x1F41F`, health 640, gear down; the three flights' every
field from step 0 on):

- Made once with the world as an aircraft of type 0 (its kind the Su-27's, `0x44`). Until a group places it, it
  holds what the original's static aircraft holds before any flight (**verified** 2026-12-24 by the 16 survey tracks
  that place no player, `verification.md` "M6g's survey"): no engine's step chosen (`EngineState::None`, the trace's
  255), both engines spinning (1, `FSIM.LBB`'s data), the fine path's three axes `(0, 0x20000, 0)` (its constructor),
  32 decoys (`FSIM.LBB`'s data), the landing's phase 0; everything else 0.
- No failures, no cockpit flags but the radio's messages shown (`0x800`), the leading edge in; the aerodynamic
  constants from `FSIM.LBB`; its flags the kind's (bits 11..15 left out) with `0x17000`, `0x20000` above `FM12`; number, waypoint
  count and side from the group; its speed the first point's; the pose the identity turned to the heading at the
  place, the velocity along its nose.
- Below the height `0x140` it stands on the ground: the gear down (the switches reset with the gear's whole travel
  and the clock), waypoint 0, its height the type's. Else the switches up and the waypoint given (0: 1; 0 when it has a
  leader).
- The decoys filled (`0x20`, `weapons.md` "Decoys"). The pilot's controls cleared ("The pilot's controls"); in the air
  the throttle at `0xDE8`. The autopilot: nothing
  running, the gains 3 (bank) and 6 (pitch), engage, release and the altitude hold allowed (`0x23`).
- The stations loaded from the group's extra values (a weapon type above `0x45`: the original's fatal error 6): a
  station of count 0 keeps nothing of a missile and of categories 8 and `0x10`, of a bomb whose shot is its pylon's, of
  a gun or rockets whose shot is the pylon's or whose pylon is `0xCE`.
- The flight path (its pose) is the pose; its axes transposed, and the fine forms; the speed `<< 14`. Regime 0 with the
  gear down, else 1. The atmosphere at its altitude; the engines spinning, their thrust row's first values, the fuel
  from the group's pilot bytes 4..7 (kg `<< 10`), both running; in the air at military power (rpm `0x1000`, the
  throttle `0xDE8`) and alpha `0x2EA7C` over the scaled pressure.
- The drawn pose from the path (sideslip, then the angle of attack: below `0xE3` the nose pushed along the up axis by
  `(alpha << 14) / 0xA2F` and the axes made orthonormal, else turned); on the ground the path's height is the gear's
  contact height (162) and the pose's position the path's less the contact point turned, at the pose's height (32).
- The older step's position the path's `<< 2`, live flight's that `<< 3`; the mass from the fuel, the empty mass and
  the stores' masses, the stores' drag of the record's stations; the autopilot reset; the navigation started (`avionics.md` "The
  navigation": НАВ, the home airfield nearest to the route's last point and its approach); on the ground the airfield it stands
  at; the switches' effects; with the head's "bare kind" flag and no stores' drag the kind becomes `0xFF`.

## Ground objects and units

**Read** 2026-12-21; **verified** 2026-12-21 at step 0 of `SHIP1`, `GATTACK4` and `SWEEP1` against their references
(the object list, ids, kinds, flags, health, sides, places and the `unit.*` fields; `SHOW_96` too), `GATTACK4` to its
step 242 with their searches (2026-12-22), and the query against the original's own routines ("Tests"). The
original's ground objects, ground units and ships never move: they are made at
the load and changed only by a hit (`weapons.md` "Hits"). A unit record (`mission.md` "The records", type 2) is
handled as the load reads it, in the file's order (`readUnitRecord`):

- **Destroyed before the mission** (`0x80`): its record kept by the original for a flight saved as a mission (not built
  here, not kept), and a ground object of the record's kind placed and put into its map cell with health 0, out
  of the world (`0x8000` cleared, no id). The object
  is only its entry's; this code keeps the entry alone (nothing reads the object but a query, which lets it go).
- **Type `0xFF`**: a ground object of the record's kind placed (below): added to the world, so it takes the next id,
  and into its map cell. It takes no step: it goes to the still objects, not into the trace (`verification.md`
  "Recording a reference" 3), and only the later objects' ids show it (`SWEEP1`'s eight take the ids 2..9: its radar
  is 10 and its enemy aircraft 11, as the reference has them).
- **Type `0x1E` or more**: nothing.
- **Any other type**: by chance (`0x40`) one in eight is not there (a draw of 8 gives 0 as 16 bits), else its skill is
  a draw of its skill + 1 (a byte); the skill held to the head's limits (below the lowest: the lowest; at or above the
  highest: the highest); its side's contacts made ("The sides' contacts", M6a step 4); then by the type's class
  (`data.md` "The ground unit types", read by `data`'s `readGroundUnitTables`): with bit `0x10` first a SAM site, then
  by the low 4 bits one unit (0: nothing more). Its kind is the type's.

  | Class | Its parts | Its step |
  |---|---|---|
  | SAM site (`0x10`) | its skill; no kind, health 0, its flags exactly `0x2000` (not on the ground: no cell) | below |
  | 1 combat unit (the guns, the SAM vehicles, every ship) | a sensor, every mount, every fire channel, the launch delay 0; its skill 0 | with health: its sensor's search (a draw of its skill + 1 for each contact, on 0 offered to a channel), each channel's track, the launch delay counted down to -1, its targets and mounts (`ai.md` "A combat unit") |
  | 2 launcher | the first mount | none (its SAM site's) |
  | 3 launcher with a radar | the first fire channel and the first mount | none |
  | 4 search radar | a sensor | none (its SAM site searches with it) |
  | 5 track radar | the first fire channel | none |
  | 6 search-and-track radar | the first fire channel and a sensor | none |
  | 7 early-warning radar | a sensor | its sensor's search (whatever its health; its contacts unused) |

  Each part is made before the unit is placed; the unit takes the step (`0x2000`) and is added (its id).
- **Placed** (any ground object): the identity axes turned to the record's heading, its position the record's, its
  flags the kind's low 11 bits, then the kind's flags without bits 12..14 with `0x800` and `0x8000`, the kind's health
  (zero-extended), the record's side; its fine pose from it.
- **Its parts**: a sensor (its type's radar type) waits `draw(0x50)` (16 bits) + its radar type's search period
  before its first search; in `FM10` files 0, no draw. A fire channel tracks at once (countdown 0) and holds its radar
  type's number of targets. A mount holds its mount type's rounds, its countdown `0x18`, no target. Each has a turning
  antenna (state words `0x1FE`, heading and pitch 0, the clock it was made at) for the picture (M6a step 9).
- **The map cell** (`updateCell`): the cell its position falls in (`>> 17` each way); its entry's place the position
  less the cell's centre `>> 3` (the height `>> 3`); a new entry (the sub-block held) when it has none, or one in
  another cell (that one freed), else the same entry moved; the entry's heading the object's (16 bits), its kind and
  health the object's, its height the kind's, and the object's height that `<< 3` (not the ground's); the object's
  flags' bits 11..15 kept, the others the kind's (bits 16 and above cleared). Only the add calls it at the load.
- **The cells** (`MapCells`): each 4 km cell's list of entries (the map's own objects, `map.md` "The cells' objects",
  those its kind's model and the object detail keep, `data.md`; the ground objects added; the craters), its
  sub-block read from the map when first asked for, the original's whether its cache held it or not (a sub-block the
  map has not is none, unless an add holds it: an empty one then). A list adds into the first free entry from the
  last one added on, round; full, it grows by 8 entries. This code keeps every sub-block it read for the flight (the
  original's cache of 1,200 evicts: "What the simulation reads from the picture"), at most 1,024 sub-blocks and
  131,072 entries (the map: 525 and 83,459, which a flight low over it reads all of: "The collision check"; a game's
  file at its load and first 32 steps at most 96 and 9,452); more is logged and ends the run. The units' lists (`GroundStore`): at most 2,048 ground objects, 1,024 fire channels and
  2,048 weapon mounts (the game's files: 843, 216, 366); more fails the load. The passing ground objects: `weapons.md`
  "The collision's box test". The claims on attack targets and their events (`TargetClaim`, at most 1,024 at once; more
  stay claimed, counted and logged at the flight's end): `ai.md` "A ground target's claim".
- **The query** (`GroundQuery`): the cells of the square of the radius around a point, x outer, z inner, each list in
  its order; an entry of a kind with every flag asked (the flags sign-extended against the kind's), whose distance
  (`ApproxLength3` of the z and x differences and the point's height, not the difference (`corrections.md`), each `>> 3`) is below the radius `>> 3`; the
  distance `<< 3`. A cell's object (the map's own) found becomes a ground object of its entry for the while: in the
  world, never added, let go by its finder, its health left in the entry. **The nearest** (`findNearestGround`, the
  point's height 0): an entry strictly nearer than the last, with `0x800` among the flags one no attacker has claimed,
  with no kind flag of those left out.
- **A SAM site**, at its first step, links: the nearest ground object with the target flag (`0x8`) within `0xC80`, if
  it is a search or search-and-track radar of its side and system (the type's), is its search radar (a
  search-and-track one also its first radar); then every launcher, track radar and launcher with a radar of its side
  and system with the target flag within 160,000 (the query's order): its launchers (at most 11) and radars (at most
  5). Each step: the launch delay counted down to -1; with launchers its search radar's search (without one, every 128 steps
  (the clock's low 7 bits 0), its side's contacts: the enemy aircraft whose reported place is within its sensor type's
  track range `>> 1` and beyond its track minimum); for each contact a draw of its skill + 1, on 0 it is offered to the radars; each radar's first channel's track; its targets and launchers (`ai.md` "A SAM site"). When the clock's low
  byte is 0: a search radar not in the world is let go; launchers all gone: none; radars all gone (or none linked): it
  lets everything go and is finished (out of the world).
- **A sensor's search**: its countdown counted down; when it was not above 0 it searches ("A sensor's search") and
  waits its period again. **A channel's track**: its countdown counted down; at 0 or
  less it tracks its targets (`ai.md` "The targets of a fire channel") and waits `0x20` again.
- **The picture**: a unit's state words (its sensor's antenna, its channels and mounts turned to their aims and left
  so) for its model (`scene.md` "The model's state words"), its cell's objects taken from the flight's cells (not the map's
  file: a mission's units are only there); a ship's places for the outside view's numpad (`scene.md` "The
  views").

## The sides' contacts

**Verified** 2026-12-22: `GATTACK4` to its step 242, `SHIP1` to 693 and `SWEEP1` to 69 with their AI aircraft left out
(`contacts.<side>.count`, `.hash` each step). A table per side (0..7, `SideContactsTables`), made with its event in
`0xA8` steps when the first unit or flight group of the side is read. 40 entries: an object's id (0: free), the clock
it was last seen at, its place, its marks (1 another side's aircraft near, 2 its own side's, 4 a fire control's, 8 its
heading known) and its heading (the arctangent of its velocity's -z and x, 14 bits). **Reported**: the object's entry
refreshed (seen, place, marks, heading), else the first free one taken and the count up; the object marked as known
by the side (`reportedTo`, a bit by side). **The event**: a table with the flag `0x80` (**read**; no file of the game
has one: that of a player who joined a network game) refreshes each entry from its object and drops those gone or no
longer known to the side; any other drops each entry not
seen within `0xA8` steps (the count down, the object's mark cleared) and runs again when the oldest left is due (at
most `0xA8` on). Reported to by an early-warning radar's search ("A sensor's search"; the AWACS's and the AI's radars,
M6b); read by a SAM site without a search radar ("Ground objects and units"), a task-4 group's spawn ("Flight
groups") and the AI's choice of targets (M6b).

## A sensor's search

**Verified** 2026-12-22 as "The sides' contacts"; the radar's reach also against the original's own routine ("Tests").
A unit's sensor counts down; when it was not above 0 it searches with its radar type (`data.md` "The ground unit
types") and waits its search period:

- **Who**: every object in the world (`0x1000`) of another side (any side when the radar type has the early-warning
  flag `0x400`) whose kind has the target and moving flags (`0x8`, `0x2`) and which the radar type sees (below: the
  search's numbers, the elevation checked).
- **The radar warning**: a radar type with flag `0x10` sends each enemy seen within its search range `>> 1` message 3
  (searched) with its flags' low 4 bits (the radar's kind), delivered at the step's end ("The radar warning").
- **A formation**: an object within `0x3200` of the last one taken whose direction is the same (`dot14` above `0x3FFC`)
  is passed over.
- **Early warning** (`0x400`): each reported to its side's table, marked 8, and when within 4,800,000 and an aircraft
  (`0x200`) also 2 for its own side, 1 for another. Its contacts are not kept. SCE 1.5's 76N6 has the S-300's search
  radar type, without the flag: it searches the other sides and reports to no table (`data.md` "The ground unit types").
- **Others**: a contact when the radar's reach at the track range (below) is beyond its distance; its rank the closing
  speed × the distance `>> 8` / 2048 + the distance `>> 8`; at most 20. The lowest rank below `0x7FFF` is swapped to
  the front.
- **What a radar type sees** (`radarSees`): the reach is the radar's reach (below) with flag `0x10`, or the target's
  ECM level × `0x5DC00` (`0x3E800` at level 0) for a sight (`0x20`); below a height of 32,000 at most (height +
  `0x9C4`) × `0x80`. Seen when the distance is within the reach and beyond the minimum, the speed between the slowest
  and the fastest (the search's or the track's numbers), the height not below the lowest (scaled by the distance
  `>> 8` / 256 when the distance is below `0x10000`), the ground leaves the line from the radar's place to the
  target's free (`map.md` "The line of sight"; free without a map), and, when asked, the elevation's sine not above
  the type's and the height not above its highest.
- **The radar's reach** (`radarReach`): the target's size by its kind's half length `>> 5` (10 up to 10, 20 below
  `0x19`, 25 below `0x23`, else 45); its aspect in 16 bits (the nose's dot product with the direction, negated: least
  nose-on, all broadside, the near side's a little more); its jamming the ECM level × 2 (not for a radar that ignores
  it); the level held at 45; the reach the range × the level / 45. An aircraft's ECM level is 2 with a jammer pod
  (weapon type `0x28`) on a station, given at its making (the player's; the E key's jammer, M6c).

## The radar warning

**Read** 2026-12-22 (the lamps are not in the trace; their tests "Tests"). The player's aircraft takes messages 1
(locked), 3 (searched) and 4 (emission) from a radar in the world: for 1 and 4 the radar kept (at most 10, for `0x60`
steps); unless the radar warning has failed (failure bit 2; its failure also puts the lamps out) the lamp of the
radar's direction (12 sectors of `0x492` from the heading, held to 2..11, the lamp one less) for `0x28` steps, lamp 0's time, and lamp 10 + the kind
(the message's argument) when that is 11..15; message 3 sets the caution warning (16 steps), the others lamp 0 and
the locked warning (48 steps, `flight-model.md` "The warnings"). With a kind given, a search (message 3) renews
lamp 0's time too, though it does not set the lamp's bit: the original's slip, so the lamp of a lock that is over stays
lit while a radar searches (`corrections.md`, `warning-lamp`). The player's step, after the
controls, puts out the lamps and forgets the radars whose time is up, every `0x30` steps or sooner.

## The mission's targets, hits and craters

**Read** 2026-12-21, tested on files written by the tests (no file of the game has a map hit, a crater or a unit
destroyed before the mission; 1,789 target marks).

- **A target mark** (record `0xC`) is an event 3 steps after the load: the nearest ground object within 96,000 of its
  point (the cells' objects included, "Ground objects and units") gets `0x40000`, and a side if it had none: the
  player's for the mode 1, else the other (2 when the player's side is 1, else 1). A cell's object found (no ground
  object of its own) keeps nothing of it ("Ground objects and units": the query). The marks are also kept for a
  flight saved as a mission (not built).
- **A map hit** (record `0x15`), applied as it is read: every cell's object of a known kind whose distance from the
  hit (across, not up) is below the sum of its kind's radius and the hit's radius, `× 0x20`, loses the hit's damage;
  at 0 or less it lets its object go and its kind becomes its destroyed kind (`data.md` "The object kinds"; 0: it
  goes, the list's count less one). A known kind: 1..`0x16A`; an entry with health below 0 is not hit. Every sub-block
  of the square of the hit's radius is read from the map as it is asked for.
- **A crater** (record `0x16`), placed as it is read: a cell's object of its kind (1..`0x16A`, else nothing) at its
  place and heading, its height its kind's above the ground's under it (`>> 3`), its sub-block held.
- A map hit and a crater read are also kept in the lists the flight's own hits go on with (`weapons.md` "Hits").

## AI aircraft

**Read** 2026-12-21; the made aircraft and the route **verified** 2026-12-21 (`AIR6_ROUTE` to its end, `AIR6` to step
1,546, `SHOW_96`'s solo to its end at step 61, "Tests"); the modes of M6a step 6 **verified** 2026-12-22 (`KVOTCHUR_TURNS`
whole: three wingmen joining and glued through the turns; `AEROS_D`'s wingman, `KVOTCHUR`'s and `AIR6`'s AI each to the
end of its flight, their landings with it, `SHOW_96`'s AI to its end, with the fields the AI does not own noised,
`verification.md` "M6a's references"); the routines **verified** against the original's own over random states
(`AiOriginalTests.cpp`). Their type's numbers are read by `data` with the aircraft types (`data.md` "The aircraft types'
AI numbers"). Built: made, the route, the take-off, the landing, the formation, the wingmen let go, the destroyed dive,
the flight's messages, their live flight's branches ("Live flight's branches"); their target and weapons, the air combat,
a missile evaded, the attack ordered (M6b steps 4 to 6), the attacks on the ground, anti-radar and the claims of their
targets (M6b step 7), the AWACS, a tail gunner and the radio's calls (M6b step 8): `ai.md`.

- **Made** by their flight group's spawn ("Flight groups") in the AI store's pool of 256 (`AiStore`, beside the world as
  the ground store: `LoadOptions::aiStore`; one past them, or any without a store, is counted in `aiAircraftNotMade`):
  the type's kind, its kind's flags (bits 11..15 left out) with the moving parts' and the aircraft's, its kind's health
  (16 bits); the collision check looking at nothing yet; the skill shift 2 (the spawn sets the pilot's); the task as `1
  << task`; the aircraft's init as the player's ("The player's aircraft": the side, the speed, the pose and velocity, on
  the ground below `0x140`, else the switches up and the waypoint given, the stations); Mach 0; the AI's flags 1; the
  first waypoint's mode (below); the type's fuel.
- **A new waypoint**: the mode's counters reset (turn step, phase, mode step, near point 1; the timers 0; the terrain's
  look in 16 steps; the type's speed change; the switches `0x77` cleared; the AI's flags `0x2FE` cleared), the targets
  dropped, one shot; its speed and height wanted, the height now the start height. A wingman's take-off (glued, phase
  3), landing (unless let go, flight flag `0x20`) and wingmen on become the formation (13 modes: 0 the route, 1 the
  take-off, 2 the landing, 3 air combat, 4 the formation, 5 an attack, 6 a missile attack, 7 rockets, 8 anti-radar, 9
  the AWACS, 10 destroyed, 11 the wingmen let go, 12 the missile defence). A turning point or a loop's ends: the route,
  air combat for the air-to-air tasks (`0x5E`), anti-radar for task 8, the AWACS for task 11. The take-off sets the gear
  down at once and the busy flag; the formation takes its leader's switches on the ground, the busy and formation flags,
  and joins (flight flags 1 and 2 on, `0x20` off).
- **The step** (the 1/16 s): every 16th step's start (`slowIn` 0) the speed's limits by the height: the least from the
  ground's (the smaller of the rotation's and the approach's speed) at height `0x100`, linear to `0x500`, then toward
  the type's least speed up to `0x4000`; the most from the 8 bands of the type's largest speeds (`>> 16` of the height;
  below the height 0 the band is negative and the original reads the words before the table, another type's speeds or
  zeros: a destroyed aircraft's dive into the sea, `DUR_ASHP`'s at 2,368, **verified** 2026-12-24 by it to its cut);
  the fuel less 1 (above 8), 4 more with the afterburner. Then the velocity along the nose at the speed, the steps it
  only flies on (none yet), and every 16th step the slow part: the reaction time `0x10 << skill shift`; short of fuel
  (below 10) the radio's call and to the route's last point; the air data at its height (`>> 5`, 20,000 at most): Mach, the indicated speed
  by the density's root; below the least indicated speed the speed set to it, above the most the wanted speed the most;
  the pitch limit the type's pitch rate by the air, times the speed over the corner speed (the corner `0xC << skill
  shift` faster) or the corner over the speed, at least `0x47`; the speed's change toward the wanted between the drag's
  (`-ias/40 - climb`) and the thrust's (`-ias/70 - climb + accel`) by the climb (the nose's height `>> 10`); the terrain
  ahead when it follows the terrain and its altitude is not locked: in 16 steps less each slow part, the ground's
  highest along the nose's next 32 units of it and four samples' climbs (`terrainAhead`, `map.md` "The ground's
  heights"), its wanted height and the steps to the climb, 0 turning it upright. Then the mode (with the terrain's climb
  asked: a climb to the wanted height instead), the angle of attack toward twice the pitch rate and the trim (-5..+4 a
  step), the wanted yaw and pitch rates held to `±0x1E` (the pitch's top the pitch limit). A mode's -1 ends its
  waypoint: the next (a loop's end with fuel back to its beginning; above `FM11` one flown off the route kept once),
  past the last the aircraft leaves its flight and is finished. A tail gunner's target and gun (`ai.md` "The player's
  orders, the radio and the tail gunner"); the decoys due, a missile aimed at it watched. The collision check when its
  countdown runs out ("The collision check"): a hit explodes with the crash's
  warhead where it is (`weapons.md` "An aircraft's crash"), leaves the flight and finishes it. The aircraft velocity along the nose.
- **The moves** (both **verified** against the original's): the older modes once a step after the objects, live flight
  (`FM15`) eight times a step: the position on by the velocity (live: the fine one, the pose's from it); the roll rate
  the wanted, the yaw and pitch rates halfway to the wanted (a half of 0 or -1 lands on it); the up axis rolled about
  axis 2, the nose turned by the yaw about axis 2 and the pitch about the new up; the axes made orthonormal (live: the
  fine axes, the pose's from them). The drawn pose the pose, on by the aircraft velocity while the flight runs.
- **The route** (modes 0 and 8): following the terrain; mode step 1 turns to the waypoint (`turnTo`; 1: step 2, the
  manoeuvre's time 16 steps and the start height the point's; 2: the waypoint done), step 2 flies to it (`flyTo`). A
  waypoint done that locks the altitude (kind `0xB`) sets the lock and the collision check's ground and cells' objects;
  one that unlocks it (`0xC`) clears them.
- **The building blocks**: `levelOff` (the nose's level direction, from the up axis when the nose is vertical above
  `FM11`; the wanted up straight up when the nose is near level; the pitch to the horizon; done, the axes set level and
  upright), `rollToWantedUp` (the roll to the wanted up about the nose, `±0x1000`, the roll rate 4 times it within the
  type's), `climbTo` (level, upright, pitch toward the height left until the vertical speed's pull-out reaches it, then
  back to level), `turnTo` (level, bank toward the point (above `FM11` none when lined up, a yaw when nearly, the lean
  halved when near, upright when the point is within 1.5 turns' radius), the level turn at that bank, roll out; 1 the
  point ahead, 2 not), `flyTo` (straight with a climb to its height while the steps to it run, aimed again at their end:
  the point behind turns; every 16th step the nose set on a point far ahead). Above `FM12` the axes are made orthonormal
  after a block sets them.
- **The take-off** (mode 1), its mode step: 1 the speed `0xF0` wanted at the type's take-off acceleration, the flaps and
  part 4 out, with the afterburner (type flag `0x20`) `0x28` faster and the burner lit; 2 rolling until the type's
  rotation speed (`0x1E` short of it the nose up by the type's rotation alpha), then the type's acceleration; 3 the
  climb to 16,000 (a flight's leader at the pitch `0xB1D`, one alone at its type's steepest) until 800 high, the gear
  up; 4 on until `0xF00`, the flaps up; 5 at 16,000 the burner out, then the join: none (or the one to join on the
  ground) ends the waypoint; else it takes its place at the joined one's top leader's tail (bringing its own followers),
  that one can lead, its leader the joined one, and its waypoint becomes "wingmen on" (the formation).
- **The landing** (mode 2), its mode step (the terrain followed before the final; the trim's alpha `(800 - IAS) >> 2`):
  1 the airfield nearest to the waypoint taken for the rest of its flight, 300 wanted; 2 the turn to the approach's
  entry, the height then the region's (16 km) plus `0x12C0`, at least `0x7D00`; 3 the climb to it (the classes above 3
  skip 4); 4 out until 480,000 beyond the entry; 5 the turn back to it; 6 every 16th step the nose set on the entry
  while it is ahead (cosine `0x3CA7`) and farther than 32 steps of the speed, else `0xDC` wanted; 7 the turn to the
  threshold; 8..12 the final (below) with the flaps and part 4 out within 480,000 of the touchdown, the gear within
  `0x36B00`, the air brake within `0xFA00`, within `0x9600` the runway claimed (busy: the gear up, a go-around to `0x2580`
  over the region, then the landing again with its wingman told to rejoin) and the busy flag; 12 the flare at the
  rotation alpha down to the type's ground height; 13 on it: braking at the type's brake acceleration, the chute out,
  level and upright, the rates 0, its wingman told the leader landed (`0xD`); 14 below the speed `0x28` a type with flag
  `0x80` takes the chute in and drops it (an effect, `weapons.md` "Effects"); 15 stopped, the parts in, `0x50`
  steps; 16 then it leaves its flight and is finished.
- **The final**: the offset from the touchdown (type flag `0x100`: on a lane beside the axis), level; its distance
  (`+0x280`, negative past the touchdown); the bank from the distance across the runway's line (half of it, at most
  16,000) and the drift across it (the speed `<< 4` times the nose across, the product's bits 12 and 13 cleared, `>>
  12`, at most `±0x4B00`), at most `±0x376C`; rolled to it; the nose turned by the up axis (`0x99`, the fine nose
  `0x4C8`); the vertical speed toward 3/64 of the distance high (down by `0x18` when `0xC0` above it, else up by an
  eighth, at most `0x14`); every 16th step the type's approach speed plus the distance `>> 12` wanted.
- **The formation** (mode 4; its leader gone: the route's last point). A flight the player leads collides with
  everything (above `FM12`). Its Mach the leader's. Phase 1 measures its leader (the aspect below), 2 joins by the
  pursuit (sideslip decaying by a sixteenth) until within `0x4B` (600 m) of its slot, its nose and the leader's within
  `0x3DD1` and `0x3C23`. Phase 3, glued: its axes a quarter of the way to its leader's flight path's (the player's: its
  flight model's pose), alpha and sideslip an eighth, the leader's rates; every 16 steps the leader's switches taken
  over (the leader's gear down: the third of the flight splits off to land on its own, the others close up; its own
  chute on and the leader's off: its chute dropped, an effect); the step
  to its slot (the open formation behind, aside and low, narrower with the gear down; the close one tighter, straight
  back toward it when far aside) and the velocity a quarter of the way to the leader's plus it (on the ground: the
  difference whole, never down); below its leader near the ground (`0xC80` over the 4 km region) it climbs, and on the
  ground it leaves the flight to its landing's roll-out (gear down, on a runway) or destroyed. The leader slower than
  its least speed or pulling too hard (alpha above `0x555` or below `-0x2AA`): phase 4 breaks away (the switches in,
  a turn away for `0x60` steps), 5 after it rejoins, or with the route ordered goes back on the route at its top
  leader's waypoint. More than `0x5DC0` from its slot: measured again.
- **The wingmen let go** (mode 11): the route to its waypoint, then a top leader of a flight tells its flight to break
  off (`0x10`) and waits `0x80` steps; done, it flies on without the terrain.
- **Destroyed** (mode 10): the nose pushed aside while near vertical, then lowered by the pitch limit until it points
  below `-0x3106`.
- **The pursuit** (a formation's join, the air combat's and the missile defence's flying): the aspect measured (the
  range `>> 8` + 1, the cosines of its nose and of the other's to the offset, the closing speed; a wingman's offset to its slot 128 m back, 32
  m low, 64 m aside); every manoeuvre's time a new manoeuvre chosen with the speed wanted, the combat flaps, the
  afterburner and the air brake; flown with its aim and the roll to it; diving within 3.5 km of the ground the pull-out
  checked (the turn's radius and the roll's loss against the height), a climb-out at the corner speed. At an object on
  the ground (the rockets' attack) only the range (`>> 8`, no + 1), its cosine and the closing speed are measured, and
  every `0x20` steps the manoeuvre is chosen at the corner speed + the height `>> 12`: `ai.md` "The
  pursuit at the ground".
- **The flight's messages** (`Aircraft.h`): to the followers (each one's wingman, on) or to the whole flight from its
  tail (the joined ones). An AI answers: 9 rejoin (in the air, not joined, not in close formation, not busy with a
  target: the formation, joined), `0xB` close formation on or off, `0xC` take the lead (its leader detached; alone in
  formation it goes on along the route from its leader's waypoint), `0xD` its leader landed (to its own landing),
  `0x10` break off and go free, `0xA` back on the route (joined and not yet ordered: the formation's break).
- **A radar's lock and a hit** (messages 1 locked, 8 tracked, 6 hit): a wingman in formation passes it to its top
  leader, in the air only; the others answer, in an `FM10` file by chance: a draw of the skill's shift + 1, made
  whatever comes of it (**verified** 2026-12-22 for the lock: `SHOW_96` every 33 steps from 4,993; the hit's
  by the flights of `ai.md`). The answer (an attack on the one that locked it, or on a target it looks for once hit):
  `ai.md` "An AI aircraft's modes that fight". What a
  passed hit does to a leading player: `flight-model.md` "A hit on the player".
- **The AWACS** (mode 9: its reports, then the route), **a tail gunner** and **the radio's calls**: `ai.md`.
- **Told it is destroyed** (message 5) it falls: `weapons.md` "An aircraft's destruction".

### The collision check

**Read**; its counters **verified** 2026-12-21 (`AIR6_ROUTE`, `SHOW_96`), the looks at the cells' and the moving objects
with their box test 2026-12-22 (against the original's routine, x86; `SHOW_96` whole: `weapons.md` "The collision's box
test"). An object's check runs when its countdown
reaches 0: three looks, each with its own counter of steps, at the end the countdown the nearest of the ground's and of
those its flags include (2: the cells' objects, 4: the moving objects), and each counter less it.

- **The cells' objects** (every `0x23` steps; moving only): below the height `0x1900` the ground query ("Ground objects
  and units") within `(speed + 4 x own radius + 600) x 8` of it, any kind (with flag 8 not the kinds of flag `0x2000`);
  an object's kind and position its ground object's when it has one, else the entry's. Beyond the two radii (the
  kind's and the player's own) it counts only ahead of the velocity's direction and within the distance less a
  sixteenth less the radii (the query's distance `>> 5`, the offset's `>> 5`); its steps `((distance - radii) << 5) /
  speed`, the fewest from 8 the counter; one within a step goes to the box test. Above `0x1900`, the steps until it
  falls there at half the speed less the climb.
- **The moving objects** (every `0x70` steps): each other moving object of flag 8: within the two kinds' radii `<< 5` a
  box test over the step; nearer than 30,000 the steps until the gap closes at the closing speed (`0x18`
  when not closing); else the distance `>> 11`.
- **The ground** (every `0x23` steps): the sea level, the steps until the height falls to 0 at a quarter of the speed
  less the climb; reached, the object is put on the height 0 along its velocity and hit. With flag 1 (the AI's locked
  altitude) the ground's relief along 32 steps of the velocity instead (`map.md` "The segment's hit", **verified**
  2026-12-22 against the original's routine): met, its steps the fraction `>> 9`; at 0 the object is put on the point
  met and hit; not met, the count stays.
- A look's counter at its end: 2 or less is 1, else 2 less.
- **The player's** (**read**; the flags 7, the first check in its first step): a moving object met ends the flight as a
  mid-air collision and is looked for no more; the ground or an object on it ends it as a collision; its
  step then makes the crash's explosion (`weapons.md` "An aircraft's crash"). A flight low over the map so reads its cells wherever it goes (`MapCells`'s limits hold the whole map).

## Trails

**Read** 2026-12-21; **verified** 2026-12-22: `AIR6_ROUTE` whole (its smoke on at step 1,200, let go at 2,000, aged
and gone), the routines against the original's over random states ("Tests"). `Trail` (`src/sim/Trail.h`).

- **The object**: of kind 0 as the original's construction makes any object (its kind's health, side 0, no
  velocity), its flags only `0xA000` (in the world, the 1/16 s step: no 128 Hz step, no drawn prediction); its kind
  (`kindFlags`: 1 follows a missile, 2 drawn short, 4 at an offset), its colour, its width's shift and its width, the
  object it follows (the original's counted reference: the object stays while a trail holds it; here the stores keep
  their slots for the flight), a ring of 40 places relative to the trail's position `>> 3` (the original's object has
  room for 80), its newest place (`head`, from 39 down) and the ring's end past its oldest (`tail`).
- **Made** (`make`, `makeAt`): the kind without its offset flag, or with it and the offset (in its object's axes) `>> 3`;
  then begun: `head` and `tail` 39, the flags `0xA000`, `steps` `0xFFFE`, the age 0, the missile flag dropped when its
  object is no missile (`GuidedBody`, `weapons.md` "Missiles"; its trail only goes along until the motor burns and is let go
  when it has burnt out), the pose the identity at 0, the origin moved.
- **The origin moved** (`moveOrigin`): to its object's position plus its nose axis × 8 (32-bit sums); the places from
  `head` up to `tail` shifted by the old origin less the new `>> 3` (each 16-bit) while `head` is below `tail` (when
  it is not, nothing: the step moves the origin only with `head` at 0); the fine position and the drawn pose from it.
- **The step**: its object none or out of the world (`0x8000`): the age + 1, finished at `0xF0` (240 steps). Else
  (a missile's trail first: let go when its missile's motor has burnt out or at its step `0x70`, its origin moved
  before its first place, M6c) `steps` + 1, and when a multiple of 4: `head` less 1 (at 0 the origin moved and `head`
  39), and `tail` less 1 (below 0: 39) when `head` came onto it. So the first place is written at once, the second 2
  steps later, then one every 4th step: 40 places, 160 steps. The place at `head` is its object's position less the
  trail's `>> 3` (16 bits); at an offset, plus the object's velocity `>> 3` and the offset turned by its axes (`>> 14`),
  and the object's speed below 10 or above `0x294` lets the object go (and the player's smoke that it is).
- **The newest place at an offset is a step ahead** above `FM12` with the split 0: the 128 Hz steps have moved the
  object already when the trail adds its velocity. **Verified** 2026-12-22 in the original's trace of `AIR6_ROUTE`
  (steps 1,201 to 1,999): 19.3 m ahead of the offset's place on the aircraft on average (16.5 to 20.2) at 19.8 m a step,
  the same in all four phases of the ring's 4 steps, and about 0.5 m low (the parts rounded down). An older place is so
  where the offset's place was a step after it was last written. Below `FM15` the older step moves the object after the
  trail's (**read**: the place is then the object's own at the step's end).
- **The T key** (`toggleSmoke`, "The keys" 4, with or without the player's aircraft placed): while the player has no
  smoke trail, two trails at `FSIM.LBB`'s two offsets (`data.md`; SCE 1.5: (-185, 0, -464) and (-185, 0, 464):
  185 back, 464 to either side, 5.8 m and 14.5 m: the wingtips of the model as drawn), colours `0xC` and 9, width's shift 2, width 0, made in that order and added in that
  order (the second at the list's head, the ids in turn); else both let go and forgotten (they age). The original keeps the two as bare pointers: one
  finished while still held (its aircraft gone from the world for 240 steps) is let go again by the next T, as here.
- **The other trails** (the same object, made by their makers; **read**): a missile's at its launch (by an aircraft's
  stations or a unit's mount) and from its step (M6c), a decoy's (built: `weapons.md` "Decoys"); a burning engine's (at an offset; built:
  `flight-model.md` "The engines") and a destroyed aircraft's and its pieces' (built: `weapons.md` "An aircraft's
  destruction"); a network game's object (with it). No AI aircraft makes a smoke trail.
- **The store** (`TrailStore`, beside the world: `LoadOptions::trailStore`): 256 slots; a slot is used again once its
  trail has left the world (removed: id 0, not alive) and is not the player's smoke or a burning engine's. One past them, or any without a
  store, is counted in `trailsNotMade` (the headless flight logs it: the flight is not the original's).
- **The picture** (M6a step 9): drawn by the original from the ring (its width growing with the age and the place),
  which also moves `tail` up to where it has faded ("What the simulation reads from the picture"). The snapshot takes
  the ring read-only (`scene.md` "The frame snapshot") and the renderers draw it (`render-classic.md` "The trails");
  the `tail` is not written back: while the trail is let go the next drawings find the same end, and the step's shift
  of the ring (which leaves the oldest out) only runs while it is followed, when no trail has faded anywhere
  (`render-classic.md` "The trails").

## Live flight's branches

**Read** 2026-12-22 (M6a step 7): every place where the original's code of M6a's systems (the AI aircraft, the ground
objects and units, the sensors, the sides' contacts, the trails, the flight groups, the airfields) asks the file's
version, and the one that asks the player's flag (`0x20000`, set in the files above `FM12` only, "The player's
aircraft"). `FM15` is the only version above `FM12`, so "above `FM12`" is live flight's, and a mission flown is always
`FM15` ("A mission loaded"). Every one is built; this list says where each is and what checks it.

| Where | What a live flight (`FM15`) does | Checked |
|---|---|---|
| the objects' moves (`World`'s step, `AiAircraft::flightModelStep`) | the 128 Hz move eight times a step on the fine pose, split around the objects' step; below `FM15` the older move once a step after them | **verified**: both moves against the original's (x86), `AIR6_ROUTE` and `KVOTCHUR_TURNS` whole |
| the drawn poses (`World`) | none predicted between the steps | **verified**: the live flights' frames |
| the flying's blocks (`AiFlight.cpp`: `levelOff`, `climbTo`, `turnTo`, `flyTo`), the destroyed dive, `flyManoeuvre` | above `FM12` both axes (the pose's and the fine ones) made orthonormal after a block sets them; above `FM11` `levelOff`'s direction from the up axis and `turnTo`'s newer bank | **verified**: the original's routines over random states of the four versions (x86) |
| the final approach (`flyFinal`) | above `FM12` the pose's axes made orthonormal after the nose's turn (not the fine ones) | **verified** 2026-12-22: x86 over the four versions; `AIR6_LANDING` (`verification.md` "M6a's live flights") to its drag chute, the whole landing with it noised |
| the landing (`modeLanding`): the nose held on the entry (step 6), the roll-out (step 13) | above `FM12` both axes made orthonormal (step 6 returns then) | **verified** 2026-12-22: x86 over the four versions (its steps but 1, 2, 11 and 16: the airfields' table, the map's region, the runway's claim, the flight left; those by the `FM10` flights); `AIR6_LANDING`, the entry to the roll-out and the flight left |
| the formation (`modeFormation`) | a flight whose top leader is the player collides with everything (the collision's flags 7) | **verified**: `KVOTCHUR_TURNS` whole; x86 with the leader now and then the player's (2026-12-22) |
| the next waypoint (`AiAircraft::step`) | above `FM11` a waypoint flown off the route (the AI's flag 2) kept once | **verified** 2026-12-22 (M6b step 9): x86 over the four versions (a tail gunner's whole step, `ai.md` "By the file's version"); `S_LEAD_LIVE` (`FM15`) whole, two such ends |
| a flight group read (`FlightGroup.cpp`) | the first waypoint the file's (below `FM15`: 1); a start 0 kept (up to `FM12`: 1); a task-4 group's own route of 4 points (`FM10`: 3) | **verified**: the live flights' first waypoints, `SHIP1`'s and `SWEEP1`'s task-4 routes (`FM10`); a live task-4 group: `SHIP1_LIVE`'s two pairs spawned and taking off (whole) |
| a unit's sensor made (`initSensor`) | the first search after its type's period and a draw of `0x50` (`FM10`: at once, no draw) | **verified** 2026-12-22: the original's making of a sensor over the four versions (x86); `SHIP1_LIVE`: the ships' and the radar's searches after their drawn delays, the sides' contacts (whole) |

Where the original asks the version or the player's flag beyond M6a's systems, all built too: a combat
unit's and a SAM site's target slots (a slot's mount let go by any of them below `FM12` or `FM15`, by its own owner
above `FM12`: built with M6b, `ai.md` "A ground unit's fire"); a cell's object a query finds, which the original
makes a passing ground object whose axes it turns twice below `FM15` (built for the collision's box test and the area
damage, `weapons.md` "The collision's box test", the original's over the four versions: x86, 2026-12-22; an attack's
nearest ground object: built with M6b step 7); the AI's air combat, missile defence and evasion, its target's choice,
launches and answers, a free wingman's target (the top leader the player's, or without a target), its attacks and
rockets, built with M6b: `ai.md` "By the file's version"; an effect made moving keeps its decoy
flags only by chance from `FM11` (built with M6c step 6, the original's routine over the four versions agrees: x86,
`weapons.md` "Decoys"); the draws of a hit on the player end at 16 only from `FM15` on (`flight-model.md` "A hit on the
player"); the view keys (`FM10`, `scene.md`). The sides' contacts, a sensor's search, the early-warning radar, the
trails, the airfields' approach and claim and the collision check read no version: live flight differs there only by
the moves above.

## The avionics and the weapons

**Read** 2026-12-22; built, what verifies each part: `avionics.md` and `weapons.md`. The player's
update runs the master-mode and "next" buttons, then the navigation's step in НАВ or the fire control's in the other
master modes, before the
controls with the autopilot (`avionics.md` "Where it runs"); the fire control's trigger releases the stations' stores
as objects of the list. The shells, rockets, bombs, missiles, effects and smoke plumes are objects that step as any
(their 1/16 s step, a missile's and a shell's moves at both modes of time), add their trails and effects, and go off
through the explosion, whose damage to the map cells' objects schedules their destruction as events (`weapons.md`).
They send the messages 1 (locked), 3 (searched), 7 (a missile on its way) and 8 (tracked) to their targets, the
sound's requests 10..16 ("The sound's requests"), and read from the picture the look angles, the padlock, the
ground point and the sun ("What the simulation reads from the picture"). Their fields in the trace: `trace.md` "The
avionics' and the weapons' fields".

## A flight run headless

`runFlight` (`src/sim/HeadlessFlight.h`) is a flight without a window, the same in every program that runs one:
`reborn --headless` (`app.md` "A flight without a window"), `reborn-headless` (the desktop's program of its own,
`tools/headless/`) and the headless program on Symbian (`tools/symbian/headless/`, `build.md` "Building for Symbian").
The program gives it the flight's file, the scripted controls' and the clock's traces and the key script as bytes and
text, the game's files (`GameFiles`), the trace's output (`data::TraceSink`) and a `FlightHost`: the log's lines,
memory kept until the run ends, a counter for the steps' times; and optionally a `PictureListener` (the scene,
`scene.md` "A picture") told of the first picture, each frame's picture and its end, and whether the drawn poses are
predicted. It does what `app.md` "A flight without a window"
describes (the game's data loaded, the file read and loaded into a world, the ground from the map's slot, the frames by
"The time loop", the trace's head and end, the log's lines) and allocates nothing itself: the game's data, the world,
the ground, the ground store, the readers, the keys, the clock's times and every map block read come from the host's
memory (each map
block read once and kept, at most 2,048; one more ends the run with an error, never a different flight). With `--time`
each step is timed (from its frame's start or the step before, without the trace's record) and the log says the
slowest step, its number, the average and the sum.

A flight runs as a `FlightRun`: `open` (all of the above up to the trace's head, the first picture and the script's
keys of step 0), its frames, `finish` (the log, the trace's end); `runFlight` is these three with the headless frames
(`headlessFrame`). A mission's steps: `--steps`, else as many as the `--controls-from` trace has, else no limit (a
window's flight). At the step limit the keys of the next step are still read, in a frame that runs no step (the frame
the window would run next): a quit among them ends the flight as the game ends it. Each frame reads the keys in the
key queue at its start first: a quit among them (the end dialog, not built) ends the flight at once, without the frame's
steps; headless only step 0's keys are there (the others are read after the step before, at the loop's top of the frame
before), and a window's keys read before step N end a flight of N steps either way.

`parseFlightArguments` reads the command line of `reborn-headless` and of the Symbian program, the flight's part of
`reborn`'s with its rules (`app.md` "The command line"): `--game <folder>` and one of `--play <track>` or `--mission
<file>` (with `--steps`); `--trace`, `--steps`, `--seed`, `--split`, `--controls-from` or `--keys`, `--clock-from`,
`--irregular-pictures`, `--rates`, `--corrections`, `--mirrors`, `--debriefing`, `--joystick` with
`--joystick-calibration`, `--record` (with `--mission`; `reborn-headless` writes the track straight through, the
Symbian program refuses it) as `reborn` takes them; `--time`; `--headless` taken and ignored; `--pictures <folder>` with
`--picture-steps <manifest>` (and `--small-pictures`: classic flat's at 480 x 360) and `--view <view>` (`outside`,
`tower`, `ground`, `chase`, `ship`, `map`, `clock`), which the program
itself acts on: its pictures by `render/classic`'s `FlightPictures` (`render-classic.md` "A flight's pictures"; with
`--time` their drawing timed) and the view's key at step 0 (`startViewKeys`: `F2@0` .. `F11@0`) put before the script's
keys. `reborn-headless --trace -` writes the trace into its standard output, for `trace-diff <reference> -`; the traces
of `--clock-from` and `--controls-from` it reads without their objects, a block at a time (a reference is up to 1 GB, of
which they use some MB). The flight's file is found as
`reborn` finds it (the path, the game folder, its `MISSION` folder). `reborn-headless` writes the trace as it goes
(`Wrote <file>: <n> steps`), its log to the error stream, its trace's writer `reborn-headless <version>`; its exit codes
are `reborn`'s (0, 1, 2).

## A flight in a window

`FlightRun::windowFrame(now)` is a frame of reborn's window (`app.md` "A flight in the window"): the frame's start (an
empty world's jump), the advance its pacing gives at the wall clock's ms (`FrameClock::pace`, "The time loop"), the
keys read first (a quit ends the flight there), the steps the time reaches (each recorded in the trace, the script's
keys of the next after it), the picture and its end; the caller ends the picture's pacing (`FrameClock::present`) and
decides when the next is due. Before a frame the window's keys go into the key queue (`FlightRun::windowKey`), read
before the frame's first step; with a trace each is kept as a scripted control at that step (`key.<name>`, 1 pressed, 0
let go), the script's first within a step, and the trace's head is written at the end (`FlightSetup::traceHead`), so
the flight replays headless from its own controls (`--controls-from`, `verification.md` "Record and replay"); at most
16,384 keys with the script's, and 262,144 changes of the joystick's readings (more are logged and not kept: that trace
does not replay). The split is forced (0 by default,
`decisions.md`), so the steps never depend on the advances: a flight flown with a key script in the window gives the
headless trace (`verification.md` "The independence of the simulation").

**A network game** (`FlightSetup::network`, `network.md`): the session is told of the world before and after its load and
of each frame's moment; a joined flight is the mission the host sent (`FlightSetup::joined`, `World::loadJoined`), the
split the clock's on both. The window's keys that pause the flight or change its pace do nothing then.

**A flight written as a track** (`FlightSetup::track`, a mission flown; `mission.md` "Writing a track"): after the
load the track's head (the mission as read, the head as applied, the game's callsign) goes into the program's sink,
and the world's `recorder` (a `data::TrackStepWriter`) takes from then on every key `World::readKeys` hands to the key
handler (but three the original leaves out), the controls and look angles at each step's start and each step's end; the log says
"The track: <n> records over <m> steps". A track played, or a mission whose records run past its end, is refused (the
log says why, exit 1). The keys are written where the original's main loop writes them, before the step they come
before, so a window's frames without a step write the same file as their replay headless (`verification.md` "Record
and replay"); the track played gives the flight's own trace up to its last record's step, but the pilot's own state
the controls do not carry (`player.input.pitch_step`, the trims).

What a window's keys do that their replay does not: a key read in a frame that runs no step is replayed at the loop's
top after the step before, where it is read before the frame's end, not after it. The end code is the only state the
frame's end touches: an ejection (Ctrl+E, code 4) read in a frame without a step is cleared at its end, replayed it is
cleared too; read before a frame's steps it is seen by the first step (a crash in that very step keeps code 4), replayed
it is cleared first. Nothing else of the trace differs.

### The window's keys

**Read** (the original's window procedure and its two key routines). The window's key messages reach the key queue by
their scan code (the key's place, whatever the layout), never by the key's letter; `WindowKeys` makes the same codes
from a key's place (the PC keyboard's scan code, `0x100` for an extended key):

- A key pressed (`WM_KEYDOWN`, its repeats while held included: a key held repeats as the keyboard repeats it): the
  scan code's 7 bits; the right Ctrl `0x38` (Alt's), NumLock (extended `0x45`) `0x45` (as Pause), the numpad's /
  `0x74`; any other extended key its code with `0x20` set (the arrows, Home, End, Page Up and Down, Insert, Delete
  `0x67`..`0x73`; the numpad's Enter `0x3C`, F2's). A Shift pressed is queued and remembered.
- A key let go (`WM_KEYUP`): the same code + `0x80`. A Shift let go: with no Shift held any more both remembered
  Shifts are let go (`0xAA`, `0xB6`), else only its own.
- The system's keys (`WM_SYSKEYDOWN`, `WM_SYSKEYUP`) never reach the queue: the Alts, every key pressed or let go while
  an Alt is held, F10 let go; F10 pressed does. So the game's "Alt" (`0x38`) is the right Ctrl.

## The trace

`TraceRecorder` writes the head (`trace.md` "HEAD") and after every step the step's fields and the object list by name.
It writes every field the reference recorder writes (`trace.md` "The player's fields"): `split`, `clock`,
`random.sim`, `random.clouds` and the player's fields (the flight model's, the controls as given and as read, the
autopilot, the switches, the lamps, the cockpit, the ground below, the positions and both paths); each object's id,
kind, side, flags, health, position, pose axes, velocity, speed and aircraft velocity, an AI aircraft's `ai.*` fields
(0 for any other object; `trace.md` "The other objects' fields"), a ground unit's fields (`unit.skill`,
`unit.sensor.countdown`, `unit.channel.countdown`, `unit.channel.targets`, `unit.channel.target`, `unit.mount.rounds`,
`unit.mount.countdown`, `unit.mount.target`, `unit.launch_delay`: a combat unit's first channel and mount, any other
unit's own; 0 for a part its class has not and for every other object), a trail's (`trail.*`: its kind, offset,
steps, age, width, the id of the object it follows, its newest place's index and the place; 0 for every other object),
an effect's (`effect.*`: its age, time, scale, drag and fine velocity, the last 0 for one that never moves; 0 for every
other object), the player's decoys (`player.decoys.count`, `.next_clock`) and each side's contacts (`contacts.<side>.count` and `.hash`, sides 0..7, as `trace.md` "The other objects' fields"
gives them). The avionics' and the weapons' fields (`fc.*`, `nav.*`, `weapon.*`, `bomb.*`, `missile.*`, `plume.*`,
`stores.*`, `map.*` and the others): `trace.md` "The avionics' and the weapons' fields".

## Tests

- `tests/unit/sim/WorldTests.cpp` (every platform, Symbian with A and B included): the object list's ids, buckets, two
  lists, wrap and removing; the events' order; the clock's rounding; a step of each mode with objects of the test's own
  (the order, the objects made during it, the finished, the messages, the older step, the 128 Hz split); the frame's
  start with no object; the time in ms, its steps and part, the prediction below `FM15`; the pacing (the first picture,
  a late one, the spare time, the lateness's limit, the speed, Ctrl+A's limits, S, the window's pause, fast time); the
  frame loop (the steps its time reaches, the 128 Hz steps of a growing part, a late picture's steps, a forced split,
  the keys read before each step, the listener's stop, the key queue full); the rates as parameters; the stations; the
  nearest airfield.
- `tests/unit/sim/KeysTests.cpp` (every platform): each part of the key handler (the modifiers, the quit, the master
  modes and buttons, the radar's keys, the throttle's detents, the trim keys), the keyboard's controls and the buttons
  copied each step, S and Ctrl+A on the clock's speed, the switches' moves, the aircraft's commands (the flaps, air
  brake, wheel brakes, refuelling, the autopilot's holds, the gear, the chute, the ejection), the frame's end, a track's records at their clock and its two
  ends; a track written (the keys but three, the controls at the step's start) and played back; the window's keys (each place's code, the extended keys, the system's keys, the Shifts let go) and a script's
  key given as the window's coming back as its code.
- `tests/unit/sim/JoystickTests.cpp` (every platform): the calibration's file read and written, its default, `su27.ini`'s
  option; an axis's deflection on values worked out by hand (the dead zone, the ends, the squares' steps); the reader
  (the stick round the trims, the rudder, the throttle's table, the buttons' table and what it leaves of the keys'
  bits), the rudder and throttle keys without their axes, a device without a throttle, Ctrl+C's centring, the reader's
  choice; a device's axes made readings by the map; the joystick script and the trace's names.
- `tests/unit/sim/JoystickGameTests.cpp` (the desktop, with the game): `T_FREEF.MIS` flown frame by frame as the
  window flies it, a joystick's readings given before each frame (several a step, changes within a step), its trace
  replayed headless from its controls: the same byte for byte. `joystick-flight` (`tests/tools/JoystickFlight.cmake`,
  `reborn-headless`; its mission, steps and scripts in `tests/joystick/T_FREEF.txt`): a flight by `--joystick` and
  Ctrl+C replayed from its trace the same, the stick's roll and the throttle at step 30 the values worked out by hand,
  the same keys without the joystick another trace. The same flight's trace of every other build (Linux's by
  `tools/check.sh`, Symbian's by `run-flights.sh`) against Windows x64 Release's, byte for byte (`verification.md`
  "Determinism across builds").
- `tests/unit/fsimcode/JoystickOriginalTests.cpp` (Windows x86 with the game): 400,000 deflections over random axes
  and readings against the original's; 2,000 random flights of 40 steps through the original's step of the controls
  (the trim keys, its joystick's reader, the buttons copied) with its joystick answered by the test, and its
  centring, every control the same as this program's.
- `tests/unit/sim/WorldGameTests.cpp` (the desktop, with `REBORN_GAME_DIR`): the tables and kinds of the game; `AIR1.TRK`
  loaded with its player's identity and place as the reference has them, and played: its controls in its first steps,
  the flaps' key in step 234, its own quit after 1,500 steps; every mission flown and track played of the game folder
  loads over its map and runs 32 steps (345 files, the player placed in 296; the map's cells and the units' lists
  within this code's limits, the most of one file said); every track played with its records to its end (in four parts, 124,
  11 of them by their own quit; none left empty: the ground objects and the AI aircraft stay in the world; this test
  gives the worlds no ground and no store for weapons, effects or hits).
- `tests/unit/sim/GroundObjectsTests.cpp` (every platform): a static object and a unit of every class placed (ids,
  flags, health, cell, skill, sensor, channels, mounts, the SAM site), `FM10`'s sensors and the skills' limits, a unit
  by chance, a wreck; the cells (a sub-block read, a list grown and used round, held sub-blocks), the query's order and
  distance, the nearest, an entry moved; a map hit, a crater; a target mark; the units' steps, a SAM site linked and
  finished.
- `tests/unit/sim/SensorsTests.cpp` (every platform): the radar's reach (sizes, aspect, jamming), what a radar type
  sees (range, speeds, heights, elevation), an early-warning radar's reports, a formation passed over, the table's
  event and its next time, the radar warning sent, a type without early warning, a combat unit's contacts in order and
  their draws, a SAM site's contacts from its side's table every 128 steps, the player's radar warning (lamps,
  caution, lock, their end, the failure).
- `tests/unit/fsimcode/GroundOriginalTests.cpp` (Windows x86 with the game): 3,000 queries over random cells' lists
  against the original's own search of the cells' objects, its start and its next, run from `FSIM.LBB` (the entries found, their
  order and distances); the line of sight's parts (`map.md` "Tests").
- `tests/unit/fsimcode/SensorsOriginalTests.cpp` (Windows x86 with the game): the radar's reach over 3,000,000 targets
  of any kind, axes, ECM and range against the original's `RadarRange`; a unit's sensor made over 200,000 versions,
  generators, clocks, radar types and periods against its making of a sensor.
- `tests/unit/sim/AiAircraftTests.cpp` (every platform): a flight's links (the top leader, the tail, each one's
  wingman, the tail leaving, one before it telling its wingman, the top leader detached, a split, the places), the
  followers and the flight told, an AI's answers to close formation, rejoin and break off, and the AI's two moves on
  hand-worked values.
- `tests/unit/sim/TrailTests.cpp` (every platform): the T key's two trails (their order, ids, kind, offsets, colours,
  origin), let go and aged to their end; the places a step, every 4th, the ring come round and its origin moved; a
  smoke trail cut by the speed, a trail whose object left the world; the store's slots used again, none without one; the object
  and the offset the picture's snapshot takes.
- `tests/unit/fsimcode/TrailOriginalTests.cpp` (Windows x86, with the game): a trail begun, its origin moved and its
  step against the original's own, 200,000 random states each (the player's smoke globals among them; a missile's
  trail left out).
- `tests/unit/fsimcode/AiOriginalTests.cpp` (Windows x86, with the game): the AI's older and 128 Hz moves, `levelOff`,
  `rollToWantedUp`, `climbTo`, `turnTo`, `flyTo`, the route, the aspect measured, `engage`, `flyManoeuvre`, `pursue`,
  `lowPullUp`, `climbOut`, the take-off, the destroyed dive, the wingmen let go, the formation, `flyFinal` and the
  landing against the original's own, 200,000 random states each (the four versions, the 14 types; a division fault
  of the original's skipped), the routines that take another aircraft with a second one (in formation its leader).
  The map is not in the original's image there, so the states keep away from the ground's region (the glued
  formation, the climb-out's step 3, a manoeuvre below the type's ceiling, the engagement's break under a target):
  those are checked by the flights (`verification.md` "M6a's references"); the landing's measure and an attack ordered
  are left out (the order by `T_A2A`, `SHIP1` and `SWEEP3`). The final approach and the landing (but its steps 1, 2, 11
  and 16) fly on an approach of one of `FSIM.LBB`'s airfields near its runway; the formation's leader is now
  and then the player's (its flag): "Live flight's branches".
- `tests/unit/sim/FlightModelTests.cpp`, `tests/unit/fsimcode/FlightModelOriginalTests.cpp`: the flight model
  (`flight-model.md` "Tests").
- The reference flights run and compared: `sim-<flight>` by `reborn-headless` (every desktop build with the game and
  the references: Windows, Linux, the Mac), `app-sim-<flight>` by `reborn` (Windows), and on Symbian by
  `tools/symbian/headless/run-flights.sh` (`verification.md` "The simulation's gate", "Determinism across builds").
  `reborn-headless`'s command line: `headless-*` (`build.md` "The tests").
