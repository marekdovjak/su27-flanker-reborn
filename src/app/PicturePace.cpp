#include "app/PicturePace.h"

namespace reborn::app
{

namespace
{
constexpr uint64_t kSecondNs = 1000000000ull;
// A limit so near a whole share of the display's rate (in thousandths) is that share: 60 of a display of 59.94 Hz.
constexpr uint64_t kShareNear = 10;
} // namespace

void PicturePace::set(uint32_t limit, uint32_t displayMilliHz)
{
    if (limit == limit_ && displayMilliHz == displayMilliHz_)
    {
        return;
    }

    limit_ = limit;
    displayMilliHz_ = displayMilliHz;
    periodNs_ = 0;
    refreshesEach_ = 1;
    dueNs_ = 0;

    if (limit == 0)
    {
        return;
    }

    periodNs_ = kSecondNs / limit;

    if (displayMilliHz == 0)
    {
        return;
    }

    const uint64_t limitMilliHz = uint64_t{limit} * 1000;
    const uint64_t share = (displayMilliHz + limitMilliHz / 2) / limitMilliHz; // the nearest whole one

    if (share <= 1 && limitMilliHz * (1000 + kShareNear) >= uint64_t{displayMilliHz} * 1000)
    {
        periodNs_ = 0; // the swap keeps to the display's rate already
        return;
    }

    if (share > 1)
    {
        const uint64_t each = displayMilliHz / share;
        const uint64_t apart = each > limitMilliHz ? each - limitMilliHz : limitMilliHz - each;

        if (apart * 1000 <= limitMilliHz * kShareNear)
        {
            periodNs_ = share * kSecondNs * 1000 / displayMilliHz;
            refreshesEach_ = static_cast<uint32_t>(share);

            return;
        }
    }

    refreshesEach_ = static_cast<uint32_t>((displayMilliHz + limitMilliHz - 1) / limitMilliHz);
}

uint64_t PicturePace::next(uint64_t nowNs)
{
    if (periodNs_ == 0)
    {
        return nowNs;
    }

    if (dueNs_ == 0 || nowNs >= dueNs_ + periodNs_)
    {
        dueNs_ = nowNs; // the first, or after a stop: no pictures made up for
    }

    const uint64_t start = nowNs > dueNs_ ? nowNs : dueNs_;

    dueNs_ += periodNs_;

    return start;
}

} // namespace reborn::app
