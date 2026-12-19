# render/classic

## Overview

The classic renderer: the original's picture made as the original makes it. State (M4 step 6): the 3D pipeline, the
camera, the transforms of points into 16-bit camera space, the vertex functions, the clipper and the projection, the
draw pool and the draw list with their limits and the original's sort; each the same as the original's routine, bit
for bit, through `core`'s x86 layer (**verified** 2026-12-19, "Tests"). Portable code, built on every platform,
Symbian included. **Planned**: the rasteriser (M4 step 3), the sky, the ground and the objects that make the draw
items (steps 7 and 8).

## Scope

Owns: the camera, the transforms, the clipper, the draw list (`src/render/classic/`, but the frame presenter) and their
tests. Does not own: the pose math under them (`core.md` "The pose math", the camera's inverse included), the views
that place the camera and the time of day that gives it the sun (`architecture.md`, M4 step 5), the frame presenter
(`render-gl.md`), the reference frames and their comparison (`verification.md`).

## Key Files

- `src/render/classic/Camera.h`, `src/render/classic/Camera.cpp` — `Camera`, `Transform`, `ScreenView`,
  `ViewCorners`, the vertex functions (`cornersThrough`, `pointsThrough`) and `sphereInView`.
- `src/render/classic/Clipper.h`, `src/render/classic/Clipper.cpp` — `clipAndProject`, `clipIndexed`, the corners'
  outcodes, `ClipResult`.
- `src/render/classic/DrawList.h`, `src/render/classic/DrawList.cpp` — `DrawPool`, `DrawList`, `sortDrawList`, the
  draw items' kinds and sizes.
- `src/render/classic/CMakeLists.txt` — the target: the pipeline everywhere, the frame presenter where `render_gl` is
  (`build.md`).
- `tests/unit/render/` — the pipeline on values worked out by hand, every platform.
- `tests/unit/fsimcode/PipelineOriginalTests.cpp` — the pipeline against the original's own routines (Windows x86, with
  the game).

## Units and spaces

All **read** from the original's code, **verified** by the comparisons below.

- The world is in units of 1/32 m; a model's or a tile's vertices in units of `2^shift` world units (a model mostly 0,
  the terrain's levels 7, 5, 3 and 1).
- **Camera space** is 16-bit: x right, y up, z ahead, scaled by the camera's scale so that the view is the pyramid x =
  +-z, y = +-z. A transform's camera space is in units of `2^unit` (its shift, more when its position needs more than
  14 bits), so its unit cancels in the projection (x and y are divided by z).
- A pose's axes are the columns of the matrix the vertices go through (`core.md` "The pose math"): x = axis 0's x *
  v.x + axis 1's x * v.y + axis 2's x * v.z.

## The camera

`Camera` (the original's 0x105-byte record, **read**): the view on the screen, the flags, the distances' shift (5), the
scale, the half sizes, the current transform, its own transform, its pose in the world, the shadows' pose, the view's
corners at a distance, the sun's light, the ambient and the sun's direction (in the world and in camera space). The
draw chain and the draw list are not in it: the scene gives the chain, `DrawList` keeps the list.

| Routine | What it does |
|---|---|
| construct | the view the whole target (the software target's size), no own transform linked, distances `>> 5`, then init |
| init | the corners at distance 0x4000 from the view and the screen's aspect: the height made `height * aspectX / aspectY`, each side `(side << 14) / the larger`; the poses the identity; then prepare |
| prepare | the view's centre from the corners (`left + width * cornerLeft / (cornerLeft - cornerRight)`, a span of 0 taken as 1; the same down), the half sizes `size / 2 + 1`, the scale: 0x4000 on the wider side, `(narrower << 14) / wider` on the other, z `(narrower << 14) / distance`; its own pose the pose's full inverse (`core.md`, with its slip: the position 0x4000 times too large), and its own transform current |
| setCorners | the corners and the distance (one of 0 or less is -1), then prepare |
| setViewRect | the view's rectangle (left, top, width, height; right and bottom one less than the sums), then prepare |
| setPose | the position and the axes given from the last to the first; its own pose the rigid inverse (`invertRigid`) |
| lookAlong | axis 2 the direction (flag 1: normalised), axis 1 the up made square to it and normalised (flag 2; else kept), axis 0 their cross product; its own pose the rigid inverse |
| distanceTo | the approximate length (`approxLength3`) from its position, `>> distanceShift`, at most 0x7FFF |
| sphereVisible | a sphere in camera space: -1 when its centre plus radius is not ahead or it lies beyond the view widened by 1.5 radii (the sides from `scale.z * z / scale.x or y`), else 0 when it lies farther than 0.75 radii + 1, else 0x1F |
| sphereInView | a sphere of the current transform's frame: its radius shortened by the transform's extra shift, its centre through the scaled pose (16 bits), -1 beyond the view widened by a radius, else 0 or 0x1F by the scaled radius (1.25 of it + 1) |
| beginScene | the start of `DrawScene`: the sun's direction into camera space, with flag 1 the shadows' pose (its own pose times the camera's pose sheared along the sun onto y = 0: axis 1 `(-sun.x / sun.y, 0, -sun.z / sun.y)` with y at least 0x251E), the root transform (its own pose at shift 0) linked |

**The original's slips, kept**: prepare divides by 0 when the four corners are 0 (or the corners give a width of 0 with
any height); setCorners with a distance of 0 or less makes the distance -1 and the scale's z negative; prepare's inverse
of a pose whose determinant is 0 divides by 0; prepare makes its own position 0x4000 times too large, which the views'
setPose or lookAlong put right (**read**: they place the camera after its view and corners). A division that faults
returns its fault and leaves what the original had written by then.

## The transforms

`Transform` (the original's 0x79-byte record, **read**): the model's pose in camera space, projected or not, a short a
part copies from its parent (the model's sphere test), its camera and the camera's transform before it, the pose times
the camera's scale, the pose the vertex functions use, the shift, the unit, the extra shift and the eye. Linked into its
camera as the current transform (`link`, `unlink`: a stack).

- **prepare(shift)**: the position `>> shift`; when it needs more than 14 bits (`bitLength`), the eye is made from the
  position shortened by the difference (the extra shift), else from its low 16 bits; the eye is the negated position
  in the model's frame (`toInner`). The scaled pose: each axis component times the camera's scale of its row (`>> 14`
  in 16 bits), the position times it in 64 bits; when that position needs more than 14 bits, all of it shifted right
  by the difference and the unit raised by it. The applied pose is the scaled one.
- **projectToPixels**: the applied pose's x row times the half width, its y row times the half height (`>> 14`), the
  position's x and y times them with no shift (32 bits): the vertex functions then project.
- **The vertex functions** (the original's take the applied pose by its address):
  - into corners: each coordinate the 32-bit sum of the products `>> 14` plus the position's low 16 bits (2 coordinates
    for a tile's vertices, the third 0; 3 for a model's); the outcode: z <= 1 near, x and y against +-z; the result the
    AND of the outcodes `<< 8` and their OR (0xFF00 for none), so a polygon wholly outside one plane is left out;
  - projected: z as above, x and y the 32-bit sums with the whole position added, divided by z as a 16-bit `idiv` of
    `dx:ax` (faults when the quotient does not fit or z is 0; the points before it are written).
- **terrainPolygon** (`DrawTerrainPolygon`): projected, the vertex function's points; else the corners (at most 0x400,
  the original's buffer on its stack), none when all lie outside one plane, else clipped and projected.
- **polygonFromVertices**: fewer than 2 indices give none; projected, the points the indices name copied; else the
  corners they name clipped.
- **distanceTo**: from the eye to a point (both shortened by the extra shift), `approxLength3`, then shifted left by
  `shift + extraShift - the camera's distance shift` (5 without a camera) and held at 0x7FFF, or right; a shift of 0 or
  right is not held (the original's slip, kept).
- **facing**: `(eye - point) . normal >> 14` in 16-bit differences.

Two more vertex functions of the original (an orthographic pair) are set by no routine and not made here.

## The clipper

`clipAndProject` (`ClipAndProject`) and `clipIndexed` (`PolygonFromVertices`' clipping) walk a polygon's edges from
the last corner to the first (closed) or from the first (open), each edge from the corner the walk stands on (`esi`)
to the next (`edi`), as the original's hand-written routine does: its flow, label for label, its 16-bit arithmetic and
its working memory (**read**; **verified** by the comparison).

- **An edge cut** at the nearest plane among those a mask names: for each, in the order near, x = z, x = -z, y = z,
  y = -z, the distances `n` of the start and `d` along the edge (`z - 1` and the z's difference; `z -+ x` and `n - z'
  +- x'`; the same with y), the fraction `(n << 14) / d` (a 16-bit `idiv`: it faults when the edge does not reach the
  plane within twice its length), the smallest below 0x7FFF taken. The corner: each of x and y the start's plus the
  difference times `n / d` (16-bit `imul`, `idiv`; a negative `n` measured from the other end), z 1 on the near plane,
  else the x or y it lies on (negated for the minus sides); its outcode the one of its coordinates (z <= 0 near) within
  the two ends' codes; the planes still to cut: the mask AND (that code | the plane). The chosen plane's `n` and `d`
  stay from one cut to the next: the original reads them again when no plane is below 0x7FFF.
- **A corner emitted**: on a side of the screen (its code's side bits), that coordinate is the half size (negated on
  the minus sides), else the coordinate times the half size over z (16-bit `imul`, `idiv`). The side codes of the
  corners emitted since the last one inside are kept: when the last two and the new one share a side, the last one is
  replaced (taken back), and when the new one lies on a corner of the screen equal to the one before the last, it is
  not emitted at all.
- **The walk**: corners behind the near plane are passed over and the edges into and out of them cut there; an edge
  leaving the view is cut and its corner emitted; an edge outside on a side its end shares is passed, its end emitted
  when it lies on a corner of the screen other than the start's code; an edge from outside into the view is cut on the
  start's sides. Closed polygons that end behind the near plane go back to the first cut.
- **The count**: the points emitted, but 0 when no corner lay inside the view and at most 2 points came out.

**Where the original goes wrong** (**read**; the cases do not come up in the reference flights): it loops for ever on
a closed polygon of fewer than 3 corners whose walk ends behind the near plane, and on outcodes that do not match their
coordinates; the side codes have room for 76 corners before they run on into its three corners and then its own step
routines; it writes on past its output and, with indices, reads past them. Here each of those stops the polygon, which
is dropped (count 0), and the result says why (`ClipStatus`): **the caller logs the first of each kind** (planned with
the frames, M4 step 7). The side codes running into the three corners are kept byte for byte (the clipper keeps that
part of the original's working memory as bytes); only past it is the polygon dropped. A loop is told by a bound on the
walk's rounds (32 per corner and 64, far above what a polygon that ends takes). A division fault stops the polygon too,
with the points written before it; in the original it raises the CPU's exception, caught only around the terrain's
levels (`map.md`, M4 step 7).

## The draw list

Nothing is drawn while a scene is walked (**read**): each object, tile or cockpit item makes draw items in the pool and
puts each on the list with a depth; the list is sorted, then drawn from its first entry (the farthest) to its last.

- **The pool** (`DrawPool`): 100,000 bytes, two counters (the next free byte, the bytes left). An item is allocated
  where the free bytes start only when more bytes are left than it asks (unsigned; never exactly the rest), and its
  bytes are taken only when it goes on the list, by its own size (a polygon asks room for 0x400 points and takes what
  the clipper gave).
- **The items' sizes** (`drawItemBytes`): the controls' indicator 4, the ground's dots 0x96, a polygon `(extra + 4) *
  count + 0xD` (`extra` bytes per point beside the two shorts), points `count * 4 + 0xB`, a picture 0xC, a glyph 0xD, a
  pixel 9, a model `words * 2 + 0x2A` (its state words), smoke 0xE.
- **The list** (`DrawList`): 2,000 entries (on `DrawScene`'s stack); an item past the last is left out and takes no
  bytes. An entry is the item and its depth (32 bits).
- **The sort** (`sortDrawList`): the original's quicksort, the largest depth first: the pivot the middle entry's depth
  (`(first + last) & ~1` halved), cut to 16 bits and sign-extended (the original's slip); the two scans, a swap while
  they have not crossed, again while the right one lies right of the left; then the left part, then the right. So
  entries of equal depth come out in the original's order. With depths beyond 16 bits a scan can run past its part (the
  original reads on into the rest of the list or beyond it) and then the part divides into itself and the original
  recurses until its stack is gone (`SortResult::Endless`: the list is left as it lies). The depths the original gives
  stay within 0..0x7FFF (**read**: distances held at 0x7FFF, the fixed depths of the sky, the ground and the far objects).
  The two parts can share an entry (the scans end on the same one), so their order counts: here they wait on a list of
  their own instead of the call stack (at most as many as the entries), the left one always first, which keeps the
  phones' short stacks out of it.
- **The kinds** (`DrawItemKind`): the controls' indicator, the ground's dots, a polygon, points, a picture, a glyph, a
  pixel, a model, smoke (what each draws: **planned** with the rasteriser and the steps that make them, M4 steps 3, 7
  and 8).

## Tests

- `tests/unit/render/`, every platform: the camera made for 640 x 480 at 4:3, its scale from the corners the views use,
  its faults, placed and looking along; a transform prepared (the eye, the extra shift, the unit), its corners and
  projected points, linked and unlinked; the sphere tests; the clipper on polygons inside, across a side (cut at both
  edges), outside, behind, two corners, indexed, and where the original goes wrong (past the input, a full output, a
  division by 0); the pool's limits, the list's 2,000, the sort's order of equal depths and an endless part.
- `tests/unit/fsimcode/PipelineOriginalTests.cpp`, Windows x86 with MSVC and the game folder: the player's `FSIM.LBB`
  mapped as in `core.md` "Tests", each routine called with the original's records built from this program's and the
  results compared field for field, the division faults as the CPU raises them. Compared: the camera's inverse (3
  million poses, rotations with and without drift and any axes, positions of every size); the camera made, initialised,
  prepared, its corners and its view set (400,000 each, the target, the aspect, the corners and the view random, faults
  included); placed and looking along (a million each, every flag, zero vectors); its distance, its sphere tests and
  `SphereInView` (4 million each); a transform prepared and projected, its distance and facing (3 million each, shifts
  past 31 included); transforms linked, built from the current one and unlinked (100,000); the four vertex functions
  (2 million calls of up to 24 vertices each); the clipper plain and indexed (3 million polygons each, of 1 to 62
  corners, open and closed, in front, across, behind, up to the 16-bit overflow and past it; the polygons the original
  would not end on or would work past its memory on are made here only, and counted); the tiles' polygons (a million,
  projected or not) and the projected copy; the sort (200,000 lists of up to 2,000 entries, many equal depths, depths
  of 16 bits and beyond, the endless ones left out); the pool and the list (300 scenes of up to 2,600 items: the
  allocations, the list's limit, the pool's counters). The comparisons of routines with no global state run on up to
  8 threads. Without the game the cases pass with a message.
