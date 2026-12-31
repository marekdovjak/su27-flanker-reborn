#include "sim/TimeOfDay.h"

#include "core/X86.h"

namespace reborn::sim
{

namespace x86 = core::x86;
using core::fixed::Vector3s;

namespace
{
constexpr int32_t kDay = data::kTimeStepsPerDay;

// (difference * along) / span as the original divides it: a 32-bit product, sign-extended into the dividend. The keys'
// times always differ, so the span is never 0; a fault would give 0.
int32_t interpolate(int32_t difference, int32_t along, int32_t span)
{
    const x86::Division<int32_t> q = x86::idiv(int64_t{x86::mul(difference, along)}, span);

    return q.faulted() ? 0 : q.quotient;
}
} // namespace

void TimeOfDay::setData(const data::TimeOfDayTables* tables, const data::TimeKeyRecord* keys,
                        const data::TrigTableData* trig, const DayColours& startColours)
{
    tables_ = tables;
    keys_ = keys;
    trig_ = trig;
    startColours_ = startColours;
}

void TimeOfDay::start()
{
    state = TimeOfDayState{};
    state.sunDirection = {0, 1, -1};
    core::fixed::normalize(state.sunDirection);
    state.dayColours = startColours_;
}

int32_t TimeOfDay::dayTime(uint32_t timeSteps)
{
    int32_t time = static_cast<int32_t>(timeSteps);

    if (time > kDay)
    {
        const uint32_t days = (static_cast<uint32_t>(time) - 1u) / static_cast<uint32_t>(kDay);

        time = x86::sub(time, static_cast<int32_t>(days * static_cast<uint32_t>(kDay)));
    }

    return time;
}

int32_t TimeOfDay::cockpitBrightness(const data::TimeOfDayTables& tables, uint32_t timeSteps)
{
    const int32_t dawnStart = tables.cockpitLightTimes[0];
    const int32_t dawnEnd = tables.cockpitLightTimes[1];
    const int32_t duskStart = tables.cockpitLightTimes[2];
    const int32_t duskEnd = tables.cockpitLightTimes[3];
    const int32_t seconds = static_cast<int32_t>((timeSteps % static_cast<uint32_t>(kDay)) >> 4);
    int32_t brightness = kCockpitLightNight;

    if (duskEnd >= seconds)
    {
        if (duskStart < seconds)
        {
            // The dusk's span is negative (start - end): the light falls from full.
            const x86::Division<int32_t> q =
                x86::idiv(int64_t{x86::shl(x86::sub(seconds, duskStart), 13)}, x86::sub(duskStart, duskEnd));

            brightness = x86::add(q.quotient, kCockpitLightFull);
        }
        else if (dawnEnd < seconds)
        {
            brightness = kCockpitLightFull;
        }
        else if (dawnStart < seconds)
        {
            const x86::Division<int32_t> q =
                x86::idiv(int64_t{x86::shl(x86::sub(seconds, dawnStart), 13)}, x86::sub(dawnEnd, dawnStart));

            brightness = x86::add(q.quotient, kCockpitLightNight);
        }
    }

    return brightness;
}

void TimeOfDay::updateCockpitLight(uint32_t timeSteps)
{
    if (state.cockpitLightHeld)
    {
        return;
    }

    const int32_t brightness = cockpitBrightness(*tables_, timeSteps) & 0x7F00;

    if (brightness != state.cockpitLight)
    {
        // The cockpit's pictures are mapped again with it (the picture's: scene's CockpitLight).
        state.cockpitLight = brightness;
    }
}

void TimeOfDay::loadKeys(int32_t time)
{
    const data::TimeKeyPair pair = data::timeKeysAround(*tables_, time);

    state.before = keys_[pair.before];
    state.beforeTime = tables_->keys[pair.before].time;
    state.after = keys_[pair.after];
    state.afterTime = tables_->keys[pair.after].time;
}

bool TimeOfDay::pictureEnd(uint32_t timeSteps)
{
    state.countdown = x86::sub(state.countdown, int32_t{1});
    return state.countdown < 0 && refresh(timeSteps) != 0;
}

int32_t TimeOfDay::refresh(uint32_t timeSteps)
{
    state.countdown = kTimeOfDayCountdown;

    if (tables_ == nullptr || keys_ == nullptr || trig_ == nullptr)
    {
        return 0;
    }

    const core::fixed::TrigTables trig = trig_->tables();

    state.refreshTime = timeSteps;
    state.refreshes = x86::add(state.refreshes, 1u);

    const int32_t time = dayTime(timeSteps);

    if (state.beforeTime > time || state.afterTime <= time)
    {
        loadKeys(time);
    }

    const int32_t along = x86::sar(x86::sub(time, state.beforeTime), 4);
    const int32_t span = x86::sar(x86::sub(state.afterTime, state.beforeTime), 4);
    const data::TimeKeyRecord& a = state.before;
    const data::TimeKeyRecord& b = state.after;

    state.sunLight = x86::add(a.sunLight, static_cast<int16_t>(interpolate(b.sunLight - a.sunLight, along, span)));
    state.ambient = x86::add(a.ambient, static_cast<int16_t>(interpolate(b.ambient - a.ambient, along, span)));

    const int32_t azimuth = x86::add(interpolate(b.sunAzimuth - a.sunAzimuth, along, span), int32_t{a.sunAzimuth});
    int32_t elevation = x86::add(int32_t{a.sunElevation}, interpolate(b.sunElevation - a.sunElevation, along, span));

    if (elevation < 0x68)
    {
        elevation = 0x68;
    }

    const int32_t cosElevation = core::fixed::cosine(trig, elevation);
    const int32_t sinElevation = core::fixed::sine(trig, elevation);

    // sin^2 >> 13 with bit 13 cleared before the shift (the original's slip, kept).
    int32_t height =
        x86::sar(static_cast<int32_t>(static_cast<uint32_t>(x86::mul(sinElevation, sinElevation)) & 0xFFFFDFFFu), 13);

    if (height >= 0x4000)
    {
        height = 0x4000;
    }

    state.sunHeight = height;

    const int32_t cosAzimuth = core::fixed::cosine(trig, azimuth);
    const int32_t sinAzimuth = core::fixed::sine(trig, azimuth);
    Vector3s& sun = state.sunDirection;

    sun.y = static_cast<int16_t>(sinElevation);
    sun.x = static_cast<int16_t>(x86::sar(x86::mul(cosElevation, cosAzimuth), 14));
    sun.z = static_cast<int16_t>(x86::sar(x86::mul(cosElevation, sinAzimuth), 14));
    core::fixed::normalize(sun);
    updateCockpitLight(timeSteps);

    // The flags' own countdown: the look at the windows sets it to -1 again, so this runs at every refresh (the
    // original's slip, kept: meant for every 4th).
    state.flagsCountdown = x86::sub(state.flagsCountdown, int32_t{1});

    if (state.flagsCountdown > 0)
    {
        return 0;
    }

    const uint16_t flags = data::timeFlags(*tables_, time);

    state.flagsCountdown = -1;

    const uint16_t toggle = static_cast<uint16_t>((flags ^ state.cameraFlags) & kCameraTimeBits);

    if (toggle != 0)
    {
        state.cameraFlags = static_cast<uint16_t>(state.cameraFlags ^ toggle);

        if ((toggle & kCameraDusk) != 0)
        {
            state.duskSlot = (state.cameraFlags & kCameraDusk) != 0 ? int16_t{0x1E} : int16_t{0};
        }

        if ((toggle & kCameraTwilight) != 0)
        {
            state.twilightSlot = (state.cameraFlags & kCameraTwilight) != 0 ? int16_t{0x1F} : int16_t{0};
        }
    }

    state.nightSlot = time > kNightEnds && time < kNightStarts ? int16_t{0} : int16_t{7};

    int32_t changed = 0;

    for (size_t i = 0; i < state.dayColours.size(); ++i)
    {
        const int32_t first = a.colours[i];
        const uint8_t value =
            static_cast<uint8_t>(first + static_cast<uint8_t>(interpolate(b.colours[i] - first, along, span)));

        if (state.dayColours[i] != value)
        {
            state.dayColours[i] = value;
            ++changed;
        }
    }

    return changed;
}

data::GamePalette paletteAt(const data::GamePalette& game, const data::TimeOfDayTables& tables,
                            const data::TimeKeyRecord* keys, const data::TrigTableData& trig, uint32_t timeSteps)
{
    DayColours start{};

    for (size_t i = 0; i < data::kDayColours; ++i)
    {
        const data::Rgb& c = game.colours[data::kDayColoursFirst + i];

        start[3 * i] = c.r;
        start[3 * i + 1] = c.g;
        start[3 * i + 2] = c.b;
    }

    TimeOfDay timeOfDay;

    timeOfDay.setData(&tables, keys, &trig, start);
    timeOfDay.start();
    timeOfDay.refresh(timeSteps);

    data::GamePalette palette = game;

    for (size_t i = 0; i < data::kDayColours; ++i)
    {
        const DayColours& d = timeOfDay.state.dayColours;

        palette.colours[data::kDayColoursFirst + i] = {d[3 * i], d[3 * i + 1], d[3 * i + 2]};
    }

    return palette;
}

} // namespace reborn::sim
