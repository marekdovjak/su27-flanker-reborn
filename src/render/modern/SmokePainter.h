// The soft smoke of the modern picture drawn with OpenGL (.claude/docs/render-modern.md "The soft smoke"): the pieces
// SoftSmoke made, the farthest first, over what a depth pass has drawn: tested against the depth, not written. A
// piece is a round body whose rim the billows' tile eats into, lit from the sun's side; what glows adds its light.
#pragma once

#include "render/gl/Gl.h"
#include "render/modern/SmokeLook.h"

#include <array>
#include <cstddef>

namespace reborn::render::modern
{

class SmokePainter
{
public:
    // The program and the tile of a look, in the current context (Off: none). False (`log` filled) when they cannot
    // be made: nothing is kept then.
    bool create(const gl::Functions& functions, Smoke look, char* log, size_t logSize);
    void destroy();

    bool made() const
    {
        return program_ != 0;
    }

    // Blending on, the depth test on; the blending is left as this sets it.
    void draw(const SoftSmoke& smoke, const SmokeLight& light, const std::array<float, 16>& projection);

private:
    static constexpr size_t kBatch = 512; // pieces a draw

    const gl::Functions* gl_ = nullptr;
    gl::GLuint program_ = 0;
    gl::GLint projection_ = -1, sun_ = -1, light_ = -1;
    gl::GLuint tile_ = 0;
    gl::GLuint indices_ = 0; // two triangles a piece, for a batch
    gl::StreamBuffer stream_;
    std::array<SmokeVertex, 4 * kBatch> batch_;
};

} // namespace reborn::render::modern
