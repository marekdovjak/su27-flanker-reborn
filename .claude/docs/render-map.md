# The map from above

## Overview

The library `render_map`: the whole theatre's ground seen straight down, for the mission editor (`mission-editor.md`).
It is made of the same blocks as the ground of the flight, so what is placed on it stands there in the flight. Made once
in the memory, drawn as often as wanted, with perspective or without.

## Scope

Owns: `src/render/map/`. Does not own: the map's blocks (`map.md`), their triangles (`scene.md` "The ground's meshes"),
the camera that says where a place is seen and what is drawn over the ground (`mission-editor.md`), the modern
renderer's ground of a flight (`render-modern.md`), the original's own map F10 (`scene.md`).

## Key Files

- `src/render/map/MapGround.h`, `src/render/map/MapGround.cpp` — the mesh (`makeMapMesh`) and its drawing (`MapGround`).
- `src/render/map/CMakeLists.txt` — the library.
- `tests/gl/MapGroundTests.cpp` — a mesh written there drawn and read back where the editor's camera says.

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

## Tests

`editor's map: ...` in `reborn_gl_tests` (GL 3.3 and ES 2.0): the sea, the land's edge, a hill's top and the lower
slope around it at the pixels the editor's camera gives, both views.
