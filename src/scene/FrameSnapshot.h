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

// The most state words an object gives its model (an aircraft's).
inline constexpr size_t kModelStateWords = 0x1C;

// An object as the picture draws it: its drawn pose, and the state words its model's parts and colours read (the
// original's drawState: an aircraft's gear, flaps and controls, its side's kinds, its stores).
struct DrawnObject
{
    uint16_t id = 0;
    uint32_t kind = 0;
    uint32_t flags = 0;
    uint8_t side = 0;
    core::fixed::Pose drawn{};
    // The pose the latest step left (the drawn one without the original's prediction of the files below FM15) and
    // the velocity, world units a step: what the smooth motion moves between the steps (render-modern.md).
    core::fixed::Pose pose{};
    core::fixed::Vector3s velocity{};
    bool afterGround = false; // the smoke, the trails and the effects: drawn after the ground
    uint8_t stateCount = 0;   // 0: the model's own colours
    std::array<int16_t, kModelStateWords> states{};
};

// The state words of the player's aircraft (PlayerAircraft's drawState).
uint8_t playerStateWords(const sim::World& world, std::array<int16_t, kModelStateWords>& states);

struct FrameSnapshot
{
    // The objects this snapshot keeps (more are counted in `objectsLeftOut`).
    static constexpr size_t kMaxObjects = 512;

    uint32_t step = 0;    // the trace's number of the last step run (the picture drew its state)
    uint32_t picture = 0; // the pictures since the flight's first step ended, from 0
    int64_t timeMs = 0;
    int32_t timeSteps = 0;
    // The latest step's time: the world's clock in steps (its state is the clock's moment, steps / stepsPerSecond s),
    // the steps a second (the simulation's rates, sim.md "The rates") and the clock's speed (0 stopped).
    uint32_t stepClock = 0;
    uint16_t stepsPerSecond = 16;
    uint16_t speed = 1;
    bool viewDrawn = false; // the view placed its camera (false: no subject, nothing drawn)
    ViewKind view = ViewKind::None;
    ViewCamera camera{};
    int32_t eyeHeight = 0;
    int16_t fadeTarget = 0;
    int32_t glare = 0;
    bool prediction = false;
    int32_t predictionMs = 0;
    sim::TimeOfDayState timeOfDay{}; // what the picture draws with
    bool cloudLayer = false;         // the world's cloud layer and its height (the sun is not seen below its top)
    int32_t cloudHeight = 0;
    uint16_t subjectId = 0; // the aircraft whose cockpit is shown (not drawn in the cockpit view; 0 none)

    // After the picture's end: what the frame shows.
    sim::TimeOfDayState timeOfDayAfter{};
    int32_t fadeLevel = 0;
    int16_t fade = 0;
    data::FramePalette palette{};

    std::array<DrawnObject, kMaxObjects> objects{};
    size_t objectCount = 0;
    size_t objectsLeftOut = 0;
};

// The latest step's moment in microseconds of the flight's day (stepClock / stepsPerSecond s); and a step's length.
double stepTimeUs(const FrameSnapshot& snapshot);
double stepLengthUs(const FrameSnapshot& snapshot);

// The picture's part of a snapshot from the world and the views (after the frame's steps, before the picture's end).
void takeSnapshot(const sim::World& world, const Views& views, int32_t glare, uint32_t step, uint32_t picture,
                  FrameSnapshot& snapshot);

// The reference frames' inputs of a snapshot (.claude/docs/frames.md "INPT: the picture's inputs"), as the recorder
// writes them: the time of day the picture drew with, its refresh's step and countdown after the picture's end. The
// camera's scale and half sizes are the renderer's camera's and are not written here.
bool addFrameInputs(const FrameSnapshot& snapshot, data::FrameInputs& inputs);

} // namespace reborn::scene
