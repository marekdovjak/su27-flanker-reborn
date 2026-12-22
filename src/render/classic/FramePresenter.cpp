#include "render/classic/FramePresenter.h"

#include <array>

namespace reborn::render::classic
{
namespace
{
using namespace gl;

// The attributes' indices (their places in kAttributes).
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

// The index is the texture's first channel as 0..1 (index / 255); the palette's texel of index i lies at
// (i + 0.5) / 256. Exact in mediump: the step between two indices is far above its precision.
constexpr const char* kFragmentShader = "precision mediump float;\n"
                                        "uniform sampler2D picture;\n"
                                        "uniform sampler2D palette;\n"
                                        "varying vec2 place;\n"
                                        "void main()\n"
                                        "{\n"
                                        "    float index = texture2D(picture, place).r;\n"
                                        "    fragmentColour = texture2D(palette, vec2((index * 255.0 + 0.5) / 256.0, "
                                        "0.5));\n"
                                        "}\n";

// A strip of two triangles over all of the viewport; the picture's top row (the texture's row 0) at the top.
constexpr std::array<GLfloat, 16> kQuad = {
    -1.0f, -1.0f, 0.0f, 1.0f, // the bottom left: position, texel
    1.0f,  -1.0f, 1.0f, 1.0f, //
    -1.0f, 1.0f,  0.0f, 0.0f, //
    1.0f,  1.0f,  1.0f, 0.0f, //
};

void setNearest(const Functions& gl)
{
    gl.texParameteri(kTexture2d, kTextureMinFilter, kNearest);
    gl.texParameteri(kTexture2d, kTextureMagFilter, kNearest);
    gl.texParameteri(kTexture2d, kTextureWrapS, kClampToEdge);
    gl.texParameteri(kTexture2d, kTextureWrapT, kClampToEdge);
}
} // namespace

bool FramePresenter::create(const Functions& functions, char* log, size_t logSize)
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
    gl.uniform1i(gl.getUniformLocation(program_, "palette"), 1);

    gl.genBuffers(1, &quad_);
    gl.bindBuffer(kArrayBuffer, quad_);
    gl.bufferData(kArrayBuffer, static_cast<GLsizeiptr>(sizeof kQuad), kQuad.data(), kStaticDraw);

    gl.genTextures(1, &pictureTexture_);
    gl.genTextures(1, &paletteTexture_);
    gl.activeTexture(kTexture0 + 1);
    gl.bindTexture(kTexture2d, paletteTexture_);
    setNearest(gl);
    gl.activeTexture(kTexture0);
    gl.bindTexture(kTexture2d, pictureTexture_);
    setNearest(gl);
    // A row of one channel is as long as the picture is wide: no padding to 4 bytes.
    gl.pixelStorei(kUnpackAlignment, 1);
    return true;
}

void FramePresenter::destroy()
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
    if (pictureTexture_ != 0)
    {
        gl.deleteTextures(1, &pictureTexture_);
    }
    if (paletteTexture_ != 0)
    {
        gl.deleteTextures(1, &paletteTexture_);
    }
    program_ = quad_ = pictureTexture_ = paletteTexture_ = 0;
    width_ = height_ = 0;
    gl_ = nullptr;
}

void FramePresenter::setPicture(std::span<const uint8_t> indices, int32_t width, int32_t height)
{
    if (gl_ == nullptr || width <= 0 || height <= 0 ||
        indices.size() < static_cast<size_t>(width) * static_cast<size_t>(height))
    {
        width_ = height_ = 0;
        return;
    }
    const Functions& gl = *gl_;
    gl.activeTexture(kTexture0);
    gl.bindTexture(kTexture2d, pictureTexture_);
    const GLenum format = gl.singleChannelFormat;
    gl.texImage2D(kTexture2d, 0, static_cast<GLint>(format), width, height, 0, format, kUnsignedByte, indices.data());
    width_ = width;
    height_ = height;
}

void FramePresenter::setPalette(const data::FramePalette& palette)
{
    if (gl_ == nullptr)
    {
        return;
    }
    std::array<uint8_t, 256 * 4> rgba{};
    for (size_t i = 0; i < palette.size(); ++i)
    {
        rgba[i * 4] = palette[i].r;
        rgba[i * 4 + 1] = palette[i].g;
        rgba[i * 4 + 2] = palette[i].b;
        rgba[i * 4 + 3] = 255;
    }
    const Functions& gl = *gl_;
    gl.activeTexture(kTexture0 + 1);
    gl.bindTexture(kTexture2d, paletteTexture_);
    gl.texImage2D(kTexture2d, 0, static_cast<GLint>(kRgba), 256, 1, 0, kRgba, kUnsignedByte, rgba.data());
    gl.activeTexture(kTexture0);
}

void FramePresenter::drawQuad() const
{
    const Functions& gl = *gl_;
    gl.useProgram(program_);
    gl.activeTexture(kTexture0 + 1);
    gl.bindTexture(kTexture2d, paletteTexture_);
    gl.activeTexture(kTexture0);
    gl.bindTexture(kTexture2d, pictureTexture_);
    gl.bindBuffer(kArrayBuffer, quad_);
    constexpr GLsizei kStride = 4 * sizeof(GLfloat);
    gl.vertexAttribPointer(kPosition, 2, kFloat, kFalse, kStride, nullptr);
    gl.vertexAttribPointer(kTexel, 2, kFloat, kFalse, kStride, reinterpret_cast<const void*>(2 * sizeof(GLfloat)));
    gl.enableVertexAttribArray(kPosition);
    gl.enableVertexAttribArray(kTexel);
    gl.drawArrays(kTriangleStrip, 0, 4);
}

PicturePlace picturePlace(int32_t areaWidth, int32_t areaHeight, int32_t pictureWidth, int32_t pictureHeight)
{
    if (pictureWidth <= 0 || pictureHeight <= 0 || areaWidth <= 0 || areaHeight <= 0)
    {
        return {};
    }
    // The largest size of the picture's shape inside the area; by a whole factor when it fits at least once, so
    // every pixel of the picture is as many pixels of the window as the next.
    int64_t width = 0;
    int64_t height = 0;
    const int64_t wholeFactor =
        areaWidth / pictureWidth < areaHeight / pictureHeight ? areaWidth / pictureWidth : areaHeight / pictureHeight;
    if (wholeFactor >= 1)
    {
        width = pictureWidth * wholeFactor;
        height = pictureHeight * wholeFactor;
    }
    else if (static_cast<int64_t>(areaWidth) * pictureHeight <= static_cast<int64_t>(areaHeight) * pictureWidth)
    {
        width = areaWidth;
        height = static_cast<int64_t>(areaWidth) * pictureHeight / pictureWidth;
    }
    else
    {
        height = areaHeight;
        width = static_cast<int64_t>(areaHeight) * pictureWidth / pictureHeight;
    }
    return {static_cast<int32_t>((areaWidth - width) / 2), static_cast<int32_t>((areaHeight - height) / 2),
            static_cast<int32_t>(width), static_cast<int32_t>(height)};
}

void FramePresenter::draw(int32_t areaWidth, int32_t areaHeight) const
{
    if (gl_ == nullptr)
    {
        return;
    }
    const Functions& gl = *gl_;
    gl.viewport(0, 0, areaWidth, areaHeight);
    gl.clearColor(0.1f, 0.1f, 0.1f, 1.0f);
    gl.clear(kColorBufferBit);
    if (width_ <= 0 || height_ <= 0 || areaWidth <= 0 || areaHeight <= 0)
    {
        return;
    }
    const PicturePlace place = picturePlace(areaWidth, areaHeight, width_, height_);
    gl.viewport(static_cast<GLint>(place.x), static_cast<GLint>((areaHeight - place.height) / 2),
                static_cast<GLsizei>(place.width), static_cast<GLsizei>(place.height));
    drawQuad();
}

bool FramePresenter::capture(std::span<uint8_t> rgba) const
{
    if (gl_ == nullptr || width_ <= 0 || height_ <= 0 ||
        rgba.size() < static_cast<size_t>(width_) * static_cast<size_t>(height_) * 4)
    {
        return false;
    }
    const Functions& gl = *gl_;
    GLuint target = 0;
    GLuint framebuffer = 0;
    gl.genTextures(1, &target);
    gl.activeTexture(kTexture0);
    gl.bindTexture(kTexture2d, target);
    setNearest(gl);
    gl.texImage2D(kTexture2d, 0, static_cast<GLint>(kRgba), width_, height_, 0, kRgba, kUnsignedByte, nullptr);
    gl.genFramebuffers(1, &framebuffer);
    gl.bindFramebuffer(kFramebuffer, framebuffer);
    gl.framebufferTexture2D(kFramebuffer, kColorAttachment0, kTexture2d, target, 0);
    const bool complete = gl.checkFramebufferStatus(kFramebuffer) == kFramebufferComplete;
    if (complete)
    {
        gl.viewport(0, 0, width_, height_);
        drawQuad();
        gl.pixelStorei(kPackAlignment, 4); // rows of R, G, B, A are whole words
        gl.readPixels(0, 0, width_, height_, kRgba, kUnsignedByte, rgba.data());
    }
    gl.bindFramebuffer(kFramebuffer, 0);
    gl.deleteFramebuffers(1, &framebuffer);
    gl.deleteTextures(1, &target);
    return complete && gl.getError() == kNoError;
}

} // namespace reborn::render::classic
