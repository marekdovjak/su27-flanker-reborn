#include "sim/TraceRecorder.h"

#include <array>

namespace reborn::sim
{

using data::TraceFieldSpec;
using data::TraceType;

namespace
{
// The step fields, in this order (the values are set by these indices). Not yet written: the flight model's own fields
// (the controls as it reads them, the autopilot's trims, gains and targets, the switches' drag, lift and pitch moment,
// the cockpit's flags) and the short path's axes, which the older modes' first step makes again (with the flight
// model, M3 step 7).
enum StepField : size_t
{
    kSplit,
    kClock,
    kRandomSim,
    kRandomClouds,
    kRegime,
    kSpeedFine,
    kSwitchesOn,
    kSwitchesMoving,
    kSwitchesClock,
    kTravel0, // 7 travels
    kFailures = kTravel0 + 7,
    kFmPosition,             // 3
    kOldPosition = kFmPosition + 3, // 3
    kPathFine = kOldPosition + 3,   // 9
    kInputPitch = kPathFine + 9,
    kInputRoll,
    kInputRudder,
    kInputThrottle,
    kInputTrimPitch,
    kInputTrimRoll,
    kInputTrimRudder,
    kInputPitchStep,
    kAutopilotModes,
    kAutopilotActive,
    kWheelBrake,
    kLamps,
    kStepFieldCount,
};

constexpr std::array<TraceFieldSpec, kStepFieldCount> kStepFields{{
    {"split", TraceType::U8},
    {"clock", TraceType::U32},
    {"random.sim", TraceType::U32},
    {"random.clouds", TraceType::U32},
    {"player.regime", TraceType::I32},
    {"player.speed.fine", TraceType::I32},
    {"player.switches.on", TraceType::U16},
    {"player.switches.moving", TraceType::U16},
    {"player.switches.clock", TraceType::I32},
    {"player.switches.travel.gear", TraceType::I16},
    {"player.switches.travel.flaps", TraceType::I16},
    {"player.switches.travel.airbrake", TraceType::I16},
    {"player.switches.travel.chute", TraceType::I16},
    {"player.switches.travel.part4", TraceType::I16},
    {"player.switches.travel.afterburner", TraceType::I16},
    {"player.switches.travel.part6", TraceType::I16},
    {"player.failures", TraceType::U32},
    {"player.fm.position.x", TraceType::I32},
    {"player.fm.position.y", TraceType::I32},
    {"player.fm.position.z", TraceType::I32},
    {"player.fm.old_position.x", TraceType::I32},
    {"player.fm.old_position.y", TraceType::I32},
    {"player.fm.old_position.z", TraceType::I32},
    {"player.path.fine.axis0.x", TraceType::I32},
    {"player.path.fine.axis0.y", TraceType::I32},
    {"player.path.fine.axis0.z", TraceType::I32},
    {"player.path.fine.axis1.x", TraceType::I32},
    {"player.path.fine.axis1.y", TraceType::I32},
    {"player.path.fine.axis1.z", TraceType::I32},
    {"player.path.fine.axis2.x", TraceType::I32},
    {"player.path.fine.axis2.y", TraceType::I32},
    {"player.path.fine.axis2.z", TraceType::I32},
    {"player.input.pitch", TraceType::I16},
    {"player.input.roll", TraceType::I16},
    {"player.input.rudder", TraceType::I16},
    {"player.input.throttle", TraceType::I16},
    {"player.input.trim.pitch", TraceType::I16},
    {"player.input.trim.roll", TraceType::I16},
    {"player.input.trim.rudder", TraceType::I16},
    {"player.input.pitch_step", TraceType::I16},
    {"player.autopilot.modes", TraceType::U16},
    {"player.autopilot.active", TraceType::U16},
    {"player.switches.wheel_brake", TraceType::I32},
    {"player.lamps", TraceType::U32},
}};

// The object fields. Not yet written: the pose's axes, which the player's first step makes from its path (with the
// flight model, M3 step 7).
enum ObjectField : size_t
{
    kId,
    kKind,
    kSide,
    kFlags,
    kHealth,
    kPosition,                 // 3
    kVelocity = kPosition + 3, // 3
    kSpeed = kVelocity + 3,
    kAircraftVelocity, // 3
    kObjectFieldCount = kAircraftVelocity + 3,
};

constexpr std::array<TraceFieldSpec, kObjectFieldCount> kObjectFields{{
    {"id", TraceType::U16},
    {"kind", TraceType::U32},
    {"side", TraceType::U8},
    {"flags", TraceType::U32},
    {"health", TraceType::I32},
    {"position.x", TraceType::I32},
    {"position.y", TraceType::I32},
    {"position.z", TraceType::I32},
    {"velocity.x", TraceType::I16},
    {"velocity.y", TraceType::I16},
    {"velocity.z", TraceType::I16},
    {"speed", TraceType::I32},
    {"aircraft.velocity.x", TraceType::I16},
    {"aircraft.velocity.y", TraceType::I16},
    {"aircraft.velocity.z", TraceType::I16},
}};

void setVector(data::TraceRecordValues& values, size_t first, const core::fixed::Vector3i& v)
{
    values.setInt(first, v.x);
    values.setInt(first + 1, v.y);
    values.setInt(first + 2, v.z);
}

void setVector(data::TraceRecordValues& values, size_t first, const core::fixed::Vector3s& v)
{
    values.setInt(first, v.x);
    values.setInt(first + 1, v.y);
    values.setInt(first + 2, v.z);
}
} // namespace

data::TraceWriteError TraceRecorder::begin(const TraceRunInfo& info)
{
    std::array<data::TraceProperty, 8> properties{{
        {data::kTraceWriter, info.writer},
        {data::kTraceFlight, info.flight},
        {data::kTraceFlightFile, info.flightFile},
        {"flight.sha256", info.sha256},
        {data::kTraceMode, info.mode},
        {data::kTraceSplit, info.split},
        {"seed", info.seed},
        {"writer.code", "this program's simulation"},
    }};
    data::TraceHeadSpec head;
    head.properties = properties;
    head.controls = info.controls;
    head.stepFields = kStepFields;
    head.objectFields = kObjectFields;
    return writer_.begin(head);
}

data::TraceWriteError TraceRecorder::record(const World& world, uint32_t step)
{
    data::TraceRecordValues& s = writer_.stepValues();
    const PlayerAircraft& player = world.player;
    s.setInt(kSplit, world.split);
    s.setInt(kClock, world.clock);
    s.setInt(kRandomSim, world.random.state());
    s.setInt(kRandomClouds, world.clouds.state());
    s.setInt(kRegime, player.regime);
    s.setInt(kSpeedFine, player.speedFine);
    s.setInt(kSwitchesOn, player.switches.on);
    s.setInt(kSwitchesMoving, player.switches.moving);
    s.setInt(kSwitchesClock, player.switches.clock);
    for (size_t i = 0; i < player.switches.travel.size(); ++i)
    {
        s.setInt(kTravel0 + i, player.switches.travel[i]);
    }
    s.setInt(kFailures, player.failures);
    setVector(s, kFmPosition, player.fmPosition);
    setVector(s, kOldPosition, player.oldPosition);
    for (size_t i = 0; i < 3; ++i)
    {
        setVector(s, kPathFine + 3 * i, player.pathFine.axis[i]);
    }
    const PlayerInput& input = world.input;
    s.setInt(kInputPitch, input.pitch);
    s.setInt(kInputRoll, input.roll);
    s.setInt(kInputRudder, input.rudder);
    s.setInt(kInputThrottle, input.throttle);
    s.setInt(kInputTrimPitch, input.trimPitch);
    s.setInt(kInputTrimRoll, input.trimRoll);
    s.setInt(kInputTrimRudder, input.trimRudder);
    s.setInt(kInputPitchStep, input.pitchStep);
    s.setInt(kAutopilotModes, player.autopilot.modes);
    s.setInt(kAutopilotActive, player.autopilot.active);
    s.setInt(kWheelBrake, player.wheelBrake);
    s.setInt(kLamps, player.lamps);

    const uint32_t count = static_cast<uint32_t>(world.objects.count());
    data::TraceWriteError error = writer_.beginStep(step, count);
    if (error != data::TraceWriteError::None)
    {
        return error;
    }
    data::TraceRecordValues& o = writer_.objectValues();
    for (const SimObject* object = world.objects.first(); object != nullptr; object = object->next())
    {
        o.setInt(kId, object->id);
        o.setInt(kKind, object->kind);
        o.setInt(kSide, object->side);
        o.setInt(kFlags, object->flags);
        o.setInt(kHealth, object->health);
        setVector(o, kPosition, object->pose.position);
        setVector(o, kVelocity, object->velocity);
        o.setInt(kSpeed, object->speed);
        setVector(o, kAircraftVelocity, object->aircraftVelocity);
        error = writer_.writeObject();
        if (error != data::TraceWriteError::None)
        {
            return error;
        }
    }
    return writer_.endStep();
}

data::TraceWriteError TraceRecorder::finish(data::TraceEnd end, std::string_view reason)
{
    return writer_.finish(end, reason);
}

} // namespace reborn::sim
