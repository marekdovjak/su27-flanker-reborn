// The GL layer drawn and read back (render-gl.md "Tests"): a hidden window's context draws triangles with depth,
// culling, polygon offset, blending, the scissor, textures and uniforms into a framebuffer, and the pixels read back
// are what the rules of OpenGL ES 2.0 fix (exact, or within 1 where the specification leaves the rounding);
// the optional features where the context has them; and the parts that need no context (a mesh's 16-bit parts,
// Alt+Enter). Usage: reborn_gl_tests [--gl es2|core] [--no-optional] [doctest's options]. Exit 77 (skipped) when no
// window with that context can be had (no display, no driver).
#define DOCTEST_CONFIG_IMPLEMENT
#include <doctest/doctest.h>

#include "gl/GlTestContext.h"
#include "platform/Platform.h"
#include "render/gl/Gl.h"
#include "render/gl/MeshParts.h"

#include <array>
#include <cstdio>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

namespace gl = reborn::render::gl;
namespace platform = reborn::platform;
using gl::GLint;
using gl::GLsizeiptr;
using gl::GLuint;
using gl::GLuint64;

namespace
{
gl::Functions* context = nullptr; // the hidden window's functions; null in the cases that need none
platform::Window* testWindow = nullptr;
int32_t mostSamples = 0; // what a window that asked for 16 samples got
} // namespace

// The hidden window's functions for the other files' cases (tests/gl/GlTestContext.h); null without.
gl::Functions* glTestContext()
{
    return context;
}

platform::Window* glTestWindow()
{
    return testWindow;
}

namespace
{
bool optionalFeatures = true; // --no-optional: loaded without the optional features
constexpr int kSize = 64;     // the target's width and height

struct Rgba
{
    int r = 0;
    int g = 0;
    int b = 0;
    int a = 0;
};

doctest::String toString(const Rgba& c)
{
    char text[48];

    std::snprintf(text, sizeof text, "(%d, %d, %d, %d)", c.r, c.g, c.b, c.a);

    return text;
}

bool operator==(const Rgba& x, const Rgba& y)
{
    return x.r == y.r && x.g == y.g && x.b == y.b && x.a == y.a;
}

// Within 1 in each channel: where the specification leaves the rounding to the implementation (blending, filtering).
bool within1(const Rgba& x, const Rgba& y)
{
    auto close = [](int p, int q) { return p - q <= 1 && q - p <= 1; };

    return close(x.r, y.r) && close(x.g, y.g) && close(x.b, y.b) && close(x.a, y.a);
}

// The pixel at (x, y), y up from the bottom row, of the framebuffer bound.
Rgba pixel(const gl::Functions& f, int x, int y)
{
    unsigned char bytes[4] = {};

    f.pixelStorei(gl::kPackAlignment, 1);
    f.readPixels(x, y, 1, 1, gl::kRgba, gl::kUnsignedByte, bytes);

    return {bytes[0], bytes[1], bytes[2], bytes[3]};
}

// A program of a position (x, y, z) and a colour (r, g, b, a) per vertex, the position through a matrix.
const char* const kColourVertex = R"(
attribute vec3 position;
attribute vec4 colour;
uniform mat4 transform;
varying vec4 shade;
void main()
{
    shade = colour;
    gl_Position = transform * vec4(position, 1.0);
}
)";
const char* const kColourFragment = R"(
precision mediump float;
varying vec4 shade;
void main()
{
    fragmentColour = shade;
}
)";
constexpr const char* kColourAttributes[] = {"position", "colour"};

// A program of a position (x, y) and a texel (s, t), the texture's colour as it is.
const char* const kTextureVertex = R"(
attribute vec2 position;
attribute vec2 texel;
varying vec2 place;
void main()
{
    place = texel;
    gl_Position = vec4(position, 0.0, 1.0);
}
)";
const char* const kTextureFragment = R"(
precision mediump float;
uniform sampler2D picture;
varying vec2 place;
void main()
{
    fragmentColour = texture2D(picture, place);
}
)";
// The same with one channel: its value as grey.
const char* const kChannelFragment = R"(
precision mediump float;
uniform sampler2D picture;
varying vec2 place;
void main()
{
    float value = texture2D(picture, place).r;
    fragmentColour = vec4(value, value, value, 1.0);
}
)";
constexpr const char* kTextureAttributes[] = {"position", "texel"};

constexpr float kIdentity[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};

struct Vertex
{
    float x, y, z;
    float r, g, b, a;
};

// What every case draws with: a 64 x 64 target, the colour program and a buffer of vertices.
struct Scene
{
    gl::Functions& f;
    gl::Target target;
    GLuint program = 0;
    GLuint buffer = 0;
    GLint transform = -1;

    explicit Scene(gl::Functions& functions, int samples = 0, bool stencil = false) : f(functions)
    {
        REQUIRE(gl::makeTarget(f, target, kSize, kSize, samples, stencil));

        char log[1024] = {};

        program = gl::makeProgram(f, kColourVertex, kColourFragment, kColourAttributes, 2, log, sizeof log);
        INFO(log);
        REQUIRE(program != 0);
        transform = f.getUniformLocation(program, "transform");
        f.genBuffers(1, &buffer);
        f.bindFramebuffer(gl::kFramebuffer, target.framebuffer);
        f.viewport(0, 0, kSize, kSize);
        f.useProgram(program);
        f.uniformMatrix4fv(transform, 1, gl::kFalse, kIdentity);
        f.clearColor(0, 0, 0, 1);
        gl::clearDepth(f, 1.0f);
        f.clear(gl::kColorBufferBit | gl::kDepthBufferBit);
    }

    ~Scene()
    {
        f.disable(gl::kDepthTest);
        f.disable(gl::kCullFace);
        f.disable(gl::kBlend);
        f.disable(gl::kScissorTest);
        f.disable(gl::kPolygonOffsetFill);
        f.disable(gl::kStencilTest);
        f.depthMask(gl::kTrue);
        f.bindFramebuffer(gl::kFramebuffer, 0);
        f.bindBuffer(gl::kArrayBuffer, 0);
        f.deleteBuffers(1, &buffer);
        f.useProgram(0);
        f.deleteProgram(program);
        gl::deleteTarget(f, target);
    }

    Scene(const Scene&) = delete;
    Scene& operator=(const Scene&) = delete;

    // Vertices into the buffer (streamed) and the attributes pointed at it.
    void vertices(const Vertex* data, size_t count)
    {
        f.bindBuffer(gl::kArrayBuffer, buffer);
        gl::streamData(f, gl::kArrayBuffer, static_cast<GLsizeiptr>(count * sizeof(Vertex)), data);
        f.vertexAttribPointer(0, 3, gl::kFloat, gl::kFalse, sizeof(Vertex), nullptr);
        f.vertexAttribPointer(1, 4, gl::kFloat, gl::kFalse, sizeof(Vertex),
                              reinterpret_cast<const void*>(3 * sizeof(float)));
        f.enableVertexAttribArray(0);
        f.enableVertexAttribArray(1);
    }

    // A rectangle of one colour at depth z, as two triangles, counter-clockwise (front) or clockwise (back).
    void rectangle(float x0, float y0, float x1, float y1, float z, Rgba c, bool clockwise = false)
    {
        const float r = static_cast<float>(c.r) / 255.0f;
        const float g = static_cast<float>(c.g) / 255.0f;
        const float b = static_cast<float>(c.b) / 255.0f;
        const float a = static_cast<float>(c.a) / 255.0f;
        Vertex v[6] = {{x0, y0, z, r, g, b, a}, {x1, y0, z, r, g, b, a}, {x1, y1, z, r, g, b, a},
                       {x0, y0, z, r, g, b, a}, {x1, y1, z, r, g, b, a}, {x0, y1, z, r, g, b, a}};

        if (clockwise)
        {
            std::swap(v[1], v[2]);
            std::swap(v[4], v[5]);
        }

        vertices(v, 6);
        f.drawArrays(gl::kTriangles, 0, 6);
    }

    Rgba read(int x, int y)
    {
        gl::resolveTarget(f, target);

        const Rgba c = pixel(f, x, y);

        f.bindFramebuffer(gl::kFramebuffer, target.framebuffer);

        return c;
    }
};

constexpr Rgba kBlack{0, 0, 0, 255};
constexpr Rgba kRed{255, 0, 0, 255};
constexpr Rgba kGreen{0, 255, 0, 255};
constexpr Rgba kBlue{0, 0, 255, 255};
constexpr Rgba kWhite{255, 255, 255, 255};

#define REQUIRE_CONTEXT()                                                                                              \
    REQUIRE(context != nullptr);                                                                                       \
    gl::Functions& f = *context;                                                                                       \
    while (f.getError() != gl::kNoError)                                                                               \
    {                                                                                                                  \
    }
#define CHECK_NO_GL_ERROR() CHECK(f.getError() == gl::kNoError)

} // namespace

// ---- with no context

TEST_CASE("a window asked for more samples than the driver has gets the most it has, not none")
{
    REQUIRE(testWindow != nullptr);
    INFO("asked for 16: " << mostSamples << ", asked for 4: " << testWindow->samples());
    CHECK(mostSamples >= testWindow->samples());
}

TEST_CASE("A mesh's 16-bit parts keep its triangles' order and stay within the limit")
{
    // A strip of 10 triangles over 12 vertices (each triangle shares two with the one before), and one triangle
    // that uses a vertex twice.
    std::vector<uint32_t> indices;

    for (uint32_t t = 0; t < 10; ++t)
    {
        indices.insert(indices.end(), {t, t + 1, t + 2});
    }

    indices.insert(indices.end(), {11, 11, 0});

    std::vector<uint32_t> map(12, gl::kNoPartVertex);
    std::vector<uint32_t> vertices(5);
    std::vector<uint16_t> partIndices(indices.size());

    size_t first = 0;
    std::vector<uint32_t> drawn; // the mesh's indices as the parts give them back
    int parts = 0;

    while (true)
    {
        const gl::MeshPart part = gl::nextMeshPart(indices, first, map, vertices, partIndices, 5);

        if (part.triangleCount == 0)
        {
            break;
        }

        ++parts;
        CHECK(part.firstTriangle == first);
        CHECK(part.vertexCount <= 5);

        for (size_t i = 0; i < part.triangleCount * 3; ++i)
        {
            REQUIRE(partIndices[i] < part.vertexCount);
            drawn.push_back(vertices[partIndices[i]]);
        }

        first += part.triangleCount;

        for (const uint32_t entry : map)
        {
            CHECK(entry == gl::kNoPartVertex); // left as given
        }
    }

    CHECK(first == indices.size() / 3);
    CHECK(drawn == indices);

    // 5 vertices hold 3 triangles of the strip: 10 in 4 parts, the last (2 vertices, then 11 and 0) with the odd one.
    CHECK(parts == 4);
}

TEST_CASE("A mesh's part of 65,536 vertices is full at 65,536, with 16-bit indices up to 65,535")
{
    // Triangles each of three vertices of their own: 21,845 fill 65,535 vertices, the next does not fit.
    constexpr uint32_t kTriangles = 21846;
    std::vector<uint32_t> indices(kTriangles * 3);

    for (uint32_t i = 0; i < indices.size(); ++i)
    {
        indices[i] = i;
    }

    std::vector<uint32_t> map(indices.size(), gl::kNoPartVertex);
    std::vector<uint32_t> vertices(gl::kMaxPartVertices);
    std::vector<uint16_t> partIndices(indices.size());
    const gl::MeshPart part = gl::nextMeshPart(indices, 0, map, vertices, partIndices);

    CHECK(part.triangleCount == 21845);
    CHECK(part.vertexCount == 65535);
    CHECK(partIndices[part.triangleCount * 3 - 1] == 65534);

    const gl::MeshPart rest = gl::nextMeshPart(indices, part.triangleCount, map, vertices, partIndices);

    CHECK(rest.triangleCount == 1);
    CHECK(rest.vertexCount == 3);
}

TEST_CASE("Alt+Enter switches fullscreen and never passes its Enter on")
{
    using Action = platform::AltEnter::Action;
    platform::AltEnter keys;

    CHECK(keys.key(true, false, 0, false) == Action::Pass); // Enter alone is the game's
    CHECK(keys.key(false, false, 0, false) == Action::Pass);
    CHECK(keys.key(true, false, -1, true) == Action::Pass);     // another key with Alt: the program's to drop
    CHECK(keys.key(true, false, 0, true) == Action::Switch);    // Alt+Enter
    CHECK(keys.key(true, true, 0, true) == Action::Swallow);    // its repeats
    CHECK(keys.key(false, false, 0, false) == Action::Swallow); // let go after the Alt
    CHECK(keys.key(true, false, 0, false) == Action::Pass);     // then Enter is the game's again
    CHECK(keys.key(false, false, 0, false) == Action::Pass);
    CHECK(keys.key(true, false, 1, true) == Action::Switch); // the numpad's Enter too
    CHECK(keys.key(false, false, 0, true) == Action::Pass);  // the main Enter's let go is not that one's
    CHECK(keys.key(false, false, 1, true) == Action::Swallow);
}

// ---- drawn

TEST_CASE("GL: the context and its optional features")
{
    REQUIRE_CONTEXT();
    MESSAGE("OpenGL " << std::string(gl::contextString(f, gl::kVersion)) << " ("
                      << std::string(gl::contextString(f, gl::kRenderer)) << ")");
    MESSAGE("es " << f.es << ", version " << f.versionMajor << "." << f.versionMinor << ", multisample "
                  << f.features.multisample << " x" << f.features.maxSamples << ", anisotropy " << f.features.anisotropy
                  << " x" << f.features.maxAnisotropy << ", timer queries " << f.features.timerQueries
                  << ", 32-bit indices " << f.features.uint32Indices << ", any-size textures "
                  << f.features.npotTextures << ", packed depth and stencil " << f.features.packedDepthStencil);
    CHECK(f.versionMajor >= 2);
    CHECK(f.features.multisample == (f.renderbufferStorageMultisample != nullptr));
    CHECK(f.features.multisample == (f.blitFramebuffer != nullptr));
    CHECK(f.features.timerQueries == (f.beginQuery != nullptr));

    if (!f.es && optionalFeatures)
    {
        CHECK(f.features.uint32Indices);
        CHECK(f.features.npotTextures);
        CHECK(f.features.packedDepthStencil);
    }

    if (!optionalFeatures)
    {
        CHECK(!f.features.multisample);
        CHECK(!f.features.anisotropy);
        CHECK(!f.features.timerQueries);
        CHECK(!f.features.uint32Indices);
        CHECK(!f.features.npotTextures);
        CHECK(!f.features.packedDepthStencil);
    }

    CHECK_NO_GL_ERROR();
}

TEST_CASE("GL: the depth test keeps the nearer, its writing off keeps the old depth, the depth cleared")
{
    REQUIRE_CONTEXT();

    Scene scene(f);

    f.enable(gl::kDepthTest);
    f.depthFunc(gl::kLess);

    // The left half: red near, then green far (hidden). The right half: green far, then red near (over it).
    scene.rectangle(-1, -1, 0, 1, -0.5f, kRed);
    scene.rectangle(-1, -1, 0, 1, 0.5f, kGreen);
    scene.rectangle(0, -1, 1, 1, 0.5f, kGreen);
    scene.rectangle(0, -1, 1, 1, -0.5f, kRed);
    CHECK(scene.read(16, 32) == kRed);
    CHECK(scene.read(48, 32) == kRed);

    // Blue nearest without writing its depth, then green at the middle depth: green passes where blue was drawn.
    f.depthMask(gl::kFalse);
    scene.rectangle(-1, -1, 1, 0, -0.9f, kBlue);
    f.depthMask(gl::kTrue);
    CHECK(scene.read(16, 16) == kBlue);
    scene.rectangle(-1, -1, 1, 0, -0.7f, kGreen);
    CHECK(scene.read(16, 16) == kGreen);

    // Behind the red (z -0.5): white at 0 does not pass; after the depth's clear it does.
    scene.rectangle(-1, 0, 1, 1, 0.0f, kWhite);
    CHECK(scene.read(16, 48) == kRed);
    gl::clearDepth(f, 1.0f);
    f.clear(gl::kDepthBufferBit);
    scene.rectangle(-1, 0, 1, 1, 0.0f, kWhite);
    CHECK(scene.read(16, 48) == kWhite);

    // A depth range moves the depth written: with [0.5, 1] a near rectangle (z -0.9: 0.525) loses to one drawn
    // with [0, 1] at z -0.2 (0.4).
    gl::clearDepth(f, 1.0f);
    f.clear(gl::kDepthBufferBit);
    scene.rectangle(-1, 0, 1, 1, -0.2f, kRed); // depth 0.4
    gl::depthRange(f, 0.5f, 1.0f);
    scene.rectangle(-1, 0, 1, 1, -0.9f, kBlue); // depth 0.525: behind
    gl::depthRange(f, 0.0f, 1.0f);
    CHECK(scene.read(16, 48) == kRed);
    CHECK_NO_GL_ERROR();
}

TEST_CASE("GL: culling drops the back faces, the front face's winding chosen")
{
    REQUIRE_CONTEXT();

    Scene scene(f);

    f.enable(gl::kCullFace);
    f.cullFace(gl::kBack);
    f.frontFace(gl::kCcw);
    scene.rectangle(-1, -1, 0, 1, 0, kRed, false); // front: drawn
    scene.rectangle(0, -1, 1, 1, 0, kRed, true);   // back: culled
    CHECK(scene.read(16, 32) == kRed);
    CHECK(scene.read(48, 32) == kBlack);
    f.frontFace(gl::kCw); // now the clockwise one is the front
    scene.rectangle(-1, -1, 0, 1, 0, kGreen, false);
    scene.rectangle(0, -1, 1, 1, 0, kGreen, true);
    CHECK(scene.read(16, 32) == kRed);
    CHECK(scene.read(48, 32) == kGreen);
    f.frontFace(gl::kCcw);
    CHECK_NO_GL_ERROR();
}

TEST_CASE("GL: polygon offset puts a coplanar layer in front")
{
    REQUIRE_CONTEXT();

    Scene scene(f);

    f.enable(gl::kDepthTest);
    f.depthFunc(gl::kLess);

    // A sloped rectangle (its depth changes across), then the same plane again: without offset it does not pass LESS.
    const auto sloped = [&](Rgba c)
    {
        const float r = static_cast<float>(c.r) / 255.0f;
        const float g = static_cast<float>(c.g) / 255.0f;
        const float b = static_cast<float>(c.b) / 255.0f;
        const Vertex v[6] = {{-1, -1, -0.6f, r, g, b, 1}, {1, -1, 0.6f, r, g, b, 1}, {1, 1, 0.6f, r, g, b, 1},
                             {-1, -1, -0.6f, r, g, b, 1}, {1, 1, 0.6f, r, g, b, 1},  {-1, 1, -0.6f, r, g, b, 1}};

        scene.vertices(v, 6);
        f.drawArrays(gl::kTriangles, 0, 6);
    };

    sloped(kRed);
    sloped(kGreen);
    CHECK(scene.read(10, 20) == kRed);
    CHECK(scene.read(50, 40) == kRed);
    f.enable(gl::kPolygonOffsetFill);
    f.polygonOffset(-1.0f, -2.0f);
    sloped(kBlue);
    f.disable(gl::kPolygonOffsetFill);
    CHECK(scene.read(10, 20) == kBlue);
    CHECK(scene.read(50, 40) == kBlue);
    CHECK_NO_GL_ERROR();
}

TEST_CASE("GL: blending mixes by the source's alpha; separate alpha factors")
{
    REQUIRE_CONTEXT();

    Scene scene(f);

    scene.rectangle(-1, -1, 1, 1, 0, kBlue);
    f.enable(gl::kBlend);
    f.blendEquation(gl::kFuncAdd);
    f.blendFunc(gl::kSrcAlpha, gl::kOneMinusSrcAlpha);
    scene.rectangle(-1, -1, 0, 1, 0, {255, 0, 0, 128}); // red at 128/255 over blue

    const Rgba mixed = scene.read(16, 32);

    CHECK_MESSAGE(within1(mixed, {128, 0, 127, 191}), toString(mixed)); // alpha: 128/255 * 128 + 127/255 * 255

    // Additive (one, one) on the right half, and the alpha kept by separate factors.
    f.blendFuncSeparate(gl::kOne, gl::kOne, gl::kZero, gl::kOne);
    scene.rectangle(0, -1, 1, 1, 0, {0, 100, 0, 50});
    CHECK(scene.read(48, 32) == Rgba{0, 100, 255, 255});
    CHECK_NO_GL_ERROR();
}

TEST_CASE("GL: a target's stencil: a pixel marked by its first fragment takes no other")
{
    REQUIRE_CONTEXT();

    for (const int samples : {0, 4})
    {
        if (samples > 0 && !f.features.multisample)
        {
            continue;
        }

        Scene scene(f, samples, true);

        MESSAGE("samples " << samples << ", depth " << scene.target.depthBits << " bits, stencil "
                           << scene.target.stencilBits << " bits, "
                           << std::string(scene.target.stencil != 0 ? "apart" : "packed"));

        // Desktop GL has the packed form in its core; elsewhere (and without the optional features) a driver may
        // take the stencil neither apart nor packed: then the target honestly has none (the next test case).
        if (!f.es && optionalFeatures)
        {
            CHECK(scene.target.stencilBits == 8);
        }

        if (scene.target.stencilBits == 0)
        {
            CHECK(scene.target.stencil == 0);
            CHECK(scene.target.depthBits == 16);
            MESSAGE("no stencil here: the depth's fallback is tested instead");

            continue;
        }

        REQUIRE(scene.target.stencilBits == 8);
        CHECK((scene.target.depthBits == 16 || scene.target.depthBits == 24));
        f.stencilMask(0xFF);
        f.clearStencil(0);
        scene.rectangle(-1, -1, 1, 1, 0, kWhite);
        f.clear(gl::kStencilBufferBit);
        f.enable(gl::kStencilTest);
        f.stencilFunc(gl::kNotequal, 1, 0xFF);
        f.stencilOp(gl::kKeep, gl::kKeep, gl::kReplace);
        f.enable(gl::kBlend);
        f.blendFunc(gl::kSrcAlpha, gl::kOneMinusSrcAlpha);

        // Two black halves over white overlapping in the middle: each pixel darkened once.
        scene.rectangle(-1, -1, 0.5f, 1, 0, {0, 0, 0, 128});
        scene.rectangle(-0.5f, -1, 1, 1, 0, {0, 0, 0, 128});

        const Rgba once = scene.read(8, 32);

        CHECK(within1(once, {127, 127, 127, once.a}));
        CHECK(scene.read(32, 32) == once);
        CHECK(scene.read(56, 32) == once);

        // Cleared, it takes the next again.
        f.clear(gl::kStencilBufferBit);
        scene.rectangle(-1, -1, 1, 1, 0, {0, 0, 0, 128});
        CHECK(within1(scene.read(32, 32), {64, 64, 64, scene.read(32, 32).a}));
        f.disable(gl::kStencilTest);
        f.disable(gl::kBlend);
        CHECK_NO_GL_ERROR();
    }
}

TEST_CASE("GL: a target's stencil packed with a 24-bit depth when none may stand apart")
{
    REQUIRE_CONTEXT();

    if (!f.features.packedDepthStencil)
    {
        return;
    }

    gl::Functions packed = f;

    packed.features.stencilApart = false;

    const Scene scene(packed, 0, true);

    CHECK(scene.target.depthBits == 24);
    CHECK(scene.target.stencilBits == 8);
    CHECK(scene.target.stencil == 0);
    CHECK_NO_GL_ERROR();
}

TEST_CASE("GL: a target whose stencil cannot be had takes the finest depth there is")
{
    REQUIRE_CONTEXT();

    gl::Functions alone = f;

    alone.features.stencilApart = false;
    alone.features.packedDepthStencil = false;

    for (const bool fine : {true, false})
    {
        if (fine && !f.features.depth24)
        {
            continue;
        }

        CAPTURE(fine);
        alone.features.depth24 = fine;

        const Scene scene(alone, 0, true);

        CHECK(scene.target.depthBits == (fine ? 24 : 16));
        CHECK(scene.target.stencilBits == 0);
        CHECK(scene.target.stencil == 0);
        CHECK(scene.target.depth != 0);
        CHECK_NO_GL_ERROR();
    }
}

TEST_CASE("GL: without a stencil, a strict depth test with depth written darkens a plane's pixel once")
{
    REQUIRE_CONTEXT();

    // The shadows' fallback where a target or the window has no stencil: overlapping triangles in one plane.
    for (const int samples : {0, 4})
    {
        if (samples > 0 && !f.features.multisample)
        {
            continue;
        }

        Scene scene(f, samples, false);

        CHECK(scene.target.stencilBits == 0);
        scene.rectangle(-1, -1, 1, 1, 0, kWhite);
        f.clear(gl::kDepthBufferBit);
        f.enable(gl::kDepthTest);
        f.depthFunc(gl::kLess);
        f.depthMask(gl::kTrue);
        f.enable(gl::kBlend);
        f.blendFunc(gl::kSrcAlpha, gl::kOneMinusSrcAlpha);
        scene.rectangle(-1, -1, 0.5f, 1, 0.25f, {0, 0, 0, 128});
        scene.rectangle(-0.5f, -1, 1, 1, 0.25f, {0, 0, 0, 128});

        const Rgba once = scene.read(8, 32);

        CHECK(within1(once, {127, 127, 127, once.a}));
        CHECK(scene.read(32, 32) == once);
        CHECK(scene.read(56, 32) == once);
        f.disable(gl::kBlend);
        f.disable(gl::kDepthTest);
        CHECK_NO_GL_ERROR();
    }
}

TEST_CASE("GL: the scissor limits the clear and the drawing; the colour mask")
{
    REQUIRE_CONTEXT();

    Scene scene(f);

    f.enable(gl::kScissorTest);
    f.scissor(8, 8, 16, 16);
    f.clearColor(1, 1, 1, 1);
    f.clear(gl::kColorBufferBit);
    f.clearColor(0, 0, 0, 1);
    CHECK(scene.read(8, 8) == kWhite);
    CHECK(scene.read(23, 23) == kWhite);
    CHECK(scene.read(7, 8) == kBlack);
    CHECK(scene.read(24, 23) == kBlack);
    f.scissor(32, 32, 32, 32);
    scene.rectangle(-1, -1, 1, 1, 0, kRed);
    f.disable(gl::kScissorTest);
    CHECK(scene.read(40, 40) == kRed);
    CHECK(scene.read(16, 16) == kWhite);
    CHECK(scene.read(16, 40) == kBlack);
    f.colorMask(gl::kFalse, gl::kTrue, gl::kTrue, gl::kTrue);
    scene.rectangle(-1, -1, 1, 1, 0, kWhite);
    f.colorMask(gl::kTrue, gl::kTrue, gl::kTrue, gl::kTrue);
    CHECK(scene.read(40, 40) == Rgba{255, 255, 255, 255});
    CHECK(scene.read(16, 40) == Rgba{0, 255, 255, 255});
    CHECK_NO_GL_ERROR();
}

TEST_CASE("GL: uniforms: a matrix, vectors and an array")
{
    REQUIRE_CONTEXT();

    // The colour from an array of uniforms by the vertex's index (an array indexed in a vertex shader), the position
    // scaled and moved by a matrix (by columns) and a vector.
    const char* const vertex = R"(
attribute vec2 position;
attribute float which;
uniform mat4 transform;
uniform vec2 offset;
uniform vec4 colours[3];
varying vec4 shade;
void main()
{
    shade = colours[int(which)];
    gl_Position = transform * vec4(position + offset, 0.0, 1.0);
}
)";
    const char* const fragment = R"(
precision mediump float;
uniform float brightness;
varying vec4 shade;
void main()
{
    fragmentColour = vec4(shade.rgb * brightness, shade.a);
}
)";
    constexpr const char* attributes[] = {"position", "which"};
    Scene scene(f);
    char log[1024] = {};
    const GLuint program = gl::makeProgram(f, vertex, fragment, attributes, 2, log, sizeof log);

    INFO(log);
    REQUIRE(program != 0);
    f.useProgram(program);

    // Half the size, then moved: the unit square (0..1) offset by -1 lands on -0.5..0 after the scale.
    const float half[16] = {0.5f, 0, 0, 0, 0, 0.5f, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};

    f.uniformMatrix4fv(f.getUniformLocation(program, "transform"), 1, gl::kFalse, half);
    f.uniform2f(f.getUniformLocation(program, "offset"), -1.0f, -1.0f);

    const float colours[12] = {1, 0, 0, 1, 0, 1, 0, 1, 0, 0, 1, 1};

    f.uniform4fv(f.getUniformLocation(program, "colours"), 3, colours);
    f.uniform1f(f.getUniformLocation(program, "brightness"), 1.0f);

    // Two triangles of the square: the first of colour 1 (green), the second of 2 (blue).
    const float data[] = {0, 0, 1, 1, 0, 1, 1, 1, 1, 0, 0, 2, 1, 1, 2, 0, 1, 2};

    f.bindBuffer(gl::kArrayBuffer, scene.buffer);
    f.bufferData(gl::kArrayBuffer, sizeof data, data, gl::kStaticDraw);
    f.vertexAttribPointer(0, 2, gl::kFloat, gl::kFalse, 3 * sizeof(float), nullptr);
    f.vertexAttribPointer(1, 1, gl::kFloat, gl::kFalse, 3 * sizeof(float),
                          reinterpret_cast<const void*>(2 * sizeof(float)));
    f.enableVertexAttribArray(0);
    f.enableVertexAttribArray(1);
    f.drawArrays(gl::kTriangles, 0, 6);

    // The square covers pixels 16..31 (from -0.5 to 0): the lower right triangle green, the upper left blue.
    CHECK(scene.read(28, 18) == kGreen);
    CHECK(scene.read(18, 28) == kBlue);
    CHECK(scene.read(40, 40) == kBlack);
    f.uniform1f(f.getUniformLocation(program, "brightness"), 0.0f);
    f.drawArrays(gl::kTriangles, 0, 6);
    CHECK(scene.read(28, 18) == kBlack);
    f.useProgram(0);
    f.deleteProgram(program);
    CHECK_NO_GL_ERROR();
}

TEST_CASE("GL: vertex and index buffers: 16-bit indices, static and streamed, 32-bit where the context has them")
{
    REQUIRE_CONTEXT();

    Scene scene(f);

    // Four corners of the left half, red; two triangles by 16-bit indices from a static buffer.
    const Vertex corners[4] = {
        {-1, -1, 0, 1, 0, 0, 1}, {0, -1, 0, 1, 0, 0, 1}, {0, 1, 0, 1, 0, 0, 1}, {-1, 1, 0, 1, 0, 0, 1}};

    scene.vertices(corners, 4);

    GLuint indexBuffer = 0;

    f.genBuffers(1, &indexBuffer);
    f.bindBuffer(gl::kElementArrayBuffer, indexBuffer);

    const uint16_t indices[6] = {0, 1, 2, 0, 2, 3};

    f.bufferData(gl::kElementArrayBuffer, sizeof indices, indices, gl::kStaticDraw);
    f.drawElements(gl::kTriangles, 6, gl::kUnsignedShort, nullptr);
    CHECK(scene.read(16, 32) == kRed);
    CHECK(scene.read(48, 32) == kBlack);

    // The vertices streamed anew (the right half, green), the same indices: drawn where the new ones are.
    const Vertex moved[4] = {
        {0, -1, 0, 0, 1, 0, 1}, {1, -1, 0, 0, 1, 0, 1}, {1, 1, 0, 0, 1, 0, 1}, {0, 1, 0, 0, 1, 0, 1}};

    scene.vertices(moved, 4);
    f.drawElements(gl::kTriangles, 6, gl::kUnsignedShort, nullptr);
    CHECK(scene.read(48, 32) == kGreen);

    // A part of the index buffer replaced: the second triangle (the upper left) made the first again; the right
    // half's upper left corner now black once cleared and drawn.
    const uint16_t lower[3] = {0, 1, 2};

    f.bufferSubData(gl::kElementArrayBuffer, 3 * sizeof(uint16_t), sizeof lower, lower);
    f.clear(gl::kColorBufferBit);
    f.drawElements(gl::kTriangles, 6, gl::kUnsignedShort, nullptr);
    CHECK(scene.read(60, 4) == kGreen);
    CHECK(scene.read(36, 60) == kBlack);
    scene.vertices(corners, 4);
    f.drawElements(gl::kTriangles, 6, gl::kUnsignedShort, nullptr);

    if (f.features.uint32Indices)
    {
        const Vertex blue[4] = {
            {-1, -1, 0, 0, 0, 1, 1}, {1, -1, 0, 0, 0, 1, 1}, {1, 1, 0, 0, 0, 1, 1}, {-1, 1, 0, 0, 0, 1, 1}};

        scene.vertices(blue, 4);

        const uint32_t wide[3] = {0, 1, 2}; // the lower right triangle

        f.bufferData(gl::kElementArrayBuffer, sizeof wide, wide, gl::kStaticDraw);
        f.drawElements(gl::kTriangles, 3, gl::kUnsignedInt, nullptr);
        CHECK(scene.read(60, 4) == kBlue);
        CHECK(scene.read(4, 60) == kBlack); // the upper left triangle no longer drawn
    }
    else
    {
        MESSAGE("no 32-bit indices in this context");
    }

    f.bindBuffer(gl::kElementArrayBuffer, 0);
    f.deleteBuffers(1, &indexBuffer);
    CHECK_NO_GL_ERROR();
}

namespace
{
// A texture drawn over the whole target with texels from (s0, t0) at the bottom left to (s1, t1) at the top right.
void drawTexture(gl::Functions& f, GLuint program, GLuint buffer, float s0, float t0, float s1, float t1)
{
    const float data[] = {-1, -1, s0, t0, 1, -1, s1, t0, -1, 1, s0, t1, 1, 1, s1, t1};

    f.useProgram(program);
    f.uniform1i(f.getUniformLocation(program, "picture"), 0);
    f.bindBuffer(gl::kArrayBuffer, buffer);
    f.bufferData(gl::kArrayBuffer, sizeof data, data, gl::kStaticDraw);
    f.vertexAttribPointer(0, 2, gl::kFloat, gl::kFalse, 4 * sizeof(float), nullptr);
    f.vertexAttribPointer(1, 2, gl::kFloat, gl::kFalse, 4 * sizeof(float),
                          reinterpret_cast<const void*>(2 * sizeof(float)));
    f.enableVertexAttribArray(0);
    f.enableVertexAttribArray(1);
    f.drawArrays(gl::kTriangleStrip, 0, 4);
}

GLuint textureProgram(gl::Functions& f, const char* fragment)
{
    char log[1024] = {};
    const GLuint program = gl::makeProgram(f, kTextureVertex, fragment, kTextureAttributes, 2, log, sizeof log);

    INFO(log);
    REQUIRE(program != 0);

    return program;
}
} // namespace

TEST_CASE("GL: what is written anew for every picture: a little, more, less again; kept by the caller or not")
{
    REQUIRE_CONTEXT();

    using Data = gl::StreamBuffer::Data;
    Scene scene(f);
    gl::StreamBuffer corners;
    gl::StreamBuffer indices;

    // A strip of columns, the last draws' colour in all of them: from what fits the program's own memory to what does
    // not.
    struct Case
    {
        int columns;
        Data what;
    };

    int picture = 0;

    for (const Case& c : {Case{1, Data::Stays}, Case{60, Data::Stays}, Case{2, Data::Passes}, Case{64, Data::Passes},
                          Case{3, Data::Stays}, Case{64, Data::Stays}, Case{1, Data::Passes}})
    {
        CAPTURE(picture);

        const float red = static_cast<float>(++picture) / 10.0f;
        std::vector<Vertex> v;
        std::vector<uint16_t> order{0, 0, 0}; // a triangle of nothing: the draw begins past it

        for (int i = 0; i < c.columns; ++i)
        {
            const float x0 = -1.0f + 2.0f * static_cast<float>(i) / static_cast<float>(c.columns);
            const float x1 = -1.0f + 2.0f * static_cast<float>(i + 1) / static_cast<float>(c.columns);
            const auto at = static_cast<uint16_t>(v.size());

            for (const auto& [x, y] : {std::pair{x0, -1.0f}, {x1, -1.0f}, {x1, 1.0f}, {x0, 1.0f}})
            {
                v.push_back({x, y, 0.0f, red, 0.0f, 1.0f, 1.0f});
            }

            for (const int k : {0, 1, 2, 0, 2, 3})
            {
                order.push_back(static_cast<uint16_t>(at + k));
            }
        }

        f.clearColor(0.0f, 1.0f, 0.0f, 1.0f);
        f.clear(gl::kColorBufferBit | gl::kDepthBufferBit);
        corners.write(f, gl::kArrayBuffer, static_cast<GLsizeiptr>(v.size() * sizeof(Vertex)), v.data(), c.what);
        indices.write(f, gl::kElementArrayBuffer, static_cast<GLsizeiptr>(order.size() * sizeof(uint16_t)),
                      order.data(), c.what);

        if (c.what == Data::Passes)
        {
            v.assign(v.size(), Vertex{});
            order.assign(order.size(), 0);
        }

        f.bindBuffer(gl::kArrayBuffer, scene.buffer);
        f.bindBuffer(gl::kElementArrayBuffer, 0);
        corners.bind(f, gl::kArrayBuffer);
        indices.bind(f, gl::kElementArrayBuffer);
        f.vertexAttribPointer(0, 3, gl::kFloat, gl::kFalse, sizeof(Vertex), corners.at(0));
        f.vertexAttribPointer(1, 4, gl::kFloat, gl::kFalse, sizeof(Vertex), corners.at(3 * sizeof(float)));
        f.enableVertexAttribArray(0);
        f.enableVertexAttribArray(1);
        f.drawElements(gl::kTriangles, static_cast<gl::GLsizei>(order.size() - 3), gl::kUnsignedShort,
                       indices.at(3 * sizeof(uint16_t)));
        CHECK_NO_GL_ERROR();

        for (const int x : {0, 7, 31, 32, 63})
        {
            CAPTURE(x);
            CHECK(within1(scene.read(x, 32), Rgba{static_cast<int>(red * 255.0f + 0.5f), 0, 255, 255}));
        }
    }

    corners.destroy(f);
    indices.destroy(f);
    f.bindBuffer(gl::kElementArrayBuffer, 0);
    CHECK_NO_GL_ERROR();
}

TEST_CASE("GL: textures: RGBA, nearest, sub-images, clamp and repeat")
{
    REQUIRE_CONTEXT();

    Scene scene(f);
    const GLuint program = textureProgram(f, kTextureFragment);

    // 2 x 2 texels: red, green (bottom row), blue, white (top row).
    const unsigned char texels[16] = {255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255, 255, 255, 255, 255};
    GLuint texture = 0;

    f.genTextures(1, &texture);
    f.activeTexture(gl::kTexture0);
    f.bindTexture(gl::kTexture2d, texture);
    f.pixelStorei(gl::kUnpackAlignment, 1);
    f.texImage2D(gl::kTexture2d, 0, static_cast<GLint>(gl::kRgba), 2, 2, 0, gl::kRgba, gl::kUnsignedByte, texels);
    gl::setSampling(f, gl::Filter::Nearest, gl::Wrap::ClampToEdge);
    drawTexture(f, program, scene.buffer, 0, 0, 1, 1);
    CHECK(scene.read(16, 16) == kRed);
    CHECK(scene.read(48, 16) == kGreen);
    CHECK(scene.read(16, 48) == kBlue);
    CHECK(scene.read(48, 48) == kWhite);

    // A sub-image: the top right texel black.
    const unsigned char black[4] = {0, 0, 0, 255};

    f.texSubImage2D(gl::kTexture2d, 0, 1, 1, 1, 1, gl::kRgba, gl::kUnsignedByte, black);
    drawTexture(f, program, scene.buffer, 0, 0, 1, 1);
    CHECK(scene.read(48, 48) == kBlack);
    CHECK(scene.read(16, 48) == kBlue);

    // Clamped: texels 0..2 across, the right half beyond the texture takes its right edge's texels.
    drawTexture(f, program, scene.buffer, 0, 0, 2, 1);
    CHECK(scene.read(8, 16) == kRed);
    CHECK(scene.read(24, 16) == kGreen);
    CHECK(scene.read(40, 16) == kGreen);
    CHECK(scene.read(56, 16) == kGreen);

    // Repeated (a texture of powers of two: OpenGL ES 2.0 repeats it without OES_texture_npot).
    gl::setSampling(f, gl::Filter::Nearest, gl::Wrap::Repeat);
    drawTexture(f, program, scene.buffer, 0, 0, 2, 1);
    CHECK(scene.read(8, 16) == kRed);
    CHECK(scene.read(24, 16) == kGreen);
    CHECK(scene.read(40, 16) == kRed);
    CHECK(scene.read(56, 16) == kGreen);
    f.deleteTextures(1, &texture);
    f.deleteProgram(program);
    CHECK_NO_GL_ERROR();
}

TEST_CASE("GL: textures: one channel, linear filtering, mipmaps, anisotropy")
{
    REQUIRE_CONTEXT();

    Scene scene(f);
    const GLuint grey = textureProgram(f, kChannelFragment);
    GLuint texture = 0;

    f.genTextures(1, &texture);
    f.activeTexture(gl::kTexture0);
    f.bindTexture(gl::kTexture2d, texture);
    f.pixelStorei(gl::kUnpackAlignment, 1);

    // One channel, 2 x 1: 0 and 200. Nearest: each half its own; linear: halfway between at the middle of the two
    // texels' centres.
    const unsigned char values[2] = {0, 200};

    f.texImage2D(gl::kTexture2d, 0, static_cast<GLint>(f.singleChannelFormat), 2, 1, 0, f.singleChannelFormat,
                 gl::kUnsignedByte, values);
    gl::setSampling(f, gl::Filter::Nearest, gl::Wrap::ClampToEdge);
    drawTexture(f, grey, scene.buffer, 0, 0, 1, 1);
    CHECK(scene.read(16, 32) == kBlack);
    CHECK(scene.read(48, 32) == Rgba{200, 200, 200, 255});
    gl::setSampling(f, gl::Filter::Linear, gl::Wrap::ClampToEdge);

    // Texel centres at s 0.25 and 0.75: drawn from s 0.25 (left edge) to 0.75 (right edge), pixel 31.5 is s 0.5.
    drawTexture(f, grey, scene.buffer, 0.25f, 0, 0.75f, 1);

    const Rgba middle = scene.read(31, 32); // s = 0.25 + 0.5 * 31.5 / 64

    CHECK_MESSAGE(within1(middle, {98, 98, 98, 255}), toString(middle));
    CHECK(scene.read(0, 32).r <= 3);
    CHECK(scene.read(63, 32).r >= 197);
    f.deleteProgram(grey);

    // Mipmaps: 64 x 64 of black and white columns drawn at 4 x 4 (a 16th) take the 4 x 4 level: the same grey
    // everywhere (each of its texels the mean of 16 columns), anisotropy asked as well.
    const GLuint colour = textureProgram(f, kTextureFragment);
    std::vector<unsigned char> stripes(64 * 64 * 4);

    for (size_t i = 0; i < 64 * 64; ++i)
    {
        const unsigned char v = (i % 2) == 0 ? 0 : 255;

        stripes[i * 4 + 0] = v;
        stripes[i * 4 + 1] = v;
        stripes[i * 4 + 2] = v;
        stripes[i * 4 + 3] = 255;
    }

    f.texImage2D(gl::kTexture2d, 0, static_cast<GLint>(gl::kRgba), 64, 64, 0, gl::kRgba, gl::kUnsignedByte,
                 stripes.data());
    f.generateMipmap(gl::kTexture2d);
    gl::setSampling(f, gl::Filter::Mipmaps, gl::Wrap::Repeat, 16.0f);
    f.viewport(0, 0, 4, 4);
    drawTexture(f, colour, scene.buffer, 0, 0, 1, 1);
    f.viewport(0, 0, kSize, kSize);

    for (int x = 0; x < 4; ++x)
    {
        const Rgba c = scene.read(x, 1);

        CHECK_MESSAGE((c.r >= 120 && c.r <= 135 && c.g == c.r && c.b == c.r), toString(c));
    }

    f.deleteTextures(1, &texture);
    f.deleteProgram(colour);
    CHECK_NO_GL_ERROR();
}

TEST_CASE("GL: a multisampled target resolved: inside exact, the edge between")
{
    REQUIRE_CONTEXT();

    if (!f.features.multisample)
    {
        MESSAGE("no multisampled framebuffers in this context");
        return;
    }

    Scene scene(f, 4);

    CHECK(scene.target.samples >= 2);

    // A triangle over the lower right half: its diagonal edge crosses pixels partly covered.
    const Vertex v[3] = {{-1, -1, 0, 1, 1, 1, 1}, {1, -1, 0, 1, 1, 1, 1}, {1, 1, 0, 1, 1, 1, 1}};

    scene.vertices(v, 3);
    f.drawArrays(gl::kTriangles, 0, 3);
    CHECK(scene.read(50, 10) == kWhite);
    CHECK(scene.read(10, 50) == kBlack);

    int between = 0;

    for (int i = 0; i < kSize; ++i)
    {
        const int r = scene.read(i, i).r;

        between += r > 0 && r < 255 ? 1 : 0;
    }

    CHECK(between > kSize / 2);
    CHECK_NO_GL_ERROR();
}

TEST_CASE("GL: a window with buffers of its own (iOS): read by load, bound again after a target was made")
{
    REQUIRE_CONTEXT();
    CHECK(f.windowFramebuffer == 0); // the desktop's
    CHECK(f.windowRenderbuffer == 0);

    // As SDL leaves an iOS window's context: its framebuffer bound, and the renderbuffer its swap shows.
    gl::Target window;

    REQUIRE(gl::makeTarget(f, window, kSize, kSize));
    f.bindFramebuffer(gl::kFramebuffer, window.framebuffer);
    f.bindRenderbuffer(gl::kRenderbuffer, window.depth);

    gl::Functions loaded;
    const char* missing = nullptr;

    REQUIRE(gl::load(loaded, &missing, optionalFeatures));
    CHECK(loaded.windowFramebuffer == window.framebuffer);
    CHECK(loaded.windowRenderbuffer == window.depth);

    for (const int samples : {0, 4})
    {
        for (const bool stencil : {false, true})
        {
            CAPTURE(samples);
            CAPTURE(stencil);

            gl::Target target;

            REQUIRE(gl::makeTarget(loaded, target, kSize, kSize, samples, stencil));

            GLint renderbuffer = 0;

            loaded.getIntegerv(gl::kRenderbufferBinding, &renderbuffer);
            CHECK(static_cast<GLuint>(renderbuffer) == window.depth);
            gl::deleteTarget(loaded, target);
        }
    }

    f.bindFramebuffer(gl::kFramebuffer, 0);
    f.bindRenderbuffer(gl::kRenderbuffer, 0);
    gl::deleteTarget(f, window);
    CHECK_NO_GL_ERROR();
}

TEST_CASE("GL: a timer query gives the GPU's time")
{
    REQUIRE_CONTEXT();

    if (!f.features.timerQueries)
    {
        MESSAGE("no timer queries in this context");
        return;
    }

    Scene scene(f);
    GLuint query = 0;

    f.genQueries(1, &query);
    f.beginQuery(gl::kTimeElapsed, query);

    for (int i = 0; i < 50; ++i)
    {
        scene.rectangle(-1, -1, 1, 1, 0, kRed);
    }

    f.endQuery(gl::kTimeElapsed);
    f.finish();

    GLuint available = 0;
    const uint64_t until = platform::milliseconds() + 5000;

    while (available == 0 && platform::milliseconds() < until)
    {
        f.getQueryObjectuiv(query, gl::kQueryResultAvailable, &available);
    }

    REQUIRE(available != 0);

    GLuint64 nanoseconds = 0;

    f.getQueryObjectui64v(query, gl::kQueryResult, &nanoseconds);
    MESSAGE("50 rectangles: " << nanoseconds << " ns on the GPU");
    CHECK(nanoseconds < 5000000000ull);
    f.deleteQueries(1, &query);
    CHECK_NO_GL_ERROR();
}

// The platform's entry point calls this (src/platform/sdl/Main.cpp).
int reborn::platform::programMain(int argc, char** argv)
{
    // Our own options first; the rest are doctest's.
    bool es2 = false;
    bool optional = true;
    std::vector<char*> rest;

    rest.push_back(argv[0]);

    for (int i = 1; i < argc; ++i)
    {
        if (std::strcmp(argv[i], "--gl") == 0 && i + 1 < argc)
        {
            es2 = std::strcmp(argv[++i], "es2") == 0;
        }
        else if (std::strcmp(argv[i], "--no-optional") == 0)
        {
            optional = false;
        }
        else
        {
            rest.push_back(argv[i]);
        }
    }

    doctest::Context tests;

    tests.applyCommandLine(static_cast<int>(rest.size()), rest.data());

    if (!platform::startVideo())
    {
        std::printf("GL skipped: no video: %s\n", platform::lastError());
        return 77;
    }

    int result = 0;

    {
        platform::Window window;
        platform::WindowSettings settings;

        settings.title = "reborn_gl_tests";
        settings.width = 64;
        settings.height = 64;
        settings.hidden = true;
        settings.resizable = false;
        settings.context = es2 ? platform::GlContext::Es2 : platform::GlContext::Core33;
        settings.swapInterval = platform::SwapInterval::Off;

        // One more than most drivers have, opened and closed before the tests' own (its context would take theirs).
        settings.samples = 16;

        if (window.open(settings))
        {
            mostSamples = window.samples();
            window.close();
        }

        settings.samples = 4;

        if (!window.open(settings))
        {
            std::printf("GL skipped: no window with %s: %s\n", es2 ? "OpenGL ES 2.0" : "OpenGL 3.3",
                        platform::lastError());
            platform::stopVideo();

            return 77;
        }

        std::printf("The window: %d samples, %d depth bits, %d stencil bits, swap interval %d\n", window.samples(),
                    window.depthBits(), window.stencilBits(), static_cast<int>(window.swapInterval()));

        gl::Functions functions;
        const char* missing = "";

        if (!gl::load(functions, &missing, optional))
        {
            std::printf("The driver lacks %s\n", missing);
            window.close();
            platform::stopVideo();

            return 1;
        }

        if (es2 != functions.es)
        {
            std::printf("Asked %s, got %s\n", es2 ? "OpenGL ES" : "desktop GL",
                        gl::contextString(functions, gl::kVersion));
            window.close();
            platform::stopVideo();

            return 1;
        }

        context = &functions;
        testWindow = &window;
        optionalFeatures = optional;
        result = tests.run();
        context = nullptr;
        testWindow = nullptr;
        window.close();
    }

    platform::stopVideo();

    return result;
}
