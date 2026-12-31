// tools/smooth-measure: the modern picture's smooth motion measured (.claude/docs/performance.md,
// render-modern.md "Smooth motion"). A recorded flight's steps (a state trace: the original's references or this
// program's) are handed, as the window hands its frames, to render/modern's SmoothMotion at a display clock of 60, 144
// or 240 Hz, with the window loop's pacing (sim's FrameClock with FSIM.LBB's levels), under each way (off,
// interpolation, prediction); each refresh's poses are compared with the truth at the refresh's moment. The world's
// steps at 1/16 s (the original's) or modelled at 1/128 s and 1/256 s (the truth sampled at those steps: what a world
// stepped so often would hand over). A desktop program on the portable libraries and render/modern; no window, no GL.
#include "core/Pose.h"
#include "data/SimTables.h"
#include "data/Trace.h"
#include "render/modern/SmoothMotion.h"
#include "scene/FrameSnapshot.h"
#include "scene/PoseSmoothing.h"
#include "sim/FrameClock.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace
{

using namespace reborn;
namespace sm = reborn::scene::smooth;
using render::modern::SmoothMotion;
using render::modern::SmoothWay;

constexpr double kPi = 3.14159265358979323846;
constexpr double kUnitsPerMetre = 32.0;

// ---- The trace's steps ----

struct ObjectState
{
    uint16_t id = 0;
    uint32_t kind = 0; // 0: no model (a trail, drawn at its step's places, not smoothed)
    int32_t position[3] = {};
    int16_t axes[9] = {};
    int16_t velocity[3] = {}; // world units a step (an aircraft's own velocity where it has one)
};

struct Flight
{
    std::vector<std::vector<ObjectState>> steps; // the trace's records from the first
    uint16_t subject = 0;                        // the camera's subject (the player)
};

std::optional<std::vector<uint8_t>> readFile(const std::string& path)
{
    std::ifstream in(path, std::ios::binary);

    if (!in)
    {
        return std::nullopt;
    }

    return std::vector<uint8_t>(std::istreambuf_iterator<char>(in), {});
}

bool readFlight(const std::string& path, Flight& flight, std::string& error)
{
    const std::optional<std::vector<uint8_t>> bytes = readFile(path);

    if (!bytes)
    {
        error = "cannot read " + path;
        return false;
    }

    static std::vector<std::vector<uint8_t>> kept; // the reader's views live as long as the program

    kept.push_back(*bytes);

    data::TraceReader reader;

    if (reader.open(kept.back()) != data::TraceError::None)
    {
        error = path + " is no trace";
        return false;
    }

    const data::TraceFieldTable& fields = reader.objectFields();
    const auto field = [&](const char* name) -> std::optional<size_t> { return fields.find(name); };
    const char* names[] = {
        "id",           "position.x",          "position.y",          "position.z",         "pose.axis0.x",
        "pose.axis0.y", "pose.axis0.z",        "pose.axis1.x",        "pose.axis1.y",       "pose.axis1.z",
        "pose.axis2.x", "pose.axis2.y",        "pose.axis2.z",        "velocity.x",         "velocity.y",
        "velocity.z",   "aircraft.velocity.x", "aircraft.velocity.y", "aircraft.velocity.z"};
    size_t index[19];

    for (size_t i = 0; i < 19; ++i)
    {
        const std::optional<size_t> found = field(names[i]);

        if (!found)
        {
            error = path + " has no object field " + names[i];
            return false;
        }

        index[i] = *found;
    }

    const std::optional<size_t> kindField = field("kind");
    data::TraceCursor cursor = reader.steps();
    data::TraceStep step;

    while (cursor.next(step))
    {
        std::vector<ObjectState> objects(step.objectCount);

        for (uint32_t o = 0; o < step.objectCount; ++o)
        {
            const std::span<const uint8_t> record = step.object(o);
            const auto value = [&](size_t i) { return data::traceValue(fields.field(index[i]), record).asInt(); };
            ObjectState& object = objects[o];

            object.id = static_cast<uint16_t>(value(0));
            object.kind =
                kindField ? static_cast<uint32_t>(data::traceValue(fields.field(*kindField), record).asInt()) : 1u;

            for (size_t k = 0; k < 3; ++k)
            {
                object.position[k] = static_cast<int32_t>(value(1 + k));
            }

            for (size_t k = 0; k < 9; ++k)
            {
                object.axes[k] = static_cast<int16_t>(value(4 + k));
            }

            const bool aircraft = value(16) != 0 || value(17) != 0 || value(18) != 0;

            for (size_t k = 0; k < 3; ++k)
            {
                object.velocity[k] = static_cast<int16_t>(value((aircraft ? 16 : 13) + k));
            }
        }

        flight.steps.push_back(std::move(objects));
    }

    return !flight.steps.empty();
}

core::fixed::Pose fixedPose(const ObjectState& o)
{
    core::fixed::Pose pose{};

    pose.position = {o.position[0], o.position[1], o.position[2]};

    for (size_t k = 0; k < 3; ++k)
    {
        pose.axes.axis[k] = {o.axes[3 * k], o.axes[3 * k + 1], o.axes[3 * k + 2]};
    }

    return pose;
}

sm::StepPose stepPoseOf(const ObjectState& o)
{
    return sm::stepPose(fixedPose(o), core::fixed::Vector3s{o.velocity[0], o.velocity[1], o.velocity[2]});
}

const ObjectState* findObject(const std::vector<ObjectState>& objects, uint16_t id)
{
    for (const ObjectState& o : objects)
    {
        if (o.id == id)
        {
            return &o;
        }
    }

    return nullptr;
}

// ---- The truth between the steps ----

struct TruePose
{
    bool found = false;
    sm::Vec3d position;
    sm::Quat orientation;
};

// The truth at `t` steps of the trace (1/16 s): the position on the line between the two steps around it (a live
// flight's 128 Hz moves are the step's own constant one: the player's 128 Hz poses lie on that line), the orientation
// by the shortest turn between them.
TruePose truthAt(const Flight& flight, uint16_t id, double t)
{
    TruePose out;

    if (t < 0.0)
    {
        t = 0.0;
    }

    const size_t last = flight.steps.size() - 1;
    size_t k = static_cast<size_t>(t);

    if (k >= last)
    {
        k = last;
        t = static_cast<double>(last);
    }

    const ObjectState* a = findObject(flight.steps[k], id);

    if (a == nullptr)
    {
        return out;
    }

    const ObjectState* b = k < last ? findObject(flight.steps[k + 1], id) : nullptr;
    const sm::StepPose pa = stepPoseOf(*a);

    out.found = true;
    out.position = pa.position;
    out.orientation = pa.orientation;

    if (b != nullptr)
    {
        const double f = t - static_cast<double>(k);
        const sm::StepPose pb = stepPoseOf(*b);

        out.position = pa.position + f * (pb.position - pa.position);

        if (pa.turns && pb.turns)
        {
            out.orientation = sm::slerp(pa.orientation, pb.orientation, f);
        }
    }

    return out;
}

int16_t roundAxis(double v)
{
    const double r = std::floor(v * 16384.0 + 0.5);

    return static_cast<int16_t>(r > 32767.0 ? 32767.0 : r < -32768.0 ? -32768.0 : r);
}

int32_t roundUnits(double v)
{
    return static_cast<int32_t>(std::floor(v + 0.5));
}

// The world's states at `perStep` world steps a trace's step (1: the trace's own; 8 and 16: the truth sampled at
// 1/128 s and 1/256 s, its velocity the next world step's move as the live flight's is).
std::vector<std::vector<ObjectState>> worldSteps(const Flight& flight, uint32_t perStep)
{
    if (perStep == 1)
    {
        return flight.steps;
    }

    std::vector<std::vector<ObjectState>> out;
    const size_t count = (flight.steps.size() - 1) * perStep + 1;

    out.reserve(count);

    for (size_t j = 0; j < count; ++j)
    {
        const double t = static_cast<double>(j) / perStep;
        const std::vector<ObjectState>& base = flight.steps[j / perStep];
        std::vector<ObjectState> objects;

        objects.reserve(base.size());

        for (const ObjectState& o : base)
        {
            const TruePose now = truthAt(flight, o.id, t);
            const TruePose next = truthAt(flight, o.id, t + 1.0 / perStep);
            ObjectState s = o;

            s.position[0] = roundUnits(now.position.x);
            s.position[1] = roundUnits(now.position.y);
            s.position[2] = roundUnits(now.position.z);

            const sm::Axes3d axes = sm::axesFromQuat(now.orientation);
            const sm::StepPose original = stepPoseOf(o);

            if (original.turns)
            {
                for (size_t k = 0; k < 3; ++k)
                {
                    s.axes[3 * k] = roundAxis(axes[k].x);
                    s.axes[3 * k + 1] = roundAxis(axes[k].y);
                    s.axes[3 * k + 2] = roundAxis(axes[k].z);
                }
            }

            const sm::Vec3d move = next.found ? next.position - now.position : sm::Vec3d{};

            s.velocity[0] = static_cast<int16_t>(roundUnits(move.x));
            s.velocity[1] = static_cast<int16_t>(roundUnits(move.y));
            s.velocity[2] = static_cast<int16_t>(roundUnits(move.z));
            objects.push_back(s);
        }

        out.push_back(std::move(objects));
    }

    return out;
}

// ---- The screen ----

struct Screen
{
    int32_t width = 1280;
    int32_t height = 720;
    double focal = 0.0; // pixels per unit of tangent: the original's vertical angle over the height
};

// The camera of the cockpit view: the subject's axes (0 ahead, 1 up, 2 the side).
struct CameraAxes
{
    sm::Vec3d ahead;
    sm::Vec3d up;
    sm::Vec3d side;
};

CameraAxes cameraOf(const sm::Quat& q)
{
    const sm::Axes3d a = sm::axesFromQuat(q);

    return {a[0], a[1], a[2]};
}

// The horizon's height on the screen (pixels up from the centre) at the columns -w/2, 0 and w/2; false where the view
// is too steep for it.
bool horizonAt(const CameraAxes& c, const Screen& screen, double out[3])
{
    // A direction x * side + y * up + f * ahead (screen pixels) lies on the horizon when its world y is 0.
    if (std::fabs(c.up.y) < 0.2)
    {
        return false;
    }

    const double xs[3] = {-screen.width / 2.0, 0.0, screen.width / 2.0};

    for (size_t i = 0; i < 3; ++i)
    {
        out[i] = -(xs[i] * c.side.y + screen.focal * c.ahead.y) / c.up.y;
    }

    return true;
}

// A point's place on the screen from a camera at `eye`; false behind or off the screen.
bool project(const CameraAxes& c, const sm::Vec3d& eye, const sm::Vec3d& point, const Screen& screen, double& x,
             double& y)
{
    const sm::Vec3d d = point - eye;
    const double z = sm::dot(d, c.ahead);

    if (z < 1.0)
    {
        return false;
    }

    x = screen.focal * sm::dot(d, c.side) / z;
    y = screen.focal * sm::dot(d, c.up) / z;

    return std::fabs(x) <= screen.width / 2.0 && std::fabs(y) <= screen.height / 2.0;
}

double turnBetween(const sm::Quat& a, const sm::Quat& b)
{
    return sm::turnAngle(sm::multiply(b, sm::conjugate(a))) * 180.0 / kPi;
}

// ---- Statistics ----

struct Stat
{
    std::vector<double> values;

    void add(double v)
    {
        values.push_back(v);
    }

    double mean() const
    {
        double s = 0.0;

        for (double v : values)
        {
            s += v;
        }

        return values.empty() ? 0.0 : s / static_cast<double>(values.size());
    }

    double rms() const
    {
        double s = 0.0;

        for (double v : values)
        {
            s += v * v;
        }

        return values.empty() ? 0.0 : std::sqrt(s / static_cast<double>(values.size()));
    }

    double quantile(double q) const
    {
        if (values.empty())
        {
            return 0.0;
        }

        std::vector<double> sorted = values;

        std::sort(sorted.begin(), sorted.end());

        return sorted[static_cast<size_t>(q * static_cast<double>(sorted.size() - 1))];
    }

    double max() const
    {
        return values.empty() ? 0.0 : *std::max_element(values.begin(), values.end());
    }
};

// ---- A run of the window's loop ----

enum class Pacing : uint8_t
{
    Original, // the original's levels (at most 32 frames a second)
    Aligned,  // the levels, each frame moved onto the nearest step's moment (FrameClock::alignNextToStep)
    EachStep, // a frame at each step's moment (the first refresh after it), every step due run then
};

const char* pacingName(Pacing p)
{
    return p == Pacing::Original ? "original" : p == Pacing::Aligned ? "aligned" : "each-step";
}

const char* wayName(SmoothWay w)
{
    return w == SmoothWay::Off ? "off" : w == SmoothWay::Interpolate ? "interpolate" : "predict";
}

struct Config
{
    uint32_t perStep = 1; // world steps a trace's step (1, 8, 16)
    Pacing pacing = Pacing::Original;
    uint32_t hz = 144;
    SmoothWay way = SmoothWay::Off;
    double easeMs = 0.0; // 0: by refreshes; -1: a step's length (the default)
    uint32_t easeRefreshes = SmoothMotion::kEaseRefreshes;
};

struct Results
{
    Stat behindMs;
    Stat jumpM, jumpDeg, jumpPx;       // prediction's corrections of the subject, at each step that came
    Stat turnErrDeg;                   // a refresh's camera turn less the truth's turn over the same refresh
    Stat horizonErrPx;                 // a refresh's move of the horizon less the truth's
    Stat turnDeg;                      // the truth's turn a refresh (the scale of the above)
    Stat horizonPx;                    // the truth's horizon move a refresh
    Stat latencyBestMs, latencyMeanMs; // a key: pressed just before the frame that read it; anywhere between frames
    Stat pairNowPx, pairDrawnPx; // another object's place on the screen against the truth at the picture's moment,
                                 // and at the moment the picture stands for
    Stat pairNowM, pairDrawnM;   // its place relative to the subject (formation), metres
    uint32_t frames = 0;
    uint32_t refreshes = 0;
    // With --hitch, over the second after it: how far the picture's moment ran from the wall clock's even pace (the
    // most ahead and the most behind, ms), and the refreshes at which it stood (moved less than a quarter of one).
    double hitchAheadMs = 0.0;
    double hitchBehindMs = 0.0;
    uint32_t hitchStanding = 0;
};

bool debugJumps = false; // --debug: each correction of the subject over a metre printed
// --hitch <ms>@<s>: the loop stands for so long from that second on (no frame, no picture), as when the system holds
// the program up.
uint64_t hitchAtUs = 0;
uint64_t hitchUs = 0;

void runConfig(const Flight& flight, const std::vector<std::vector<ObjectState>>& world, const Config& config,
               const std::array<data::FrameLevel, data::kFrameLevels>& levels, uint32_t fastTimeStep,
               const Screen& screen, double fromS, double toS, Results& results)
{
    const uint32_t stepsPerSecond = 16 * config.perStep;
    const double stepUs = 1e6 / stepsPerSecond;
    const size_t lastStep = world.size() - 1;
    sim::FrameClock clock;

    clock.setRates(
        sim::SimRates{static_cast<uint16_t>(stepsPerSecond), static_cast<uint8_t>(config.perStep == 1 ? 8 : 1)});
    clock.setTables(levels, fastTimeStep);
    clock.resume();
    clock.set(0);

    const std::unique_ptr<SmoothMotion> motion = std::make_unique<SmoothMotion>();

    motion->setWay(config.way);

    if (config.easeMs != 0.0)
    {
        motion->setEaseUs(config.easeMs * 1000.0);
    }
    else
    {
        motion->setEaseRefreshes(config.easeRefreshes);
    }

    const std::unique_ptr<scene::FrameSnapshot> snapshot = std::make_unique<scene::FrameSnapshot>();

    snapshot->stepsPerSecond = static_cast<uint16_t>(stepsPerSecond);
    snapshot->speed = 1;
    snapshot->viewDrawn = true;
    snapshot->camera.subject.id = flight.subject;
    snapshot->camera.subject.turnsWithIt = true;

    uint64_t latestDueUs = 0;
    double hitchMomentUs = 0.0;
    double hitchWallUs = 0.0;
    double lastMomentUs = 0.0;
    bool first = true;
    uint32_t frames = 0;
    std::vector<uint64_t> frameAtUs;                                  // each frame's refresh time
    std::vector<uint32_t> firstFrameOfStep(lastStep + 2, UINT32_MAX); // the frame that ran each step first
    uint32_t stepsRun = 0;
    bool havePrevious = false;
    sm::Quat previousDrawn, previousTrue;
    double previousHorizon[3] = {};
    double previousTrueHorizon[3] = {};
    bool previousHorizonValid = false;

    // A key: the first refresh whose poses depend on each step's state.
    std::vector<double> firstShownUs(lastStep + 2, -1.0);
    uint32_t shownUpTo = 0;

    const uint64_t endUs = static_cast<uint64_t>(toS * 1e6);

    for (uint64_t r = 0;; ++r)
    {
        const uint64_t refreshUs = r * 1000000ull / config.hz;

        if (refreshUs > endUs || stepsRun >= lastStep)
        {
            break;
        }

        if (hitchUs != 0 && refreshUs > hitchAtUs && refreshUs < hitchAtUs + hitchUs)
        {
            continue;
        }

        const uint32_t now = static_cast<uint32_t>(refreshUs / 1000);
        bool due = first || static_cast<int32_t>(now - clock.nextDueMs) >= 0;
        int64_t eachStepAdvance = -1;

        if (config.pacing == Pacing::EachStep && !first)
        {
            // The sim's time of this refresh (the frame's time and the wall clock since it was due); the last step's
            // moment it passed, when a new one.
            const int64_t simNowMs = clock.timeMs + static_cast<int64_t>((refreshUs - latestDueUs) / 1000);
            const uint32_t stepNow = static_cast<uint32_t>(static_cast<uint64_t>(simNowMs) * stepsPerSecond / 1000);

            due = stepNow > clock.steps;

            if (due)
            {
                eachStepAdvance = clock.firstMsOfStep(stepNow) - clock.timeMs;
            }
        }

        if (due)
        {
            if (eachStepAdvance >= 0)
            {
                latestDueUs += static_cast<uint64_t>(eachStepAdvance) * 1000;
                clock.advance(eachStepAdvance);
            }
            else
            {
                // (As the window's flight keeps it: WindowFlight.cpp.)
                const int32_t lateMs = static_cast<int32_t>(now - clock.nextDueMs);
                const int32_t catchUpMs = clock.advanceLatenessMs() < lateMs ? clock.advanceLatenessMs() : lateMs;

                latestDueUs = (clock.nextDueMs == 0 || lateMs < 0 || lateMs > 1000)
                                  ? refreshUs
                                  : static_cast<uint64_t>(now - static_cast<uint32_t>(lateMs - catchUpMs)) * 1000;

                if (first)
                {
                    latestDueUs = refreshUs;
                }

                clock.advance(clock.pace(now));
            }

            first = false;

            const uint32_t reached = clock.steps < lastStep ? clock.steps : static_cast<uint32_t>(lastStep);

            for (uint32_t s = stepsRun + 1; s <= reached; ++s)
            {
                firstFrameOfStep[s] = frames;
            }

            if (frames == 0)
            {
                firstFrameOfStep[0] = 0;
            }

            stepsRun = reached;
            frameAtUs.push_back(refreshUs);
            ++frames;

            // The snapshot of the frame: the state of the step it reached.
            const std::vector<ObjectState>& objects = world[reached];

            snapshot->step = reached;
            snapshot->picture = frames;
            snapshot->timeMs = clock.timeMs;
            snapshot->stepClock = reached;
            snapshot->objectCount =
                objects.size() < scene::FrameSnapshot::kMaxObjects ? objects.size() : scene::FrameSnapshot::kMaxObjects;

            for (size_t i = 0; i < snapshot->objectCount; ++i)
            {
                scene::DrawnObject& d = snapshot->objects[i];

                d.id = objects[i].id;
                d.kind = static_cast<uint16_t>(objects[i].kind);
                d.pose = fixedPose(objects[i]);
                d.drawn = d.pose;
                d.velocity = {objects[i].velocity[0], objects[i].velocity[1], objects[i].velocity[2]};
            }

            motion->takeFrame(*snapshot);

            if (eachStepAdvance < 0)
            {
                clock.present(now);

                if (config.pacing == Pacing::Aligned)
                {
                    clock.alignNextToStep();
                }
            }
        }

        motion->refresh(*snapshot, static_cast<int64_t>(refreshUs - latestDueUs));

        const render::modern::SmoothReport& report = motion->report();

        if (hitchUs != 0)
        {
            // The picture's moment against the wall clock, from the last refresh before the hitch on.
            if (refreshUs <= hitchAtUs)
            {
                hitchMomentUs = report.momentUs;
                hitchWallUs = static_cast<double>(refreshUs);
            }
            else if (refreshUs < hitchAtUs + hitchUs + 1000000)
            {
                const double off =
                    ((report.momentUs - hitchMomentUs) - (static_cast<double>(refreshUs) - hitchWallUs)) / 1000.0;

                results.hitchAheadMs = off > results.hitchAheadMs ? off : results.hitchAheadMs;
                results.hitchBehindMs = off < results.hitchBehindMs ? off : results.hitchBehindMs;
                results.hitchStanding += report.momentUs - lastMomentUs < 0.25e6 / config.hz ? 1 : 0;
            }

            lastMomentUs = report.momentUs;
        }

        // The state the poses depend on: the newest (off, prediction) or the later step of interpolation's pair.
        uint32_t dependsOn = snapshot->stepClock;

        if (config.way == SmoothWay::Interpolate && report.smoothed)
        {
            const double at = report.drawnUs / stepUs;

            dependsOn = static_cast<uint32_t>(std::ceil(at - 1e-9));
        }

        for (; shownUpTo <= dependsOn && shownUpTo <= lastStep; ++shownUpTo)
        {
            firstShownUs[shownUpTo] = static_cast<double>(refreshUs);
        }

        const double tUs = static_cast<double>(refreshUs);

        if (tUs < fromS * 1e6)
        {
            havePrevious = false;
            continue;
        }

        ++results.refreshes;
        results.behindMs.add(report.behindUs() / 1000.0);

        if (config.way == SmoothWay::Predict && report.newStep && report.corrected > 0)
        {
            results.jumpM.add(report.subjectJumpUnits / kUnitsPerMetre);
            results.jumpDeg.add(report.subjectJumpDegrees);
            results.jumpPx.add(report.subjectJumpDegrees * kPi / 180.0 * screen.focal);

            if (debugJumps && report.subjectJumpUnits > 32.0)
            {
                std::printf("  jump %.2f m at refresh %llu: moment %.0f drawn %.0f newest %.0f reach %.0f step %u "
                            "since %lld\n",
                            report.subjectJumpUnits / 32.0, static_cast<unsigned long long>(r), report.momentUs,
                            report.drawnUs, report.newestUs, report.reachUs, snapshot->stepClock,
                            static_cast<long long>(refreshUs - latestDueUs));
            }
        }

        // The subject's pose drawn and the truth at the picture's moment and at the moment the poses stand for.
        size_t subjectIndex = SIZE_MAX;

        for (size_t i = 0; i < snapshot->objectCount; ++i)
        {
            if (snapshot->objects[i].id == flight.subject)
            {
                subjectIndex = i;
            }
        }

        if (subjectIndex == SIZE_MAX)
        {
            continue;
        }

        const sm::SmoothPose& drawn = motion->object(subjectIndex);
        const double momentSteps = report.momentUs / 62500.0; // in the trace's steps
        const double drawnSteps = report.drawnUs / 62500.0;
        const TruePose truth = truthAt(flight, flight.subject, momentSteps);
        const TruePose truthDrawn = truthAt(flight, flight.subject, drawnSteps);
        const CameraAxes camera = cameraOf(drawn.orientation);
        const CameraAxes trueCamera = cameraOf(truth.orientation);
        double horizon[3];
        double trueHorizon[3];
        const bool horizonValid = horizonAt(camera, screen, horizon) && horizonAt(trueCamera, screen, trueHorizon);

        if (havePrevious)
        {
            const double turn = turnBetween(previousDrawn, drawn.orientation);
            const double trueTurn = turnBetween(previousTrue, truth.orientation);

            results.turnErrDeg.add(turn - trueTurn);
            results.turnDeg.add(trueTurn);

            if (horizonValid && previousHorizonValid)
            {
                double err = 0.0;
                double move = 0.0;

                for (size_t k = 0; k < 3; ++k)
                {
                    const double d = horizon[k] - previousHorizon[k];
                    const double t = trueHorizon[k] - previousTrueHorizon[k];

                    err = std::fabs(d - t) > err ? std::fabs(d - t) : err;
                    move = std::fabs(t) > move ? std::fabs(t) : move;
                }

                results.horizonErrPx.add(err);
                results.horizonPx.add(move);
            }
        }

        havePrevious = true;
        previousDrawn = drawn.orientation;
        previousTrue = truth.orientation;
        previousHorizonValid = horizonValid;

        for (size_t k = 0; k < 3; ++k)
        {
            previousHorizon[k] = horizon[k];
            previousTrueHorizon[k] = trueHorizon[k];
        }

        // Another object: its place on the screen from the subject's cockpit against the truth's (gunsight), its
        // place relative to the subject (formation); within 3 km; an object with a model (not a trail).
        for (size_t i = 0; i < snapshot->objectCount; ++i)
        {
            if (i == subjectIndex)
            {
                continue;
            }

            const uint16_t id = snapshot->objects[i].id;

            if (snapshot->objects[i].kind == 0)
            {
                continue; // a trail: its place jumps as its ring's origin moves, and it is drawn unsmoothed
            }

            const TruePose other = truthAt(flight, id, momentSteps);
            const TruePose otherDrawn = truthAt(flight, id, drawnSteps);

            if (!other.found || !otherDrawn.found)
            {
                continue;
            }

            const sm::Vec3d relative = other.position - truth.position;

            if (sm::length(relative) > 3000.0 * kUnitsPerMetre || sm::length(relative) < 1.0)
            {
                continue;
            }

            // Only objects that move (their steps differ).
            const TruePose before = truthAt(flight, id, momentSteps - 1.0);

            if (sm::length(other.position - before.position) < 1.0)
            {
                continue;
            }

            const sm::SmoothPose& o = motion->object(i);
            const sm::Vec3d drawnRelative = o.position - drawn.position;

            results.pairNowM.add(sm::length(drawnRelative - relative) / kUnitsPerMetre);
            results.pairDrawnM.add(sm::length(drawnRelative - (otherDrawn.position - truthDrawn.position)) /
                                   kUnitsPerMetre);

            double x = 0.0, y = 0.0, tx = 0.0, ty = 0.0, dx = 0.0, dy = 0.0;
            const bool seen = project(camera, drawn.position, o.position, screen, x, y);
            const bool trulySeen = project(trueCamera, truth.position, other.position, screen, tx, ty);
            const bool seenThen =
                project(cameraOf(truthDrawn.orientation), truthDrawn.position, otherDrawn.position, screen, dx, dy);

            if (seen && trulySeen)
            {
                results.pairNowPx.add(std::hypot(x - tx, y - ty));
            }

            if (seen && seenThen)
            {
                results.pairDrawnPx.add(std::hypot(x - dx, y - dy));
            }
        }
    }

    // A key read before step s shows from the state of step s + 1 (the roll's keys: the step reads the controls, the
    // next step's 128 Hz moves turn the path). Pressed between the frame before and the frame that first ran step s.
    for (uint32_t s = 1; s + 1 <= stepsRun; ++s)
    {
        const uint32_t f = firstFrameOfStep[s];

        if (f == UINT32_MAX || f == 0 || f >= frameAtUs.size() || firstShownUs[s + 1] < 0.0)
        {
            continue;
        }

        const double at = static_cast<double>(frameAtUs[f]);

        if (at < fromS * 1e6)
        {
            continue;
        }

        const double before = static_cast<double>(frameAtUs[f - 1]);

        results.latencyBestMs.add((firstShownUs[s + 1] - at) / 1000.0);
        results.latencyMeanMs.add((firstShownUs[s + 1] - (at + before) / 2.0) / 1000.0);
    }

    results.frames = frames;
}

void usage()
{
    std::puts(
        "Usage: smooth-measure --game <folder> --trace <file> --subject <id> [--from <s>] [--to <s>]\n"
        "                      [--hz 60,144,240] [--world 16,128,256] [--pacing original,aligned,each-step]\n"
        "                      [--ways off,interpolate,predict] [--ease step|<refreshes>|<ms>ms,...] [--size <w>x<h>]\n"
        "                      [--hitch <ms>@<s>]\n"
        "\n"
        "The modern picture's smooth motion measured on a recorded flight's steps (performance.md):\n"
        "a line per configuration: the delay behind the picture's moment, prediction's corrections (m, degrees,\n"
        "pixels), the unevenness (each refresh's camera turn and horizon move less the truth's), a key's latency and\n"
        "another moving object's error on the screen and in place against the truth.");
}

std::vector<std::string> splitList(const std::string& s)
{
    std::vector<std::string> out;
    size_t start = 0;

    while (start <= s.size())
    {
        const size_t comma = s.find(',', start);

        out.push_back(s.substr(start, comma == std::string::npos ? std::string::npos : comma - start));

        if (comma == std::string::npos)
        {
            break;
        }

        start = comma + 1;
    }

    return out;
}

} // namespace

int main(int argc, char** argv)
{
    std::string game;
    std::string tracePath;
    uint16_t subject = 0;
    double fromS = 5.0;
    double toS = 1e9;
    std::vector<std::string> hzList = {"60", "144", "240"};
    std::vector<std::string> worldList = {"16"};
    std::vector<std::string> pacingList = {"original"};
    std::vector<std::string> wayList = {"off", "interpolate", "predict"};
    std::vector<std::string> easeList = {"step"};
    Screen screen;

    for (int i = 1; i < argc; ++i)
    {
        const std::string a = argv[i];
        const auto next = [&]() -> std::string { return i + 1 < argc ? argv[++i] : std::string(); };

        if (a == "--game")
            game = next();
        else if (a == "--trace")
            tracePath = next();
        else if (a == "--hitch")
        {
            const std::string value = next();
            const size_t at = value.find('@');

            hitchUs = static_cast<uint64_t>(std::stod(value.substr(0, at)) * 1000.0);
            hitchAtUs = at == std::string::npos ? 0 : static_cast<uint64_t>(std::stod(value.substr(at + 1)) * 1e6);
        }
        else if (a == "--subject")
            subject = static_cast<uint16_t>(std::stoi(next()));
        else if (a == "--from")
            fromS = std::stod(next());
        else if (a == "--to")
            toS = std::stod(next());
        else if (a == "--hz")
            hzList = splitList(next());
        else if (a == "--world")
            worldList = splitList(next());
        else if (a == "--pacing")
            pacingList = splitList(next());
        else if (a == "--ways")
            wayList = splitList(next());
        else if (a == "--ease")
            easeList = splitList(next());
        else if (a == "--debug")
            debugJumps = true;
        else if (a == "--size")
        {
            const std::string v = next();
            const size_t x = v.find('x');

            screen.width = std::stoi(v.substr(0, x));
            screen.height = std::stoi(v.substr(x + 1));
        }
        else
        {
            usage();
            return a == "--help" ? 0 : 2;
        }
    }

    if (game.empty() || tracePath.empty() || subject == 0)
    {
        usage();
        return 2;
    }

    // The original's vertical angle: its corners ±7,500 up at 0x43A8 (render-modern.md "The camera").
    screen.focal = (screen.height / 2.0) / (7500.0 / 17320.0);

    const std::optional<std::vector<uint8_t>> fsim = readFile(game + "/FSIM.LBB");

    if (!fsim)
    {
        std::fprintf(stderr, "smooth-measure: cannot read %s/FSIM.LBB\n", game.c_str());
        return 3;
    }

    const std::optional<data::SimTables> tables = data::readSimTables(*fsim);

    if (!tables)
    {
        std::fprintf(stderr, "smooth-measure: FSIM.LBB's tables do not read\n");
        return 3;
    }

    Flight flight;
    std::string error;

    if (!readFlight(tracePath, flight, error))
    {
        std::fprintf(stderr, "smooth-measure: %s\n", error.c_str());
        return 3;
    }

    flight.subject = subject;
    std::printf("# %s: %zu steps, subject %u, from %.1f s, %dx%d (%.0f px a radian)\n", tracePath.c_str(),
                flight.steps.size(), subject, fromS, screen.width, screen.height, screen.focal);
    std::printf("%-5s %-9s %-4s %-11s %-5s %6s %6s | %6s %6s %6s %6s | %6s %6s %6s %6s | %6s %6s | %6s %6s %6s %6s "
                "%6s\n",
                "world", "pacing", "hz", "way", "ease", "dlyAvg", "dlyMax", "jmpM", "jmpMx", "jmpDeg", "jmpPx", "turnE",
                "turn", "horE", "hor", "keyMin", "keyAvg", "pairPx", "p95", "thenPx", "pairM", "thenM");

    for (const std::string& w : worldList)
    {
        const uint32_t perStep = static_cast<uint32_t>(std::stoi(w)) / 16;
        const std::vector<std::vector<ObjectState>> world = worldSteps(flight, perStep);

        for (const std::string& p : pacingList)
        {
            const Pacing pacing = p == "aligned"     ? Pacing::Aligned
                                  : p == "each-step" ? Pacing::EachStep
                                                     : Pacing::Original;

            for (const std::string& h : hzList)
            {
                for (const std::string& wy : wayList)
                {
                    const SmoothWay way = wy == "interpolate" ? SmoothWay::Interpolate
                                          : wy == "predict"   ? SmoothWay::Predict
                                                              : SmoothWay::Off;

                    for (const std::string& e : easeList)
                    {
                        if (way != SmoothWay::Predict && e != easeList.front())
                        {
                            continue;
                        }

                        Config config;

                        config.perStep = perStep == 0 ? 1 : perStep;
                        config.pacing = pacing;
                        config.hz = static_cast<uint32_t>(std::stoi(h));
                        config.way = way;

                        if (e == "step")
                        {
                            config.easeMs = -1.0;
                        }
                        else if (e.size() > 2 && e.substr(e.size() - 2) == "ms")
                        {
                            config.easeMs = std::stod(e.substr(0, e.size() - 2));
                        }
                        else
                        {
                            config.easeRefreshes = static_cast<uint32_t>(std::stoi(e));
                        }

                        Results r;

                        runConfig(flight, world, config, tables->frameLevels, tables->fastTimeStep, screen, fromS, toS,
                                  r);
                        std::printf("%-5s %-9s %-4u %-11s %-5s %6.1f %6.1f | %6.3f %6.2f %6.3f %6.2f | %6.3f %6.3f "
                                    "%6.2f %6.2f | %6.1f %6.1f | %6.2f %6.2f %6.2f %6.2f %6.2f\n",
                                    w.c_str(), pacingName(pacing), config.hz, wayName(way),
                                    way == SmoothWay::Predict ? e.c_str() : "-", r.behindMs.mean(), r.behindMs.max(),
                                    r.jumpM.mean(), r.jumpM.max(), r.jumpDeg.max(), r.jumpPx.max(), r.turnErrDeg.rms(),
                                    r.turnDeg.mean(), r.horizonErrPx.rms(), r.horizonPx.mean(), r.latencyBestMs.mean(),
                                    r.latencyMeanMs.mean(), r.pairNowPx.mean(), r.pairNowPx.quantile(0.95),
                                    r.pairDrawnPx.mean(), r.pairNowM.mean(), r.pairDrawnM.mean());

                        if (hitchUs != 0)
                        {
                            std::printf("      after the hitch of %.0f ms: the picture's moment %.1f ms ahead at most, "
                                        "%.1f ms behind at most, standing at %u refreshes\n",
                                        hitchUs / 1000.0, r.hitchAheadMs, -r.hitchBehindMs, r.hitchStanding);
                        }

                        std::fflush(stdout);
                    }
                }
            }
        }
    }

    return 0;
}
