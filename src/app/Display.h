// The program's window: the video started, the window with its OpenGL context, GL's functions loaded and the classic
// frame presenter made (.claude/docs/app.md "The main loop").
#pragma once

#include "platform/Platform.h"
#include "render/classic/FramePresenter.h"
#include "render/gl/Gl.h"

namespace reborn::app
{

class Display
{
public:
    Display() = default;
    ~Display();
    Display(const Display&) = delete;
    Display& operator=(const Display&) = delete;

    // The window (hidden: drawing only off it), GL's functions and, with `withPresenter`, the frame presenter; false
    // when any cannot be had (logged; what was made is closed).
    bool open(const platform::WindowSettings& settings, bool withPresenter);
    // The presenter, the window, the video.
    void close();

    // The 8-bit picture shown through its palette, scaled into the window's area with its shape kept, then the swap.
    void present();

    platform::Window window;
    render::gl::Functions gl;
    render::classic::FramePresenter presenter;

private:
    bool video_ = false;
    bool presenterMade_ = false;
};

} // namespace reborn::app
