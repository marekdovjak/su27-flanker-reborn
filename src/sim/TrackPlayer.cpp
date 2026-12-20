#include "sim/TrackPlayer.h"

#include "core/X86.h"
#include "sim/Keys.h"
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
        // A network packet: with the network game (not built; no track of the game has one).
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
