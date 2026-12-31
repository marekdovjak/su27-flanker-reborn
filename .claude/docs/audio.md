# audio

## Overview

The sound of a flight: the game's sounds, the original's mixer and its sound logic, and a modern mixer of the same
sounds. Like the renderers it is the picture's side (`architecture.md` "The simulation and the picture"): it reads
what the simulation exposes after a simulation frame and never writes anything the simulation reads, so no trace
depends on it. Two styles (`decisions.md` 2026-12-20 "Two styles"): the **original** style makes the original's own
stream (11,025 samples a second, 8 bits, one channel, its mixer's arithmetic bit for bit); the **modern** style (the
default) plays the same sounds smoothly at the device's rate. State: the
engine's sound by the engines' rpm, the four warnings' sounds, the aircraft's own sounds (the gear, the flaps, the air
brake, the drag chute, the touchdown), the weapons', the decoys', the explosions' and the crash's, the sound key's
cycle, in a flight in the window on every platform of SDL3. The original has no sound for the wingmen's radio
(shown only, `scene.md` "The radio's boxes") nor for the ground units' and the AI aircraft's fire: its queue is fed by
the player's flight model, fire control and commands and by the explosions alone (**read** 2026-12-23), so their hits
are heard as anyone's. On Symbian the same styles play into the player's own stream (`player.md` "The sound").

## Scope

Owns: `src/audio/`, the sounds' files and the engine's tables (`src/data/Sound.*`), the original's sound logic and
mixer, the modern mixer, what the sound reads of a flight. Does not own: the warnings and the requests as the
simulation sets them (`flight-model.md` "The warnings", `sim.md` "The sound's requests"), the platform's sound stream
(`platform.md` "Sound"), the settings and the command line (`app.md` "The sound"), the build (`build.md`).

## Key Files

- `src/data/Sound.h`, `src/data/Sound.cpp` — the sounds' names and their check, the engine's tables of `FSIM.LBB`.
- `src/audio/SampleRoutines.h`, `src/audio/SampleRoutines.cpp` — the original's routines on 8-bit samples (loudness,
  scale, resampling, mixing) and the lookup in a table of pairs.
- `src/audio/SoundBank.h`, `src/audio/SoundBank.cpp` — the 17 sounds as loaded and brought to their loudness.
- `src/audio/SoundOutput.h` — what the sound reads of a flight (`FlightState`, the requests' reader), the output a
  style plays into, the switches and the sound key's cycle.
- `src/audio/OriginalSound.h`, `src/audio/OriginalSound.cpp` — the original style.
- `src/audio/ModernSound.h`, `src/audio/ModernSound.cpp` — the modern style.
- `src/audio/FlightSound.h`, `src/audio/FlightSound.cpp` — the style chosen and fed: the flight's state and requests
  read from the world.
- `src/audio/SoundRecording.h`, `src/audio/SoundRecording.cpp` — the output written instead of played, a WAV's head.
- `src/audio/CMakeLists.txt` — the target (`build.md`).
- `tests/unit/audio/AudioTests.cpp` — the routines, both styles and the flight's reading on sounds the tests write
  (every platform).
- `tests/unit/audio/SoundGameTests.cpp` — the game's sounds and tables (the desktop, with the game).
- `tests/unit/fsimcode/SoundOriginalTests.cpp` — the routines against the original's own (Windows x86, with the game).

## The sounds' files

**Read**; **verified** 2026-12-21 on SCE 1.5 (`tests/unit/audio/SoundGameTests.cpp`). The original loads 17 sounds
once at its start, `snd00.snd` to `snd16.snd`, each found as any data file (the open libraries, then the game folder:
`lbb.md` "Finding a game file"); in SCE 1.5 all but `snd08.snd` are in `FS.LBB`, `snd08.snd` is nowhere (so the drag
chute is silent). A file is the bare samples, no head: 8 bits unsigned (0x80 the silence), one channel, 11,025 a
second, as long as the file. This program refuses an empty file (the original's mixing of an empty sound never ends)
and one longer than 65,535 bytes (a library's file cannot be longer; the original's engine arithmetic would overflow
from 128 KB on); a refused or missing sound is never played, as the original never plays a sound it has not.

| Sound | What (**read**) |
|---|---|
| 0 | the engine, looped, its pitch and volume by the rpm |
| 1 .. 4 | the warnings, looped while set: the master warning, the caution, a radar locked on, a missile launched |
| 5, 6, 7, 8 | the gear, the flaps, the air brake, the drag chute moved (queued by the commands) |
| 9 | the touchdown |
| 10 | the gun |
| 11 | a rocket or a missile launched (a bomb falls without a sound) |
| 12 | a decoy dropped |
| 13 | nothing in the original asks for it |
| 14 | a shell's hit, a fragmentation warhead, an aircraft's end (its explosion, its crash) |
| 15 | a missile's hit in the air |
| 16 | every other warhead: the bombs, the rockets, the missiles at the ground |

14 to 16 are heard up to a distance by the damage, halved with every halving of the distance (a shift of the samples:
`weapons.md` "Hits").

**The engine's tables** (**read**): two tables of 16-bit pairs (rpm, value) in `FSIM.LBB`, the pitch by the higher
engine's rpm (6 pairs at `0x462B10`) and the volume by the engines' mean rpm (5 pairs at `0x462B28`), each value in
1/0x4000 (0x4000: the recording's pitch, the full volume). Read at their places from the player's file, never copied.

## The samples' routines

**Read**; each **verified** 2026-12-21 against the original's own routine, run from the player's `FSIM.LBB` over
random arguments and their limits (`tests/unit/fsimcode/SoundOriginalTests.cpp`).

- **Loudness at the load**: every sample's top bit flipped (unsigned to signed); the peak magnitude (-128 not
  counted), at least 40; when it lies outside 51..61 the sound is scaled by `0xE0000 / peak` (to a peak of 56).
- **The scale** by a gain (0x4000 = 1) through a map of the 256 byte values: the levels of 1..127 by a running sum of
  the gain that starts half a unit low and counts each unit it passes (so a product is rounded to the nearest, a half
  down); once the level reaches 127 the gain stops adding, but the units of that step still count, so a large gain
  turns the loudest samples into 128, which is -128 (the original's slip, kept); the negatives mirror the positives,
  0 and -128 stay.
- **Resampling** by the nearest sample: `count` samples out of `sourceCount`, each the source's at the position
  reached, the position on by `sourceCount / count` (whole samples and a remainder); nothing for a count of 0 or less.
- **The mix** of signed samples into an 8-bit buffer whose silence is 0x80: each added, wrapping at 8 bits (no
  clipping: loud sums wrap around); with a shift above 0 each shifted right first (arithmetically, the count modulo
  32), and then at least one sample is mixed whatever the count.
- **A table of pairs** (x rising): the first value at or below the first x, the last at or above the last x, else the
  straight line from the pair below (found by halves), the product and the quotient in 32 bits, the sum in 16. Two
  pairs with the same x around x make the original fault; here the lower value (no table of the game has them). The
  routine is `core`'s `tableValue` (`core.md`), `audio::tableValue` hands to it.

## The original style

**Read** (the original's start, its per-picture update, its queue, its sound key, its pause). The output is the
system's wave output at 11,025 samples a second, 8 bits, one channel, through four buffers of 4,096 samples in a
circle; the opening writes two buffers of silence. After each picture (the main loop's frame, after the view's
drawing), while the sound is on: when a buffer has been played, the next one is filled (it plays after the one
waiting), so the sound follows the flight a buffer (372 ms) at a time, a buffer to two behind.

A buffer: silence (0x80); the first four buffers after the program's start stay silent; while the player's aircraft
is in the flight and the clock runs (S stops it: silence), the player ejected or destroyed turns the sound off and
closes the output; else mixed in:

1. **The engine**, while its switch is on (the sound key): the mean rpm `(rpm[0] + rpm[1]) >> 1`; when it moved by
   less than 5 since the engine's sound was made, the sound as it is; else made anew from the loaded recording:
   nothing at a mean below 1 (that buffer is silent, but the next mixes the sound made last, since the mean has not
   moved: the original's, kept), else the pitch by the higher rpm and the volume by the mean from the tables, the
   recording resampled to `(its length << 14) / pitch` samples and scaled by the volume, the voice's place kept at the
   same fraction (`place * new length / old length` in 32 bits). Looped to the buffer's end. At the start the sound is
   the recording itself (the last mean is -1, so a mean of 0..3 keeps it); so too when the style is started again in
   a flight (the page SOUND), where the engine is made for the rpm of then at the first buffer.
2. **The highest warning set** whose sound is there (a missile launched, a radar locked on, the caution, the master
   warning), looped, each warning's voice going on from its own place.
3. **The queued sounds**: a sound is queued when the sound is on, the sound is there, fewer than 6 are queued and it
   was not queued since the last buffer; the gear's waits two buffers, the flaps' and the air brake's one (they sound
   as the parts move), the others none; then each is mixed from its start until it is played out, its samples shifted
   right by its shift (the hits' distance), and freed.

**The switches and the sound key** (Ctrl+S, `sim.md` "The keys"): the output had at the start (else nothing ever
sounds); the sound on; the engine's sound on. The flight's start (the player's aircraft placed) opens the output and
turns both on. The sound key cycles: off, on with the engine (without it when its recording is missing), on without
the engine, off; each step on opens the output again (nothing when it is open), the step off closes it. The window
left (the original's pause) closes the output, back it is opened again. The player ejected or destroyed: off.

**This program's output**: the platform's stream at 11,025 samples, 8 bits; the stream's own conversion to the device
is the only step after the original's. The circle of buffers is kept by its effect: the opening puts one buffer of
silence and lets the next frame fill the second; afterwards a buffer is made after a frame when at most one waits
in the stream (one has been played). The output closed drops what waits. What is not followed: whether the original's
first buffer after a reopening is filled depends on where the system put the new buffers (the same place as the last
filled one skips it; **guess**: rare). Where the original would fault or overrun on data the game has not (a pitch of
0, below a half or negative, an engine's place past its sound, a missing engine's sound with its switch on), the
sound is kept as it was.

## The modern style

The same sounds as loaded (their loudness included), the same engine's tables, warnings, queue rules and sound key,
mixed in floating point at the device's own rate and made a little ahead of the device (its latency, 40 ms by
default) at every refresh of the display, not a buffer of 372 ms at a time. Refreshes further apart than that leave the
device without samples (a slow device): after each such gap 20 ms more are made ahead for the rest of the flight, up to
250 ms, so the sound soon goes on whole and lags only where it must (`SoundOutput::gaps`; in Android's emulator drawing
by the processor, about 5 pictures a second, 2026-12-26: 205 gaps in 74 s without it, 12 in 29 s with it, as many as the
first seconds have). A gap after a pause, or after a stop longer than those 250 ms (a loading, a window dragged, the
program behind another), changes nothing: no amount made ahead would have lasted, and a fast machine keeps its 40 ms
(`SoundOutput::now`):

- each sound read between its samples by cubic interpolation (Catmull-Rom; linear or the nearest as settings);
- the engine's pitch and volume follow the tables' values for the latest frame's rpm at every sample, smoothly (about
  30 ms), with no step of 5 rpm; below a mean of 1 rpm the engine fades out;
- the warnings' change, the sound's start and stop (the sound key, the S pause, the player out) faded over about 8 ms,
  each warning's voice going on from its own place;
- the queued sounds wait the original's buffers' time (the gear 743 ms, the flaps and the air brake 372 ms), once a
  simulation frame each, at most 6;
- the sum kept as it is up to 0.8 of full scale and bent smoothly towards it above (no wrapping).

The window left drops what waits in the stream and makes nothing until the window is back.

## The sound of a flight

`FlightSound` takes the style at the flight's start and is fed after each simulation frame: first the steps'
requests of that frame in their order (`sim.md` "The sound's requests": the sound key, a queued sound), each as the
original takes it at its moment in the steps, then the frame's state (`FlightState`: the engines' rpm, the warnings'
bits, the player placed, the clock running, the player ejected or destroyed). The original's queue and sound key act
inside the steps, its buffer after them, so taking the frame's requests in order before its buffer is the same. A
reader more than 64 requests behind loses the oldest (counted). Nothing the sound does reaches the simulation: the
independence tests fly with each style and with none (`verification.md` "The independence of the simulation").

## The sound recorded

`SoundRecording` is a `SoundOutput` whose device is the caller's clock, for a flight drawn into a file (`app.md` "The
flight's video"): what a style puts waits in a circle of 48,000 samples (more is dropped), `take` gives the next samples
played as 16 bits (the volume applied, held within -32,767..32,767) and silence where nothing waits. The styles do not
know the difference: the same mixer, queue and warnings as with a sound card. At each refresh the program takes the
samples from the refresh before to this one, then feeds the style; the latency is at least a refresh and 2 ms, so no
sample is missing between two of them. The sound's delay against the picture stays the latency, as when flown.
`waveHead` is the 44 bytes before the samples in a WAV file.

## Tests

- `tests/unit/audio/AudioTests.cpp` (every platform, Symbian included): the routines on hand-made cases (the scale's
  rounding, its 127 and the slip past it, the loudness's band and its least peak, resampling both ways, the mix's
  wrap and shift, the table's ends and lines, the 32-bit product); the sounds read, refused, missing; the original
  style's buffers byte for byte on sounds the tests write (the opening's silence and the four silent buffers, a buffer
  only when one was played, the engine at its recording, resampled and scaled by the rpm with its place kept, the
  change below 5, the silent buffer at rpm 0 and the old sound after it; the warnings' order and places; the queue's
  waits, shift, once a buffer, at most 6, nothing while off; the clock stopped, the player not placed, the pause, the
  player out; no output); the modern style's samples (silent until the flight flies, the engine at its pitch and
  volume once they settle, the reading between samples in each way, the queue's waits, the sum under full scale, the
  sound key's cycle); the flight's state and requests read from a world in order, the requests lost, each style's
  output started, the pause; the sound recorded (both sample formats, the volume, full
  scale, silence, its room, the pause) and a WAV's head.
- `tests/unit/audio/SoundGameTests.cpp` (the desktop with `REBORN_GAME_DIR`): the 16 sounds of SCE 1.5 read with their
  peaks in 51..61, `snd08.snd` missing; the engine's tables rising; the original style's buffers of the game's engine at
  idle, military power and with the afterburner equal to its recording resampled and scaled by the tables; the weapons',
  the decoy's and the hits' sounds (10 to 16) in both styles, quieter by a shift.
- `tests/unit/fsimcode/SoundOriginalTests.cpp` (Windows x86 with the game): the mix (20,000 random calls), the
  resampling (20,000), the scale (30,000 gains, their limits too), the loudness (20,000 sounds) and the table's lookup
  (200,000) against the original's own routines.
- The independence tests `app-window-independence-sound-original`, `-sound-modern`, `-sound-off`.
