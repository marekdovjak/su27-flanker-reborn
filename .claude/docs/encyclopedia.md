# The encyclopedia

## Overview

The game's objects to look at: a list in groups, the model of the one chosen turned by the mouse, fingers, keys or a
gamepad, and beside it what the player's own `TECH.DAT` says of it. Opened from the menu (ENCYCLOPEDIA) on every device
and from the mission editor (INFO in the panel of a flight, a unit or an object). Built (M9's step 18).

## Scope

Owns: the list and its page (in the library `menu`), the reader of `TECH.DAT` (in `data`), the library `render_model`,
what the application does for the page. Does not own: the menu around it (`menu.md`), the editor's panel
(`mission-editor.md`), the object kinds' names in `SU27.EXE` (`editor.md` "The units and the objects"), the models'
format (`models.md`), their drawing in a flight (`render-modern.md`), the elements the page is made of (`ui.md`).

## Key Files

- `src/data/TechTexts.h`, `src/data/TechTexts.cpp` — `TECH.DAT` read: "The texts".
- `src/menu/Encyclopedia.h`, `src/menu/Encyclopedia.cpp` — "The list".
- `src/menu/EncyclopediaPage.h`, `src/menu/EncyclopediaPage.cpp` — "The page".
- `src/render/model/` — the library `render_model`, one model's picture (`src/render/model/ModelPicture.h`): "The
  picture".
- `src/app/EncyclopediaView.h`, `src/app/EncyclopediaView.cpp` — the player's files read on a thread, the model drawn
  into the page, two fingers on it.
- `src/app/GameModels.h`, `src/app/GameModels.cpp` — every kind's model with the tables it is drawn with.
- `src/app/NoonLight.h`, `src/app/NoonLight.cpp` — the game's colours at noon, for the models and the editor's map.
- `tests/unit/data/TechTextsTests.cpp`, `tests/unit/menu/EncyclopediaTests.cpp`, `tests/gl/ModelPictureTests.cpp` —
  "Tests".

## The texts

`TECH.DAT` lies in the game's folder; nothing of it is in this repository. It is text in the game's letters (Windows'
Western code page, `mission.md`), its lines ended by CR LF (**read** from the player's file):

- `# <kind> <title>` begins an entry, the kind a decimal number of `SHPLIB.LBB`'s object kinds. The lines up to the next
  such one are its text.
- **A line** has two columns with a tab between them: what it is about and the value. A line without a tab is one text;
  one that begins with a blank belongs to the line above it.
- The game's file has 144 entries, each of another kind. Nine of them (the kinds 152 to 160, cars and trucks) are a
  title without a text.

The reader copies nothing: its views go into the file's bytes. Whatever the bytes are, it takes what makes sense: an
entry of no kind and a second one of the same kind are left out and counted, a file cut short ends with the entry it
was cut in. Without the file, or with one that has no entry, the models are shown and the page says where the texts
are read from.

## The list

Made of `TECH.DAT`'s titles, the names and the encyclopedia's part of `SU27.EXE` (`editor.md`) and the kinds whose model
has a face to look at.

- **In it**: every kind with a text, and every other that has a name in `SU27.EXE` and something to be seen: the
  bridges, the docks, the houses, the trains, which the original's encyclopedia does not show. They stand on the map and
  the editor puts them there, so its INFO has a page for each.
- **Not in it**: the names of no thing (`unknown ...`, `destroyed object`, `shell`), what has no model, a model without a
  face (the runway, 328) and one too small to have a shape (239).
- **The groups**: aircraft, air defence with the radars, ships, vehicles with the trains, weapons with what else an
  aircraft carries, buildings. By `SU27.EXE`'s part byte; what the original does not show by a table of kinds
  (`kOthers`), the rest are buildings.
- **One line for one thing**: kinds of the same title or the same name in a group are versions of it ("x 29" of the
  Su-27: itself, the display one twice and the regiment's 26 paints), gone through by − and +. A version without a text
  of its own has the thing's.
- **Without `SU27.EXE`** what has a text is in one group, OBJECTS, and the page opens at it; the groups are not offered.
- By the title, A to Z in any case of letters. The search goes through every group, the versions' names too.

## The page

`EncyclopediaPage` (inside `Menu`, `MenuPage::Encyclopedia`): the list at the left, the model in the middle, the text at
the right, its two columns as wide as the words need. It says which model is seen where and from where (`ModelShown`)
and draws none.

- **Turned** by a drag over the middle: what is near goes with the pointer. Nearer and farther: the wheel, two fingers,
  − and +. The keys: Enter takes the model in hand, then the arrows turn it and Page Up and Page Down go nearer and
  farther, Enter or Escape lets it go; so the arrows still go between the elements. A gamepad: the right stick turns it,
  the triggers go nearer and farther, at once. No numpad and no F key.
- RESET gives the first look, which another object has too; another version keeps the look.
- **From the editor** (`Menu::openEncyclopedia`): at that object, in its group, and the way back is EDITOR (also Escape):
  the editor stays open under it, so the same thing is selected and the map where it was; the work not saved is
  written as before a flight. A kind the list does not have is said.
- **On a phone** the list is alone; a line touched opens the object's own page, the model beside its text. There is no
  search there (the missions' list has one).
- The background is the page's own quiet one: the menu's live scene is not drawn under a model.

## The picture

`ModelPicture` draws one kind with the modern renderer's `ModernObjects` and `ObjectPainter` (`render-modern.md`), used
as they are: the finest level of detail, the parts as they stand at rest, no shadow, no ground.

- **Its place**: turned around the middle of the box its faces lie in. The sphere around that middle fits the room, so
  the whole of it is seen at every angle and its size does not change while it is turned. Nearer is a longer lens, not a
  nearer camera, so no face is ever cut by the camera. What is larger than its room then is cut at the column between
  the two panels, not at the room.
- **Its light**: from the viewer's upper left, going round with the camera, so the side looked at is never dark. It is
  weaker than a flight's noon, in which a white aircraft has one white without a shape. The colours are noon's.
- **Between the page's two layers**: the background, then the model with a depth of its own, then all the page's words
  and buttons (`ModelShown::under`).
- **Read** when the page is opened first, on a thread; the page says so meanwhile. A flight gives all of it back; the
  next look at the page reads it again.
- **On Symbian** the model is drawn by classic flat in the same place, from the same side and by the same light:
  `player.md` "The menu".
- `SHPLIB.LBB` that cannot be read leaves the texts, with the reason in the model's place.

## Tests

- `tech texts: ...`: files written there, whole, cut at every byte, damaged; the player's own: every entry read, none
  left out.
- `encyclopedia: ...`: the groups, the versions, both files missing or damaged, the search, the look, both ways in and
  back, the page inside its window at eight sizes and on two phones; with the game's files every text and everything the
  editor offers has its place.
- `model's picture: ...` in `reborn_gl_tests`, in GL 3.3 and OpenGL ES 2.0: every kind drawn at several angles, none
  empty, cut or outside its room (thirteen kinds have a model that draws nothing: listed there, none of them in the
  list); a made model turned the right way, in the middle, nearer.
- `app-window-menu` and `app-window-editor`: the way from the first page and from a flight's and a unit's panel, and back
  to the same picture with the mission's bytes unchanged.
