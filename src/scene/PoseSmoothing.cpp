#include "scene/PoseSmoothing.h"

#include <bit>

namespace reborn::scene::smooth
{

namespace
{
constexpr double kPi = 3.14159265358979323846;
constexpr double kOne14 = 16384.0;

double magnitude(double v)
{
    return v < 0.0 ? -v : v;
}

// The nearest whole number of a value well inside 64 bits.
double nearestWhole(double v)
{
    return static_cast<double>(static_cast<int64_t>(v < 0.0 ? v - 0.5 : v + 0.5));
}

// sin and cos of |r| <= pi / 4 by their series (the terms past r^17 below a double's precision).
void sineCosineSmall(double r, double& sine, double& cosine)
{
    const double r2 = r * r;
    double sineTerm = r;
    double cosineTerm = 1.0;

    sine = 0.0;
    cosine = 0.0;

    for (int n = 0; n < 10; ++n)
    {
        sine += sineTerm;
        cosine += cosineTerm;
        sineTerm *= -r2 / static_cast<double>((2 * n + 2) * (2 * n + 3));
        cosineTerm *= -r2 / static_cast<double>((2 * n + 1) * (2 * n + 2));
    }
}

// atan of 0 <= t <= 1: the argument halved twice (atan t = 2 atan(t / (1 + sqrt(1 + t^2)))) to at most 0.2, then
// its series.
double arcTangentUnit(double t)
{
    double scale = 1.0;

    for (int i = 0; i < 2; ++i)
    {
        t = t / (1.0 + squareRoot(1.0 + t * t));
        scale *= 2.0;
    }

    const double t2 = t * t;
    double term = t;
    double sum = 0.0;

    for (int n = 0; n < 16; ++n)
    {
        sum += term / static_cast<double>(2 * n + 1);
        term *= -t2;
    }

    return scale * sum;
}

Vec3d normalisedVector(const Vec3d& v, bool& ok)
{
    const double l = length(v);

    ok = l > 0.0;

    return ok ? (1.0 / l) * v : v;
}
} // namespace

double squareRoot(double value)
{
    if (!(value > 0.0))
    {
        return 0.0;
    }

    // A first guess from the exponent's half, then Newton's steps (each doubles the correct digits).
    double root = std::bit_cast<double>((std::bit_cast<uint64_t>(value) >> 1) + 0x1FF8000000000000ull);

    for (int i = 0; i < 6; ++i)
    {
        root = 0.5 * (root + value / root);
    }

    return root;
}

double length(const Vec3d& v)
{
    return squareRoot(dot(v, v));
}

void sineCosine(double radians, double& sine, double& cosine)
{
    // Into -pi..pi, then the quarter turns taken out.
    const double turns = nearestWhole(radians / (2.0 * kPi));
    double r = radians - turns * 2.0 * kPi;
    const double quarters = nearestWhole(r / (0.5 * kPi));

    r -= quarters * 0.5 * kPi;

    double s = 0.0;
    double c = 0.0;

    sineCosineSmall(r, s, c);

    switch ((static_cast<int64_t>(quarters) % 4 + 4) % 4)
    {
    case 0:
        sine = s;
        cosine = c;
        break;

    case 1:
        sine = c;
        cosine = -s;
        break;

    case 2:
        sine = -s;
        cosine = -c;
        break;

    default:
        sine = -c;
        cosine = s;
        break;
    }
}

double arcTangent2(double y, double x)
{
    const double ax = magnitude(x);
    const double ay = magnitude(y);

    if (ax == 0.0 && ay == 0.0)
    {
        return 0.0;
    }

    double a = ay <= ax ? arcTangentUnit(ay / ax) : 0.5 * kPi - arcTangentUnit(ax / ay);

    if (x < 0.0)
    {
        a = kPi - a;
    }

    return y < 0.0 ? -a : a;
}

Quat multiply(const Quat& a, const Quat& b)
{
    return {a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z, a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
            a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x, a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w};
}

Quat conjugate(const Quat& q)
{
    return {q.w, -q.x, -q.y, -q.z};
}

Quat normalised(const Quat& q)
{
    const double l = squareRoot(q.w * q.w + q.x * q.x + q.y * q.y + q.z * q.z);

    if (!(l > 0.0))
    {
        return Quat{};
    }

    return {q.w / l, q.x / l, q.y / l, q.z / l};
}

bool quatFromAxes(const Axes3d& axes, Quat& out)
{
    // Made square: axis 0, axis 1 less its part along it, axis 2 their cross product (the given one on its side).
    bool ok0 = false;
    bool ok1 = false;
    const Vec3d a0 = normalisedVector(axes[0], ok0);
    const Vec3d a1 = normalisedVector(axes[1] - dot(axes[1], a0) * a0, ok1);
    const Vec3d a2 = cross(a0, a1);

    if (!ok0 || !ok1 || !(dot(a2, axes[2]) > 0.0))
    {
        return false;
    }

    // The matrix from the body to the world: its columns the axes.
    const double m00 = a0.x, m01 = a1.x, m02 = a2.x;
    const double m10 = a0.y, m11 = a1.y, m12 = a2.y;
    const double m20 = a0.z, m21 = a1.z, m22 = a2.z;
    const double trace = m00 + m11 + m22;
    Quat q;

    if (trace > 0.0)
    {
        const double s = squareRoot(trace + 1.0) * 2.0;

        q = {0.25 * s, (m21 - m12) / s, (m02 - m20) / s, (m10 - m01) / s};
    }
    else if (m00 > m11 && m00 > m22)
    {
        const double s = squareRoot(1.0 + m00 - m11 - m22) * 2.0;

        q = {(m21 - m12) / s, 0.25 * s, (m01 + m10) / s, (m02 + m20) / s};
    }
    else if (m11 > m22)
    {
        const double s = squareRoot(1.0 + m11 - m00 - m22) * 2.0;

        q = {(m02 - m20) / s, (m01 + m10) / s, 0.25 * s, (m12 + m21) / s};
    }
    else
    {
        const double s = squareRoot(1.0 + m22 - m00 - m11) * 2.0;

        q = {(m10 - m01) / s, (m02 + m20) / s, (m12 + m21) / s, 0.25 * s};
    }

    out = normalised(q);

    return true;
}

Axes3d axesFromQuat(const Quat& q)
{
    const double xx = q.x * q.x, yy = q.y * q.y, zz = q.z * q.z;
    const double xy = q.x * q.y, xz = q.x * q.z, yz = q.y * q.z;
    const double wx = q.w * q.x, wy = q.w * q.y, wz = q.w * q.z;

    // The matrix's columns.
    return {Vec3d{1.0 - 2.0 * (yy + zz), 2.0 * (xy + wz), 2.0 * (xz - wy)},
            Vec3d{2.0 * (xy - wz), 1.0 - 2.0 * (xx + zz), 2.0 * (yz + wx)},
            Vec3d{2.0 * (xz + wy), 2.0 * (yz - wx), 1.0 - 2.0 * (xx + yy)}};
}

double turnAngle(const Quat& q)
{
    const double v = squareRoot(q.x * q.x + q.y * q.y + q.z * q.z);

    return 2.0 * arcTangent2(v, magnitude(q.w));
}

Quat power(const Quat& q, double t)
{
    // The shortest way: w not below 0.
    const Quat p = q.w < 0.0 ? Quat{-q.w, -q.x, -q.y, -q.z} : q;
    const double v = squareRoot(p.x * p.x + p.y * p.y + p.z * p.z);

    if (v < 1e-15)
    {
        return normalised(Quat{1.0, p.x * t, p.y * t, p.z * t});
    }

    const double half = arcTangent2(v, p.w) * t;
    double s = 0.0;
    double c = 1.0;

    sineCosine(half, s, c);

    return {c, p.x / v * s, p.y / v * s, p.z / v * s};
}

Quat slerp(const Quat& a, const Quat& b, double t)
{
    return normalised(multiply(power(multiply(b, conjugate(a)), t), a));
}

StepPose stepPose(const core::fixed::Pose& pose, const core::fixed::Vector3s& velocity)
{
    StepPose out;

    out.position = Vec3d{static_cast<double>(pose.position.x), static_cast<double>(pose.position.y),
                         static_cast<double>(pose.position.z)};

    for (size_t k = 0; k < 3; ++k)
    {
        const core::fixed::Vector3s& a = pose.axes.axis[k];

        out.axes[k] = Vec3d{a.x / kOne14, a.y / kOne14, a.z / kOne14};
    }

    out.turns = quatFromAxes(out.axes, out.orientation);
    out.velocity =
        Vec3d{static_cast<double>(velocity.x), static_cast<double>(velocity.y), static_cast<double>(velocity.z)};

    return out;
}

SmoothPose exactPose(const StepPose& step)
{
    return SmoothPose{step.position, step.axes, step.orientation};
}

Vec3d hermiteTangent(const Vec3d& velocity, const Vec3d& displacement, double steps)
{
    const Vec3d tangent = steps * velocity;

    return length(tangent - displacement) > 0.25 * length(displacement) + 2.0 ? displacement : tangent;
}

SmoothPose interpolate(const StepPose& a, const StepPose& b, double steps, double t)
{
    if (!(t > 0.0))
    {
        return exactPose(a);
    }

    if (!(t < 1.0))
    {
        return exactPose(b);
    }

    const Vec3d displacement = b.position - a.position;
    const Vec3d m0 = hermiteTangent(a.velocity, displacement, steps);
    const Vec3d m1 = hermiteTangent(b.velocity, displacement, steps);
    const double t2 = t * t;
    const double t3 = t2 * t;
    SmoothPose out;

    out.position = (2.0 * t3 - 3.0 * t2 + 1.0) * a.position + (t3 - 2.0 * t2 + t) * m0 +
                   (-2.0 * t3 + 3.0 * t2) * b.position + (t3 - t2) * m1;

    if (a.turns && b.turns)
    {
        out.orientation = slerp(a.orientation, b.orientation, t);
        out.axes = axesFromQuat(out.orientation);
    }
    else
    {
        const StepPose& nearer = t < 0.5 ? a : b;

        out.axes = nearer.axes;
        out.orientation = nearer.orientation;
    }

    return out;
}

SmoothPose predict(const StepPose* a, const StepPose& b, double steps, double ahead)
{
    if (ahead == 0.0)
    {
        return exactPose(b);
    }

    // The speed a step: b's velocity, or the last steps' displacement where they disagree.
    Vec3d perStep = b.velocity;
    const bool withTurn = a != nullptr && steps > 0.0 && a->turns && b.turns;

    if (a != nullptr && steps > 0.0)
    {
        perStep = (1.0 / steps) * hermiteTangent(b.velocity, b.position - a->position, steps);
    }

    SmoothPose out;

    out.position = b.position + ahead * perStep;

    if (withTurn)
    {
        const Quat turn = multiply(b.orientation, conjugate(a->orientation));

        out.orientation = normalised(multiply(power(turn, ahead / steps), b.orientation));
        out.axes = axesFromQuat(out.orientation);
    }
    else
    {
        out.axes = b.axes;
        out.orientation = b.orientation;
    }

    return out;
}

Correction correctionFrom(const SmoothPose& shown, const SmoothPose& corrected, uint32_t refreshes)
{
    Correction c;

    c.position = shown.position - corrected.position;
    c.orientation = normalised(multiply(shown.orientation, conjugate(corrected.orientation)));
    c.left = refreshes;
    c.refreshes = refreshes;

    return c;
}

SmoothPose applyCorrectionShare(const SmoothPose& pose, const Correction& correction, double share)
{
    share = share < 0.0 ? 0.0 : share > 1.0 ? 1.0 : share;

    if (share == 0.0)
    {
        return pose;
    }

    SmoothPose out;

    out.position = pose.position + share * correction.position;

    if (turnAngle(correction.orientation) > 1e-12)
    {
        out.orientation = normalised(multiply(power(correction.orientation, share), pose.orientation));
        out.axes = axesFromQuat(out.orientation);
    }
    else
    {
        out.orientation = pose.orientation;
        out.axes = pose.axes;
    }

    return out;
}

SmoothPose applyCorrection(const SmoothPose& pose, Correction& correction)
{
    if (correction.left == 0 || correction.refreshes == 0)
    {
        correction.left = 0;
        return pose;
    }

    // The first refresh after the correction already takes its share off: a correction made at every refresh (steps
    // as often as the refreshes) still fades.
    --correction.left;

    const double share = static_cast<double>(correction.left) / static_cast<double>(correction.refreshes);

    return applyCorrectionShare(pose, correction, share);
}

double PictureClock::moment(double estimateUs, double jumpUs)
{
    if (!started_ || estimateUs > last_ + jumpUs || estimateUs < last_ - jumpUs)
    {
        started_ = true;
        last_ = estimateUs;

        return last_;
    }

    if (estimateUs > last_)
    {
        last_ = estimateUs;
    }

    return last_;
}

} // namespace reborn::scene::smooth
