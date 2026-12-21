#include "scene/OutsideLook.h"

namespace reborn::scene
{

namespace sm = smooth;

namespace
{
constexpr double kPi = 3.14159265358979323846;
constexpr double kRadiansPerAngle = 2.0 * kPi / kAngleTurn;
// The pitch's limits of the original's outside view, and the +10 its direction is made with.
constexpr double kPitchMost = 4096.0;
constexpr double kPitchAdded = 10.0;
// The target's pitch between frames (the views cut it to the original's limits at each).
constexpr double kTargetPitchMost = 8192.0;
// The look shown taken as the target when this close (angles, zoom).
constexpr double kNearAngle = 0.01;
constexpr double kNearZoom = 1e-6;

double clampTo(double v, double low, double high)
{
    return v < low ? low : v > high ? high : v;
}

double absolute(double v)
{
    return v < 0.0 ? -v : v;
}

// ln x for x > 0: x = m 2^k with m in [0.5, 1), then 2 atanh((m - 1) / (m + 1)) by its series.
double naturalLog(double x)
{
    if (x <= 0.0)
    {
        return -745.0;
    }
    int32_t k = 0;
    while (x >= 1.0)
    {
        x *= 0.5;
        ++k;
    }
    while (x < 0.5)
    {
        x *= 2.0;
        --k;
    }
    const double t = (x - 1.0) / (x + 1.0);
    const double t2 = t * t;
    double term = t;
    double sum = 0.0;
    for (int n = 1; n < 40; n += 2)
    {
        sum += term / n;
        term *= t2;
    }
    return 2.0 * sum + k * 0.69314718055994530942;
}

// e^x of any x within about +-700.
double expSigned(double x)
{
    return x >= 0.0 ? 1.0 / expNegative(x) : expNegative(-x);
}

// The direction from the eye to the object of the original's outside view, from its angles in radians.
sm::Vec3d directionOf(double heading, double pitch)
{
    double sinHeading = 0.0;
    double cosHeading = 0.0;
    double sinPitch = 0.0;
    double cosPitch = 0.0;
    sm::sineCosine(heading, sinHeading, cosHeading);
    sm::sineCosine(pitch, sinPitch, cosPitch);
    return {cosHeading * -cosPitch, -sinPitch, sinHeading * -cosPitch};
}

// A camera's axes looking along a direction with the world's down as its down (core's lookAlong in doubles): false
// when the direction is straight up or down.
bool lookAlong(const sm::Vec3d& direction, sm::Axes3d& axes)
{
    const double length = sm::length(direction);
    if (length <= 0.0)
    {
        return false;
    }
    const sm::Vec3d ahead = (1.0 / length) * direction;
    const sm::Vec3d down{0.0, -1.0, 0.0};
    const sm::Vec3d across = down - sm::dot(down, ahead) * ahead;
    const double acrossLength = sm::length(across);
    if (acrossLength < 1e-9)
    {
        return false;
    }
    axes[2] = ahead;
    axes[1] = (1.0 / acrossLength) * across;
    axes[0] = sm::cross(axes[1], axes[2]);
    return true;
}
} // namespace

double expNegative(double x)
{
    if (x <= 0.0)
    {
        return x == 0.0 ? 1.0 : expSigned(x);
    }
    if (x > 700.0)
    {
        return 0.0;
    }
    int32_t halvings = 0;
    while (x > 0.5)
    {
        x *= 0.5;
        ++halvings;
    }
    double term = 1.0;
    double sum = 1.0;
    for (int n = 1; n < 16; ++n)
    {
        term *= -x / n;
        sum += term;
    }
    for (int32_t i = 0; i < halvings; ++i)
    {
        sum *= sum;
    }
    return sum;
}

double wrapAngle(double angle)
{
    if (angle > -8192.0 && angle <= 8192.0)
    {
        return angle;
    }
    const double turns = (angle + 8192.0) / kAngleTurn;
    int64_t whole = static_cast<int64_t>(turns);
    if (static_cast<double>(whole) > turns)
    {
        --whole; // towards minus infinity
    }
    double wrapped = angle - static_cast<double>(whole) * kAngleTurn;
    if (wrapped <= -8192.0)
    {
        wrapped += kAngleTurn;
    }
    else if (wrapped > 8192.0)
    {
        wrapped -= kAngleTurn;
    }
    return wrapped;
}

double angleDifference(double to, double from)
{
    return wrapAngle(to - from);
}

// ---- The look's target and the look shown ----

void OutsideLookControl::setSettings(const OutsideLookSettings& settings)
{
    settings_ = settings;
    clampZoom();
}

void OutsideLookControl::clampZoom()
{
    target_.zoom = clampTo(target_.zoom, settings_.nearestPercent / 100.0, settings_.farthestPercent / 100.0);
}

void OutsideLookControl::drag(double across, double down)
{
    const double perHeight = settings_.turnDegrees * kAngleTurn / 360.0;
    const bool invertAcross = settings_.invert == LookInvert::Across || settings_.invert == LookInvert::Both;
    const bool invertUp = settings_.invert == LookInvert::Up || settings_.invert == LookInvert::Both;
    target_.heading = wrapAngle(target_.heading + (invertAcross ? -across : across) * perHeight);
    target_.pitch = clampTo(target_.pitch + (invertUp ? -down : down) * perHeight, -kTargetPitchMost, kTargetPitchMost);
}

void OutsideLookControl::wheel(double notches)
{
    const double step = 1.0 + settings_.wheelPercent / 100.0;
    target_.zoom /= expSigned(notches * naturalLog(step));
    clampZoom();
}

void OutsideLookControl::pinch(double ratio)
{
    if (ratio > 0.0)
    {
        target_.zoom /= ratio;
        clampZoom();
    }
}

void OutsideLookControl::reset()
{
    target_ = OutsideLook{};
}

void OutsideLookControl::limitTo(const OutsideLook& limited)
{
    target_ = limited;
    clampZoom();
}

void OutsideLookControl::ease(double elapsedUs)
{
    if (settings_.easeMs == 0)
    {
        shown_ = target_;
        return;
    }
    if (elapsedUs > 0.0)
    {
        const double share = 1.0 - expNegative(elapsedUs / (settings_.easeMs * 1000.0));
        shown_.heading = wrapAngle(shown_.heading + angleDifference(target_.heading, shown_.heading) * share);
        shown_.pitch += (target_.pitch - shown_.pitch) * share;
        shown_.zoom += (target_.zoom - shown_.zoom) * share;
    }
    if (absolute(angleDifference(target_.heading, shown_.heading)) < kNearAngle &&
        absolute(target_.pitch - shown_.pitch) < kNearAngle && absolute(target_.zoom - shown_.zoom) < kNearZoom)
    {
        shown_ = target_;
    }
}

// ---- The fingers ----

size_t TouchGestures::find(uint64_t finger) const
{
    for (size_t i = 0; i < count_; ++i)
    {
        if (fingers_[i].id == finger)
        {
            return i;
        }
    }
    return kFingers;
}

TouchGestures::Gesture TouchGestures::down(uint64_t finger, double x, double y)
{
    const size_t i = find(finger);
    if (i != kFingers)
    {
        fingers_[i].x = x;
        fingers_[i].y = y;
    }
    else if (count_ < kFingers)
    {
        fingers_[count_++] = Finger{finger, x, y};
    }
    return Gesture{};
}

TouchGestures::Gesture TouchGestures::move(uint64_t finger, double x, double y)
{
    Gesture gesture;
    const size_t i = find(finger);
    if (i == kFingers)
    {
        return gesture;
    }
    if (count_ == 1)
    {
        gesture.drag = true;
        gesture.dx = x - fingers_[i].x;
        gesture.dy = y - fingers_[i].y;
    }
    else if (count_ == 2)
    {
        const Finger& other = fingers_[1 - i];
        const sm::Vec3d before{fingers_[i].x - other.x, fingers_[i].y - other.y, 0.0};
        const sm::Vec3d after{x - other.x, y - other.y, 0.0};
        const double apart = sm::length(before);
        if (apart >= 1.0)
        {
            gesture.pinch = true;
            gesture.ratio = sm::length(after) / apart;
        }
    }
    fingers_[i].x = x;
    fingers_[i].y = y;
    return gesture;
}

TouchGestures::Gesture TouchGestures::up(uint64_t finger)
{
    const size_t i = find(finger);
    if (i != kFingers)
    {
        fingers_[i] = fingers_[count_ - 1];
        --count_;
    }
    return Gesture{};
}

// ---- The camera turned ----

bool turnOutsideCamera(const OutsidePlacement& placed, const OutsideLook& look, double subjectY, sm::Vec3d& offset,
                       sm::Axes3d& axes)
{
    if (!placed.placed)
    {
        return false;
    }
    // The original's angles and distance with the look shown over them in place of the look placed.
    const double basePitch = static_cast<double>(placed.pitch) - kPitchAdded - placed.lookPitch;
    const double heading = static_cast<double>(placed.heading - placed.lookHeading) + look.heading;
    double pitch = clampTo(basePitch + look.pitch, -kPitchMost, kPitchMost) + kPitchAdded;
    double distance = static_cast<double>(placed.distance);
    if (look.zoom != placed.lookZoom)
    {
        const double low = static_cast<double>(placed.nearest);
        const double high = static_cast<double>(placed.farthest);
        distance = clampTo(static_cast<double>(placed.baseDistance) * look.zoom, low < high ? low : high, high);
    }
    if (heading == static_cast<double>(placed.heading) && pitch == static_cast<double>(placed.pitch) &&
        distance == static_cast<double>(placed.distance))
    {
        return false;
    }
    const sm::Vec3d placedDirection = directionOf(placed.heading * kRadiansPerAngle, placed.pitch * kRadiansPerAngle);
    const double placedDistance = static_cast<double>(placed.distance);
    // The eye's height without the turn's part: the turned eye is this plus sin(pitch) times the distance.
    const double rest = subjectY + offset.y + placedDirection.y * placedDistance;
    double pitchRadians = pitch * kRadiansPerAngle;
    if (distance > 0.0)
    {
        double sinPitch = 0.0;
        double cosPitch = 0.0;
        sm::sineCosine(pitchRadians, sinPitch, cosPitch);
        const double wanted = (static_cast<double>(placed.floor) - rest) / distance;
        if (wanted > sinPitch)
        {
            // Raised to the floor (at most straight above).
            const double s = wanted < 1.0 ? wanted : 1.0;
            pitchRadians = sm::arcTangent2(s, sm::squareRoot(1.0 - s * s));
        }
    }
    const sm::Vec3d direction = directionOf(heading * kRadiansPerAngle, pitchRadians);
    sm::Axes3d placedBasis{};
    sm::Axes3d basis{};
    if (!lookAlong(placedDirection, placedBasis) || !lookAlong(direction, basis))
    {
        return false;
    }
    offset = offset + placedDistance * placedDirection - distance * direction;
    // The camera's axes as they lay in the placed camera's basis, in the turned one's.
    sm::Axes3d turned{};
    for (size_t k = 0; k < 3; ++k)
    {
        turned[k] = sm::dot(axes[k], placedBasis[0]) * basis[0] + sm::dot(axes[k], placedBasis[1]) * basis[1] +
                    sm::dot(axes[k], placedBasis[2]) * basis[2];
    }
    axes = turned;
    return true;
}

} // namespace reborn::scene
