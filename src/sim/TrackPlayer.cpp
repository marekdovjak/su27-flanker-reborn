#include "sim/TrackPlayer.h"

#include "core/X86.h"
#include "sim/Keys.h"
#include "sim/NetworkGame.h"
#include "sim/World.h"

namespace reborn::sim
{

void TrackPlayer::begin(const data::TrackSteps& steps, uint32_t clock)
{
    *this = TrackPlayer();
    cursor_ = steps.records();
    startClock_ = clock;

    // A track opened has at least one record (TrackSteps::open refuses one without).
    playing_ = cursor_.next(next_);
}

void TrackPlayer::end(World& world)
{
    playing_ = false;
    world.flightEnd = kFlightTrackEnded;
}

void TrackPlayer::readJoining(World& world)
{
    while (playing_ && world.network != nullptr && !world.network->running())
    {
        ++recordsRead_;

        if (next_.hasPacket)
        {
            world.network->packetPlayed(next_.packetSender, next_.packetTime, next_.packet);
        }

        const uint32_t read = next_.step;

        if (next_.cutShort || !cursor_.next(next_))
        {
            end(world);
            return;
        }

        startClock_ = core::x86::sub(world.clock, read);
    }
}

bool TrackPlayer::readRecords(World& world)
{
    if (!playing_ || core::x86::add(startClock_, next_.step) != world.clock)
    {
        return true;
    }

    do
    {
        const data::TrackRecord& record = next_;

        ++recordsRead_;

        // The keys as the window's view keys leave them: one of those pressed while the track plays drops the track's.
        for (size_t i = 0; i < size_t{record.keyCount}; ++i)
        {
            if (record.keys[i] != 0 && !(world.trackViewKeysDropped && isTrackViewKey(record.keys[i])))
            {
                handleKey(world, record.keys[i]);
            }
        }

        if (record.ends)
        {
            end(world);
            return false;
        }

        for (size_t i = 0; i < controls_.size(); ++i)
        {
            if (record.hasControl(static_cast<data::TrackControl>(i)))
            {
                controls_[i] = record.controls[i];
            }
        }

        if ((record.controlsMask & data::kTrackLookAzimuth) != 0)
        {
            lookAzimuth_ = record.lookAzimuth;
        }

        if ((record.controlsMask & data::kTrackLookElevation) != 0)
        {
            lookElevation_ = record.lookElevation;
        }

        if (record.hasPacket && world.network != nullptr)
        {
            world.network->packetPlayed(record.packetSender, record.packetTime, record.packet);
        }

        // The last record, or one the file ends inside of: the original's read of the next step bytes fails.
        if (record.cutShort || !cursor_.next(next_))
        {
            end(world);
            return false;
        }
    } while (core::x86::add(startClock_, next_.step) == world.clock);

    return true;
}

} // namespace reborn::sim
