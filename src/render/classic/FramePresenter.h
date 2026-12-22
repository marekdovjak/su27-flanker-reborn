// An 8-bit picture shown through its palette, as the classic modes show their frame (architecture.md "The renderer
// and OpenGL": the 8-bit frame goes through the palette into a texture): the indices in a texture of one channel, the
// 256 colours in another, a fragment shader looks each pixel's colour up. Drawn into the window, scaled to fit with
// its shape kept, or into a picture of its own size that is read back (a capture). OpenGL ES 2.0's features only
// (.claude/docs/render-gl.md "The frame presenter").
#pragma once

#include "core/Types.h"
#include "data/Palette.h"
#include "render/gl/Gl.h"

#include <cstddef>
#include <span>

namespace reborn::render::classic
{

// Where draw puts a picture in an area (from its top left): scaled to fit with its shape kept, by a whole factor when
// the area is at least the picture's size, centred. All 0 for an empty area or picture.
struct PicturePlace
{
    int32_t x = 0;
    int32_t y = 0;
    int32_t width = 0;
    int32_t height = 0;
};
PicturePlace picturePlace(int32_t areaWidth, int32_t areaHeight, int32_t pictureWidth, int32_t pictureHeight);

class FramePresenter
{
public:
    FramePresenter() = default;
    ~FramePresenter() = default;
    FramePresenter(const FramePresenter&) = delete;
    FramePresenter& operator=(const FramePresenter&) = delete;

    // The program, the quad and the two textures, in the current context. false with the driver's log in `log`.
    bool create(const gl::Functions& functions, char* log, size_t logSize);
    // Frees them; the context must still be current.
    void destroy();

    // The picture: width x height frame indices, row after row from the top. The indices are copied into GL.
    void setPicture(std::span<const uint8_t> indices, int32_t width, int32_t height);
    // The colours of the 256 frame indices.
    void setPalette(const data::FramePalette& palette);

    int32_t width() const
    {
        return width_;
    }
    int32_t height() const
    {
        return height_;
    }

    // Into the window's drawing area of the size given: cleared, the picture scaled to fit with its shape kept, by a
    // whole factor when the area is at least the picture's size, centred.
    void draw(int32_t areaWidth, int32_t areaHeight) const;

    // The picture drawn at its own size off the window and read back: width x height pixels of R, G, B, A, the
    // bottom row first (as GL gives them). false when `rgba` is too small or the driver cannot draw off the window.
    bool capture(std::span<uint8_t> rgba) const;

private:
    void drawQuad() const;

    const gl::Functions* gl_ = nullptr;
    gl::GLuint program_ = 0;
    gl::GLuint quad_ = 0;
    gl::GLuint pictureTexture_ = 0;
    gl::GLuint paletteTexture_ = 0;
    int32_t width_ = 0;
    int32_t height_ = 0;
};

} // namespace reborn::render::classic
