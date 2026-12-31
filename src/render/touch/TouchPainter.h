// The touch controls drawn over the picture (.claude/docs/touch.md "The picture"): the shapes of scene's
// TouchControls, antialiased by their distance to the edge, half transparent, in a few draws into the framebuffer
// bound.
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
    static constexpr size_t kBatch = 64;  // the shapes of a draw
    static constexpr size_t kKept = 8;    // the first draws' shapes stay in buffers of their own

    // What a draw's buffer holds: sent again only when its shapes or the area are others. Most of the controls stand
    // still from picture to picture, and a small graphics chip takes long for every sending.
    struct Kept
    {
        gl::StreamBuffer stream;
        int32_t width = 0;
        int32_t height = 0;
        size_t count = 0;
        std::array<scene::TouchShape, kBatch> shapes{};
    };

    void put(gl::StreamBuffer& stream, std::span<const scene::TouchShape> shapes, int32_t width, int32_t height);

    const gl::Functions* gl_ = nullptr;
    gl::GLuint program_ = 0;
    gl::StreamBuffer more_; // of the draws past the kept ones
    gl::GLuint indices_ = 0;
    std::array<Kept, kKept> kept_{};
    std::array<float, kBatch * 4 * kFloats> batch_{};
};

} // namespace reborn::render::touch
