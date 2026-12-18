# render/gl

## Overview

The thin OpenGL layer under the renderers (`architecture.md` "The renderer and OpenGL"): its own declarations of
GL's types and constants, a loader of the functions it uses, later shaders, textures and the platforms' differences.
State (M1 step 3): four functions (`glClearColor`, `glClear`, `glViewport`, `glGetString`) and the strings of the
context.

## Scope

Owns: `src/render/gl/`. Does not own: the window and the context (`platform.md`), the renderers (their own docs when
they come).

## Key Files

- `src/render/gl/Gl.h`, `src/render/gl/Gl.cpp` — the types, constants, `Functions`, `load`, `contextString`.
- `src/render/gl/CMakeLists.txt` — the target (`build.md`).

## The loader

- **No GL header of a platform**: the layer is portable code (the allow list of headers), so it declares the types,
  constants and function pointers it uses itself, as the OpenGL and OpenGL ES specifications give them. The calling
  convention is `__stdcall` on 32-bit Windows (`REBORN_GL_API`).
- `load` takes every function of `Functions` from the current context through `platform::glProcAddress`; one
  missing fails the load and names it. The program checks this once after the window opens.
- A function is added to `Functions` when code first uses it. **Planned**: when the list grows, generate it from
  the specification's registry instead of writing it by hand (decided then).
