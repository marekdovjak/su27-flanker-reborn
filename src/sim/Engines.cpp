#include "sim/Engines.h"

#include "core/X86.h"

namespace reborn::sim
{

using namespace core;
using x86::add;
using x86::mul;
using x86::sar;
using x86::shl;
using x86::sub;

namespace
{
constexpr int32_t kThrottleIdle = 0x333;     // below it: idle, no thrust
constexpr int32_t kThrottleMilitary = 0xDE8; // to it the thrust grows; above it military power
constexpr int32_t kThrottleAfterburner = 0xEA6;
constexpr int32_t kRpmRange = 0x574;       // idle to military power
constexpr int32_t kAtOnce = 0x40;          // a difference below it is closed at once
constexpr int32_t kRestartFuel = 0x1D6000; // a stopped engine restarts above this fuel
constexpr int32_t kOverheat = 0x337;       // a stopped engine's fire lamp above this temperature
constexpr int32_t kBurnOut = 900;          // a burning engine burns out at this temperature
constexpr int32_t kFuelReserve = 400;      // the fuel lamp: fuel / 2048 below this + the distance / 32768
constexpr int32_t kLapseHeight = 20000;    // metres: the thrust's lapse 1 - (h / this)^2

int32_t divide(int32_t a, int32_t b)
{
    return x86::idiv(x86::Dividend<int32_t>{a}, b).quotient;
}

int32_t magnitude(int32_t value)
{
    return value < 0 ? x86::neg(value) : value;
}

uint32_t afterburnerLamp(size_t engine)
{
    return engine == 0 ? kLampAfterburnerLeft : kLampAfterburnerRight;
}
} // namespace

void Engines::start(const data::FlightModelTables& tables)
{
    thrustRow = tables.thrustRow;
    afterburnerFuel = tables.afterburnerFuel;
    fuelFlow = tables.fuelFlow;
    deadEngineDrag = tables.deadEngineDrag;
    drag = tables.engineDrag;
    dragMean = tables.engineDragMean;
    thrust = tables.engineThrust;
    meanThrust = tables.meanThrust;
    rpm = tables.rpm;
    temperature = tables.temperature;
}

void Engines::reset()
{
    spinning = {1, 1};
    burnt = {0, 0};
}

void Engines::step(size_t engine, const Inputs& inputs, uint32_t& lamps)
{
    switch (state[engine])
    {
    case EngineState::Running:
        run(engine, inputs, lamps);
        break;
    case EngineState::Burning:
        burning(engine, lamps);
        break;
    case EngineState::Stopped:
        stopped(engine, inputs, lamps);
        break;
    case EngineState::None:
        break;
    }
}

bool Engines::fail(size_t engine)
{
    if (state[engine] == EngineState::Stopped)
    {
        return false;
    }

    state[engine] = EngineState::Burning;

    return true;
}

void Engines::run(size_t engine, const Inputs& inputs, uint32_t& lamps)
{
    const int32_t throttle = inputs.throttle;
    int32_t wantedRpm = kIdleRpm;
    int32_t wantedThrust = 0;

    if (throttle < kThrottleIdle)
    {
        wantedRpm = kIdleRpm;
        wantedThrust = 0;
    }
    else if (throttle < kThrottleMilitary)
    {
        wantedRpm = add(divide(mul(throttle, kRpmRange), kThrottleMilitary), kIdleRpm);
        wantedThrust = divide(mul(maxThrust, throttle), kThrottleMilitary);
    }
    else if (throttle < kThrottleAfterburner)
    {
        wantedRpm = kMilitaryRpm;
        wantedThrust = maxThrust;
    }
    else
    {
        wantedRpm = divide(shl(throttle, 12), kThrottleMilitary);
        wantedThrust = divide(mul(afterburnerThrust, throttle), 0x1000);
    }

    const int32_t shift = (rpm[engine] <= kMilitaryRpm ? 1 : 0) + 4;
    int32_t now = thrust[engine];
    int32_t difference = sub(wantedThrust, now);

    thrust[engine] = magnitude(difference) < kAtOnce ? wantedThrust : add(sar(difference, shift), now);
    now = rpm[engine];
    difference = sub(wantedRpm, now);
    rpm[engine] = magnitude(difference) < kAtOnce ? wantedRpm : add(sar(difference, shift), now);

    if (rpm[engine] > kMilitaryRpm)
    {
        lamps |= afterburnerLamp(engine);
    }
    else
    {
        lamps &= ~afterburnerLamp(engine);
    }

    const int32_t limited = rpm[engine] >= kMilitaryRpm ? kMilitaryRpm : rpm[engine];

    temperature[engine] = add(sar(sub(limited, kIdleRpm), 2), int32_t{0x140});

    if (fuel <= 0)
    {
        state[engine] = EngineState::Stopped;
        fuel = 0;
        thrust[engine] = 0;
        lamps = (lamps & ~uint32_t{kLampAfterburners}) | kLampFuelLow;
    }
    else if (sub(sub(sar(fuel, 11), sar(inputs.approachDistance, 15)), kFuelReserve) < 0)
    {
        // The lamp's first lighting sounds the master warning (the player's step sets it).
        if ((lamps & kLampFuelLow) == 0)
        {
            fuelLampLit = true;
        }

        lamps |= kLampFuelLow;
    }
    else
    {
        lamps &= ~uint32_t{kLampFuelLow};
    }

    drag[engine] = thrust[engine] == 0 ? deadEngineDrag : 0;
}

void Engines::burning(size_t engine, uint32_t& lamps)
{
    if (temperature[engine] < kBurnOut)
    {
        temperature[engine] = add(temperature[engine], 2);
    }

    if (rpm[engine] > kIdleRpm)
    {
        rpm[engine] = sub(rpm[engine], 0x19);
    }

    if (temperature[engine] < kBurnOut)
    {
        return;
    }

    state[engine] = EngineState::Stopped;
    burnt[engine] = 1;
    thrust[engine] = 0;
    drag[engine] = mul(deadEngineDrag, 2);
    lamps &= ~afterburnerLamp(engine);
}

void Engines::stopped(size_t engine, const Inputs& inputs, uint32_t& lamps)
{
    if (spinning[engine] == 0)
    {
        if (burnt[engine] == 0 && fuel > kRestartFuel)
        {
            state[engine] = EngineState::Running;
        }

        return;
    }

    if (rpm[engine] > 10)
    {
        rpm[engine] = sub(rpm[engine], 10);
    }

    if ((inputs.clock & 0xF) == 0 && temperature[engine] > 25)
    {
        temperature[engine] = sub(temperature[engine], 5);
    }

    if (rpm[engine] <= 10 && temperature[engine] <= 25)
    {
        spinning[engine] = 0;
    }

    const uint32_t lamp = engine == 0 ? kLampOverheatLeft : kLampOverheatRight;

    if (temperature[engine] > kOverheat)
    {
        lamps |= lamp;
    }
    else
    {
        lamps &= ~lamp;
    }
}

int32_t Engines::thrustAndFuel(const data::FlightModelTables& tables, const data::WeatherRecord& atmosphere,
                               int16_t mach, int32_t altitude)
{
    const int32_t fuelLeft = fuel;

    if (fuelLeft <= 0)
    {
        afterburnerThrust = 0;
        maxThrust = 0;

        return 0;
    }

    // The row at or below the Mach number (this code stops at the table's ends; no flight reaches them).
    while (thrustRow > 0 && mach < tables.thrustRows[thrustRow].mach)
    {
        --thrustRow;
    }

    while (thrustRow + 1 < data::kThrustRows && tables.thrustRows[thrustRow + 1].mach < mach)
    {
        ++thrustRow;
    }

    const data::ThrustRow& row = tables.thrustRows[thrustRow];
    const int32_t above = sub(int32_t{mach}, row.mach);
    const int32_t military = add(sar(mul(above, row.maxThrustSlope), 12), row.maxThrust);

    maxThrust = military;

    const int32_t afterburner = add(sar(mul(above, row.afterburnerThrustSlope), 12), row.afterburnerThrust);

    afterburnerThrust = afterburner;

    int32_t height = divide(shl(altitude, 12), kLapseHeight);

    if (height > 0x1000)
    {
        height = 0x1000;
    }

    const int32_t lapse = sub(int32_t{0x1000}, sar(mul(height, height), 12));
    const int32_t militaryThere = sar(mul(lapse, military), 12);
    const int32_t afterburnerThere = sar(mul(lapse, afterburner), 12);
    const int32_t scaled = sar(mul(int32_t{atmosphere.thrustScale}, militaryThere), 14);

    maxThrust = scaled;
    afterburnerThrust = add(sub(afterburnerThere, militaryThere), scaled);

    std::array<int32_t, 2> flow{};

    for (size_t engine = 0; engine < 2; ++engine)
    {
        const int32_t rate =
            rpm[engine] > kMilitaryRpm ? afterburnerFuel : sar(mul(fuelFlow, int32_t{atmosphere.fuelScale}), 14);

        flow[engine] = sar(mul(thrust[engine], rate), 10);
    }

    const int32_t used = sar(add(flow[1], flow[0]), 1);

    fuel = sub(fuelLeft, used);

    return used;
}

} // namespace reborn::sim
