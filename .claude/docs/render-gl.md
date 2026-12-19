# render/gl

## Overview

The thin OpenGL layer under the renderers (`architecture.md` "The renderer and OpenGL"): its own declarations of
GL's types and constants, a loader of the functions it uses, shaders and the platforms' differences; and, until the
classic renderer gets a doc of its own, its frame presenter, which shows an 8-bit picture through its palette. State
(M2 step 4): the functions of OpenGL ES 2.0 that clear, draw a strip of triangles from a buffer, make textures and
programs, draw off the window and read back; the shaders' headers per kind of context; the frame presenter, used by the
data viewer (`app.md`).

## Scope

Owns: `src/render/gl/`, and `render/classic`'s frame presenter. Does not own: the window and the context
(`platform.md`), what an 8-bit picture holds and its palette (`pictures.md`), the rest of the renderers (the classic renderer's 3D
pipeline: `render-classic.md`; the others their own docs when they come).

## Key Files

- `src/render/gl/Gl.h`, `src/render/gl/Gl.cpp` — the types, constants, `Functions`, `load`, `contextString`,
  `makeProgram`.
- `src/render/gl/CMakeLists.txt` — the target (`build.md`).
- `src/render/classic/FramePresenter.h`, `src/render/classic/FramePresenter.cpp` — an 8-bit picture drawn through its
  palette, into the window or read back.
- `src/render/classic/CMakeLists.txt` — the target (`build.md`).

## The loader

- **No GL header of a platform**: the layer is portable code (the allow list of headers), so it declares the types,
  constants and function pointers it uses itself, as the OpenGL and OpenGL ES specifications give them. The calling
  convention is `__stdcall` on 32-bit Windows (`REBORN_GL_API`).
- `load` takes every function of `Functions` from the current context through `platform::glProcAddress`; one
  missing fails the load and names it. The program checks this once after the window opens.
- A function is added to `Functions` when code first uses it, and only one OpenGL ES 2.0 has (desktop GL 3.3 core has
  them all), so whatever draws here also draws on Symbian. **Planned**: when the list grows, generate it from the
  specification's registry instead of writing it by hand (decided then).

## The platforms' differences

`load` also tells the kinds of context apart (`Functions::es`: the version string starts with "OpenGL ES") and hides
what differs:

| | OpenGL ES 2.0 | desktop GL 3.3 core |
|---|---|---|
| a texture of one 8-bit channel (`singleChannelFormat`) | `LUMINANCE` | `RED` (core has no `LUMINANCE`) |
| vertex arrays | none | one made and bound by `load` for good: core draws nothing without |
| the shaders' header (`makeProgram`) | `#version 100`; `fragmentColour` is `gl_FragColor` | `#version 330 core`; `attribute`, `varying` and `texture2D` defined as `in`, `out`/`in` and `texture`; `out vec4 fragmentColour` |

Both read a one-channel texel's value as `.r`. Shaders are written once in GLSL ES 1.00 without a `#version` line
(`precision mediump float;` in a fragment shader, which GLSL 3.30 takes too) and write `fragmentColour`;
`makeProgram` binds the attributes by their order and gives the driver's log when a shader or the link fails.

## The frame presenter

`render::classic::FramePresenter` shows an 8-bit picture as the classic modes show their frame (`architecture.md`
"The renderer and OpenGL"): the frame indices in a one-channel texture, the 256 colours of the frame's palette in a
256 x 1 RGBA texture, both sampled nearest; the fragment shader takes the index (`r * 255`) and reads the palette at
`(index + 0.5) / 256`, exact in `mediump` (the step between two indices is far above its precision). Rows are
uploaded with an unpack alignment of 1, so any width works (textures of any size are allowed in ES 2.0 when they
clamp and have no mipmaps, as these).

- `draw` clears the window's area and draws the picture scaled to fit with its shape kept, centred, by a whole factor
  when the area holds it at least once (every pixel of the picture as many of the window as the next).
- `capture` draws the picture at its own size into a texture of a framebuffer of its own and reads it back
  (`glReadPixels`, RGBA, the bottom row first); false when the framebuffer is not complete or GL reports an error.
  The data viewer writes it as its capture (`app.md` "The capture"); `ctest` compares it pixel for pixel with the
  converted picture, which checks the shader's lookup too.
