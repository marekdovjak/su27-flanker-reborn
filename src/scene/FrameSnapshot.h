// The frame snapshot (.claude/docs/scene.md "The frame snapshot"): what a picture is drawn from once the simulation's
// frame has run its steps: the view and its camera, the time of day the picture draws with, the drawn poses, and,
// after the picture's end, the time of day's state and the palette the frame shows (the reference frames' inputs).
#pragma once

#include "core/Pose.h"
#include "core/Types.h"
#include "data/Frame.h"
#include "data/Palette.h"
#include "scene/Views.h"
#include "sim/TimeOfDay.h"

#include <array>

namespace reborn::sim
{
class World;
}

namespace reborn::scene
{

// An object as the picture draws it.
struct DrawnObject
{
    uint16_t id = 0;
    uint32_t kind = 0;
    uint32_t flags = 0;
    uint8_t side = 0;
    core::fixed::Pose drawn{};
};

struct FrameSnapshot
{
    // The objects this snapshot keeps (more are counted in `objectsLeftOut`).
    static constexpr size_t kMaxObjects = 512;

    uint32_t step = 0;    // the trace's number of the last step run (the picture drew its state)
    uint32_t picture = 0; // the pictures since the flight's first step ended, from 0
    int64_t timeMs = 0;
    int32_t timeSteps = 0;
    bool viewDrawn = false; // the view placed its camera (false: no subject, nothing drawn)
    ViewKind view = ViewKind::None;
    ViewCamera camera{};
    int32_t eyeHeight = 0;
    int16_t fadeTarget = 0;
    int32_t glare = 0;
    bool prediction = false;
    int32_t predictionMs = 0;
    sim::TimeOfDayState timeOfDay{}; // what the picture draws with

    // After the picture's end: what the frame shows.
    sim::TimeOfDayState timeOfDayAfter{};
    int32_t fadeLevel = 0;
    int16_t fade = 0;
    data::FramePalette palette{};

    std::array<DrawnObject, kMaxObjects> objects{};
    size_t objectCount = 0;
    size_t objectsLeftOut = 0;
};

// The picture's part of a snapshot from the world and the views (after the frame's steps, before the picture's end).
void takeSnapshot(const sim::World& world, const Views& views, int32_t glare, uint32_t step, uint32_t picture,
                  FrameSnapshot& snapshot);

// The reference frames' inputs of a snapshot (.claude/docs/frames.md "INPT: the picture's inputs"), as the recorder
// writes them: the time of day the picture drew with, its refresh's step and countdown after the picture's end. The
// camera's scale and half sizes are the renderer's camera's and are not written here.
bool addFrameInputs(const FrameSnapshot& snapshot, data::FrameInputs& inputs);

} // namespace reborn::scene
