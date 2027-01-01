# The program's own elements

## Overview

The buttons, choices, switches, sliders, numbers, lists and fields of text of the menu and the editor, their letters
and their drawing. Written for this project, nothing downloaded (`decisions.md` 2026-12-26). Built: everything the
menu needs.

## Scope

Owns: the libraries `ui` and `render_ui`. Does not own: the pages made of them (`menu.md`), the touch controls of a
flight, which have their own shapes and letters (`touch.md`), typed text and the clipboard as the system gives them
(`platform.md` "Typed text"), the GL layer (`render-gl.md`).

## Key Files

- `src/ui/` — the library `ui`: portable, no GL, no window, no game. `src/ui/Ui.h`, `src/ui/Ui.cpp`: the elements and
  the page; `src/ui/Canvas.h`, `src/ui/Canvas.cpp`: what a page draws; `src/ui/Font.h`, `src/ui/Font.cpp`: the
  letters' strokes, widths and lines; `src/ui/TextArea.h`, `src/ui/TextArea.cpp`: the typing and the field of many lines; `src/ui/GlyphAtlas.h`, `src/ui/GlyphAtlas.cpp`: the letters' picture.
- `src/app/PageInput.h`, `src/app/PageInput.cpp` — the window's events and the gamepad as a page's input, for the menu's
  window and for the page over a flight (`menu.md` "The settings in a flight"); `tests/unit/app/PageInputTests.cpp` its tests.
- `src/render/ui/` — the library `render_ui`: `src/render/ui/UiPainter.h`, `src/render/ui/UiPainter.cpp`.
- `tests/unit/ui/` — the letters and every element by scripted input; every platform, Symbian too.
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
| Scroll | the wheel, the bar | a drag; it runs on | Page Up and Down, Home, End; in a long text the arrows | the cross, the left stick; the shoulders by a page |
| Back | the page's button | the page's button | Escape | the right button |

- **Everything by fingers, without a keyboard**: no page has anything only under the right button, only for a pointer at
  rest, or only on the numpad and the F-keys.
- A finger that moved a little scrolls and presses nothing. A mouse's drag scrolls only by the bar.
- A list moved for a row (`show`, the keys) begins with a whole row, also at its end; the wheel and a finger leave it
  where they do.
- The element the keys act on is marked only after a key or a pad was used.

## Numbers and times

- **A number** (`Ui::stepper`) lies between − and +. Held down it goes on after 0.4 s, 14 times a second, after 1.5 s
  twice as fast, after 3 s about 70 times a second. The arrows left and right are − and +.
- **A number of many steps** (`Ui::number`) is the same until it is taken in hand, by a press on it or by Enter: − and +
  then go by the page's larger step (`NumberResult::large`; held, 6 times a second), and digits write it, a minus too where it may
  be below zero. What is written counts at Enter, at − or + and when the person goes elsewhere, held to the lowest and the
  highest the page gives; Backspace drops a digit, Escape lets the number go as it was, another press lets it go. A
  finger takes it without the system's keyboard coming up.
- **A time of day** (`Ui::clock`, Marek, 2026-12-26: eight hours by the minute took too long) is the same, and its
  hours, minutes and seconds are taken in hand one by one, by a press on them or by Enter: − and + then go by that one
  (the hours held go on 6 times a second). With none in hand they go by the step the page gives.
- **Typed**, with a part in hand: two digits write it and go on to the next (`2030` after a press on the hours); a digit
  that can only be the last one goes on at once, a colon after a single one too. A digit alone counts when the person
  goes elsewhere. What no clock has (`29`) is not taken. Backspace drops the digit, Escape lets the part go. A finger
  takes a part without the system's keyboard coming up.
- A list's row chosen by a press; pressed twice or by Enter it is done what the row is for.
- A field of one line come to by a key has all its text selected; pressed, the cursor goes under the pointer. A text that does not
  fit whole is refused whole, so no letter is ever cut in half.

## What a page draws in a box of its own

- **A box that scrolls** (`Ui::beginScroll`, `Ui::endScroll`): the page draws between the two, cut at the box; the bar,
  the wheel, a finger and the keys as of a long text.
- **A box of elements that scrolls** (`Ui::beginElements`, ended by `endScroll`; at most one on a page): the keys go from
  element to element and the box follows them; an element is pressed only where it is seen. A finger put on one scrolls the
  page as soon as it goes up or down; a slider is moved by a finger that goes along it, or by a tap.
- **What is turned** (`Ui::turntable`): a drag gives points across and down, the wheel notches; the page keeps the angles
  and draws the thing. The keys pass it by until Enter takes it in hand; then the arrows turn it, Page Up and Page Down
  go nearer and farther, Enter and Escape let it go. What lies on it is named before it, since the first element
  that takes an input has it.

## Fields of text

`Ui::field` has one line, `Ui::textArea` many (`src/ui/TextArea.*`; the typing itself, `EditedText`, is the same for
both). The text is the page's own array; the lines are found anew each time, broken at the words, so nothing is kept
beside it. Typed text and the clipboard's come as `Text`, the keys as they are.

| | Keys | Mouse | Finger |
|---|---|---|---|
| The cursor | the arrows (up and down keep the column), Home and End of the line, Page Up and Down | a press | a tap |
| Select | Shift with them, Ctrl+A | a drag, two presses take a word | held still it takes a word, moved on the selection goes with it; two taps |
| Scroll | with the cursor | the wheel, the bar | a drag |
| Copy, cut, paste | Ctrl+C, X, V (Cmd on a Mac) | the keys | the row of buttons above the text: ALL, COPY, CUT, PASTE, DONE |

- **The table is `textArea`'s.** A field of one line has its keys, but Home and End go to the ends of the text and up
  and down leave it; a drag selects in it, a finger's too, two presses take no word, and it has no row of buttons.
- A long text come to has nothing selected: one letter would replace all of it. Enter breaks a line; the arrows stay
  in it at its ends; Tab and Escape leave it.
- What belongs to a field and has to stay in sight with it, a box's buttons, is told by `Ui::keepWithField` after the
  field: the system then moves the picture so that this is above its keyboard too.
- The system's keyboard is told the cursor's line, not the whole field, so it moves the picture only as far as needed;
  typed into by a finger, the text is scrolled so that the cursor stays in the window's upper half, and nothing moves.
- The system's keyboard closed by the person (Android's "back", the iPad's key for it) lets the field go
  (`Ui::leaveField`), as Escape does: a field still typed into would have the keyboard opened again.
- PASTE asks the program for the clipboard (`takePaste`), which only it can read.
- What is copied has room for 16,383 bytes; more is not copied, and not cut.
- There is no undo.

## The layout and the display

A page is laid out in points within what the system leaves free at the edges. `setArea` takes the layout's least size
and its usual one: a window too small for the least makes everything smaller, a window larger than the usual gets both
more room and larger elements. On a tablet with room for the least size (the menu's is 1000 x 680
points) a point is never less than the display's own, so a finger's size (`Ui::kFinger`) holds.

**Larger letters** (`setLargeLetters`; Marek, 2026-12-29: the displays of the phones with Symbian are tiny): the boxes
stay, the letters in them grow, the small ones the most (`Ui::letters`), about the line's middle. A page goes on giving the usual sizes; one that measures a text itself
asks `letters` and `lines`. A choice's parts are then as wide as their words need, not all the same. The menu turns it
on by a fact of the device (`menu.md` "The phone"); nothing else has it.

## The letters

Drawn for this project as strokes of one width on a grid, with round bends (a curve from point to point), not taken from
any font: ASCII, the Latin letters with their accents (a letter and its accent are put together), some signs. Digits
are all as wide. A letter without a drawing is an empty box; a byte that is no UTF-8 gives one box and the reading goes
on. Three weights differ by the stroke's width only.

Each letter is drawn once at the size it is shown, at four places within a pixel, into a picture of one channel by the
distance from its strokes: sharp at any scale of the display. The picture full, what waits is drawn, the picture
begins anew.

## What is drawn

`Canvas` keeps five kinds of shapes in the window's pixels, in their order: a box (round corners, a border inside its
edge, a gradient from top to bottom or from left to right), sloping ground under a line, a letter, a line of any
slope with round ends, a triangle (its edges not smoothed: a line goes over them; the clip only leaves out one that
lies wholly outside). A line's middle is cut to the clip, half its width may stand over it. The others have their clip, cut on the processor,
so a page is one kind of vertex and a draw for every few hundred shapes. A gradient has a noise of half a step of colour
in place of stripes, and a little more of its alpha (some GPUs round the product under it before they add). What lies wholly outside the clip takes no
room.

`UiPainter` draws them into the framebuffer bound, over what it holds, and leaves GL's state as the renderers do
(`render-gl.md`).

## Tests

`ui letters: ...` and `ui: ...` in `reborn_unit_tests`, `ui painter: ...` in `reborn_gl_tests`. With the environment's
`REBORN_UI_PICTURES` (a folder) the second writes a page with every element as a BMP, for a look.
