// The M0 window test: a full-screen window straight from the window server (no Avkon, no application framework),
// EGL on it, an OpenGL ES 2.0 context, and a turning triangle. It checks its own picture (a pixel in the triangle and
// one in the corner, read back before each check frame is shown), logs every window server event, and writes
// everything into C:\Data\reborn-gles-<GLES_TAG>.txt and E:\Data. "-quiet" on the command line (a CODA run): draws for
// 10 s and ends. Otherwise it runs until Escape, the red key, a tap in the top-right corner, or 60 s. "-seconds=N"
// sets another limit (1 to 600 s). "-fill": measures the fill rate (whole-screen textured layers) instead. This code
// never leaves, but the system code it calls uses the cleanup stack: E32Main makes one and a trap; symbian-platform's
// main() start-up has its own. The same file builds with the SDK's toolchain (E32Main) and with symbian-platform
// (main()).

#include <apgwgnam.h>
#include <e32base.h>
#include <e32debug.h>
#include <e32keys.h>
#include <e32std.h>
#include <f32file.h>
#include <hal.h>
#include <w32std.h>

#include <EGL/egl.h>
#include <GLES2/gl2.h>

#ifndef GLES_TAG
#define GLES_TAG "unknown"
#endif

#ifndef GLES_UID3
#define GLES_UID3 0
#endif

namespace
{
_LIT(KResultFile, "C:\\Data\\reborn-gles-" GLES_TAG ".txt");
_LIT(KMassMemoryFile, "E:\\Data\\reborn-gles-" GLES_TAG ".txt");

const TInt kReportSize = 32 * 1024;
const TInt kQuietMicroseconds = 10 * 1000 * 1000;
const TInt kInteractiveMicroseconds = 60 * 1000 * 1000;
const TInt kExitCorner = 80;     // pixels: a tap in the top-right square of this size ends an interactive run
const TInt kMaxEventsLogged = 400;
const TInt kDragsPerLoggedDrag = 10;    // a drag sends one event per frame: only every 10th is logged

// The report: "name=value" lines in an 8-bit buffer. A line that does not fit is dropped and counted, never a panic.
class Report
{
public:
    TBool Create() { return iText.Create(kReportSize) == KErrNone; }
    void Close() { iText.Close(); }
    const TDesC8& Text() const { return iText; }
    TInt Dropped() const { return iDropped; }

    // Forwards to TDes8::Format(...), not FormatList(VA_LIST): symbian-platform's headers mangle VA_LIST
    // differently from the phone's euser export, so FormatList does not link with compiler B.
    template <typename... Arguments>
    void Line(const char* format, Arguments... arguments)
    {
        TBuf8<512> line;
        const TPtrC8 pattern(reinterpret_cast<const TUint8*>(format));
        line.Format(pattern, arguments...);
        line.Append('\n');
        Append(line);
    }

    // A long text (the extension list), cut to what is left.
    void Text(const char* name, const char* value)
    {
        TPtrC8 text(value ? reinterpret_cast<const TUint8*>(value) : reinterpret_cast<const TUint8*>("(null)"));
        Line("%s=%d chars", name, text.Length());
        TBuf8<64> head;
        head.Format(_L8("%s.text="), name);
        Append(head);
        const TInt room = iText.MaxLength() - iText.Length() - 1;
        Append(text.Left(room > 0 ? room : 0));
        Append(_L8("\n"));
    }

private:
    void Append(const TDesC8& text)
    {
        if (text.Length() > iText.MaxLength() - iText.Length())
        {
            ++iDropped;
            return;
        }
        iText.Append(text);
    }

    RBuf8 iText;
    TInt iDropped = 0;
};

// Names the window group as applications do (its application's UID and caption), so the task switcher lists it and
// starting it again from the menu brings this one to the front instead of a second copy. Leaves on no memory.
void NameForTaskList(RWsSession& ws, RWindowGroup& group)
{
    CApaWindowGroupName* name = CApaWindowGroupName::NewLC(ws);
    name->SetAppUid(TUid::Uid(GLES_UID3));
    name->SetCaptionL(_L("Reborn GLES " GLES_TAG));
    name->SetHidden(EFalse);
    name->SetSystem(EFalse);
    name->SetWindowGroupName(group);
    CleanupStack::PopAndDestroy(name);
}

TBool IsQuiet()
{
    TBuf<64> line;

    if (User::CommandLineLength() > line.MaxLength())
    {
        return EFalse;
    }

    User::CommandLine(line);
    return line.Find(_L("-quiet")) != KErrNotFound;
}

// "-seconds=N" on the command line: how long the run may last (1 to 600 s); 0 when not given.
TInt SecondsAsked()
{
    TBuf<64> line;

    if (User::CommandLineLength() > line.MaxLength())
    {
        return 0;
    }

    User::CommandLine(line);
    _LIT(KSeconds, "-seconds=");
    const TInt at = line.Find(KSeconds);

    if (at == KErrNotFound)
    {
        return 0;
    }

    TLex lex(line.Mid(at + KSeconds().Length()));
    TInt seconds = 0;

    if (lex.Val(seconds) != KErrNone || seconds < 1 || seconds > 600)
    {
        return 0;
    }

    return seconds;
}

TInt WriteFile(const TDesC8& text, const TDesC& path)
{
    RFs fs;
    TInt error = fs.Connect();

    if (error != KErrNone)
    {
        return error;
    }

    error = fs.MkDirAll(path);

    if (error == KErrNone || error == KErrAlreadyExists)
    {
        RFile file;
        error = file.Replace(fs, path, EFileWrite);

        if (error == KErrNone)
        {
            error = file.Write(text);

            if (error == KErrNone)
            {
                error = file.Flush();
            }

            file.Close();
        }
    }

    fs.Close();
    return error;
}

// Milliseconds since startTicks, from the nanokernel tick (its period read once from HAL).
TUint32 Milliseconds(TUint32 startTicks)
{
    static TInt period = 0;

    if (period == 0 && (HAL::Get(HAL::ENanoTickPeriod, period) != KErrNone || period <= 0))
    {
        period = 1000;
    }

    return static_cast<TUint32>((static_cast<TUint64>(User::NTickCount() - startTicks) * period) / 1000);
}

const char kVertexShader[] =
    "attribute vec2 a_position;\n"
    "attribute vec3 a_color;\n"
    "uniform float u_angle;\n"
    "uniform vec2 u_scale;\n"
    "varying vec3 v_color;\n"
    "void main() {\n"
    "  float c = cos(u_angle);\n"
    "  float s = sin(u_angle);\n"
    "  vec2 p = vec2(c * a_position.x - s * a_position.y, s * a_position.x + c * a_position.y);\n"
    "  gl_Position = vec4(p * u_scale, 0.0, 1.0);\n"
    "  v_color = a_color;\n"
    "}\n";

// The triangle is one flat green (so a pixel inside it has a known colour), the clear colour blue.
const char kFragmentShader[] =
    "precision mediump float;\n"
    "varying vec3 v_color;\n"
    "void main() {\n"
    "  gl_FragColor = vec4(v_color, 1.0);\n"
    "}\n";

GLuint CompileShader(Report& report, GLenum kind, const char* source, const char* name)
{
    const GLuint shader = glCreateShader(kind);
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);
    GLint compiled = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
    report.Line("gl.%s_compiled=%d", name, compiled);

    if (!compiled)
    {
        char log[256] = {};
        glGetShaderInfoLog(shader, sizeof(log) - 1, nullptr, log);
        report.Text(name, log);
    }

    return shader;
}

struct Pixel
{
    TUint8 r, g, b, a;
};

Pixel ReadPixel(TInt x, TInt y)
{
    Pixel pixel = {};
    glReadPixels(x, y, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, &pixel);
    return pixel;
}

// Close to the expected colour: a 16-bit surface rounds 255 to 248 or 252.
TBool Near(const Pixel& pixel, TInt r, TInt g, TInt b)
{
    return Abs(pixel.r - r) < 16 && Abs(pixel.g - g) < 16 && Abs(pixel.b - b) < 16;
}

void LogEvent(Report& report, TUint32 ms, const TWsEvent& event, TInt& logged, TInt& drags)
{
    if (event.Type() == EEventPointer && event.Pointer()->iType == TPointerEvent::EDrag &&
        drags++ % kDragsPerLoggedDrag != 0)
    {
        return;
    }

    if (logged >= kMaxEventsLogged)
    {
        return;
    }

    ++logged;

    switch (event.Type())
    {
    case EEventKey:
        report.Line("event=%u ms key code %d scan %d repeats %d", ms, event.Key()->iCode, event.Key()->iScanCode,
                    event.Key()->iRepeats);
        break;
    case EEventKeyDown:
        report.Line("event=%u ms key down scan %d", ms, event.Key()->iScanCode);
        break;
    case EEventKeyUp:
        report.Line("event=%u ms key up scan %d", ms, event.Key()->iScanCode);
        break;
    case EEventPointer:
        report.Line("event=%u ms pointer type %d at %d,%d", ms, event.Pointer()->iType,
                    event.Pointer()->iPosition.iX, event.Pointer()->iPosition.iY);
        break;
    case EEventFocusGained:
        report.Line("event=%u ms focus gained", ms);
        break;
    case EEventFocusLost:
        report.Line("event=%u ms focus lost", ms);
        break;
    case EEventScreenDeviceChanged:
        report.Line("event=%u ms screen device changed", ms);
        break;
    case EEventWindowVisibilityChanged:
        report.Line("event=%u ms visibility flags 0x%x", ms, event.VisibilityChanged()->iFlags);
        break;
    default:
        report.Line("event=%u ms type %d", ms, event.Type());
        break;
    }
}

// A string from EGL or GL for the report: they may give null (an error, or an emulator that does not fill them in).
const char* Text(const char* text)
{
    return text != nullptr ? text : "(null)";
}

const char* Text(const GLubyte* text)
{
    return Text(reinterpret_cast<const char*>(text));
}

// "-fill" on the command line: measure the fill rate instead of the turning triangle.
TBool IsFill()
{
    TBuf<64> line;

    if (User::CommandLineLength() > line.MaxLength())
    {
        return EFalse;
    }

    User::CommandLine(line);
    return line.Find(_L("-fill")) != KErrNotFound;
}

// The fast counter's frequency, read once; 0 when HAL does not give it (spans are then reported as 0, not guessed).
TInt FastCounterFrequency()
{
    static TInt frequency = -1;

    if (frequency < 0 && (HAL::Get(HAL::EFastCounterFrequency, frequency) != KErrNone || frequency <= 0))
    {
        frequency = 0;
    }

    return frequency;
}

// Microseconds since a FastCounter() value: the raw ticks are subtracted first, so the counter's wrap does no harm.
TUint32 MicrosecondsSince(TUint32 ticks)
{
    const TInt frequency = FastCounterFrequency();
    const TUint32 elapsed = User::FastCounter() - ticks;
    return frequency > 0 ? static_cast<TUint32>((static_cast<TUint64>(elapsed) * 1000000u) / frequency) : 0u;
}

const char kFillVertexShader[] =
    "attribute vec2 a_position;\n"
    "attribute vec2 a_uv;\n"
    "varying vec2 v_uv;\n"
    "void main() {\n"
    "  gl_Position = vec4(a_position, 0.0, 1.0);\n"
    "  v_uv = a_uv;\n"
    "}\n";

const char kFillFragmentShader[] =
    "precision mediump float;\n"
    "uniform sampler2D u_texture;\n"
    "varying vec2 v_uv;\n"
    "void main() {\n"
    "  gl_FragColor = texture2D(u_texture, v_uv);\n"
    "}\n";

GLuint CompileShader(Report& report, GLenum kind, const char* source, const char* name);

// The fill rate: whole-screen layers of a repeated 256x256 texture, drawn and finished (glFinish, no swap, so the
// display's refresh does not cap it); RGB565, RGBA8888, and RGBA8888 blended. The time of one whole screen, and how
// many fit in a 60 Hz frame.
void RunFill(Report& report, EGLint width, EGLint height)
{
    const TInt side = 256;
    TUint16* rgb565 = static_cast<TUint16*>(User::Alloc(side * side * 2));
    TUint32* rgba = static_cast<TUint32*>(User::Alloc(side * side * 4));

    if (rgb565 == nullptr || rgba == nullptr)
    {
        report.Line("fill.error=no memory");
        User::Free(rgb565);
        User::Free(rgba);
        return;
    }

    for (TInt y = 0; y < side; ++y)
    {
        for (TInt x = 0; x < side; ++x)
        {
            const TUint32 r = x & 0xFF;
            const TUint32 g = y & 0xFF;
            const TUint32 b = (x ^ y) & 0xFF;
            rgb565[y * side + x] = static_cast<TUint16>(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
            rgba[y * side + x] = r | (g << 8) | (b << 16) | (0x80u << 24);
        }
    }

    GLuint textures[2];
    glGenTextures(2, textures);
    glBindTexture(GL_TEXTURE_2D, textures[0]);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, side, side, 0, GL_RGB, GL_UNSIGNED_SHORT_5_6_5, rgb565);
    glBindTexture(GL_TEXTURE_2D, textures[1]);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, side, side, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    User::Free(rgb565);
    User::Free(rgba);

    for (TInt i = 0; i < 2; ++i)
    {
        glBindTexture(GL_TEXTURE_2D, textures[i]);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    }

    const GLuint vertex = CompileShader(report, GL_VERTEX_SHADER, kFillVertexShader, "fill.vertex_shader");
    const GLuint fragment = CompileShader(report, GL_FRAGMENT_SHADER, kFillFragmentShader, "fill.fragment_shader");
    const GLuint program = glCreateProgram();
    glAttachShader(program, vertex);
    glAttachShader(program, fragment);
    glBindAttribLocation(program, 0, "a_position");
    glBindAttribLocation(program, 1, "a_uv");
    glLinkProgram(program);
    GLint linked = 0;
    glGetProgramiv(program, GL_LINK_STATUS, &linked);
    report.Line("fill.program_linked=%d", linked);

    if (linked)
    {
        glUseProgram(program);
        glUniform1i(glGetUniformLocation(program, "u_texture"), 0);
        static const GLfloat positions[] = {-1.0f, -1.0f, 1.0f, -1.0f, -1.0f, 1.0f, 1.0f, 1.0f};
        static const GLfloat uvs[] = {0.0f, 0.0f, 2.0f, 0.0f, 0.0f, 3.0f, 2.0f, 3.0f};
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, positions);
        glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 0, uvs);
        glEnableVertexAttribArray(0);
        glEnableVertexAttribArray(1);
        report.Line("fill.counter_hz=%d", FastCounterFrequency());

        struct Case
        {
            const char* name;
            TInt texture;
            TBool blend;
        };

        const Case cases[] = {{"rgb565", 0, EFalse}, {"rgba8888", 1, EFalse}, {"rgba8888_blend", 1, ETrue}};
        const TInt layerCounts[] = {1, 4, 16};

        // Every case on one target of the given size (the current framebuffer).
        const auto measure = [&](const char* target, TInt targetWidth, TInt targetHeight) {
            glViewport(0, 0, targetWidth, targetHeight);
            report.Line("fill.%s.size=%dx%d", target, targetWidth, targetHeight);

            for (const Case& c : cases)
            {
                glBindTexture(GL_TEXTURE_2D, textures[c.texture]);

                if (c.blend)
                {
                    glEnable(GL_BLEND);
                    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
                }
                else
                {
                    glDisable(GL_BLEND);
                }

                TUint32 perFrame16 = 0;

                for (TInt layers : layerCounts)
                {
                    TUint32 start = 0;

                    // Two frames to warm up, then ten timed.
                    for (TInt frame = 0; frame < 12; ++frame)
                    {
                        if (frame == 2)
                        {
                            start = User::FastCounter();
                        }

                        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

                        for (TInt layer = 0; layer < layers; ++layer)
                        {
                            glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
                        }

                        glFinish();
                    }

                    const TUint32 perFrame = MicrosecondsSince(start) / 10;
                    report.Line("fill.%s.%s.%d_layers_us=%u", target, c.name, layers, perFrame);
                    perFrame16 = perFrame;
                }

                // One whole target from the 16-layer frames (the clear and the finish shared out), and how many fit
                // in the 16.7 ms of a 60 Hz frame.
                const TUint32 perScreen = perFrame16 / 16;
                report.Line("fill.%s.%s.us_per_screen=%u", target, c.name, perScreen);
                report.Line("fill.%s.%s.screens_per_60hz_frame_x10=%u", target, c.name,
                            perScreen ? 166667u / perScreen : 0u);
                report.Line("fill.%s.%s.megapixels_per_s=%u", target, c.name,
                            perScreen ? static_cast<TUint32>(targetWidth * targetHeight) / perScreen : 0u);
            }

            glDisable(GL_BLEND);
        };

        measure("window", width, height);

        // The game's 640x360 in landscape, whatever the window's orientation: an RGB565 texture as the target.
        GLuint target = 0;
        GLuint framebuffer = 0;
        glGenTextures(1, &target);
        glBindTexture(GL_TEXTURE_2D, target);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, 640, 360, 0, GL_RGB, GL_UNSIGNED_SHORT_5_6_5, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glGenFramebuffers(1, &framebuffer);
        glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, target, 0);
        const GLenum complete = glCheckFramebufferStatus(GL_FRAMEBUFFER);
        report.Line("fill.texture640x360.status=0x%x", complete);

        if (complete == GL_FRAMEBUFFER_COMPLETE)
        {
            measure("texture640x360", 640, 360);
        }

        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glDeleteFramebuffers(1, &framebuffer);
        glDeleteTextures(1, &target);
        glViewport(0, 0, width, height);
    }

    report.Line("fill.gl_error=0x%x", glGetError());
    glDeleteProgram(program);
    glDeleteShader(vertex);
    glDeleteShader(fragment);
    glDeleteTextures(2, textures);
}

// Everything after the window exists; returns how the run ended (for the report).
const char* DrawLoop(Report& report, RWsSession& ws, CWsScreenDevice& screen, RWindow& window, TInt groupId,
                     TBool quiet)
{
    TSize size = window.Size();
    EGLDisplay display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    EGLint major = 0;
    EGLint minor = 0;

    if (display == EGL_NO_DISPLAY || !eglInitialize(display, &major, &minor))
    {
        report.Line("egl.error=0x%x", eglGetError());
        return "eglInitialize failed";
    }

    report.Line("egl.version=%d.%d", major, minor);
    report.Line("egl.vendor=%s", Text(eglQueryString(display, EGL_VENDOR)));
    report.Line("egl.version_string=%s", Text(eglQueryString(display, EGL_VERSION)));
    report.Line("egl.client_apis=%s", Text(eglQueryString(display, EGL_CLIENT_APIS)));
    report.Text("egl.extensions", eglQueryString(display, EGL_EXTENSIONS));

    const EGLint wanted[] = {EGL_SURFACE_TYPE, EGL_WINDOW_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT,
                             EGL_RED_SIZE, 5, EGL_GREEN_SIZE, 6, EGL_BLUE_SIZE, 5, EGL_DEPTH_SIZE, 16, EGL_NONE};
    EGLConfig configs[16];
    EGLint count = 0;

    if (!eglChooseConfig(display, wanted, configs, 16, &count) || count == 0)
    {
        report.Line("egl.error=0x%x", eglGetError());
        eglTerminate(display);
        return "no EGL configuration";
    }

    report.Line("egl.configs=%d", count);

    for (TInt i = 0; i < count; ++i)
    {
        EGLint r, g, b, a, depth, stencil, samples, id;
        eglGetConfigAttrib(display, configs[i], EGL_RED_SIZE, &r);
        eglGetConfigAttrib(display, configs[i], EGL_GREEN_SIZE, &g);
        eglGetConfigAttrib(display, configs[i], EGL_BLUE_SIZE, &b);
        eglGetConfigAttrib(display, configs[i], EGL_ALPHA_SIZE, &a);
        eglGetConfigAttrib(display, configs[i], EGL_DEPTH_SIZE, &depth);
        eglGetConfigAttrib(display, configs[i], EGL_STENCIL_SIZE, &stencil);
        eglGetConfigAttrib(display, configs[i], EGL_SAMPLES, &samples);
        eglGetConfigAttrib(display, configs[i], EGL_CONFIG_ID, &id);
        report.Line("egl.config.%d=id %d rgba %d%d%d%d depth %d stencil %d samples %d", i, id, r, g, b, a, depth,
                    stencil, samples);
    }

    EGLSurface surface = eglCreateWindowSurface(display, configs[0], &window, nullptr);

    if (surface == EGL_NO_SURFACE)
    {
        report.Line("egl.error=0x%x", eglGetError());
        eglTerminate(display);
        return "eglCreateWindowSurface failed";
    }

    eglBindAPI(EGL_OPENGL_ES_API);
    const EGLint contextAttributes[] = {EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE};
    EGLContext context = eglCreateContext(display, configs[0], EGL_NO_CONTEXT, contextAttributes);

    if (context == EGL_NO_CONTEXT || !eglMakeCurrent(display, surface, surface, context))
    {
        report.Line("egl.error=0x%x", eglGetError());
        eglDestroySurface(display, surface);
        eglTerminate(display);
        return "no GLES 2.0 context";
    }

    EGLint width = 0;
    EGLint height = 0;
    eglQuerySurface(display, surface, EGL_WIDTH, &width);
    eglQuerySurface(display, surface, EGL_HEIGHT, &height);
    report.Line("egl.surface=%dx%d", width, height);
    report.Line("gl.vendor=%s", Text(glGetString(GL_VENDOR)));
    report.Line("gl.renderer=%s", Text(glGetString(GL_RENDERER)));
    report.Line("gl.version=%s", Text(glGetString(GL_VERSION)));
    report.Line("gl.shading_language=%s", Text(glGetString(GL_SHADING_LANGUAGE_VERSION)));
    report.Text("gl.extensions", Text(glGetString(GL_EXTENSIONS)));
    GLint value = 0;
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &value);
    report.Line("gl.max_texture_size=%d", value);
    glGetIntegerv(GL_MAX_VERTEX_ATTRIBS, &value);
    report.Line("gl.max_vertex_attribs=%d", value);
    glGetIntegerv(GL_MAX_TEXTURE_IMAGE_UNITS, &value);
    report.Line("gl.max_texture_units=%d", value);
    GLint range[2] = {};
    GLint precision = 0;
    glGetShaderPrecisionFormat(GL_FRAGMENT_SHADER, GL_HIGH_FLOAT, range, &precision);
    report.Line("gl.fragment_highp_float=range %d,%d precision %d", range[0], range[1], precision);

    const GLuint vertex = CompileShader(report, GL_VERTEX_SHADER, kVertexShader, "vertex_shader");
    const GLuint fragment = CompileShader(report, GL_FRAGMENT_SHADER, kFragmentShader, "fragment_shader");
    const GLuint program = glCreateProgram();
    glAttachShader(program, vertex);
    glAttachShader(program, fragment);
    glBindAttribLocation(program, 0, "a_position");
    glBindAttribLocation(program, 1, "a_color");
    glLinkProgram(program);
    GLint linked = 0;
    glGetProgramiv(program, GL_LINK_STATUS, &linked);
    report.Line("gl.program_linked=%d", linked);

    if (!linked)
    {
        char log[256] = {};
        glGetProgramInfoLog(program, sizeof(log) - 1, nullptr, log);
        report.Text("gl.program_log", log);
        glDeleteProgram(program);
        glDeleteShader(vertex);
        glDeleteShader(fragment);
        eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
        eglDestroyContext(display, context);
        eglDestroySurface(display, surface);
        eglTerminate(display);
        return "shaders failed";
    }

    glUseProgram(program);
    const GLint angleLocation = glGetUniformLocation(program, "u_angle");
    const GLint scaleLocation = glGetUniformLocation(program, "u_scale");

    // Centred on the origin, so the screen's centre stays inside the triangle at every angle.
    static const GLfloat positions[] = {0.0f, 0.8f, -0.7f, -0.4f, 0.7f, -0.4f};
    static const GLfloat colors[] = {0.0f, 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 1.0f, 0.0f};
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, positions);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 0, colors);
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);
    glViewport(0, 0, width, height);
    // Keeps the triangle's shape on a screen that is not square.
    const auto keepShape = [&]() {
        const GLfloat shorter = static_cast<GLfloat>(width < height ? width : height);
        glUniform2f(scaleLocation, shorter / width, shorter / height);
    };
    keepShape();

    // The screen turned (the E7's keyboard slid out, the 808 turned on its side): the window server hides a window
    // group whose screen mode is not the current one and takes its focus, so the application follows the mode, the
    // window takes the new size and EGL gets a new surface for it.
    TBool current = ETrue;    // the context is current on a valid surface
    TBool timeNextSwap = EFalse;    // the first swap after a screen change is timed
    const auto followScreen = [&](TUint32 ms) -> TBool {
        const TUint32 began = User::FastCounter();
        const TInt mode = screen.CurrentScreenMode();
        screen.SetAppScreenMode(mode);
        TPixelsAndRotation sizeAndRotation;
        screen.GetScreenModeSizeAndRotation(mode, sizeAndRotation);
        size = sizeAndRotation.iPixelSize;
        window.SetExtent(TPoint(0, 0), size);
        ws.Flush();
        const TUint32 extentUs = MicrosecondsSince(began);
        const TUint32 extentDone = User::FastCounter();
        eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
        current = EFalse;
        eglDestroySurface(display, surface);
        surface = eglCreateWindowSurface(display, configs[0], &window, nullptr);
        const TUint32 surfaceUs = MicrosecondsSince(extentDone);
        const TUint32 surfaceDone = User::FastCounter();

        if (surface == EGL_NO_SURFACE || !eglMakeCurrent(display, surface, surface, context))
        {
            report.Line("screen.error=%u ms egl 0x%x", ms, eglGetError());
            return EFalse;
        }

        current = ETrue;
        report.Line("screen.timing=mode and extent %u us, new surface %u us, make current %u us", extentUs, surfaceUs,
                    MicrosecondsSince(surfaceDone));
        timeNextSwap = ETrue;

        eglQuerySurface(display, surface, EGL_WIDTH, &width);
        eglQuerySurface(display, surface, EGL_HEIGHT, &height);
        glViewport(0, 0, width, height);
        keepShape();
        report.Line("screen.change=%u ms mode %d rotation %d size %dx%d surface %dx%d", ms, mode,
                    static_cast<TInt>(sizeAndRotation.iRotation), size.iWidth, size.iHeight, width, height);
        return ETrue;
    };
    glClearColor(0.0f, 0.0f, 1.0f, 1.0f);
    report.Line("gl.error_after_setup=0x%x", glGetError());

    // -fill: the fill rate instead of the triangle; the loop below then does not run.
    const TBool fill = IsFill();

    if (fill)
    {
        RunFill(report, width, height);
        glUseProgram(program);
    }

    TRequestStatus eventStatus;
    ws.EventReady(&eventStatus);
    TBool armed = ETrue;    // an EventReady request is outstanding (or completed and not yet consumed)
    const TUint32 start = User::NTickCount();
    const TInt seconds = SecondsAsked();
    const TUint32 limit = fill          ? 0u
                          : seconds > 0 ? static_cast<TUint32>(seconds) * 1000u
                                        : static_cast<TUint32>((quiet ? kQuietMicroseconds : kInteractiveMicroseconds) / 1000);
    report.Line("run.limit_ms=%u", limit);
    static const char kTimeLimit[] = "time limit";
    const char* ending = kTimeLimit;    // anything else: the run ends now
    TInt frames = 0;
    TInt checks = 0;
    TInt checksPassed = 0;
    TInt logged = 0;
    TInt swapFailures = 0;
    TUint32 slowestFrame = 0;
    TUint32 previous = 0;
    // Stutter, which an average hides: frames longer than 25, 40 and 100 ms, and the first slow ones with their time.
    TInt over25 = 0;
    TInt over40 = 0;
    TInt over100 = 0;
    TInt slowLogged = 0;

    // Without the focus (sent to the background, a system dialog on top) nothing is drawn: the window server
    // throttles a hidden window's swaps to one in about 800 ms, and a game must not burn the battery there.
    // Started on a locked phone or behind another application, the window has no focus and gets no FocusLost.
    TBool paused = ws.GetFocusWindowGroup() != groupId;
    TUint32 pausedAt = 0;
    TUint32 pausedMs = 0;
    TInt pauses = paused ? 1 : 0;
    report.Line("run.focused_at_start=%s", paused ? "no" : "yes");
    TInt drags = 0;

    while (Milliseconds(start) < limit)
    {
        if (paused)
        {
            User::After(50000);
            previous = Milliseconds(start);
        }
        else
        {
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
            glUniform1f(angleLocation, static_cast<GLfloat>(frames) * 0.02f);
            glDrawArrays(GL_TRIANGLES, 0, 3);

            // Every 60th frame: the centre must be the triangle's green, the corner the clear blue.
            if (frames % 60 == 0)
            {
                const Pixel centre = ReadPixel(width / 2, height / 2);
                const Pixel corner = ReadPixel(2, 2);
                const TBool passed = Near(centre, 0, 255, 0) && Near(corner, 0, 0, 255);
                ++checks;
                checksPassed += passed ? 1 : 0;

                if (checks <= 3)
                {
                    report.Line("check.%d=frame %d centre %d,%d,%d corner %d,%d,%d %s", checks, frames, centre.r, centre.g,
                                centre.b, corner.r, corner.g, corner.b, passed ? "ok" : "WRONG");
                }
            }

            // A failed swap (EGL_CONTEXT_LOST after a power event, a bad surface) ends the run: nothing after it
            // would be a measurement. Only shown frames are counted.
            const TUint32 swapBegan = User::FastCounter();
            const TBool swapped = eglSwapBuffers(display, surface);

            if (timeNextSwap)
            {
                report.Line("screen.first_swap_us=%u", MicrosecondsSince(swapBegan));
                timeNextSwap = EFalse;
            }

            if (!swapped)
            {
                ++swapFailures;
                report.Line("egl.swap_error=0x%x at frame %d", eglGetError(), frames);
                ending = "swap failed";
                break;
            }

            ++frames;
            const TUint32 now = Milliseconds(start);

            // Keeps the screen lit and the phone from locking itself while the test runs (as a game must).
            if (frames % 30 == 0)
            {
                User::ResetInactivityTime();
            }

            if (frames > 1)
            {
                const TUint32 frameMs = now - previous;
                slowestFrame = frameMs > slowestFrame ? frameMs : slowestFrame;
                over25 += frameMs > 25 ? 1 : 0;
                over40 += frameMs > 40 ? 1 : 0;
                over100 += frameMs > 100 ? 1 : 0;

                if (frameMs > 40 && slowLogged < 20)
                {
                    ++slowLogged;
                    report.Line("slow.%d=frame %d at %u ms took %u ms%s", slowLogged, frames, now, frameMs,
                                (frames - 1) % 60 == 0 ? " (pixel check)" : "");
                }
            }

            previous = now;
        }

        while (armed && eventStatus != KRequestPending && ending == kTimeLimit)
        {
            User::WaitForRequest(eventStatus);

            if (eventStatus.Int() != KErrNone)
            {
                report.Line("ws.event_error=%d", eventStatus.Int());
                armed = EFalse;
                ending = "event error";
                break;
            }

            TWsEvent event;
            ws.GetEvent(event);
            LogEvent(report, Milliseconds(start), event, logged, drags);
            ws.EventReady(&eventStatus);

            if (event.Type() == EEventFocusLost && !paused)
            {
                paused = ETrue;
                pausedAt = Milliseconds(start);
                ++pauses;
            }
            else if (event.Type() == EEventFocusGained && paused)
            {
                paused = EFalse;
                pausedMs += Milliseconds(start) - pausedAt;
                previous = Milliseconds(start);
            }

            if (event.Type() == EEventScreenDeviceChanged && !followScreen(Milliseconds(start)))
            {
                ending = "surface lost";
            }
            else if (!quiet && event.Type() == EEventKey &&
                (event.Key()->iCode == EKeyEscape || event.Key()->iCode == EKeyNo))
            {
                ending = "key";
            }
            else if (!quiet && event.Type() == EEventPointer && event.Pointer()->iType == TPointerEvent::EButton1Up &&
                     event.Pointer()->iPosition.iX >= size.iWidth - kExitCorner &&
                     event.Pointer()->iPosition.iY < kExitCorner)
            {
                ending = "corner tap";
            }
        }

        if (ending != kTimeLimit)
        {
            break;
        }
    }

    const TUint32 elapsed = Milliseconds(start);

    if (armed)
    {
        ws.EventReadyCancel();
        User::WaitForRequest(eventStatus);
    }

    if (paused)
    {
        pausedMs += elapsed - pausedAt;
    }

    report.Line("run.frames=%d", frames);
    report.Line("run.ms=%u", elapsed);
    report.Line("run.pauses=%d", pauses);
    report.Line("run.paused_ms=%u", pausedMs);
    report.Line("run.drags=%d", drags);
    report.Line("run.fps_x10=%u", elapsed ? static_cast<TUint32>(frames) * 10000u / elapsed : 0u);
    report.Line("run.slowest_frame_ms=%u", slowestFrame);
    report.Line("run.frames_over_25ms=%d", over25);
    report.Line("run.frames_over_40ms=%d", over40);
    report.Line("run.frames_over_100ms=%d", over100);
    report.Line("run.swap_failures=%d", swapFailures);
    report.Line("run.events_logged=%d", logged);
    report.Line("check.passed=%d of %d", checksPassed, checks);
    // GL calls only with the context current: a failed screen change leaves it without a surface.
    if (current)
    {
        report.Line("gl.error_at_end=0x%x", glGetError());
        glDeleteProgram(program);
        glDeleteShader(vertex);
        glDeleteShader(fragment);
    }

    eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    eglDestroyContext(display, context);

    if (surface != EGL_NO_SURFACE)
    {
        eglDestroySurface(display, surface);
    }

    eglTerminate(display);
    return ending;
}

TInt Run()
{
    Report report;

    if (!report.Create())
    {
        return KErrNoMemory;
    }

    const TBool quiet = IsQuiet();
    report.Line("gles.tag=%s", GLES_TAG);
    report.Line("gles.mode=%s", quiet ? "quiet" : "interactive");
    const char* ending = "no window server";

    RWsSession ws;
    TInt error = ws.Connect();

    if (error == KErrNone)
    {
        CWsScreenDevice* screen = new CWsScreenDevice(ws);
        RWindowGroup group(ws);
        RWindow window(ws);

        if (screen == nullptr || screen->Construct() != KErrNone)
        {
            ending = "no screen device";
        }
        else if ((error = group.Construct(reinterpret_cast<TUint32>(&group), ETrue)) != KErrNone)
        {
            report.Line("ws.group_error=%d", error);
            ending = "no window group";
        }
        else
        {
#if !defined(GLES_ENTRY_MAIN)
            // Without memory for the name the test goes on unnamed: a leave must not skip the report.
            TRAPD(nameError, NameForTaskList(ws, group));
            report.Line("ws.task_list_name=%d", nameError);
#else
            // symbian-platform's plain start-up does not survive a leave from system code (it ended the test without
            // a report on the 808): no task list name with compiler B for now.
            group.SetName(_L("Reborn GLES " GLES_TAG));
#endif
            group.SetOrdinalPosition(0);
            group.EnableScreenChangeEvents();
            screen->SetAppScreenMode(screen->CurrentScreenMode());
            const TSize size = screen->SizeInPixels();
            report.Line("ws.screen_mode=%d of %d", screen->CurrentScreenMode(), screen->NumScreenModes());
            report.Line("ws.screen=%dx%d", size.iWidth, size.iHeight);
            report.Line("ws.display_mode=%d", screen->DisplayMode());

            if ((error = window.Construct(group, reinterpret_cast<TUint32>(&window))) != KErrNone)
            {
                report.Line("ws.window_error=%d", error);
                ending = "no window";
            }
            else
            {
                window.SetExtent(TPoint(0, 0), size);
                window.PointerFilter(EPointerFilterDrag, 0);
                window.EnableVisibilityChangeEvents();
                window.Activate();
                ws.Flush();
                ending = DrawLoop(report, ws, *screen, window, group.Identifier(), quiet);
                window.Close();
            }

            group.Close();
        }

        delete screen;
        ws.Close();
    }
    else
    {
        report.Line("ws.connect_error=%d", error);
    }

    report.Line("gles.ending=%s", ending);
    report.Line("gles.lines_dropped=%d", report.Dropped());
    report.Line("gles.end=ok");
    const TInt written = WriteFile(report.Text(), KResultFile);
    const TInt massMemory = WriteFile(report.Text(), KMassMemoryFile);
    RDebug::Printf("reborn_gles %s: %s, write C: %d, E: %d", GLES_TAG, ending, written, massMemory);
    report.Close();
    return written;
}
} // namespace

#if defined(GLES_ENTRY_MAIN)
// symbian-platform's start-up gives main() a cleanup stack and catches leaves itself (and has no TTrap to link).
int main()
{
    return Run();
}
#else
// The window server's and EGL's own code uses the cleanup stack, so the thread needs one and a trap around the run:
// without them it panics E32USER-CBase 69 at the first such call.
GLDEF_C TInt E32Main()
{
    CTrapCleanup* cleanup = CTrapCleanup::New();

    if (cleanup == nullptr)
    {
        return KErrNoMemory;
    }

    TInt result = KErrNone;
    TRAPD(leave, result = Run());
    delete cleanup;
    return leave != KErrNone ? leave : result;
}
#endif
