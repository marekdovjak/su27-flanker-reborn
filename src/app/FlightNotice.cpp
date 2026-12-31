#include "app/FlightNotice.h"

#include "app/FlightTouch.h"
#include "scene/Notice.h"

#include <array>
#include <span>
#include <string>

namespace reborn::app
{

namespace
{
constexpr size_t kMostShapes = 400; // the words' strokes and their ground
}

void FlightNotice::startHost(const net::Session& session, bool hidden)
{
    session_ = &session;
    hidden_ = hidden;
    shapes_.resize(kMostShapes);
}

void FlightNotice::startMission(const sim::World& world, bool hidden)
{
    if (late_.start(world))
    {
        hidden_ = hidden;
        shapes_.resize(kMostShapes);
        platform::log(std::string(late_.look(world, false)).c_str());
    }
}

bool FlightNotice::makePainter(const render::gl::Functions& gl)
{
    std::array<char, 1024> log{};

    if (!painter_.create(gl, log.data(), log.size()))
    {
        platform::log((std::string("The flight's notices cannot be drawn: ") + log.data()).c_str());
        return false;
    }

    return true;
}

void FlightNotice::destroyPainter()
{
    painter_.destroy();
}

void FlightNotice::refresh(const platform::Window& window, const sim::World& world, uint32_t nowMs, bool touch)
{
    if (!on())
    {
        return;
    }

    area_ = touchArea(window, hidden_);
    lateWords_ = late_.look(world, !touch);

    if (session_ != nullptr && news_.look(*session_, world, nowMs))
    {
        platform::log(("The network game: " + std::string(news_.words())).c_str());
    }
}

const scene::FrameSnapshot& FlightNotice::shown(const sim::World& world, const scene::FrameSnapshot& latest,
                                                sim::MapFiles* map)
{
    if (!late_.standsIn(latest))
    {
        standIn_.reset();
        return latest;
    }

    if (!late_.placed())
    {
        if (map == nullptr)
        {
            return latest;
        }

        const auto ground = std::make_unique<sim::Ground>(*map);

        if (!late_.findPlace(world, *ground))
        {
            return latest;
        }
    }

    if (standIn_ == nullptr)
    {
        standIn_ = std::make_unique<scene::FrameSnapshot>();
    }

    *standIn_ = latest;
    late_.showPlace(*standIn_);

    return *standIn_;
}

void FlightNotice::draw(int32_t width, int32_t height, const scene::TouchLayout* controls)
{
    const std::string_view words = session_ != nullptr ? news_.words() : lateWords_;

    if (painter_.made() && !words.empty())
    {
        const size_t count = scene::noticeShapes(words, news_.isNews(), area_, controls, shapes_);

        painter_.draw(std::span<const scene::TouchShape>(shapes_).first(count), width, height);
    }
}

} // namespace reborn::app
