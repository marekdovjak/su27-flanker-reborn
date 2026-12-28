// The OpenGL functions of the phone's library for the GL layer (src/render/gl), which on every other platform asks the
// platform for them by their names (platform::glProcAddress): eglGetProcAddress gives only the extensions' here. The
// names are those of REBORN_GL_REQUIRED_FUNCTIONS (Gl.h); one that is missing is named by the layer's load. The SDK's
// headers: a Symbian part of the player (player.md "The menu").
#include <e32std.h>

#include <GLES2/gl2.h>

namespace reborn::platform
{

namespace
{
// The layer knows OpenGL ES by the first words of its version, as the specification has them; EKA2L1 leaves them out.
// This library is never another.
const GLubyte* Text(GLenum name)
{
    return name == GL_VERSION ? reinterpret_cast<const GLubyte*>("OpenGL ES 2.0") : glGetString(name);
}

// EKA2L1 knows no GL_STREAM_DRAW; it is only a hint of how often the data change.
void BufferData(GLenum target, GLsizeiptr size, const void* data, GLenum usage)
{
    glBufferData(target, size, data, usage == GL_STREAM_DRAW ? GL_DYNAMIC_DRAW : usage);
}

struct Named
{
    const char* name;
    void* function;
};
#define NAMED(function) {#function, reinterpret_cast<void*>(&function)}
const Named kFunctions[] = {{"glGetString", reinterpret_cast<void*>(&Text)},
                            NAMED(glGetError),
                            NAMED(glGetIntegerv),
                            NAMED(glGetFloatv),
                            NAMED(glEnable),
                            NAMED(glDisable),
                            NAMED(glFinish),
                            NAMED(glFlush),
                            NAMED(glViewport),
                            NAMED(glScissor),
                            NAMED(glClearColor),
                            NAMED(glClear),
                            NAMED(glColorMask),
                            NAMED(glDepthFunc),
                            NAMED(glDepthMask),
                            NAMED(glStencilFunc),
                            NAMED(glStencilOp),
                            NAMED(glStencilMask),
                            NAMED(glClearStencil),
                            NAMED(glCullFace),
                            NAMED(glFrontFace),
                            NAMED(glPolygonOffset),
                            NAMED(glBlendFunc),
                            NAMED(glBlendFuncSeparate),
                            NAMED(glBlendEquation),
                            NAMED(glLineWidth),
                            NAMED(glPixelStorei),
                            NAMED(glReadPixels),
                            NAMED(glDrawArrays),
                            NAMED(glDrawElements),
                            NAMED(glGenTextures),
                            NAMED(glDeleteTextures),
                            NAMED(glBindTexture),
                            NAMED(glActiveTexture),
                            NAMED(glTexParameteri),
                            NAMED(glTexParameterf),
                            NAMED(glTexImage2D),
                            NAMED(glTexSubImage2D),
                            NAMED(glGenerateMipmap),
                            NAMED(glGenBuffers),
                            NAMED(glDeleteBuffers),
                            NAMED(glBindBuffer),
                            {"glBufferData", reinterpret_cast<void*>(&BufferData)},
                            NAMED(glBufferSubData),
                            NAMED(glVertexAttribPointer),
                            NAMED(glEnableVertexAttribArray),
                            NAMED(glDisableVertexAttribArray),
                            NAMED(glVertexAttrib4f),
                            NAMED(glCreateShader),
                            NAMED(glDeleteShader),
                            NAMED(glShaderSource),
                            NAMED(glCompileShader),
                            NAMED(glGetShaderiv),
                            NAMED(glGetShaderInfoLog),
                            NAMED(glCreateProgram),
                            NAMED(glDeleteProgram),
                            NAMED(glAttachShader),
                            NAMED(glBindAttribLocation),
                            NAMED(glLinkProgram),
                            NAMED(glGetProgramiv),
                            NAMED(glGetProgramInfoLog),
                            NAMED(glUseProgram),
                            NAMED(glGetUniformLocation),
                            NAMED(glGetAttribLocation),
                            NAMED(glUniform1i),
                            NAMED(glUniform1iv),
                            NAMED(glUniform1f),
                            NAMED(glUniform2f),
                            NAMED(glUniform3f),
                            NAMED(glUniform4f),
                            NAMED(glUniform1fv),
                            NAMED(glUniform2fv),
                            NAMED(glUniform3fv),
                            NAMED(glUniform4fv),
                            NAMED(glUniformMatrix3fv),
                            NAMED(glUniformMatrix4fv),
                            NAMED(glGenFramebuffers),
                            NAMED(glDeleteFramebuffers),
                            NAMED(glBindFramebuffer),
                            NAMED(glFramebufferTexture2D),
                            NAMED(glFramebufferRenderbuffer),
                            NAMED(glCheckFramebufferStatus),
                            NAMED(glGenRenderbuffers),
                            NAMED(glDeleteRenderbuffers),
                            NAMED(glBindRenderbuffer),
                            NAMED(glRenderbufferStorage),
                            NAMED(glClearDepthf),
                            NAMED(glDepthRangef)};
#undef NAMED
} // namespace

void* glProcAddress(const char* name)
{
    const TPtrC8 wanted(reinterpret_cast<const TUint8*>(name));
    for (const Named& one : kFunctions)
    {
        if (wanted == TPtrC8(reinterpret_cast<const TUint8*>(one.name)))
        {
            return one.function;
        }
    }
    return nullptr;
}

} // namespace reborn::platform
