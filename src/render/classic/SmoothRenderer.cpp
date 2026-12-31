#include "render/classic/SmoothRenderer.h"

#include "render/classic/SmoothPicture.h"

#include <array>

namespace reborn::render::classic
{
namespace
{
using namespace gl;

constexpr GLuint kPosition = 0;
constexpr GLuint kColour = 1;
constexpr const char* kDrawAttributes[] = {"position", "colour"};

// A vertex in the window's pixels (GL's way, from the bottom left) onto the 640 x 480 target.
constexpr const char* kDrawVertex = "attribute vec2 position;\n"
                                    "attribute vec4 colour;\n"
                                    "varying vec4 shade;\n"
                                    "void main()\n"
                                    "{\n"
                                    "    shade = colour;\n"
                                    "    gl_Position = vec4(position.x / 320.0 - 1.0, position.y / 240.0 - 1.0, 0.0, "
                                    "1.0);\n"
                                    "}\n";

// The polygon stipple: the fragment's pixel in the window's 8 x 8 cell (from its bottom left) looked up in the
// pattern's texture, drawn only where its texel is set. The pixel's place wants more than mediump's 10 bits where the
// platform has them.
constexpr const char* kDrawFragment = "#ifdef GL_FRAGMENT_PRECISION_HIGH\n"
                                      "precision highp float;\n"
                                      "#else\n"
                                      "precision mediump float;\n"
                                      "#endif\n"
                                      "uniform sampler2D stipple;\n"
                                      "uniform float stippled;\n"
                                      "varying vec4 shade;\n"
                                      "void main()\n"
                                      "{\n"
                                      "    if (stippled > 0.5)\n"
                                      "    {\n"
                                      "        vec2 cell = mod(floor(gl_FragCoord.xy), 8.0);\n"
                                      "        if (texture2D(stipple, (cell + 0.5) / 8.0).r < 0.5)\n"
                                      "        {\n"
                                      "            discard;\n"
                                      "        }\n"
                                      "    }\n"
                                      "    fragmentColour = shade;\n"
                                      "}\n";

constexpr GLuint kTexel = 1;
constexpr const char* kPresentAttributes[] = {"position", "texel"};
constexpr const char* kPresentVertex = "attribute vec2 position;\n"
                                       "attribute vec2 texel;\n"
                                       "varying vec2 place;\n"
                                       "void main()\n"
                                       "{\n"
                                       "    place = texel;\n"
                                       "    gl_Position = vec4(position, 0.0, 1.0);\n"
                                       "}\n";
constexpr const char* kPresentFragment = "#ifdef GL_FRAGMENT_PRECISION_HIGH\n"
                                         "precision highp float;\n"
                                         "#else\n"
                                         "precision mediump float;\n"
                                         "#endif\n"
                                         "uniform sampler2D picture;\n"
                                         "varying vec2 place;\n"
                                         "void main()\n"
                                         "{\n"
                                         "    fragmentColour = vec4(texture2D(picture, place).rgb, 1.0);\n"
                                         "}\n";

// The target's texture over the viewport: its row 0 (the window's bottom row) at the bottom.
constexpr std::array<GLfloat, 16> kQuad = {
    -1.0f, -1.0f, 0.0f, 0.0f, //
    1.0f,  -1.0f, 1.0f, 0.0f, //
    -1.0f, 1.0f,  0.0f, 1.0f, //
    1.0f,  1.0f,  1.0f, 1.0f, //
};

void setNearest(const Functions& gl)
{
    gl.texParameteri(kTexture2d, kTextureMinFilter, kNearest);
    gl.texParameteri(kTexture2d, kTextureMagFilter, kNearest);
    gl.texParameteri(kTexture2d, kTextureWrapS, kClampToEdge);
    gl.texParameteri(kTexture2d, kTextureWrapT, kClampToEdge);
}
} // namespace

bool SmoothRenderer::create(const Functions& functions, char* log, size_t logSize)
{
    destroy();
    gl_ = &functions;

    const Functions& gl = functions;

    drawProgram_ = makeProgram(gl, kDrawVertex, kDrawFragment, kDrawAttributes, 2, log, logSize);
    presentProgram_ = makeProgram(gl, kPresentVertex, kPresentFragment, kPresentAttributes, 2, log, logSize);

    if (drawProgram_ == 0 || presentProgram_ == 0 || !scaler_.create(gl, log, logSize))
    {
        destroy();
        return false;
    }

    gl.useProgram(drawProgram_);
    gl.uniform1i(gl.getUniformLocation(drawProgram_, "stipple"), 0);
    stippledAt_ = gl.getUniformLocation(drawProgram_, "stippled");
    gl.useProgram(presentProgram_);
    gl.uniform1i(gl.getUniformLocation(presentProgram_, "picture"), 0);

    gl.genBuffers(1, &vertices_);
    gl.genBuffers(1, &quad_);
    gl.bindBuffer(kArrayBuffer, quad_);
    gl.bufferData(kArrayBuffer, static_cast<GLsizeiptr>(sizeof kQuad), kQuad.data(), kStaticDraw);
    gl.genTextures(1, &stipple_);
    gl.activeTexture(kTexture0);
    gl.bindTexture(kTexture2d, stipple_);
    setNearest(gl);

    std::array<uint8_t, 64> none{};

    gl.pixelStorei(kUnpackAlignment, 1);

    const GLenum format = gl.singleChannelFormat;

    gl.texImage2D(kTexture2d, 0, static_cast<GLint>(format), 8, 8, 0, format, kUnsignedByte, none.data());

    if (!makeTarget(gl, target_, kSmoothWidth, kSmoothHeight))
    {
        destroy();

        const char text[] = "the smooth picture's target cannot be made";

        for (size_t i = 0; i < logSize; ++i)
        {
            log[i] = i + 1 < logSize && i < sizeof text ? text[i] : '\0';
        }

        return false;
    }

    gl.bindFramebuffer(kFramebuffer, target_.framebuffer);
    gl.viewport(0, 0, kSmoothWidth, kSmoothHeight);
    gl.clearColor(0.0f, 0.0f, 0.0f, 1.0f);
    gl.clear(kColorBufferBit);
    gl.bindFramebuffer(kFramebuffer, gl.windowFramebuffer);

    return gl.getError() == kNoError;
}

void SmoothRenderer::destroy()
{
    if (gl_ == nullptr)
    {
        return;
    }

    const Functions& gl = *gl_;

    scaler_.destroy();

    if (drawProgram_ != 0)
    {
        gl.deleteProgram(drawProgram_);
    }

    if (presentProgram_ != 0)
    {
        gl.deleteProgram(presentProgram_);
    }

    if (vertices_ != 0)
    {
        gl.deleteBuffers(1, &vertices_);
    }

    if (quad_ != 0)
    {
        gl.deleteBuffers(1, &quad_);
    }

    if (stipple_ != 0)
    {
        gl.deleteTextures(1, &stipple_);
    }

    if (target_.framebuffer != 0)
    {
        deleteTarget(gl, target_);
    }

    target_ = gl::Target{};
    drawProgram_ = presentProgram_ = vertices_ = quad_ = stipple_ = 0;
    stippledAt_ = -1;
    gl_ = nullptr;
}

void SmoothRenderer::draw(const SmoothPicture& picture)
{
    if (gl_ == nullptr)
    {
        return;
    }

    const Functions& gl = *gl_;
    const std::span<const SmoothVertex> vertices = picture.vertices();

    gl.bindFramebuffer(kFramebuffer, target_.framebuffer);
    gl.viewport(0, 0, kSmoothWidth, kSmoothHeight);
    gl.disable(kDepthTest);
    gl.disable(kStencilTest);
    gl.disable(kCullFace);
    gl.disable(kScissorTest);
    gl.disable(kPolygonOffsetFill);
    gl.colorMask(kTrue, kTrue, kTrue, kTrue);
    gl.blendFunc(kSrcAlpha, kOneMinusSrcAlpha);
    gl.disable(kBlend);
    gl.useProgram(drawProgram_);
    gl.uniform1f(stippledAt_, 0.0f);
    gl.activeTexture(kTexture0);
    gl.bindTexture(kTexture2d, stipple_);
    gl.bindBuffer(kArrayBuffer, vertices_);

    if (!vertices.empty())
    {
        streamData(gl, kArrayBuffer, static_cast<GLsizeiptr>(vertices.size_bytes()), vertices.data());
    }

    constexpr GLsizei kStride = sizeof(SmoothVertex);

    gl.vertexAttribPointer(kPosition, 2, kFloat, kFalse, kStride, nullptr);
    gl.vertexAttribPointer(kColour, 4, kUnsignedByte, kTrue, kStride,
                           reinterpret_cast<const void*>(2 * sizeof(GLfloat)));
    gl.enableVertexAttribArray(kPosition);
    gl.enableVertexAttribArray(kColour);

    bool blending = false;
    bool stippling = false;
    uint64_t pattern = 0;
    bool patternSet = false;
    const GLenum format = gl.singleChannelFormat;

    for (const SmoothCommand& command : picture.commands())
    {
        if (command.blend != blending)
        {
            blending = command.blend;
            blending ? gl.enable(kBlend) : gl.disable(kBlend);
        }

        if (command.stipple != stippling)
        {
            stippling = command.stipple;
            gl.uniform1f(stippledAt_, stippling ? 1.0f : 0.0f);
        }

        if (command.stipple && (!patternSet || command.pattern != pattern))
        {
            pattern = command.pattern;
            patternSet = true;

            const std::array<uint8_t, 64> texels = smoothStippleTexels(pattern);

            gl.texSubImage2D(kTexture2d, 0, 0, 0, 8, 8, format, kUnsignedByte, texels.data());
        }

        gl.drawArrays(command.draw == SmoothDraw::Lines ? kLines : kTriangles, static_cast<GLint>(command.first),
                      static_cast<GLsizei>(command.count));
    }

    gl.disable(kBlend);
    gl.disableVertexAttribArray(kColour);
    gl.bindFramebuffer(kFramebuffer, gl.windowFramebuffer);
}

void SmoothRenderer::present(int32_t areaWidth, int32_t areaHeight, PictureFit fit)
{
    if (gl_ == nullptr)
    {
        return;
    }

    const Functions& gl = *gl_;

    gl.bindFramebuffer(kFramebuffer, gl.windowFramebuffer);
    gl.disable(kBlend);
    gl.disable(kScissorTest);
    gl.disable(kDepthTest);
    gl.disable(kStencilTest);

    const PicturePlace place = picturePlace(areaWidth, areaHeight, kSmoothWidth, kSmoothHeight, fit);
    const bool scaled = fit == PictureFit::Fill && scaler_.begin(place, kSmoothWidth, kSmoothHeight);

    if (scaled)
    {
        drawTarget();
        scaler_.end();
    }

    gl.viewport(0, 0, areaWidth, areaHeight);
    gl.clearColor(0.1f, 0.1f, 0.1f, 1.0f);
    gl.clear(kColorBufferBit);

    if (place.width <= 0 || place.height <= 0)
    {
        return;
    }

    if (scaled)
    {
        scaler_.draw(place, areaHeight);
        return;
    }

    setPlaceViewport(gl, place, areaHeight);
    drawTarget();
}

void SmoothRenderer::drawTarget() const
{
    const Functions& gl = *gl_;

    gl.useProgram(presentProgram_);
    gl.activeTexture(kTexture0);
    gl.bindTexture(kTexture2d, target_.texture);
    gl.bindBuffer(kArrayBuffer, quad_);

    constexpr GLsizei kStride = 4 * sizeof(GLfloat);

    gl.vertexAttribPointer(kPosition, 2, kFloat, kFalse, kStride, nullptr);
    gl.vertexAttribPointer(kTexel, 2, kFloat, kFalse, kStride, reinterpret_cast<const void*>(2 * sizeof(GLfloat)));
    gl.enableVertexAttribArray(kPosition);
    gl.enableVertexAttribArray(kTexel);
    gl.drawArrays(kTriangleStrip, 0, 4);
    gl.disableVertexAttribArray(kTexel);
}

bool SmoothRenderer::capture(std::span<uint8_t> rgba) const
{
    if (gl_ == nullptr || rgba.size() < static_cast<size_t>(kSmoothWidth) * kSmoothHeight * 4)
    {
        return false;
    }

    const Functions& gl = *gl_;

    gl.bindFramebuffer(kFramebuffer, target_.framebuffer);
    gl.pixelStorei(kPackAlignment, 4);
    gl.readPixels(0, 0, kSmoothWidth, kSmoothHeight, kRgba, kUnsignedByte, rgba.data());
    gl.bindFramebuffer(kFramebuffer, gl.windowFramebuffer);

    return gl.getError() == kNoError;
}

} // namespace reborn::render::classic
