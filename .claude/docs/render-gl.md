# render/gl

## Overview

The thin OpenGL layer under the renderers (`architecture.md` "The renderer and OpenGL"): its own declarations of
GL's types and constants, a loader of the functions it uses, shaders and the platforms' differences, and a few helpers
over them. State: what a 3D renderer needs of OpenGL ES 2.0 (vertex and index buffers, static and
streamed; textures of RGBA and of one channel with sub-images, clamp and repeat, nearest, linear and mipmaps;
programs with uniforms; the depth test, the stencil test, culling, polygon offset, blending, the scissor; framebuffers
with a 16-bit depth renderbuffer and an 8-bit stencil), the optional features above it, a mesh cut into parts that 16-bit indices draw. Its users: the
classic renderer's frame presenter (`render-classic.md` "The frame presenter") and classic smooth's renderer
(`render-classic.md` "Classic smooth: the picture drawn"), the modern renderer (`render-modern.md`), the editor's map
(`render-map.md`), the menu's drawing (`ui.md`), the touch controls' picture (`touch.md`) and one model's
(`encyclopedia.md`).

## Scope

Owns: `src/render/gl/`, its tests and what every test in a GL window starts with (`tests/gl/GlTests.cpp`,
`GlTestContext.h`; the other files of `tests/gl/` belong to their areas' docs). Does not own: the window, its context
and its settings (`platform.md`), what an 8-bit picture holds and its palette (`pictures.md`), the renderers (`render-classic.md`,
`render-modern.md`).

## Key Files

- `src/render/gl/Gl.h`, `src/render/gl/Gl.cpp` — the types, constants, `REBORN_GL_REQUIRED_FUNCTIONS`, `Functions`,
  `Features`, `load`, `contextString`, `hasExtension`, `clearDepth`, `depthRange`, `streamData`, `StreamBuffer`,
  `setSampling`, `Target` with `makeTarget`, `resolveTarget`, `deleteTarget`, `makeProgram`.
- `src/render/gl/MeshParts.h`, `src/render/gl/MeshParts.cpp` — `nextMeshPart`: a mesh's triangles in parts of at
  most 65,536 vertices.
- `src/render/gl/CMakeLists.txt` — the target (`build.md`).
- `tests/gl/GlTests.cpp`, `tests/gl/GlTestContext.h` — the GL tests (`reborn_gl_tests`, "Tests" below).

## The loader

- **No GL header of a platform**: the layer is portable code (the allow list of headers), so it declares the types,
  constants and function pointers it uses itself, as the OpenGL and OpenGL ES specifications give them. The calling
  convention is `__stdcall` on 32-bit Windows (`REBORN_GL_API`).
- **The required functions** are one table, `REBORN_GL_REQUIRED_FUNCTIONS` in `Gl.h`: a line each with the return
  type, the member, the function's name and its parameters as the specification gives them. The table makes the
  members of `Functions` and `load`'s lookups, so a function is added in one place. Only functions OpenGL ES 2.0 has
  go there (desktop GL 3.3 core has them all), so whatever draws here also draws on Symbian.
- `load` takes every required function from the current context through `platform::glProcAddress`; one missing fails
  the load and names it. The program checks this once after the window opens.
- **On Symbian** the functions are the phone's library's own (`libglesv2`): its `eglGetProcAddress` gives only the
  extensions', so the player gives `platform::glProcAddress` a table of their names
  (`tools/symbian/player/GlFunctions.cpp`). Two of them are wrapped there for EKA2L1: its version text lacks the first
  words "OpenGL ES", by which `load` knows OpenGL ES, and it refuses `GL_STREAM_DRAW` (given as `GL_DYNAMIC_DRAW`; a
  buffer without data then ends the emulator at the next draw).
- **Pairs a desktop driver may lack**: `glClearDepthf` and `glDepthRangef` are OpenGL ES 2.0's and desktop GL 4.1's
  (ARB_ES2_compatibility); a desktop GL 3.3 driver without them has `glClearDepth` and `glDepthRange` (doubles).
  `load` takes the float form, else the double one; `clearDepth` and `depthRange` call whichever is there.
- **Desktop only**: a vertex array made and bound by `load` for good (the core profile draws nothing without one) and
  `glGetStringi`, through which the core profile lists its extensions.
- **Not generated from Khronos' registry** (decided in M5 step 2): the layer uses about a hundred functions of a
  feature set that does not change (OpenGL ES 2.0's, frozen since 2010, plus the few optional ones), written once from
  the specification into one table of a line each. A generator would add a script, a step of the build and the
  registry's XML (megabytes) to third-party code for a list that is written once and checked by every test that
  draws.

## The optional features

Above OpenGL ES 2.0, each in `Functions::features` (`Features`), looked for once by `load` and off without it; the
picture works without any (`architecture.md`). A feature is on only when the context says it has it (its version or an
extension in its list, `hasExtension`) and gives all of its functions: a function found by name proves nothing on its
own (`eglGetProcAddress` gives an address for any name). The optional function pointers are null while their
feature is off. `load(..., optional = false)` looks for none (every feature off, `uint32Indices` and `npotTextures`
too): the path without them, for the tests.

| Feature | On where | Functions, values |
|---|---|---|
| `multisample`, `maxSamples` | desktop GL; OpenGL ES 3; ES 2.0 with `OES_rgb8_rgba8` and ANGLE's (or NV's) `framebuffer_multisample` and `framebuffer_blit`; at least 2 samples | `renderbufferStorageMultisample`, `blitFramebuffer` (the `ANGLE`/`NV` names on ES 2.0) |
| `anisotropy`, `maxAnisotropy` | `EXT_` or `ARB_texture_filter_anisotropic`, desktop GL 4.6; a maximum above 1 | `kTextureMaxAnisotropy` through `texParameterf` |
| `timerQueries`, `timerDisjoint` | desktop GL 3.3 (`ARB_timer_query`); OpenGL ES with `EXT_disjoint_timer_query` (`timerDisjoint`: a result is void while `kGpuDisjoint` reads true) | `genQueries`, `deleteQueries`, `beginQuery`, `endQuery`, `getQueryObjectuiv`, `getQueryObjectui64v` (the `EXT` names on ES, the plain ones where ES 3 has them) |
| `uint32Indices` | desktop GL, OpenGL ES 3, ES 2.0 with `OES_element_index_uint` | `kUnsignedInt` in `drawElements` |
| `npotTextures` | desktop GL, OpenGL ES 3, ES 2.0 with `OES_texture_npot` | mipmaps and repeat on a texture of any size |
| `packedDepthStencil` | desktop GL, OpenGL ES 3, ES 2.0 with `OES_packed_depth_stencil` | `kDepth24Stencil8` in a renderbuffer (a target's stencil where the driver takes none apart) |
| `depth24` | desktop GL, OpenGL ES 3, ES 2.0 with `OES_depth24` | `kDepthComponent24` in a renderbuffer (a target's depth where no stencil can be had beside it) |
| `stencilApart` | everywhere but Apple's desktop OpenGL (also without the optional features) | none: `makeTarget` may try a stencil in a renderbuffer of its own first; a caller may turn it off for the packed form (`--packed-depth`, `app.md`; the player on Symbian, `player.md`) |
| `programArrays` | OpenGL ES 2.0 (not a later ES) | none: a draw may read the program's own memory, no buffer bound (desktop GL's core profile has only buffers) |

## Drawing with the layer

- **Buffers and meshes**: `bufferData` with `kStaticDraw` for what is made once (a model, a block of the ground),
  `StreamBuffer` for what a renderer writes anew for every picture, `streamData` for what is replaced now and then (it
  gives the old storage up first, so the driver need not wait for draws that still read it, then `bufferSubData`). Indices are 16 bits (`kUnsignedShort`): OpenGL ES 2.0 has no
  others without `OES_element_index_uint`, so a mesh of more vertices is cut into parts by `nextMeshPart`: the
  triangles in their order (the order they are drawn in is kept across the parts), as many as have at most 65,536
  vertices together (a part's indices 0 to 65,535; ES 2.0 has no primitive restart, so 65,535 is an index like any
  other), each part with its own vertices (the mesh's index of each, in the order of first use) and its indices into
  them. It allocates nothing: the caller gives the spans, and a map of the mesh's vertices that it leaves as it was.
- **`StreamBuffer`**: some buffers in turn, whose storage is made once and grows only when more comes, each picture's data
  written into the one the chip has long finished with. A small driver takes new storage, or a write into what the chip
  still reads, as a reason to wait for the chip (`player.md` "What the E7's and the X7's driver wants"). Where the
  context has `programArrays` a few KB go into no buffer: the draw reads the caller's own memory (`Data::Stays`: the
  caller keeps it as it is until that draw was given; `Data::Passes`: it does not, so it is always a buffer). What a draw
  or an attribute gives as a place in it is `at(offset)`, right in both cases. **Corners and indices together**: a draw
  whose corners are read from the caller's memory must have its indices there too; with the indices in a buffer the E7's and
  the X7's driver waits for the chip, 9 to 13 ms a draw.
- **Textures**: `texImage2D`/`texSubImage2D` of `kRgba` or of one channel (`singleChannelFormat`, below);
  `setSampling` sets the filter (`Nearest`, `Linear`, `Mipmaps`: linear within and between the levels, made by
  `generateMipmap`), the wrapping (`ClampToEdge`, `Repeat`) and the anisotropy when the feature is on (cut to its
  maximum). On OpenGL ES 2.0 without `npotTextures` a texture whose sides are not powers of two takes only clamp to
  edge and no mipmaps (it samples black otherwise).
- **Programs and uniforms**: `makeProgram` (below); uniforms by `getUniformLocation` and `uniform1i`, `uniform1iv`,
  `uniform1f`..`uniform4f`, `uniform1fv`..`uniform4fv` (vectors and arrays), `uniformMatrix3fv`/`uniformMatrix4fv`
  (matrices by columns, transpose `kFalse`: OpenGL ES 2.0 has no other). An array of uniforms is indexed by a
  variable only in a vertex shader (GLSL ES 1.00); a fragment shader indexes by constants.
- **State**: `enable`/`disable` of `kDepthTest`, `kStencilTest`, `kCullFace`, `kBlend`, `kScissorTest`,
  `kPolygonOffsetFill`; `depthFunc`, `depthMask`, `clearDepth`, `depthRange`, `stencilFunc`, `stencilOp`,
  `stencilMask`, `clearStencil`, `cullFace`, `frontFace`, `polygonOffset`, `blendFunc`,
  `blendFuncSeparate`, `blendEquation`, `scissor`, `colorMask`, `lineWidth` (1 everywhere; wider lines are not in
  desktop GL's core profile).
- **Pictures drawn off the window** (`Target`): `makeTarget` makes a colour texture (RGBA, 8 bits a channel, nearest,
  clamped) with a depth renderbuffer of 16 bits (`kDepthComponent16`, the only depth format of OpenGL ES 2.0) and,
  when asked (`makeTarget`'s `stencil`), a stencil of 8 bits: a renderbuffer of its own (`kStencilIndex8`) beside the
  depth where the framebuffer is complete so, else (a driver that takes them only together) one renderbuffer of both
  (`kDepth24Stencil8`, 24 bits of depth) with `packedDepthStencil`, else none and a depth of 24 bits alone with `depth24` (`Target::depthBits`, `stencilBits`,
  `stencil` say which; Intel's Windows driver takes them apart, AMD's (Radeon RX 6800, GL 3.3 core) only packed,
  2026-12-21; Apple's desktop driver (GL 4.1 over Metal, macOS 26, 2026-12-25) calls them apart complete and then ends
  the program at the first draw, so there only the packed form is tried: `stencilApart`); with
  samples above 1 and `multisample`, multisampled colour (`kRgba8`), depth and stencil renderbuffers to draw into, the
  texture in a framebuffer of its own as the resolve's destination (the samples cut to `maxSamples`; without the
  feature a plain target). `resolveTarget` blits the samples into the texture (a plain target: nothing to do) and binds the
  texture's framebuffer, where `readPixels` reads the picture; `deleteTarget` frees it all. With `depth` false the target
  has neither depth nor stencil.
- **The window's own framebuffer** is 0 on the desktop; on iOS the window makes one, and its swap shows the
  renderbuffer that is bound. `load`, called right after the context is made, reads both
  (`Functions::windowFramebuffer`, `windowRenderbuffer`), and whoever binds another binds these afterwards, never 0
  (with 0 the iPad stays black and no call fails).

## The platforms' differences

`load` also tells the kinds of context apart (`Functions::es`: the version string starts with "OpenGL ES"; its
version in `versionMajor`, `versionMinor`: a context asked as OpenGL ES 2.0 may be a later ES) and hides what differs:

| | OpenGL ES 2.0 | desktop GL 3.3 core |
|---|---|---|
| a texture of one 8-bit channel (`singleChannelFormat`) | `LUMINANCE` | `RED` (core has no `LUMINANCE`) |
| vertex arrays | none | one made and bound by `load` for good: core draws nothing without |
| the extensions' list (`hasExtension`) | `getString(kExtensions)`, the names apart by spaces | `getStringi`, one by one |
| `clearDepth`, `depthRange` | the float forms | the float forms, else the double ones |
| the shaders' header (`makeProgram`) | `#version 100`; `fragmentColour` is `gl_FragColor` | `#version 330 core`; `attribute`, `varying` and `texture2D` defined as `in`, `out`/`in` and `texture`; `out vec4 fragmentColour` |

Both read a one-channel texel's value as `.r`. Shaders are written once in GLSL ES 1.00 without a `#version` line
(`precision mediump float;` in a fragment shader, which GLSL 3.30 takes too) and write `fragmentColour`;
`makeProgram` binds the attributes by their order and gives the driver's log when a shader or the link fails; its
`defines` (lines of `#define`) go between the header and both shaders.

**A bit read from a whole number in a shader** is `mod(floor((bits + 0.5) / exp2(n)), 2.0)`: neither `exp2` nor the
division need be exact, and on Apple's M1 (GL 4.1 over Metal, 2026-12-25) a quotient that should be whole came out a
little below, so its `floor` gave the bit under it. With the half no quotient is ever near a whole number.

## Tests

`reborn_gl_tests` (`tests/gl/GlTests.cpp`, doctest, with the app's build: it needs the platform) opens a small
hidden window with the context asked (`--gl core` or `--gl es2`; `--no-optional` loads without the optional
features), draws into a `Target` and reads the pixels back. Exact where OpenGL's rules fix the pixels (the depth test
and its writing, the depth's clear and range, a target's stencil (a pixel marked by its first fragment takes no
other, plain and multisampled; where the target got none, its fallback instead: a strict depth test with the depth
written darkens a pixel of one plane once), culling and the front face's winding, polygon offset over a sloped coplanar layer, the scissor on clears and draws, the colour mask, uniforms of a matrix, vectors and an array,
vertex and index buffers static, streamed and in part replaced, 16- and 32-bit indices, RGBA and one-channel textures
with nearest sampling, sub-images, clamp and repeat); within 1 where the specification leaves the rounding (blending,
linear filtering), a range for the mipmap's grey; a multisampled target resolved (inside exact, the edge between) and
a timer query where the context has them; the modern renderer's own cases (`tests/gl/ModernTests.cpp`, `tests/gl/ModernOverlayTests.cpp`,
`render-modern.md` "Tests") and classic smooth's (`tests/gl/SmoothTests.cpp`, `render-classic.md` "Tests") with the same
context (`tests/gl/GlTestContext.h`). Without a context: `nextMeshPart` (the order kept, the limit, 65,536 vertices
a part) and Alt+Enter (`platform.md`). ctest runs it three times: `gl` (desktop GL 3.3), `gl-es2` (OpenGL ES 2.0), and
`gl-no-optional`; each skipped (exit 77) where no window with that context opens (no display, no driver), with a
timeout of 60 s. The modern renderer's whole pictures in OpenGL ES 2.0 against GL 3.3 core: `modern-es2-<flight>`
(`verification.md` "The modern picture in OpenGL ES 2.0"); classic smooth's: `smooth-<flight>` (`verification.md`
"Classic smooth's pictures").

Where it runs (2026-12-20): Windows (Intel Iris Xe: GL 3.3 core with every feature; "OpenGL ES 2.0" through the
driver's ES profile with anisotropy, timer queries, 32-bit indices and any-size textures, no multisampled
framebuffers; an ES 2.0 window's own framebuffer still has the samples asked). Linux: in the container, by
Mesa's llvmpipe on the processor (`build.md` "Building for Linux").

## Traps

- `near` and `far` are macros of the Windows headers (doctest includes `windows.h`): no function or variable of that
  name in a test.
- On OpenGL ES 2.0 a texture of sides not powers of two without `npotTextures` samples black with mipmaps or repeat.
- A stencil apart from the depth (`kStencilIndex8` beside `kDepthComponent16`) is an incomplete framebuffer on some
  drivers (AMD's, NVIDIA's on the notebook): there only the packed form gives one, so `--no-optional` (no
  `packedDepthStencil`) leaves a target without a stencil: the shadows take the depth's fallback and a marking has its
  layers alone (`render-modern.md` "Drawing"), so the marking's test asks for its hidden part only with a stencil.
- `glGetString(GL_EXTENSIONS)` is an error in desktop GL's core profile: `hasExtension` uses `getStringi` there.
- A pattern by the window's pixels (classic smooth's stipple, `render-classic.md`) reads `gl_FragCoord` in `highp`
  where the fragment shader has it (`GL_FRAGMENT_PRECISION_HIGH`): `mediump`'s 10 bits of mantissa may round a pixel's
  centre past 1024 into its neighbour, and the shader takes `floor` and `mod` of it. The remainder is taken from the
  pixel's middle and cut: some chips have 4 for the remainder of a multiple of 4 (`player.md` "What the E7's and the X7's
  driver wants").
