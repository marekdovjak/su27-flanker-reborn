// A line of words over a flight's picture: in a network game who is there, told to the host (.claude/docs/network.md
// "Who is there"); in a mission when the player's flight comes, while it is not there yet (.claude/docs/app.md "A
// flight that comes later"). Drawn over the finished picture of any renderer, as the touch controls are.
#pragma once

#include "net/PlayersNews.h"
#include "net/Session.h"
#include "platform/Platform.h"
#include "render/touch/TouchPainter.h"
#include "scene/FrameSnapshot.h"
#include "scene/LateFlight.h"
#include "scene/TouchControls.h"
#include "sim/Ground.h"
#include "sim/World.h"

#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

namespace reborn::app
{

class FlightNotice
{
public:
    // This flight is hosted; the session must live as long as the flight. `hidden`: the window lies on no display.
    void startHost(const net::Session& session, bool hidden);
    // A mission flown here was just loaded: told only when the player's flight is still to come.
    void startMission(const sim::World& world, bool hidden);

    bool on() const
    {
        return session_ != nullptr || late_.on();
    }

    bool makePainter(const render::gl::Functions& gl);
    void destroyPainter();

    // At every refresh: what is there to be told; one who joined or left is logged too. `touch`: the controls for
    // fingers are there, the keys are not named.
    void refresh(const platform::Window& window, const sim::World& world, uint32_t nowMs, bool touch);

    // While the player's flight is still to come: true once another aircraft is there to be looked at, for F2 to be
    // given in the player's place; and after a frame what the modern picture shows, `latest` or the place where the
    // flight begins in place of a picture of nothing. `map`: the picture's own (null before its first picture).
    bool takesOutsideView(const sim::World& world, const scene::FrameSnapshot& latest)
    {
        return late_.takesOutsideView(world, latest);
    }

    const scene::FrameSnapshot& shown(const sim::World& world, const scene::FrameSnapshot& latest, sim::MapFiles* map);

    // `controls`: the touch controls' layout, null without them.
    void draw(int32_t width, int32_t height, const scene::TouchLayout* controls);

private:
    const net::Session* session_ = nullptr;
    bool hidden_ = false;
    net::PlayersNews news_;
    scene::LateFlight late_;
    std::string_view lateWords_;                    // in late_
    std::unique_ptr<scene::FrameSnapshot> standIn_; // (large: made when needed)
    scene::TouchArea area_;
    render::touch::TouchPainter painter_;
    std::vector<scene::TouchShape> shapes_;
};

} // namespace reborn::app
