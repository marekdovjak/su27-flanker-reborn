// A page of the menu or the editor drawn (.claude/docs/ui.md "What is drawn"): the shapes of ui's Canvas, boxes
// antialiased by their distance to the edge and letters from one texture of one channel, in their order, into the
// framebuffer bound.
#pragma once

#include "render/gl/Gl.h"
#include "ui/Canvas.h"
#include "ui/GlyphAtlas.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace reborn::render::ui
{

class UiPainter
{
public:
    static constexpr int32_t kAtlasSide = 1024;

    // The program, the buffers and the letters' texture; false when a shader does not compile, the driver's log in
    // `log`. The functions must live while the painter does.
    bool create(const gl::Functions& functions, char* log, size_t logSize);
    void destroy();

    bool made() const
    {
        return gl_ != nullptr;
    }

    // The shapes over what the framebuffer bound holds, its area of the size given with its first row at the top. The
    // state it changes is left as the renderers leave it: no blending, no attribute array on, no texture bound.
    void draw(std::span<const reborn::ui::Shape> shapes, int32_t width, int32_t height);

private:
    static constexpr size_t kFloats = 18; // a vertex's
    static constexpr size_t kBatch = 512; // the shapes of a draw

    // A shape's four corners into the batch; false when nothing of it is seen.
    bool put(const reborn::ui::Shape& shape, float* out);
    void putLine(const reborn::ui::Shape& shape, float* out) const;
    void putTriangle(const reborn::ui::Shape& shape, float* out) const;
    void flush(size_t count);
    void upload();

    const gl::Functions* gl_ = nullptr;
    gl::GLuint program_ = 0;
    gl::GLuint vertices_ = 0;
    gl::GLuint indices_ = 0;
    gl::GLuint texture_ = 0;
    float perX_ = 0.0f;
    float perY_ = 0.0f;
    bool full_ = false; // the letters' picture had no room for one
    std::array<uint8_t, static_cast<size_t>(kAtlasSide) * static_cast<size_t>(kAtlasSide)> pixels_{};
    reborn::ui::GlyphAtlas atlas_{pixels_, kAtlasSide};
    std::array<float, kBatch * 4 * kFloats> batch_{};
};

} // namespace reborn::render::ui
