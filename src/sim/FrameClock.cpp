#include "sim/FrameClock.h"

#include "core/X86.h"

namespace reborn::sim
{

using namespace core;

namespace
{
constexpr int64_t kMsPerSecond = 1000;
constexpr int64_t kMsPerEighth = 125; // the slip of `set`: whole 1/8 s
constexpr int32_t kFastTimeSlack = 100;

// A 32-bit count of sub-steps divided into whole steps, rounded down as the original's arithmetic shift does.
int32_t floorDivide(int32_t value, int32_t divisor)
{
    const int32_t quotient = value / divisor;

    return (value % divisor != 0 && value < 0) ? quotient - 1 : quotient;
}
} // namespace

void FrameClock::setTables(const std::array<data::FrameLevel, data::kFrameLevels>& levels, uint32_t fastTimeStep)
{
    levels_ = levels;
    fastTimeStepMs = fastTimeStep;
}

int32_t FrameClock::period() const
{
    return levels_[static_cast<size_t>(level)].period;
}

uint32_t FrameClock::set(uint32_t stepCount)
{
    timeMs = static_cast<int64_t>(static_cast<uint64_t>(stepCount) * kMsPerSecond / rates.stepsPerSecond);

    // Through whole 1/8 s (the original's slip): the sub-steps of those, then the steps.
    const int32_t eighths = static_cast<int32_t>(static_cast<uint32_t>(timeMs / kMsPerEighth));
    const int32_t subSteps = x86::mul(eighths, static_cast<int32_t>(rates.subStepsPerSecond() / 8));
    const int32_t whole = floorDivide(subSteps, rates.flightModelSubSteps);

    steps = static_cast<uint32_t>(whole);
    part = subSteps - whole * rates.flightModelSubSteps;
    lateness = 0;
    alignMs = 0;
    dueFromNow = true;

    return steps;
}

void FrameClock::setMs(int64_t ms)
{
    timeMs = ms;
    advance(0);
    lateness = 0;
    alignMs = 0;
    dueFromNow = true;
}

void FrameClock::advance(int64_t advanceMs)
{
    timeMs += advanceMs;

    const int32_t subSteps = static_cast<int32_t>(
        static_cast<uint32_t>(static_cast<uint64_t>(timeMs * rates.subStepsPerSecond() / kMsPerSecond)));
    const int32_t whole = floorDivide(subSteps, rates.flightModelSubSteps);

    steps = static_cast<uint32_t>(whole);
    part = subSteps - whole * rates.flightModelSubSteps;

    if (predict)
    {
        const int64_t ahead = timeMs - stepStartMs(steps);

        predictAheadMs = static_cast<int32_t>(ahead < kMaxPredictAhead ? ahead : kMaxPredictAhead);
        part = 0;
    }
    else
    {
        predictAheadMs = 0;
    }
}

int64_t FrameClock::stepStartMs(uint32_t step) const
{
    return static_cast<int64_t>(static_cast<uint64_t>(step) * kMsPerSecond / rates.stepsPerSecond);
}

int64_t FrameClock::firstMsOfStep(uint32_t step) const
{
    const uint64_t perSecond = rates.stepsPerSecond;

    return static_cast<int64_t>((static_cast<uint64_t>(step) * kMsPerSecond + perSecond - 1) / perSecond);
}

int64_t FrameClock::pace(uint32_t nowMs)
{
    int64_t advanceMs = 0;

    if (dueFromNow)
    {
        nextDueMs = x86::add(nowMs, static_cast<uint32_t>(period()));
        dueFromNow = false;
    }

    if (fastTime)
    {
        nextDueMs = nowMs;

        const int32_t slack = 1000 - lateness;

        if (slack > kFastTimeSlack)
        {
            fastTimeStepMs = x86::add(fastTimeStepMs, 1000u);
        }
        else if (slack < -kFastTimeSlack)
        {
            fastTimeStepMs = x86::sub(fastTimeStepMs, 1000u);
        }

        advanceMs = static_cast<int64_t>(fastTimeStepMs); // zero-extended
    }
    else
    {
        if (nextDueMs != 0)
        {
            nextDueMs = x86::add(nextDueMs, static_cast<uint32_t>(period() + lateness));
        }
        else
        {
            nextDueMs = x86::add(nowMs, static_cast<uint32_t>(period()));
        }

        if (speed == 0)
        {
            lateness = 0;
        }

        if (lateness >= kMaxLateness)
        {
            lateness = kMaxLateness;
        }

        advanceMs = static_cast<int64_t>(x86::add(x86::mul(period(), static_cast<int32_t>(speed)), lateness));
    }

    lateness = 0;
    advanceMs += alignMs;
    alignMs = 0;

    return advanceMs;
}

int32_t FrameClock::advanceLatenessMs() const
{
    if (fastTime || speed == 0 || lateness <= 0)
    {
        return 0;
    }

    return (lateness >= kMaxLateness ? kMaxLateness : lateness) / static_cast<int32_t>(speed);
}

void FrameClock::alignNextToStep()
{
    alignMs = 0;

    if (speed != 1 || fastTime || paused || dueFromNow || nextDueMs == 0)
    {
        return;
    }

    const int64_t periodMs = period();
    const int64_t at = timeMs + periodMs + lateness; // the next picture's time by the period
    const uint64_t perSecond = rates.stepsPerSecond;
    const uint32_t step = static_cast<uint32_t>(static_cast<uint64_t>(at) * perSecond / kMsPerSecond);
    int64_t best = -1;
    const uint32_t candidates[2] = {step, step + 1};

    for (const uint32_t candidate : candidates)
    {
        const int64_t first = firstMsOfStep(candidate);
        const int64_t distance = first > at ? first - at : at - first;

        if (first > timeMs && 2 * distance <= periodMs && (best < 0 || distance < (best > at ? best - at : at - best)))
        {
            best = first;
        }
    }

    if (best >= 0)
    {
        alignMs = static_cast<int32_t>(best - at);
        nextDueMs = x86::add(nextDueMs, static_cast<uint32_t>(alignMs));
    }
}

uint32_t FrameClock::present(uint32_t nowMs)
{
    const int32_t wait = static_cast<int32_t>(x86::sub(nextDueMs, nowMs));

    if (wait <= 0)
    {
        if (nextDueMs != 0)
        {
            setLevel(level + 1);
            lateness = -wait;
            quietPictures = 0;
        }

        return 0;
    }

    const data::FrameLevel& current = levels_[static_cast<size_t>(level)];

    quietPictures = current.spare < wait ? quietPictures + 1 : 0;

    if (current.times < quietPictures)
    {
        quietPictures = 0;
        setLevel(level - 1);
    }

    return static_cast<uint32_t>(wait);
}

void FrameClock::setLevel(int32_t newLevel)
{
    if (fastTime)
    {
        return;
    }

    const int32_t last = static_cast<int32_t>(data::kFrameLevels) - 1;

    level = newLevel < 0 ? 0 : (newLevel > last ? last : newLevel);
}

void FrameClock::resume()
{
    lateness = 0;
    level = kResumeLevel;
    speed = 1;
}

void FrameClock::accelerate()
{
    if (level < kAccelerateBelowLevel)
    {
        const uint16_t more = speed >= 4 ? uint16_t{4} : speed;

        speed = static_cast<uint16_t>(speed + more);
    }
}

void FrameClock::togglePause()
{
    speed = speed == 1 ? uint16_t{0} : uint16_t{1};
}

void FrameClock::pause()
{
    if (!paused)
    {
        paused = true;
        speedBeforePause = speed;
        speed = 0;
    }
}

void FrameClock::resumeAfterPause()
{
    if (paused)
    {
        paused = false;
        speed = speedBeforePause;
    }
}

} // namespace reborn::sim
