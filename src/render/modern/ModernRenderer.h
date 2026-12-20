// The modern renderer (.claude/docs/render-modern.md once it draws the world; now app.md "A flight in the window"):
// a picture at the window's resolution and refresh rate from the latest frame snapshot and the time since its step.
// So far it draws only the clear colour of the day's sky: the sky's band above the horizon in the frame's palette.
// OpenGL ES 2.0's features only; it writes nothing the simulation reads.
#pragma once

#include "core/Types.h"
#include "data/Palette.h"
#include "data/PictureTables.h"
#include "render/gl/Gl.h"

#include <cstddef>
#include <cstdint>
#include <span>

namespace reborn::scene
{
struct FrameSnapshot;
}

namespace reborn::render::modern
{

class ModernRenderer
{
public:
    ModernRenderer() = default;
    ModernRenderer(const ModernRenderer&) = delete;
    ModernRenderer& operator=(const ModernRenderer&) = delete;

    // In the current context; false when what it needs cannot be made.
    bool create(const gl::Functions& functions);
    // Frees what it made; the context must still be current.
    void destroy();

    // The picture's tables (FSIM.LBB's): the sky's bands.
    void setTables(const data::PictureTables& tables);

    // The clear colour of a snapshot: the sky's band above the horizon through the frame's palette; black when the
    // view draws nothing (no subject) or without the tables.
    data::Rgb skyColour(const scene::FrameSnapshot& snapshot) const;

    // A refresh's picture of the latest snapshot, `sinceStepUs` after its step ran (for the smooth motion, later),
    // into the bound framebuffer's area of the size given.
    void draw(const scene::FrameSnapshot& snapshot, int64_t sinceStepUs, int32_t width, int32_t height) const;

    // The same picture drawn off the window at the size given and read back: width x height pixels of R, G, B, A,
    // the bottom row first. false when `rgba` is too small or the driver cannot draw off the window.
    bool capture(const scene::FrameSnapshot& snapshot, int64_t sinceStepUs, int32_t width, int32_t height,
                 std::span<uint8_t> rgba) const;

private:
    const gl::Functions* gl_ = nullptr;
    bool haveSky_ = false;
    data::PictureTables tables_{};
};

} // namespace reborn::render::modern
