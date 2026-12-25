// The touch controls drawn over the picture (.claude/docs/touch.md "The picture"): the shapes of scene's
// TouchControls, antialiased by their distance to the edge, half transparent, in one draw into the framebuffer bound.
#pragma once

#include "render/gl/Gl.h"
#include "scene/TouchControls.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace reborn::render::touch
{

class TouchPainter
{
public:
    // The program and the buffers; false when a shader does not compile, the driver's log in `log`. The functions
    // must live while the painter does.
    bool create(const gl::Functions& functions, char* log, size_t logSize);
    void destroy();
    bool made() const
    {
        return gl_ != nullptr;
    }

    // The shapes over what the framebuffer bound holds, its area of the size given with its first row at the top. The
    // state it changes is left as the renderers leave it: no blending, no attribute array on.
    void draw(std::span<const scene::TouchShape> shapes, int32_t width, int32_t height);

private:
    static constexpr size_t kFloats = 16; // a vertex's
    static constexpr size_t kBatch = 256; // the shapes of a draw

    const gl::Functions* gl_ = nullptr;
    gl::GLuint program_ = 0;
    gl::GLuint vertices_ = 0;
    gl::GLuint indices_ = 0;
    std::array<float, kBatch * 4 * kFloats> batch_{};
};

} // namespace reborn::render::touch
