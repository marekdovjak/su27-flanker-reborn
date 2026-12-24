// The player's two engines and the fuel (.claude/docs/flight-model.md "The engines and the fuel"): each engine's step
// (running, burning, stopped), the thrust at the Mach number and the height, the fuel burnt.
#pragma once

#include "core/Types.h"
#include "data/Mission.h"
#include "data/SimTables.h"

#include <array>

namespace reborn::sim
{

// The status lamps the engines and the autopilot light (the player's `lamps`, the trace's player.lamps).
enum StatusLamp : uint32_t
{
    kLampFuelLow = 0x40,
    kLampAuto = 0x80,          // the autopilot holds the bank and the pitch
    kLampAltitudeHold = 0x100, // the autopilot holds the altitude
    kLampAfterburnerLeft = 0x200,
    kLampAfterburnerRight = 0x400,
    kLampOverheatLeft = 0x800,
    kLampOverheatRight = 0x1000,
    kLampAutopilots = kLampAuto | kLampAltitudeHold,
    kLampAfterburners = kLampAfterburnerLeft | kLampAfterburnerRight,
};

// An engine's step (the trace's player.engine.*.state).
enum class EngineState : uint8_t
{
    Running = 0,
    Burning = 1, // failed: hotter until it burns out
    Stopped = 2, // spinning down; restarts with fuel unless burnt out
    None = 0xFF, // no step chosen: the player's aircraft before any flight places it (the original's none)
};

class Engines
{
public:
    static constexpr int32_t kIdleRpm = 0xA8C;
    static constexpr int32_t kMilitaryRpm = 0x1000;

    // What an engine's step reads besides the engines.
    struct Inputs
    {
        int16_t throttle = 0;         // the controls' throttle
        uint32_t clock = 0;           // the simulation's clock
        int32_t approachDistance = 0; // the rough distance to the home airfield's approach (the fuel lamp)
    };

    // The state FSIM.LBB holds before any flight (one flight per program: the original keeps it from flight to
    // flight).
    void start(const data::FlightModelTables& tables);
    // Both spinning, none burnt out (the flight's start).
    void reset();
    // The engine's step by its state. `lamps` are the status lamps.
    void step(size_t engine, const Inputs& inputs, uint32_t& lamps);
    // A failed engine starts burning unless it has stopped (false: nothing burns).
    bool fail(size_t engine);
    // The thrust table's row moved to `mach`, the military and afterburner thrust there at `altitude` (metres); the
    // fuel the two engines burn taken off and returned (0 and no thrust without fuel).
    int32_t thrustAndFuel(const data::FlightModelTables& tables, const data::WeatherRecord& atmosphere, int16_t mach,
                          int32_t altitude);

    size_t thrustRow = 0;
    int32_t afterburnerFuel = 0;
    int32_t fuelFlow = 0;
    int32_t deadEngineDrag = 0;
    int32_t maxThrust = 0;         // at military power, at the Mach number and the height
    int32_t afterburnerThrust = 0; // with the afterburner
    std::array<int32_t, 2> drag{}; // an engine without thrust: its drag
    int32_t dragMean = 0;          // their mean: the drag polar's zero-lift part of the engines
    std::array<int32_t, 2> thrust{};
    int32_t meanThrust = 0;
    int32_t fuel = 0; // kg * 1024
    std::array<int32_t, 2> rpm{};
    std::array<int32_t, 2> temperature{};
    std::array<EngineState, 2> state{EngineState::Running, EngineState::Running};
    std::array<int16_t, 2> spinning{};
    std::array<int16_t, 2> burnt{};
    // The fuel lamp lit by a step while it was out: the master warning sounds (the player's step sets it and clears
    // this; the original sets the warning there and then).
    bool fuelLampLit = false;

private:
    void run(size_t engine, const Inputs& inputs, uint32_t& lamps);
    void burning(size_t engine, uint32_t& lamps);
    void stopped(size_t engine, const Inputs& inputs, uint32_t& lamps);
};

} // namespace reborn::sim
