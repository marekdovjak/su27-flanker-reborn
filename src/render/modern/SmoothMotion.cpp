#include "render/modern/SmoothMotion.h"

namespace reborn::render::modern
{

namespace sm = scene::smooth;

namespace
{
constexpr double kOne14 = 16384.0;
constexpr double kDegreesPerRadian = 57.29577951308232;

int32_t roundToInt32(double v)
{
    const double r = v < 0.0 ? v - 0.5 : v + 0.5;

    if (r >= 2147483647.0)
    {
        return 2147483647;
    }

    if (r <= -2147483648.0)
    {
        return -2147483647 - 1;
    }

    return static_cast<int32_t>(r);
}

int16_t roundAxis(double v)
{
    const int32_t r = roundToInt32(v * kOne14);

    return static_cast<int16_t>(r > 32767 ? 32767 : r < -32768 ? -32768 : r);
}

sm::Axes3d axesOf(const core::fixed::Axes& axes)
{
    sm::Axes3d out{};

    for (size_t k = 0; k < 3; ++k)
    {
        const core::fixed::Vector3s& a = axes.axis[k];

        out[k] = sm::Vec3d{a.x / kOne14, a.y / kOne14, a.z / kOne14};
    }

    return out;
}

sm::Vec3d positionOf(const core::fixed::Vector3i& p)
{
    return {static_cast<double>(p.x), static_cast<double>(p.y), static_cast<double>(p.z)};
}

// A pose as drawn without smoothing: its integers and axes.
sm::SmoothPose exactOf(const core::fixed::Pose& pose)
{
    sm::SmoothPose out;

    out.position = positionOf(pose.position);
    out.axes = axesOf(pose.axes);

    if (!sm::quatFromAxes(out.axes, out.orientation))
    {
        out.orientation = sm::Quat{};
    }

    return out;
}

double clampTo(double v, double low, double high)
{
    return v < low ? low : v > high ? high : v;
}
} // namespace

void SmoothMotion::clear()
{
    kept_ = 0;
    shownValid_ = false;
    stepLags_ = {};
    frameSpans_ = {};
    lagUs_ = 0.0;
    clock_.reset();
}

void SmoothMotion::keepSteps(const scene::FrameSnapshot& snapshot, size_t slot)
{
    frames_[slot] = snapshot;

    for (size_t i = 0; i < snapshot.objectCount; ++i)
    {
        const scene::DrawnObject& object = snapshot.objects[i];

        steps_[slot][i] = sm::stepPose(object.pose, object.velocity);
    }
}

void SmoothMotion::pair(size_t slot)
{
    const scene::FrameSnapshot& later = frames_[slot];
    const scene::FrameSnapshot& earlier = frames_[(slot + kKeptSteps - 1) % kKeptSteps];
    const bool haveEarlier = kept_ >= 2;

    for (size_t i = 0; i < later.objectCount; ++i)
    {
        uint16_t& paired = paired_[slot][i];

        paired = 0;

        if (!haveEarlier)
        {
            continue;
        }

        const uint16_t id = later.objects[i].id;

        // Mostly in the same place of the list; else searched.
        if (i < earlier.objectCount && earlier.objects[i].id == id)
        {
            paired = static_cast<uint16_t>(i + 1);
            continue;
        }

        for (size_t j = 0; j < earlier.objectCount; ++j)
        {
            if (earlier.objects[j].id == id)
            {
                paired = static_cast<uint16_t>(j + 1);
                break;
            }
        }
    }
}

size_t SmoothMotion::indexBack(size_t i, size_t back) const
{
    size_t index = i;

    for (size_t b = 0; b < back; ++b)
    {
        const uint16_t paired = paired_[entry(b)][index];

        if (paired == 0)
        {
            return kMaxObjects;
        }

        index = paired - 1u;
    }

    return index;
}

double SmoothMotion::lateBoundUs() const
{
    double lag = 0.0;

    for (const double l : stepLags_)
    {
        lag = l > lag ? l : lag;
    }

    if (lag <= kAlignedLagUs)
    {
        return lag;
    }

    double span = 0.0;

    for (const double s : frameSpans_)
    {
        span = s > span ? s : span;
    }

    return span > lag ? span : lag;
}

void SmoothMotion::followLag(double momentUs)
{
    const double latest = lateBoundUs();

    if (latest >= lagUs_)
    {
        lagUs_ = latest;
        return;
    }

    const double passed = momentUs > lastMomentUs_ ? momentUs - lastMomentUs_ : 0.0;
    const double fallen = lagUs_ - kLagFall * passed;

    lagUs_ = fallen > latest ? fallen : latest;
}

void SmoothMotion::takeFrame(const scene::FrameSnapshot& snapshot)
{
    const double stepUs = scene::stepLengthUs(snapshot);

    // The frames' spacing: each frame's advance of the simulation's time.
    if (kept_ > 0)
    {
        const double advanceUs = static_cast<double>(snapshot.timeMs - lastFrameMs_) * 1000.0;

        if (advanceUs > 0.0 && advanceUs <= kMostStepsApart * stepUs)
        {
            frameSpans_[frameSpanNext_] = advanceUs;
            frameSpanNext_ = (frameSpanNext_ + 1) % kFrameSpans;
        }
    }

    lastFrameMs_ = snapshot.timeMs;

    const scene::FrameSnapshot& newest = frames_[newest_];

    if (kept_ > 0 && snapshot.stepClock == newest.stepClock)
    {
        // No new step: the same state, the view and the palette the frame's.
        keepSteps(snapshot, newest_);
        pair(newest_);

        return;
    }

    const bool steppedOn = kept_ > 0 && snapshot.stepClock > newest.stepClock &&
                           snapshot.stepClock - newest.stepClock <= kMostStepsApart &&
                           snapshot.stepsPerSecond == newest.stepsPerSecond;

    if (!steppedOn)
    {
        // The first, or the clock jumped: nothing before it.
        kept_ = 0;
        stepLags_ = {};
        frameSpans_ = {};
        lagUs_ = 0.0;
        shownValid_ = false;
    }
    else if (seenGeneration_ != generation_)
    {
        // The poses shown are the last step's only when a refresh drew it (not while classic flat was shown).
        shownValid_ = false;
    }

    newest_ = (newest_ + 1) % kKeptSteps;
    kept_ = kept_ < kKeptSteps ? kept_ + 1 : kKeptSteps;
    keepSteps(snapshot, newest_);
    pair(newest_);
    ++generation_;

    // The step's lateness: the frame's time past the step's moment (a step's state is known only from then on).
    const double lagUs = static_cast<double>(snapshot.timeMs) * 1000.0 - scene::stepTimeUs(snapshot);

    if (lagUs >= 0.0 && lagUs <= kMostStepsApart * stepUs)
    {
        stepLags_[stepLagNext_] = lagUs;
        stepLagNext_ = (stepLagNext_ + 1) % kStepLags;
    }
}

void SmoothMotion::unsmoothed(const scene::FrameSnapshot& snapshot)
{
    poseCount_ = snapshot.objectCount;

    for (size_t i = 0; i < snapshot.objectCount; ++i)
    {
        poses_[i] = exactOf(snapshot.objects[i].drawn);
    }

    camera_ = snapshot.camera;
    cameraPose_ = exactOf(snapshot.camera.pose);
    momentSteps_ = static_cast<uint32_t>(snapshot.timeSteps);
    momentFraction_ = 0;
    timeOfDay_ = snapshot.timeOfDay;
}

void SmoothMotion::refresh(const scene::FrameSnapshot& latest, int64_t sinceFrameUs)
{
    report_ = SmoothReport{};
    report_.way = way_;
    report_.speed = latest.speed;

    const double stepUs = scene::stepLengthUs(latest);

    report_.newestUs = scene::stepTimeUs(latest);

    const double estimateUs =
        static_cast<double>(latest.timeMs) * 1000.0 + static_cast<double>(sinceFrameUs) * latest.speed;
    const double momentUs = clock_.moment(estimateUs, kClockJumpSteps * stepUs);

    report_.momentUs = momentUs;
    report_.drawnUs = report_.newestUs;

    const scene::FrameSnapshot& newest = frames_[newest_];
    const bool kept = kept_ > 0 && latest.picture == newest.picture && latest.step == newest.step &&
                      latest.stepClock == newest.stepClock;

    lookTurned_ = false;

    if (way_ == SmoothWay::Off || !kept)
    {
        unsmoothed(latest);
        turnToLook(latest);
        shownValid_ = false;
        lastMomentUs_ = momentUs;

        return;
    }

    report_.smoothed = true;
    followLag(momentUs);

    const bool newStep = seenGeneration_ != generation_;

    seenGeneration_ = generation_;
    report_.newStep = newStep;
    poseCount_ = newest.objectCount;
    timeOfDay_ = newest.timeOfDay;
    lagOlder_ = lagNewer_ = 0;
    lagShare_ = 1.0;

    if (way_ == SmoothWay::Interpolate)
    {
        interpolate(momentUs, stepUs);
    }
    else
    {
        predict(momentUs, stepUs, newStep);
    }

    // The moment the poses stand for, in steps.
    const double momentSteps = report_.drawnUs / stepUs;

    momentSteps_ = static_cast<uint32_t>(momentSteps);
    momentFraction_ = static_cast<uint16_t>((momentSteps - static_cast<double>(momentSteps_)) * 65536.0);
    composeCamera(newest);
    turnToLook(newest);

    // Kept for the next step's correction.
    shownCount_ = newest.objectCount;

    for (size_t i = 0; i < newest.objectCount; ++i)
    {
        shown_[i] = poses_[i];
        shownIds_[i] = newest.objects[i].id;
    }

    shownValid_ = true;
    lastMomentUs_ = momentUs;
    lastDrawnUs_ = report_.drawnUs;
}

void SmoothMotion::interpolate(double momentUs, double stepUs)
{
    // A step behind and the steps' lateness (a step is known only from the frame after its moment), so the moment
    // always lies between two steps kept; never back from the last refresh's (held instead).
    const double reachUs = stepUs + lagUs_;

    report_.reachUs = reachUs;

    const double newestUs = report_.newestUs;
    double at = momentUs - reachUs;

    if (shownValid_ && at < lastDrawnUs_ && lastDrawnUs_ <= newestUs)
    {
        at = lastDrawnUs_;
    }

    const scene::FrameSnapshot& newest = frames_[newest_];
    const std::array<sm::StepPose, kMaxObjects>& newestSteps = steps_[newest_];

    if (kept_ < 2 || !(at < newestUs))
    {
        for (size_t i = 0; i < newest.objectCount; ++i)
        {
            poses_[i] = sm::exactPose(newestSteps[i]);
        }

        return;
    }

    // The two steps around the moment (the oldest kept when it lies before them all).
    size_t back = 1;

    while (back + 1 < kept_ && scene::stepTimeUs(frames_[entry(back)]) > at)
    {
        ++back;
    }

    const scene::FrameSnapshot& older = frames_[entry(back)];
    const scene::FrameSnapshot& newer = frames_[entry(back - 1)];
    const double olderUs = scene::stepTimeUs(older);
    const double newerUs = scene::stepTimeUs(newer);
    const double t = newerUs > olderUs ? clampTo((at - olderUs) / (newerUs - olderUs), 0.0, 1.0) : 1.0;

    report_.drawnUs = olderUs + t * (newerUs - olderUs);
    lagOlder_ = back;
    lagNewer_ = back - 1;
    lagShare_ = t;

    if (t < 1.0)
    {
        timeOfDay_ = older.timeOfDay;
    }

    const double stepsApart = static_cast<double>(newer.stepClock - older.stepClock);

    for (size_t i = 0; i < newest.objectCount; ++i)
    {
        const size_t a = indexBack(i, back);
        const size_t b = indexBack(i, back - 1);

        poses_[i] = a == kMaxObjects || b == kMaxObjects
                        ? sm::exactPose(newestSteps[i])
                        : sm::interpolate(steps_[entry(back)][a], steps_[entry(back - 1)][b], stepsApart, t);
    }
}

void SmoothMotion::predict(double momentUs, double stepUs, bool newStep)
{
    // Ahead of the latest step by at most a step and the steps' lateness (the next step comes with the frame after
    // its moment).
    const double reachUs = stepUs + lagUs_;

    report_.reachUs = reachUs;

    const double newestUs = report_.newestUs;
    const double aheadUs = clampTo(momentUs - newestUs, 0.0, reachUs);
    const double ahead = aheadUs / stepUs;

    report_.drawnUs = newestUs + aheadUs;

    const scene::FrameSnapshot& newest = frames_[newest_];
    const bool haveBefore = kept_ >= 2;
    const scene::FrameSnapshot& before = frames_[entry(1)];
    const double stepsApart = haveBefore ? static_cast<double>(newest.stepClock - before.stepClock) : 0.0;

    if (stepsApart > 0.0)
    {
        // A lagging camera a step behind: from the step before to the latest while its poses go on to the next.
        lagOlder_ = 1;
        lagShare_ = clampTo(ahead, 0.0, 1.0);
    }

    // The moment the poses shown at the last refresh stood for, from the latest step (back to the step before it:
    // several steps can come between two refreshes).
    const double lastAhead = clampTo((lastDrawnUs_ - newestUs) / stepUs, -stepsApart, reachUs / stepUs);
    const bool correct = newStep && shownValid_ && haveBefore;

    if (newStep)
    {
        correctedAtUs_ = lastMomentUs_; // the shown poses' refresh: this one already takes its share off
    }

    const double easeUs = easeUs_ == kEaseStep ? stepUs : easeUs_;
    const double easeShare = easeUs > 0.0 ? 1.0 - (momentUs - correctedAtUs_) / easeUs : 0.0;

    for (size_t i = 0; i < newest.objectCount; ++i)
    {
        const uint16_t j = haveBefore ? paired_[newest_][i] : uint16_t{0};
        const sm::StepPose* from = j == 0 ? nullptr : &steps_[entry(1)][j - 1u];
        const double apart = j == 0 ? 0.0 : stepsApart;
        const sm::SmoothPose predicted = sm::predict(from, steps_[newest_][i], apart, ahead);

        if (newStep)
        {
            corrections_[i] = sm::Correction{};

            // A correction only of a pose that was predicted from two steps: an object's first step after it came
            // (a start, a jump of the clock, an object new) was shown by one step's speed alone (an aircraft just
            // placed has none yet): the new step is taken at once.
            const bool predictedFromTwo = j != 0 && paired_[entry(1)][j - 1u] != 0;

            if (correct && predictedFromTwo && j - 1u < shownCount_ && shownIds_[j - 1u] == newest.objects[i].id)
            {
                // What the new step moved the pose shown at the last refresh by, eased away.
                const sm::SmoothPose atLastMoment = sm::predict(from, steps_[newest_][i], apart, lastAhead);

                corrections_[i] = sm::correctionFrom(shown_[j - 1u], atLastMoment, ease_);

                const double units = sm::length(corrections_[i].position);
                const double degrees = sm::turnAngle(corrections_[i].orientation) * kDegreesPerRadian;

                report_.largestJumpUnits = units > report_.largestJumpUnits ? units : report_.largestJumpUnits;

                if (units > 1e-6 || degrees > 1e-9)
                {
                    ++report_.corrected;
                }

                if (newest.objects[i].id == newest.camera.subject.id)
                {
                    report_.subjectJumpUnits = units;
                    report_.subjectJumpDegrees = degrees;
                }
            }
        }

        poses_[i] = easeUs > 0.0 ? sm::applyCorrectionShare(predicted, corrections_[i], easeShare)
                                 : sm::applyCorrection(predicted, corrections_[i]);
    }
}

void SmoothMotion::lagCamera(const scene::CameraSubject& subject, sm::Vec3d& offset, sm::Axes3d& look) const
{
    const auto subjectAt = [&](size_t back) -> const scene::CameraSubject*
    {
        const scene::CameraSubject& s = frames_[entry(back)].camera.subject;

        return s.lags && s.id == subject.id ? &s : nullptr;
    };

    const scene::CameraSubject* from = subjectAt(lagOlder_);
    const scene::CameraSubject* to = subjectAt(lagNewer_);
    sm::Quat a;
    sm::Quat b;

    if (from == nullptr || to == nullptr || !sm::quatFromAxes(axesOf(from->look), a) ||
        !sm::quatFromAxes(axesOf(to->look), b))
    {
        return;
    }

    const sm::Vec3d before = positionOf(from->offset);
    const sm::Vec3d after = positionOf(to->offset);

    offset = before + lagShare_ * (after - before);
    look = sm::axesFromQuat(sm::slerp(a, b, lagShare_));
}

void SmoothMotion::composeCamera(const scene::FrameSnapshot& snapshot)
{
    camera_ = snapshot.camera;
    cameraPose_ = exactOf(snapshot.camera.pose);

    const scene::CameraSubject& subject = snapshot.camera.subject;

    if (subject.id == 0 || !snapshot.viewDrawn)
    {
        return;
    }

    size_t index = snapshot.objectCount;

    for (size_t i = 0; i < snapshot.objectCount; ++i)
    {
        if (snapshot.objects[i].id == subject.id)
        {
            index = i;
            break;
        }
    }

    if (index == snapshot.objectCount)
    {
        return;
    }

    const sm::SmoothPose& s = poses_[index];
    sm::Vec3d offset = positionOf(subject.offset);
    sm::Axes3d look = axesOf(subject.look);

    if (subject.lags)
    {
        lagCamera(subject, offset, look);
    }

    if (subject.watches)
    {
        // The tower: the eye at its place, or the way to the subject shortened by its halvings, looking at the
        // subject as it moves between the steps, the world's down the camera's.
        const sm::Vec3d from = positionOf(subject.place);
        double left = 1.0;

        for (int16_t i = 0; i < subject.nearer; ++i)
        {
            left *= 0.5;
        }

        const sm::Vec3d eye = from + (1.0 - left) * (s.position - from);
        const sm::Vec3d ahead = s.position - eye;
        const double aheadLength = sm::length(ahead);
        const sm::Vec3d down{0.0, -1.0, 0.0};

        if (aheadLength > 0.0)
        {
            const sm::Vec3d forward = (1.0 / aheadLength) * ahead;
            const sm::Vec3d square = down - sm::dot(down, forward) * forward;
            const double squareLength = sm::length(square);

            if (squareLength > 0.0)
            {
                look[2] = forward;
                look[1] = (1.0 / squareLength) * square;
                look[0] = sm::cross(look[1], look[2]);
            }
        }

        offset = eye - s.position;
    }

    if (subject.turnsWithIt)
    {
        // The eye and the look in the subject's axes.
        cameraPose_.position = s.position + offset.x * s.axes[0] + offset.y * s.axes[1] + offset.z * s.axes[2];

        for (size_t k = 0; k < 3; ++k)
        {
            cameraPose_.axes[k] = look[k].x * s.axes[0] + look[k].y * s.axes[1] + look[k].z * s.axes[2];
        }
    }
    else
    {
        cameraPose_.position = s.position + offset;
        cameraPose_.axes = look;
    }

    if (!sm::quatFromAxes(cameraPose_.axes, cameraPose_.orientation))
    {
        cameraPose_.orientation = sm::Quat{};
    }

    camera_.pose.position =
        core::fixed::Vector3i{roundToInt32(cameraPose_.position.x), roundToInt32(cameraPose_.position.y),
                              roundToInt32(cameraPose_.position.z)};

    for (size_t k = 0; k < 3; ++k)
    {
        camera_.pose.axes.axis[k] = core::fixed::Vector3s{
            roundAxis(cameraPose_.axes[k].x), roundAxis(cameraPose_.axes[k].y), roundAxis(cameraPose_.axes[k].z)};
    }
}

bool SmoothMotion::subjectCamera(const scene::FrameSnapshot& snapshot, const scene::CameraSubject& subject,
                                 sm::SmoothPose& out) const
{
    if (!report_.smoothed || subject.id == 0 || !subject.turnsWithIt)
    {
        return false;
    }

    for (size_t i = 0; i < snapshot.objectCount && i < poseCount_; ++i)
    {
        if (snapshot.objects[i].id != subject.id)
        {
            continue;
        }

        const sm::SmoothPose& s = poses_[i];
        const sm::Vec3d offset = positionOf(subject.offset);
        const sm::Axes3d look = axesOf(subject.look);

        out.position = s.position + offset.x * s.axes[0] + offset.y * s.axes[1] + offset.z * s.axes[2];

        for (size_t k = 0; k < 3; ++k)
        {
            out.axes[k] = look[k].x * s.axes[0] + look[k].y * s.axes[1] + look[k].z * s.axes[2];
        }

        if (!sm::quatFromAxes(out.axes, out.orientation))
        {
            out.orientation = sm::Quat{};
        }

        return true;
    }

    return false;
}

void SmoothMotion::turnToLook(const scene::FrameSnapshot& snapshot)
{
    const scene::OutsidePlacement& placed = snapshot.camera.outside;

    if (!snapshot.viewDrawn || snapshot.view == scene::ViewKind::Cockpit || !placed.placed)
    {
        return;
    }

    const scene::CameraSubject& subject = snapshot.camera.subject;
    size_t index = snapshot.objectCount;

    for (size_t i = 0; i < snapshot.objectCount && i < poseCount_; ++i)
    {
        if (snapshot.objects[i].id == subject.id)
        {
            index = i;
            break;
        }
    }

    // An object that left the world is still looked at where it was (it has no number and is not in the list): its
    // place the one the views placed the camera from. Without this the camera would turn only at the simulation's
    // frames.
    const bool gone = subject.id == 0 || index == snapshot.objectCount;
    const sm::Vec3d at = gone ? cameraPose_.position - positionOf(subject.offset) : poses_[index].position;
    sm::Vec3d offset = cameraPose_.position - at;
    sm::Axes3d axes = cameraPose_.axes;

    // The lag's shift from the subject's axes into the world's (one gone has none: its shift as placed).
    scene::OutsideLag lag = outsideLag_;

    if (gone)
    {
        lag.shift = sm::Vec3d{};
    }
    else
    {
        const sm::Axes3d& own = poses_[index].axes;

        lag.shift = lag.shift.x * own[0] + lag.shift.y * own[1] + lag.shift.z * own[2];
    }

    if (!scene::turnOutsideCamera(placed, outsideLook_, at.y, offset, axes, lag))
    {
        return;
    }

    lookTurned_ = true;
    cameraPose_.position = at + offset;
    cameraPose_.axes = axes;

    if (!sm::quatFromAxes(cameraPose_.axes, cameraPose_.orientation))
    {
        cameraPose_.orientation = sm::Quat{};
    }

    camera_.pose.position =
        core::fixed::Vector3i{roundToInt32(cameraPose_.position.x), roundToInt32(cameraPose_.position.y),
                              roundToInt32(cameraPose_.position.z)};

    for (size_t k = 0; k < 3; ++k)
    {
        camera_.pose.axes.axis[k] = core::fixed::Vector3s{
            roundAxis(cameraPose_.axes[k].x), roundAxis(cameraPose_.axes[k].y), roundAxis(cameraPose_.axes[k].z)};
    }
}

} // namespace reborn::render::modern
