// The smooth motion's math (.claude/docs/render-modern.md "Smooth motion"): an object's poses at the simulation's
// steps made continuous for a picture between or after them. Positions in doubles of world units (the simulation's
// integers held exactly), orientations as unit quaternions. Interpolation: between two steps, positions along a
// Hermite curve by the steps' speeds, orientations by the shortest turn (slerp); exact at the steps' own times.
// Prediction: ahead of the latest step by its speed and the turn of the last two steps, a constant motion exactly;
// its correction when the next step comes eased away over a few refreshes. The picture's clock: the moment a refresh
// draws, never going back. Portable: no <cmath>, its own square root and trigonometry in doubles.
#pragma once

#include "core/Pose.h"
#include "core/Types.h"

#include <array>
#include <cstdint>

namespace reborn::scene::smooth
{

struct Vec3d
{
    double x = 0.0;
    double y = 0.0;
    double z = 0.0;
};

inline Vec3d operator+(const Vec3d& a, const Vec3d& b)
{
    return {a.x + b.x, a.y + b.y, a.z + b.z};
}

inline Vec3d operator-(const Vec3d& a, const Vec3d& b)
{
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}

inline Vec3d operator*(double s, const Vec3d& v)
{
    return {s * v.x, s * v.y, s * v.z};
}

inline double dot(const Vec3d& a, const Vec3d& b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

inline Vec3d cross(const Vec3d& a, const Vec3d& b)
{
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

// Rows: where each of a body's axes points (as core's poses keep them).
using Axes3d = std::array<Vec3d, 3>;

// A unit quaternion: the turn from a body's axes to the world's (v_world = q v_body q*).
struct Quat
{
    double w = 1.0;
    double x = 0.0;
    double y = 0.0;
    double z = 0.0;
};

// ---- The math without <cmath> ----

double squareRoot(double value);
double length(const Vec3d& v);
// sin and cos of an angle in radians (any).
void sineCosine(double radians, double& sine, double& cosine);
// The angle of (x, y) in radians, -pi..pi.
double arcTangent2(double y, double x);

// ---- Quaternions ----

Quat multiply(const Quat& a, const Quat& b);
Quat conjugate(const Quat& q);
Quat normalised(const Quat& q);
// The quaternion of a body's axes (made square first); false for axes that do not turn a right-handed frame (no
// length, a mirror).
bool quatFromAxes(const Axes3d& axes, Quat& out);
Axes3d axesFromQuat(const Quat& q);
// The turn of `q` in radians (0..pi, the shortest).
double turnAngle(const Quat& q);
// The shortest turn from a to b, `t` of the way (t outside 0..1 goes on along it).
Quat slerp(const Quat& a, const Quat& b, double t);
// The turn `q` taken `t` times (the shortest way; t may be negative).
Quat power(const Quat& q, double t);

// ---- Poses ----

// An object at a step: its position, axes and orientation, and its velocity (world units a step).
struct StepPose
{
    Vec3d position;
    Axes3d axes{};
    Quat orientation;
    bool turns = false; // the axes give a quaternion (else the orientation is not moved between steps)
    Vec3d velocity;
};

// The simulation's pose (1.14 axes, integer position) and velocity (units a step) as a step's pose.
StepPose stepPose(const core::fixed::Pose& pose, const core::fixed::Vector3s& velocity);

// A pose drawn: position (world units), axes (rows) and their quaternion.
struct SmoothPose
{
    Vec3d position;
    Axes3d axes{};
    Quat orientation;
};

// The step's own pose: its integers and axes exactly.
SmoothPose exactPose(const StepPose& step);

// The tangent of the Hermite curve at one end over an interval of `steps` steps: the velocity times the steps, or
// the displacement where they disagree (the speed does not describe the motion: a jump, the ground's contact).
Vec3d hermiteTangent(const Vec3d& velocity, const Vec3d& displacement, double steps);

// Between `a` and `b`, `steps` steps apart (more than 0), at `t` of the interval: t <= 0 gives a exactly, t >= 1 b
// exactly; the position on the Hermite curve by the ends' speeds, the orientation by slerp.
SmoothPose interpolate(const StepPose& a, const StepPose& b, double steps, double t);

// `ahead` steps after `b` (0 gives b exactly; at most a step is asked for, but any works): the position on by b's
// speed, the orientation on by the turn per step from `a` (`steps` before b) to b. Without `a` (null) no turn.
SmoothPose predict(const StepPose* a, const StepPose& b, double steps, double ahead);

// ---- Prediction's correction, eased ----

// What a new step moved a predicted pose by, taken off over `refreshes` refreshes: at each, left falls by one and the
// pose drawn is the new prediction plus the correction times left / refreshes (the first refresh already
// (refreshes - 1) / refreshes, the last none); the jump of a refresh is at most the correction / refreshes.
struct Correction
{
    Vec3d position;
    Quat orientation; // the turn from the new prediction to the pose shown before
    uint32_t left = 0;
    uint32_t refreshes = 0;
};

// The correction from the pose `shown` (the last refresh's) to the new prediction at the same moment.
Correction correctionFrom(const SmoothPose& shown, const SmoothPose& corrected, uint32_t refreshes);
// The pose with what is left of the correction; one refresh of it used.
SmoothPose applyCorrection(const SmoothPose& pose, Correction& correction);
// The pose with a share of the correction (1 all of it, 0 none; clamped): the easing by time, the share falling
// with the picture's moment since the correction was made.
SmoothPose applyCorrectionShare(const SmoothPose& pose, const Correction& correction, double share);

// ---- The picture's clock ----

// The simulation's moment a refresh draws: its estimate (the latest frame's time and the wall clock since it, by the
// clock's speed), never earlier than the refresh before unless it jumps more than `jumpUs` either way (a clock set
// anew, a pause): then it is taken as it is.
class PictureClock
{
public:
    double moment(double estimateUs, double jumpUs);

    void reset()
    {
        started_ = false;
    }

private:
    bool started_ = false;
    double last_ = 0.0;
};

} // namespace reborn::scene::smooth
