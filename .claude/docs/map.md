# The map and the ground

## Overview

The map of the Crimea is a set of blocks, each a file `*.map` in `MAP.LBB` (and in `MAP0.LBB`, the demo tracks' map):
regions of 16 x 16 cells of 4 km with their coarse heights and sub-blocks of 4 x 4 cells with the meshes of the
ground, the polygons and points the picture draws and each cell's objects. The simulation asks the blocks directly
for the ground's height under a point and the coarse height of a region; it never asks the drawn tiles. State (M3
step 6, M4 step 4): `data` reads both levels of block whole, the cells' objects and the polygons' and points' items
included, every damaged case refused with its reason; `sim`'s `Ground` gives
the ground's height and a region's coarse height as the original computes them, the same as the original's own
routines over millions of points (Windows x86) and as the references' recorded height under the player; the classic
renderer draws the tiles' polygons, points and meshes from blocks it keeps apart from the simulation's
(`render-classic.md` "The tiles' tree", M4 step 7), the modern renderer the same blocks made into triangles at sea
level and the meshes' true heights, so the drawn ground is where the simulation's is (`scene.md` "The ground's
meshes", M5 step 5), and past the map's last regions, where the simulation's ground is the sea at 0 m, its smooth
look the sea on to the horizon (`render-modern.md` "The ground"; classic flat and the flat look the original's edge).
The cells' objects as the simulation keeps them, the mission's ground objects in their cells: `sim.md` "Ground
objects and units" (`MapCells`). The line of sight (the units' radars, `sim.md` "A sensor's search") and
a segment's hit on the ground (the AI's collision check) are built (below); the radar screen's map: `scene.md` "The radar
screen".

## Scope

Owns: the map blocks' format and names, the coordinates of blocks, the cells' objects as the files hold them, the
ground's height and the regions' coarse heights, the player's look at the ground (its facts, for the flight model). Does not own: the libraries and the lookup
of a file in them (`lbb.md`), the trace's fields (`trace.md`), the flight model that uses the height
(`flight-model.md`), the drawing of the tiles (`render-classic.md` "The world: the sky, the sun and the ground"),
the blocks a renderer keeps (`scene.md` "The picture's shared data") and the triangles made of them (`scene.md`
"The ground's meshes").

## Key Files

- `src/data/Map.h`, `src/data/Map.cpp` — the block records, a block's name and coordinates, `MapRegion`,
  `MapSubBlock`, their tiles' items (the meshes, the polygons, the points), the cells' objects (`CellObjectList`,
  `cellObjectKept`), `MapError`.
- `src/sim/Ground.h`, `src/sim/Ground.cpp` — `meshHeightAt`, `meshFaceHolds`, `segmentHitsBox`, `meshHitSegment`,
  `Ground` (the height, the coarse height, the line of sight, the blocks kept), `MapFiles` (where the blocks come
  from).
- `tests/unit/data/MapSample.h` — blocks, tiles and meshes written by the tests.
- `tests/unit/data/MapTests.cpp`, `tests/unit/sim/GroundTests.cpp` — on blocks written by the tests; every platform.
- `tests/unit/data/MapGameTests.cpp`, `tests/unit/sim/GroundGameTests.cpp` — the game's maps and the references (the
  desktop, with the game and the traces).
- `tests/unit/fsimcode/GroundOriginalTests.cpp` — against the original's own routines (Windows x86, with the game).

## Blocks and their coordinates

All of this is **read**, and **verified** 2026-12-19 on SCE 1.5's maps (every block reads, the heights agree with the
original's routines and the references).

A world position is in units of 1/32 m. Its **block coordinates** are `z >> 17` and `x >> 17` (arithmetic shifts:
one per 4 km cell), kept in 16 bits; every map function takes z before x. A block is named by its level:

| Level | What | Its coordinates rounded to | Its file |
|---|---|---|---|
| 0 | a region, 16 x 16 cells (65.5 km) | `& 0xFFF0` | `zzzxxx.map` |
| 2 | a sub-block, 4 x 4 cells (16 km) | `& 0xFFFC` | `zzzxxxs.map` |
| 4 | a cell (4 km), kept in its sub-block | itself | its sub-block's |

`zzz` and `xxx` are the block coordinates `>> 4` (logical, in 16 bits) in three lower-case hexadecimal digits, `s`
the sub-block in its region, `(x & 0xC) | (z & 0xC) >> 2`. A block's **centre** is its rounded coordinate
sign-extended, `<< 17` (in 32 bits), plus half its size (`0x10000`, `0x40000`, `0x100000` for the levels 4, 2, 0).

The original keeps the blocks it read in a cache (up to 1,200, the least used dropped first); a block it does not
find in the library is absent: no heights, no ground. Which blocks are kept never changes a height; `Ground` keeps a
few of each level the same way. SCE 1.5's two maps have the same 677 names: 152 regions, 9 of them with heights, and
525 sub-blocks; 131 files differ between them (**verified** 2026-12-19).

## The format

Little-endian. A block's file is read by its level from its first byte; what an object holds of another class follows
as a **record**: a 16-bit length (the class number and the body; 0: absent, nothing follows), the class number (16
bits), the body. The original checks that a record read exactly its length (else its fatal error 5).

| Class | What |
|---|---|
| `0x2003` | a tile: a list of items |
| `0x2004` | a cell's objects: the buildings and units placed in the cell ("The cells' objects") |
| `0x2005` | a polygon item: style, a word, a detail size, the count of points, the points (z, x: 16 bits each) |
| `0x2006` | a mesh item: the ground's faces (below) |
| `0x200E` | a points item: a colour (8 bits), the count of points, the points |

A **region**'s file: its flags (16 bits); when bit 0 is set, its coarse heights (0x222 bytes: a word read by nothing,
the 16 quarters of 16 km by `(x & 0xC) | (z & 0xC) >> 2`, the 256 cells by `(x & 0xF) << 4 | (z & 0xF)`, all 16-bit
metres); its tile as a record. A **sub-block**'s file: a 16-bit word (0 in every file, read and never used), its tile
as a record, then its 16 cells by `(x & 3) << 2 | (z & 3)`, each a tile and the cell's objects as records.

A **tile**'s body: the count of items (16 bits), the items' lengths added up (16 bits: the original sizes its copy
by it), then each item as a record whose class is one of the three items. The original copies the items as they lie
(in memory each item starts with its class's vtable in place of the class number).

A **mesh** item, its offsets counted from the item's first byte (its class number):

| Offset | Field |
|---|---|
| 0 | the class number |
| 2 | the item's bytes after the class number |
| 4 | the radius |
| 6, 0xC, 0x12 | the box's lowest and highest corner, the centre: (z, x, y) each |
| 0x18 | the face radius: a group of near faces farther than this from a point is passed over |
| 0x1A, 0x1C, 0x1E | the vertices of the low, far and near detail (the last: all) |
| 0x20, 0x22, 0x24 | the faces' ends: the low faces are `0..`, the far ones `0..faceEndFar`, the near ones `faceEndFar..faceEnd` |
| 0x26 | the vertices' offset |
| 0x28 | the faces' offsets, 16 bits each, `faceEnd` of them |

A vertex is (z, x, y) in metres (16 bits each) from the sub-block's centre; a face its normal (z, x, y), its count of
corners and their vertex numbers. In SCE 1.5 the meshes lie only in the sub-blocks' own tiles, a mesh's box is its
vertices' bounds, its last face ends 2 bytes before the item, and no near face is vertical (**verified** 2026-12-19).

`MapRegion::open` and `MapSubBlock::open` take the file's bytes and check more than the original, so a damaged block
is refused (`MapError`, `badOffset()` where the faulty part starts), never read out of its bytes: a part past the end
(`CutShort`), bytes after the block (`AfterEnd`), a record whose length is not what its parts read (`RecordLength`), a
record of another class than its place (`WrongClass`), an item no tile holds (`UnknownItem`, the original's fatal
error 5), a tile's count below 0 (`TileCount`) or its items' bytes not theirs (`TileBytes`), a polygon or points item
whose length is not its points' (`ItemLength`), and a mesh whose head, face offsets or vertices run past it
(`MeshCutShort`), whose byte count is not its item's (`MeshSize`), whose counts are negative or out of order
(`MeshCounts`), with a face past it or of fewer than 3 corners (`MeshFace`) or naming no vertex (`MeshCorner`), and a
cell's objects that are not a list ("The cells' objects", `CellObjects`). The game's files meet every check; the
original reads such damage past its buffers.

A polygon item after its class number: its style (the ground's styles, `models.md` "The picture's tables"), a word
copied and never read, its detail size, the count of points, the points (z, x: 16 bits each, from the tile's block's
centre in its level's units: a region's tile 4 m (`2^7` world units), a sub-block's 1 m, a cell's 1/4 m; the classic
renderer's tiles' tree scales them so, `render-classic.md`); a points item: its colour (8 bits, its low 5 a colour ramp), the count, the points. `TerrainItem::polygon()`
and `points()` give their heads and points. `TerrainTile::ofItems` makes a tile of items written elsewhere (the tiles cut convex).

**The water** is told by the style alone, each with a colour of its own in the palette: 0 the sea (the only one a region's
own tile has), 6 the shallow sea at a coast, 4 lakes, 3 rivers. Who draws water in its own way asks for these
(`render-modern.md` "The sea").

**Read** 2026-12-23: the original's tile reader keeps a tile's items as the file holds them under its software driver
and, under its OpenGL driver, cuts each polygon item into convex pieces as it reads the tile (the pieces polygon items
of the polygon's style, word and detail size in its place; the polygon of 202 corners cut without its corners 101 to
111). This program's tiles stay as the files hold them; classic smooth draws them cut (`render-classic.md` "Classic
smooth: the map's polygons cut convex", where the cut is described). SCE 1.5's map: 14,387 polygons, 892 of them cut
into 5,430 pieces, the most corners 315.

## The cells' objects

**Read**, and **verified** 2026-12-19 on SCE 1.5's maps. A cell's objects record (class `0x2004`) is a count (16 bits)
and that many entries of 10 bytes: the place from the cell's centre (z, x, y, 16 bits each, world units `>> 3`), the
kind (16 bits; the original keeps its low 9 bits) and the heading (16 bits). The original reads the entries into room
for 512 (a larger count runs over it: its bound test can never hold) and keeps an entry only when its kind has a model
and the kind's detail level (its flags' bits 12..13) is not above the object detail (its low 2 bits; 3 in `FSIM.LBB`,
the start sets it from the settings, `data.md` "The settings"): `cellObjectKept`. A kept entry starts with its kind's health and no object.

`CellObjectList::open` (called by `MapSubBlock::open` for each cell) refuses a count below 0 or above 512, a record
whose length is not its count's, and a kind (its low 9 bits) beyond the 363 kinds (the original reads past its kinds'
table): `MapError::CellObjects` at the record. In SCE 1.5's `MAP.LBB` 1,782 cells hold 83,459 objects (`MAP0.LBB`:
1,773 and 82,882), at most 378 in a cell, every place within 8,192 (half a cell), every kind at most 328 with no high
bits; all of them are kept at the detail 3, 24,590 at 2, 6,789 at 1, 5,487 at 0.

## The ground's heights

`meshHeightAt(mesh, z, x)`: the point in metres from the sub-block's centre. Outside the box's z or x: none. Else the
near faces in their order, in **groups** of faces that start at the same vertex: when the group's first vertex is
farther than the face radius (the original's length without a root of the two differences, each **wrapped to 16
bits**), the group is passed over; else each face whose outline holds the point gives the height on its plane through
its first vertex `v`: `v.y + ((v.x - x) n.x + (v.z - z) n.z) / n.y`, the products and the sum in 32 bits (they wrap),
the quotient truncated, the sum in 16 bits. A face that does not hold the point leaves its group open, so the next
face of the group measures the distance again (the same answer). A vertical face holding the point divides by 0: the
original's division fault, which `meshHeightAt` returns.

`meshFaceHolds`, the outline seen from above: for each edge from the corner before (the last corner first), `side =
(a.x - b.x)(z - a.z) + (b.z - a.z)(x - a.x)` in 32 bits; a negative side is outside; a side of 0 **holds the point at
once**, without the edges after it, so a point on the line of an edge, beyond the face, is held when the edges
before it agree (the original's way, kept).

`Ground::height(z, x)` (world units): the region of the point's block; no region, no heights, or the cell's coarse
height 0 (the sea): 0. Else the point `(z - centre) >> 5` and `(x - centre) >> 5` in 16 bits from the sub-block's
centre, asked of each item of the sub-block's own tile in its order: the first mesh that holds it gives its height
`<< 5`; none, or no sub-block: 0. A height can be below 0.

`Ground::regionHeight(z, x, detail)`: the region's cell value (the original's detail 4) or the quarter's (any other
detail), in metres, clamped to 0..2000 (the original logs `AltRegion = %ld` first: `outOfRange`), `<< 5`; no region
or no heights: 0. The AI, the player's step and the missiles use it (**read**).

`Ground::maxHeightAlong(from, to)`: the highest coarse cell value (the table's own, not clamped; from 0) of the cells
the segment crosses from `from`'s cell to `to`'s, `<< 5` (**read**; the AI's terrain looks of `AIR6_ROUTE` agree,
`sim.md` "AI aircraft"). The walk crosses the edge the segment reaches first: each axis's share of the way to its next
edge (`divShift14Wide` of the edge's and the end's offsets, 16 bits; `0x7FFF` when that axis's cell is the end's),
the smaller one's axis steps; a cell without a region or heights adds nothing. This code stops after 256 cells (the
AI's segments cross a few).

## The line of sight

**Verified** 2026-12-22 against the original's own routines ("Tests") and by `GATTACK4`'s units to its step 242.
`Ground::lineOfSight(from, to)` (world units) is true when the ground leaves the segment free. Its pieces by the
sub-blocks (4 blocks, `0x80000`) the segment crosses, from the start's sub-block on: one sub-block holds both ends: that
piece alone; else at each step the nearer of the next z edge and the next x edge (each as `(edge - start) << 14 /
(end - start)` in 64 bits, cut to 16; an axis whose end is in the same sub-block row is never nearer, `0x7FFF`), the
crossing's other coordinates along the whole segment (`(edge - start) × (end - start) / (end - start)` of the other
axis, 64-bit products), the piece up to there asked; the first piece the ground meets ends the walk, and the last
piece runs to the end.

A piece in a sub-block is free when its region has no heights, or both ends are above its quarter's coarse height
(`<< 5`, strictly), or the sub-block is absent; else its ends in metres from the sub-block's centre (z and x, `>> 5`,
16 bits; the height `>> 5`) are asked of each mesh of the sub-block's own tile in its order, the best fraction so far
(`0x7FFF` at first) the limit of the next: the piece is free when the best is above `0x4000` (the meshes' meeting
beyond the piece's end).

`meshHitSegment(mesh, from, to, limit)`: the segment's entry into the mesh's box (below); missed, or entering beyond the
limit: the limit. Else the segment's direction normalized and the near faces in their groups (as the height's,
"The ground's heights"): a group whose first vertex lies farther than the face radius from the segment's line (the
`cross14` of the vertex less `from` with the direction, its `ApproxLength3`) is passed over; each face of the others
with `from` on its front (`dot14` of its normal with `from` less the vertex, 16 bits, at least 0) and a segment that
goes towards it faster than that (`-dot14` of the whole segment with the normal above it) meets its plane at `above
<< 14 / toward`; taken when not beyond the best so far and the outline holds the point there (`meshFaceHolds`, z and
x along the segment). The faces' backs never meet a segment.

`segmentHitsBox(min, max, from, to)` (z, x, y each, 16 bits): the outcodes of both ends, the height first, then z,
then x: both outside on the same side of one axis: a miss (-1); `from` inside: 0. Else the entry's fraction on each
axis `from` is outside of (`(bound - from) << 14 / (to - from)` in 16 bits), the largest taken (z's only when above
0); the other two axes' coordinates there (`from + (to - from) × t >> 14`, 16 bits) must lie within the box (with no
fraction above 0 taken, the axes `to` is outside of are checked at 0), else a miss.

With a point asked for, a mesh's meeting gives it (z and x along the segment as above, the height `from + (to - from)
× t >> 14`, 16 bits) each time a face is met no farther than the best so far, and a piece met gives it back in world
units (z and x `× 0x20` plus the sub-block's centre, the height `<< 5`).

## The segment's hit

**Verified** 2026-12-22 against the original's own routine ("Tests"). `Ground::segmentHit(from, to, hit)`, the AI's
collision check's look at the relief (`sim.md` "The collision check"): `from` at or below 0 (height below 1): 0, the
point `from` at the height 0. Else the line of sight with its point: met, the fraction is the length from `from` to
the point over the whole length (`ApproxLength3` each, `(a << 14) / b` in 64 bits, cut to 16); free and `to` not below
0: -1, no point; free and `to` below 0: the sea level's crossing (x and z `from.y × (to - from) / (from.y - to.y)`
from `from`, 64-bit products; the height 0), its fraction `from.y` over `from.y - to.y`. A fraction of 0 or more
gives its point.

## The player's look at the ground

The player's flight model looks at the ground every few steps (**verified** 2026-12-19 against the references, 1,136
looks in the eight runs of the four, 94 of them above 0 m): at its object's position plus the flight path's direction
`>> 5` (16 m ahead; the trace's `player.path.axis0.x` and `player.path.axis2.x`, the first column), the height `>> 5`
in metres, 0 when it is not above 0. `player.ground.check_in` counts down each step and the look comes when it was 0
or less; the original then sets it to 32, 16 or 8 by the height above the ground and right after to 2 in any case (**read**; a
slip, kept): 2 over the ground, 16 at 0, so the look comes every third step over land and every 17th over the sea.
The position is the one at the end of the step (the live flights'; the older modes' looks in the references were all
over the sea). Over SCE 1.5's map the live
flights fly over `MAP.LBB` (`T_FTOFF_CLIMB`'s heights are `MAP.LBB`'s, not `MAP0.LBB`'s: `lbb.md` "Finding a game
file"). The flight model itself: `flight-model.md`.

## Tests

- `tests/unit/data/MapTests.cpp` (every platform): the block coordinates, centres (the 32-bit wrap) and names; a
  region with and without heights and a sub-block with a mesh, cells, polygons, points and objects read whole;
  damaged blocks: cut at every length, a byte after the end, every error above at its offset (the cells' objects'
  counts, lengths and kinds included); every byte of a sub-block changed: each refused or read, never read past; a
  list of 512 objects and of 513, which entries are kept by their kinds' models and detail levels.
- `tests/unit/sim/GroundTests.cpp` (every platform): a mesh's heights on its planes, the box, the quotient truncated
  both ways, the 16-bit sum; a point on the line of an edge; the far faces, the groups and the face radius (0, below
  0); the 16-bit distance; a vertical face's fault; `Ground` over blocks written by the test: a mesh's height, the sea,
  absent regions and sub-blocks, a region without heights, negative coordinates, a damaged block (taken as absent, its
  error and name kept), the coarse heights and their clamps, the blocks kept; a segment against a box (inside, misses,
  each axis's entry), a mesh's meeting (the limit, its back, its box, the face radius), the line of sight within a
  sub-block, across two and into the blocks the map has not, a quarter's height above both ends; the segment's hit on
  the relief, on the sea level, from at 0 and none, with their points.
- `tests/unit/data/MapGameTests.cpp` (the desktop, with `REBORN_GAME_DIR`): every block of `MAP.LBB` and `MAP0.LBB`
  reads at its name's level, every name is its coordinates', the counts above, the cells' objects' included; which
  objects are kept at each detail: `tests/unit/data/PictureDataGameTests.cpp` (`models.md`).
- `tests/unit/sim/GroundGameTests.cpp` (the desktop, with `REBORN_GAME_DIR` and `REBORN_TRACES_DIR`): each look at the
  ground in the four references' eight runs gives the recorded `player.ground.height` and `check_in`.
- `tests/unit/fsimcode/GroundOriginalTests.cpp` (Windows x86, with the game): the original's own routines run from the
  player's `FSIM.LBB` with its cache of map blocks filled beforehand in the original's memory layout (nothing loaded,
  no file read): the mesh's height under 3.5 million points near every mesh of both maps and 3 million under meshes
  made with any values (division faults included), the ground's height at 3.4 million points over both maps, the
  coarse heights of every cell and quarter of both maps and of tables made with any values (the clamps and their
  message): no difference; deliberate faults give thousands. The line of sight: `SegmentHitsBox` over 2 million boxes
  and segments made with any values, the original's test of a segment against a mesh over segments near every mesh of both maps and meshes
  made with any values, `TerrainLineOfSight` (its point too) and `TerrainSegmentHit` over 600,000 segments from both
  maps' regions (short, kilometres long and across the map, near the ground and high): no difference. About 5 s in Release (more with the line of sight), a minute in Debug.
