// The program's pages filmed (.claude/docs/menu.md "A script filmed"): a script's menu drawn picture by picture into
// the file of a flight's video (FlightVideo.h), by a clock that stands between two pictures, however long each takes.
#pragma once

#include "platform/Platform.h"
#include "render/gl/Gl.h"

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace reborn::app
{

// A page at a size of its own, off the window: `draw` draws into the framebuffer bound; the picture R, G, B, A, the
// bottom row first, its edges by so many samples (fewer where the driver has not so many; 0: none). False: the
// driver cannot.
bool pictureOffWindow(const render::gl::Functions& gl, int32_t width, int32_t height,
                      const std::function<void(int32_t depthBits, int32_t stencilBits)>& draw,
                      std::vector<uint8_t>& rgba, int32_t samples);

class Film
{
public:
    // "<width> <height> <scale> <hz>/<every> <file>": the clock is held from here on. False with the reason.
    bool open(const std::string& words, std::string& why);

    bool isOpen() const
    {
        return open_;
    }

    int32_t width() const
    {
        return width_;
    }

    int32_t height() const
    {
        return height_;
    }

    float scale() const
    {
        return scale_;
    }

    const std::string& path() const
    {
        return path_;
    }

    uint64_t us() const
    {
        return us_;
    }

    // Whether this tick of the clock has its picture written.
    bool wanted() const
    {
        return ticks_ % every_ == 0;
    }

    bool picture(const std::vector<uint8_t>& rgba);
    void tick();
    // The file's end, the clock the system's again.
    bool close();

private:
    platform::OutputFile file_;
    std::string path_;
    std::vector<uint8_t> rows_;
    int32_t width_ = 0;
    int32_t height_ = 0;
    float scale_ = 1.0f;
    uint32_t hz_ = 60;
    uint32_t every_ = 1;
    uint64_t startUs_ = 0;
    uint64_t us_ = 0;
    uint64_t ticks_ = 0;
    uint64_t pictures_ = 0;
    bool open_ = false;
};

} // namespace reborn::app
