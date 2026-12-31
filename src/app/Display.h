// The program's window: the video started, the window with its OpenGL context, GL's functions loaded and the classic
// frame presenter made (.claude/docs/app.md "The main loop").
#pragma once

#include "platform/Platform.h"
#include "render/classic/FramePresenter.h"
#include "render/classic/SmoothRenderer.h"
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
    // The window open already taken over, by a flight from the menu or by the menu after it: its title, swap interval
    // and function keys as in `settings`, its size and fullscreen as the player has them. With `withPresenter` the
    // frame presenter made. False logged.
    bool takeOver(const platform::WindowSettings& settings, bool withPresenter);
    // Classic smooth's renderer (its target of the original's window) made, once; false logged when it cannot be.
    bool makeSmooth();

    bool smoothMade() const
    {
        return smoothMade_;
    }

    // The context is a new, empty one: GL's functions loaded again and the renderers there were made again (the
    // presenter when `withPresenter`). What others made in GL is given back before. False logged.
    bool renew(bool withPresenter);
    // The renderers given back, the window kept (its context current).
    void dropRenderers();
    // The renderers, the window, the video.
    void close();

    // The 8-bit picture shown through its palette, scaled into the window's area with its shape kept, then the swap.
    void present();

    platform::Window window;
    render::gl::Functions gl;
    render::classic::FramePresenter presenter;
    render::classic::SmoothRenderer smooth;

private:
    bool loadGl();
    bool makePresenter();

    bool video_ = false;
    bool presenterMade_ = false;
    bool smoothMade_ = false;
};

} // namespace reborn::app
