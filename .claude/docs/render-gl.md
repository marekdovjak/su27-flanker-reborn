# render/gl

## Overview

The thin OpenGL layer under the renderers (`architecture.md` "The renderer and OpenGL"): its own declarations of
GL's types and constants, a loader of the functions it uses, shaders and the platforms' differences. State (M2 step
4): the functions of OpenGL ES 2.0 that clear, draw a strip of triangles from a buffer, make textures and programs,
draw off the window and read back; the shaders' headers per kind of context. Its first user is the classic renderer's
frame presenter (`render-classic.md` "The frame presenter").

## Scope

Owns: `src/render/gl/`. Does not own: the window and the context (`platform.md`), what an 8-bit picture holds and
its palette (`pictures.md`), the renderers (`render-classic.md`, the modern one's doc when it comes).

## Key Files

- `src/render/gl/Gl.h`, `src/render/gl/Gl.cpp` — the types, constants, `Functions`, `load`, `contextString`,
  `makeProgram`.
- `src/render/gl/CMakeLists.txt` — the target (`build.md`).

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
