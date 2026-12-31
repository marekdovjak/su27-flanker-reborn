#include "ScreenGl.h"

#include "GlFunctions.h"

#include <e32base.h>
#include <hal.h>

namespace reborn::player
{

namespace
{
const GLsizei kLayerWide = 640;
const GLsizei kLayerHigh = 360;
const GLsizei kTile = 40;
const TInt kAcross = kLayerWide / kTile;
// The flight's pictures of which one waits for the chip, to measure its work: the 64th, then few, for each is a halt of
// some 100 ms.
const TUint kChipFirst = 64;
const TUint kChipEvery = 2048;
__ASSERT_COMPILE(kLayerTileRows == kLayerHigh / kTile && kAcross == 16);
__ASSERT_COMPILE(kLayerPixels == static_cast<unsigned>(kLayerWide * kLayerHigh));

const char kVertex[] = "attribute vec2 a_position;\n"
                       "attribute vec2 a_at;\n"
                       "varying vec2 v_at;\n"
                       "void main()\n"
                       "{\n"
                       "    v_at = a_at;\n"
                       "    gl_Position = vec4(a_position, 0.0, 1.0);\n"
                       "}\n";

// An index i of the picture is read as i / 255; its colour is in the middle of the palette's texel i of 256.
const char kPicture[] =
    "precision highp float;\n"
    "uniform sampler2D u_picture;\n"
    "uniform sampler2D u_palette;\n"
    "varying vec2 v_at;\n"
    "void main()\n"
    "{\n"
    "    float index = texture2D(u_picture, v_at).r;\n"
    "    gl_FragColor = vec4(texture2D(u_palette, vec2(index * 0.99609375 + 0.001953125, 0.5)).rgb, 1.0);\n"
    "}\n";

// The layer's words are 0xAARRGGBB, in memory blue first.
const char kLayer[] = "precision highp float;\n"
                      "uniform sampler2D u_picture;\n"
                      "varying vec2 v_at;\n"
                      "void main()\n"
                      "{\n"
                      "    gl_FragColor = texture2D(u_picture, v_at).bgra;\n"
                      "}\n";

const char kPage[] = "precision highp float;\n"
                     "uniform sampler2D u_picture;\n"
                     "varying vec2 v_at;\n"
                     "void main()\n"
                     "{\n"
                     "    gl_FragColor = vec4(texture2D(u_picture, v_at).rgb, 1.0);\n"
                     "}\n";

GLuint Shader(GLenum kind, const char* text)
{
    const GLuint shader = glCreateShader(kind);

    glShaderSource(shader, 1, &text, nullptr);
    glCompileShader(shader);

    return shader;
}

// A clock of the window's thread in µs, by the fast counter (its wraps counted: called more often than it wraps).
unsigned long long Microseconds()
{
    static TInt perSecond = 0;
    static TUint32 last = 0;
    static TUint64 wraps = 0;

    if (perSecond == 0 && (HAL::Get(HAL::EFastCounterFrequency, perSecond) != KErrNone || perSecond <= 0))
    {
        perSecond = 1000000;
    }

    const TUint32 now = User::FastCounter();

    wraps += now < last ? 1 : 0;
    last = now;

    return ((wraps << 32) + now) * 1000000u / static_cast<TUint32>(perSecond);
}

void Texture(GLuint name, GLenum unit)
{
    glActiveTexture(unit);
    glBindTexture(GL_TEXTURE_2D, name);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
}

// The texture bound as what the framebuffer bound draws into, as large as a page.
TBool MakeTarget(GLuint texture)
{
    // Eight bits a colour, else (OpenGL ES 2.0 promises only this) five and six.
    const GLenum formats[2][2] = {{GL_RGBA, GL_UNSIGNED_BYTE}, {GL_RGB, GL_UNSIGNED_SHORT_5_6_5}};

    for (TInt i = 0; i < 2; ++i)
    {
        glTexImage2D(GL_TEXTURE_2D, 0, formats[i][0], kScreenWidth, screenHeight(), 0, formats[i][0], formats[i][1],
                     nullptr);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0);

        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE)
        {
            return ETrue;
        }
    }

    return EFalse;
}

} // namespace

GLuint ScreenGl::Program(const char* fragment)
{
    const GLuint vertexShader = Shader(GL_VERTEX_SHADER, kVertex);
    const GLuint fragmentShader = Shader(GL_FRAGMENT_SHADER, fragment);
    GLuint program = glCreateProgram();

    glAttachShader(program, vertexShader);
    glAttachShader(program, fragmentShader);
    glBindAttribLocation(program, 0, "a_position");
    glBindAttribLocation(program, 1, "a_at");
    glLinkProgram(program);
    glDeleteShader(vertexShader);
    glDeleteShader(fragmentShader);

    GLint linked = 0;

    glGetProgramiv(program, GL_LINK_STATUS, &linked);

    if (!linked)
    {
        glDeleteProgram(program);
        program = 0;
    }

    return program;
}

TBool ScreenGl::MakeSurface(RWindow& window)
{
    surface_ = eglCreateWindowSurface(display_, config_, &window, nullptr);
    return surface_ != EGL_NO_SURFACE && eglMakeCurrent(display_, surface_, surface_, context_) &&
           eglQuerySurface(display_, surface_, EGL_WIDTH, &width_) &&
           eglQuerySurface(display_, surface_, EGL_HEIGHT, &height_) && width_ > 0 && height_ > 0;
}

TBool ScreenGl::Open(RWindow& window, const char*& failed)
{
    Close();
    failed = "no EGL";
    display_ = eglGetDisplay(EGL_DEFAULT_DISPLAY);

    if (display_ == EGL_NO_DISPLAY || !eglInitialize(display_, nullptr, nullptr))
    {
        display_ = EGL_NO_DISPLAY;
        return EFalse;
    }

    // Eight bits a colour, no smoothing of edges, preferably without alpha and with a depth of 24 bits (and a stencil),
    // so that a flight can be drawn straight into the window.
    const EGLint wanted[] = {EGL_SURFACE_TYPE,
                             EGL_WINDOW_BIT,
                             EGL_RENDERABLE_TYPE,
                             EGL_OPENGL_ES2_BIT,
                             EGL_RED_SIZE,
                             8,
                             EGL_GREEN_SIZE,
                             8,
                             EGL_BLUE_SIZE,
                             8,
                             EGL_NONE};
    EGLConfig configs[16];
    EGLint count = 0;
    EGLint least = KMaxTInt;

    windowDepth_ = 0;
    windowStencil_ = 0;

    if (eglChooseConfig(display_, wanted, configs, 16, &count))
    {
        for (EGLint i = 0; i < count; ++i)
        {
            EGLint alpha = 0;
            EGLint depth = 0;
            EGLint stencil = 0;
            EGLint samples = 0;

            eglGetConfigAttrib(display_, configs[i], EGL_ALPHA_SIZE, &alpha);
            eglGetConfigAttrib(display_, configs[i], EGL_DEPTH_SIZE, &depth);
            eglGetConfigAttrib(display_, configs[i], EGL_STENCIL_SIZE, &stencil);
            eglGetConfigAttrib(display_, configs[i], EGL_SAMPLES, &samples);

            const EGLint cost = samples * 10000 + alpha * 100 + (depth >= 24 ? 0 : 64 - depth) + (stencil > 0 ? 0 : 1);

            if (cost < least)
            {
                least = cost;
                config_ = configs[i];
                windowDepth_ = static_cast<TUint>(depth);
                windowStencil_ = static_cast<TUint>(stencil);
            }
        }
    }

    const EGLint attributes[] = {EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE};

    eglBindAPI(EGL_OPENGL_ES_API);
    failed = "no EGL configuration";

    TBool made = least != KMaxTInt;

    if (made)
    {
        failed = "no OpenGL ES 2.0";
        context_ = eglCreateContext(display_, config_, EGL_NO_CONTEXT, attributes);
        made = context_ != EGL_NO_CONTEXT && MakeSurface(window);
    }

    if (made)
    {
        platform::BindTarget(0); // a new context's
        failed = "the shaders failed";
        pictureProgram_ = Program(kPicture);
        layerProgram_ = Program(kLayer);
        made = pictureProgram_ != 0 && layerProgram_ != 0;
    }

    if (made)
    {
        failed = "OpenGL ES 2.0 failed";
        glUseProgram(pictureProgram_);
        glUniform1i(glGetUniformLocation(pictureProgram_, "u_picture"), 0);
        glUniform1i(glGetUniformLocation(pictureProgram_, "u_palette"), 1);
        glUseProgram(layerProgram_);
        glUniform1i(glGetUniformLocation(layerProgram_, "u_picture"), 2);
        OwnState();
        made = glGetError() == GL_NO_ERROR;
    }

    if (!made)
    {
        Close();
        return EFalse;
    }

    ready_ = ETrue;

    return ETrue;
}

// The textures of the 480 x 360 picture and the controls' layer, once: the modern look and the menu do without them,
// and some phones' chips have little memory (player.md "What the E7's and the X7's
// driver wants").
TBool ScreenGl::OpenPicture()
{
    if (tiles_ != nullptr)
    {
        return ETrue;
    }

    TUint32* const tiles = static_cast<TUint32*>(User::Alloc(kLayerWide * kTile * sizeof(TUint32)));

    if (tiles == nullptr)
    {
        return EFalse;
    }

    glGenTextures(3, textures_);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    Texture(textures_[0], GL_TEXTURE0);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_LUMINANCE, kPictureWidth, kPictureHeight, 0, GL_LUMINANCE, GL_UNSIGNED_BYTE,
                 nullptr);
    Texture(textures_[1], GL_TEXTURE1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, 256, 1, 0, GL_RGB, GL_UNSIGNED_BYTE, nullptr);
    Texture(textures_[2], GL_TEXTURE2);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, kLayerWide, kLayerHigh, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    paletteKnown_ = EFalse;

    if (glGetError() != GL_NO_ERROR)
    {
        glDeleteTextures(3, textures_);
        textures_[0] = textures_[1] = textures_[2] = 0;
        User::Free(tiles);

        return EFalse;
    }

    tiles_ = tiles;

    return ETrue;
}

// Four corners drawn, each its place in the window and its place in the texture. The two arrays are on only here: left
// on, they point at a stack that is gone, and whoever draws next with one array of its own makes the driver of a Nokia
// 808 read as many corners of the other as it draws, past the stack's end.
void ScreenGl::Strip(const GLfloat (&corners)[4][4])
{
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(corners[0]), &corners[0][0]);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(corners[0]), &corners[0][2]);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    glDisableVertexAttribArray(0);
    glDisableVertexAttribArray(1);
}

// What this class's rectangles need, also after the page's painter had the context.
void ScreenGl::OwnState()
{
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_DITHER);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

    // The picture, its palette, the controls: whoever drew before (the page, the live scene) had these units.
    for (TInt i = 2; i >= 0; --i)
    {
        glActiveTexture(GL_TEXTURE0 + i);
        glBindTexture(GL_TEXTURE_2D, textures_[i]);
    }
}

// What shows a page or a flight's picture, once.
TBool ScreenGl::OpenShown(const char*& failed)
{
    if (pageProgram_ != 0)
    {
        return ETrue;
    }

    failed = "the page's shader failed";
    pageProgram_ = Program(kPage);

    if (pageProgram_ == 0)
    {
        return EFalse;
    }

    glUseProgram(pageProgram_);
    glUniform1i(glGetUniformLocation(pageProgram_, "u_picture"), 3);

    return ETrue;
}

// The texture of the landscape screen's size that a page is drawn into, unless it is there.
TBool ScreenGl::OpenTarget(const char*& failed)
{
    if (page_ != 0)
    {
        return ETrue;
    }

    if (!OpenShown(failed))
    {
        return EFalse;
    }

    failed = "no picture for the page";
    glGenTextures(1, &page_);
    glGenFramebuffers(1, &pageTarget_);
    platform::BindTarget(pageTarget_);
    Texture(page_, GL_TEXTURE3);

    const TBool whole = MakeTarget(page_);

    platform::BindTarget(0);

    return whole;
}

void ScreenGl::CloseTarget()
{
    if (page_ != 0)
    {
        glDeleteFramebuffers(1, &pageTarget_);
        glDeleteTextures(1, &page_);
        page_ = 0;
        pageTarget_ = 0;
    }
}

TBool ScreenGl::OpenPage(TAny* memory, const char*& failed)
{
    if (!OpenTarget(failed))
    {
        return EFalse;
    }

    const TBool made = memory != nullptr && makePagePainter(memory, pageFailed_, sizeof(pageFailed_));

    OwnState();

    if (!made)
    {
        failed = memory == nullptr ? "no memory for the page's painter" : pageFailed_;
        return EFalse;
    }

    painter_ = memory;

    return ETrue;
}

// The depth of the scene's target, bound: 24 bits with a stencil of 8 where the chip packs them, else 24 bits alone
// (Symbian's phones), else the 16 every one has. With fewer the world takes more passes, each a drawing of its own.
void ScreenGl::MakeDepth()
{
    struct Kind
    {
        const TDesC8& extension;
        GLenum format;
        TUint depth;
        TUint stencil;
    };

    _LIT8(KPacked, "GL_OES_packed_depth_stencil");
    _LIT8(KDepth24, "GL_OES_depth24");

    const Kind kinds[] = {{KPacked, 0x88F0, 24, 8},  // GL_DEPTH24_STENCIL8_OES
                          {KDepth24, 0x81A6, 24, 0}, // GL_DEPTH_COMPONENT24_OES
                          {KNullDesC8, GL_DEPTH_COMPONENT16, 16, 0}};
    const char* const text = reinterpret_cast<const char*>(glGetString(GL_EXTENSIONS));
    const TPtrC8 extensions(reinterpret_cast<const TUint8*>(text != nullptr ? text : ""));

    glGenRenderbuffers(1, &depth_);
    glBindRenderbuffer(GL_RENDERBUFFER, depth_);

    for (const Kind& kind : kinds)
    {
        if (kind.extension.Length() > 0 && extensions.Find(kind.extension) == KErrNotFound)
        {
            continue;
        }

        glRenderbufferStorage(GL_RENDERBUFFER, kind.format, kScreenWidth, screenHeight());
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, depth_);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_STENCIL_ATTACHMENT, GL_RENDERBUFFER,
                                  kind.stencil > 0 ? depth_ : 0);
        depthBits_ = kind.depth;
        stencilBits_ = kind.stencil;

        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE)
        {
            break;
        }
    }

    while (glGetError() != GL_NO_ERROR)
    {
    }
}

// A picture into the page bound, over what is there.
void ScreenGl::Between(const PagePicture& picture)
{
    OwnState();

    const TBool first = between_ == 0;

    if (first)
    {
        glGenTextures(1, &between_);
        Texture(between_, GL_TEXTURE4);
    }

    glActiveTexture(GL_TEXTURE4);
    glBindTexture(GL_TEXTURE_2D, between_);

    if (picture.fresh || first)
    {
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, picture.width, picture.height, 0, GL_RGBA, GL_UNSIGNED_BYTE,
                     picture.pixels);
    }

    GLfloat corners[4][4];

    for (TInt i = 0; i < 4; ++i)
    {
        const TInt across = i & 1;
        const TInt down = i >> 1;

        corners[i][0] = static_cast<GLfloat>(picture.x + across * picture.width) * 2.0f / kScreenWidth - 1.0f;
        corners[i][1] = 1.0f - static_cast<GLfloat>(picture.y + down * picture.height) * 2.0f / screenHeight();
        corners[i][2] = static_cast<GLfloat>(across);
        corners[i][3] = static_cast<GLfloat>(down);
    }

    glViewport(0, 0, kScreenWidth, screenHeight());
    glUseProgram(layerProgram_); // whose pixels are the same words
    glUniform1i(glGetUniformLocation(layerProgram_, "u_picture"), 4);
    glEnable(GL_BLEND);
    Strip(corners);
    glDisable(GL_BLEND);
    glUniform1i(glGetUniformLocation(layerProgram_, "u_picture"), 2);
    glActiveTexture(GL_TEXTURE0);
}

TBool ScreenGl::MakeScene()
{
    glGenTextures(1, &scene_);
    glGenFramebuffers(1, &sceneTarget_);
    platform::BindTarget(sceneTarget_);
    Texture(scene_, GL_TEXTURE3);

    const TBool made = MakeTarget(scene_);

    MakeDepth();
    glBindTexture(GL_TEXTURE_2D, page_);
    glActiveTexture(GL_TEXTURE0);

    return made;
}

// The scene's latest picture in its texture: drawn once, however many pages are drawn over it.
TBool ScreenGl::DrawScene(TAny* scene)
{
    if (scene == sceneDrawn_ && !sceneMoved(scene))
    {
        return ETrue;
    }

    sceneDrawn_ = nullptr;

    if (sceneTarget_ == 0 && !MakeScene())
    {
        return EFalse;
    }

    platform::BindTarget(sceneTarget_);

    if (!drawScene(painter_, scene, &Microseconds, depthBits_, stencilBits_))
    {
        return EFalse;
    }

    sceneDrawn_ = scene;

    return ETrue;
}

TBool ScreenGl::DrawPage(TAny* memory, const void* shapes, unsigned count, const PagePicture* picture, TAny* scene,
                         const char*& failed)
{
    if ((painter_ == nullptr && !OpenPage(memory, failed)) || !OpenTarget(failed)) // a flight had it given back
    {
        return EFalse;
    }

    // A scene that cannot be drawn says so itself; the page is drawn all the same.
    const TBool sceneUnder = scene != nullptr && DrawScene(scene);

    platform::BindTarget(pageTarget_);
    onScreen_ = page_;

    if (sceneUnder)
    {
        OwnState();
        glViewport(0, 0, kScreenWidth, screenHeight());
        glActiveTexture(GL_TEXTURE3);
        glBindTexture(GL_TEXTURE_2D, scene_);
        glUseProgram(pageProgram_);
        Rectangle(Turn::None, 1.0f, 1.0f, ETrue);
        glBindTexture(GL_TEXTURE_2D, page_);
        glActiveTexture(GL_TEXTURE0);
    }
    else
    {
        glClear(GL_COLOR_BUFFER_BIT);
    }

    const unsigned under = picture != nullptr && picture->under < count ? picture->under : count;

    drawPage(painter_, shapes, 0, under);

    if (picture != nullptr)
    {
        Between(*picture);
        drawPage(painter_, shapes, under, count - under);
    }

    platform::BindTarget(0);
    OwnState();

    const GLenum error = glGetError();

    failed = error == GL_OUT_OF_MEMORY                   ? "OpenGL ES 2.0 has no memory"
             : error == GL_INVALID_ENUM                  ? "OpenGL ES 2.0 failed: an invalid enum"
             : error == GL_INVALID_VALUE                 ? "OpenGL ES 2.0 failed: an invalid value"
             : error == GL_INVALID_OPERATION             ? "OpenGL ES 2.0 failed: an invalid operation"
             : error == GL_INVALID_FRAMEBUFFER_OPERATION ? "OpenGL ES 2.0 failed: the page's texture"
                                                         : "OpenGL ES 2.0 failed";

    return error == GL_NO_ERROR;
}

TBool ScreenGl::DrawFlight(TAny* flight, Turn turn, const char*& failed)
{
    if (!OpenShown(failed))
    {
        return EFalse;
    }

    CloseTarget(); // the menu's, made again when it comes back
    sceneDrawn_ = nullptr;
    failed = "no picture for the flight";

    // Straight into the window where it lies as the picture does and has a depth; else through a texture shown turned.
    straight_ = turn == Turn::None && width_ == kScreenWidth && height_ == screenHeight() && windowDepth_ >= 24;

    if (!straight_ && sceneTarget_ == 0 && !MakeScene())
    {
        return EFalse;
    }

    platform::BindTarget(straight_ ? 0 : sceneTarget_);
    failed = "";

    const TBool drawn = drawFlight(flight, &Microseconds, straight_ ? windowDepth_ : depthBits_,
                                   straight_ ? windowStencil_ : stencilBits_, flightShown_);

    onScreen_ = scene_;
    platform::BindTarget(0);
    OwnState();

    // Asked for at the first pictures and at those the chip is waited for at: each time is a wait of its own.
    const TBool asked = flightPictures_ < 8 || flightPictures_ % kChipEvery == kChipFirst - 1;
    const GLenum error = asked ? glGetError() : GL_NO_ERROR;

    if (error != GL_NO_ERROR)
    {
        failed = error == GL_OUT_OF_MEMORY ? "OpenGL ES 2.0 has no memory" : "OpenGL ES 2.0 failed";
    }

    return drawn && error == GL_NO_ERROR;
}

TBool ScreenGl::ShowFlight(Turn turn)
{
    flightShown_ = FlightShown();

    unsigned long long from = Microseconds();

    if (++flightPictures_ % kChipEvery == kChipFirst)
    {
        glFinish();

        const unsigned long long drawn = Microseconds();

        flightShown_.chipUs = static_cast<unsigned>(drawn - from);
        platform::ChipMemory(display_, flightShown_.memoryUsed, flightShown_.memoryAll);
        from = drawn;
    }

    const TBool shown = straight_ ? Swap() : ShowPage(turn);

    flightShown_.shownUs = static_cast<unsigned>(Microseconds() - from);

    return shown;
}

TBool ScreenGl::ShowPage(Turn turn)
{
    const GLfloat wide = static_cast<GLfloat>(turn == Turn::None ? width_ : height_);
    const GLfloat high = static_cast<GLfloat>(turn == Turn::None ? height_ : width_);

    glViewport(0, 0, width_, height_);
    glClear(GL_COLOR_BUFFER_BIT);
    glActiveTexture(GL_TEXTURE3);
    glBindTexture(GL_TEXTURE_2D, onScreen_);
    glUseProgram(pageProgram_);

    // What was drawn has its first row at the top, which is the texture's last.
    Rectangle(turn, static_cast<GLfloat>(kScreenWidth) / wide, static_cast<GLfloat>(screenHeight()) / high, ETrue);
    glBindTexture(GL_TEXTURE_2D, page_);
    glActiveTexture(GL_TEXTURE0);

    return Swap();
}

TBool ScreenGl::Swap()
{
    return eglSwapBuffers(display_, surface_) == EGL_TRUE;
}

TBool ScreenGl::Follow(RWindow& window)
{
    if (!ready_)
    {
        return EFalse;
    }

    eglMakeCurrent(display_, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    eglDestroySurface(display_, surface_);

    if (!MakeSurface(window))
    {
        Close();
        return EFalse;
    }

    return ETrue;
}

void ScreenGl::Close()
{
    ready_ = EFalse;

    if (display_ != EGL_NO_DISPLAY)
    {
        // The context takes its textures and shaders with it.
        eglMakeCurrent(display_, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);

        if (context_ != EGL_NO_CONTEXT)
        {
            eglDestroyContext(display_, context_);
        }

        if (surface_ != EGL_NO_SURFACE)
        {
            eglDestroySurface(display_, surface_);
        }

        eglTerminate(display_);
    }

    display_ = EGL_NO_DISPLAY;
    context_ = EGL_NO_CONTEXT;
    surface_ = EGL_NO_SURFACE;
    pictureProgram_ = 0;
    layerProgram_ = 0;
    textures_[0] = textures_[1] = textures_[2] = 0;
    pageProgram_ = 0;
    page_ = 0;
    pageTarget_ = 0;
    scene_ = 0;
    sceneTarget_ = 0;
    depth_ = 0;
    sceneDrawn_ = nullptr;
    between_ = 0;
    painter_ = nullptr;
    User::Free(tiles_);
    tiles_ = nullptr;
}

void ScreenGl::Take(const unsigned char* picture, const unsigned char* palette, const unsigned* layer,
                    unsigned short* changed)
{
    if (!OpenPicture())
    {
        return; // Show tells
    }

    glActiveTexture(GL_TEXTURE0);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, kPictureWidth, kPictureHeight, GL_LUMINANCE, GL_UNSIGNED_BYTE, picture);

    TBool same = paletteKnown_;

    for (TUint i = 0; i < sizeof(palette_) && same; ++i)
    {
        same = palette_[i] == palette[i];
    }

    if (!same)
    {
        Mem::Copy(palette_, palette, sizeof(palette_));
        paletteKnown_ = ETrue;
        glActiveTexture(GL_TEXTURE1);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 256, 1, GL_RGB, GL_UNSIGNED_BYTE, palette_);
    }

    glActiveTexture(GL_TEXTURE2);

    for (TInt row = 0; row < static_cast<TInt>(kLayerTileRows); ++row)
    {
        const TUint tiles = changed[row];

        changed[row] = 0;

        // Each run of changed tiles side by side, packed (OpenGL ES 2.0 reads no part of a wider picture).
        for (TInt from = 0; from < kAcross; ++from)
        {
            TInt to = from;

            while (to < kAcross && (tiles >> to & 1) != 0)
            {
                ++to;
            }

            if (to == from)
            {
                continue;
            }

            const TInt wide = (to - from) * kTile;
            const unsigned* line = layer + row * kTile * kLayerWide + from * kTile;

            for (TInt y = 0; y < kTile; ++y, line += kLayerWide)
            {
                Mem::Copy(tiles_ + y * wide, line, wide * sizeof(TUint32));
            }

            glTexSubImage2D(GL_TEXTURE_2D, 0, from * kTile, row * kTile, wide, kTile, GL_RGBA, GL_UNSIGNED_BYTE,
                            tiles_);
            from = to;
        }
    }
}

// A rectangle in the middle of the landscape picture, its half sides given as shares of the picture's; on a screen in
// portrait turned (clockwise: the picture's top at the screen's right edge).
void ScreenGl::Rectangle(Turn turn, GLfloat halfWide, GLfloat halfHigh, TBool upsideDown)
{
    // A corner: its place in the window, its place in the texture (side by side: EKA2L1 hangs on two arrays far apart).
    GLfloat corners[4][4];

    for (TInt i = 0; i < 4; ++i)
    {
        const GLfloat across = static_cast<GLfloat>(i & 1);
        const GLfloat down = static_cast<GLfloat>(i >> 1);
        const GLfloat x = (across * 2.0f - 1.0f) * halfWide;
        const GLfloat y = (1.0f - down * 2.0f) * halfHigh;

        corners[i][0] = turn == Turn::None ? x : turn == Turn::Clockwise ? y : -y;
        corners[i][1] = turn == Turn::None ? y : turn == Turn::Clockwise ? -x : x;
        corners[i][2] = across;
        corners[i][3] = upsideDown ? 1.0f - down : down;
    }

    Strip(corners);
}

TBool ScreenGl::Show(Turn turn, TBool controls)
{
    if (tiles_ == nullptr)
    {
        return EFalse;
    }

    const GLfloat wide = static_cast<GLfloat>(turn == Turn::None ? width_ : height_);
    const GLfloat high = static_cast<GLfloat>(turn == Turn::None ? height_ : width_);

    glViewport(0, 0, width_, height_);
    glClear(GL_COLOR_BUFFER_BIT);
    glUseProgram(pictureProgram_);
    Rectangle(turn, static_cast<GLfloat>(kPictureWidth) / wide, static_cast<GLfloat>(kPictureHeight) / high);

    if (controls)
    {
        glEnable(GL_BLEND);
        glUseProgram(layerProgram_);
        Rectangle(turn, static_cast<GLfloat>(kLayerWide) / wide, static_cast<GLfloat>(kLayerHigh) / high);
        glDisable(GL_BLEND);
    }

    return eglSwapBuffers(display_, surface_) == EGL_TRUE;
}

} // namespace reborn::player
