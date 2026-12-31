// The clock of a flight's window (.claude/docs/app.md "A flight in the window"): the wall clock, or with
// --display-clock a refresh of that rate for each picture shown. It stands while a page over the picture has the flight
// wait, so the flight goes on from the moment it was left at; the picture's own time goes on. Without the platform:
// tested alone.
#pragma once

#include "core/Random.h"

#include <cstdint>

namespace reborn::app
{

class LoopClock
{
public:
    // `wall`: the wall clock in us; `displayHz`: --display-clock's, 0 without; `chance`: --irregular-refreshes' seed
    // (each refresh of the display clock then a quarter to three of its refreshes long), less than 0 without.
    LoopClock(uint64_t (*wall)(), uint32_t displayHz, int64_t chance)
        : wall_(wall), displayHz_(displayHz), irregular_(chance >= 0),
          chance_(static_cast<uint32_t>(chance >= 0 ? chance : 0)), startUs_(displayHz != 0 ? kDisplayStartUs : wall())
    {
    }

    uint64_t startUs() const
    {
        return startUs_;
    }

    uint64_t us() const
    {
        return displayHz_ != 0 ? startUs_ + displayUs_ : stands_ ? standsAtUs_ : wall_() - stoodUs_;
    }

    // The same without the time it stood.
    uint64_t pictureUs() const
    {
        return displayHz_ != 0 ? us() + stoodUs_ : wall_();
    }

    void stand()
    {
        standsAtUs_ = us();
        stands_ = true;
    }

    void goOn()
    {
        if (stands_ && displayHz_ == 0)
        {
            stoodUs_ = wall_() - standsAtUs_;
        }

        stands_ = false;
    }

    bool stands() const
    {
        return stands_;
    }

    // A picture was shown.
    void refreshed()
    {
        if (displayHz_ == 0)
        {
            return;
        }

        if (stands_)
        {
            stoodUs_ += 1000000u / displayHz_;
            return;
        }

        ++refreshes_;
        displayUs_ = irregular_
                         ? displayUs_ + static_cast<uint64_t>(chance_.draw(12) + 1) * 1000000u / (4u * displayHz_)
                         : refreshes_ * 1000000u / displayHz_;
    }

private:
    // Always the same, so that the frames fall on the same refreshes.
    static constexpr uint64_t kDisplayStartUs = 1000000;

    uint64_t (*wall_)();
    uint32_t displayHz_;
    bool irregular_;
    core::random::SimRandom chance_;
    uint64_t startUs_;
    uint64_t displayUs_ = 0; // the display clock's time since the start
    uint64_t refreshes_ = 0;
    bool stands_ = false;
    uint64_t standsAtUs_ = 0;
    uint64_t stoodUs_ = 0;
};

} // namespace reborn::app
