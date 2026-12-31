#include "audio/FlightSound.h"

#include "sim/PlayerAircraft.h"
#include "sim/World.h"

namespace reborn::audio
{

FlightState readFlight(const sim::World& world)
{
    FlightState state;

    state.rpm = world.player.engines.rpm;
    state.warnings = world.player.warnings.bits;
    state.playerPlaced = world.playerPlaced;
    state.running = world.frameClock.speed != 0;
    state.playerOut = (world.player.cockpit & sim::kCockpitEjected) != 0 || world.player.health < 1;

    return state;
}

bool RequestReader::next(const sim::SoundRequests& requests, sim::SoundRequest& request)
{
    const uint32_t written = requests.written();

    if (written - next_ > sim::SoundRequests::kSlots)
    {
        lost_ += written - next_ - static_cast<uint32_t>(sim::SoundRequests::kSlots);
        next_ = written - static_cast<uint32_t>(sim::SoundRequests::kSlots);
    }

    if (next_ == written)
    {
        return false;
    }

    request = requests.at(next_++);

    return true;
}

bool FlightSound::start(const SoundSettings& settings, const SoundBank& bank, const data::SoundTables& tables,
                        SoundOutput& output, const sim::World& world)
{
    style_ = SoundStyle::Off;
    reader_.start(world.sounds);

    switch (settings.style)
    {
    case SoundStyle::Off:
        return true;

    case SoundStyle::Original:
        if (!original_.start(bank, tables, output))
        {
            return false;
        }

        original_.startFlight();
        break;

    case SoundStyle::Modern:
        if (!modern_.start(bank, tables, output, settings.modern))
        {
            return false;
        }

        modern_.startFlight();
        break;
    }

    style_ = settings.style;

    return true;
}

void FlightSound::frame(const sim::World& world)
{
    if (style_ == SoundStyle::Off)
    {
        return;
    }

    sim::SoundRequest request;

    while (reader_.next(world.sounds, request))
    {
        if (style_ == SoundStyle::Original)
        {
            original_.request(request);
        }
        else
        {
            modern_.request(request);
        }
    }

    const FlightState state = readFlight(world);

    if (style_ == SoundStyle::Original)
    {
        original_.frame(state);
    }
    else
    {
        modern_.frame(state);
    }
}

void FlightSound::refresh()
{
    if (style_ == SoundStyle::Modern)
    {
        modern_.refresh();
    }
}

void FlightSound::pause()
{
    if (style_ == SoundStyle::Original)
    {
        original_.pause();
    }
    else if (style_ == SoundStyle::Modern)
    {
        modern_.pause();
    }
}

void FlightSound::resume()
{
    if (style_ == SoundStyle::Original)
    {
        original_.resume();
    }
    else if (style_ == SoundStyle::Modern)
    {
        modern_.resume();
    }
}

const SoundSwitches& FlightSound::switches() const
{
    return style_ == SoundStyle::Original ? original_.switches() : modern_.switches();
}

} // namespace reborn::audio
