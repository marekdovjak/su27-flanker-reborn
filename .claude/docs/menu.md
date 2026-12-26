# The start menu

## Overview

What a player sees before and after a flight: the missions and the recordings to choose from, the settings
(`.claude/plans/m9-editor-plan.md`). Built: the list's data, without a window: the files found, each file's line, what
is shown and in which order. **Planned**: the pages (made of the elements of `ui.md`) and the program starting in the menu; until
then the program starts as `app.md` "The start" says.

## Scope

Owns: the library `menu` and the missions' folders read for it. Does not own: a mission's line made from its file's
bytes (`mission.md` "A mission's line in a list"), the settings file and how one setting is written (`app.md` "The
settings"), the start without a menu (`app.md` "The start"), typed text and the clipboard (`platform.md` "Typed text"),
the elements and their letters (`ui.md`).

## Key Files

- `src/menu/` — the library `menu`: portable, no files, no window. `src/menu/MissionList.h`,
  `src/menu/MissionList.cpp`: the list of missions and recordings.
- `src/app/MissionFolders.h`, `src/app/MissionFolders.cpp` — the folders walked and the files read for the list.
- `tests/unit/menu/MissionListTests.cpp` — the list on made entries; every platform.
- `tests/gl/MissionFoldersTests.cpp` — the folders on made files, and the game's own with the time they take (in
  `reborn_gl_tests`, which has the application's sources and the platform).

## The list of missions

- **Where the files come from**: every folder of the game's folder, and `missions` and `tracks` in the user's
  (`platform.md` "The user's folder"). `*.MIS` is a mission, `*.TRK` a recording, in any case of letters. The
  user's are found first, so that a list that is full still has them; what did not fit is counted, never silent.
  Folders are followed eight deep.
- **An entry** is named for good by its place (the game's folder or the player's) and its path within it: so the
  mission flown last is found again wherever the folders lie on the disk.
- **Two passes**: the names at once, then each file's line, as many as fit into the time given: a part between two
  pictures, so the start waits for nothing. Until its line is read a mission is shown by its file's name, as is one
  without a title.
- **A damaged file stays in the list** with its reason; it cannot be flown. A file that cannot be read is one of them.
- **What is shown**: missions or recordings; all, the game's training missions (the original names them `T_*`), the
  game's others, the player's; the words searched for, each in the title or the path, A to Z in any case. The order:
  the title, the time of day or the folder; equal ones by the place and the path, so that the order is always the
  same.
- **The briefing** is not kept: it is read from the file when it is shown (`missionBriefingText`).

## Tests

`mission list: ...` in `reborn_unit_tests`, `missions' folders: ...` in `reborn_gl_tests`. With `REBORN_GAME_DIR` the
second also reads the game's own folder and prints how long the finding, the reading and one showing take.
