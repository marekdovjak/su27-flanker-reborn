// A classic picture scaled sharply to a size that is no whole multiple of its own (.claude/docs/render-classic.md "The
// frame presenter"): its owner draws it by a whole factor with the nearest pixel into this texture, then a linear
// filter takes that down to the picture's place in the window. Used by the frame presenter (classic flat) and by
// classic smooth's renderer. OpenGL ES 2.0's features only.
#pragma once

#include "render/classic/PicturePlace.h"
#include "render/gl/Gl.h"

#include <cstddef>

namespace reborn::render::classic
{

class PictureScaler
{
public:
    PictureScaler() = default;
    ~PictureScaler() = default;
    PictureScaler(const PictureScaler&) = delete;
    PictureScaler& operator=(const PictureScaler&) = delete;

    // The program, the quad and the texture's framebuffer, in the current context. false with the driver's log in
    // `log`.
    bool create(const gl::Functions& functions, char* log, size_t logSize);
    // Frees them; the context must still be current.
    void destroy();

    // A picture of the size given that goes to `place`: true when it needs two passes, then the texture of the
    // picture's whole multiple is bound to be drawn into, its viewport set (the caller draws the picture over all of
    // it, upright, then calls end and draw). false when the caller draws straight into the window: the place is a
    // whole multiple, or the driver cannot draw into the texture.
    bool begin(const PicturePlace& place, int32_t pictureWidth, int32_t pictureHeight);
    // The window bound again.
    void end();
    // The texture into the window at `place`.
    void draw(const PicturePlace& place, int32_t areaHeight) const;

private:
    const gl::Functions* gl_ = nullptr;
    gl::GLuint program_ = 0;
    gl::GLuint quad_ = 0;
    gl::GLuint texture_ = 0;
    gl::GLuint framebuffer_ = 0;
    gl::GLint mostTexels_ = 0;
    int32_t width_ = 0; // the texture's size
    int32_t height_ = 0;
    bool usable_ = false; // the framebuffer complete at that size
};

// The viewport over `place` in an area of this height (GL counts from the bottom).
void setPlaceViewport(const gl::Functions& functions, const PicturePlace& place, int32_t areaHeight);

} // namespace reborn::render::classic
