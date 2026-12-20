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
    snapshot.viewDrawn = views.drawn;
    snapshot.view = views.current;
    snapshot.camera = views.camera;
    snapshot.eyeHeight = views.eyeHeight;
    snapshot.fadeTarget = views.gLoad;
    snapshot.glare = glare;
    snapshot.prediction = world.predictOn && world.drawnPrediction;
    snapshot.predictionMs = snapshot.prediction ? world.frameClock.predictAheadMs : 0;
    snapshot.timeOfDay = world.timeOfDay.state;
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
    }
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
