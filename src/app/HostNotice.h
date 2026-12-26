// The host's notice in a network game's flight (.claude/docs/network.md "Who is there"): a player waited for, one who
// joined, one who left. Drawn over the finished picture of any renderer, as the touch controls are.
#pragma once

#include "net/PlayersNews.h"
#include "net/Session.h"
#include "platform/Platform.h"
#include "render/touch/TouchPainter.h"
#include "scene/TouchControls.h"
#include "sim/World.h"

#include <cstdint>
#include <vector>

namespace reborn::app
{

class HostNotice
{
public:
    // This flight is hosted; the session must live as long as the flight. `hidden`: the window lies on no display.
    void start(const net::Session& session, bool hidden);
    bool on() const
    {
        return session_ != nullptr;
    }

    bool makePainter(const render::gl::Functions& gl);
    void destroyPainter();

    // At every refresh: what is there to be told; one who joined or left is logged too.
    void refresh(const platform::Window& window, const sim::World& world, uint32_t nowMs);
    // `controls`: the touch controls' layout, null without them.
    void draw(int32_t width, int32_t height, const scene::TouchLayout* controls);

private:
    const net::Session* session_ = nullptr;
    bool hidden_ = false;
    net::PlayersNews news_;
    scene::TouchArea area_;
    render::touch::TouchPainter painter_;
    std::vector<scene::TouchShape> shapes_;
};

} // namespace reborn::app
