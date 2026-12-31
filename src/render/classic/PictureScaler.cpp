#include "render/classic/PictureScaler.h"

#include <array>

namespace reborn::render::classic
{
namespace
{
using namespace gl;

constexpr GLuint kPosition = 0;
constexpr GLuint kTexel = 1;
constexpr const char* kAttributes[] = {"position", "texel"};

constexpr const char* kVertexShader = "attribute vec2 position;\n"
                                      "attribute vec2 texel;\n"
                                      "varying vec2 place;\n"
                                      "void main()\n"
                                      "{\n"
                                      "    place = texel;\n"
                                      "    gl_Position = vec4(position, 0.0, 1.0);\n"
                                      "}\n";
// (highp where the chip has it: the place in the picture, FramePresenter.cpp.)
constexpr const char* kFragmentShader = "#ifdef GL_FRAGMENT_PRECISION_HIGH\n"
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

// The texture over the viewport, its row 0 (the picture's bottom row) at the bottom.
constexpr std::array<GLfloat, 16> kQuad = {
    -1.0f, -1.0f, 0.0f, 0.0f, // the bottom left: position, texel
    1.0f,  -1.0f, 1.0f, 0.0f, //
    -1.0f, 1.0f,  0.0f, 1.0f, //
    1.0f,  1.0f,  1.0f, 1.0f, //
};
} // namespace

void setPlaceViewport(const Functions& functions, const PicturePlace& place, int32_t areaHeight)
{
    functions.viewport(static_cast<GLint>(place.x), static_cast<GLint>((areaHeight - place.height) / 2),
                       static_cast<GLsizei>(place.width), static_cast<GLsizei>(place.height));
}

bool PictureScaler::create(const Functions& functions, char* log, size_t logSize)
{
    destroy();
    gl_ = &functions;

    const Functions& gl = functions;

    program_ = makeProgram(gl, kVertexShader, kFragmentShader, kAttributes, 2, log, logSize);

    if (program_ == 0)
    {
        return false;
    }

    gl.useProgram(program_);
    gl.uniform1i(gl.getUniformLocation(program_, "picture"), 0);
    gl.genBuffers(1, &quad_);
    gl.bindBuffer(kArrayBuffer, quad_);
    gl.bufferData(kArrayBuffer, static_cast<GLsizeiptr>(sizeof kQuad), kQuad.data(), kStaticDraw);
    gl.genTextures(1, &texture_);
    gl.activeTexture(kTexture0);
    gl.bindTexture(kTexture2d, texture_);
    setSampling(gl, Filter::Linear, Wrap::ClampToEdge);
    gl.genFramebuffers(1, &framebuffer_);
    gl.getIntegerv(kMaxTextureSize, &mostTexels_);

    return true;
}

void PictureScaler::destroy()
{
    if (gl_ == nullptr)
    {
        return;
    }

    const Functions& gl = *gl_;

    if (program_ != 0)
    {
        gl.deleteProgram(program_);
    }

    if (quad_ != 0)
    {
        gl.deleteBuffers(1, &quad_);
    }

    if (framebuffer_ != 0)
    {
        gl.deleteFramebuffers(1, &framebuffer_);
    }

    if (texture_ != 0)
    {
        gl.deleteTextures(1, &texture_);
    }

    program_ = quad_ = texture_ = framebuffer_ = 0;
    width_ = height_ = 0;
    usable_ = false;
    gl_ = nullptr;
}

bool PictureScaler::begin(const PicturePlace& place, int32_t pictureWidth, int32_t pictureHeight)
{
    if (gl_ == nullptr)
    {
        return false;
    }

    const Functions& gl = *gl_;
    const int32_t factor = sharpFactor(place, pictureWidth, pictureHeight, mostTexels_);

    if (factor == 0)
    {
        return false;
    }

    const int32_t width = pictureWidth * factor;
    const int32_t height = pictureHeight * factor;

    gl.bindFramebuffer(kFramebuffer, framebuffer_);

    if (width != width_ || height != height_)
    {
        gl.activeTexture(kTexture0);
        gl.bindTexture(kTexture2d, texture_);
        gl.texImage2D(kTexture2d, 0, static_cast<GLint>(kRgba), width, height, 0, kRgba, kUnsignedByte, nullptr);
        gl.framebufferTexture2D(kFramebuffer, kColorAttachment0, kTexture2d, texture_, 0);
        usable_ = gl.checkFramebufferStatus(kFramebuffer) == kFramebufferComplete;
        width_ = width;
        height_ = height;
    }

    if (!usable_)
    {
        gl.bindFramebuffer(kFramebuffer, gl.windowFramebuffer);
        return false;
    }

    gl.viewport(0, 0, width, height);

    return true;
}

void PictureScaler::end()
{
    gl_->bindFramebuffer(kFramebuffer, gl_->windowFramebuffer);
}

void PictureScaler::draw(const PicturePlace& place, int32_t areaHeight) const
{
    const Functions& gl = *gl_;

    setPlaceViewport(gl, place, areaHeight);
    gl.useProgram(program_);
    gl.activeTexture(kTexture0);
    gl.bindTexture(kTexture2d, texture_);
    gl.bindBuffer(kArrayBuffer, quad_);

    constexpr GLsizei kStride = 4 * sizeof(GLfloat);

    gl.vertexAttribPointer(kPosition, 2, kFloat, kFalse, kStride, nullptr);
    gl.vertexAttribPointer(kTexel, 2, kFloat, kFalse, kStride, reinterpret_cast<const void*>(2 * sizeof(GLfloat)));
    gl.enableVertexAttribArray(kPosition);
    gl.enableVertexAttribArray(kTexel);
    gl.drawArrays(kTriangleStrip, 0, 4);
    gl.disableVertexAttribArray(kTexel);
}

} // namespace reborn::render::classic
