// The pace of the window's pictures by the limit of pictures a second (the setting frame-limit, .claude/docs/app.md
// "The pictures' pace"): when the next picture starts, on an even grid, and how many of the display's refreshes a
// picture stays. Only when they are drawn; the simulation follows the clock. Without the platform: tested alone.
#pragma once

#include <cstdint>

namespace reborn::app
{

class PicturePace
{
public:
    // The limit in pictures a second (0: none) and the display's rate in thousandths of a Hz while the swap waits for
    // the display (0: it does not, or the rate is not known). Asked at every picture: a window moves between displays.
    void set(uint32_t limit, uint32_t displayMilliHz);

    // The time between two pictures' starts; 0: nothing to wait for (no limit, or one the display keeps by itself).
    uint64_t periodNs() const
    {
        return periodNs_;
    }

    // The refreshes of the display a picture is to stay, 1 without a limit: one that stays longer came late.
    uint32_t refreshesEach() const
    {
        return refreshesEach_;
    }

    // The moment the next picture starts, asked at `nowNs`: `nowNs` itself when nothing is to be waited for. The grid
    // goes on evenly after a picture late by less than a period, and from the picture after a longer stop.
    uint64_t next(uint64_t nowNs);

private:
    uint32_t limit_ = 0;
    uint32_t displayMilliHz_ = 0;
    uint64_t periodNs_ = 0;
    uint32_t refreshesEach_ = 1;
    uint64_t dueNs_ = 0; // the next picture's start; 0: none yet
};

} // namespace reborn::app
