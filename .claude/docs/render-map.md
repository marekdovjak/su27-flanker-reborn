# The map from above

## Overview

The library `render_map`: the whole theatre's ground seen straight down, for the mission editor (`mission-editor.md`).
It is made of the same blocks as the ground of the flight, so what is placed on it stands there in the flight. Made once
in the memory, drawn as often as wanted, with perspective or without. While the map is near, the map's own objects (the
houses, trees, masts, bridges and runways its cells hold) stand on it as in the flight.

## Scope

Owns: `src/render/map/`. Does not own: the map's blocks (`map.md`), their triangles (`scene.md` "The ground's meshes"),
the camera that says where a place is seen and what is drawn over the ground (`mission-editor.md`), the modern
renderer's ground and objects of a flight (`render-modern.md`), the models (`models.md`), the original's own map F10
(`scene.md`).

## Key Files

- `src/render/map/MapGround.h`, `src/render/map/MapGround.cpp` — the mesh (`makeMapMesh`) and its drawing (`MapGround`).
- `src/render/map/MapObjectSet.h`, `src/render/map/MapObjectSet.cpp` — the map's objects and their shapes read
  (`makeMapObjects`), a cell of them made into a mesh (`makeMapCell`); no GL.
- `src/render/map/MapObjects.h`, `src/render/map/MapObjects.cpp` — the objects' drawing (`MapObjects`).
- `src/render/map/MapLight.h` — where the map's light comes from, the ground's and the objects'.
- `src/render/map/CMakeLists.txt` — the library.
- `tests/gl/MapGroundTests.cpp`, `tests/gl/MapObjectsTests.cpp` — "Tests".

## The mesh

- **Every region of the map** that has a block, made by `scene`'s `GroundChunkBuilder`: the tiles' polygons at sea
  level in their layers' order, the hills' near faces with their skirts. No GL: a thread makes it with files of its own.
- **The land** is what the tiles' polygons leave: the game shows its lowest ground band there, and its polygons paint
  the sea, the lakes and the roads over it. So a square of that band's colour lies under each region, all of them
  before the polygons, which may reach over their region's edge. Past the regions is the sea, as in the simulation.
- **The colours** are the game's own at noon (`sim::paletteAt`), two colours of a pattern mixed. A hill is lit from the
  north-west, as maps are drawn, so that it is not taken for a hollow.
- **Faces in almost one plane** (`scene.md`): the file's order, each layer lowered a little, so the same is seen from
  every height and the face on top is the simulation's.
- **North is up, east is right: the simulation's x is north, its z is east** (**verified** 2026-12-26: the HUD's tape
  shows 0 for a nose along x and 90 along z; the coasts are Crimea's as they are, Kerch to the east). Taken the other
  way round the map is a mirror's picture, which still looks like a coast.

## The drawing

`MapView` is the place under the middle, the metres a pixel is wide at sea level, the camera's height (0: without
perspective) and where on the target the middle lies (the page has a panel at its side). What is at sea level is drawn
without the depth in its order, then the hills with it. A part outside the view is left out. OpenGL ES 2.0 is enough;
the framebuffer needs a depth.

A frame of the editor whole (the page, the map, four samples a pixel) on the notebook (Intel Iris Xe, 2026-12-26,
drawn off the window), from the whole theatre to one airfield: 1.2 to 2.7 ms at 1920 x 1080, 2.4 to 4.7 ms at
2732 x 2048. Not measured on an iPad.

## The objects

- **Which**: every entry of the map's cells the flight keeps (`data::cellObjectKept` with the setting `object-detail`)
  whose model has something to draw, at the entry's place, height and heading. The heights are the file's: nearly all
  are 0, a few bridges stand higher. The mission's own objects are the editor's marks, not these.
- **The shapes are the flight's**: `ModernObjects` is asked for each kind once, alone in a cell, by eyes over it and
  around, in the greatest detail; its draws (the parts posed, the colours resolved) become the kind's pieces. So the
  library uses `render_modern`: the parts' commands and the colours are followed in one place. The several eyes are for
  the models with sides, which show one eye only the faces of the side it is most in front of. No shadows: the roofs'
  shades and, with perspective, the walls already show the shape.
- **The light** is the ground's (north-west), the colours the game's at noon in the smooth look's shades. A pattern of
  two colours is their mix, one with clear bits is seen through by its share.
- **A piece** is one mesh of the model in one of three lists (whole faces, faces seen through, lines) with its size from
  above, half its height counted too. One smaller than two pixels is left out, one of up to four comes in by degrees.
  That is why the trees of a wood are pieces of their own: far away only the wood's ground is left.
- **A cell is one mesh**, made when it comes into view, the pieces from the largest to the smallest, so that a picture
  draws the start of each list and nothing is sorted. A picture makes only a part of the new cells, those next to the
  middle first (`draw` then says that more is to come, and the editor asks for another picture); a script's `shot` makes
  all. The cells longest out of view are given back.
- **How near**: the objects begin to appear when the picture shows less than `MapObjects::kFarthest` of ground across
  (20 km; with perspective the camera is then about as high) and are there whole from `kWhole` on. The original's editor
  shows its own below 10 km (`editor.md` "The map"). Above that nothing is made or drawn: the map costs what it did.
- **The depth is the ground's** (`MapLens`, the same for both programs), so a hill hides what is behind it. Layers over
  one plane (a runway's marks, up to 16 of them) are lifted a few centimetres each: more than a step of a 16-bit depth,
  all together under a pixel. The back faces are culled by their corners' order.
- **The cost** (the notebook above, 2026-12-26, four samples a pixel, the page not in it): the ground alone 0.4 to 1.5 ms,
  with the objects of a town at most 0.6 ms more at 1920 x 1080 and 0.4 ms at 2732 x 2048; farther than `kFarthest`
  the same as without them. A picture that makes new cells took at most 5 ms; a town was whole after 3 to 12 pictures.
  The loading's thread makes the objects in about 0.1 s, the models' files not counted. Not measured on an iPad.

## Tests

`editor's map: ...` in `reborn_gl_tests` (GL 3.3 and ES 2.0): the sea, the land's edge, a hill's top and the lower
slope around it at the pixels the editor's camera gives, both views.
`map's objects: ...` there too: a box turned by its heading at the pixels the editor's camera gives, at sea level and on
a hill, its front seen only with perspective; the small left out, the far not drawn, one in a hill hidden; the new cells
a few at a time. With the game's files: the objects of five regions are exactly those `ModernObjects` draws there from
above, at the lowest and the highest detail, and each kind's corners are those the flight shows from around it.
