#include "scene/OutsideLook.h"

#include "data/ProgramSettings.h"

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
// The camera shown taken as the view's own when this close (world units).
constexpr double kNearUnits = 0.25;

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

OutsideLookSettings outsideLookSettings(const data::ProgramSettings& settings)
{
    OutsideLookSettings look;

    look.turnDegrees = settings.outsideTurn;
    look.invert = settings.outsideInvert == data::InvertSetting::Across ? LookInvert::Across
                  : settings.outsideInvert == data::InvertSetting::Up   ? LookInvert::Up
                  : settings.outsideInvert == data::InvertSetting::Both ? LookInvert::Both
                                                                        : LookInvert::None;
    look.wheelPercent = settings.outsideWheel;
    look.nearestPercent = settings.outsideNearest;
    look.farthestPercent = settings.outsideFarthest;
    look.easeMs = settings.outsideEase;

    return look;
}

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

// ---- The numpad's steps followed ----

OutsideLag OutsideFollow::follow(uint32_t view, uint32_t object, const OutsidePlacement& placed, double elapsedUs,
                                 const OutsideLag& ahead)
{
    if (!placed.placed || placed.baseDistance <= 0)
    {
        following_ = false;
        return OutsideLag{};
    }

    // The view's own camera, without the mouse's look, moved on by the held keys' part of a step.
    Place at;

    at.heading = wrapAngle(static_cast<double>(placed.heading - placed.lookHeading) + ahead.heading);
    at.pitch = static_cast<double>(placed.pitch - placed.lookPitch) + ahead.pitch;
    at.distance = static_cast<double>(placed.baseDistance) * ahead.distance;
    at.shift = placed.shift + ahead.shift;

    if (!following_ || easeMs_ == 0 || view != view_ || object != object_)
    {
        following_ = true;
        view_ = view;
        object_ = object;
        between_ = at;
        shown_ = at;

        return ahead;
    }

    // The two followers as they lie from the view's own camera, exactly over the time (the same at any refresh rate).
    const double time = elapsedUs > 0.0 ? elapsedUs / (easeMs_ * 1000.0) : 0.0;
    const double left = expNegative(time);
    bool near = true;

    const auto step = [&](double& between, double& shown, double closeEnough)
    {
        shown = (shown + between * time) * left;
        between *= left;
        near = near && absolute(shown) < closeEnough && absolute(between) < closeEnough;
    };

    Place between;
    Place shown;

    between.heading = angleDifference(between_.heading, at.heading);
    shown.heading = angleDifference(shown_.heading, at.heading);
    step(between.heading, shown.heading, kNearAngle);
    between.pitch = between_.pitch - at.pitch;
    shown.pitch = shown_.pitch - at.pitch;
    step(between.pitch, shown.pitch, kNearAngle);
    between.distance = between_.distance - at.distance;
    shown.distance = shown_.distance - at.distance;
    step(between.distance, shown.distance, kNearUnits);
    between.shift = between_.shift - at.shift;
    shown.shift = shown_.shift - at.shift;
    step(between.shift.x, shown.shift.x, kNearUnits);
    step(between.shift.y, shown.shift.y, kNearUnits);
    step(between.shift.z, shown.shift.z, kNearUnits);

    if (near)
    {
        between_ = at;
        shown_ = at;

        return ahead;
    }

    between_.heading = wrapAngle(at.heading + between.heading);
    between_.pitch = at.pitch + between.pitch;
    between_.distance = at.distance + between.distance;
    between_.shift = at.shift + between.shift;
    shown_.heading = wrapAngle(at.heading + shown.heading);
    shown_.pitch = at.pitch + shown.pitch;
    shown_.distance = at.distance + shown.distance;
    shown_.shift = at.shift + shown.shift;

    OutsideLag lag;

    lag.heading = shown.heading + ahead.heading;
    lag.pitch = shown.pitch + ahead.pitch;
    lag.distance = shown_.distance / static_cast<double>(placed.baseDistance);
    lag.shift = shown.shift + ahead.shift;

    return lag;
}

bool CameraKeysHeld::cameraKey(uint16_t place)
{
    // The numpad's places (not the extended arrows'), * and the extended /; 5 turns nothing, 0 is the peek.
    return (place >= 0x47 && place <= 0x51 && place != 0x4A && place != 0x4C && place != 0x4E) || place == 0x37 ||
           place == 0x135;
}

uint16_t CameraKeysHeld::standsFor(uint16_t place)
{
    switch (place)
    {
    case 0x33: // ,
        return 0x4B;
    case 0x35: // /
        return 0x4D;
    case 0x27: // ;
        return 0x48;
    case 0x34: // .
        return 0x50;
    case 0x0D: // =
        return 0x37;
    case 0x0C: // -
        return 0x135;
    default:
        return 0;
    }
}

void CameraKeysHeld::pressed(uint16_t place)
{
    released(place);

    if (count_ < kKeys)
    {
        const uint16_t other = standsFor(place);

        held_[count_] = Held{};
        held_[count_].place = place;
        held_[count_].key = other != 0 ? other : place;
        ++count_;
    }
}

void CameraKeysHeld::released(uint16_t place)
{
    for (size_t i = 0; i < count_; ++i)
    {
        if (held_[i].place == place)
        {
            held_[i] = held_[count_ - 1];
            --count_;

            return;
        }
    }
}

bool CameraKeysHeld::held(uint16_t place) const
{
    for (size_t i = 0; i < count_; ++i)
    {
        if (held_[i].place == place)
        {
            return true;
        }
    }

    return false;
}

void CameraKeysHeld::clear()
{
    count_ = 0;
}

size_t CameraKeysHeld::frame(uint64_t nowUs, bool even, std::array<Again, kKeys>& again)
{
    size_t count = 0;

    for (size_t i = 0; i < count_; ++i)
    {
        Held& key = held_[i];

        if (!key.timed)
        {
            key.timed = true;
            key.sinceUs = nowUs;

            continue;
        }

        const double held = static_cast<double>(nowUs - key.sinceUs);
        uint64_t due = 0;

        if (key.started)
        {
            // The nearest whole number of times: frames a little early or late give the same. The zoom's steps are
            // long, so each is given as it begins: the camera comes to it, and let go it never turns back.
            due = static_cast<uint64_t>(held / everyUs(key.key) + (zooms(key.key) ? 0.0 : 0.5)) + 1;
        }
        else if (held >= kWaitUs)
        {
            key.started = true;
            key.sinceUs = nowUs;
            due = 1;
        }

        if (due > key.given)
        {
            const uint64_t times = due - key.given;

            key.given = due;

            if (even)
            {
                again[count].place = key.key;
                again[count].times = static_cast<uint32_t>(times < kMostAtOnce ? times : kMostAtOnce);
                ++count;
            }
        }
    }

    return count;
}

OutsideLag CameraKeysHeld::ahead(uint64_t nowUs, uint16_t modifiers, const OutsidePlacement& placed) const
{
    OutsideLag move;

    if (!placed.placed || placed.baseDistance <= 0)
    {
        return move;
    }

    const bool faster = (modifiers & kOutsideFasterModifiers) != 0;
    const double turn = faster ? kOutsideTurnStepFaster : kOutsideTurnStep;
    const double raise = faster ? kOutsideRaiseStepFaster : kOutsideRaiseStep;
    double zoom = 0.0; // the distance's logarithm

    for (size_t i = 0; i < count_; ++i)
    {
        const Held& key = held_[i];

        if (!key.started || nowUs < key.sinceUs)
        {
            continue;
        }

        // The times due counted without rounding (frame()), less those given.
        const double steps = clampTo(static_cast<double>(nowUs - key.sinceUs) / everyUs(key.key) +
                                         (zooms(key.key) ? 0.0 : 1.0) - static_cast<double>(key.given),
                                     -1.0, static_cast<double>(kMostAtOnce));

        switch (key.key)
        {
        case 0x4B: // numpad 4
            move.heading += steps * turn;
            break;
        case 0x4D: // 6
            move.heading -= steps * turn;
            break;
        case 0x48: // 8
            move.pitch += steps * raise;
            break;
        case 0x50: // 2
            move.pitch -= steps * raise;
            break;
        case 0x37: // *
            zoom += steps * naturalLog(kOutsideNearer / 16384.0);
            break;
        case 0x135: // /
            zoom += steps * naturalLog(kOutsideFarther / 16384.0);
            break;
        default:
            break;
        }
    }

    // Within the limits the views hold the camera in, or it would swing at them with each frame.
    const double pitch = static_cast<double>(placed.pitch - placed.lookPitch) - kPitchAdded;

    move.pitch = clampTo(pitch + move.pitch, -kPitchMost, kPitchMost) - pitch;

    const double base = static_cast<double>(placed.baseDistance);

    // At the limit the steps given move nothing, so there is nothing to come to (the farthest is a whole number of
    // radii, a little under it).
    const bool atLimit = zoom > 0.0 ? placed.baseDistance <= placed.nearest : base >= 0.95 * placed.farthest;

    if (zoom != 0.0 && !atLimit)
    {
        const double wanted = zoom < 0.0 ? base * expNegative(-zoom) : base / expNegative(zoom);

        move.distance =
            clampTo(wanted, static_cast<double>(placed.nearest), static_cast<double>(placed.farthest)) / base;
    }

    return move;
}

// ---- The camera turned ----

bool turnOutsideCamera(const OutsidePlacement& placed, const OutsideLook& look, double subjectY, sm::Vec3d& offset,
                       sm::Axes3d& axes, const OutsideLag& lag)
{
    if (!placed.placed)
    {
        return false;
    }

    // The original's angles and distance with the look shown over them in place of the look placed, then the lag.
    const double basePitch = static_cast<double>(placed.pitch) - kPitchAdded - placed.lookPitch;
    const double heading = static_cast<double>(placed.heading - placed.lookHeading) + look.heading + lag.heading;
    const double lookPitch = clampTo(basePitch + look.pitch, -kPitchMost, kPitchMost);
    const double pitch = clampTo(lookPitch + lag.pitch, -kPitchMost, kPitchMost) + kPitchAdded;
    double distance = static_cast<double>(placed.distance);

    if (look.zoom != placed.lookZoom)
    {
        const double low = static_cast<double>(placed.nearest);
        const double high = static_cast<double>(placed.farthest);

        distance = clampTo(static_cast<double>(placed.baseDistance) * look.zoom, low < high ? low : high, high);
    }

    distance *= lag.distance;

    if (heading == static_cast<double>(placed.heading) && pitch == static_cast<double>(placed.pitch) &&
        distance == static_cast<double>(placed.distance) && lag.none())
    {
        return false;
    }

    const sm::Vec3d shifted = offset + lag.shift;
    const sm::Vec3d placedDirection = directionOf(placed.heading * kRadiansPerAngle, placed.pitch * kRadiansPerAngle);
    const double placedDistance = static_cast<double>(placed.distance);

    // The eye's height without the turn's part: the turned eye is this plus sin(pitch) times the distance.
    const double rest = subjectY + shifted.y + placedDirection.y * placedDistance;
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

    offset = shifted + placedDistance * placedDirection - distance * direction;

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
