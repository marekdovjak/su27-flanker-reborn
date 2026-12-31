// The frame snapshot (.claude/docs/scene.md "The frame snapshot"): what a picture is drawn from once the simulation's
// frame has run its steps: the view and its camera, the time of day the picture draws with, the drawn poses, and,
// after the picture's end, the time of day's state and the palette the frame shows (the reference frames' inputs).
#pragma once

#include "core/Pose.h"
#include "core/Types.h"
#include "data/Frame.h"
#include "data/Palette.h"
#include "scene/Mirrors.h"
#include "scene/Views.h"
#include "sim/TimeOfDay.h"

#include <array>
#include <span>

namespace reborn::sim
{
class World;
class AiAircraft;
class RemoteAircraft;
class SimObject;
class GroundObject;
struct Antenna;
} // namespace reborn::sim

namespace reborn::scene
{

// The radar screen's camera, the same at every picture (the original's own, set once at its start; scene.md "The radar
// screen"): the flag that says it is the screen's map (with it none of the view's: the terrain alone in its chain, no
// dots, no shadows), its light and its sun from (0, 1, -1) normalised.
inline constexpr uint16_t kScreenCameraFlags = 0x4000;
inline constexpr int16_t kScreenSunLight = 0x2333;
inline constexpr int16_t kScreenAmbient = 0x2999;

inline constexpr core::fixed::Vector3s kScreenSunDirection = []
{
    core::fixed::Vector3s v{0, 1, -1};

    core::fixed::normalize(v);

    return v;
}();

// The most state words an object of the object list gives its model (an aircraft's).
inline constexpr size_t kModelStateWords = 0x1C;
// The most a ground unit gives (the original's model item has room for 128).
inline constexpr size_t kUnitStateWords = 128;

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
    bool farMark = false;     // drawn as a mark beyond half its draw distance: an aircraft, a guided body
    uint8_t stateCount = 0;   // 0: the model's own colours
    std::array<int16_t, kModelStateWords> states{};
    // The model turned in the camera's frame after its pose is composed (an AI aircraft's: by its sideslip about its
    // up axis, then by its angle of attack about its wing): turnHeading, then turnPitch.
    bool modelTurned = false;
    int16_t turnHeading = 0;
    int16_t turnPitch = 0;
    // The model's axes scaled after its pose is composed (0x4000 = 1; 0: not): an effect made with a scale.
    int16_t modelScale = 0;
    // An effect, and a guided body that went off (its explosion is itself): the steps until it is gone (-1: neither).
    int32_t stepsLeft = -1;
    int16_t trail = -1; // a trail: its place in FrameSnapshot::trails (-1: none)
    int16_t plume = -1; // a smoke plume: its place in FrameSnapshot::plumes (-1: none)
};

// A smoke plume as its drawing reads it (weapons.md "The smoke plume"): where it rises from, its size and age; rising
// from an object (`rising`) it drifts against that object's velocity, its puffs swaying along the object's axes.
struct DrawnPlume
{
    core::fixed::Vector3i position{};
    int32_t age = 0;
    int16_t size = 0;
    bool rising = false;
    core::fixed::Vector3s velocity{};
    core::fixed::Axes axes{};
    int16_t followed = -1; // the object's place in FrameSnapshot::objects (-1: none)
};

// A cloud of the cloud layer: its object kind and its place in the first square of the world (cloudPlace repeats it).
struct DrawnCloud
{
    uint32_t kind = 0;
    core::fixed::Vector3i position{};
};

// A cloud's place in a square of the world: the square the eye is in, `right` and `ahead` squares from it along x and
// z. The original draws every cloud in the eye's square and the eight around it.
inline constexpr size_t kClouds = 7;
inline constexpr int32_t kCloudSquareSide = 0x100000;
inline constexpr int32_t kCloudRing = 1;
core::fixed::Vector3i cloudPlace(const DrawnCloud& cloud, const core::fixed::Vector3i& eye, int32_t right,
                                 int32_t ahead);
// The object a cloud is drawn as there: its kind, the world's axes, no number.
DrawnObject cloudObject(const DrawnCloud& cloud, const core::fixed::Vector3i& eye, int32_t right, int32_t ahead);

// A trail as its drawing reads it (sim.md "Trails"): its position, kind, colour, width and age, its steps, its ring's
// newest place and its end, the ring's places (relative to the position, >> 3).
struct DrawnTrail
{
    static constexpr size_t kPoints = 40;
    core::fixed::Vector3i position{};
    uint8_t kind = 0; // sim::TrailFlag
    uint8_t widthShift = 0;
    uint8_t colour = 0;
    uint32_t steps = 0;
    uint32_t age = 0;
    int32_t width = 0;
    int16_t head = 0;
    int16_t tail = 0;
    std::array<core::fixed::Vector3s, kPoints> points{};
    // The object it follows, its place in FrameSnapshot::objects (-1: let go, its object gone or left out), and its
    // offset in that object's axes (>> 3; none without sim::kTrailOffset): where the modern picture begins it.
    int16_t followed = -1;
    core::fixed::Vector3s offset{};
};

// A map cell's objects as the flight changed them (the mission's ground objects added, hits, craters): the picture
// draws these instead of the map's own list of the cell. Its block coordinates (a position >> 17 each way) and its
// entries in FrameSnapshot::cellEntries.
struct DrawnCell
{
    uint16_t z = 0;
    uint16_t x = 0;
    uint32_t first = 0;
    uint32_t count = 0;
};

// A cell's object: its place from the cell's centre and its height (world units >> 3), its kind, its heading, and the
// state words a ground unit gives its model (FrameSnapshot::unitWords from `firstState`; none: the model's own).
struct DrawnCellEntry
{
    int16_t z = 0;
    int16_t x = 0;
    int16_t y = 0;
    uint16_t kind = 0;
    int16_t heading = 0;
    uint16_t stateCount = 0;
    uint32_t firstState = 0;
};

// The state words of the player's aircraft (PlayerAircraft's drawState).
uint8_t playerStateWords(const sim::World& world, std::array<int16_t, kModelStateWords>& states);
// The state words of an AI aircraft (AiAircraft's drawState): its switches' parts moved on to the step's clock as the
// drawing moves them (on a copy: the simulation never reads what the drawing writes there), the aircraft's words,
// then its lamps, rates, flaps, afterburner, angle of attack and Mach; its model's turn by the sideslip and the angle
// of attack into `object`.
void aiStateWords(const sim::World& world, const sim::AiAircraft& aircraft, DrawnObject& object);
// Another computer's aircraft in a network game: as the computer's, its controls by the turn rates its states give.
void remoteStateWords(const sim::World& world, const sim::RemoteAircraft& aircraft, DrawnObject& object);
// The state words of a ground unit (its class's drawState): its mounts', sensor's and fire channels' antennae turned
// to where they look (a mount at its target's aim, a channel at its targets') and left so in the world, as the
// original's drawing leaves them (the steps never read the turn: sim.md "What the simulation reads from the picture"),
// then its side's word; at most kUnitStateWords. The count written (0: a plain ground object, its model's own colours).
size_t unitStateWords(sim::World& world, sim::GroundObject& object, std::span<int16_t> states);
// The state words of a body in the air (its class's drawState): a falling body its state; a guided one 0 and its age; a
// shell or a rocket -1 and its steps; an effect 0 and its age, with its scale; a store let go three of 0; the seat
// and its parachute whether the parachute is still to come, the way they move against their axes (its heading and its
// pitch) and their age.
// False for any other object.
bool bodyStateWords(const sim::World& world, const sim::SimObject& body, DrawnObject& object);
// Antenna_turn: a unit's antenna turned at the simulation's clock towards the heading and pitch by at most 0x100 a step
// since it last turned (at most 0x7F steps), its bit 0 `on` (off also puts out the gun's 0x200); its three words (bits,
// heading, pitch), the antenna left turned with the gun's bit put out (shown once).
std::array<int16_t, 3> turnAntenna(uint32_t clock, sim::Antenna& antenna, int16_t toHeading, int16_t toPitch, bool on);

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
    // The 3D world drawn (the map's kept picture and the clock draw none: their frames have no camera).
    bool worldDrawn = false;
    ViewKind view = ViewKind::None;
    ViewCamera camera{};
    // The radar screen's camera (scene.md "The radar screen"): its own pose, rectangle and corners, the point its
    // terrain is centred on, the shift of a distance, and which of its two looks' ground styles it draws with. Its
    // light, its sun and its flags are the radar camera's own, the same at every picture.
    bool screenDrawn = false;
    bool screenScope = false; // the ground radar's scope; else the TV-guided weapon's picture
    ViewCamera screenCamera{};
    core::fixed::Vector3i screenCentre{};
    int16_t screenDistanceShift = 0;
    // The rear-view mirrors this picture draws (scene.md "The mirrors"), each through its own camera.
    MirrorCameras mirrors{};
    int32_t eyeHeight = 0;
    int16_t fadeTarget = 0;
    int32_t glare = 0;
    bool prediction = false;
    int32_t predictionMs = 0;
    sim::TimeOfDayState timeOfDay{}; // what the picture draws with
    bool cloudLayer = false;         // the world's cloud layer and its height (the sun is not seen below its top)
    int32_t cloudHeight = 0;
    std::array<DrawnCloud, kClouds> clouds{}; // the layer's, while there is one

    // After the picture's end: what the frame shows.
    sim::TimeOfDayState timeOfDayAfter{};
    int32_t fadeLevel = 0;
    int16_t fade = 0;
    data::FramePalette palette{};

    std::array<DrawnObject, kMaxObjects> objects;
    size_t objectCount = 0;
    size_t objectsLeftOut = 0;

    // The trails of the object list (DrawnObject::trail); more are counted in `trailsLeftOut`.
    static constexpr size_t kMaxTrails = 64;
    std::array<DrawnTrail, kMaxTrails> trails{};
    size_t trailCount = 0;
    size_t trailsLeftOut = 0;

    // The smoke plumes of the object list (DrawnObject::plume); more are counted in `plumesLeftOut`.
    static constexpr size_t kMaxPlumes = 128;
    std::array<DrawnPlume, kMaxPlumes> plumes{};
    size_t plumeCount = 0;
    size_t plumesLeftOut = 0;

    // The clock of the last picture that drew the player's aircraft (not from its own cockpit): what its gun fired
    // since shows in the next one that does.
    uint32_t playerShownClock = 0;

    // The map's cells the flight changed, their objects and the units' state words; what does not fit is counted in
    // `cellsLeftOut` (a cell left out is drawn as the map has it, so without the mission's units there: the flight's
    // log names it once). The entries' room is for the largest missions known with every map object kept (10,451).
    static constexpr size_t kMaxCells = 512;
    static constexpr size_t kMaxCellEntries = 16384;
    static constexpr size_t kMaxUnitWords = 8192;
    std::array<DrawnCell, kMaxCells> cells;
    size_t cellCount = 0;
    std::array<DrawnCellEntry, kMaxCellEntries> cellEntries;
    size_t cellEntryCount = 0;
    std::array<int16_t, kMaxUnitWords> unitWords{};
    size_t unitWordCount = 0;
    size_t cellsLeftOut = 0;

    // The flight's version of a cell (null: the map's own list).
    const DrawnCell* changedCell(uint16_t z, uint16_t x) const;
};

// The latest step's moment in microseconds of the flight's day (stepClock / stepsPerSecond s); and a step's length.
double stepTimeUs(const FrameSnapshot& snapshot);
double stepLengthUs(const FrameSnapshot& snapshot);

// The picture's part of a snapshot from the world and the views (after the frame's steps, before the picture's end).
// A picture that draws the world turns the ground units' antennae in it (unitStateWords).
void takeSnapshot(sim::World& world, const Views& views, int32_t glare, uint32_t step, uint32_t picture,
                  FrameSnapshot& snapshot);

// The reference frames' inputs of a snapshot (.claude/docs/frames.md "INPT: the picture's inputs"), as the recorder
// writes them: the time of day the picture drew with, its refresh's step and countdown after the picture's end. The
// camera's scale and half sizes are the renderer's camera's and are not written here; without the 3D world drawn (the
// map's kept picture, the clock) no view rectangle, camera, corners, camera flags or light either, as the recorder.
bool addFrameInputs(const FrameSnapshot& snapshot, data::FrameInputs& inputs);

} // namespace reborn::scene
