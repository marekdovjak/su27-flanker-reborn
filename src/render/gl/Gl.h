// The GL layer's own declarations and loader: the OpenGL functions the renderers use, taken from the current context
// through the platform, on the feature set of OpenGL ES 2.0; the optional functions above it in a set of their own,
// each feature off without them; and the platforms' differences: the shaders' version header, the format of a
// texture of one channel, the vertex array desktop GL's core profile needs (.claude/docs/render-gl.md). No GL header
// of a platform is included: the types and constants are the specification's.
#pragma once

#include "core/Types.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace reborn::render::gl
{

using GLenum = unsigned int;
using GLbitfield = unsigned int;
using GLuint = unsigned int;
using GLint = int;
using GLsizei = int;
using GLfloat = float;
using GLdouble = double;
using GLubyte = unsigned char;
using GLushort = unsigned short;
using GLboolean = unsigned char;
using GLchar = char;
using GLsizeiptr = ptrdiff_t;
using GLintptr = ptrdiff_t;
using GLuint64 = uint64_t;

// ---- constants (the specification's values)

inline constexpr GLbitfield kDepthBufferBit = 0x00000100;
inline constexpr GLbitfield kStencilBufferBit = 0x00000400;
inline constexpr GLbitfield kColorBufferBit = 0x00004000;
inline constexpr GLenum kVendor = 0x1F00;
inline constexpr GLenum kRenderer = 0x1F01;
inline constexpr GLenum kVersion = 0x1F02;
inline constexpr GLenum kExtensions = 0x1F03;
inline constexpr GLenum kShadingLanguageVersion = 0x8B8C;
inline constexpr GLenum kNumExtensions = 0x821D;

inline constexpr GLenum kNoError = 0;
inline constexpr GLboolean kFalse = 0;
inline constexpr GLboolean kTrue = 1;

// Primitives.
inline constexpr GLenum kPoints = 0x0000;
inline constexpr GLenum kLines = 0x0001;
inline constexpr GLenum kLineLoop = 0x0002;
inline constexpr GLenum kLineStrip = 0x0003;
inline constexpr GLenum kTriangles = 0x0004;
inline constexpr GLenum kTriangleStrip = 0x0005;
inline constexpr GLenum kTriangleFan = 0x0006;

// Data types.
inline constexpr GLenum kByte = 0x1400;
inline constexpr GLenum kUnsignedByte = 0x1401;
inline constexpr GLenum kShort = 0x1402;
inline constexpr GLenum kUnsignedShort = 0x1403;
inline constexpr GLenum kInt = 0x1404;
inline constexpr GLenum kUnsignedInt = 0x1405; // indices: only with Features::uint32Indices
inline constexpr GLenum kFloat = 0x1406;

// Capabilities (enable, disable).
inline constexpr GLenum kCullFace = 0x0B44;
inline constexpr GLenum kDepthTest = 0x0B71;
inline constexpr GLenum kBlend = 0x0BE2;
inline constexpr GLenum kScissorTest = 0x0C11;
inline constexpr GLenum kPolygonOffsetFill = 0x8037;
inline constexpr GLenum kStencilTest = 0x0B90;

// Comparisons (depthFunc).
inline constexpr GLenum kNever = 0x0200;
inline constexpr GLenum kLess = 0x0201;
inline constexpr GLenum kEqual = 0x0202;
inline constexpr GLenum kLequal = 0x0203;
inline constexpr GLenum kGreater = 0x0204;
inline constexpr GLenum kNotequal = 0x0205;
inline constexpr GLenum kGequal = 0x0206;
inline constexpr GLenum kAlways = 0x0207;

// The stencil's operations (stencilOp).
inline constexpr GLenum kKeep = 0x1E00;
inline constexpr GLenum kReplace = 0x1E01;

// Culling (cullFace, frontFace).
inline constexpr GLenum kFront = 0x0404;
inline constexpr GLenum kBack = 0x0405;
inline constexpr GLenum kFrontAndBack = 0x0408;
inline constexpr GLenum kCw = 0x0900;
inline constexpr GLenum kCcw = 0x0901;

// Blending (blendFunc, blendEquation).
inline constexpr GLenum kZero = 0;
inline constexpr GLenum kOne = 1;
inline constexpr GLenum kSrcColor = 0x0300;
inline constexpr GLenum kOneMinusSrcColor = 0x0301;
inline constexpr GLenum kSrcAlpha = 0x0302;
inline constexpr GLenum kOneMinusSrcAlpha = 0x0303;
inline constexpr GLenum kDstAlpha = 0x0304;
inline constexpr GLenum kOneMinusDstAlpha = 0x0305;
inline constexpr GLenum kDstColor = 0x0306;
inline constexpr GLenum kOneMinusDstColor = 0x0307;
inline constexpr GLenum kFuncAdd = 0x8006;
inline constexpr GLenum kFuncSubtract = 0x800A;
inline constexpr GLenum kFuncReverseSubtract = 0x800B;

// Queries of the context (getIntegerv, getFloatv).
inline constexpr GLenum kViewport = 0x0BA2;
inline constexpr GLenum kScissorBox = 0x0C10;
inline constexpr GLenum kMaxTextureSize = 0x0D33;
inline constexpr GLenum kFramebufferBinding = 0x8CA6;
inline constexpr GLenum kRenderbufferBinding = 0x8CA7;
inline constexpr GLenum kDepthBits = 0x0D56;
inline constexpr GLenum kStencilBits = 0x0D57; // OpenGL ES 2.0 (desktop GL's core profile has it not)
inline constexpr GLenum kSamples = 0x80A9;
inline constexpr GLenum kMaxVertexAttribs = 0x8869;
inline constexpr GLenum kMaxRenderbufferSize = 0x84E8;
inline constexpr GLenum kMaxSamples = 0x8D57;              // with Features::multisample
inline constexpr GLenum kMaxTextureMaxAnisotropy = 0x84FF; // with Features::anisotropy
inline constexpr GLenum kGpuDisjoint = 0x8FBB;             // with Features::timerDisjoint

// Pixels and textures.
inline constexpr GLenum kRed = 0x1903;
inline constexpr GLenum kAlpha = 0x1906;
inline constexpr GLenum kRgb = 0x1907;
inline constexpr GLenum kRgba = 0x1908;
inline constexpr GLenum kLuminance = 0x1909;
inline constexpr GLenum kUnsignedShort4444 = 0x8033; // four bits each of RGBA
inline constexpr GLenum kRgba8 = 0x8058; // renderbuffers: desktop, OpenGL ES 3, or ES 2.0 with OES_rgb8_rgba8
inline constexpr GLenum kRgba4 = 0x8056;
inline constexpr GLenum kDepthComponent16 = 0x81A5;
inline constexpr GLenum kDepthComponent24 = 0x81A6; // with Features::depth24 (OES_depth24's too)
inline constexpr GLenum kStencilIndex8 = 0x8D48;
inline constexpr GLenum kDepth24Stencil8 = 0x88F0; // with Features::packedDepthStencil (OES_packed_depth_stencil's too)
inline constexpr GLenum kUnpackAlignment = 0x0CF5;
inline constexpr GLenum kPackAlignment = 0x0D05;
inline constexpr GLenum kTexture2d = 0x0DE1;
inline constexpr GLenum kTexture0 = 0x84C0;
inline constexpr GLenum kTextureMagFilter = 0x2800;
inline constexpr GLenum kTextureMinFilter = 0x2801;
inline constexpr GLenum kTextureWrapS = 0x2802;
inline constexpr GLenum kTextureWrapT = 0x2803;
inline constexpr GLenum kTextureMaxAnisotropy = 0x84FE; // with Features::anisotropy
inline constexpr GLint kNearest = 0x2600;
inline constexpr GLint kLinear = 0x2601;
inline constexpr GLint kNearestMipmapNearest = 0x2700;
inline constexpr GLint kLinearMipmapNearest = 0x2701;
inline constexpr GLint kNearestMipmapLinear = 0x2702;
inline constexpr GLint kLinearMipmapLinear = 0x2703;
inline constexpr GLint kRepeat = 0x2901;
inline constexpr GLint kClampToEdge = 0x812F;
inline constexpr GLint kMirroredRepeat = 0x8370;

// Buffers.
inline constexpr GLenum kArrayBuffer = 0x8892;
inline constexpr GLenum kElementArrayBuffer = 0x8893;
inline constexpr GLenum kStreamDraw = 0x88E0;
inline constexpr GLenum kStaticDraw = 0x88E4;
inline constexpr GLenum kDynamicDraw = 0x88E8;

// Shaders and programs.
inline constexpr GLenum kFragmentShader = 0x8B30;
inline constexpr GLenum kVertexShader = 0x8B31;
inline constexpr GLenum kCompileStatus = 0x8B81;
inline constexpr GLenum kLinkStatus = 0x8B82;

// Framebuffers and renderbuffers.
inline constexpr GLenum kFramebuffer = 0x8D40;
inline constexpr GLenum kReadFramebuffer = 0x8CA8; // with Features::multisample (also ANGLE's and NV's value)
inline constexpr GLenum kDrawFramebuffer = 0x8CA9;
inline constexpr GLenum kRenderbuffer = 0x8D41;
inline constexpr GLenum kColorAttachment0 = 0x8CE0;
inline constexpr GLenum kDepthAttachment = 0x8D00;
inline constexpr GLenum kStencilAttachment = 0x8D20;
inline constexpr GLenum kFramebufferComplete = 0x8CD5;

// Timer queries (with Features::timerQueries; OpenGL ES's EXT_disjoint_timer_query has the same values).
inline constexpr GLenum kTimeElapsed = 0x88BF;
inline constexpr GLenum kQueryResult = 0x8866;
inline constexpr GLenum kQueryResultAvailable = 0x8867;

// The calling convention of GL's functions: __stdcall on 32-bit Windows, the default elsewhere.
#if defined(_WIN32) && !defined(_WIN64)
#define REBORN_GL_API __stdcall
#else
#define REBORN_GL_API
#endif

// The functions every context has: OpenGL ES 2.0's, which desktop GL 3.3 core has too. One line each:
// X(return type, member, the function's name, (parameters)), the signatures as the specification gives them.
// glClearDepthf and glDepthRangef are not here: desktop GL 3.3 has only their double forms (clearDepth, depthRange).

#define REBORN_GL_REQUIRED_FUNCTIONS(X)                                                                                \
    /* The context, state and frame. */                                                                                \
    X(const GLubyte*, getString, "glGetString", (GLenum name))                                                         \
    X(GLenum, getError, "glGetError", ())                                                                              \
    X(void, getIntegerv, "glGetIntegerv", (GLenum name, GLint * values))                                               \
    X(void, getFloatv, "glGetFloatv", (GLenum name, GLfloat * values))                                                 \
    X(void, enable, "glEnable", (GLenum capability))                                                                   \
    X(void, disable, "glDisable", (GLenum capability))                                                                 \
    X(void, finish, "glFinish", ())                                                                                    \
    X(void, flush, "glFlush", ())                                                                                      \
    X(void, viewport, "glViewport", (GLint x, GLint y, GLsizei width, GLsizei height))                                 \
    X(void, scissor, "glScissor", (GLint x, GLint y, GLsizei width, GLsizei height))                                   \
    X(void, clearColor, "glClearColor", (GLfloat red, GLfloat green, GLfloat blue, GLfloat alpha))                     \
    X(void, clear, "glClear", (GLbitfield mask))                                                                       \
    X(void, colorMask, "glColorMask", (GLboolean red, GLboolean green, GLboolean blue, GLboolean alpha))               \
    X(void, depthFunc, "glDepthFunc", (GLenum function))                                                               \
    X(void, depthMask, "glDepthMask", (GLboolean write))                                                               \
    X(void, stencilFunc, "glStencilFunc", (GLenum function, GLint reference, GLuint mask))                             \
    X(void, stencilOp, "glStencilOp", (GLenum fail, GLenum depthFail, GLenum pass))                                    \
    X(void, stencilMask, "glStencilMask", (GLuint mask))                                                               \
    X(void, clearStencil, "glClearStencil", (GLint value))                                                             \
    X(void, cullFace, "glCullFace", (GLenum face))                                                                     \
    X(void, frontFace, "glFrontFace", (GLenum winding))                                                                \
    X(void, polygonOffset, "glPolygonOffset", (GLfloat factor, GLfloat units))                                         \
    X(void, blendFunc, "glBlendFunc", (GLenum source, GLenum destination))                                             \
    X(void, blendFuncSeparate, "glBlendFuncSeparate",                                                                  \
      (GLenum sourceRgb, GLenum destinationRgb, GLenum sourceAlpha, GLenum destinationAlpha))                          \
    X(void, blendEquation, "glBlendEquation", (GLenum mode))                                                           \
    X(void, lineWidth, "glLineWidth", (GLfloat width))                                                                 \
    X(void, pixelStorei, "glPixelStorei", (GLenum name, GLint value))                                                  \
    X(void, readPixels, "glReadPixels",                                                                                \
      (GLint x, GLint y, GLsizei width, GLsizei height, GLenum format, GLenum type, void* pixels))                     \
    /* Drawing. */                                                                                                     \
    X(void, drawArrays, "glDrawArrays", (GLenum mode, GLint first, GLsizei count))                                     \
    X(void, drawElements, "glDrawElements", (GLenum mode, GLsizei count, GLenum type, const void* indices))            \
    /* Textures. */                                                                                                    \
    X(void, genTextures, "glGenTextures", (GLsizei count, GLuint * textures))                                          \
    X(void, deleteTextures, "glDeleteTextures", (GLsizei count, const GLuint* textures))                               \
    X(void, bindTexture, "glBindTexture", (GLenum target, GLuint texture))                                             \
    X(void, activeTexture, "glActiveTexture", (GLenum unit))                                                           \
    X(void, texParameteri, "glTexParameteri", (GLenum target, GLenum name, GLint value))                               \
    X(void, texParameterf, "glTexParameterf", (GLenum target, GLenum name, GLfloat value))                             \
    X(void, texImage2D, "glTexImage2D",                                                                                \
      (GLenum target, GLint level, GLint internalFormat, GLsizei width, GLsizei height, GLint border, GLenum format,   \
       GLenum type, const void* pixels))                                                                               \
    X(void, texSubImage2D, "glTexSubImage2D",                                                                          \
      (GLenum target, GLint level, GLint x, GLint y, GLsizei width, GLsizei height, GLenum format, GLenum type,        \
       const void* pixels))                                                                                            \
    X(void, generateMipmap, "glGenerateMipmap", (GLenum target))                                                       \
    /* Buffers and vertex attributes. */                                                                               \
    X(void, genBuffers, "glGenBuffers", (GLsizei count, GLuint * buffers))                                             \
    X(void, deleteBuffers, "glDeleteBuffers", (GLsizei count, const GLuint* buffers))                                  \
    X(void, bindBuffer, "glBindBuffer", (GLenum target, GLuint buffer))                                                \
    X(void, bufferData, "glBufferData", (GLenum target, GLsizeiptr size, const void* data, GLenum usage))              \
    X(void, bufferSubData, "glBufferSubData", (GLenum target, GLintptr offset, GLsizeiptr size, const void* data))     \
    X(void, vertexAttribPointer, "glVertexAttribPointer",                                                              \
      (GLuint index, GLint size, GLenum type, GLboolean normalized, GLsizei stride, const void* pointer))              \
    X(void, enableVertexAttribArray, "glEnableVertexAttribArray", (GLuint index))                                      \
    X(void, disableVertexAttribArray, "glDisableVertexAttribArray", (GLuint index))                                    \
    X(void, vertexAttrib4f, "glVertexAttrib4f", (GLuint index, GLfloat x, GLfloat y, GLfloat z, GLfloat w))            \
    /* Shaders and programs. */                                                                                        \
    X(GLuint, createShader, "glCreateShader", (GLenum type))                                                           \
    X(void, deleteShader, "glDeleteShader", (GLuint shader))                                                           \
    X(void, shaderSource, "glShaderSource",                                                                            \
      (GLuint shader, GLsizei count, const GLchar* const* strings, const GLint* lengths))                              \
    X(void, compileShader, "glCompileShader", (GLuint shader))                                                         \
    X(void, getShaderiv, "glGetShaderiv", (GLuint shader, GLenum name, GLint * value))                                 \
    X(void, getShaderInfoLog, "glGetShaderInfoLog", (GLuint shader, GLsizei size, GLsizei * length, GLchar * log))     \
    X(GLuint, createProgram, "glCreateProgram", ())                                                                    \
    X(void, deleteProgram, "glDeleteProgram", (GLuint program))                                                        \
    X(void, attachShader, "glAttachShader", (GLuint program, GLuint shader))                                           \
    X(void, bindAttribLocation, "glBindAttribLocation", (GLuint program, GLuint index, const GLchar* name))            \
    X(void, linkProgram, "glLinkProgram", (GLuint program))                                                            \
    X(void, getProgramiv, "glGetProgramiv", (GLuint program, GLenum name, GLint * value))                              \
    X(void, getProgramInfoLog, "glGetProgramInfoLog", (GLuint program, GLsizei size, GLsizei * length, GLchar * log))  \
    X(void, useProgram, "glUseProgram", (GLuint program))                                                              \
    X(GLint, getUniformLocation, "glGetUniformLocation", (GLuint program, const GLchar* name))                         \
    X(GLint, getAttribLocation, "glGetAttribLocation", (GLuint program, const GLchar* name))                           \
    /* Uniforms: a matrix's transpose must be kFalse (OpenGL ES 2.0 has no other); the matrices by columns. */         \
    X(void, uniform1i, "glUniform1i", (GLint location, GLint value))                                                   \
    X(void, uniform1iv, "glUniform1iv", (GLint location, GLsizei count, const GLint* values))                          \
    X(void, uniform1f, "glUniform1f", (GLint location, GLfloat x))                                                     \
    X(void, uniform2f, "glUniform2f", (GLint location, GLfloat x, GLfloat y))                                          \
    X(void, uniform3f, "glUniform3f", (GLint location, GLfloat x, GLfloat y, GLfloat z))                               \
    X(void, uniform4f, "glUniform4f", (GLint location, GLfloat x, GLfloat y, GLfloat z, GLfloat w))                    \
    X(void, uniform1fv, "glUniform1fv", (GLint location, GLsizei count, const GLfloat* values))                        \
    X(void, uniform2fv, "glUniform2fv", (GLint location, GLsizei count, const GLfloat* values))                        \
    X(void, uniform3fv, "glUniform3fv", (GLint location, GLsizei count, const GLfloat* values))                        \
    X(void, uniform4fv, "glUniform4fv", (GLint location, GLsizei count, const GLfloat* values))                        \
    X(void, uniformMatrix3fv, "glUniformMatrix3fv",                                                                    \
      (GLint location, GLsizei count, GLboolean transpose, const GLfloat* values))                                     \
    X(void, uniformMatrix4fv, "glUniformMatrix4fv",                                                                    \
      (GLint location, GLsizei count, GLboolean transpose, const GLfloat* values))                                     \
    /* Framebuffers and renderbuffers (pictures drawn off the window). */                                              \
    X(void, genFramebuffers, "glGenFramebuffers", (GLsizei count, GLuint * framebuffers))                              \
    X(void, deleteFramebuffers, "glDeleteFramebuffers", (GLsizei count, const GLuint* framebuffers))                   \
    X(void, bindFramebuffer, "glBindFramebuffer", (GLenum target, GLuint framebuffer))                                 \
    X(void, framebufferTexture2D, "glFramebufferTexture2D",                                                            \
      (GLenum target, GLenum attachment, GLenum textureTarget, GLuint texture, GLint level))                           \
    X(void, framebufferRenderbuffer, "glFramebufferRenderbuffer",                                                      \
      (GLenum target, GLenum attachment, GLenum renderbufferTarget, GLuint renderbuffer))                              \
    X(GLenum, checkFramebufferStatus, "glCheckFramebufferStatus", (GLenum target))                                     \
    X(void, genRenderbuffers, "glGenRenderbuffers", (GLsizei count, GLuint * renderbuffers))                           \
    X(void, deleteRenderbuffers, "glDeleteRenderbuffers", (GLsizei count, const GLuint* renderbuffers))                \
    X(void, bindRenderbuffer, "glBindRenderbuffer", (GLenum target, GLuint renderbuffer))                              \
    X(void, renderbufferStorage, "glRenderbufferStorage",                                                              \
      (GLenum target, GLenum internalFormat, GLsizei width, GLsizei height))

// The optional features: each on only when the context has all of its functions and says it has the feature (its
// version or its extension); off without them, and the picture works without (render-gl.md "The optional
// features").
struct Features
{
    // A multisampled framebuffer and its resolve (renderbufferStorageMultisample, blitFramebuffer): desktop GL,
    // OpenGL ES 3, or ES 2.0 with ANGLE's or NV's framebuffer_multisample and framebuffer_blit (and RGBA8).
    bool multisample = false;
    GLint maxSamples = 0;
    // Anisotropic filtering (kTextureMaxAnisotropy): EXT_ or ARB_texture_filter_anisotropic, or desktop GL 4.6.
    bool anisotropy = false;
    GLfloat maxAnisotropy = 1.0f;
    // Timer queries, the GPU's time (kTimeElapsed): desktop GL 3.3 (ARB_timer_query), on OpenGL ES
    // EXT_disjoint_timer_query, whose results are void while kGpuDisjoint reads true (timerDisjoint).
    bool timerQueries = false;
    bool timerDisjoint = false;
    // Indices of 32 bits (kUnsignedInt in drawElements): desktop GL, OpenGL ES 3, ES 2.0 with OES_element_index_uint.
    bool uint32Indices = false;
    // Textures of any size with mipmaps and repeat: desktop GL, OpenGL ES 3, ES 2.0 with OES_texture_npot (ES 2.0
    // without it: only clamp to edge and no mipmaps unless both sides are powers of two).
    bool npotTextures = false;
    // A renderbuffer of depth (24 bits) and stencil (8) in one (kDepth24Stencil8): desktop GL, OpenGL ES 3, ES 2.0
    // with OES_packed_depth_stencil.
    bool packedDepthStencil = false;
    // A renderbuffer of 24 bits of depth alone (kDepthComponent24): desktop GL, OpenGL ES 3, ES 2.0 with OES_depth24.
    bool depth24 = false;
    // A target's stencil tried in a renderbuffer of its own beside the 16-bit depth before the packed form. Off with
    // Apple's desktop OpenGL (4.1 over Metal), which calls such a framebuffer complete and ends the program at the
    // first draw into it; a test may turn it off (every target then as on the drivers that take only the packed form).
    bool stencilApart = false;
    // Draws from the program's own memory, no buffer bound: OpenGL ES 2.0 (desktop GL's core has only buffers).
    bool programArrays = false;
};

struct Functions
{
#define REBORN_GL_MEMBER(type, member, name, parameters) type(REBORN_GL_API* member) parameters = nullptr;
    REBORN_GL_REQUIRED_FUNCTIONS(REBORN_GL_MEMBER)
#undef REBORN_GL_MEMBER

    // glClearDepthf and glDepthRangef (OpenGL ES 2.0, desktop GL 4.1) or, where the driver has not those, the double
    // forms of desktop GL; one of each pair is there. Called through clearDepth and depthRange.
    void(REBORN_GL_API* clearDepthf)(GLfloat depth) = nullptr;
    void(REBORN_GL_API* clearDepthd)(GLdouble depth) = nullptr;
    void(REBORN_GL_API* depthRangef)(GLfloat nearValue, GLfloat farValue) = nullptr;
    void(REBORN_GL_API* depthRanged)(GLdouble nearValue, GLdouble farValue) = nullptr;

    // Desktop GL's core profile only (OpenGL ES 2.0 has none): one vertex array bound for good by load; the
    // extensions' list by its index.
    void(REBORN_GL_API* genVertexArrays)(GLsizei count, GLuint* arrays) = nullptr;
    void(REBORN_GL_API* bindVertexArray)(GLuint array) = nullptr;
    const GLubyte*(REBORN_GL_API* getStringi)(GLenum name, GLuint index) = nullptr;

    // The optional functions, null while their feature is off (Features).
    void(REBORN_GL_API* renderbufferStorageMultisample)(GLenum target, GLsizei samples, GLenum internalFormat,
                                                        GLsizei width, GLsizei height) = nullptr;
    void(REBORN_GL_API* blitFramebuffer)(GLint sourceX0, GLint sourceY0, GLint sourceX1, GLint sourceY1,
                                         GLint destinationX0, GLint destinationY0, GLint destinationX1,
                                         GLint destinationY1, GLbitfield mask, GLenum filter) = nullptr;
    void(REBORN_GL_API* genQueries)(GLsizei count, GLuint* queries) = nullptr;
    void(REBORN_GL_API* deleteQueries)(GLsizei count, const GLuint* queries) = nullptr;
    void(REBORN_GL_API* beginQuery)(GLenum target, GLuint query) = nullptr;
    void(REBORN_GL_API* endQuery)(GLenum target) = nullptr;
    void(REBORN_GL_API* getQueryObjectuiv)(GLuint query, GLenum name, GLuint* value) = nullptr;
    void(REBORN_GL_API* getQueryObjectui64v)(GLuint query, GLenum name, GLuint64* value) = nullptr;

    // The context's kind, set by load: OpenGL ES (its version string starts so) or desktop GL's core profile; its
    // version as the version string gives it (an ES 2.0 context asked for may be a later ES).
    bool es = false;
    int versionMajor = 0;
    int versionMinor = 0;
    // The window's own framebuffer and its renderbuffer, bound when nothing else is: 0, but on iOS ones that the window
    // made, whose swap shows the renderbuffer bound (load reads them, called right after the context was made).
    GLuint windowFramebuffer = 0;
    GLuint windowRenderbuffer = 0;
    // The format of a texture of one 8-bit channel, read in a shader as .r: LUMINANCE in OpenGL ES 2.0, RED in
    // desktop GL's core profile (which has no LUMINANCE).
    GLenum singleChannelFormat = kRed;
    Features features;
};

// The functions of the current context, its kind and version, and on desktop GL a vertex array bound. false when a
// required one is missing; its name in *missing. The optional features are looked for once here; with
// `optional` false none is (every feature off: the path without them, for tests).
bool load(Functions& functions, const char** missing, bool optional = true);

// A string of the context (kVendor, kRenderer, kVersion, ...), "" when the driver gives none.
const char* contextString(const Functions& functions, GLenum name);

// Whether the context names the extension (desktop GL: in getStringi's list; OpenGL ES: in kExtensions' string).
bool hasExtension(const Functions& functions, const char* name);

// The depth buffer's clear value and the depth range, through whichever form the context has.
void clearDepth(const Functions& functions, GLfloat depth);
void depthRange(const Functions& functions, GLfloat nearValue, GLfloat farValue);

// A buffer's data streamed anew (a buffer drawn once or a few times, then replaced): the old storage given up first
// so the driver need not wait for draws that still read it. The buffer is bound to `target` by the caller.
void streamData(const Functions& functions, GLenum target, GLsizeiptr size, const void* data);

// Corners or indices written anew for every picture. A small graphics chip's driver may take a glBufferData, or a write
// into what the chip still reads, as a reason to wait until the chip has drawn all it was given. So these are several
// buffers in turn whose storage stays, and where the context lets the draws read the program's own memory
// (Features::programArrays) a little of it goes into no buffer at all.
class StreamBuffer
{
public:
    enum class Data : uint8_t
    {
        Stays,  // where it is until the last draw that reads it was given
        Passes, // to be taken over at once, or read by many draws
    };
    // Bound to `target` with the data in it.
    void write(const Functions& functions, GLenum target, GLsizeiptr size, const void* data, Data what);
    // Bound again with what was written last.
    void bind(const Functions& functions, GLenum target) const;

    // What a draw or an attribute gives as the place of the byte `offset` of it while it is bound.
    const void* at(size_t offset) const
    {
        return own_ != nullptr ? own_ + offset : reinterpret_cast<const void*>(offset);
    }

    void destroy(const Functions& functions);

private:
    static constexpr size_t kBuffers = 3; // the picture shown, the one the chip draws, the one put together
    static constexpr GLsizeiptr kMostOwn =
        16 * 1024; // more of the program's memory costs the driver more than a buffer

    std::array<GLuint, kBuffers> names_{};
    std::array<GLsizeiptr, kBuffers> sizes_{};
    size_t now_ = 0;
    const char* own_ = nullptr;
};

// The sampling of the texture bound to kTexture2d.
enum class Filter : uint8_t
{
    Nearest,
    Linear,
    Mipmaps // linear within and between the levels (the levels made by generateMipmap or given)
};
enum class Wrap : uint8_t
{
    ClampToEdge,
    Repeat
};
// The filter and the wrapping; `anisotropy` above 1 with Features::anisotropy (cut to its maximum), ignored without.
void setSampling(const Functions& functions, Filter filter, Wrap wrap, GLfloat anisotropy = 1.0f);

// A picture drawn off the window: a colour texture (RGBA, 8 bits a channel) with a 16-bit depth renderbuffer, and
// when asked a stencil of 8 bits (its own renderbuffer, else one of depth (24 bits) and stencil packed, else none);
// with samples above 1 and Features::multisample, drawn into multisampled renderbuffers and resolved into the texture.
struct Target
{
    GLsizei width = 0;
    GLsizei height = 0;
    GLsizei samples = 0;    // the samples asked of the driver; 0: not multisampled
    GLuint framebuffer = 0; // where the picture is drawn: the multisampled one, or the texture's
    GLuint texture = 0;     // the picture (resolved)
    GLuint depth = 0;       // the depth renderbuffer of `framebuffer` (packed: its stencil too)
    GLuint stencil = 0;     // the stencil's own renderbuffer of `framebuffer`, 0 none or packed with the depth
    GLint depthBits = 0;    // the depth's bits: 16, or 24 packed with the stencil or alone
    GLint stencilBits = 0;  // the stencil's bits: 8, or 0 without
    GLuint colour = 0;      // multisampled: the colour renderbuffer
    GLuint resolve = 0;     // multisampled: the texture's framebuffer, the resolve's destination
};

// The target made (samples cut to Features::maxSamples; 0 or 1, or without the feature: not multisampled), with a
// stencil when `stencil` asks and the driver has one; without `depth` neither (a picture put together flat). false
// when the framebuffer is not complete (what was made is deleted).
bool makeTarget(const Functions& functions, Target& target, GLsizei width, GLsizei height, GLsizei samples = 0,
                bool stencil = false, bool depth = true);
// A multisampled target's picture resolved into its texture, kFramebuffer bound to the texture's framebuffer
// afterwards (to read it back); with a plain one only that binding.
void resolveTarget(const Functions& functions, const Target& target);
void deleteTarget(const Functions& functions, Target& target);

// A program from a vertex and a fragment shader written in GLSL ES 1.00 (without a #version line). The layer puts its
// header before each: on OpenGL ES "#version 100" and the fragment's output; on desktop GL GLSL 3.30 with `attribute`,
// `varying` and `texture2D` defined as its words. The fragment shader writes `fragmentColour`. The attributes get the
// indices of their place in `attributes`. 0 when a shader does not compile or the program does not link, the
// driver's log in `log` (cut to its size). `defines`: lines of #define put before both.
GLuint makeProgram(const Functions& functions, const char* vertexShader, const char* fragmentShader,
                   const char* const* attributes, size_t attributeCount, char* log, size_t logSize,
                   const char* defines = "");

} // namespace reborn::render::gl
