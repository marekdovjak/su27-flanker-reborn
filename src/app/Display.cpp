#include "app/Display.h"

#include <string>

namespace reborn::app
{

Display::~Display()
{
    close();
}

bool Display::open(const platform::WindowSettings& settings, bool withPresenter)
{
    if (!platform::startVideo())
    {
        platform::log((std::string("The video cannot be started: ") + platform::lastError()).c_str());
        return false;
    }
    video_ = true;
    if (!window.open(settings))
    {
        platform::log((std::string(settings.context == platform::GlContext::Es2 ? "No window with OpenGL ES 2.0: "
                                                                                : "No window with OpenGL 3.3: ") +
                       platform::lastError())
                          .c_str());
        close();
        return false;
    }
    if (!loadGl())
    {
        close();
        return false;
    }
    platform::log((std::string("OpenGL ") + render::gl::contextString(gl, render::gl::kVersion) + " (" +
                   render::gl::contextString(gl, render::gl::kRenderer) + ", " +
                   render::gl::contextString(gl, render::gl::kVendor) + ")")
                      .c_str());
    const render::gl::Features& features = gl.features;
    platform::log(
        (std::string("OpenGL's optional features:") +
         (features.multisample ? " multisampling x" + std::to_string(features.maxSamples) : "") +
         (features.anisotropy ? " anisotropy x" + std::to_string(static_cast<int>(features.maxAnisotropy)) : "") +
         (features.timerQueries ? " timer-queries" : "") + (features.uint32Indices ? " 32-bit-indices" : "") +
         (features.npotTextures ? " any-size-textures" : "") +
         (features.packedDepthStencil ? " packed-depth-stencil" : ""))
            .c_str());
    const std::string without = std::string(features.multisample ? "" : " multisampling") +
                                (features.anisotropy ? "" : " anisotropy") +
                                (features.timerQueries ? "" : " timer-queries") +
                                (features.uint32Indices ? "" : " 32-bit-indices") +
                                (features.npotTextures ? "" : " any-size-textures") +
                                (features.packedDepthStencil ? "" : " packed-depth-stencil");
    if (!without.empty())
    {
        platform::log(("OpenGL's optional features this driver lacks:" + without).c_str());
    }
    if (withPresenter && !makePresenter())
    {
        close();
        return false;
    }
    return true;
}

bool Display::loadGl()
{
    const char* missing = "";
    if (!render::gl::load(gl, &missing))
    {
        platform::log((std::string("The OpenGL driver lacks ") + missing).c_str());
        return false;
    }
    return true;
}

bool Display::renew(bool withPresenter)
{
    dropRenderers();
    return loadGl() && (!withPresenter || makePresenter());
}

bool Display::takeOver(const platform::WindowSettings& settings, bool withPresenter)
{
    window.setTitle(settings.title);
    window.setFunctionKeys(settings.functionKeys);
    window.setSwapInterval(settings.swapInterval);
    return !withPresenter || makePresenter();
}

bool Display::makePresenter()
{
    if (presenterMade_)
    {
        return true;
    }
    char log[1024];
    if (!presenter.create(gl, log, sizeof log))
    {
        platform::log((std::string("The frame presenter's shaders: ") + log).c_str());
        return false;
    }
    presenterMade_ = true;
    return true;
}

bool Display::makeSmooth()
{
    if (smoothMade_)
    {
        return true;
    }
    char log[1024];
    if (!smooth.create(gl, log, sizeof log))
    {
        platform::log((std::string("Classic smooth's renderer cannot be made: ") + log).c_str());
        return false;
    }
    smoothMade_ = true;
    return true;
}

void Display::dropRenderers()
{
    if (smoothMade_)
    {
        smooth.destroy();
        smoothMade_ = false;
    }
    if (presenterMade_)
    {
        presenter.destroy();
        presenterMade_ = false;
    }
}

void Display::close()
{
    dropRenderers();
    window.close();
    if (video_)
    {
        platform::stopVideo();
        video_ = false;
    }
}

void Display::present()
{
    int32_t width = 0;
    int32_t height = 0;
    window.pixelSize(width, height);
    presenter.draw(width, height);
    window.swap();
}

} // namespace reborn::app
