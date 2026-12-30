# The first version's video and the readme's pictures

## Overview

The video of R1 (`.claude/plans/roadmap-plan.md` "R1's video"): the same flight in classic flat and in the modern
picture, compared. Here: the list of what is better than the original, each line with where it is measured or checked,
and what a flight of the video may be cut from. The flight is not chosen yet; the video's own script is **planned**.

## Scope

Owns: the list (`README.md` "What is better than the original" is its short form for a player) and its proofs, the
rules of a flight shown in the video, the readme's pictures and how each is made. Does not own: the facts themselves (the docs named in the table), the plan's
steps (`roadmap-plan.md`), the samples and the flights' other pictures made from the game's files (never in the
repository).

## Key Files

- `tools/video/VideoEncode.cpp`, `tools/video/CMakeLists.txt` — `video-encode` ("The encoder").
- `tests/tools/VideoEncodeTest.cmake` — its test on a flight's own video.
- `docs/pictures/` — the readme's pictures ("The readme's pictures").

The pictures and the sound themselves: `src/app/FlightVideo.*` (`app.md` "The flight's video").

## What is better than the original

The original: Su-27 Flanker SCE 1.5 with its software driver, which classic flat shows as it was (F12). A line stands
here only while its proof holds; the defaults are the settings' (`app.md` "The settings").

| Line | The original | This program's modern picture | Measured or checked |
|---|---|---|---|
| Resolution, the window's shape | 640 x 480 | the window's own size, any shape | `render-modern.md` "The camera", "The overlay" |
| The cockpit in a wide window | 4:3 | its side pictures beside the panel (to 8:3 straight ahead), the world beyond | `render-modern.md` "The cockpit's sides" |
| Smooth motion | at most 32 pictures a second (the first pacing level 31 ms, `sim.md` "The time loop"); the world itself moves 16 times a second | a picture at each refresh, each at its own moment by prediction, no delay added | `verification.md` "Performance": the camera's turn uneven by 0.014 degrees a refresh at 60 Hz against 0.128 without it; 144 Hz held fullscreen at 2560 x 1440 |
| Edges, what hides what | hard edges; the farthest drawn first | 4 samples; a depth buffer | `render-modern.md` "The objects", "Drawing and capturing" |
| The ground's distance | its detail by the altitude, 8 to 24 km | 64 times that, at most 380 km | `render-modern.md` "The ground" |
| The objects' distance and detail | by the kind | 8 times each | `render-modern.md` "The objects" |
| The sky | bands of two mixed colours | a continuous gradient of the same colours | `render-modern.md` "The backdrop" |
| The HUD, the needles, the texts | pixels of 640 x 480 | vectors and traced glyphs at the window's resolution | `render-modern.md` "The overlay" |
| The mirrors | drawn, in the frame's pixels | drawn at the window's resolution | `render-modern.md` "The overlay", `scene.md` "The mirrors" |
| The outside view | the numpad, in steps | the numpad followed evenly at each refresh, the mouse and touch too | `scene.md` "The numpad's steps followed" (a held key's speed even within 1 % in the window at 60 Hz, measured 2026-12-25), "Without a numpad", "The outside view by the mouse and touch" |
| The sound | 11,025 Hz, 8 bits, buffers of 372 ms | the device's rate, floating point, 40 ms ahead | `audio.md` "The original style", "The modern style" |
| The system | Windows of its time | Windows 11, 64 bits, no emulator and no change of the game's files | `build.md` "The package" |
| The joystick | the system's first | the same controls through SDL, pulled out and back in during a flight | `platform.md` "The joystick" (tried with one stick) |
| The original's picture | - | classic flat and classic smooth at F12, during a flight | `verification.md` "The reference frames": classic flat's 3D world the same pixel for pixel in every reference frame |
| Open source | - | MIT | `LICENSE` |

What must be said beside the first video (0.1.0): no menu, no mission editor, no network game yet. In 0.4.0 only the
debriefing's screen and the models and the encyclopedia of the original's editor are missing; the debriefing's screen
and the encyclopedia are built since.

The limits of the proofs: the 144 Hz was measured on the desktop PC (`verification.md`). On the notebook (2026-12-25,
Intel Iris Xe, `AEROS_D`'s first minute, fullscreen at 3072 x 1920 and 60 Hz, the defaults, other programs running):
59.4 pictures a second, the graphics' part 7.0 ms on average and 10.0 at the 99th percentile; 34 of 3,448 refreshes
missed at 8 moments, 24 of them in one stop of 0.4 s, whose cause is not known (the program's own work at those
moments was at most 7 ms). So the video's words are "at every refresh", not "never a refresh missed".

## A flight shown in the video

- A track is flown the same whatever view is laid over it (`sim.md` "A track played"). Once a view key is given, the
  track's own view keys are left out from there on, so a cut that wants them back plays the track again.
- `--keys` is refused with a track. Over a track: `--view` from its start (without the cockpit), or in the window
  `--press` (F1, F2, F3, F6, the numpad: `num4`, `num6`, `num8`, `num2`, `numstar` nearer, `numslash` farther) and
  `--mouse` at a picture's number.
- A pressed key turns the outside view one step; held longer it repeats as the keyboard does and turns quickly (1.5 s:
  more than half a turn). A slow even turn is short presses one after another, about 0.3 s apart
  (`num6@43s,num6@43.3s,...`): in modern the camera follows them evenly, classic shows its steps. F2 pressed in the
  outside view goes to the next aircraft; F1 first, then F2, returns to it.
- A track's own turns of the outside view are such taps too, 5 to 7 a second, and the usual easing (60 ms) stands still
  between them: a stop at each. `--outside-ease 300` makes one motion of them. The modern camera is then about 0.6 s
  behind the classic one, so in a shot with both pictures the classic flight gets its scripted taps 0.6 s later.
- `--side-marks colours`: blue and red in place of the countries' flags (`scene.md` "The sides' markings").
- `--watch-incoming` with F5 or F7: a missile fired at the player followed on its way (`app.md`). From outside it is not
  seen: its motor has burnt out long before, so it leaves no smoke, and a 5 m body is a pixel or two at a kilometre.
- `--side-names plain`: friend and enemy on the pages in place of the countries' names (`app.md`); the game's own titles
  of missions and recordings that name a place stay off the picture by the script's choice of what it scrolls to.
- Modern draws the same flight in a wider window, so a line moved across the two compares the same place only where
  both have the same scale: classic flat's picture at the window's height, in its middle.
- The brake parachute has no sound (`snd08.snd` is not in SCE 1.5) and the sound is the same in every view
  (`audio.md`), so nothing more is heard outside than in the cockpit.
- A story comes before the single fine shots (Marek, 2026-12-25): what is fired or hit has to be led up to, and other
  aircraft than the Su-27 are to be seen. `T_DSHIP` has all of it in one flight, by its own views: the A-50 destroyed at
  7:26, the ships hit from 8:32 to 8:55, MiG-27 from 10:52 (one by the player's missile 12:11, one by the gun 12:42),
  the landing at 24:14 with both brake parachutes. Nothing is fired at the player in it, so no lock or launch warning
  sounds. Its own views change often (at 7:04 or 11:43, say), which is a cut inside a shot: a shot goes between two of
  them or has a view of its own (`f1` first, then `f2`).
- Not to be used: `AIRSHOW2`'s touch-and-go at 2:43 (the gear comes down only as the aircraft touches and its tail
  hangs at the runway: so in the flight itself), which looks like a fault.
- The top mirror is seen in F1 only with the view turned up a step (`num8`); the side ones straight ahead too.

## The encoder

`video-encode <out.mp4> <pictures> <sound.wav> <kbit/s>` (`tools/video`, Windows alone): the two files of `app.md` "The
flight's video" into an MP4 with H.264 (High profile, BT.709, 100 to 200,000 kbit/s) and AAC (stereo of the one channel,
192 kbit/s), by the encoders of Windows itself (Media Foundation): nothing to install. The size must be even; the
sound 44,100 or 48,000 a second (the modern style). It prints the pictures and the seconds of both.

- The index (`moov`) is at the file's end: asking Media Foundation for it at the start failed here (access denied at the
  end of the writing). Players and YouTube take it so.
- **Measured** 2026-12-25 (this PC): 214 s of 640 x 360 at 10 a second and 650 kbit/s, 22.5 MB; read back by Media
  Foundation's own decoder: the same pictures at the cuts, the sound's length the pictures' within 0.02 s.
- **Large pictures go through no file**: 2560 x 1440 at 60 a second is 0.9 GB a second, a whole video over 250 GB. Both
  programs read and write their pictures from the start to the end alone, so a named pipe (`\\.\pipe\...`) stands in for
  the file: `reborn --video <pipe>`, a script that puts the two pictures together, `video-encode <mp4> <pipe>`. The
  sound is read whole first, so it is written beforehand. Measured 2026-12-25 (this PC): 14 s with a moving line in 32 s,
  49 MB at 30,000 kbit/s.
- `ctest`: `video-encode-flight`, on what `app-window-independence-video` wrote.

## The menu and the pages filmed

`menu.md` "A script filmed" gives the pictures of the menu, the editor and the pages over a flight, with a pointer. A
piece of a video is one run each: `reborn --menu-script` with `film`, or `reborn --mission ... --controls-from <trace>
--seed <n> --video ... --graphics-script ... --press escape@<picture>`. The flight of all the pieces is one trace, so
they agree; a flight started from a filmed menu takes `--controls-from`, `--keys` and `--seed` too, for a debriefing of
the same flight. The pieces of one size and rate are joined by their pictures' bytes; the clicks are put to the sound
from `.heard`.

## The readme's pictures

`README.md` and the project's page (`website.md`) show this program's own pictures of flights from the player's copy
of the game, the only such pictures in the repository (Marek, `decisions.md`): the modern picture from outside, never
the original's look or a frame of the original. For Windows and the Mac without the touch controls, for an iPad and an
iPhone with them (since 0.5.0 the two `ipad-*` are on the page alone and `iphone-turn` is shown nowhere: the readme speaks
of Windows and the Mac only, `decisions.md`). All are drawn on Windows in a hidden window, whose pixel is one point, so the controls lie as on a
device of that size without its safe edges:

`reborn --game <folder> <flight> --steps <n> --mouse <script> --size <size> --touch on|off --view outside
--side-marks colours --hidden-window --display-clock 30 --sound off --capture <file>`, the BMP then saved as a PNG.

| Picture | Flight | Steps | `--mouse` | Size |
|---|---|---|---|---|
| `over-the-land` | `--play SWEEP1.TRK` | 470 | `pinch@100=185,drag@130=-250/-30` | 1600x900 |
| `over-the-town` | `--play GATTACK1.TRK` | 660 | `pinch@100=170,drag@130=-150/-20` | 1600x900 |
| `over-the-base` | `--play CAS_1.TRK` | 760 | `pinch@100=165,drag@130=220/10` | 1600x900 |
| `on-the-runway` | `--mission T_CAS_1.MIS` | 260 | `pinch@60=175,drag@90=-300/-60` | 1600x900 |
| `at-dawn` | `--mission S_LEAD_1.MIS` | 150 | `pinch@30=165,drag@50=-300/-60` | 1600x900 |
| `ipad-turn` | `--mission T_FREEF.MIS` | 240 | `pinch@60=120,drag@90=-300/20,touch@180=stick/44/21+400` | 1376x1032 |
| `ipad-runway` | `--mission AIR1.MIS` | 260 | `pinch@60=120,drag@90=-280/-45` | 1376x1032 |
| `iphone-turn` | `--mission T_FREEF.MIS` | 240 | `pinch@60=130,drag@90=170/15,touch@190=stick/-35/21+400` | 932x430 |

`menu` is the start menu before any flight: `reborn --game <folder> --user <an empty folder> --hidden-window
--menu-script <file>`, the script's lines `wait`, `live 14:00`, `shot 1600 900 1 mouse <file.bmp>`, `quit` (`menu.md`).
Its aircraft has no country's marking (`menu.md` "The live background").

`editor-route` and `editor-weapons` are the mission editor with a mission put together by such a script, never one of
the game's (its map stays near the Crimea, so that the map's square ends are not seen; Marek). After `tap editor` and
`tap add-flight` the lines `editor put <km north> <km east>` put the player's flight on the airfield -1.2 -1.2 and its
route over 30 -8, 66 28, 48 78 and 12 52 back to the airfield; `tap defence` two of the air defence at 52 34 and 60 44,
`tap object` one at 56 38, `tap ship` two at -34 104 and -42 116, `tap aircraft` a flight from 86 64 over 62 70 to 40
100, `tap target` one at 56 39, a `tap mode-done` after each; saved as "Round trip". Then `editor press flight 1`,
`editor press flight 1.3` and the first `shot 1600 900 1 mouse <file.bmp>`; `editor look 0 3 12`, `editor put 1 4`,
`editor press flight 1`, `tap tab` (its middle one, WEAPONS) and the second. With a new version the menu's picture is
made again, for the number in its corner.
