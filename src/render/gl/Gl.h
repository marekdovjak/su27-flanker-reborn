// The GL layer's own declarations and loader: the few OpenGL functions used so far, taken from the current context
// through the platform (.claude/docs/render-gl.md). No GL header of a platform is included: the types and constants
// are the specification's.
#pragma once

#include "core/Types.h"

namespace reborn::render::gl
{

using GLenum = unsigned int;
using GLbitfield = unsigned int;
using GLint = int;
using GLsizei = int;
using GLfloat = float;
using GLubyte = unsigned char;

inline constexpr GLbitfield kColorBufferBit = 0x00004000;
inline constexpr GLenum kVendor = 0x1F00;
inline constexpr GLenum kRenderer = 0x1F01;
inline constexpr GLenum kVersion = 0x1F02;
inline constexpr GLenum kShadingLanguageVersion = 0x8B8C;

// The calling convention of GL's functions: __stdcall on 32-bit Windows, the default elsewhere.
#if defined(_WIN32) && !defined(_WIN64)
#define REBORN_GL_API __stdcall
#else
#define REBORN_GL_API
#endif

struct Functions
{
    void(REBORN_GL_API* clearColor)(GLfloat red, GLfloat green, GLfloat blue, GLfloat alpha) = nullptr;
    void(REBORN_GL_API* clear)(GLbitfield mask) = nullptr;
    void(REBORN_GL_API* viewport)(GLint x, GLint y, GLsizei width, GLsizei height) = nullptr;
    const GLubyte*(REBORN_GL_API* getString)(GLenum name) = nullptr;
};

// The functions of the current context. false when one is missing; its name in *missing.
bool load(Functions& functions, const char** missing);

// A string of the context (kVendor, kRenderer, kVersion, ...), "" when the driver gives none.
const char* contextString(const Functions& functions, GLenum name);

} // namespace reborn::render::gl
