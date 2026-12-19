// The GL layer's own declarations and loader: the OpenGL functions used so far, taken from the current context
// through the platform, on the feature set of OpenGL ES 2.0, and the platforms' differences: the shaders' version
// header, the format of a texture of one channel, the vertex array desktop GL's core profile needs
// (.claude/docs/render-gl.md). No GL header of a platform is included: the types and constants are the
// specification's.
#pragma once

#include "core/Types.h"

#include <cstddef>

namespace reborn::render::gl
{

using GLenum = unsigned int;
using GLbitfield = unsigned int;
using GLuint = unsigned int;
using GLint = int;
using GLsizei = int;
using GLfloat = float;
using GLubyte = unsigned char;
using GLboolean = unsigned char;
using GLchar = char;
using GLsizeiptr = ptrdiff_t;

inline constexpr GLbitfield kColorBufferBit = 0x00004000;
inline constexpr GLenum kVendor = 0x1F00;
inline constexpr GLenum kRenderer = 0x1F01;
inline constexpr GLenum kVersion = 0x1F02;
inline constexpr GLenum kShadingLanguageVersion = 0x8B8C;

inline constexpr GLenum kNoError = 0;
inline constexpr GLboolean kFalse = 0;
inline constexpr GLenum kTriangleStrip = 0x0005;
inline constexpr GLenum kUnsignedByte = 0x1401;
inline constexpr GLenum kFloat = 0x1406;
inline constexpr GLenum kRed = 0x1903;
inline constexpr GLenum kRgba = 0x1908;
inline constexpr GLenum kLuminance = 0x1909;
inline constexpr GLenum kUnpackAlignment = 0x0CF5;
inline constexpr GLenum kPackAlignment = 0x0D05;
inline constexpr GLenum kTexture2d = 0x0DE1;
inline constexpr GLenum kTexture0 = 0x84C0;
inline constexpr GLenum kTextureMagFilter = 0x2800;
inline constexpr GLenum kTextureMinFilter = 0x2801;
inline constexpr GLenum kTextureWrapS = 0x2802;
inline constexpr GLenum kTextureWrapT = 0x2803;
inline constexpr GLint kNearest = 0x2600;
inline constexpr GLint kClampToEdge = 0x812F;
inline constexpr GLenum kArrayBuffer = 0x8892;
inline constexpr GLenum kStaticDraw = 0x88E4;
inline constexpr GLenum kFragmentShader = 0x8B30;
inline constexpr GLenum kVertexShader = 0x8B31;
inline constexpr GLenum kCompileStatus = 0x8B81;
inline constexpr GLenum kLinkStatus = 0x8B82;
inline constexpr GLenum kFramebuffer = 0x8D40;
inline constexpr GLenum kColorAttachment0 = 0x8CE0;
inline constexpr GLenum kFramebufferComplete = 0x8CD5;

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
    GLenum(REBORN_GL_API* getError)() = nullptr;
    void(REBORN_GL_API* pixelStorei)(GLenum name, GLint value) = nullptr;
    void(REBORN_GL_API* readPixels)(GLint x, GLint y, GLsizei width, GLsizei height, GLenum format, GLenum type,
                                    void* pixels) = nullptr;
    void(REBORN_GL_API* drawArrays)(GLenum mode, GLint first, GLsizei count) = nullptr;

    // Textures.
    void(REBORN_GL_API* genTextures)(GLsizei count, GLuint* textures) = nullptr;
    void(REBORN_GL_API* deleteTextures)(GLsizei count, const GLuint* textures) = nullptr;
    void(REBORN_GL_API* bindTexture)(GLenum target, GLuint texture) = nullptr;
    void(REBORN_GL_API* activeTexture)(GLenum unit) = nullptr;
    void(REBORN_GL_API* texParameteri)(GLenum target, GLenum name, GLint value) = nullptr;
    void(REBORN_GL_API* texImage2D)(GLenum target, GLint level, GLint internalFormat, GLsizei width, GLsizei height,
                                    GLint border, GLenum format, GLenum type, const void* pixels) = nullptr;

    // Buffers and vertex attributes.
    void(REBORN_GL_API* genBuffers)(GLsizei count, GLuint* buffers) = nullptr;
    void(REBORN_GL_API* deleteBuffers)(GLsizei count, const GLuint* buffers) = nullptr;
    void(REBORN_GL_API* bindBuffer)(GLenum target, GLuint buffer) = nullptr;
    void(REBORN_GL_API* bufferData)(GLenum target, GLsizeiptr size, const void* data, GLenum usage) = nullptr;
    void(REBORN_GL_API* vertexAttribPointer)(GLuint index, GLint size, GLenum type, GLboolean normalized,
                                             GLsizei stride, const void* pointer) = nullptr;
    void(REBORN_GL_API* enableVertexAttribArray)(GLuint index) = nullptr;

    // Shaders and programs.
    GLuint(REBORN_GL_API* createShader)(GLenum type) = nullptr;
    void(REBORN_GL_API* deleteShader)(GLuint shader) = nullptr;
    void(REBORN_GL_API* shaderSource)(GLuint shader, GLsizei count, const GLchar* const* strings,
                                      const GLint* lengths) = nullptr;
    void(REBORN_GL_API* compileShader)(GLuint shader) = nullptr;
    void(REBORN_GL_API* getShaderiv)(GLuint shader, GLenum name, GLint* value) = nullptr;
    void(REBORN_GL_API* getShaderInfoLog)(GLuint shader, GLsizei size, GLsizei* length, GLchar* log) = nullptr;
    GLuint(REBORN_GL_API* createProgram)() = nullptr;
    void(REBORN_GL_API* deleteProgram)(GLuint program) = nullptr;
    void(REBORN_GL_API* attachShader)(GLuint program, GLuint shader) = nullptr;
    void(REBORN_GL_API* bindAttribLocation)(GLuint program, GLuint index, const GLchar* name) = nullptr;
    void(REBORN_GL_API* linkProgram)(GLuint program) = nullptr;
    void(REBORN_GL_API* getProgramiv)(GLuint program, GLenum name, GLint* value) = nullptr;
    void(REBORN_GL_API* getProgramInfoLog)(GLuint program, GLsizei size, GLsizei* length, GLchar* log) = nullptr;
    void(REBORN_GL_API* useProgram)(GLuint program) = nullptr;
    GLint(REBORN_GL_API* getUniformLocation)(GLuint program, const GLchar* name) = nullptr;
    void(REBORN_GL_API* uniform1i)(GLint location, GLint value) = nullptr;

    // Framebuffers (pictures drawn off the window).
    void(REBORN_GL_API* genFramebuffers)(GLsizei count, GLuint* framebuffers) = nullptr;
    void(REBORN_GL_API* deleteFramebuffers)(GLsizei count, const GLuint* framebuffers) = nullptr;
    void(REBORN_GL_API* bindFramebuffer)(GLenum target, GLuint framebuffer) = nullptr;
    void(REBORN_GL_API* framebufferTexture2D)(GLenum target, GLenum attachment, GLenum textureTarget, GLuint texture,
                                              GLint level) = nullptr;
    GLenum(REBORN_GL_API* checkFramebufferStatus)(GLenum target) = nullptr;

    // Desktop GL's core profile only (OpenGL ES 2.0 has none): one vertex array bound for good by load.
    void(REBORN_GL_API* genVertexArrays)(GLsizei count, GLuint* arrays) = nullptr;
    void(REBORN_GL_API* bindVertexArray)(GLuint array) = nullptr;

    // The context's kind, set by load: OpenGL ES (its version string starts so) or desktop GL's core profile.
    bool es = false;
    // The format of a texture of one 8-bit channel, read in a shader as .r: LUMINANCE in OpenGL ES 2.0, RED in
    // desktop GL's core profile (which has no LUMINANCE).
    GLenum singleChannelFormat = kRed;
};

// The functions of the current context, its kind, and on desktop GL a vertex array bound. false when one is missing;
// its name in *missing.
bool load(Functions& functions, const char** missing);

// A string of the context (kVendor, kRenderer, kVersion, ...), "" when the driver gives none.
const char* contextString(const Functions& functions, GLenum name);

// A program from a vertex and a fragment shader written in GLSL ES 1.00 (without a #version line). The layer puts its
// header before each: on OpenGL ES "#version 100" and the fragment's output; on desktop GL GLSL 3.30 with `attribute`,
// `varying` and `texture2D` defined as its words. The fragment shader writes `fragmentColour`. The attributes get the
// indices of their place in `attributes`. 0 when a shader does not compile or the program does not link, the
// driver's log in `log` (cut to its size).
GLuint makeProgram(const Functions& functions, const char* vertexShader, const char* fragmentShader,
                   const char* const* attributes, size_t attributeCount, char* log, size_t logSize);

} // namespace reborn::render::gl
