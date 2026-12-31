// The OpenGL functions of the phone's library for the GL layer (src/render/gl), which on every other platform asks the
// platform for them by their names (platform::glProcAddress): eglGetProcAddress gives only the extensions' here. The
// names are those of REBORN_GL_REQUIRED_FUNCTIONS (Gl.h); one that is missing is named by the layer's load. The SDK's
// headers: a Symbian part of the player (player.md "The menu").
#include "GlFunctions.h"

#include <e32std.h>
#include <f32file.h>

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

// EKA2L1 answers no question for the renderbuffer bound, remembered here, and for the samples of what is drawn into:
// the player draws into a texture of its own, which has none.
GLuint gRenderbuffer = 0;

void BindRenderbuffer(GLenum target, GLuint name)
{
    glBindRenderbuffer(target, name);
    gRenderbuffer = name;
}

// A flight's end deletes what it bound last: the next flight must not take that name for the window's own.
void DeleteRenderbuffers(GLsizei count, const GLuint* names)
{
    glDeleteRenderbuffers(count, names);

    for (GLsizei i = 0; i < count; ++i)
    {
        gRenderbuffer = names[i] == gRenderbuffer ? 0 : gRenderbuffer; // as the driver's own then
    }
}

// What is bound and whether it blends, kept here: asked for these the driver of a Nokia 808 waits until the chip has
// drawn all it was given (8 to 10 ms a question).
GLuint gFramebuffer = 0;
TBool gBlend = EFalse;

void BindFramebuffer(GLenum target, GLuint name)
{
    glBindFramebuffer(target, name);
    gFramebuffer = name;
}

void DeleteFramebuffers(GLsizei count, const GLuint* names)
{
    glDeleteFramebuffers(count, names);

    for (GLsizei i = 0; i < count; ++i)
    {
        gFramebuffer = names[i] == gFramebuffer ? 0 : gFramebuffer; // as the driver's own then
    }
}

void Enable(GLenum what)
{
    glEnable(what);
    gBlend = what == GL_BLEND ? ETrue : gBlend;
}

void Disable(GLenum what)
{
    glDisable(what);
    gBlend = what == GL_BLEND ? EFalse : gBlend;
}

void GetIntegerv(GLenum what, GLint* values)
{
    if (what == GL_FRAMEBUFFER_BINDING)
    {
        *values = static_cast<GLint>(gFramebuffer);
        return;
    }

    if (what == GL_BLEND)
    {
        *values = gBlend ? 1 : 0;
        return;
    }

    if (what == GL_RENDERBUFFER_BINDING)
    {
        *values = static_cast<GLint>(gRenderbuffer);
        return;
    }

    if (what == GL_SAMPLES)
    {
        *values = 0;
        return;
    }

    glGetIntegerv(what, values);
}

// The first draws of each program, for a phone whose driver may stop at one (player.md "The first draws"): with the
// file below on the card every program's making and first draw are written into it before the driver is asked and after
// it has finished; of the first draw a few corners alone, then the whole. The window's thread alone comes here.
_LIT(KFirstDraws, "E:\\Data\\Su27FlankerReborn\\User\\first-draws.txt");
const TInt kProgramsKept = 32;
const TInt kNamesLength = 80;
const GLsizei kFewCorners = 6;

struct Program
{
    GLuint name;
    TBool drawn;
    TInt length;
    char attributes[kNamesLength];
};

Program gPrograms[kProgramsKept];
TInt gProgramCount = 0;
GLuint gProgram = 0; // the one in use
TBool gWritten = EFalse;

TBool FirstDrawsAsked()
{
    RFs fs;

    if (fs.Connect() != KErrNone)
    {
        return EFalse;
    }

    TEntry entry;
    const TBool there = fs.Entry(KFirstDraws, entry) == KErrNone;

    fs.Close();

    return there;
}

// A line at the file's end, on the card before this returns.
void Write(const TDesC8& line)
{
    RFs fs;

    if (fs.Connect() != KErrNone)
    {
        return;
    }

    RFile file;

    if (file.Open(fs, KFirstDraws, EFileWrite) == KErrNone)
    {
        TInt end = 0;

        file.Seek(ESeekEnd, end);
        file.Write(line);
        file.Flush();
        file.Close();
    }

    fs.Close();
}

Program* Find(GLuint name)
{
    for (TInt i = 0; i < gProgramCount; ++i)
    {
        if (gPrograms[i].name == name)
        {
            return &gPrograms[i];
        }
    }

    return nullptr;
}

void WriteOf(const Program& program, const char* what, TInt number, TInt of)
{
    TBuf8<200> line;

    line.Copy(_L8("program "));
    line.AppendNum(static_cast<TInt>(program.name));
    line.Append(_L8(" ( "));
    line.Append(reinterpret_cast<const TUint8*>(program.attributes), program.length);
    line.Append(_L8("): "));
    line.Append(TPtrC8(reinterpret_cast<const TUint8*>(what)));
    line.Append(' ');
    line.AppendNum(number);
    line.Append(_L8(" of "));
    line.AppendNum(of);
    line.Append('\n');
    Write(line);
}

void BindAttribLocation(GLuint program, GLuint index, const char* name)
{
    glBindAttribLocation(program, index, name);

    if (!gWritten)
    {
        return;
    }

    Program* one = Find(program);

    if (one == nullptr && gProgramCount < kProgramsKept)
    {
        one = &gPrograms[gProgramCount++];
        one->name = program;
        one->drawn = EFalse;
        one->length = 0;
    }

    for (; one != nullptr && *name != 0 && one->length < kNamesLength - 1; ++name)
    {
        one->attributes[one->length++] = *name;
    }

    if (one != nullptr)
    {
        one->attributes[one->length++] = ' ';
    }
}

void LinkProgram(GLuint program)
{
    const Program* const one = gWritten ? Find(program) : nullptr;

    if (one != nullptr)
    {
        WriteOf(*one, "linked", 0, 1);
    }

    glLinkProgram(program);

    if (one != nullptr)
    {
        WriteOf(*one, "linked", 1, 1);
    }
}

void DeleteProgram(GLuint program)
{
    glDeleteProgram(program);

    Program* const one = Find(program);

    if (one != nullptr)
    {
        *one = gPrograms[--gProgramCount]; // its name may be given again
    }
}

void UseProgram(GLuint program)
{
    glUseProgram(program);
    gProgram = program;
}

// The program in use when this is its first draw, to be written; null otherwise.
Program* FirstDraw()
{
    Program* const one = gWritten ? Find(gProgram) : nullptr;

    if (one == nullptr || one->drawn)
    {
        return nullptr;
    }

    one->drawn = ETrue;

    return one;
}

void DrawArrays(GLenum mode, GLint first, GLsizei count)
{
    const Program* const one = FirstDraw();

    if (one != nullptr)
    {
        const GLsizei few = Min(count, kFewCorners);

        WriteOf(*one, "to draw", few, count);
        glDrawArrays(mode, first, few);
        glFinish();
        WriteOf(*one, "drawn", few, count);
    }

    glDrawArrays(mode, first, count);

    if (one != nullptr)
    {
        glFinish();
        WriteOf(*one, "drawn", count, count);
    }
}

void DrawElements(GLenum mode, GLsizei count, GLenum type, const void* indices)
{
    const Program* const one = FirstDraw();

    if (one != nullptr)
    {
        const GLsizei few = Min(count, kFewCorners);

        WriteOf(*one, "to draw", few, count);
        glDrawElements(mode, few, type, indices);
        glFinish();
        WriteOf(*one, "drawn", few, count);
    }

    glDrawElements(mode, count, type, indices);

    if (one != nullptr)
    {
        glFinish();
        WriteOf(*one, "drawn", count, count);
    }
}

struct Named
{
    const char* name;
    void* function;
};
#define NAMED(function) {#function, reinterpret_cast<void*>(&function)}
const Named kFunctions[] = {{"glGetString", reinterpret_cast<void*>(&Text)},
                            NAMED(glGetError),
                            {"glGetIntegerv", reinterpret_cast<void*>(&GetIntegerv)},
                            NAMED(glGetFloatv),
                            {"glEnable", reinterpret_cast<void*>(&Enable)},
                            {"glDisable", reinterpret_cast<void*>(&Disable)},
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
                            {"glDrawArrays", reinterpret_cast<void*>(&DrawArrays)},
                            {"glDrawElements", reinterpret_cast<void*>(&DrawElements)},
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
                            {"glDeleteProgram", reinterpret_cast<void*>(&DeleteProgram)},
                            NAMED(glAttachShader),
                            {"glBindAttribLocation", reinterpret_cast<void*>(&BindAttribLocation)},
                            {"glLinkProgram", reinterpret_cast<void*>(&LinkProgram)},
                            NAMED(glGetProgramiv),
                            NAMED(glGetProgramInfoLog),
                            {"glUseProgram", reinterpret_cast<void*>(&UseProgram)},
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
                            {"glDeleteFramebuffers", reinterpret_cast<void*>(&DeleteFramebuffers)},
                            {"glBindFramebuffer", reinterpret_cast<void*>(&BindFramebuffer)},
                            NAMED(glFramebufferTexture2D),
                            NAMED(glFramebufferRenderbuffer),
                            NAMED(glCheckFramebufferStatus),
                            NAMED(glGenRenderbuffers),
                            {"glDeleteRenderbuffers", reinterpret_cast<void*>(&DeleteRenderbuffers)},
                            {"glBindRenderbuffer", reinterpret_cast<void*>(&BindRenderbuffer)},
                            NAMED(glRenderbufferStorage),
                            NAMED(glClearDepthf),
                            NAMED(glDepthRangef)};
#undef NAMED
} // namespace

// By EGL_NOK_resource_profiling: pairs of a name and a value.
bool ChipMemory(EGLDisplay display, unsigned& used, unsigned& all)
{
    typedef EGLBoolean (*Query)(EGLDisplay, EGLint, EGLint*, EGLint, EGLint*);
    const EGLint kBoth = 3;       // EGL_PROF_QUERY_GLOBAL_BIT_NOK, EGL_PROF_QUERY_MEMORY_USAGE_BIT_NOK
    const EGLint kTotal = 0x3070; // EGL_PROF_TOTAL_MEMORY_NOK
    const EGLint kUsed = 0x3071;  // EGL_PROF_USED_MEMORY_NOK
    static const Query query = reinterpret_cast<Query>(eglGetProcAddress("eglQueryProfilingDataNOK"));
    EGLint data[128];
    EGLint count = 0;

    if (query == nullptr || !query(display, kBoth, data, 128, &count) || count < 4 || data[0] != kTotal ||
        data[2] != kUsed)
    {
        return false;
    }

    all = static_cast<unsigned>(data[1]) / 1024;
    used = static_cast<unsigned>(data[3]) / 1024;

    return true;
}

void BindTarget(GLuint name)
{
    BindFramebuffer(GL_FRAMEBUFFER, name);
}

void* glProcAddress(const char* name)
{
    const TPtrC8 wanted(reinterpret_cast<const TUint8*>(name));

    if (wanted == _L8("glCreateProgram")) // asked for once each time the layer is loaded, before any program
    {
        gWritten = FirstDrawsAsked();
    }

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
