#include "app/HostNotice.h"

#include "app/FlightTouch.h"
#include "scene/Notice.h"

#include <array>
#include <span>
#include <string>

namespace reborn::app
{

namespace
{
constexpr size_t kMostShapes = 200; // the words' strokes and their ground
}

void HostNotice::start(const net::Session& session, bool hidden)
{
    session_ = &session;
    hidden_ = hidden;
    shapes_.resize(kMostShapes);
}

bool HostNotice::makePainter(const render::gl::Functions& gl)
{
    std::array<char, 1024> log{};
    if (!painter_.create(gl, log.data(), log.size()))
    {
        platform::log((std::string("The network game's notices cannot be drawn: ") + log.data()).c_str());
        return false;
    }
    return true;
}

void HostNotice::destroyPainter()
{
    painter_.destroy();
}

void HostNotice::refresh(const platform::Window& window, const sim::World& world, uint32_t nowMs)
{
    if (!on())
    {
        return;
    }
    area_ = touchArea(window, hidden_);
    if (news_.look(*session_, world, nowMs))
    {
        platform::log(("The network game: " + std::string(news_.words())).c_str());
    }
}

void HostNotice::draw(int32_t width, int32_t height, const scene::TouchLayout* controls)
{
    if (on() && painter_.made() && !news_.words().empty())
    {
        const size_t count = scene::noticeShapes(news_.words(), news_.isNews(), area_, controls, shapes_);
        painter_.draw(std::span<const scene::TouchShape>(shapes_).first(count), width, height);
    }
}

} // namespace reborn::app
