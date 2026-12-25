// Classic smooth's picture drawn through the GL layer (.claude/docs/render-classic.md "Classic smooth: the picture
// drawn"): a SmoothPicture's vertices and draws into a target of the original's window, 640 x 480, which keeps what it
// holds from picture to picture as the original's window does (it is never cleared: the sky's bands cover the view),
// the stipple by a shader (OpenGL ES 2.0 has none); then the target scaled into the window as classic flat's frame is
// (render-classic.md "The frame presenter"), or read back. OpenGL ES 2.0's features only.
#pragma once

#include "render/classic/PicturePlace.h"
#include "render/classic/PictureScaler.h"
#include "render/gl/Gl.h"

#include <cstddef>
#include <cstdint>
#include <span>

namespace reborn::render::classic
{

class SmoothPicture;

class SmoothRenderer
{
public:
    SmoothRenderer() = default;
    ~SmoothRenderer() = default;
    SmoothRenderer(const SmoothRenderer&) = delete;
    SmoothRenderer& operator=(const SmoothRenderer&) = delete;

    // The programs, the buffers, the stipple's texture and the target (cleared to black), in the current context.
    // false with the driver's log in `log`.
    bool create(const gl::Functions& functions, char* log, size_t logSize);
    // Frees them; the context must still be current.
    void destroy();

    // The picture's draws over what the target holds.
    void draw(const SmoothPicture& picture);
    // The target into the window's drawing area of the size given: cleared, scaled as the frame presenter draws.
    void present(int32_t areaWidth, int32_t areaHeight, PictureFit fit);
    // The target read back: 640 x 480 pixels of R, G, B, A, the bottom row first. false when `rgba` is too small or
    // GL reports an error.
    bool capture(std::span<uint8_t> rgba) const;

private:
    void drawTarget() const;

    const gl::Functions* gl_ = nullptr;
    gl::Target target_{};
    gl::GLuint drawProgram_ = 0;
    gl::GLuint presentProgram_ = 0;
    gl::GLuint vertices_ = 0;
    gl::GLuint quad_ = 0;
    gl::GLuint stipple_ = 0;
    gl::GLint stippledAt_ = -1;
    PictureScaler scaler_;
};

} // namespace reborn::render::classic
