#include "render/gl/Gl.h"

#include "platform/Platform.h"

#include <initializer_list>
#include <string_view>

namespace reborn::render::gl
{
namespace
{
template <typename Function>
bool loadOne(Function& function, const char* name, const char** missing)
{
    function = reinterpret_cast<Function>(platform::glProcAddress(name));

    if (function == nullptr && missing != nullptr)
    {
        *missing = name;
    }

    return function != nullptr;
}

// The shaders' headers: GLSL ES 1.00 as it is on OpenGL ES; on desktop GL's core profile GLSL 3.30 with ES 1.00's
// words defined as its own.
constexpr const char* kEsVertexHeader = "#version 100\n";
constexpr const char* kEsFragmentHeader = "#version 100\n"
                                          "#define fragmentColour gl_FragColor\n";
constexpr const char* kCoreVertexHeader = "#version 330 core\n"
                                          "#define attribute in\n"
                                          "#define varying out\n";
constexpr const char* kCoreFragmentHeader = "#version 330 core\n"
                                            "#define varying in\n"
                                            "#define texture2D texture\n"
                                            "out vec4 fragmentColour;\n";

// Appends text to the log, cut to its size, always ended by a 0 byte.
void appendLog(char* log, size_t logSize, size_t& used, std::string_view text)
{
    if (log == nullptr || logSize == 0)
    {
        return;
    }

    for (const char c : text)
    {
        if (used + 1 >= logSize)
        {
            break;
        }

        log[used++] = c;
    }

    log[used] = '\0';
}

GLuint compileShader(const Functions& gl, GLenum type, const char* header, const char* defines, const char* body,
                     char* log, size_t logSize, size_t& used)
{
    const GLuint shader = gl.createShader(type);

    if (shader == 0)
    {
        appendLog(log, logSize, used, "no shader object");
        return 0;
    }

    const GLchar* const sources[] = {header, defines, body};

    gl.shaderSource(shader, 3, sources, nullptr);
    gl.compileShader(shader);

    GLint compiled = 0;

    gl.getShaderiv(shader, kCompileStatus, &compiled);

    if (compiled == 0)
    {
        appendLog(log, logSize, used, type == kVertexShader ? "the vertex shader: " : "the fragment shader: ");

        if (log != nullptr && used + 1 < logSize)
        {
            GLsizei length = 0;

            gl.getShaderInfoLog(shader, static_cast<GLsizei>(logSize - used), &length, log + used);
            used += static_cast<size_t>(length);
        }

        gl.deleteShader(shader);

        return 0;
    }

    return shader;
}

// The version's major and minor number at the start of `text` ("3.3.0 NVIDIA ...", " 3.2 Mesa ...").
void readVersion(std::string_view text, int& major, int& minor)
{
    size_t i = 0;

    while (i < text.size() && text[i] == ' ')
    {
        ++i;
    }

    major = 0;
    minor = 0;

    for (; i < text.size() && text[i] >= '0' && text[i] <= '9'; ++i)
    {
        major = major * 10 + (text[i] - '0');
    }

    if (i < text.size() && text[i] == '.')
    {
        for (++i; i < text.size() && text[i] >= '0' && text[i] <= '9'; ++i)
        {
            minor = minor * 10 + (text[i] - '0');
        }
    }
}

bool atLeast(const Functions& f, int major, int minor)
{
    return f.versionMajor > major || (f.versionMajor == major && f.versionMinor >= minor);
}

// The first of the names the context has; every member of a feature is reset when one is missing.
template <typename Function>
bool loadAny(Function& function, std::initializer_list<const char*> names)
{
    for (const char* name : names)
    {
        if (loadOne(function, name, nullptr))
        {
            return true;
        }
    }

    return false;
}

// The optional features (Features): each needs the context to say it has it (its version or an extension) and all
// of its functions; a function a driver gives by name proves nothing on its own (eglGetProcAddress gives any).
void loadOptional(Functions& f)
{
    Features& features = f.features;

    // A multisampled framebuffer and its resolve.
    const bool es3 = f.es && f.versionMajor >= 3;
    bool multisample = false;

    if (!f.es || es3)
    {
        multisample = loadOne(f.renderbufferStorageMultisample, "glRenderbufferStorageMultisample", nullptr) &&
                      loadOne(f.blitFramebuffer, "glBlitFramebuffer", nullptr);
    }
    else if (hasExtension(f, "GL_OES_rgb8_rgba8"))
    {
        if (hasExtension(f, "GL_ANGLE_framebuffer_multisample") && hasExtension(f, "GL_ANGLE_framebuffer_blit"))
        {
            multisample = loadOne(f.renderbufferStorageMultisample, "glRenderbufferStorageMultisampleANGLE", nullptr) &&
                          loadOne(f.blitFramebuffer, "glBlitFramebufferANGLE", nullptr);
        }
        else if (hasExtension(f, "GL_NV_framebuffer_multisample") && hasExtension(f, "GL_NV_framebuffer_blit"))
        {
            multisample = loadOne(f.renderbufferStorageMultisample, "glRenderbufferStorageMultisampleNV", nullptr) &&
                          loadOne(f.blitFramebuffer, "glBlitFramebufferNV", nullptr);
        }
    }

    if (multisample)
    {
        f.getIntegerv(kMaxSamples, &features.maxSamples);
        multisample = features.maxSamples >= 2;
    }

    features.multisample = multisample;

    if (!multisample)
    {
        features.maxSamples = 0;
        f.renderbufferStorageMultisample = nullptr;
        f.blitFramebuffer = nullptr;
    }

    // Anisotropic filtering: a parameter of the texture, no function of its own.
    if (hasExtension(f, "GL_EXT_texture_filter_anisotropic") || hasExtension(f, "GL_ARB_texture_filter_anisotropic") ||
        (!f.es && atLeast(f, 4, 6)))
    {
        f.getFloatv(kMaxTextureMaxAnisotropy, &features.maxAnisotropy);
        features.anisotropy = features.maxAnisotropy > 1.0f;
    }

    if (!features.anisotropy)
    {
        features.maxAnisotropy = 1.0f;
    }

    // Timer queries: desktop GL 3.3's own (ARB_timer_query), OpenGL ES's EXT_disjoint_timer_query (whose functions
    // ES 3 also has without the suffix).
    bool timer = false;

    if (!f.es && (atLeast(f, 3, 3) || hasExtension(f, "GL_ARB_timer_query")))
    {
        timer = loadOne(f.genQueries, "glGenQueries", nullptr) &&
                loadOne(f.deleteQueries, "glDeleteQueries", nullptr) &&
                loadOne(f.beginQuery, "glBeginQuery", nullptr) && loadOne(f.endQuery, "glEndQuery", nullptr) &&
                loadOne(f.getQueryObjectuiv, "glGetQueryObjectuiv", nullptr) &&
                loadOne(f.getQueryObjectui64v, "glGetQueryObjectui64v", nullptr);
    }
    else if (f.es && hasExtension(f, "GL_EXT_disjoint_timer_query"))
    {
        timer = loadAny(f.genQueries, {"glGenQueriesEXT", "glGenQueries"}) &&
                loadAny(f.deleteQueries, {"glDeleteQueriesEXT", "glDeleteQueries"}) &&
                loadAny(f.beginQuery, {"glBeginQueryEXT", "glBeginQuery"}) &&
                loadAny(f.endQuery, {"glEndQueryEXT", "glEndQuery"}) &&
                loadAny(f.getQueryObjectuiv, {"glGetQueryObjectuivEXT", "glGetQueryObjectuiv"}) &&
                loadOne(f.getQueryObjectui64v, "glGetQueryObjectui64vEXT", nullptr);
        features.timerDisjoint = timer;
    }

    features.timerQueries = timer;

    if (!timer)
    {
        features.timerDisjoint = false;
        f.genQueries = nullptr;
        f.deleteQueries = nullptr;
        f.beginQuery = nullptr;
        f.endQuery = nullptr;
        f.getQueryObjectuiv = nullptr;
        f.getQueryObjectui64v = nullptr;
    }

    // Formats of the core.
    features.uint32Indices = !f.es || es3 || hasExtension(f, "GL_OES_element_index_uint");
    features.npotTextures = !f.es || es3 || hasExtension(f, "GL_OES_texture_npot");
    features.packedDepthStencil = !f.es || es3 || hasExtension(f, "GL_OES_packed_depth_stencil");
    features.depth24 = !f.es || es3 || hasExtension(f, "GL_OES_depth24");
    features.programArrays = f.es && !es3;
}
} // namespace

bool load(Functions& f, const char** missing, bool optional)
{
    loadOne(f.getString, "glGetString", nullptr); // first: a driver that lacks others is named by it
#define REBORN_GL_LOAD(type, member, name, parameters)                                                                 \
    if (!loadOne(f.member, name, missing))                                                                             \
    {                                                                                                                  \
        return false;                                                                                                  \
    }
    REBORN_GL_REQUIRED_FUNCTIONS(REBORN_GL_LOAD)
#undef REBORN_GL_LOAD

    const std::string_view version = contextString(f, kVersion);
    f.es = version.substr(0, 9) == "OpenGL ES";
    readVersion(f.es ? version.substr(9) : version, f.versionMajor, f.versionMinor);
    f.singleChannelFormat = f.es ? kLuminance : kRed;

    GLint framebuffer = 0;

    f.getIntegerv(kFramebufferBinding, &framebuffer);
    f.windowFramebuffer = static_cast<GLuint>(framebuffer);

    GLint renderbuffer = 0;

    f.getIntegerv(kRenderbufferBinding, &renderbuffer);
    f.windowRenderbuffer = static_cast<GLuint>(renderbuffer);

    // The float forms where the driver has them, else desktop GL's double forms.
    loadOne(f.clearDepthf, "glClearDepthf", nullptr);
    loadOne(f.depthRangef, "glDepthRangef", nullptr);

    if (f.clearDepthf == nullptr && (f.es || !loadOne(f.clearDepthd, "glClearDepth", missing)))
    {
        if (f.es && missing != nullptr)
        {
            *missing = "glClearDepthf";
        }

        return false;
    }

    if (f.depthRangef == nullptr && (f.es || !loadOne(f.depthRanged, "glDepthRange", missing)))
    {
        if (f.es && missing != nullptr)
        {
            *missing = "glDepthRangef";
        }

        return false;
    }

    if (!f.es)
    {
        // The core profile draws nothing without a vertex array bound; OpenGL ES 2.0 has none and needs none. Its
        // extensions are listed one by one (getStringi).
        if (!loadOne(f.genVertexArrays, "glGenVertexArrays", missing) ||
            !loadOne(f.bindVertexArray, "glBindVertexArray", missing) ||
            !loadOne(f.getStringi, "glGetStringi", missing))
        {
            return false;
        }

        GLuint vertexArray = 0;

        f.genVertexArrays(1, &vertexArray);
        f.bindVertexArray(vertexArray);
    }

    f.features = Features{};

#if defined(__APPLE__)
    f.features.stencilApart = f.es;
#else
    f.features.stencilApart = true;
#endif

    if (optional)
    {
        loadOptional(f);
    }

    // What the queries of an unknown name may have left.
    while (f.getError() != kNoError)
    {
    }

    return true;
}

const char* contextString(const Functions& functions, GLenum name)
{
    const GLubyte* text = functions.getString != nullptr ? functions.getString(name) : nullptr;

    return text != nullptr ? reinterpret_cast<const char*>(text) : "";
}

bool hasExtension(const Functions& f, const char* name)
{
    const std::string_view wanted = name;

    if (f.es)
    {
        // One string, the names apart by spaces.
        const std::string_view all = contextString(f, kExtensions);
        size_t at = 0;

        while (at < all.size())
        {
            size_t end = all.find(' ', at);

            if (end == std::string_view::npos)
            {
                end = all.size();
            }

            if (all.substr(at, end - at) == wanted)
            {
                return true;
            }

            at = end + 1;
        }

        return false;
    }

    if (f.getStringi == nullptr)
    {
        return false;
    }

    GLint count = 0;

    f.getIntegerv(kNumExtensions, &count);

    for (GLint i = 0; i < count; ++i)
    {
        const GLubyte* text = f.getStringi(kExtensions, static_cast<GLuint>(i));

        if (text != nullptr && std::string_view(reinterpret_cast<const char*>(text)) == wanted)
        {
            return true;
        }
    }

    return false;
}

void clearDepth(const Functions& f, GLfloat depth)
{
    if (f.clearDepthf != nullptr)
    {
        f.clearDepthf(depth);
    }
    else
    {
        f.clearDepthd(depth);
    }
}

void depthRange(const Functions& f, GLfloat nearValue, GLfloat farValue)
{
    if (f.depthRangef != nullptr)
    {
        f.depthRangef(nearValue, farValue);
    }
    else
    {
        f.depthRanged(nearValue, farValue);
    }
}

void streamData(const Functions& f, GLenum target, GLsizeiptr size, const void* data)
{
    f.bufferData(target, size, nullptr, kStreamDraw);
    f.bufferSubData(target, 0, size, data);
}

void StreamBuffer::write(const Functions& f, GLenum target, GLsizeiptr size, const void* data, Data what)
{
    if (what == Data::Stays && size <= kMostOwn && f.features.programArrays)
    {
        own_ = static_cast<const char*>(data);
        f.bindBuffer(target, 0);

        return;
    }

    own_ = nullptr;
    now_ = (now_ + 1) % kBuffers;

    if (names_[now_] == 0)
    {
        f.genBuffers(1, &names_[now_]);
    }

    f.bindBuffer(target, names_[now_]);

    if (sizes_[now_] < size)
    {
        sizes_[now_] = size + size / 4; // the next pictures' may be a little more
        f.bufferData(target, sizes_[now_], nullptr, kDynamicDraw);
    }

    f.bufferSubData(target, 0, size, data);
}

void StreamBuffer::bind(const Functions& f, GLenum target) const
{
    f.bindBuffer(target, own_ != nullptr ? 0 : names_[now_]);
}

void StreamBuffer::destroy(const Functions& f)
{
    f.deleteBuffers(static_cast<GLsizei>(kBuffers), names_.data());
    *this = StreamBuffer{};
}

void setSampling(const Functions& f, Filter filter, Wrap wrap, GLfloat anisotropy)
{
    const GLint magnify = filter == Filter::Nearest ? kNearest : kLinear;
    const GLint minify = filter == Filter::Nearest  ? kNearest
                         : filter == Filter::Linear ? kLinear
                                                    : kLinearMipmapLinear;
    const GLint wrapping = wrap == Wrap::Repeat ? kRepeat : kClampToEdge;

    f.texParameteri(kTexture2d, kTextureMagFilter, magnify);
    f.texParameteri(kTexture2d, kTextureMinFilter, minify);
    f.texParameteri(kTexture2d, kTextureWrapS, wrapping);
    f.texParameteri(kTexture2d, kTextureWrapT, wrapping);

    if (f.features.anisotropy)
    {
        const GLfloat wanted = anisotropy < 1.0f ? 1.0f : anisotropy;

        f.texParameterf(kTexture2d, kTextureMaxAnisotropy,
                        wanted > f.features.maxAnisotropy ? f.features.maxAnisotropy : wanted);
    }
}

namespace
{
// The storage of the renderbuffer bound, multisampled or not.
void storeRenderbuffer(const Functions& f, GLsizei samples, GLenum format, GLsizei width, GLsizei height)
{
    if (samples > 1)
    {
        f.renderbufferStorageMultisample(kRenderbuffer, samples, format, width, height);
    }
    else
    {
        f.renderbufferStorage(kRenderbuffer, format, width, height);
    }
}

// The depth (and the stencil when asked) of the framebuffer bound: the stencil in a renderbuffer of its own beside the
// 16-bit depth, else (a driver that takes them only together) packed with a 24-bit depth, else none. Whether the
// framebuffer is complete.
bool attachDepth(const Functions& f, Target& target, bool stencil)
{
    const GLsizei samples = target.samples;

    f.genRenderbuffers(1, &target.depth);

    // Each form is stored only when it is tried: EKA2L1 keeps the first one a renderbuffer was given.
    const auto store = [&](GLenum format, int32_t bits)
    {
        f.bindRenderbuffer(kRenderbuffer, target.depth);
        storeRenderbuffer(f, samples, format, target.width, target.height);
        f.framebufferRenderbuffer(kFramebuffer, kDepthAttachment, kRenderbuffer, target.depth);
        target.depthBits = bits;
    };

    const auto complete = [&]
    {
        if (f.checkFramebufferStatus(kFramebuffer) != kFramebufferComplete)
        {
            return false;
        }

        f.bindRenderbuffer(kRenderbuffer, f.windowRenderbuffer);

        return true;
    };

    if (stencil && f.features.stencilApart)
    {
        store(kDepthComponent16, 16);
        f.genRenderbuffers(1, &target.stencil);
        f.bindRenderbuffer(kRenderbuffer, target.stencil);
        storeRenderbuffer(f, samples, kStencilIndex8, target.width, target.height);
        f.framebufferRenderbuffer(kFramebuffer, kStencilAttachment, kRenderbuffer, target.stencil);
        target.stencilBits = 8;

        if (complete())
        {
            return true;
        }

        f.framebufferRenderbuffer(kFramebuffer, kStencilAttachment, kRenderbuffer, 0);
        f.deleteRenderbuffers(1, &target.stencil);
        target.stencil = 0;
        target.stencilBits = 0;
    }

    if (stencil && f.features.packedDepthStencil)
    {
        store(kDepth24Stencil8, 24);
        f.framebufferRenderbuffer(kFramebuffer, kStencilAttachment, kRenderbuffer, target.depth);
        target.stencilBits = 8;

        if (complete())
        {
            return true;
        }

        f.framebufferRenderbuffer(kFramebuffer, kStencilAttachment, kRenderbuffer, 0);
        target.stencilBits = 0;
    }

    // Without the stencil asked for: the finer depth where the driver has it (fewer passes of the world), else as a
    // target that asked none.
    if (stencil && f.features.depth24)
    {
        store(kDepthComponent24, 24);

        if (complete())
        {
            return true;
        }
    }

    store(kDepthComponent16, 16);
    f.bindRenderbuffer(kRenderbuffer, f.windowRenderbuffer);

    return f.checkFramebufferStatus(kFramebuffer) == kFramebufferComplete;
}
} // namespace

bool makeTarget(const Functions& f, Target& target, GLsizei width, GLsizei height, GLsizei samples, bool stencil,
                bool depth)
{
    deleteTarget(f, target);
    target.width = width;
    target.height = height;
    target.samples = 0;

    if (samples > 1 && f.features.multisample)
    {
        target.samples = samples > f.features.maxSamples ? f.features.maxSamples : samples;
    }

    // The picture: a texture of RGBA, sampled as it is.
    f.genTextures(1, &target.texture);
    f.bindTexture(kTexture2d, target.texture);
    f.texImage2D(kTexture2d, 0, static_cast<GLint>(kRgba), width, height, 0, kRgba, kUnsignedByte, nullptr);
    setSampling(f, Filter::Nearest, Wrap::ClampToEdge);
    f.bindTexture(kTexture2d, 0);

    GLuint textureFramebuffer = 0;

    f.genFramebuffers(1, &textureFramebuffer);
    f.bindFramebuffer(kFramebuffer, textureFramebuffer);
    f.framebufferTexture2D(kFramebuffer, kColorAttachment0, kTexture2d, target.texture, 0);

    bool complete = true;

    if (target.samples == 0)
    {
        target.framebuffer = textureFramebuffer;
    }
    else
    {
        // The resolve's destination needs no depth; the multisampled framebuffer has both.
        complete = f.checkFramebufferStatus(kFramebuffer) == kFramebufferComplete;
        target.resolve = textureFramebuffer;
        f.genFramebuffers(1, &target.framebuffer);
        f.bindFramebuffer(kFramebuffer, target.framebuffer);
        f.genRenderbuffers(1, &target.colour);
        f.bindRenderbuffer(kRenderbuffer, target.colour);
        f.renderbufferStorageMultisample(kRenderbuffer, target.samples, kRgba8, width, height);
        f.framebufferRenderbuffer(kFramebuffer, kColorAttachment0, kRenderbuffer, target.colour);
    }

    complete = complete && (depth ? attachDepth(f, target, stencil)
                                  : f.checkFramebufferStatus(kFramebuffer) == kFramebufferComplete);

    if (!complete)
    {
        f.bindFramebuffer(kFramebuffer, f.windowFramebuffer);
        deleteTarget(f, target);

        return false;
    }

    return true;
}

void resolveTarget(const Functions& f, const Target& target)
{
    if (target.samples != 0)
    {
        f.bindFramebuffer(kReadFramebuffer, target.framebuffer);
        f.bindFramebuffer(kDrawFramebuffer, target.resolve);
        f.blitFramebuffer(0, 0, target.width, target.height, 0, 0, target.width, target.height, kColorBufferBit,
                          static_cast<GLenum>(kNearest));
        f.bindFramebuffer(kFramebuffer, target.resolve);
    }
    else
    {
        f.bindFramebuffer(kFramebuffer, target.framebuffer);
    }
}

void deleteTarget(const Functions& f, Target& target)
{
    if (target.resolve != 0)
    {
        f.deleteFramebuffers(1, &target.resolve);
    }

    if (target.framebuffer != 0)
    {
        f.deleteFramebuffers(1, &target.framebuffer);
    }

    if (target.colour != 0)
    {
        f.deleteRenderbuffers(1, &target.colour);
    }

    if (target.depth != 0)
    {
        f.deleteRenderbuffers(1, &target.depth);
    }

    if (target.stencil != 0)
    {
        f.deleteRenderbuffers(1, &target.stencil);
    }

    if (target.texture != 0)
    {
        f.deleteTextures(1, &target.texture);
    }

    target = Target{};
}

GLuint makeProgram(const Functions& gl, const char* vertexShader, const char* fragmentShader,
                   const char* const* attributes, size_t attributeCount, char* log, size_t logSize, const char* defines)
{
    size_t used = 0;

    appendLog(log, logSize, used, "");

    const GLuint vertex = compileShader(gl, kVertexShader, gl.es ? kEsVertexHeader : kCoreVertexHeader, defines,
                                        vertexShader, log, logSize, used);

    if (vertex == 0)
    {
        return 0;
    }

    const GLuint fragment = compileShader(gl, kFragmentShader, gl.es ? kEsFragmentHeader : kCoreFragmentHeader, defines,
                                          fragmentShader, log, logSize, used);

    if (fragment == 0)
    {
        gl.deleteShader(vertex);
        return 0;
    }

    const GLuint program = gl.createProgram();

    gl.attachShader(program, vertex);
    gl.attachShader(program, fragment);

    for (size_t i = 0; i < attributeCount; ++i)
    {
        gl.bindAttribLocation(program, static_cast<GLuint>(i), attributes[i]);
    }

    gl.linkProgram(program);

    // The shaders stay with the program until it is deleted.
    gl.deleteShader(vertex);
    gl.deleteShader(fragment);

    GLint linked = 0;

    gl.getProgramiv(program, kLinkStatus, &linked);

    if (linked == 0)
    {
        appendLog(log, logSize, used, "the program: ");

        if (log != nullptr && used + 1 < logSize)
        {
            GLsizei length = 0;

            gl.getProgramInfoLog(program, static_cast<GLsizei>(logSize - used), &length, log + used);
        }

        gl.deleteProgram(program);

        return 0;
    }

    return program;
}

} // namespace reborn::render::gl
