// The modern picture's smooth motion (.claude/docs/render-modern.md "Smooth motion"): the snapshots of the latest
// simulation steps kept, their objects paired by id, and at each refresh every object's pose and the camera made for
// the picture's moment, by one of three ways: off (the latest frame as it is, as the classic modes), interpolation
// (a step behind, and the frames' spacing, between the steps kept) or prediction (ahead of the latest step by speed
// and turn, its correction eased in when the next step comes). The camera is composed from its subject's smoothed
// pose and the view's camera relative to it; the outside view's turned to the mouse's look shown at the refresh. The
// step's length is the snapshots' (the simulation's rates), never assumed. Portable, no GL.
#pragma once

#include "scene/FrameSnapshot.h"
#include "scene/OutsideLook.h"
#include "scene/PoseSmoothing.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace reborn::render::modern
{

enum class SmoothWay : uint8_t
{
    Off,
    Interpolate,
    Predict,
};

// What a refresh's smooth motion did: the frame times' and step 8's measurements.
struct SmoothReport
{
    SmoothWay way = SmoothWay::Off;
    bool smoothed = false; // the poses made for the moment (false: the snapshot's own, drawn as they are)
    bool newStep = false;  // the first refresh after a new step came
    uint16_t speed = 1;    // the clock's (0 stopped)
    double momentUs = 0.0; // the picture's moment (µs of the flight's day): the latest frame's time and since
    double drawnUs = 0.0;  // the moment the poses drawn stand for
    double newestUs = 0.0; // the latest step's moment
    double reachUs = 0.0;  // interpolation's delay, prediction's farthest (a step and the steps' lateness)
    // Prediction's correction when a step came (0 otherwise): of the camera's subject, in world units and degrees,
    // and the largest of any object's (world units), and how many objects moved by one.
    double subjectJumpUnits = 0.0;
    double subjectJumpDegrees = 0.0;
    double largestJumpUnits = 0.0;
    uint32_t corrected = 0;

    // How far the state drawn is behind the picture's moment, in the wall clock's µs (the simulation's time over the
    // speed): off up to a step and the frames' spacing, interpolation its delay, prediction none while the steps
    // come in time.
    double behindUs() const
    {
        return (momentUs - drawnUs) / (speed > 1 ? speed : 1);
    }
};

class SmoothMotion
{
public:
    static constexpr size_t kMaxObjects = scene::FrameSnapshot::kMaxObjects;
    // The steps kept: interpolation's moment lies up to a step and the frames' spacing before the latest.
    static constexpr size_t kKeptSteps = 4;
    // Prediction's correction eased away over a step's length of the picture's moment (the default: the same time
    // at every refresh rate), over a time (setEaseUs), or over so many refreshes (setEaseRefreshes).
    static constexpr uint32_t kEaseRefreshes = 4;
    // Two kept steps farther apart than so many steps: a jump of the clock (the latest drawn at once). A frame runs a
    // step or two at the normal speed, a few more with the time sped up (Ctrl+A).
    static constexpr uint32_t kMostStepsApart = 64;
    // The picture's moment moved more than so many steps from the last refresh's: taken as it is (a clock set anew).
    static constexpr uint32_t kClockJumpSteps = 4;
    // The steps' lateness: how long after its moment a step's state came (the frame's time past the step's), the
    // largest of so many latest steps. While it stays within kAlignedLagUs (the frames on the steps' moments, the
    // window's pacing by the steps) it is the bound; else the frames' spacing (the largest advance of so many latest
    // frames) is, as a step comes at the latest a frame after its moment. The bound is taken at once when it grows,
    // followed down slowly (kLagFall of the picture's time) when it falls, so the delay it sets stays even.
    static constexpr size_t kStepLags = 16;
    static constexpr size_t kFrameSpans = 16;
    static constexpr double kAlignedLagUs = 2000.0;
    static constexpr double kLagFall = 0.01;

    SmoothMotion() = default;
    SmoothMotion(const SmoothMotion&) = delete;
    SmoothMotion& operator=(const SmoothMotion&) = delete;

    void setWay(SmoothWay way)
    {
        way_ = way;
    }

    SmoothWay way() const
    {
        return way_;
    }

    void setEaseRefreshes(uint32_t refreshes)
    {
        ease_ = refreshes;
        easeUs_ = 0.0;
    }

    // The correction eased away over a time of the picture's moment (µs; 0 or less: a step's length).
    void setEaseUs(double us)
    {
        easeUs_ = us > 0.0 ? us : kEaseStep;
    }

    // The window's hand-over: the snapshot of each simulation frame as it ran. A new step's is kept beside the latest
    // ones (all dropped when the clock jumped); a frame without a step replaces the latest (its view, camera and
    // palette).
    void takeFrame(const scene::FrameSnapshot& snapshot);
    // Forget the frames handed over (a new flight).
    void clear();

    // The look over the outside view shown at the next refreshes (the mouse's and touch's, eased; scene.md "The
    // outside view by the mouse and touch"): the outside view's camera turned from the look it was placed with to
    // this one, its eye kept above the floor it was placed with. None by default (the placed camera as it is). `lag`:
    // how far the camera shown is behind the view's own (the numpad's steps followed, scene::OutsideFollow).
    void setOutsideLook(const scene::OutsideLook& look, const scene::OutsideLag& lag = scene::OutsideLag{})
    {
        outsideLook_ = look;
        outsideLag_ = lag;
    }

    // A refresh's poses for the snapshot drawn, `sinceFrameUs` of the loop's clock after its frame's moment. Smoothed
    // when the way is not off and the snapshot is the latest handed over; else the snapshot's own poses.
    void refresh(const scene::FrameSnapshot& latest, int64_t sinceFrameUs);

    // The view's camera for the moment: the snapshot's rectangle and corners, its pose rounded to the simulation's
    // integers (for what is computed as the original's, the sky's elevations), and the same pose exactly (its axes
    // the camera's right, down and ahead).
    const scene::ViewCamera& camera() const
    {
        return camera_;
    }

    const scene::smooth::SmoothPose& cameraPose() const
    {
        return cameraPose_;
    }

    // The camera's pose is made for the refresh (smoothed, or turned to the outside look) and not the snapshot's own:
    // the renderer refines its camera with cameraPose().
    bool cameraMade() const
    {
        return report_.smoothed || lookTurned_;
    }

    // A camera that turns with its subject (a mirror's: CameraSubject::turnsWithIt) at the moment: its eye and look in
    // the subject's pose of the moment. false when the poses are not smoothed or the subject is not among them (the
    // camera's own pose stands).
    bool subjectCamera(const scene::FrameSnapshot& snapshot, const scene::CameraSubject& subject,
                       scene::smooth::SmoothPose& out) const;

    // The pose of the snapshot's object i at the moment (its drawn pose when not smoothed).
    const scene::smooth::SmoothPose& object(size_t i) const
    {
        return poses_[i];
    }

    size_t objectCount() const
    {
        return poseCount_;
    }

    // The moment the poses stand for in steps and 1/65536 of a step (the scene's turning and blinking slots:
    // scene::SceneSlots::set).
    uint32_t momentSteps() const
    {
        return momentSteps_;
    }

    uint16_t momentFraction() const
    {
        return momentFraction_;
    }

    // The time of day of the step the moment lies in.
    const sim::TimeOfDayState& timeOfDay() const
    {
        return timeOfDay_;
    }

    const SmoothReport& report() const
    {
        return report_;
    }

private:
    // A kept step, `back` steps kept before the latest (0 the latest).
    size_t entry(size_t back) const
    {
        return (newest_ + kKeptSteps - back) % kKeptSteps;
    }

    void keepSteps(const scene::FrameSnapshot& snapshot, size_t slot);
    void pair(size_t slot);
    // The latest's object i in the step kept `back` before: its index there, or kMaxObjects.
    size_t indexBack(size_t i, size_t back) const;
    double lateBoundUs() const;
    void followLag(double momentUs);
    void unsmoothed(const scene::FrameSnapshot& snapshot);
    void interpolate(double momentUs, double stepUs);
    void predict(double momentUs, double stepUs, bool newStep);
    void composeCamera(const scene::FrameSnapshot& snapshot);
    void lagCamera(const scene::CameraSubject& subject, scene::smooth::Vec3d& offset,
                   scene::smooth::Axes3d& look) const;
    void turnToLook(const scene::FrameSnapshot& snapshot);

    SmoothWay way_ = SmoothWay::Off;
    static constexpr double kEaseStep = -1.0;
    uint32_t ease_ = kEaseRefreshes;
    double easeUs_ = kEaseStep; // > 0 a time, kEaseStep a step's length, 0 by refreshes

    // The latest steps' frames and their objects as step poses; each one's objects paired with the one before.
    std::array<scene::FrameSnapshot, kKeptSteps> frames_;
    std::array<std::array<scene::smooth::StepPose, kMaxObjects>, kKeptSteps> steps_;
    std::array<std::array<uint16_t, kMaxObjects>, kKeptSteps> paired_{}; // index + 1 in the step before, 0 none
    size_t newest_ = 0;
    size_t kept_ = 0;                          // steps kept, the latest among them
    uint64_t generation_ = 0;                  // new steps handed over
    std::array<double, kStepLags> stepLags_{}; // the latest steps' lateness (µs of the simulation's time)
    size_t stepLagNext_ = 0;
    std::array<double, kFrameSpans> frameSpans_{}; // the latest frames' advances (µs of the simulation's time)
    size_t frameSpanNext_ = 0;
    int64_t lastFrameMs_ = 0;
    double lagUs_ = 0.0; // the lateness the reach uses (followLag)

    // The refreshes.
    scene::smooth::PictureClock clock_;
    uint64_t seenGeneration_ = 0;
    double lastMomentUs_ = 0.0;
    double lastDrawnUs_ = 0.0;
    bool shownValid_ = false;
    std::array<scene::smooth::SmoothPose, kMaxObjects> shown_; // the last refresh's poses, by the latest's index
    std::array<uint16_t, kMaxObjects> shownIds_{};
    size_t shownCount_ = 0;
    std::array<scene::smooth::Correction, kMaxObjects> corrections_;
    double correctedAtUs_ = 0.0; // the picture's moment the corrections were made at

    std::array<scene::smooth::SmoothPose, kMaxObjects> poses_;
    size_t poseCount_ = 0;
    scene::ViewCamera camera_{};
    scene::smooth::SmoothPose cameraPose_{};
    scene::OutsideLook outsideLook_{};
    scene::OutsideLag outsideLag_{};
    bool lookTurned_ = false;
    // The two steps kept (back from the latest) a lagging camera is drawn between, and where between them (the chase
    // view's; no step: the latest's as it is).
    size_t lagOlder_ = 0;
    size_t lagNewer_ = 0;
    double lagShare_ = 1.0;
    uint32_t momentSteps_ = 0;
    uint16_t momentFraction_ = 0;
    sim::TimeOfDayState timeOfDay_{};
    SmoothReport report_{};
};

} // namespace reborn::render::modern
