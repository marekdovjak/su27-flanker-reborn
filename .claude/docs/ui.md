# The program's own elements

## Overview

The buttons, choices, switches, sliders, numbers, lists and fields of text of the menu and the editor, their letters
and their drawing. Written for this project, nothing downloaded (`decisions.md` 2026-12-26). Built: everything the
menu needs. **Planned**: the phone's layout and the field of many lines (`.claude/plans/m9-editor-plan.md` steps 9
and 10).

## Scope

Owns: the libraries `ui` and `render_ui`. Does not own: the pages made of them (`menu.md`), the touch controls of a
flight, which have their own shapes and letters (`touch.md`), typed text and the clipboard as the system gives them
(`platform.md` "Typed text"), the GL layer (`render-gl.md`).

## Key Files

- `src/ui/` — the library `ui`: portable, no GL, no window, no game. `src/ui/Ui.h`, `src/ui/Ui.cpp`: the elements and
  the page; `src/ui/Canvas.h`, `src/ui/Canvas.cpp`: what a page draws; `src/ui/Font.h`, `src/ui/Font.cpp`: the
  letters' strokes, widths and lines; `src/ui/GlyphAtlas.h`, `src/ui/GlyphAtlas.cpp`: the letters' picture.
- `src/render/ui/` — the library `render_ui`: `src/render/ui/UiPainter.h`, `src/render/ui/UiPainter.cpp`.
- `tests/unit/ui/` — the letters and every element by scripted input; every platform.
- `tests/gl/UiPainterTests.cpp` — the drawing read back, in GL 3.3 and OpenGL ES 2.0.

## A page

A page is a function that names its elements (`ui.button("missions", box, "MISSIONS")`) each time it is built: once for
every input and once without one to be drawn. An element says at once what the input did with it, so a page keeps no
objects of its own, only its data. What lasts from one build to the next (what is pressed, how far a list is
scrolled, where the keys are, the cursor) `Ui` keeps by the element's name; a name is therefore never the text shown.

- **One input, one element**: the first that takes it. So Escape leaves a field before it leaves the page, and
  `back()` is asked after the elements.
- **Drawn only when something changes**: an input, or `moving()` (a list running on, a number held down). Otherwise the
  program may rest.
- **A question over a page**: `enable(false)` for what lies under it.
- **The words of the page** built last are kept as text: a test reads what is shown, without a picture.

## The input

| | Mouse | Fingers | Keys | Gamepad |
|---|---|---|---|---|
| Press | let go on the element it was pressed on | the same | Enter, the space bar | the lower button |
| Move between them | - | - | the arrows, to the nearest that way; Tab | the cross, the left stick |
| Scroll | the wheel, the bar | a drag; it runs on | Page Up and Down, Home, End | the cross |
| Back | the page's button | the page's button | Escape | the right button |

- A finger that moved a little scrolls and presses nothing. A mouse's drag scrolls only by the bar.
- A list moved for a row (`show`, the keys) begins with a whole row, also at its end; the wheel and a finger leave it
  where they do.
- The element the keys act on is marked only after a key or a pad was used.
- A list's row chosen by a press; pressed twice or by Enter it is done what the row is for.
- A field come to by a key has all its text selected; pressed, the cursor goes under the pointer. A text that does not
  fit whole is refused whole, so no letter is ever cut in half.

## The layout and the display

A page is laid out in points within what the system leaves free at the edges. `setArea` takes the layout's least size
and its usual one: a window too small for the least makes everything smaller, a window larger than the usual gets both
more room and larger elements. On a tablet a point is never less than the display's own, so a finger's size
(`Ui::kFinger`) holds.

## The letters

Drawn for this project as strokes of one width on a grid, with round bends (a curve from point to point), not taken from
any font: ASCII, the Latin letters with their accents (a letter and its accent are put together), some signs. Digits
are all as wide. A letter without a drawing is an empty box; a byte that is no UTF-8 gives one box and the reading goes
on. Three weights differ by the stroke's width only.

Each letter is drawn once at the size it is shown, at four places within a pixel, into a picture of one channel by the
distance from its strokes: sharp at any scale of the display. The picture full, what waits is drawn, the picture
begins anew.

## What is drawn

`Canvas` keeps three kinds of shapes in the window's pixels, in their order: a box (round corners, a border inside its
edge, a gradient from top to bottom or from left to right), sloping ground under a line, a letter. Each has its clip, cut on the processor,
so a page is one kind of vertex and a draw for every few hundred shapes. What lies wholly outside the clip takes no
room.

`UiPainter` draws them into the framebuffer bound, over what it holds, and leaves GL's state as the renderers do
(`render-gl.md`).

## Tests

`ui letters: ...` and `ui: ...` in `reborn_unit_tests`, `ui painter: ...` in `reborn_gl_tests`. With the environment's
`REBORN_UI_PICTURES` (a folder) the second writes a page with every element as a BMP, for a look.
