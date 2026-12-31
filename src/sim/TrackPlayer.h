// A track played: its step records read at their clock, their keys through the key handler, the controls and the look
// angles they hold given to the pilot's controls every step, the flight ended at the track's end (.claude/docs/sim.md
// "A track played"). A network game's track also holds the packets that came (network.md "A recorded network game").
#pragma once

#include "data/TrackSteps.h"

#include <array>

namespace reborn::sim
{

class World;

class TrackPlayer
{
public:
    // As the mission is read (Track_beginPlay): the records from `clock` on, the first read at the clock of its step.
    // The steps' bytes must live while the track plays.
    void begin(const data::TrackSteps& steps, uint32_t clock);

    bool playing() const
    {
        return playing_;
    }

    // A network game's track of a player who joined, after the load: the packets that came before its flight ran (the
    // host's objects, its clock) read until it runs; the steps then count from the clock those set.
    void readJoining(World& world);

    // The step's records, when the clock has reached the next one's: each one's keys through the key handler, then the
    // controls and look angles it holds kept. False when the track ended in this step (World::flightEnd
    // kFlightTrackEnded): the step does not run.
    bool readRecords(World& world);

    // The six controls and the look angles as the records last gave them (0 before).
    const std::array<int16_t, 6>& controls() const
    {
        return controls_;
    }

    int16_t lookAzimuth() const
    {
        return lookAzimuth_;
    }

    int16_t lookElevation() const
    {
        return lookElevation_;
    }

    // The records read so far.
    uint32_t recordsRead() const
    {
        return recordsRead_;
    }

private:
    void end(World& world);

    data::TrackCursor cursor_;
    data::TrackRecord next_{};
    uint32_t startClock_ = 0;
    bool playing_ = false;
    uint32_t recordsRead_ = 0;
    std::array<int16_t, 6> controls_{};
    int16_t lookAzimuth_ = 0;
    int16_t lookElevation_ = 0;
};

} // namespace reborn::sim
