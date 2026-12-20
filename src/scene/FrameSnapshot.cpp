#include "scene/FrameSnapshot.h"

#include "sim/World.h"

namespace reborn::scene
{

void takeSnapshot(const sim::World& world, const Views& views, int32_t glare, uint32_t step, uint32_t picture,
                  FrameSnapshot& snapshot)
{
    snapshot.step = step;
    snapshot.picture = picture;
    snapshot.timeMs = world.frameClock.timeMs;
    snapshot.timeSteps = static_cast<int32_t>(world.frameClock.steps);
    snapshot.stepClock = world.clock;
    snapshot.stepsPerSecond = world.rates.stepsPerSecond;
    snapshot.speed = world.frameClock.speed;
    snapshot.viewDrawn = views.drawn;
    snapshot.view = views.current;
    snapshot.camera = views.camera;
    snapshot.eyeHeight = views.eyeHeight;
    snapshot.fadeTarget = views.gLoad;
    snapshot.glare = glare;
    snapshot.prediction = world.predictOn && world.drawnPrediction;
    snapshot.predictionMs = snapshot.prediction ? world.frameClock.predictAheadMs : 0;
    snapshot.timeOfDay = world.timeOfDay.state;
    snapshot.cloudLayer = world.cloudLayer;
    snapshot.cloudHeight = world.atmosphere.cloudHeight;
    snapshot.subjectId = views.subjectId;
    snapshot.objectCount = 0;
    snapshot.objectsLeftOut = 0;
    for (const sim::SimObject* object = world.objects.first(); object != nullptr; object = object->next())
    {
        if (snapshot.objectCount == FrameSnapshot::kMaxObjects)
        {
            ++snapshot.objectsLeftOut;
            continue;
        }
        DrawnObject& out = snapshot.objects[snapshot.objectCount++];
        out.id = object->id;
        out.kind = object->kind;
        out.flags = object->flags;
        out.side = object->side;
        out.drawn = object->drawn;
        // The step's own pose where the frame predicted the drawn one (kObjectFlightModel); the player's velocity its
        // aircraft's, the others' theirs (both world units a step).
        const bool predicted = (object->flags & sim::kObjectFlightModel) != 0;
        out.pose = predicted ? object->pose : object->drawn;
        out.velocity = object == &world.player ? world.player.aircraftVelocity : object->velocity;
        out.afterGround = false;
        out.states = {};
        out.stateCount = object == &world.player ? playerStateWords(world, out.states) : uint8_t{0};
    }
}

double stepTimeUs(const FrameSnapshot& snapshot)
{
    const uint32_t perSecond = snapshot.stepsPerSecond == 0 ? 16u : snapshot.stepsPerSecond;
    return static_cast<double>(snapshot.stepClock) * 1000000.0 / static_cast<double>(perSecond);
}

double stepLengthUs(const FrameSnapshot& snapshot)
{
    const uint32_t perSecond = snapshot.stepsPerSecond == 0 ? 16u : snapshot.stepsPerSecond;
    return 1000000.0 / static_cast<double>(perSecond);
}

uint8_t playerStateWords(const sim::World& world, std::array<int16_t, kModelStateWords>& states)
{
    namespace x86 = core::x86;
    const sim::PlayerAircraft& p = world.player;
    const data::SimTables& tables = world.game.tables;
    const auto fraction = [&](size_t part)
    {
        const int32_t whole = tables.switchTravel[part];
        const auto q = x86::idiv(int64_t{x86::shl(int32_t{p.switches.travel[part]}, 14)}, whole);
        return static_cast<int16_t>(q.quotient);
    };
    states = {};
    // The aircraft's: word 0 its lamps (the chute out: 4), the switches' parts 0, 1, 2 and 6 as fractions of their
    // travel, its number, its side's two kinds, the stores' kinds from station 1 on.
    uint16_t lamps = 0;
    if ((p.switches.on & sim::Switches::kChute) != 0)
    {
        lamps |= 4;
    }
    states[4] = fraction(0);
    states[5] = fraction(1);
    states[6] = fraction(2);
    states[9] = fraction(6);
    states[12] = static_cast<int16_t>(p.number + 0x68);
    const size_t side = p.side < 8 ? p.side : 0;
    states[10] = tables.sideKinds[0][side];
    states[11] = tables.sideKinds[1][side];
    const int16_t stations =
        p.typeIndex < tables.aircraftTypes.size() ? tables.aircraftTypes[p.typeIndex].stationCount : int16_t{0};
    for (int32_t n = 1; n < stations && n < static_cast<int32_t>(p.stations.station.size()) &&
                        static_cast<size_t>(17 + n) < states.size();
         ++n)
    {
        const int32_t weapon = p.stations.station[static_cast<size_t>(n)].weapon;
        const bool known = weapon >= 0 && static_cast<size_t>(weapon) < tables.weaponTypes.size() &&
                           tables.weaponTypes[static_cast<size_t>(weapon)].present;
        states[static_cast<size_t>(17 + n)] =
            known ? static_cast<int16_t>(tables.weaponTypes[static_cast<size_t>(weapon)].pylonKind) : int16_t{0};
    }
    // The player's: moving and intact (ejected: moving and down), the controls, the leading edge, the engine, the
    // angle of attack, the Mach number.
    if ((p.cockpit & sim::kCockpitEjected) != 0)
    {
        lamps |= 0x112;
    }
    else
    {
        lamps |= 0x11;
    }
    states[0] = static_cast<int16_t>(lamps);
    states[1] = static_cast<int16_t>(x86::shl(int32_t{p.controls.roll}, 2));
    states[2] = static_cast<int16_t>(x86::shl(int32_t{p.controls.pitch}, 2));
    states[3] = static_cast<int16_t>(x86::shl(int32_t{p.controls.rudder}, 2));
    states[16] = static_cast<int16_t>(x86::idiv(int64_t{x86::shl(p.leadingEdge, 14)}, int32_t{0x222}).quotient);
    states[13] = static_cast<int16_t>(p.engines.rpm[0]);
    states[14] = p.speed > 0x28 ? p.alpha : int16_t{0};
    states[15] = p.regime == 0 ? p.alpha : int16_t{0x400};
    states[17] = p.mach;
    return static_cast<uint8_t>(kModelStateWords);
}

bool addFrameInputs(const FrameSnapshot& s, data::FrameInputs& inputs)
{
    using data::TraceType;
    // The time of day the picture drew with; its refresh's step and countdown after the picture's end.
    const sim::TimeOfDayState& t = s.timeOfDay;
    const sim::TimeOfDayState& after = s.timeOfDayAfter;
    const ViewCamera& c = s.camera;
    inputs.add("step", TraceType::U32, s.step);
    inputs.add("picture", TraceType::U32, s.picture);
    inputs.add("time.ms", TraceType::U64, s.timeMs);
    inputs.add("time.steps", TraceType::I32, s.timeSteps);
    inputs.add("view", TraceType::U8, static_cast<uint8_t>(s.view));
    inputs.add("view.left", TraceType::I16, c.rect.left);
    inputs.add("view.top", TraceType::I16, c.rect.top);
    inputs.add("view.right", TraceType::I16, c.rect.right);
    inputs.add("view.bottom", TraceType::I16, c.rect.bottom);
    inputs.add("view.width", TraceType::I16, c.rect.width);
    inputs.add("view.height", TraceType::I16, c.rect.height);
    inputs.add("camera.position.x", TraceType::I32, c.pose.position.x);
    inputs.add("camera.position.y", TraceType::I32, c.pose.position.y);
    inputs.add("camera.position.z", TraceType::I32, c.pose.position.z);
    const char* const axisNames[3][3] = {{"camera.pose.axis0.x", "camera.pose.axis0.y", "camera.pose.axis0.z"},
                                         {"camera.pose.axis1.x", "camera.pose.axis1.y", "camera.pose.axis1.z"},
                                         {"camera.pose.axis2.x", "camera.pose.axis2.y", "camera.pose.axis2.z"}};
    for (size_t k = 0; k < 3; ++k)
    {
        const core::fixed::Vector3s& axis = c.pose.axes.axis[k];
        inputs.add(axisNames[k][0], TraceType::I16, axis.x);
        inputs.add(axisNames[k][1], TraceType::I16, axis.y);
        inputs.add(axisNames[k][2], TraceType::I16, axis.z);
    }
    inputs.add("camera.corner.left", TraceType::I16, c.corners.left);
    inputs.add("camera.corner.top", TraceType::I16, c.corners.top);
    inputs.add("camera.corner.right", TraceType::I16, c.corners.right);
    inputs.add("camera.corner.bottom", TraceType::I16, c.corners.bottom);
    inputs.add("camera.corner.distance", TraceType::I16, c.corners.distance);
    inputs.add("camera.flags", TraceType::U16, t.cameraFlags);
    inputs.add("sun.light", TraceType::I16, t.sunLight);
    inputs.add("ambient", TraceType::I16, t.ambient);
    inputs.add("sun.direction.x", TraceType::I16, t.sunDirection.x);
    inputs.add("sun.direction.y", TraceType::I16, t.sunDirection.y);
    inputs.add("sun.direction.z", TraceType::I16, t.sunDirection.z);
    inputs.add("camera.flags.step", TraceType::U32, after.refreshTime);
    inputs.add("time_of_day.countdown", TraceType::U32, after.countdown);
    inputs.add("sun.fade.level", TraceType::I32, s.fadeLevel);
    inputs.add("sun.fade.target", TraceType::I16, s.fadeTarget);
    inputs.add("sun.glare", TraceType::I32, s.glare);
    inputs.add("sun.height", TraceType::I32, t.sunHeight);
    inputs.add("eye.height", TraceType::I32, s.eyeHeight);
    inputs.add("prediction", TraceType::U8, s.prediction ? 1 : 0);
    inputs.add("prediction.ms", TraceType::I32, s.predictionMs);
    return inputs.ok();
}

} // namespace reborn::scene
